
#pragma once

#include "DatabaseConnection.h"
#include "Trade.h"

#include <vector>

class TradeRepository {

public:

    // Save an executed trade
    bool save(DatabaseConnection& db, const Trade& trade) const;

    // Retrieve trades associated with an order
    std::vector<Trade> findByOrder(
        DatabaseConnection& db,
        long long orderId
    ) const;
};
