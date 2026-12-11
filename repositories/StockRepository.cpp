
#include "StockRepository.h"

#include <memory>
#include <string>
#include <stdexcept>
#include <limits>

namespace {

long long decimalToPaise(const char* value) {

    if (value == nullptr) {
        throw std::runtime_error("NULL stock price");
    }

    std::string text(value);

    std::size_t dot = text.find('.');

    std::string rupees =
        dot == std::string::npos ? text : text.substr(0, dot);

    std::string paise =
        dot == std::string::npos ? "" : text.substr(dot + 1);

    if (rupees.empty() || text[0] == '-' || paise.size() > 2) {
        throw std::runtime_error("Invalid stock price");
    }

    for (char c : rupees) {
        if (c < '0' || c > '9') {
            throw std::runtime_error("Invalid stock price");
        }
    }

    for (char c : paise) {
        if (c < '0' || c > '9') {
            throw std::runtime_error("Invalid stock price");
        }
    }

    long long r = std::stoll(rupees);

    long long p = 0;

    if (paise.size() == 1) {
        p = (paise[0] - '0') * 10;
    } else if (paise.size() == 2) {
        p = (paise[0] - '0') * 10 + paise[1] - '0';
    }

    if (r > (std::numeric_limits<long long>::max() - p) / 100) {
        throw std::overflow_error("Stock price too large");
    }

    return r * 100 + p;
}

Stock createStock(MYSQL_ROW row) {

    if (row == nullptr || !row[0] || !row[1] ||
        !row[2] || !row[3]) {
        throw std::runtime_error("Invalid stock record");
    }

    return Stock(
        std::stoi(row[0]),
        row[1],
        row[2],
        decimalToPaise(row[3])
    );
}

}


// Retrieve all stocks

std::vector<Stock> StockRepository::findAll(
    DatabaseConnection& db
) const {

    std::vector<Stock> stocks;

    MYSQL_RES* raw = db.executeSelect(
        "SELECT stock_id, symbol, company_name, current_price "
        "FROM stocks ORDER BY stock_id"
    );

    if (raw == nullptr) {
        throw std::runtime_error(
            "Could not load stocks: " + db.getLastError()
        );
    }

    std::unique_ptr<MYSQL_RES, decltype(&mysql_free_result)>
        result(raw, &mysql_free_result);

    MYSQL_ROW row;

    while ((row = mysql_fetch_row(result.get())) != nullptr) {
        stocks.push_back(createStock(row));
    }

    return stocks;
}


// Retrieve one stock by ID

Stock StockRepository::findById(
    DatabaseConnection& db,
    int stockId
) const {

    if (stockId <= 0) {
        throw std::invalid_argument("Invalid stock ID");
    }

    std::string query =
        "SELECT stock_id, symbol, company_name, current_price "
        "FROM stocks WHERE stock_id = " +
        std::to_string(stockId);

    MYSQL_RES* raw = db.executeSelect(query);

    if (raw == nullptr) {
        throw std::runtime_error(
            "Could not load stock: " + db.getLastError()
        );
    }

    std::unique_ptr<MYSQL_RES, decltype(&mysql_free_result)>
        result(raw, &mysql_free_result);

    MYSQL_ROW row = mysql_fetch_row(result.get());

    if (row == nullptr) {
        throw std::runtime_error("Stock not found");
    }

    return createStock(row);
}
