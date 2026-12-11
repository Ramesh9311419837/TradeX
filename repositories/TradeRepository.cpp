
#include "TradeRepository.h"

#include <memory>
#include <string>
#include <stdexcept>
#include <limits>

namespace {

// Convert integer paise to an exact DECIMAL string.

std::string paiseToDecimal(long long paise) {

    if (paise <= 0) {
        throw std::invalid_argument("Trade price must be positive");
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


// Convert MySQL DECIMAL string into integer paise.

long long decimalToPaise(const char* value) {

    if (value == nullptr) {
        throw std::runtime_error("Database returned NULL price");
    }

    std::string text(value);

    std::size_t dot = text.find('.');

    std::string rupees =
        dot == std::string::npos ? text : text.substr(0, dot);

    std::string paise =
        dot == std::string::npos ? "" : text.substr(dot + 1);

    if (rupees.empty() || text[0] == '-' || paise.size() > 2) {
        throw std::runtime_error("Invalid trade price");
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
    } else if (paise.size() == 2) {
        p = (paise[0] - '0') * 10 + paise[1] - '0';
    }

    if (r > (std::numeric_limits<long long>::max() - p) / 100) {
        throw std::overflow_error("Trade price is too large");
    }

    return r * 100 + p;
}

}


// Save an executed trade

bool TradeRepository::save(
    DatabaseConnection& db,
    const Trade& trade
) const {

    if (!db.isConnected()) {
        return false;
    }

    if (trade.getBuyOrderId() <= 0 ||
        trade.getSellOrderId() <= 0 ||
        trade.getBuyOrderId() == trade.getSellOrderId() ||
        trade.getStockId() <= 0 ||
        trade.getQuantity() <= 0 ||
        trade.getExecutionPricePaise() <= 0) {

        return false;
    }

    std::string price =
        paiseToDecimal(trade.getExecutionPricePaise());

    // Our current trades table does not contain stock_id.
    // The stock is associated through the referenced orders.

    std::string query =
        "INSERT INTO trades "
        "(buy_order_id, sell_order_id, execution_price, quantity) "
        "VALUES (" +
        std::to_string(trade.getBuyOrderId()) + ", " +
        std::to_string(trade.getSellOrderId()) + ", " +
        price + ", " +
        std::to_string(trade.getQuantity()) + ")";

    return db.execute(query);
}


// Retrieve trades associated with an order

std::vector<Trade> TradeRepository::findByOrder(
    DatabaseConnection& db,
    long long orderId
) const {

    if (!db.isConnected() || orderId <= 0) {
        throw std::invalid_argument("Invalid database or order ID");
    }

    // stock_id is obtained through the BUY order.

    std::string query =
        "SELECT t.buy_order_id, t.sell_order_id, "
        "b.stock_id, t.execution_price, t.quantity "
        "FROM trades t "
        "JOIN orders b ON b.order_id = t.buy_order_id "
        "WHERE t.buy_order_id = " + std::to_string(orderId) +
        " OR t.sell_order_id = " + std::to_string(orderId) +
        " ORDER BY t.executed_at, t.trade_id";

    MYSQL_RES* raw = db.executeSelect(query);

    if (raw == nullptr) {
        throw std::runtime_error(
            "Could not retrieve trades: " + db.getLastError()
        );
    }

    std::unique_ptr<MYSQL_RES, decltype(&mysql_free_result)>
        result(raw, &mysql_free_result);

    std::vector<Trade> trades;

    MYSQL_ROW row;

    while ((row = mysql_fetch_row(result.get())) != nullptr) {

        if (!row[0] || !row[1] || !row[2] || !row[3] || !row[4]) {
            throw std::runtime_error("Invalid trade record");
        }

        trades.emplace_back(
            std::stoll(row[0]),
            std::stoll(row[1]),
            std::stoi(row[2]),
            decimalToPaise(row[3]),
            std::stoi(row[4])
        );
    }

    return trades;
}
