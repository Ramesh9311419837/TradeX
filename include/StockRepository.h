
#pragma once

#include "DatabaseConnection.h"
#include "Stock.h"

#include <vector>

class StockRepository {

public:
    std::vector<Stock> findAll(DatabaseConnection& db) const;

    Stock findById(DatabaseConnection& db, int stockId) const;
};
