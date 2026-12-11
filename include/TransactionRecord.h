#pragma once

#include <string>

enum class TransactionType {
    DEPOSIT,
    WITHDRAWAL,
    BUY,
    SELL
};

struct TransactionRecord {

    long long transactionId = 0;

    int userId = 0;

    TransactionType type = TransactionType::DEPOSIT;

    // Money stored in paise
    long long amountPaise = 0;

    // Zero means no reference ID
    long long referenceId = 0;
};

std::string toString(TransactionType type);