#pragma once

#include "DatabaseConnection.h"
#include "Order.h"
#include "Trade.h"
#include "OrderRepository.h"
#include "TradeSettlementRepository.h"

#include <mutex>
#include <optional>
#include <string>
#include <vector>

class MatchingEngine;


// Information supplied when a trader places an order.
struct OrderRequest {

    int userId = 0;
    int stockId = 0;

    OrderSide side = OrderSide::BUY;
    OrderType type = OrderType::LIMIT;

    int quantity = 0;

    // Required for LIMIT orders.
    // Prices are stored as integer paise.
    std::optional<long long> limitPricePaise;
};


// Result returned after order placement.
struct OrderSubmissionResult {

    bool success = false;

    long long orderId = 0;

    OrderStatus status = OrderStatus::PENDING;

    int remainingQuantity = 0;

    std::vector<Trade> trades;

    std::string message;
};


class PersistentTradingService {

private:

    DatabaseConnection& db;

    // Protect the shared database connection.
    std::mutex serviceMutex;

    OrderRepository orderRepository;

    TradeSettlementRepository settlementRepository;

    // Must be called while serviceMutex is held.
    bool recoverOrderBookUnlocked(
        int stockId,
        MatchingEngine& engine,
        std::string& errorMessage
    );

public:

    explicit PersistentTradingService(
        DatabaseConnection& database
    );

    // Place a BUY or SELL order.
    OrderSubmissionResult placeOrder(
        const OrderRequest& request
    );

    // Cancel a pending or partially filled limit order.
    bool cancelOrder(
        long long orderId,
        std::string& errorMessage
    );

    // Reconstruct an order book for a particular stock.
    bool recoverOrderBook(
        int stockId,
        MatchingEngine& engine,
        std::string& errorMessage
    );
};