
#pragma once

#include "MatchingEngine.h"
#include "Trader.h"

#include <memory>
#include <mutex>
#include <string>
#include <unordered_map>
#include <vector>

struct OrderSubmissionResult {

    bool accepted = false;

    std::string message;

    std::vector<Trade> trades;
};

class Exchange {

private:

    std::mutex exchangeMutex;

    std::unordered_map<int, std::shared_ptr<Trader>> traders;

    std::unordered_map<int, std::unique_ptr<MatchingEngine>> engines;

    // Retain references to orders for trade settlement
    std::unordered_map<long long, std::shared_ptr<Order>> orders;

    // Settle one executed trade between two traders
    bool settleTrade(const Trade& trade);

public:

    // Register traders and stocks
    bool addTrader(const std::shared_ptr<Trader>& trader);

    bool addStock(int stockId);

    // Submit an order
    OrderSubmissionResult submitOrder(
        const std::shared_ptr<Order>& order
    );

    // Cancel a pending order
    bool cancelOrder(int userId, long long orderId);
};
