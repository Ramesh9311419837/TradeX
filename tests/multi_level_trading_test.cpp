
#include "DatabaseConnection.h"
#include "PersistentTradingService.h"

#include <mysql.h>

#include <iostream>
#include <string>
#include <memory>
#include <vector>
#include <tuple>
#include <chrono>
#include <stdexcept>


struct TradeRow {
    long long sellOrderId = 0;
    int quantity = 0;
    long long executionPricePaise = 0;
};


// ---------------------------------------------------------
// General SQL helpers
// ---------------------------------------------------------

bool executeSQL(
    DatabaseConnection& db,
    const std::string& query
) {
    if (!db.execute(query)) {
        std::cout << "SQL ERROR: " << db.getLastError() << '\n';
        return false;
    }

    return true;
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

    while (fraction.size() < 2) {
        fraction += "0";
    }

    long long r = std::stoll(rupees);
    long long p = fraction.empty() ? 0 : std::stoll(fraction);

    return r * 100 + p;
}


bool scalarCount(
    DatabaseConnection& db,
    const std::string& query,
    long long& count
) {

    MYSQL_RES* raw = db.executeSelect(query);

    if (raw == nullptr) {
        return false;
    }

    std::unique_ptr<MYSQL_RES, decltype(&mysql_free_result)>
        result(raw, &mysql_free_result);

    MYSQL_ROW row = mysql_fetch_row(result.get());

    if (row == nullptr || row[0] == nullptr) {
        return false;
    }

    count = std::stoll(row[0]);

    return true;
}


long long getLastInsertId(DatabaseConnection& db) {

    long long id = 0;

    if (!scalarCount(
            db,
            "SELECT LAST_INSERT_ID()",
            id)) {

        throw std::runtime_error(
            "Could not get generated ID: " + db.getLastError()
        );
    }

    return id;
}


// ---------------------------------------------------------
// Create temporary buyer, sellers, stock and holdings.
// ---------------------------------------------------------

bool createFixtures(
    DatabaseConnection& db,
    const std::string& suffix,
    int& buyerId,
    int sellerIds[3],
    int& stockId
) {

    if (!db.beginTransaction()) {
        return false;
    }

    try {

        std::string email =
            "mlbuyer_" + suffix + "@example.test";

        std::string query =
            "INSERT INTO users "
            "(name,email,password_hash,balance,reserved_balance) "
            "VALUES ('Multi Level Buyer','" +
            email +
            "','test_hash',1000.00,0.00)";

        if (!executeSQL(db, query)) {
            throw std::runtime_error("Could not create buyer");
        }

        buyerId = static_cast<int>(getLastInsertId(db));


        for (int i = 0; i < 3; ++i) {

            std::string sellerEmail =
                "mlseller" + std::to_string(i + 1) +
                "_" + suffix + "@example.test";

            query =
                "INSERT INTO users "
                "(name,email,password_hash,balance,reserved_balance) "
                "VALUES ('Multi Level Seller " +
                std::to_string(i + 1) +
                "','" + sellerEmail +
                "','test_hash',1000.00,0.00)";

            if (!executeSQL(db, query)) {
                throw std::runtime_error("Could not create seller");
            }

            sellerIds[i] =
                static_cast<int>(getLastInsertId(db));
        }


        // Short stock symbol compatible with a small VARCHAR column.
        std::string symbol = "ML" + suffix;

        query =
            "INSERT INTO stocks "
            "(symbol,company_name,current_price) "
            "VALUES ('" + symbol +
            "','TradeX Multi Level Test Stock',100.00)";

        if (!executeSQL(db, query)) {
            throw std::runtime_error("Could not create test stock");
        }

        stockId = static_cast<int>(getLastInsertId(db));


        // Each seller starts with 10 shares at average cost INR 90.
        for (int i = 0; i < 3; ++i) {

            query =
                "INSERT INTO holdings "
                "(user_id,stock_id,quantity,reserved_quantity,average_price) "
                "VALUES (" +
                std::to_string(sellerIds[i]) + "," +
                std::to_string(stockId) +
                ",10,0,90.00)";

            if (!executeSQL(db, query)) {
                throw std::runtime_error("Could not create seller holding");
            }
        }


        if (!db.commit()) {
            throw std::runtime_error("Could not commit fixtures");
        }

        std::cout << "Temporary buyer, three sellers and stock created.\n";

        return true;
    }
    catch (const std::exception& error) {

        std::cout << "Fixture error: "
                  << error.what() << '\n';

        if (db.isTransactionActive()) {
            db.rollback();
        }

        return false;
    }
}


// ---------------------------------------------------------
// Read user account balances.
// ---------------------------------------------------------

bool readAccount(
    DatabaseConnection& db,
    int userId,
    long long& balance,
    long long& reserved
) {

    std::string query =
        "SELECT balance,reserved_balance FROM users "
        "WHERE user_id = " + std::to_string(userId);

    MYSQL_RES* raw = db.executeSelect(query);

    if (!raw) {
        return false;
    }

    std::unique_ptr<MYSQL_RES, decltype(&mysql_free_result)>
        result(raw, &mysql_free_result);

    MYSQL_ROW row = mysql_fetch_row(result.get());

    if (!row) {
        return false;
    }

    balance = decimalToPaise(row[0]);
    reserved = decimalToPaise(row[1]);

    return true;
}


// ---------------------------------------------------------
// Read holdings.
// ---------------------------------------------------------

bool readHolding(
    DatabaseConnection& db,
    int userId,
    int stockId,
    int& quantity,
    int& reserved,
    long long& averagePrice
) {

    std::string query =
        "SELECT quantity,reserved_quantity,average_price "
        "FROM holdings WHERE user_id = " +
        std::to_string(userId) +
        " AND stock_id = " +
        std::to_string(stockId);

    MYSQL_RES* raw = db.executeSelect(query);

    if (!raw) {
        return false;
    }

    std::unique_ptr<MYSQL_RES, decltype(&mysql_free_result)>
        result(raw, &mysql_free_result);

    MYSQL_ROW row = mysql_fetch_row(result.get());

    if (!row) {
        return false;
    }

    quantity = std::stoi(row[0]);
    reserved = std::stoi(row[1]);
    averagePrice = decimalToPaise(row[2]);

    return true;
}


// ---------------------------------------------------------
// Read order status.
// ---------------------------------------------------------

bool readOrder(
    DatabaseConnection& db,
    long long orderId,
    std::string& status,
    int& remaining
) {

    std::string query =
        "SELECT status,remaining_quantity FROM orders "
        "WHERE order_id = " + std::to_string(orderId);

    MYSQL_RES* raw = db.executeSelect(query);

    if (!raw) {
        return false;
    }

    std::unique_ptr<MYSQL_RES, decltype(&mysql_free_result)>
        result(raw, &mysql_free_result);

    MYSQL_ROW row = mysql_fetch_row(result.get());

    if (!row) {
        return false;
    }

    status = row[0];
    remaining = std::stoi(row[1]);

    return true;
}


// ---------------------------------------------------------
// Check if an order exists.
// ---------------------------------------------------------

bool orderExists(
    DatabaseConnection& db,
    long long orderId
) {

    long long count = 0;

    return scalarCount(
        db,
        "SELECT COUNT(*) FROM orders WHERE order_id = " +
        std::to_string(orderId),
        count
    ) && count == 1;
}


// ---------------------------------------------------------
// Read all trades generated by one incoming BUY order.
// ---------------------------------------------------------

bool readTradesForBuy(
    DatabaseConnection& db,
    long long buyOrderId,
    std::vector<TradeRow>& trades
) {

    trades.clear();

    std::string query =
        "SELECT sell_order_id,quantity,execution_price "
        "FROM trades WHERE buy_order_id = " +
        std::to_string(buyOrderId) +
        " ORDER BY trade_id ASC";

    MYSQL_RES* raw = db.executeSelect(query);

    if (!raw) {
        return false;
    }

    std::unique_ptr<MYSQL_RES, decltype(&mysql_free_result)>
        result(raw, &mysql_free_result);

    MYSQL_ROW row;

    while ((row = mysql_fetch_row(result.get())) != nullptr) {

        TradeRow trade;

        trade.sellOrderId = std::stoll(row[0]);
        trade.quantity = std::stoi(row[1]);
        trade.executionPricePaise = decimalToPaise(row[2]);

        trades.push_back(trade);
    }

    return true;
}


// ---------------------------------------------------------
// Place a SELL order using the persistent service.
// ---------------------------------------------------------

long long placeSellOrder(
    PersistentTradingService& service,
    int userId,
    int stockId,
    int quantity,
    long long pricePaise
) {

    OrderRequest request;

    request.userId = userId;
    request.stockId = stockId;
    request.side = OrderSide::SELL;
    request.type = OrderType::LIMIT;
    request.quantity = quantity;
    request.limitPricePaise = pricePaise;

    OrderSubmissionResult result = service.placeOrder(request);

    if (!result.success) {
        throw std::runtime_error(
            "SELL order failed: " + result.message
        );
    }

    if (!result.trades.empty()) {
        throw std::runtime_error(
            "Unexpected trade while placing resting SELL order"
        );
    }

    if (result.remainingQuantity != quantity) {
        throw std::runtime_error(
            "SELL order did not remain fully open"
        );
    }

    return result.orderId;
}


// ---------------------------------------------------------
// Verify seller balances and holdings after a failed match.
// ---------------------------------------------------------

bool verifyRollback(
    DatabaseConnection& db,
    int buyerId,
    int sellerIds[3],
    int stockId,
    long long failedBuyId
) {

    long long balance = 0;
    long long reservedMoney = 0;

    if (!readAccount(
            db, buyerId, balance, reservedMoney)) {
        return false;
    }

    if (balance != 100000 || reservedMoney != 0) {
        std::cout << "Buyer wallet was not rolled back.\n";
        return false;
    }

    long long buyerHoldingCount = 0;

    if (!scalarCount(
            db,
            "SELECT COUNT(*) FROM holdings WHERE user_id = " +
            std::to_string(buyerId) +
            " AND stock_id = " + std::to_string(stockId),
            buyerHoldingCount)) {
        return false;
    }

    if (buyerHoldingCount != 0) {
        std::cout << "Buyer holding unexpectedly exists.\n";
        return false;
    }

    if (failedBuyId > 0 && orderExists(db, failedBuyId)) {
        std::cout << "Failed BUY order still exists.\n";
        return false;
    }

    for (int i = 0; i < 3; ++i) {

        if (!readAccount(
                db, sellerIds[i], balance, reservedMoney)) {
            return false;
        }

        if (balance != 100000 || reservedMoney != 0) {
            std::cout << "Seller balance changed after rollback.\n";
            return false;
        }

        int quantity = 0;
        int reservedShares = 0;
        long long averagePrice = 0;

        if (!readHolding(
                db,
                sellerIds[i],
                stockId,
                quantity,
                reservedShares,
                averagePrice)) {
            return false;
        }

        int expectedReservation = (i == 2) ? 0 : (i == 0 ? 2 : 3);

        if (quantity != 10 ||
            reservedShares != expectedReservation ||
            averagePrice != 9000) {
            std::cout << "Seller holding changed after rollback.\n";
            return false;
        }
    }

    long long tradeCount = 0;

    if (!scalarCount(
            db,
            "SELECT COUNT(*) FROM trades WHERE buy_order_id = " +
            std::to_string(failedBuyId),
            tradeCount)) {
        return false;
    }

    if (tradeCount != 0) {
        std::cout << "Trade records survived rollback.\n";
        return false;
    }

    return true;
}


// ---------------------------------------------------------
// Cleanup all records belonging to the temporary users.
// ---------------------------------------------------------

bool cleanupFixtures(
    DatabaseConnection& db,
    int buyerId,
    int sellerIds[3],
    int stockId
) {

    if (!db.beginTransaction()) {
        return false;
    }

    try {

        std::string users =
            "user_id IN (" +
            std::to_string(buyerId) + "," +
            std::to_string(sellerIds[0]) + "," +
            std::to_string(sellerIds[1]) + "," +
            std::to_string(sellerIds[2]) + ")";

        std::string orderIds =
            "SELECT order_id FROM orders WHERE " + users;

        if (!executeSQL(
                db,
                "DELETE FROM transactions WHERE " + users)) {
            throw std::runtime_error("Could not delete transactions");
        }

        if (!executeSQL(
                db,
                "DELETE FROM trades WHERE buy_order_id IN (" +
                orderIds + ") OR sell_order_id IN (" +
                orderIds + ")")) {
            throw std::runtime_error("Could not delete trades");
        }

        if (!executeSQL(
                db,
                "DELETE FROM orders WHERE " + users)) {
            throw std::runtime_error("Could not delete orders");
        }

        if (!executeSQL(
                db,
                "DELETE FROM holdings WHERE " + users)) {
            throw std::runtime_error("Could not delete holdings");
        }

        if (!executeSQL(
                db,
                "DELETE FROM stocks WHERE stock_id = " +
                std::to_string(stockId))) {
            throw std::runtime_error("Could not delete test stock");
        }

        if (!executeSQL(
                db,
                "DELETE FROM users WHERE " + users)) {
            throw std::runtime_error("Could not delete test users");
        }

        if (!db.commit()) {
            throw std::runtime_error("Cleanup commit failed");
        }

        return true;
    }
    catch (const std::exception& error) {

        std::cout << "Cleanup error: "
                  << error.what() << '\n';

        if (db.isTransactionActive()) {
            db.rollback();
        }

        return false;
    }
}


// ---------------------------------------------------------
// Main multi-level execution test.
// ---------------------------------------------------------

bool runMultiLevelTest(
    DatabaseConnection& db,
    int buyerId,
    int sellerIds[3],
    int stockId
) {

    PersistentTradingService service(db);

    std::cout << "\n========== TEST 1: CREATE THREE SELL ORDERS ==========\n";

    long long sellIds[3] = {0, 0, 0};

    // Seller 1: 2 shares at INR 100.
    sellIds[0] = placeSellOrder(
        service,
        sellerIds[0],
        stockId,
        2,
        10000
    );

    // Seller 2: 3 shares at INR 101.
    sellIds[1] = placeSellOrder(
        service,
        sellerIds[1],
        stockId,
        3,
        10100
    );

    // Seller 3: 5 shares at INR 102.
    sellIds[2] = placeSellOrder(
        service,
        sellerIds[2],
        stockId,
        5,
        10200
    );

    for (int i = 0; i < 3; ++i) {
        std::cout << "SELL order " << i + 1
                  << ": ID " << sellIds[i] << '\n';
    }


    std::cout << "\n========== TEST 2: FORCE FAILURE ON THIRD LEVEL ==========\n";

    // Deliberately remove seller 3's share reservation.
    // This simulates inconsistent inventory data so that
    // settlement fails only after the first two trades have
    // already been processed within the same transaction.

    std::string corruptionQuery =
        "UPDATE holdings SET reserved_quantity = 0 "
        "WHERE user_id = " + std::to_string(sellerIds[2]) +
        " AND stock_id = " + std::to_string(stockId);

    if (!executeSQL(db, corruptionQuery)) {
        return false;
    }

    OrderRequest failedRequest;

    failedRequest.userId = buyerId;
    failedRequest.stockId = stockId;
    failedRequest.side = OrderSide::BUY;
    failedRequest.type = OrderType::LIMIT;
    failedRequest.quantity = 8;
    failedRequest.limitPricePaise = 10300;

    OrderSubmissionResult failedResult =
        service.placeOrder(failedRequest);

    if (failedResult.success) {
        std::cout << "ERROR: Expected settlement failure.\n";
        return false;
    }

    std::cout << "Expected settlement failure: "
              << failedResult.message << '\n';

    // Confirm that all successful earlier changes were rolled back.
    if (!verifyRollback(
            db,
            buyerId,
            sellerIds,
            stockId,
            failedResult.orderId)) {

        std::cout << "Multi-level rollback verification FAILED.\n";
        return false;
    }

    std::cout << "First and second trade settlements were rolled back.\n";
    std::cout << "Buyer wallet, seller wallets and holdings restored.\n";
    std::cout << "Failed BUY order and partial trade records removed.\n";


    // Restore seller 3's reservation before retrying.
    if (!executeSQL(
            db,
            "UPDATE holdings SET reserved_quantity = 5 "
            "WHERE user_id = " + std::to_string(sellerIds[2]) +
            " AND stock_id = " + std::to_string(stockId))) {
        return false;
    }

    std::cout << "Seller 3 reservation restored for the successful test.\n";


    std::cout << "\n========== TEST 3: MULTI-LEVEL BUY EXECUTION ==========\n";


    OrderRequest buyRequest;

    buyRequest.userId = buyerId;
    buyRequest.stockId = stockId;
    buyRequest.side = OrderSide::BUY;
    buyRequest.type = OrderType::LIMIT;
    buyRequest.quantity = 8;
    buyRequest.limitPricePaise = 10300;

    OrderSubmissionResult buyResult =
        service.placeOrder(buyRequest);

    if (!buyResult.success) {
        std::cout << "BUY failed: " << buyResult.message << '\n';
        return false;
    }

    long long buyId = buyResult.orderId;

    if (buyResult.trades.size() != 3) {
        std::cout << "Expected three trade executions.\n";
        return false;
    }

    std::cout << "BUY order ID: " << buyId << '\n';

    for (std::size_t i = 0; i < buyResult.trades.size(); ++i) {

        std::cout << "\nTrade " << i + 1 << ":\n";
        buyResult.trades[i].display();
    }


    std::cout << "\n========== TEST 4: VERIFY TRADE PRIORITY ==========\n";

    std::vector<TradeRow> tradeRows;

    if (!readTradesForBuy(db, buyId, tradeRows)) {
        return false;
    }

    if (tradeRows.size() != 3) {
        std::cout << "Expected three persisted trade records.\n";
        return false;
    }

    int expectedQuantities[3] = {2, 3, 3};

    long long expectedPrices[3] = {
        10000,
        10100,
        10200
    };

    for (int i = 0; i < 3; ++i) {

        if (tradeRows[i].sellOrderId != sellIds[i] ||
            tradeRows[i].quantity != expectedQuantities[i] ||
            tradeRows[i].executionPricePaise != expectedPrices[i]) {

            std::cout << "Execution priority or quantity is incorrect.\n";
            return false;
        }
    }

    std::cout << "All three execution prices and quantities verified.\n";
    std::cout << "Best-priced sellers were matched first.\n";


    std::cout << "\n========== TEST 5: VERIFY ACCOUNT BALANCES ==========\n";

    long long balance = 0;
    long long reserved = 0;

    if (!readAccount(db,buyerId,balance,reserved)) {
        return false;
    }

    // Actual BUY cost:
    // 2*100 + 3*101 + 3*102 = INR 809.
    if (balance != 19100 || reserved != 0) {
        std::cout << "Buyer balance verification failed.\n";
        return false;
    }

    std::cout << "Buyer balance: INR " << balance / 100.0 << '\n';

    long long expectedSellerBalances[3] = {
        120000,
        130300,
        130600
    };

    for (int i = 0; i < 3; ++i) {

        if (!readAccount(
                db,
                sellerIds[i],
                balance,
                reserved)) {
            return false;
        }

        if (balance != expectedSellerBalances[i] ||
            reserved != 0) {
            std::cout << "Seller balance verification failed.\n";
            return false;
        }

        std::cout << "Seller " << i + 1
                  << " balance: INR " << balance / 100.0 << '\n';
    }


    std::cout << "\n========== TEST 6: VERIFY HOLDINGS ==========\n";

    int quantity = 0;
    int reservedShares = 0;
    long long averagePrice = 0;

    if (!readHolding(
            db,
            buyerId,
            stockId,
            quantity,
            reservedShares,
            averagePrice)) {
        return false;
    }

    if (quantity != 8 ||
        reservedShares != 0 ||
        averagePrice != 10113) {
        std::cout << "Buyer holding or weighted average is incorrect.\n";
        return false;
    }

    std::cout << "Buyer quantity: " << quantity << '\n';
    std::cout << "Buyer average price: INR "
              << averagePrice / 100.0 << '\n';


    int expectedQuantitiesRemaining[3] = {8, 7, 7};
    int expectedReservedShares[3] = {0, 0, 2};

    for (int i = 0; i < 3; ++i) {

        if (!readHolding(
                db,
                sellerIds[i],
                stockId,
                quantity,
                reservedShares,
                averagePrice)) {
            return false;
        }

        if (quantity != expectedQuantitiesRemaining[i] ||
            reservedShares != expectedReservedShares[i]) {
            std::cout << "Seller holding verification failed.\n";
            return false;
        }

        std::cout << "Seller " << i + 1
                  << ": " << quantity << " shares, "
                  << reservedShares << " reserved\n";
    }


    std::cout << "\n========== TEST 7: VERIFY ORDER STATUS ==========\n";

    std::string status;
    int remaining = -1;

    if (!readOrder(db,buyId,status,remaining) ||
        status != "FILLED" || remaining != 0) {
        std::cout << "BUY order status incorrect.\n";
        return false;
    }

    std::string expectedStatuses[3] = {
        "FILLED",
        "FILLED",
        "PARTIALLY_FILLED"
    };

    int expectedRemaining[3] = {0, 0, 2};

    for (int i = 0; i < 3; ++i) {

        if (!readOrder(
                db,
                sellIds[i],
                status,
                remaining)) {
            return false;
        }

        if (status != expectedStatuses[i] ||
            remaining != expectedRemaining[i]) {
            std::cout << "SELL order status incorrect.\n";
            return false;
        }

        std::cout << "SELL " << i + 1
                  << ": " << status
                  << ", remaining " << remaining << '\n';
    }


    std::cout << "\n========== TEST 8: CANCEL SELLER 3 REMAINDER ==========\n";

    std::string cancellationMessage;

    if (!service.cancelOrder(
            sellIds[2],
            cancellationMessage)) {
        std::cout << cancellationMessage << '\n';
        return false;
    }

    std::cout << cancellationMessage << '\n';

    if (!readHolding(
            db,
            sellerIds[2],
            stockId,
            quantity,
            reservedShares,
            averagePrice)) {
        return false;
    }

    if (quantity != 7 || reservedShares != 0) {
        std::cout << "Final reservation release failed.\n";
        return false;
    }

    std::cout << "Seller 3's remaining two-share reservation released.\n";


    std::cout << "\n========== MULTI-LEVEL TEST PASSED ==========\n";

    return true;
}


// ---------------------------------------------------------
// Main
// ---------------------------------------------------------

int main() {

    std::cout << "========== TradeX Multi-Level Trading Test ==========\n";

    std::string password;

    std::cout << "Enter MySQL password for tradex_app: ";
    std::getline(std::cin, password);

    DatabaseConnection db;

    if (!db.connect(
            "localhost",
            "tradex_app",
            password,
            "tradex_db",
            3306)) {

        std::cout << "Database connection failed: "
                  << db.getLastError() << '\n';
        return 1;
    }

    std::cout << "Connected to TradeX database.\n";


    long long timestamp =
        std::chrono::system_clock::now()
        .time_since_epoch().count();

    std::string suffix =
        std::to_string(timestamp % 1000000);


    int buyerId = 0;
    int sellerIds[3] = {0, 0, 0};
    int stockId = 0;


    if (!createFixtures(
            db,
            suffix,
            buyerId,
            sellerIds,
            stockId)) {

        std::cout << "Could not create test fixtures.\n";
        return 1;
    }

    std::cout << "Buyer ID: " << buyerId << '\n';
    std::cout << "Seller IDs: "
              << sellerIds[0] << ", "
              << sellerIds[1] << ", "
              << sellerIds[2] << '\n';

    std::cout << "Stock ID: " << stockId << '\n';


    bool testPassed = false;

    try {

        testPassed = runMultiLevelTest(
            db,
            buyerId,
            sellerIds,
            stockId
        );
    }
    catch (const std::exception& error) {

        std::cout << "Test exception: "
                  << error.what() << '\n';
    }


    std::cout << "\n========== CLEANUP ==========\n";

    bool cleanupPassed = cleanupFixtures(
        db,
        buyerId,
        sellerIds,
        stockId
    );

    if (cleanupPassed) {
        std::cout << "All temporary test data removed.\n";
    }
    else {
        std::cout << "WARNING: Cleanup failed.\n";
    }


    if (!testPassed || !cleanupPassed) {

        std::cout << "\nMULTI-LEVEL TRADING TEST FAILED.\n";
        return 1;
    }

    std::cout << "\nMULTI-LEVEL TRADING TEST PASSED!\n";

    return 0;
}
