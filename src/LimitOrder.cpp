#include "LimitOrder.h"

#include <stdexcept>

LimitOrder::LimitOrder(
    long long orderId,
    int userId,
    int stockId,
    OrderSide side,
    int quantity,
    long long limitPricePaise,
    std::uint64_t sequenceNumber
)
    : Order(
        orderId,
        userId,
        stockId,
        side,
        quantity,
        sequenceNumber
      ),
      limitPricePaise(limitPricePaise) {

    if (limitPricePaise <= 0) {
        throw std::invalid_argument("Limit price must be positive");
    }
}

// Return order type

OrderType LimitOrder::getType() const {
    return OrderType::LIMIT;
}

// Return limit price

std::optional<long long>
LimitOrder::getLimitPricePaise() const {

    return limitPricePaise;
}