#include "MarketOrder.h"

MarketOrder::MarketOrder(
    long long orderId,
    int userId,
    int stockId,
    OrderSide side,
    int quantity,
    std::uint64_t sequenceNumber
)
    : Order(
        orderId,
        userId,
        stockId,
        side,
        quantity,
        sequenceNumber
      ) {
}

// Return order type

OrderType MarketOrder::getType() const {
    return OrderType::MARKET;
}

// Market order has no limit price

std::optional<long long>
MarketOrder::getLimitPricePaise() const {

    return std::nullopt;
}