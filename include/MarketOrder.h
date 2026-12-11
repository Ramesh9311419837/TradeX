#pragma once

#include "Order.h"

class MarketOrder : public Order {

public:

    MarketOrder(
        long long orderId,
        int userId,
        int stockId,
        OrderSide side,
        int quantity,
        std::uint64_t sequenceNumber
    );

    OrderType getType() const override;

    std::optional<long long>
    getLimitPricePaise() const override;
};