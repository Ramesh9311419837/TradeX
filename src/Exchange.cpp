
#include "Exchange.h"

#include <limits>
#include <stdexcept>
#include <utility>


// Register a trader

bool Exchange::addTrader(
    const std::shared_ptr<Trader>& trader
) {

    std::lock_guard<std::mutex> lock(exchangeMutex);

    if (!trader) {
        return false;
    }

    int id = trader->getUserId();

    if (id <= 0 || traders.find(id) != traders.end()) {
        return false;
    }

    traders.emplace(id, trader);

    return true;
}


// Register a stock and create its matching engine

bool Exchange::addStock(int stockId) {

    std::lock_guard<std::mutex> lock(exchangeMutex);

    if (stockId <= 0 ||
        engines.find(stockId) != engines.end()) {

        return false;
    }

    engines.emplace(
        stockId,
        std::make_unique<MatchingEngine>(stockId)
    );

    return true;
}


// Settle an executed trade

bool Exchange::settleTrade(const Trade& trade) {

    auto buyOrderIt = orders.find(trade.getBuyOrderId());
    auto sellOrderIt = orders.find(trade.getSellOrderId());

    if (buyOrderIt == orders.end() ||
        sellOrderIt == orders.end()) {

        return false;
    }

    const auto& buyOrder = buyOrderIt->second;
    const auto& sellOrder = sellOrderIt->second;

    if (buyOrder->getSide() != OrderSide::BUY ||
        sellOrder->getSide() != OrderSide::SELL ||
        buyOrder->getStockId() != trade.getStockId() ||
        sellOrder->getStockId() != trade.getStockId()) {

        return false;
    }

    int buyerId = buyOrder->getUserId();
    int sellerId = sellOrder->getUserId();

    auto buyerIt = traders.find(buyerId);
    auto sellerIt = traders.find(sellerId);

    if (buyerIt == traders.end() ||
        sellerIt == traders.end() ||
        buyerId == sellerId) {

        return false;
    }

    auto buyer = buyerIt->second;
    auto seller = sellerIt->second;

    // Market BUY account settlement is not enabled yet.

    auto buyLimit = buyOrder->getLimitPricePaise();

    if (!buyLimit.has_value()) {
        return false;
    }

    long long executionPrice =
        trade.getExecutionPricePaise();

    int quantity = trade.getQuantity();

    if (executionPrice <= 0 ||
        quantity <= 0 ||
        *buyLimit < executionPrice) {

        return false;
    }

    // Maximum amount reserved for the executed quantity

    if (*buyLimit >
        std::numeric_limits<long long>::max() / quantity) {

        return false;
    }

    long long reservedCost = *buyLimit * quantity;

    // Actual execution cost

    if (executionPrice >
        std::numeric_limits<long long>::max() / quantity) {

        return false;
    }

    long long actualCost = executionPrice * quantity;

    if (actualCost > reservedCost) {
        return false;
    }

    // Validate buyer's reserved funds

    if (buyer->getBalancePaise() < actualCost ||
        buyer->getReservedBalancePaise() < reservedCost) {

        return false;
    }

    // Validate seller's reserved shares

    const Portfolio& sellerPortfolio = seller->getPortfolio();

    if (sellerPortfolio.getQuantity(trade.getStockId()) < quantity ||
        sellerPortfolio.getReservedQuantity(trade.getStockId()) < quantity) {

        return false;
    }

    // Prevent seller balance overflow

    if (actualCost >
        std::numeric_limits<long long>::max()
        - seller->getBalancePaise()) {

        return false;
    }

    // 1. Deduct actual cost from buyer

    if (!buyer->settleBuy(actualCost)) {
        return false;
    }

    // 2. Release the unused part of the BUY price reservation

    long long excessReservation = reservedCost - actualCost;

    if (excessReservation > 0 &&
        !buyer->releaseFunds(excessReservation)) {

        throw std::runtime_error(
            "Buyer reservation release failed"
        );
    }

    // 3. Add purchased shares to buyer's portfolio

    if (!buyer->getPortfolio().addShares(
            trade.getStockId(),
            quantity,
            executionPrice
        )) {

        throw std::runtime_error(
            "Could not add purchased shares to buyer portfolio"
        );
    }

    // 4. Remove sold shares from seller's portfolio

    if (!seller->getPortfolio().settleSell(
            trade.getStockId(),
            quantity
        )) {

        throw std::runtime_error(
            "Seller portfolio settlement failed"
        );
    }

    // 5. Credit seller with the sale proceeds

    if (!seller->creditFunds(actualCost)) {

        throw std::runtime_error(
            "Could not credit seller's account"
        );
    }

    return true;
}


// Submit an order

OrderSubmissionResult Exchange::submitOrder(
    const std::shared_ptr<Order>& order
) {

    std::lock_guard<std::mutex> lock(exchangeMutex);

    if (!order) {
        return {false, "Invalid order.", {}};
    }

    int userId = order->getUserId();
    int stockId = order->getStockId();
    long long orderId = order->getOrderId();

    // Check trader

    auto traderIt = traders.find(userId);

    if (traderIt == traders.end()) {
        return {false, "Trader does not exist.", {}};
    }

    // Check stock

    auto engineIt = engines.find(stockId);

    if (engineIt == engines.end()) {
        return {false, "Stock is not registered.", {}};
    }

    // Prevent duplicate order IDs

    if (orders.find(orderId) != orders.end()) {
        return {false, "Duplicate order ID.", {}};
    }

    if (order->getStatus() != OrderStatus::PENDING ||
        order->getFilledQuantity() != 0 ||
        order->getRemainingQuantity() <= 0) {

        return {false, "Order has already been processed.", {}};
    }

    auto trader = traderIt->second;

    // Market BUY requires liquidity-based fund reservation.
    // We will implement it in a later stage.

    if (order->getType() == OrderType::MARKET &&
        order->getSide() == OrderSide::BUY) {

        return {
            false,
            "Market BUY is not enabled in account settlement yet.",
            {}
        };
    }

    // Reserve money for BUY orders

    if (order->getSide() == OrderSide::BUY) {

        auto price = order->getLimitPricePaise();

        if (!price.has_value() || *price <= 0) {
            return {false, "Invalid BUY limit price.", {}};
        }

        int quantity = order->getQuantity();

        if (*price >
            std::numeric_limits<long long>::max() / quantity) {

            return {false, "Order value is too large.", {}};
        }

        long long requiredFunds = *price * quantity;

        if (!trader->reserveFunds(requiredFunds)) {

            return {
                false,
                "Order rejected: Insufficient available balance.",
                {}
            };
        }
    }

    // Reserve shares for SELL orders

    else {

        if (!trader->getPortfolio().reserveShares(
                stockId,
                order->getQuantity()
            )) {

            return {
                false,
                "Order rejected: Insufficient available shares.",
                {}
            };
        }
    }

    // Store order for future trade settlement

    orders.emplace(orderId, order);

    // Submit to matching engine

    std::vector<Trade> trades =
        engineIt->second->submitOrder(order);

    // Settle all executed trades

    for (const Trade& trade : trades) {

        if (!settleTrade(trade)) {

            throw std::runtime_error(
                "Trade settlement validation failed"
            );
        }
    }

    // Release any unsold shares from a market SELL order

    if (order->getType() == OrderType::MARKET &&
        order->getSide() == OrderSide::SELL &&
        order->getRemainingQuantity() > 0) {

        if (!trader->getPortfolio().releaseShares(
                stockId,
                order->getRemainingQuantity()
            )) {

            throw std::runtime_error(
                "Could not release unfilled market SELL shares"
            );
        }
    }

    return {
        true,
        trades.empty()
            ? "Order accepted. No trade executed; check its status."
            : "Order accepted and matching completed.",
        std::move(trades)
    };
}


// Cancel a pending order

bool Exchange::cancelOrder(
    int userId,
    long long orderId
) {

    std::lock_guard<std::mutex> lock(exchangeMutex);

    auto orderIt = orders.find(orderId);

    if (orderIt == orders.end()) {
        return false;
    }

    auto order = orderIt->second;

    // Only the owner can cancel an order

    if (order->getUserId() != userId) {
        return false;
    }

    auto traderIt = traders.find(userId);

    if (traderIt == traders.end()) {
        return false;
    }

    auto engineIt = engines.find(order->getStockId());

    if (engineIt == engines.end()) {
        return false;
    }

    int remaining = order->getRemainingQuantity();

    if (!engineIt->second->cancelOrder(orderId)) {
        return false;
    }

    auto trader = traderIt->second;

    // Release reserved money

    if (order->getSide() == OrderSide::BUY) {

        auto price = order->getLimitPricePaise();

        if (!price.has_value() ||
            remaining <= 0 ||
            *price >
                std::numeric_limits<long long>::max() / remaining) {

            throw std::runtime_error(
                "Invalid BUY reservation during cancellation"
            );
        }

        long long amountToRelease = *price * remaining;

        if (!trader->releaseFunds(amountToRelease)) {

            throw std::runtime_error(
                "Could not release BUY reservation"
            );
        }
    }

    // Release reserved shares

    else if (remaining > 0) {

        if (!trader->getPortfolio().releaseShares(
                order->getStockId(),
                remaining
            )) {

            throw std::runtime_error(
                "Could not release SELL reservation"
            );
        }
    }

    return true;
}
