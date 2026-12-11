
#include "OrderBook.h"

#include <algorithm>
#include <iomanip>
#include <iostream>

// Insert orders at the same price according to arrival sequence

void OrderBook::insertInTimeOrder(
    std::deque<OrderPtr>& level,
    const OrderPtr& order
) {

    auto position = std::lower_bound(
        level.begin(),
        level.end(),
        order,
        [](const OrderPtr& a, const OrderPtr& b) {

            if (a->getSequenceNumber() != b->getSequenceNumber()) {
                return a->getSequenceNumber() <
                       b->getSequenceNumber();
            }

            return a->getOrderId() < b->getOrderId();
        }
    );

    level.insert(position, order);
}


// Add a new limit order

bool OrderBook::addOrder(const OrderPtr& order) {

    if (!order) {
        return false;
    }

    // Only limit orders can rest in this order book
    if (order->getType() != OrderType::LIMIT) {
        return false;
    }

    auto price = order->getLimitPricePaise();

    if (!price.has_value() || *price <= 0) {
        return false;
    }

    if (order->getRemainingQuantity() <= 0) {
        return false;
    }

    if (order->getStatus() != OrderStatus::PENDING &&
        order->getStatus() != OrderStatus::PARTIALLY_FILLED) {
        return false;
    }

    // Prevent duplicate order IDs
    if (activeOrders.find(order->getOrderId()) != activeOrders.end()) {
        return false;
    }

    long long limitPrice = *price;

    // Add to BUY book
    if (order->getSide() == OrderSide::BUY) {

        auto& level = buyOrders[limitPrice];

        insertInTimeOrder(level, order);

    }

    // Add to SELL book
    else {

        auto& level = sellOrders[limitPrice];

        insertInTimeOrder(level, order);
    }

    activeOrders[order->getOrderId()] = order;

    return true;
}


// Clean inactive orders from the BUY book

void OrderBook::cleanBuyFront() {

    while (!buyOrders.empty()) {

        auto it = buyOrders.begin();

        auto& level = it->second;

        while (!level.empty()) {

            const auto& order = level.front();

            if (order->getStatus() == OrderStatus::FILLED ||
                order->getStatus() == OrderStatus::CANCELLED ||
                order->getRemainingQuantity() == 0) {

                activeOrders.erase(order->getOrderId());

                level.pop_front();

            } else {
                break;
            }
        }

        if (level.empty()) {
            buyOrders.erase(it);
        } else {
            break;
        }
    }
}


// Clean inactive orders from the SELL book

void OrderBook::cleanSellFront() {

    while (!sellOrders.empty()) {

        auto it = sellOrders.begin();

        auto& level = it->second;

        while (!level.empty()) {

            const auto& order = level.front();

            if (order->getStatus() == OrderStatus::FILLED ||
                order->getStatus() == OrderStatus::CANCELLED ||
                order->getRemainingQuantity() == 0) {

                activeOrders.erase(order->getOrderId());

                level.pop_front();

            } else {
                break;
            }
        }

        if (level.empty()) {
            sellOrders.erase(it);
        } else {
            break;
        }
    }
}


// Get the best BUY order

OrderBook::OrderPtr OrderBook::getBestBuy() {

    cleanBuyFront();

    if (buyOrders.empty()) {
        return nullptr;
    }

    return buyOrders.begin()->second.front();
}


// Get the best SELL order

OrderBook::OrderPtr OrderBook::getBestSell() {

    cleanSellFront();

    if (sellOrders.empty()) {
        return nullptr;
    }

    return sellOrders.begin()->second.front();
}


// Find order using ID

OrderBook::OrderPtr OrderBook::findOrder(
    long long orderId
) const {

    auto it = activeOrders.find(orderId);

    if (it == activeOrders.end()) {
        return nullptr;
    }

    return it->second;
}


// Remove order from the book

bool OrderBook::removeOrder(long long orderId) {

    auto orderIt = activeOrders.find(orderId);

    if (orderIt == activeOrders.end()) {
        return false;
    }

    OrderPtr order = orderIt->second;

    auto price = order->getLimitPricePaise();

    if (!price.has_value()) {
        return false;
    }

    long long limitPrice = *price;

    if (order->getSide() == OrderSide::BUY) {

        auto levelIt = buyOrders.find(limitPrice);

        if (levelIt == buyOrders.end()) {
            return false;
        }

        auto& level = levelIt->second;

        auto it = std::find_if(
            level.begin(),
            level.end(),
            [orderId](const OrderPtr& current) {
                return current->getOrderId() == orderId;
            }
        );

        if (it == level.end()) {
            return false;
        }

        level.erase(it);

        if (level.empty()) {
            buyOrders.erase(levelIt);
        }
    }

    else {

        auto levelIt = sellOrders.find(limitPrice);

        if (levelIt == sellOrders.end()) {
            return false;
        }

        auto& level = levelIt->second;

        auto it = std::find_if(
            level.begin(),
            level.end(),
            [orderId](const OrderPtr& current) {
                return current->getOrderId() == orderId;
            }
        );

        if (it == level.end()) {
            return false;
        }

        level.erase(it);

        if (level.empty()) {
            sellOrders.erase(levelIt);
        }
    }

    activeOrders.erase(orderIt);

    return true;
}


// Count active BUY orders

std::size_t OrderBook::getBuyOrderCount() const {

    std::size_t count = 0;

    for (const auto& entry : activeOrders) {

        const OrderPtr& order = entry.second;

        if (order->getSide() == OrderSide::BUY &&
            order->getStatus() != OrderStatus::CANCELLED &&
            order->getStatus() != OrderStatus::FILLED &&
            order->getRemainingQuantity() > 0) {

            ++count;
        }
    }

    return count;
}


// Count active SELL orders

std::size_t OrderBook::getSellOrderCount() const {

    std::size_t count = 0;

    for (const auto& entry : activeOrders) {

        const OrderPtr& order = entry.second;

        if (order->getSide() == OrderSide::SELL &&
            order->getStatus() != OrderStatus::CANCELLED &&
            order->getStatus() != OrderStatus::FILLED &&
            order->getRemainingQuantity() > 0) {

            ++count;
        }
    }

    return count;
}


// Display order book

void OrderBook::display() const {

    std::cout << "\n========== ORDER BOOK ==========\n";

    std::cout << "\n-------------- BUY ORDERS --------------\n";

    if (buyOrders.empty()) {
        std::cout << "No BUY orders.\n";
    }

    for (const auto& entry : buyOrders) {

        long long price = entry.first;

        for (const auto& order : entry.second) {

            if (order->getStatus() == OrderStatus::CANCELLED ||
                order->getStatus() == OrderStatus::FILLED ||
                order->getRemainingQuantity() == 0) {
                continue;
            }

            std::cout << "Price: INR "
                      << price / 100 << "."
                      << std::setw(2) << std::setfill('0')
                      << price % 100 << std::setfill(' ')

                      << " | Order ID: " << order->getOrderId()
                      << " | User ID: " << order->getUserId()
                      << " | Remaining: "
                      << order->getRemainingQuantity()
                      << " | Sequence: "
                      << order->getSequenceNumber()
                      << '\n';
        }
    }

    std::cout << "\n-------------- SELL ORDERS --------------\n";

    if (sellOrders.empty()) {
        std::cout << "No SELL orders.\n";
    }

    for (const auto& entry : sellOrders) {

        long long price = entry.first;

        for (const auto& order : entry.second) {

            if (order->getStatus() == OrderStatus::CANCELLED ||
                order->getStatus() == OrderStatus::FILLED ||
                order->getRemainingQuantity() == 0) {
                continue;
            }

            std::cout << "Price: INR "
                      << price / 100 << "."
                      << std::setw(2) << std::setfill('0')
                      << price % 100 << std::setfill(' ')

                      << " | Order ID: " << order->getOrderId()
                      << " | User ID: " << order->getUserId()
                      << " | Remaining: "
                      << order->getRemainingQuantity()
                      << " | Sequence: "
                      << order->getSequenceNumber()
                      << '\n';
        }
    }

    std::cout << "\n=================================\n";
}


// Check whether book is empty

bool OrderBook::empty() const {

    return getBuyOrderCount() == 0 &&
           getSellOrderCount() == 0;
}
