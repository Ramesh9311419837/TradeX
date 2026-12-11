#include "TransactionRepository.h"

#include <memory>
#include <string>
#include <stdexcept>
#include <limits>

namespace {

// Convert integer paise to an exact DECIMAL string.

std::string paiseToDecimal(long long paise) {

    if (paise <= 0) {
        throw std::invalid_argument("Transaction amount must be positive");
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


// Convert MySQL DECIMAL text into integer paise.

long long decimalToPaise(const char* value) {

    if (value == nullptr) {
        throw std::runtime_error("Database returned NULL amount");
    }

    std::string text(value);

    std::size_t dot = text.find('.');

    std::string rupees =
        dot == std::string::npos ? text : text.substr(0, dot);

    std::string paise =
        dot == std::string::npos ? "" : text.substr(dot + 1);

    if (rupees.empty() || text[0] == '-' || paise.size() > 2) {
        throw std::runtime_error("Invalid transaction amount");
    }

    for (char c : rupees) {
        if (c < '0' || c > '9') {
            throw std::runtime_error("Invalid rupee value");
        }
    }

    for (char c : paise) {
        if (c < '0' || c > '9') {
            throw std::runtime_error("Invalid paise value");
        }
    }

    long long r = std::stoll(rupees);

    long long p = 0;

    if (paise.size() == 1) {
        p = (paise[0] - '0') * 10;
    }
    else if (paise.size() == 2) {
        p = (paise[0] - '0') * 10 + paise[1] - '0';
    }

    if (r > (std::numeric_limits<long long>::max() - p) / 100) {
        throw std::overflow_error("Transaction amount is too large");
    }

    return r * 100 + p;
}


// Convert database text to TransactionType.

TransactionType parseType(const char* value) {

    if (value == nullptr) {
        throw std::runtime_error("Transaction type is NULL");
    }

    std::string type(value);

    if (type == "DEPOSIT") {
        return TransactionType::DEPOSIT;
    }

    if (type == "WITHDRAWAL") {
        return TransactionType::WITHDRAWAL;
    }

    if (type == "BUY") {
        return TransactionType::BUY;
    }

    if (type == "SELL") {
        return TransactionType::SELL;
    }

    throw std::runtime_error("Unknown transaction type");
}

}


// Save a transaction

bool TransactionRepository::save(
    DatabaseConnection& db,
    const TransactionRecord& transaction
) const {

    if (!db.isConnected() ||
        transaction.userId <= 0 ||
        transaction.amountPaise <= 0 ||
        transaction.referenceId < 0) {

        return false;
    }

    std::string amount = paiseToDecimal(
        transaction.amountPaise
    );

    std::string reference =
        transaction.referenceId == 0
            ? "NULL"
            : std::to_string(transaction.referenceId);

    std::string type = toString(transaction.type);

    if (type == "UNKNOWN") {
        return false;
    }

    std::string query =
        "INSERT INTO `transactions` "
        "(`user_id`, `type`, `amount`, `reference_id`) VALUES ("
        + std::to_string(transaction.userId) + ", '"
        + type + "', "
        + amount + ", "
        + reference + ")";

    return db.execute(query);
}


// Retrieve all transactions belonging to a user

std::vector<TransactionRecord>
TransactionRepository::findByUser(
    DatabaseConnection& db,
    int userId
) const {

    if (!db.isConnected() || userId <= 0) {
        throw std::invalid_argument("Invalid database or user ID");
    }

    std::string query =
        "SELECT transaction_id, user_id, `type`, amount, reference_id "
        "FROM `transactions` "
        "WHERE user_id = " + std::to_string(userId) +
        " ORDER BY created_at DESC, transaction_id DESC";

    MYSQL_RES* raw = db.executeSelect(query);

    if (raw == nullptr) {
        throw std::runtime_error(
            "Could not retrieve transactions: " + db.getLastError()
        );
    }

    std::unique_ptr<MYSQL_RES, decltype(&mysql_free_result)>
        result(raw, &mysql_free_result);

    std::vector<TransactionRecord> transactions;

    MYSQL_ROW row;

    while ((row = mysql_fetch_row(result.get())) != nullptr) {

        if (row[0] == nullptr ||
            row[1] == nullptr ||
            row[2] == nullptr ||
            row[3] == nullptr) {

            throw std::runtime_error("Invalid transaction record");
        }

        TransactionRecord transaction;

        transaction.transactionId = std::stoll(row[0]);
        transaction.userId = std::stoi(row[1]);
        transaction.type = parseType(row[2]);
        transaction.amountPaise = decimalToPaise(row[3]);

        // A nullable reference_id is represented as zero in C++.

        transaction.referenceId =
            row[4] == nullptr ? 0 : std::stoll(row[4]);

        transactions.push_back(transaction);
    }

    return transactions;
}