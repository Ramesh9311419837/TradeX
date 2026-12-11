
#pragma once

#include "DatabaseConnection.h"
#include "Trade.h"

#include <vector>

class TradeSettlementRepository {

public:

    // Persist all trade settlements inside an existing transaction.
    // Throws an exception if any operation fails.
    void settleAll(
        DatabaseConnection& db,
        const std::vector<Trade>& trades
    ) const;
};
