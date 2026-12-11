
#include "WalletService.h"

#include <mysql.h>

#include <memory>
#include <stdexcept>
#include <string>
#include <limits>

namespace {

constexpr long long MIN_AMOUNT_PAISE = 100;
constexpr long long MAX_AMOUNT_PAISE = 10000000; // Rs. 1,00,000

std::string paiseToDecimal(long long paise) {
    if (paise <= 0) {
        throw std::invalid_argument("Amount must be positive.");
    }

    std::string result = std::to_string(paise / 100);
    result += ".";

    int fraction = static_cast<int>(paise % 100);

    if (fraction < 10) {
        result += "0";
    }

    result += std::to_string(fraction);

    return result;
}

void executeAndRequireOne(
    DatabaseConnection& db,
    const std::string& query,
    const std::string& errorMessage
) {
    if (!db.execute(query)) {
        throw std::runtime_error(
            errorMessage + ": " + db.getLastError()
        );
    }

    MYSQL_RES* raw = db.executeSelect("SELECT ROW_COUNT()");

    if (raw == nullptr) {
        throw std::runtime_error(
            "Could not verify wallet update: " + db.getLastError()
        );
    }

    std::unique_ptr<MYSQL_RES, decltype(&mysql_free_result)>
        result(raw, &mysql_free_result);

    MYSQL_ROW row = mysql_fetch_row(result.get());

    if (
        row == nullptr ||
        row[0] == nullptr ||
        std::stoll(row[0]) != 1
    ) {
        throw std::runtime_error(errorMessage);
    }
}

long long getLastTransactionId(DatabaseConnection& db) {
    MYSQL_RES* raw =
        db.executeSelect("SELECT LAST_INSERT_ID()");

    if (raw == nullptr) {
        throw std::runtime_error(
            "Could not retrieve transaction ID: " + db.getLastError()
        );
    }

    std::unique_ptr<MYSQL_RES, decltype(&mysql_free_result)>
        result(raw, &mysql_free_result);

    MYSQL_ROW row = mysql_fetch_row(result.get());

    if (row == nullptr || row[0] == nullptr) {
        throw std::runtime_error(
            "Could not retrieve transaction ID."
        );
    }

    long long transactionId = std::stoll(row[0]);

    if (transactionId <= 0) {
        throw std::runtime_error("Invalid transaction ID.");
    }

    return transactionId;
}

} // namespace


WalletService::WalletService(DatabaseConnection& database)
    : db(database) {
}


WalletOperationResult WalletService::addVirtualFunds(
    int userId,
    long long amountPaise
) {
    return processWalletOperation(
        userId,
        amountPaise,
        true
    );
}


WalletOperationResult WalletService::withdrawVirtualFunds(
    int userId,
    long long amountPaise
) {
    return processWalletOperation(
        userId,
        amountPaise,
        false
    );
}


WalletOperationResult WalletService::processWalletOperation(
    int userId,
    long long amountPaise,
    bool isDeposit
) {
    WalletOperationResult result;

    bool transactionStarted = false;

    try {
        if (!db.isConnected()) {
            throw std::runtime_error("Database is not connected.");
        }

        if (userId <= 0) {
            throw std::invalid_argument("Invalid user account.");
        }

        if (
            amountPaise < MIN_AMOUNT_PAISE ||
            amountPaise > MAX_AMOUNT_PAISE
        ) {
            throw std::invalid_argument(
                "Amount must be between Rs. 1 and Rs. 1,00,000."
            );
        }

        const std::string amount = paiseToDecimal(amountPaise);

        if (!db.beginTransaction()) {
            throw std::runtime_error(
                "Could not begin wallet transaction: " +
                db.getLastError()
            );
        }

        transactionStarted = true;

        if (isDeposit) {
            // Add virtual funds to the user's total balance.
            // Reserved funds remain unchanged.

            const std::string query =
                "UPDATE users "
                "SET balance = balance + " + amount +
                " WHERE user_id = " + std::to_string(userId);

            executeAndRequireOne(
                db,
                query,
                "User account not found or deposit failed."
            );
        }
        else {
            // Withdraw only unreserved funds.
            // An active BUY order's reserved money cannot be withdrawn.

            const std::string query =
                "UPDATE users "
                "SET balance = balance - " + amount +
                " WHERE user_id = " + std::to_string(userId) +
                " AND balance - reserved_balance >= " + amount;

            executeAndRequireOne(
                db,
                query,
                "Insufficient available balance. "
                "Reserved order funds cannot be withdrawn."
            );
        }

        // Record the corresponding ledger entry.
        const std::string transactionType =
            isDeposit ? "DEPOSIT" : "WITHDRAWAL";

        const std::string ledgerQuery =
            "INSERT INTO transactions "
            "(user_id, type, amount, reference_id) VALUES (" +
            std::to_string(userId) + ", '" +
            transactionType + "', " +
            amount + ", NULL)";

        if (!db.execute(ledgerQuery)) {
            throw std::runtime_error(
                "Could not record wallet transaction: " +
                db.getLastError()
            );
        }

        result.transactionId = getLastTransactionId(db);

        if (!db.commit()) {
            throw std::runtime_error(
                "Wallet transaction commit failed: " +
                db.getLastError()
            );
        }

        transactionStarted = false;

        result.success = true;

        result.message = isDeposit
            ? "Virtual funds added successfully."
            : "Virtual withdrawal completed successfully.";

        return result;
    }
    catch (const std::exception& error) {
        if (transactionStarted || db.isTransactionActive()) {
            if (!db.rollback()) {
                result.message =
                    std::string(error.what()) +
                    " | WARNING: rollback failed: " +
                    db.getLastError();
            }
            else {
                result.message = error.what();
            }
        }
        else {
            result.message = error.what();
        }

        result.success = false;
        result.transactionId = 0;

        return result;
    }
}
