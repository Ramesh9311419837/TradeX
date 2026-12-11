#include "Order.h"

#include <stdexcept>

// Constructor

Order::Order(
    long long orderId,
    int userId,
    int stockId,
    OrderSide side,
    int quantity,
    std::uint64_t sequenceNumber
)
    : orderId(orderId),
      userId(userId),
      stockId(stockId),
      side(side),
      quantity(quantity),
      remainingQuantity(quantity),
      status(OrderStatus::PENDING),
      sequenceNumber(sequenceNumber) {

    if (orderId <= 0 ||
        userId <= 0 ||
        stockId <= 0 ||
        quantity <= 0 ||
        sequenceNumber == 0) {

        throw std::invalid_argument("Invalid order information");
    }
}

// Getters

long long Order::getOrderId() const {
    return orderId;
}

int Order::getUserId() const {
    return userId;
}

int Order::getStockId() const {
    return stockId;
}

OrderSide Order::getSide() const {
    return side;
}

int Order::getQuantity() const {
    return quantity;
}

int Order::getRemainingQuantity() const {
    return remainingQuantity;
}

int Order::getFilledQuantity() const {
    return quantity - remainingQuantity;
}

OrderStatus Order::getStatus() const {
    return status;
}

std::uint64_t Order::getSequenceNumber() const {
    return sequenceNumber;
}

// Fill an order

bool Order::fill(int executedQuantity) {

    if (executedQuantity <= 0 ||
        executedQuantity > remainingQuantity ||
        status == OrderStatus::FILLED ||
        status == OrderStatus::CANCELLED) {

        return false;
    }

    remainingQuantity -= executedQuantity;

    if (remainingQuantity == 0) {
        status = OrderStatus::FILLED;
    } else {
        status = OrderStatus::PARTIALLY_FILLED;
    }

    return true;
}

// Cancel an order

bool Order::cancel() {

    if (status == OrderStatus::FILLED ||
        status == OrderStatus::CANCELLED) {

        return false;
    }

    status = OrderStatus::CANCELLED;

    return true;
}

// Convert enum to readable string

std::string toString(OrderSide side) {

    switch (side) {
        case OrderSide::BUY:
            return "BUY";

        case OrderSide::SELL:
            return "SELL";
    }

    return "UNKNOWN";
}

std::string toString(OrderType type) {

    switch (type) {
        case OrderType::MARKET:
            return "MARKET";

        case OrderType::LIMIT:
            return "LIMIT";
    }

    return "UNKNOWN";
}

std::string toString(OrderStatus status) {

    switch (status) {
        case OrderStatus::PENDING:
            return "PENDING";

        case OrderStatus::PARTIALLY_FILLED:
            return "PARTIALLY_FILLED";

        case OrderStatus::FILLED:
            return "FILLED";

        case OrderStatus::CANCELLED:
            return "CANCELLED";
    }

    return "UNKNOWN";
}