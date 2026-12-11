
#include "TradeSettlementRepository.h"

#include <memory>
#include <optional>
#include <string>
#include <stdexcept>
#include <limits>

namespace {

struct OrderDetails {
    int userId = 0;
    int stockId = 0;
    std::string side;
    std::string type;
    std::optional<long long> limitPricePaise;
    int remainingQuantity = 0;
    std::string status;
};


// Convert MySQL DECIMAL text into integer paise.

long long decimalToPaise(const char* value) {

    if (value == nullptr) {
        throw std::runtime_error("NULL monetary value");
    }

    std::string text(value);

    if (text.empty() || text[0] == '-') {
        throw std::runtime_error("Invalid monetary value");
    }

    std::size_t dot = text.find('.');

    std::string rupees =
        dot == std::string::npos ? text : text.substr(0, dot);

    std::string paise =
        dot == std::string::npos ? "" : text.substr(dot + 1);

    if (rupees.empty() || paise.size() > 2) {
        throw std::runtime_error("Invalid DECIMAL value");
    }

    for (char c : rupees) {
        if (c < '0' || c > '9') {
            throw std::runtime_error("Invalid rupee component");
        }
    }

    for (char c : paise) {
        if (c < '0' || c > '9') {
            throw std::runtime_error("Invalid paise component");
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

    if (r >
        (std::numeric_limits<long long>::max() - p) / 100) {

        throw std::overflow_error("Monetary value too large");
    }

    return r * 100 + p;
}


// Convert integer paise to an exact SQL DECIMAL string.

std::string paiseToDecimal(long long paise) {

    if (paise <= 0) {
        throw std::invalid_argument("Amount must be positive");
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


// Execute a statement and require exactly one affected row.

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
            "Could not check affected rows: " + db.getLastError()
        );
    }

    std::unique_ptr<MYSQL_RES, decltype(&mysql_free_result)>
        result(raw, &mysql_free_result);

    MYSQL_ROW row = mysql_fetch_row(result.get());

    if (row == nullptr || row[0] == nullptr ||
        std::stoll(row[0]) != 1) {

        throw std::runtime_error(errorMessage);
    }
}


// Load and lock both orders involved in a trade.

void loadOrders(
    DatabaseConnection& db,
    const Trade& trade,
    OrderDetails& buy,
    OrderDetails& sell
) {

    std::string query =
        "SELECT "
        "b.user_id, b.stock_id, b.side, b.order_type, "
        "b.limit_price, b.remaining_quantity, b.status, "
        "s.user_id, s.stock_id, s.side, s.order_type, "
        "s.limit_price, s.remaining_quantity, s.status "
        "FROM orders b "
        "JOIN orders s ON s.order_id = " +
        std::to_string(trade.getSellOrderId()) +
        " WHERE b.order_id = " +
        std::to_string(trade.getBuyOrderId()) +
        " FOR UPDATE";

    MYSQL_RES* raw = db.executeSelect(query);

    if (raw == nullptr) {
        throw std::runtime_error(
            "Could not load orders: " + db.getLastError()
        );
    }

    std::unique_ptr<MYSQL_RES, decltype(&mysql_free_result)>
        result(raw, &mysql_free_result);

    MYSQL_ROW row = mysql_fetch_row(result.get());

    if (row == nullptr) {
        throw std::runtime_error(
            "BUY or SELL order does not exist"
        );
    }

    for (int i = 0; i < 14; ++i) {
        if (i != 4 && i != 11 && row[i] == nullptr) {
            throw std::runtime_error("Invalid order database record");
        }
    }

    buy.userId = std::stoi(row[0]);
    buy.stockId = std::stoi(row[1]);
    buy.side = row[2];
    buy.type = row[3];

    if (row[4] != nullptr) {
        buy.limitPricePaise = decimalToPaise(row[4]);
    }

    buy.remainingQuantity = std::stoi(row[5]);
    buy.status = row[6];

    sell.userId = std::stoi(row[7]);
    sell.stockId = std::stoi(row[8]);
    sell.side = row[9];
    sell.type = row[10];

    if (row[11] != nullptr) {
        sell.limitPricePaise = decimalToPaise(row[11]);
    }

    sell.remainingQuantity = std::stoi(row[12]);
    sell.status = row[13];
}


// Update an order after an executed trade.
//
// IMPORTANT: Set status BEFORE changing remaining_quantity.
// MySQL evaluates single-table UPDATE assignments from left to right.

void updateOrder(
    DatabaseConnection& db,
    long long orderId,
    int executedQuantity
) {

    std::string quantity = std::to_string(executedQuantity);

    std::string query =
        "UPDATE orders SET "

        // Evaluate against the OLD remaining_quantity first.
        "status = CASE "
        "WHEN remaining_quantity = " + quantity +
        " THEN 'FILLED' "
        "ELSE 'PARTIALLY_FILLED' END, "

        // Then reduce the quantity.
        "remaining_quantity = remaining_quantity - " +
        quantity +

        " WHERE order_id = " + std::to_string(orderId) +
        " AND remaining_quantity >= " + quantity +
        " AND status IN ('PENDING', 'PARTIALLY_FILLED')";

    executeAndRequireOne(
        db,
        query,
        "Could not update order quantity and status"
    );
}


// Get the ID generated by the most recent INSERT.

long long getLastInsertId(DatabaseConnection& db) {

    MYSQL_RES* raw = db.executeSelect("SELECT LAST_INSERT_ID()");

    if (raw == nullptr) {
        throw std::runtime_error(db.getLastError());
    }

    std::unique_ptr<MYSQL_RES, decltype(&mysql_free_result)>
        result(raw, &mysql_free_result);

    MYSQL_ROW row = mysql_fetch_row(result.get());

    if (row == nullptr || row[0] == nullptr) {
        throw std::runtime_error("Could not get inserted trade ID");
    }

    return std::stoll(row[0]);
}

}


// Settle all trades from an incoming order.

void TradeSettlementRepository::settleAll(
    DatabaseConnection& db,
    const std::vector<Trade>& trades
) const {

    if (!db.isConnected()) {
        throw std::runtime_error("Database is not connected");
    }

    if (!db.isTransactionActive()) {
        throw std::runtime_error(
            "settleAll requires an active database transaction"
        );
    }

    for (const Trade& trade : trades) {

        int stockId = trade.getStockId();
        int quantity = trade.getQuantity();

        long long executionPrice =
            trade.getExecutionPricePaise();

        if (trade.getBuyOrderId() <= 0 ||
            trade.getSellOrderId() <= 0 ||
            trade.getBuyOrderId() == trade.getSellOrderId() ||
            stockId <= 0 ||
            quantity <= 0 ||
            executionPrice <= 0) {

            throw std::runtime_error("Invalid trade information");
        }


        // Lock and retrieve the corresponding orders.

        OrderDetails buy;
        OrderDetails sell;

        loadOrders(db, trade, buy, sell);


        // Validate order identities.

        if (buy.side != "BUY" ||
            sell.side != "SELL" ||
            buy.stockId != stockId ||
            sell.stockId != stockId ||
            buy.userId == sell.userId) {

            throw std::runtime_error(
                "BUY/SELL order validation failed"
            );
        }


        // Current account settlement requires
        // a limit BUY order with previously reserved funds.

        if (buy.type != "LIMIT" ||
            !buy.limitPricePaise.has_value()) {

            throw std::runtime_error(
                "Only reserved limit BUY orders are supported"
            );
        }


        // Both orders must still be active.

        if ((buy.status != "PENDING" &&
             buy.status != "PARTIALLY_FILLED") ||
            (sell.status != "PENDING" &&
             sell.status != "PARTIALLY_FILLED")) {

            throw std::runtime_error(
                "One of the orders is not active"
            );
        }


        // Validate remaining quantities.

        if (quantity > buy.remainingQuantity ||
            quantity > sell.remainingQuantity) {

            throw std::runtime_error(
                "Trade exceeds remaining order quantity"
            );
        }


        // Verify the execution price is within both limits.

        long long buyPrice = *buy.limitPricePaise;

        if (executionPrice > buyPrice) {
            throw std::runtime_error(
                "Execution price exceeds BUY limit"
            );
        }

        if (sell.limitPricePaise.has_value() &&
            executionPrice < *sell.limitPricePaise) {

            throw std::runtime_error(
                "Execution price is below SELL limit"
            );
        }


        // Calculate reserved and actual amounts safely.

        if (buyPrice >
                std::numeric_limits<long long>::max() / quantity ||
            executionPrice >
                std::numeric_limits<long long>::max() / quantity) {

            throw std::overflow_error("Trade value is too large");
        }

        long long reservedCost = buyPrice * quantity;
        long long actualCost = executionPrice * quantity;

        std::string reservedAmount =
            paiseToDecimal(reservedCost);

        std::string actualAmount =
            paiseToDecimal(actualCost);


        // 1. Deduct actual money from buyer and release
        // the reservation for the executed quantity.

        std::string buyerUpdate =
            "UPDATE users SET "
            "balance = balance - " + actualAmount +
            ", reserved_balance = reserved_balance - " +
            reservedAmount +
            " WHERE user_id = " + std::to_string(buy.userId) +
            " AND balance >= " + actualAmount +
            " AND reserved_balance >= " + reservedAmount;

        executeAndRequireOne(
            db,
            buyerUpdate,
            "Buyer balance or reservation is insufficient"
        );


        // 2. Credit seller.

        std::string sellerUpdate =
            "UPDATE users SET balance = balance + " +
            actualAmount +
            " WHERE user_id = " + std::to_string(sell.userId);

        executeAndRequireOne(
            db,
            sellerUpdate,
            "Could not credit seller balance"
        );


        // 3. Add purchased shares to buyer's holdings.
        // Recalculate weighted average purchase price.

        std::string price = paiseToDecimal(executionPrice);

        std::string buyerHoldingUpdate =
            "INSERT INTO holdings "
            "(user_id, stock_id, quantity, reserved_quantity, average_price) "
            "VALUES (" +
            std::to_string(buy.userId) + ", " +
            std::to_string(stockId) + ", " +
            std::to_string(quantity) + ", 0, " +
            price + ") "
            "ON DUPLICATE KEY UPDATE "
            "average_price = ROUND(("
            "(quantity * average_price) + "
            "(VALUES(quantity) * VALUES(average_price))"
            ") / (quantity + VALUES(quantity)), 2), "
            "quantity = quantity + VALUES(quantity)";

        if (!db.execute(buyerHoldingUpdate)) {
            throw std::runtime_error(
                "Could not update buyer holdings: " +
                db.getLastError()
            );
        }


        // 4. Remove executed shares and reservations
        // from seller's holdings.

        std::string sellerHoldingUpdate =
            "UPDATE holdings SET "
            "average_price = CASE "
            "WHEN quantity = " + std::to_string(quantity) +
            " THEN 0.00 ELSE average_price END, "
            "quantity = quantity - " + std::to_string(quantity) +
            ", reserved_quantity = reserved_quantity - " +
            std::to_string(quantity) +
            " WHERE user_id = " + std::to_string(sell.userId) +
            " AND stock_id = " + std::to_string(stockId) +
            " AND quantity >= " + std::to_string(quantity) +
            " AND reserved_quantity >= " + std::to_string(quantity);

        executeAndRequireOne(
            db,
            sellerHoldingUpdate,
            "Seller does not have enough reserved shares"
        );


        // 5. Update BUY order.

        updateOrder(
            db,
            trade.getBuyOrderId(),
            quantity
        );


        // 6. Update SELL order.

        updateOrder(
            db,
            trade.getSellOrderId(),
            quantity
        );


        // 7. Insert executed trade.

        std::string tradeInsert =
            "INSERT INTO trades "
            "(buy_order_id, sell_order_id, execution_price, quantity) "
            "VALUES (" +
            std::to_string(trade.getBuyOrderId()) + ", " +
            std::to_string(trade.getSellOrderId()) + ", " +
            price + ", " +
            std::to_string(quantity) + ")";

        if (!db.execute(tradeInsert)) {
            throw std::runtime_error(
                "Could not insert trade: " + db.getLastError()
            );
        }

        long long tradeId = getLastInsertId(db);


        // 8. Insert BUY and SELL ledger entries.

        std::string ledgerInsert =
            "INSERT INTO transactions "
            "(user_id, type, amount, reference_id) VALUES (" +
            std::to_string(buy.userId) + ", 'BUY', " +
            actualAmount + ", " +
            std::to_string(tradeId) + "), (" +
            std::to_string(sell.userId) + ", 'SELL', " +
            actualAmount + ", " +
            std::to_string(tradeId) + ")";

        if (!db.execute(ledgerInsert)) {
            throw std::runtime_error(
                "Could not create transaction ledger entries: " +
                db.getLastError()
            );
        }
    }
}
