
#include "UserRepository.h"

#include <memory>
#include <string>
#include <stdexcept>
#include <limits>


namespace {

    // Convert MySQL DECIMAL string into integer paise.
    // No floating-point arithmetic is used.

    long long decimalToPaise(const char* value) {

        if (value == nullptr) {
            throw std::runtime_error("Database returned NULL money value");
        }

        std::string text(value);

        if (text.empty() || text[0] == '-') {
            throw std::runtime_error("Invalid money value in database");
        }

        std::size_t dot = text.find('.');

        std::string rupeesPart =
            dot == std::string::npos
                ? text
                : text.substr(0, dot);

        std::string paisePart =
            dot == std::string::npos
                ? ""
                : text.substr(dot + 1);

        if (rupeesPart.empty()) {
            rupeesPart = "0";
        }

        if (paisePart.size() > 2) {
            throw std::runtime_error("Money value has more than 2 decimals");
        }

        // Validate numeric characters

        for (char c : rupeesPart) {
            if (c < '0' || c > '9') {
                throw std::runtime_error("Invalid rupees value");
            }
        }

        for (char c : paisePart) {
            if (c < '0' || c > '9') {
                throw std::runtime_error("Invalid paise value");
            }
        }

        long long rupees = std::stoll(rupeesPart);

        long long paise = 0;

        if (paisePart.size() == 1) {
            paise = (paisePart[0] - '0') * 10;
        }
        else if (paisePart.size() == 2) {
            paise =
                (paisePart[0] - '0') * 10 +
                (paisePart[1] - '0');
        }

        if (rupees >
            (std::numeric_limits<long long>::max() - paise) / 100) {

            throw std::overflow_error("Money value is too large");
        }

        return rupees * 100 + paise;
    }


    // Convert one database row into a Trader object

    std::shared_ptr<Trader> createTraderFromRow(MYSQL_ROW row) {

        if (row == nullptr ||
            row[0] == nullptr ||
            row[1] == nullptr ||
            row[2] == nullptr ||
            row[3] == nullptr ||
            row[4] == nullptr) {

            throw std::runtime_error("Invalid user record in database");
        }

        int userId = std::stoi(row[0]);

        std::string name = row[1];

        std::string email = row[2];

        long long balancePaise =
            decimalToPaise(row[3]);

        long long reservedBalancePaise =
            decimalToPaise(row[4]);

        return std::make_shared<Trader>(
            userId,
            name,
            email,
            balancePaise,
            reservedBalancePaise
        );
    }

}


// Retrieve all users

std::vector<std::shared_ptr<Trader>>
UserRepository::findAll(DatabaseConnection& db) const {

    std::vector<std::shared_ptr<Trader>> users;

    MYSQL_RES* rawResult = db.executeSelect(
        "SELECT user_id, name, email, balance, reserved_balance "
        "FROM users ORDER BY user_id"
    );

    if (rawResult == nullptr) {
        throw std::runtime_error(
            "Failed to retrieve users: " + db.getLastError()
        );
    }

    std::unique_ptr<MYSQL_RES, decltype(&mysql_free_result)> result(
        rawResult,
        &mysql_free_result
    );

    MYSQL_ROW row;

    while ((row = mysql_fetch_row(result.get())) != nullptr) {

        users.push_back(createTraderFromRow(row));
    }

    return users;
}


// Retrieve one user using ID

std::shared_ptr<Trader>
UserRepository::findById(
    DatabaseConnection& db,
    int userId
) const {

    if (userId <= 0) {
        return nullptr;
    }

    // userId is validated as an integer before being used here.
    std::string query =
        "SELECT user_id, name, email, balance, reserved_balance "
        "FROM users WHERE user_id = " + std::to_string(userId);

    MYSQL_RES* rawResult = db.executeSelect(query);

    if (rawResult == nullptr) {
        throw std::runtime_error(
            "Failed to retrieve user: " + db.getLastError()
        );
    }

    std::unique_ptr<MYSQL_RES, decltype(&mysql_free_result)> result(
        rawResult,
        &mysql_free_result
    );

    MYSQL_ROW row = mysql_fetch_row(result.get());

    if (row == nullptr) {
        return nullptr;
    }

    return createTraderFromRow(row);
}
