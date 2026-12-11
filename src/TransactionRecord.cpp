#include "TransactionRecord.h"

std::string toString(TransactionType type) {

    switch (type) {

        case TransactionType::DEPOSIT:
            return "DEPOSIT";

        case TransactionType::WITHDRAWAL:
            return "WITHDRAWAL";

        case TransactionType::BUY:
            return "BUY";

        case TransactionType::SELL:
            return "SELL";
    }

    return "UNKNOWN";
}