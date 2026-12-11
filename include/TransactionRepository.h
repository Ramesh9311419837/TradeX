#pragma once

#include "DatabaseConnection.h"
#include "TransactionRecord.h"

#include <vector>

class TransactionRepository {

public:

    // Save a financial transaction
    bool save(
        DatabaseConnection& db,
        const TransactionRecord& transaction
    ) const;

    // Retrieve transaction history for a user
    std::vector<TransactionRecord> findByUser(
        DatabaseConnection& db,
        int userId
    ) const;
};