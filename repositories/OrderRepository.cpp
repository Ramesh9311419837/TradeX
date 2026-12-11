#include "OrderRepository.h"
#include "LimitOrder.h"

#include <mysql.h>

#include <climits>
#include <memory>
#include <string>
#include <stdexcept>
#include <limits>
#include <utility>


namespace {

// Convert integer paise to an exact SQL DECIMAL string.
std::string paiseToDecimal(long long paise) {

    if (paise < 0) {
        throw std::invalid_argument("Negative price is invalid");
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


// Parse a database integer safely.
bool parseLongLong(
    const char* value,
    long long& result
) {

    if (value == nullptr) {
        return false;
    }

    try {

        std::string text(value);

        if (text.empty()) {
            return false;
        }

        std::size_t position = 0;

        long long parsed = std::stoll(text, &position);

        if (position != text.size()) {
            return false;
        }

        result = parsed;

        return true;
    }
    catch (...) {
        return false;
    }
}


// Parse an integer that must fit into C++ int.
bool parseInt(
    const char* value,
    int& result
) {

    long long parsed = 0;

    if (!parseLongLong(value, parsed)) {
        return false;
    }

    if (parsed < INT_MIN || parsed > INT_MAX) {
        return false;
    }

    result = static_cast<int>(parsed);

    return true;
}


// Convert MySQL DECIMAL price into integer paise.
// Example: "3500.25" becomes 350025.
bool decimalToPaise(
    const char* value,
    long long& paise
) {

    if (value == nullptr) {
        return false;
    }

    try {

        std::string text(value);

        if (text.empty() || text[0] == '-') {
            return false;
        }

        std::size_t dotPosition = text.find('.');

        std::string wholePart;
        std::string fractionalPart;

        if (dotPosition == std::string::npos) {

            wholePart = text;
            fractionalPart = "00";
        }
        else {

            wholePart = text.substr(0, dotPosition);
            fractionalPart = text.substr(dotPosition + 1);

            if (text.find('.', dotPosition + 1) != std::string::npos) {
                return false;
            }
        }

        if (wholePart.empty()) {
            wholePart = "0";
        }

        if (fractionalPart.size() > 2) {
            return false;
        }

        for (char ch : wholePart) {

            if (ch < '0' || ch > '9') {
                return false;
            }
        }

        for (char ch : fractionalPart) {

            if (ch < '0' || ch > '9') {
                return false;
            }
        }

        while (fractionalPart.size() < 2) {
            fractionalPart += "0";
        }

        long long wholeValue = std::stoll(wholePart);
        long long fractionalValue = std::stoll(fractionalPart);

        if (wholeValue < 0) {
            return false;
        }

        if (wholeValue > (LLONG_MAX - fractionalValue) / 100) {
            return false;
        }

        paise = wholeValue * 100 + fractionalValue;

        return paise > 0;
    }
    catch (...) {
        return false;
    }
}

}


// Save a new order

bool OrderRepository::save(
    DatabaseConnection& db,
    const Order& order
) const {

    if (!db.isConnected()) {
        return false;
    }

    if (order.getOrderId() <= 0 ||
        order.getUserId() <= 0 ||
        order.getStockId() <= 0 ||
        order.getQuantity() <= 0) {

        return false;
    }

    std::string priceValue = "NULL";

    if (order.getType() == OrderType::LIMIT) {

        auto price = order.getLimitPricePaise();

        if (!price.has_value() || *price <= 0) {
            return false;
        }

        priceValue = paiseToDecimal(*price);
    }

    std::string query =
        "INSERT INTO orders "
        "(order_id, user_id, stock_id, side, order_type, "
        "limit_price, quantity, remaining_quantity, status) VALUES ("
        + std::to_string(order.getOrderId()) + ", "
        + std::to_string(order.getUserId()) + ", "
        + std::to_string(order.getStockId()) + ", '"
        + toString(order.getSide()) + "', '"
        + toString(order.getType()) + "', "
        + priceValue + ", "
        + std::to_string(order.getQuantity()) + ", "
        + std::to_string(order.getRemainingQuantity()) + ", '"
        + toString(order.getStatus()) + "')";

    return db.execute(query);
}


// Update order quantity and status after execution/cancellation

bool OrderRepository::update(
    DatabaseConnection& db,
    const Order& order
) const {

    if (!db.isConnected() || order.getOrderId() <= 0) {
        return false;
    }

    std::string query =
        "UPDATE orders SET remaining_quantity = "
        + std::to_string(order.getRemainingQuantity())
        + ", status = '"
        + toString(order.getStatus())
        + "' WHERE order_id = "
        + std::to_string(order.getOrderId());

    return db.execute(query);
}


// Load active limit orders belonging to one stock.

bool OrderRepository::loadActiveLimitOrders(
    DatabaseConnection& db,
    int stockId,
    std::vector<std::shared_ptr<Order>>& orders
) const {

    orders.clear();

    if (!db.isConnected() || stockId <= 0) {
        return false;
    }

    std::string query =
        "SELECT "
        "order_id, "
        "user_id, "
        "stock_id, "
        "side, "
        "limit_price, "
        "quantity, "
        "remaining_quantity, "
        "status "
        "FROM orders "
        "WHERE stock_id = " + std::to_string(stockId) +
        " AND order_type = 'LIMIT' "
        "AND status IN ('PENDING', 'PARTIALLY_FILLED') "
        "AND remaining_quantity > 0 "
        "ORDER BY created_at ASC, order_id ASC";

    MYSQL_RES* rawResult = db.executeSelect(query);

    if (rawResult == nullptr) {
        return false;
    }

    std::unique_ptr<MYSQL_RES, decltype(&mysql_free_result)>
        result(rawResult, &mysql_free_result);

    std::vector<std::shared_ptr<Order>> loadedOrders;

    // Reconstruct arrival sequence from database order.
    std::uint64_t sequenceNumber = 1;

    try {

        MYSQL_ROW row;

        while ((row = mysql_fetch_row(result.get())) != nullptr) {

            long long orderId = 0;
            long long limitPricePaise = 0;

            int userId = 0;
            int databaseStockId = 0;
            int quantity = 0;
            int remainingQuantity = 0;

            if (!parseLongLong(row[0], orderId) ||
                !parseInt(row[1], userId) ||
                !parseInt(row[2], databaseStockId) ||
                !decimalToPaise(row[4], limitPricePaise) ||
                !parseInt(row[5], quantity) ||
                !parseInt(row[6], remainingQuantity)) {

                orders.clear();
                return false;
            }

            if (orderId <= 0 ||
                userId <= 0 ||
                databaseStockId != stockId ||
                quantity <= 0 ||
                remainingQuantity <= 0 ||
                remainingQuantity > quantity) {

                orders.clear();
                return false;
            }

            OrderSide side;

            std::string sideText(row[3] == nullptr ? "" : row[3]);

            if (sideText == "BUY") {
                side = OrderSide::BUY;
            }
            else if (sideText == "SELL") {
                side = OrderSide::SELL;
            }
            else {
                orders.clear();
                return false;
            }

            std::string statusText(row[7] == nullptr ? "" : row[7]);

            int filledQuantity = quantity - remainingQuantity;

            if (statusText == "PENDING") {

                if (filledQuantity != 0) {
                    orders.clear();
                    return false;
                }
            }
            else if (statusText == "PARTIALLY_FILLED") {

                if (filledQuantity <= 0) {
                    orders.clear();
                    return false;
                }
            }
            else {

                orders.clear();
                return false;
            }

            if (sequenceNumber == 0) {
                orders.clear();
                return false;
            }

            // Construct the original order.
            auto order = std::make_shared<LimitOrder>(
                orderId,
                userId,
                databaseStockId,
                side,
                quantity,
                limitPricePaise,
                sequenceNumber
            );

            // Reapply its historical fills.
            // This restores remaining quantity and status.
            if (filledQuantity > 0) {

                if (!order->fill(filledQuantity)) {
                    orders.clear();
                    return false;
                }
            }

            loadedOrders.push_back(order);

            ++sequenceNumber;
        }
    }
    catch (...) {

        orders.clear();
        return false;
    }

    orders = std::move(loadedOrders);

    return true;
}