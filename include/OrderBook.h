
#pragma once

#include "Order.h"

#include <deque>
#include <functional>
#include <map>
#include <memory>
#include <unordered_map>
#include <cstddef>

class OrderBook {

private:

    using OrderPtr = std::shared_ptr<Order>;

    // BUY: highest price first
    using BuyLevels = std::map<
        long long,
        std::deque<OrderPtr>,
        std::greater<long long>
    >;

    // SELL: lowest price first
    using SellLevels = std::map<
        long long,
        std::deque<OrderPtr>
    >;

    BuyLevels buyOrders;
    SellLevels sellOrders;

    // Quick lookup using order ID
    std::unordered_map<long long, OrderPtr> activeOrders;

    // Insert orders at the same price according to sequence
    void insertInTimeOrder(
        std::deque<OrderPtr>& level,
        const OrderPtr& order
    );

    // Remove inactive orders from the front
    void cleanBuyFront();
    void cleanSellFront();

public:

    // Add a new limit order
    bool addOrder(const OrderPtr& order);

    // Get the best available BUY order
    OrderPtr getBestBuy();

    // Get the best available SELL order
    OrderPtr getBestSell();

    // Find an order by ID
    OrderPtr findOrder(long long orderId) const;

    // Remove an order from the book
    bool removeOrder(long long orderId);

    // Count active orders
    std::size_t getBuyOrderCount() const;
    std::size_t getSellOrderCount() const;

    // Display both sides
    void display() const;

    // Check whether the book is empty
    bool empty() const;
};

