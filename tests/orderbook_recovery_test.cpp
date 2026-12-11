#include "DatabaseConnection.h"
#include "OrderRepository.h"
#include "MatchingEngine.h"
#include "LimitOrder.h"

#include <mysql.h>

#include <iostream>
#include <string>
#include <vector>
#include <memory>
#include <climits>


// Insert one temporary order into MySQL.
bool insertTestOrder(
    DatabaseConnection& db,
    long long orderId,
    int userId,
    const std::string& side,
    const std::string& price,
    int quantity,
    int remainingQuantity,
    const std::string& status
) {

    std::string query =
        "INSERT INTO orders "
        "(order_id, user_id, stock_id, side, order_type, "
        "limit_price, quantity, remaining_quantity, status, created_at) "
        "VALUES ("
        + std::to_string(orderId) + ", "
        + std::to_string(userId) + ", "
        "1, '"
        + side + "', 'LIMIT', "
        + price + ", "
        + std::to_string(quantity) + ", "
        + std::to_string(remainingQuantity) + ", '"
        + status + "', CURRENT_TIMESTAMP(6))";

    return db.execute(query);
}


// Get the maximum existing order ID.
// We use IDs above this value for the temporary test.
bool getNextTestOrderId(
    DatabaseConnection& db,
    long long& baseId
) {

    MYSQL_RES* rawResult =
        db.executeSelect(
            "SELECT COALESCE(MAX(order_id), 0) FROM orders"
        );

    if (rawResult == nullptr) {
        return false;
    }

    MYSQL_ROW row = mysql_fetch_row(rawResult);

    if (row == nullptr || row[0] == nullptr) {
        mysql_free_result(rawResult);
        return false;
    }

    try {

        long long maximumId = std::stoll(row[0]);

        mysql_free_result(rawResult);

        if (maximumId > LLONG_MAX - 1000) {
            return false;
        }

        baseId = maximumId + 1000;

        return true;
    }
    catch (...) {

        mysql_free_result(rawResult);
        return false;
    }
}


// Count temporary order records after rollback.
bool verifyRollback(
    DatabaseConnection& db,
    long long firstId,
    long long lastId
) {

    std::string query =
        "SELECT COUNT(*) FROM orders WHERE order_id BETWEEN "
        + std::to_string(firstId)
        + " AND "
        + std::to_string(lastId);

    MYSQL_RES* rawResult = db.executeSelect(query);

    if (rawResult == nullptr) {
        return false;
    }

    MYSQL_ROW row = mysql_fetch_row(rawResult);

    if (row == nullptr || row[0] == nullptr) {
        mysql_free_result(rawResult);
        return false;
    }

    int count = -1;

    try {
        count = std::stoi(row[0]);
    }
    catch (...) {
        mysql_free_result(rawResult);
        return false;
    }

    mysql_free_result(rawResult);

    return count == 0;
}


// Main recovery test.
bool performRecoveryTest(
    DatabaseConnection& db,
    long long baseId
) {

    long long sellFirst = baseId + 1;
    long long sellSecond = baseId + 2;
    long long sellThird = baseId + 3;

    long long buyLow = baseId + 4;
    long long buyFirst = baseId + 5;
    long long buySecond = baseId + 6;


    std::cout << "\nCreating temporary orders...\n";


    // SELL orders:
    //
    // First:  INR 3500, quantity 5, remaining 3.
    // Second: INR 3500, quantity 4.
    // Third:  INR 3550, quantity 6.
    //
    // The first order is partially filled.

    if (!insertTestOrder(
            db, sellFirst, 1,
            "SELL", "3500.00",
            5, 3, "PARTIALLY_FILLED")) {
        return false;
    }

    if (!insertTestOrder(
            db, sellSecond, 2,
            "SELL", "3500.00",
            4, 4, "PENDING")) {
        return false;
    }

    if (!insertTestOrder(
            db, sellThird, 3,
            "SELL", "3550.00",
            6, 6, "PENDING")) {
        return false;
    }


    // BUY orders:
    //
    // One order at INR 3400.
    // Two orders at INR 3450.
    //
    // The two INR 3450 orders should preserve FIFO priority.

    if (!insertTestOrder(
            db, buyLow, 1,
            "BUY", "3400.00",
            3, 3, "PENDING")) {
        return false;
    }

    if (!insertTestOrder(
            db, buyFirst, 2,
            "BUY", "3450.00",
            2, 2, "PENDING")) {
        return false;
    }

    if (!insertTestOrder(
            db, buySecond, 3,
            "BUY", "3450.00",
            4, 4, "PENDING")) {
        return false;
    }


    std::cout << "Six temporary orders created.\n";


    // STEP 1: Load active orders from MySQL.

    OrderRepository repository;

    std::vector<std::shared_ptr<Order>> activeOrders;

    if (!repository.loadActiveLimitOrders(
            db, 1, activeOrders)) {

        std::cout << "ERROR: Could not load active orders.\n";

        return false;
    }

    std::cout << "\nActive orders loaded: "
              << activeOrders.size() << '\n';

    if (activeOrders.size() != 6) {

        std::cout << "ERROR: Expected exactly six active orders.\n";

        return false;
    }


    // STEP 2: Verify partially filled order recovery.

    bool partialOrderFound = false;

    for (const auto& order : activeOrders) {

        if (order->getOrderId() == sellFirst) {

            partialOrderFound = true;

            if (order->getQuantity() != 5 ||
                order->getFilledQuantity() != 2 ||
                order->getRemainingQuantity() != 3 ||
                order->getStatus() != OrderStatus::PARTIALLY_FILLED) {

                std::cout << "ERROR: Partial order state is incorrect.\n";

                return false;
            }
        }
    }

    if (!partialOrderFound) {

        std::cout << "ERROR: Partially filled order was not recovered.\n";

        return false;
    }

    std::cout << "Partially filled order restored correctly.\n";


    // STEP 3: Reconstruct the matching engine.

    MatchingEngine engine(1);

    if (!engine.restoreOrders(activeOrders)) {

        std::cout << "ERROR: Matching engine recovery failed.\n";

        return false;
    }

    std::cout << "\nMatching engine restored successfully.\n";

    engine.displayOrderBook();


    if (engine.getBuyOrderCount() != 3 ||
        engine.getSellOrderCount() != 3) {

        std::cout << "ERROR: Incorrect order book counts.\n";

        return false;
    }

    std::cout << "BUY orders: "
              << engine.getBuyOrderCount() << '\n';

    std::cout << "SELL orders: "
              << engine.getSellOrderCount() << '\n';


    // STEP 4: Verify SELL price priority and FIFO.
    //
    // A new BUY order at INR 3600 matches:
    //
    // First SELL: 3 remaining shares at INR 3500.
    // Second SELL: 1 share at INR 3500.
    //
    // It must not match the INR 3550 order yet.

    auto incomingBuy = std::make_shared<LimitOrder>(
        baseId + 7,
        1,
        1,
        OrderSide::BUY,
        4,
        360000,
        7
    );

    std::vector<Trade> buyTrades =
        engine.submitOrder(incomingBuy);


    if (buyTrades.size() != 2) {

        std::cout << "ERROR: Expected two BUY execution records.\n";

        return false;
    }

    if (buyTrades[0].getSellOrderId() != sellFirst ||
        buyTrades[0].getQuantity() != 3 ||
        buyTrades[0].getExecutionPricePaise() != 350000) {

        std::cout << "ERROR: First SELL execution is incorrect.\n";

        return false;
    }

    if (buyTrades[1].getSellOrderId() != sellSecond ||
        buyTrades[1].getQuantity() != 1 ||
        buyTrades[1].getExecutionPricePaise() != 350000) {

        std::cout << "ERROR: SELL FIFO priority failed.\n";

        return false;
    }

    std::cout << "\nSELL price priority and FIFO PASSED.\n";


    // STEP 5: Verify BUY price priority and FIFO.
    //
    // A new SELL order at INR 3400 matches:
    //
    // First BUY: 2 shares at INR 3450.
    // Second BUY: 1 share at INR 3450.
    //
    // It must not match the INR 3400 order before these.

    auto incomingSell = std::make_shared<LimitOrder>(
        baseId + 8,
        2,
        1,
        OrderSide::SELL,
        3,
        340000,
        8
    );

    std::vector<Trade> sellTrades =
        engine.submitOrder(incomingSell);


    if (sellTrades.size() != 2) {

        std::cout << "ERROR: Expected two SELL execution records.\n";

        return false;
    }

    if (sellTrades[0].getBuyOrderId() != buyFirst ||
        sellTrades[0].getQuantity() != 2 ||
        sellTrades[0].getExecutionPricePaise() != 345000) {

        std::cout << "ERROR: First BUY execution is incorrect.\n";

        return false;
    }

    if (sellTrades[1].getBuyOrderId() != buySecond ||
        sellTrades[1].getQuantity() != 1 ||
        sellTrades[1].getExecutionPricePaise() != 345000) {

        std::cout << "ERROR: BUY FIFO priority failed.\n";

        return false;
    }

    std::cout << "BUY price priority and FIFO PASSED.\n";


    // STEP 6: Verify remaining orders.

    if (engine.getBuyOrderCount() != 2 ||
        engine.getSellOrderCount() != 2) {

        std::cout << "ERROR: Remaining order counts are incorrect.\n";

        return false;
    }

    std::cout << "\nRemaining BUY orders: "
              << engine.getBuyOrderCount() << '\n';

    std::cout << "Remaining SELL orders: "
              << engine.getSellOrderCount() << '\n';


    std::cout << "\n========== RECOVERY TEST PASSED ==========\n";

    return true;
}


int main() {

    std::cout << "========== TradeX Order Book Recovery Test ==========\n";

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


    // Start a transaction so test data can be rolled back.

    if (!db.beginTransaction()) {

        std::cout << "Could not start database transaction: "
                  << db.getLastError() << '\n';

        return 1;
    }

    std::cout << "Database transaction started.\n";


    long long baseId = 0;

    bool testPassed = false;

    if (getNextTestOrderId(db, baseId)) {

        std::cout << "Temporary test ID range: "
                  << baseId + 1 << " to "
                  << baseId + 6 << '\n';

        try {

            testPassed = performRecoveryTest(db, baseId);

        }
        catch (const std::exception& error) {

            std::cout << "Test exception: "
                      << error.what() << '\n';

            testPassed = false;
        }
    }
    else {

        std::cout << "Could not generate temporary order IDs.\n";
    }


    // Always roll back temporary database records.

    bool rollbackSucceeded = db.rollback();

    if (!rollbackSucceeded) {

        std::cout << "WARNING: Database rollback failed: "
                  << db.getLastError() << '\n';

        return 1;
    }

    std::cout << "\nDatabase transaction rolled back.\n";


    // Verify that the temporary records no longer exist.

    bool cleanupVerified = false;

    if (baseId > 0) {

        cleanupVerified = verifyRollback(
            db,
            baseId + 1,
            baseId + 6
        );
    }

    if (!cleanupVerified) {

        std::cout << "ERROR: Temporary database records remain "
                     "or cleanup verification failed.\n";

        return 1;
    }

    std::cout << "Temporary database records successfully removed.\n";


    if (!testPassed) {

        std::cout << "\nORDER BOOK RECOVERY TEST FAILED.\n";

        return 1;
    }


    std::cout << "\nALL RECOVERY TESTS PASSED SUCCESSFULLY!\n";

    return 0;
}