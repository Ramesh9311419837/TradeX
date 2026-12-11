#pragma once

#include <string>
#include <optional>
#include <cstdint>

// BUY or SELL
enum class OrderSide {
    BUY,
    SELL
};

// Type of order
enum class OrderType {
    MARKET,
    LIMIT
};

// Current order status
enum class OrderStatus {
    PENDING,
    PARTIALLY_FILLED,
    FILLED,
    CANCELLED
};

class Order {

private:
    long long orderId;
    int userId;
    int stockId;

    OrderSide side;

    int quantity;
    int remainingQuantity;

    OrderStatus status;

    // Determines arrival sequence
    std::uint64_t sequenceNumber;

public:

    // Constructor
    Order(
        long long orderId,
        int userId,
        int stockId,
        OrderSide side,
        int quantity,
        std::uint64_t sequenceNumber
    );

    virtual ~Order() = default;

    // Prevent accidental copying
    Order(const Order&) = delete;
    Order& operator=(const Order&) = delete;

    // Getters
    long long getOrderId() const;
    int getUserId() const;
    int getStockId() const;

    OrderSide getSide() const;

    int getQuantity() const;
    int getRemainingQuantity() const;
    int getFilledQuantity() const;

    OrderStatus getStatus() const;

    std::uint64_t getSequenceNumber() const;

    // Polymorphic functions
    virtual OrderType getType() const = 0;

    virtual std::optional<long long>
    getLimitPricePaise() const = 0;

    // Update order
    bool fill(int executedQuantity);

    bool cancel();
};

// Helper functions
std::string toString(OrderSide side);
std::string toString(OrderType type);
std::string toString(OrderStatus status);