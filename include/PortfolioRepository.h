#pragma once

#include "DatabaseConnection.h"
#include "Trader.h"

#include <cstddef>

class PortfolioRepository {

public:

    // Load a trader's holdings from MySQL
    std::size_t loadForTrader(
        DatabaseConnection& db,
        Trader& trader
    ) const;
};