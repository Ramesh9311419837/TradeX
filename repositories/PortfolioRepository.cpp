#include "PortfolioRepository.h"

#include <memory>
#include <string>
#include <stdexcept>
#include <utility>
#include <limits>

namespace {

    // Convert MySQL DECIMAL text into integer paise.
    // Avoid floating-point calculations.

    long long decimalToPaise(const char* value) {

        if (value == nullptr) {
            throw std::runtime_error(
                "Database returned NULL average price"
            );
        }

        std::string text(value);

        if (text.empty() || text[0] == '-') {
            throw std::runtime_error(
                "Invalid average price"
            );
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
            throw std::runtime_error(
                "Average price has more than two decimals"
            );
        }

        for (char c : rupeesPart) {
            if (c < '0' || c > '9') {
                throw std::runtime_error(
                    "Invalid rupees value"
                );
            }
        }

        for (char c : paisePart) {
            if (c < '0' || c > '9') {
                throw std::runtime_error(
                    "Invalid paise value"
                );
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

            throw std::overflow_error(
                "Average price is too large"
            );
        }

        return rupees * 100 + paise;
    }

}


// Load all holdings belonging to a trader

std::size_t PortfolioRepository::loadForTrader(
    DatabaseConnection& db,
    Trader& trader
) const {

    int userId = trader.getUserId();

    if (userId <= 0) {
        throw std::invalid_argument("Invalid trader ID");
    }

    // userId is an integer obtained from the Trader object.
    // It is not an arbitrary SQL string supplied by a user.

    std::string query =
        "SELECT stock_id, quantity, reserved_quantity, average_price "
        "FROM holdings "
        "WHERE user_id = " + std::to_string(userId) +
        " ORDER BY stock_id";

    MYSQL_RES* rawResult = db.executeSelect(query);

    if (rawResult == nullptr) {
        throw std::runtime_error(
            "Failed to load portfolio: " + db.getLastError()
        );
    }

    std::unique_ptr<MYSQL_RES, decltype(&mysql_free_result)> result(
        rawResult,
        &mysql_free_result
    );

    // Build a temporary portfolio.
    // Replace the trader's current portfolio only after
    // every database row has been validated successfully.

    Portfolio loadedPortfolio;

    std::size_t loadedCount = 0;

    MYSQL_ROW row;

    while ((row = mysql_fetch_row(result.get())) != nullptr) {

        if (row[0] == nullptr ||
            row[1] == nullptr ||
            row[2] == nullptr ||
            row[3] == nullptr) {

            throw std::runtime_error(
                "Invalid holdings record in database"
            );
        }

        int stockId = std::stoi(row[0]);

        int quantity = std::stoi(row[1]);

        int reservedQuantity = std::stoi(row[2]);

        long long averagePricePaise =
            decimalToPaise(row[3]);

        // Validate holdings

        if (stockId <= 0 ||
            quantity < 0 ||
            reservedQuantity < 0 ||
            reservedQuantity > quantity) {

            throw std::runtime_error(
                "Invalid quantity in holdings table"
            );
        }

        // Ignore empty holdings records

        if (quantity == 0) {

            if (reservedQuantity != 0) {
                throw std::runtime_error(
                    "Zero holding cannot have reserved shares"
                );
            }

            continue;
        }

        if (averagePricePaise <= 0) {
            throw std::runtime_error(
                "Invalid average purchase price"
            );
        }

        // Restore total quantity and purchase cost

        if (!loadedPortfolio.addShares(
                stockId,
                quantity,
                averagePricePaise
            )) {

            throw std::runtime_error(
                "Could not restore portfolio quantity"
            );
        }

        // Restore reserved quantity

        if (reservedQuantity > 0) {

            if (!loadedPortfolio.reserveShares(
                    stockId,
                    reservedQuantity
                )) {

                throw std::runtime_error(
                    "Could not restore reserved shares"
                );
            }
        }

        ++loadedCount;
    }

    // Replace the old in-memory portfolio only after successful loading.

    trader.getPortfolio() = std::move(loadedPortfolio);

    return loadedCount;
}