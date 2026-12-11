#pragma once

#include "OrderBook.h"
#include "Trade.h"

#include <memory>
#include <mutex>
#include <unordered_set>
#include <vector>
#include <cstddef>

class MatchingEngine {

private:

    int stockId;

    OrderBook orderBook;

    // Protect matching operations from concurrent modification
    mutable std::mutex engineMutex;

    // Prevent submitting the same order ID twice
    std::unordered_set<long long> processedOrderIds;

    // Check whether two orders can be matched
    bool canMatch(
        const Order& incoming,
        const Order& resting
    ) const;

public:

    explicit MatchingEngine(int stockId);

    // Restore active orders loaded from persistent storage
    bool restoreOrders(
        const std::vector<std::shared_ptr<Order>>& activeOrders
    );

    // Submit a new order and return executed trades
    std::vector<Trade> submitOrder(
        const std::shared_ptr<Order>& incoming
    );

    // Cancel a pending order
    bool cancelOrder(long long orderId);

    // Display current order book
    void displayOrderBook() const;

    // Get active order counts
    std::size_t getBuyOrderCount() const;
    std::size_t getSellOrderCount() const;
};