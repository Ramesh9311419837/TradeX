#include "PersistentTradingService.h"

#include "MatchingEngine.h"
#include "LimitOrder.h"
#include "MarketOrder.h"

#include <mysql.h>

#include <memory>
#include <string>
#include <stdexcept>
#include <limits>
#include <cstdint>


namespace {


// ---------------------------------------------------------
// Money conversion
// ---------------------------------------------------------

std::string paiseToDecimal(long long paise) {

    if (paise < 0) {
        throw std::invalid_argument("Negative monetary value");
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
        dot == std::string::npos
        ? text
        : text.substr(0, dot);

    std::string fraction =
        dot == std::string::npos
        ? ""
        : text.substr(dot + 1);

    if (rupees.empty() || fraction.size() > 2) {
        throw std::runtime_error("Invalid DECIMAL value");
    }

    for (char c : rupees) {
        if (c < '0' || c > '9') {
            throw std::runtime_error("Invalid rupee component");
        }
    }

    for (char c : fraction) {
        if (c < '0' || c > '9') {
            throw std::runtime_error("Invalid paise component");
        }
    }

    long long rupeeValue = std::stoll(rupees);

    long long paiseValue = 0;

    if (fraction.size() == 1) {
        paiseValue = (fraction[0] - '0') * 10;
    }
    else if (fraction.size() == 2) {
        paiseValue =
            (fraction[0] - '0') * 10 +
            (fraction[1] - '0');
    }

    if (rupeeValue >
        (std::numeric_limits<long long>::max() - paiseValue) / 100) {

        throw std::overflow_error("Monetary value too large");
    }

    return rupeeValue * 100 + paiseValue;
}


long long calculateAmount(
    long long pricePaise,
    int quantity
) {

    if (pricePaise <= 0 || quantity <= 0) {
        throw std::invalid_argument("Invalid price or quantity");
    }

    if (pricePaise >
        std::numeric_limits<long long>::max() / quantity) {

        throw std::overflow_error("Order amount is too large");
    }

    return pricePaise * quantity;
}


// ---------------------------------------------------------
// Execute SQL and require exactly one affected row.
// ---------------------------------------------------------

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

    if (row == nullptr ||
        row[0] == nullptr ||
        std::stoll(row[0]) != 1) {

        throw std::runtime_error(errorMessage);
    }
}


// ---------------------------------------------------------
// Lock the stock row.
// Serializes trading operations for the same stock.
// ---------------------------------------------------------

void lockStock(
    DatabaseConnection& db,
    int stockId
) {

    std::string query =
        "SELECT stock_id FROM stocks WHERE stock_id = " +
        std::to_string(stockId) +
        " FOR UPDATE";

    MYSQL_RES* raw = db.executeSelect(query);

    if (raw == nullptr) {
        throw std::runtime_error(
            "Could not lock stock: " + db.getLastError()
        );
    }

    std::unique_ptr<MYSQL_RES, decltype(&mysql_free_result)>
        result(raw, &mysql_free_result);

    if (mysql_fetch_row(result.get()) == nullptr) {
        throw std::runtime_error("Stock does not exist");
    }
}


// ---------------------------------------------------------
// Get the automatically generated order ID.
// ---------------------------------------------------------

long long getLastInsertId(DatabaseConnection& db) {

    MYSQL_RES* raw =
        db.executeSelect("SELECT LAST_INSERT_ID()");

    if (raw == nullptr) {
        throw std::runtime_error(
            "Could not retrieve order ID: " + db.getLastError()
        );
    }

    std::unique_ptr<MYSQL_RES, decltype(&mysql_free_result)>
        result(raw, &mysql_free_result);

    MYSQL_ROW row = mysql_fetch_row(result.get());

    if (row == nullptr || row[0] == nullptr) {
        throw std::runtime_error("Could not retrieve order ID");
    }

    long long orderId = std::stoll(row[0]);

    if (orderId <= 0) {
        throw std::runtime_error("Invalid generated order ID");
    }

    return orderId;
}


// ---------------------------------------------------------
// Reserve BUY order funds.
// ---------------------------------------------------------

void reserveBuyerFunds(
    DatabaseConnection& db,
    int userId,
    long long amountPaise
) {

    std::string amount = paiseToDecimal(amountPaise);

    std::string query =
        "UPDATE users SET "
        "reserved_balance = reserved_balance + " + amount +
        " WHERE user_id = " + std::to_string(userId) +
        " AND balance - reserved_balance >= " + amount;

    executeAndRequireOne(
        db,
        query,
        "Insufficient available buyer balance"
    );
}


// ---------------------------------------------------------
// Reserve SELL order shares.
// ---------------------------------------------------------

void reserveSellerShares(
    DatabaseConnection& db,
    int userId,
    int stockId,
    int quantity
) {

    std::string query =
        "UPDATE holdings SET "
        "reserved_quantity = reserved_quantity + " +
        std::to_string(quantity) +
        " WHERE user_id = " + std::to_string(userId) +
        " AND stock_id = " + std::to_string(stockId) +
        " AND quantity - reserved_quantity >= " +
        std::to_string(quantity);

    executeAndRequireOne(
        db,
        query,
        "Insufficient available shares"
    );
}


// ---------------------------------------------------------
// Release unfilled SELL shares.
// Used when a MARKET SELL has an unfilled remainder.
// ---------------------------------------------------------

void releaseSellerShares(
    DatabaseConnection& db,
    int userId,
    int stockId,
    int quantity
) {

    if (quantity <= 0) {
        return;
    }

    std::string query =
        "UPDATE holdings SET "
        "reserved_quantity = reserved_quantity - " +
        std::to_string(quantity) +
        " WHERE user_id = " + std::to_string(userId) +
        " AND stock_id = " + std::to_string(stockId) +
        " AND reserved_quantity >= " + std::to_string(quantity);

    executeAndRequireOne(
        db,
        query,
        "Could not release unfilled SELL reservation"
    );
}


// ---------------------------------------------------------
// Release unused BUY funds during cancellation.
// ---------------------------------------------------------

void releaseBuyerFunds(
    DatabaseConnection& db,
    int userId,
    long long amountPaise
) {

    std::string amount = paiseToDecimal(amountPaise);

    std::string query =
        "UPDATE users SET "
        "reserved_balance = reserved_balance - " + amount +
        " WHERE user_id = " + std::to_string(userId) +
        " AND reserved_balance >= " + amount;

    executeAndRequireOne(
        db,
        query,
        "Could not release BUY reservation"
    );
}


// ---------------------------------------------------------
// Insert a new order without manually choosing its ID.
// ---------------------------------------------------------

long long insertNewOrder(
    DatabaseConnection& db,
    const OrderRequest& request
) {

    std::string priceValue = "NULL";

    if (request.type == OrderType::LIMIT) {

        priceValue = paiseToDecimal(
            *request.limitPricePaise
        );
    }

    std::string query =
        "INSERT INTO orders "
        "(user_id, stock_id, side, order_type, limit_price, "
        "quantity, remaining_quantity, status) VALUES ("
        + std::to_string(request.userId) + ", "
        + std::to_string(request.stockId) + ", '"
        + toString(request.side) + "', '"
        + toString(request.type) + "', "
        + priceValue + ", "
        + std::to_string(request.quantity) + ", "
        + std::to_string(request.quantity) + ", "
        "'PENDING')";

    if (!db.execute(query)) {
        throw std::runtime_error(
            "Could not insert order: " + db.getLastError()
        );
    }

    return getLastInsertId(db);
}


// ---------------------------------------------------------
// Read the stock ID before locking an order for cancellation.
// ---------------------------------------------------------

int findOrderStockId(
    DatabaseConnection& db,
    long long orderId
) {

    std::string query =
        "SELECT stock_id FROM orders WHERE order_id = " +
        std::to_string(orderId);

    MYSQL_RES* raw = db.executeSelect(query);

    if (raw == nullptr) {
        throw std::runtime_error(
            "Could not find order: " + db.getLastError()
        );
    }

    std::unique_ptr<MYSQL_RES, decltype(&mysql_free_result)>
        result(raw, &mysql_free_result);

    MYSQL_ROW row = mysql_fetch_row(result.get());

    if (row == nullptr || row[0] == nullptr) {
        throw std::runtime_error("Order does not exist");
    }

    int stockId = std::stoi(row[0]);

    if (stockId <= 0) {
        throw std::runtime_error("Invalid order stock ID");
    }

    return stockId;
}


// ---------------------------------------------------------
// Order information loaded under a row lock.
// ---------------------------------------------------------

struct LockedOrder {

    int userId = 0;
    int stockId = 0;

    std::string side;
    std::string type;
    std::string status;

    long long limitPricePaise = 0;

    int remainingQuantity = 0;
};


// ---------------------------------------------------------
// Load an order using SELECT FOR UPDATE.
// ---------------------------------------------------------

LockedOrder loadLockedOrder(
    DatabaseConnection& db,
    long long orderId
) {

    std::string query =
        "SELECT user_id, stock_id, side, order_type, "
        "limit_price, remaining_quantity, status "
        "FROM orders WHERE order_id = " +
        std::to_string(orderId) +
        " FOR UPDATE";

    MYSQL_RES* raw = db.executeSelect(query);

    if (raw == nullptr) {
        throw std::runtime_error(
            "Could not load order: " + db.getLastError()
        );
    }

    std::unique_ptr<MYSQL_RES, decltype(&mysql_free_result)>
        result(raw, &mysql_free_result);

    MYSQL_ROW row = mysql_fetch_row(result.get());

    if (row == nullptr) {
        throw std::runtime_error("Order does not exist");
    }

    for (int i = 0; i < 7; ++i) {

        if (i != 4 && row[i] == nullptr) {
            throw std::runtime_error("Invalid order record");
        }
    }

    LockedOrder order;

    order.userId = std::stoi(row[0]);
    order.stockId = std::stoi(row[1]);
    order.side = row[2];
    order.type = row[3];

    if (row[4] != nullptr) {
        order.limitPricePaise = decimalToPaise(row[4]);
    }

    order.remainingQuantity = std::stoi(row[5]);
    order.status = row[6];

    return order;
}


// ---------------------------------------------------------
// Validate the incoming order request.
// ---------------------------------------------------------

void validateRequest(const OrderRequest& request) {

    if (request.userId <= 0 ||
        request.stockId <= 0 ||
        request.quantity <= 0) {

        throw std::invalid_argument(
            "Invalid user, stock or quantity"
        );
    }

    if (request.type == OrderType::LIMIT) {

        if (!request.limitPricePaise.has_value() ||
            *request.limitPricePaise <= 0) {

            throw std::invalid_argument(
                "LIMIT order requires a positive limit price"
            );
        }
    }
    else {

        if (request.limitPricePaise.has_value()) {
            throw std::invalid_argument(
                "MARKET order must not contain a limit price"
            );
        }
    }

    // Current settlement implementation requires a
    // reserved limit BUY order.
    if (request.side == OrderSide::BUY &&
        request.type == OrderType::MARKET) {

        throw std::invalid_argument(
            "MARKET BUY is not supported yet"
        );
    }
}


} // namespace


// =========================================================
// PersistentTradingService
// =========================================================

PersistentTradingService::PersistentTradingService(
    DatabaseConnection& database
)
    : db(database) {
}


// ---------------------------------------------------------
// Recover an order book without taking the service mutex.
// Caller must already hold serviceMutex.
// ---------------------------------------------------------

bool PersistentTradingService::recoverOrderBookUnlocked(
    int stockId,
    MatchingEngine& engine,
    std::string& errorMessage
) {

    if (!db.isConnected()) {
        errorMessage = "Database is not connected";
        return false;
    }

    if (stockId <= 0) {
        errorMessage = "Invalid stock ID";
        return false;
    }

    std::vector<std::shared_ptr<Order>> activeOrders;

    if (!orderRepository.loadActiveLimitOrders(
            db,
            stockId,
            activeOrders)) {

        errorMessage =
            "Could not load active orders: " + db.getLastError();

        return false;
    }

    if (!engine.restoreOrders(activeOrders)) {

        errorMessage =
            "Matching engine rejected recovered orders";

        return false;
    }

    return true;
}


// ---------------------------------------------------------
// Public order-book recovery.
// ---------------------------------------------------------

bool PersistentTradingService::recoverOrderBook(
    int stockId,
    MatchingEngine& engine,
    std::string& errorMessage
) {

    std::lock_guard<std::mutex> lock(serviceMutex);

    errorMessage.clear();

    return recoverOrderBookUnlocked(
        stockId,
        engine,
        errorMessage
    );
}


// =========================================================
// PLACE ORDER
// =========================================================

OrderSubmissionResult PersistentTradingService::placeOrder(
    const OrderRequest& request
) {

    std::lock_guard<std::mutex> lock(serviceMutex);

    OrderSubmissionResult result;

    bool transactionStarted = false;

    try {

        if (!db.isConnected()) {
            throw std::runtime_error("Database is not connected");
        }

        validateRequest(request);

        // 1. Start the database transaction.

        if (!db.beginTransaction()) {
            throw std::runtime_error(
                "Could not begin transaction: " + db.getLastError()
            );
        }

        transactionStarted = true;


        // 2. Lock the stock row.
        // This serializes trading operations for this stock.

        lockStock(db, request.stockId);


        // 3. Rebuild the current order book from MySQL.

        MatchingEngine engine(request.stockId);

        std::string recoveryError;

        if (!recoverOrderBookUnlocked(
                request.stockId,
                engine,
                recoveryError)) {

            throw std::runtime_error(recoveryError);
        }


        // 4. Reserve buyer funds or seller shares.

        if (request.side == OrderSide::BUY) {

            long long reservedAmount = calculateAmount(
                *request.limitPricePaise,
                request.quantity
            );

            reserveBuyerFunds(
                db,
                request.userId,
                reservedAmount
            );
        }
        else {

            reserveSellerShares(
                db,
                request.userId,
                request.stockId,
                request.quantity
            );
        }


        // 5. Insert a new order and obtain its generated ID.

        long long orderId = insertNewOrder(db, request);

        result.orderId = orderId;


        // 6. Construct the C++ order object.

        // Using the generated order ID as the sequence number
        // guarantees that the new order arrives after older IDs.

        std::uint64_t sequenceNumber =
            static_cast<std::uint64_t>(orderId);

        std::shared_ptr<Order> incoming;

        if (request.type == OrderType::LIMIT) {

            incoming = std::make_shared<LimitOrder>(
                orderId,
                request.userId,
                request.stockId,
                request.side,
                request.quantity,
                *request.limitPricePaise,
                sequenceNumber
            );
        }
        else {

            incoming = std::make_shared<MarketOrder>(
                orderId,
                request.userId,
                request.stockId,
                request.side,
                request.quantity,
                sequenceNumber
            );
        }


        // 7. Run the in-memory matching engine.

        // This engine is temporary. It is not published or reused
        // if the database transaction fails.

        std::vector<Trade> trades =
            engine.submitOrder(incoming);


        // 8. Persist all matched trades and settlement changes.

        if (!trades.empty()) {

            settlementRepository.settleAll(
                db,
                trades
            );
        }


        // 9. A MARKET SELL must cancel any unfilled remainder.
        // MatchingEngine already marks its in-memory remainder
        // as CANCELLED.

        if (request.type == OrderType::MARKET &&
            request.side == OrderSide::SELL &&
            incoming->getRemainingQuantity() > 0) {

            if (incoming->getStatus() != OrderStatus::CANCELLED) {
                throw std::runtime_error(
                    "MARKET SELL remainder was not cancelled"
                );
            }

            releaseSellerShares(
                db,
                request.userId,
                request.stockId,
                incoming->getRemainingQuantity()
            );
        }


        // 10. Persist the final state of the incoming order.

        if (!orderRepository.update(db, *incoming)) {

            throw std::runtime_error(
                "Could not persist final order state: " +
                db.getLastError()
            );
        }


        // 11. Commit every database operation together.

        if (!db.commit()) {

            throw std::runtime_error(
                "Database commit failed: " + db.getLastError()
            );
        }

        transactionStarted = false;


        // 12. Return the result only after successful commit.

        result.success = true;

        result.status = incoming->getStatus();

        result.remainingQuantity =
            incoming->getRemainingQuantity();

        result.trades = std::move(trades);

        result.message =
            "Order submitted and database settlement committed.";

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

        result.trades.clear();

        return result;
    }
}


// =========================================================
// CANCEL ORDER
// =========================================================

bool PersistentTradingService::cancelOrder(
    long long orderId,
    std::string& errorMessage
) {

    std::lock_guard<std::mutex> lock(serviceMutex);

    errorMessage.clear();

    bool transactionStarted = false;

    try {

        if (!db.isConnected()) {
            throw std::runtime_error("Database is not connected");
        }

        if (orderId <= 0) {
            throw std::invalid_argument("Invalid order ID");
        }


        // 1. Start the transaction.

        if (!db.beginTransaction()) {
            throw std::runtime_error(
                "Could not begin transaction: " + db.getLastError()
            );
        }

        transactionStarted = true;


        // 2. Find the stock ID.
        // This initial read is not a lock; the stock row is
        // locked before we lock the actual order.

        int stockId = findOrderStockId(db, orderId);


        // 3. Lock the stock to serialize matching/cancellation.

        lockStock(db, stockId);


        // 4. Load and lock the requested order.

        LockedOrder order = loadLockedOrder(db, orderId);


        // 5. Validate that it is an active limit order.

        if (order.status != "PENDING" &&
            order.status != "PARTIALLY_FILLED") {

            throw std::runtime_error(
                "Only active orders can be cancelled"
            );
        }

        if (order.type != "LIMIT") {
            throw std::runtime_error(
                "Only active LIMIT orders can be cancelled"
            );
        }

        if (order.remainingQuantity <= 0 ||
            order.limitPricePaise <= 0) {

            throw std::runtime_error(
                "Invalid remaining order quantity or price"
            );
        }


        // 6. Release the unfilled reservation.

        if (order.side == "BUY") {

            long long reservedAmount = calculateAmount(
                order.limitPricePaise,
                order.remainingQuantity
            );

            releaseBuyerFunds(
                db,
                order.userId,
                reservedAmount
            );
        }
        else if (order.side == "SELL") {

            releaseSellerShares(
                db,
                order.userId,
                order.stockId,
                order.remainingQuantity
            );
        }
        else {

            throw std::runtime_error("Invalid order side");
        }


        // 7. Mark the order as CANCELLED.

        std::string query =
            "UPDATE orders SET status = 'CANCELLED' "
            "WHERE order_id = " + std::to_string(orderId) +
            " AND remaining_quantity = " +
            std::to_string(order.remainingQuantity) +
            " AND status IN ('PENDING', 'PARTIALLY_FILLED')";

        executeAndRequireOne(
            db,
            query,
            "Could not cancel order"
        );


        // 8. Commit reservation release and cancellation together.

        if (!db.commit()) {

            throw std::runtime_error(
                "Cancellation commit failed: " + db.getLastError()
            );
        }

        transactionStarted = false;

        errorMessage = "Order cancelled successfully.";

        return true;
    }
    catch (const std::exception& error) {

        if (transactionStarted || db.isTransactionActive()) {

            if (!db.rollback()) {

                errorMessage =
                    std::string(error.what()) +
                    " | WARNING: rollback failed: " +
                    db.getLastError();
            }
            else {

                errorMessage = error.what();
            }
        }
        else {

            errorMessage = error.what();
        }

        return false;
    }
}