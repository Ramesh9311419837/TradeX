#include "MatchingEngine.h"

#include <algorithm>
#include <stdexcept>
#include <iostream>
#include <unordered_set>


MatchingEngine::MatchingEngine(int stockId)
    : stockId(stockId) {

    if (stockId <= 0) {
        throw std::invalid_argument("Invalid stock ID");
    }
}


// Restore active limit orders into the in-memory order book.

bool MatchingEngine::restoreOrders(
    const std::vector<std::shared_ptr<Order>>& activeOrders
) {

    std::lock_guard<std::mutex> lock(engineMutex);

    // Recovery must happen only once on a fresh engine.
    if (!orderBook.empty() || !processedOrderIds.empty()) {
        return false;
    }

    std::unordered_set<long long> incomingIds;

    // Validate the complete batch before modifying the book.
    for (const auto& order : activeOrders) {

        if (!order) {
            return false;
        }

        if (order->getOrderId() <= 0 ||
            order->getUserId() <= 0 ||
            order->getStockId() != stockId ||
            order->getQuantity() <= 0 ||
            order->getRemainingQuantity() <= 0) {

            return false;
        }

        // Only limit orders can remain in the order book.
        if (order->getType() != OrderType::LIMIT) {
            return false;
        }

        auto limitPrice = order->getLimitPricePaise();

        if (!limitPrice.has_value() || *limitPrice <= 0) {
            return false;
        }

        // Validate the restored order state.
        if (order->getStatus() == OrderStatus::PENDING) {

            if (order->getFilledQuantity() != 0 ||
                order->getRemainingQuantity() != order->getQuantity()) {

                return false;
            }
        }
        else if (order->getStatus() == OrderStatus::PARTIALLY_FILLED) {

            if (order->getFilledQuantity() <= 0 ||
                order->getRemainingQuantity() >= order->getQuantity()) {

                return false;
            }
        }
        else {
            return false;
        }

        // Sequence zero is not valid for a recovered order.
        if (order->getSequenceNumber() == 0) {
            return false;
        }

        // Prevent duplicate IDs inside the recovery batch.
        if (!incomingIds.insert(order->getOrderId()).second) {
            return false;
        }
    }

    std::vector<long long> insertedOrderIds;

    // Add orders to the book.
    // OrderBook maintains price priority and FIFO time priority.
    for (const auto& order : activeOrders) {

        if (!orderBook.addOrder(order)) {

            // Roll back any orders already inserted.
            for (long long orderId : insertedOrderIds) {
                orderBook.removeOrder(orderId);
            }

            return false;
        }

        insertedOrderIds.push_back(order->getOrderId());
    }

    // Mark restored IDs as already processed.
    // This prevents the same order from being submitted again.
    for (long long orderId : insertedOrderIds) {
        processedOrderIds.insert(orderId);
    }

    return true;
}


// Check whether incoming and resting orders can match

bool MatchingEngine::canMatch(
    const Order& incoming,
    const Order& resting
) const {

    // A market order accepts the best available price
    if (incoming.getType() == OrderType::MARKET) {
        return true;
    }

    auto incomingPrice = incoming.getLimitPricePaise();
    auto restingPrice = resting.getLimitPricePaise();

    if (!incomingPrice.has_value() ||
        !restingPrice.has_value()) {

        return false;
    }

    // BUY order can match if its limit price
    // is greater than or equal to the seller's price

    if (incoming.getSide() == OrderSide::BUY) {

        return *incomingPrice >= *restingPrice;
    }

    // SELL order can match if its limit price
    // is less than or equal to the buyer's price

    return *incomingPrice <= *restingPrice;
}


// Submit an incoming order

std::vector<Trade> MatchingEngine::submitOrder(
    const std::shared_ptr<Order>& incoming
) {

    std::lock_guard<std::mutex> lock(engineMutex);

    std::vector<Trade> trades;

    // Validate order

    if (!incoming) {
        return trades;
    }

    if (incoming->getStockId() != stockId) {
        return trades;
    }

    if (incoming->getStatus() != OrderStatus::PENDING ||
        incoming->getFilledQuantity() != 0 ||
        incoming->getRemainingQuantity() <= 0) {

        return trades;
    }

    // Prevent duplicate submissions

    if (!processedOrderIds.insert(
            incoming->getOrderId()
        ).second) {

        return trades;
    }


    // Matching loop

    while (incoming->getRemainingQuantity() > 0) {

        std::shared_ptr<Order> resting;

        // Incoming BUY matches the best SELL
        if (incoming->getSide() == OrderSide::BUY) {

            resting = orderBook.getBestSell();

        }

        // Incoming SELL matches the best BUY
        else {

            resting = orderBook.getBestBuy();
        }

        // No opposite order available
        if (resting == nullptr) {
            break;
        }

        // Check whether prices are compatible
        if (!canMatch(*incoming, *resting)) {
            break;
        }

        // Both orders refer to the same stock
        if (resting->getStockId() != incoming->getStockId()) {
            break;
        }

        // Determine execution quantity
        int executedQuantity = std::min(
            incoming->getRemainingQuantity(),
            resting->getRemainingQuantity()
        );

        // The resting order is always a limit order
        auto executionPrice =
            resting->getLimitPricePaise();

        if (!executionPrice.has_value()) {
            break;
        }

        // Identify buyer and seller orders
        long long buyOrderId;
        long long sellOrderId;

        if (incoming->getSide() == OrderSide::BUY) {

            buyOrderId = incoming->getOrderId();
            sellOrderId = resting->getOrderId();

        } else {

            buyOrderId = resting->getOrderId();
            sellOrderId = incoming->getOrderId();
        }

        // Update both orders
        bool incomingFilled = incoming->fill(executedQuantity);

        bool restingFilled = resting->fill(executedQuantity);

        if (!incomingFilled || !restingFilled) {
            throw std::runtime_error(
                "Order quantity update failed"
            );
        }

        // Create a trade record
        trades.emplace_back(
            buyOrderId,
            sellOrderId,
            stockId,
            *executionPrice,
            executedQuantity
        );

        // Remove completed resting order
        if (resting->getStatus() == OrderStatus::FILLED) {

            orderBook.removeOrder(resting->getOrderId());
        }
    }


    // Handle remaining quantity

    if (incoming->getRemainingQuantity() > 0) {

        if (incoming->getType() == OrderType::LIMIT) {

            // An unfilled limit order remains in the book
            bool inserted = orderBook.addOrder(incoming);

            if (!inserted) {
                throw std::runtime_error(
                    "Could not insert remaining limit order"
                );
            }

        } else {

            // Market order residual quantity is cancelled
            incoming->cancel();
        }
    }

    return trades;
}


// Cancel an existing pending order

bool MatchingEngine::cancelOrder(long long orderId) {

    std::lock_guard<std::mutex> lock(engineMutex);

    auto order = orderBook.findOrder(orderId);

    if (order == nullptr) {
        return false;
    }

    if (!order->cancel()) {
        return false;
    }

    return orderBook.removeOrder(orderId);
}


// Display order book

void MatchingEngine::displayOrderBook() const {

    std::lock_guard<std::mutex> lock(engineMutex);

    orderBook.display();
}


// Count BUY orders

std::size_t MatchingEngine::getBuyOrderCount() const {

    std::lock_guard<std::mutex> lock(engineMutex);

    return orderBook.getBuyOrderCount();
}


// Count SELL orders

std::size_t MatchingEngine::getSellOrderCount() const {

    std::lock_guard<std::mutex> lock(engineMutex);

    return orderBook.getSellOrderCount();
}