
#pragma once

#include "DatabaseConnection.h"

#include <string>

struct WalletOperationResult {
    bool success = false;
    long long transactionId = 0;
    std::string message;
};

class WalletService {
private:
    DatabaseConnection& db;

    WalletOperationResult processWalletOperation(
        int userId,
        long long amountPaise,
        bool isDeposit
    );

public:
    explicit WalletService(DatabaseConnection& database);

    WalletOperationResult addVirtualFunds(
        int userId,
        long long amountPaise
    );

    WalletOperationResult withdrawVirtualFunds(
        int userId,
        long long amountPaise
    );
};
