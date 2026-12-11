#pragma once

#include "DatabaseConnection.h"
#include "Order.h"

#include <memory>
#include <vector>

class OrderRepository {

public:

    // Save a new order
    bool save(DatabaseConnection& db, const Order& order) const;

    // Update remaining quantity and status
    bool update(DatabaseConnection& db, const Order& order) const;

    // Load active limit orders for one stock, in arrival order
    bool loadActiveLimitOrders(
        DatabaseConnection& db,
        int stockId,
        std::vector<std::shared_ptr<Order>>& orders
    ) const;
};