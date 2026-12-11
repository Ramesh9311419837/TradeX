#pragma once

#include "Order.h"

class LimitOrder : public Order {

private:
    long long limitPricePaise;

public:

    LimitOrder(
        long long orderId,
        int userId,
        int stockId,
        OrderSide side,
        int quantity,
        long long limitPricePaise,
        std::uint64_t sequenceNumber
    );

    OrderType getType() const override;

    std::optional<long long>
    getLimitPricePaise() const override;
};