
#include "DatabaseConnection.h"
#include "PersistentTradingService.h"

#include <mysql.h>

#include <iostream>
#include <string>
#include <memory>
#include <chrono>
#include <stdexcept>


bool executeSQL(DatabaseConnection& db, const std::string& query) {
    if (!db.execute(query)) {
        std::cout << "SQL ERROR: " << db.getLastError() << '\n';
        return false;
    }
    return true;
}


long long getLastInsertId(DatabaseConnection& db) {
    MYSQL_RES* raw = db.executeSelect("SELECT LAST_INSERT_ID()");
    if (!raw) throw std::runtime_error(db.getLastError());

    std::unique_ptr<MYSQL_RES, decltype(&mysql_free_result)>
        result(raw, &mysql_free_result);

    MYSQL_ROW row = mysql_fetch_row(result.get());
    if (!row || !row[0]) {
        throw std::runtime_error("Could not retrieve inserted ID");
    }

    return std::stoll(row[0]);
}


long long decimalToPaise(const char* value) {
    if (!value) throw std::runtime_error("NULL monetary value");

    std::string text(value);
    std::size_t dot = text.find('.');

    std::string rupees =
        dot == std::string::npos ? text : text.substr(0, dot);

    std::string fraction =
        dot == std::string::npos ? "" : text.substr(dot + 1);

    while (fraction.size() < 2) fraction += "0";

    if (rupees.empty() || fraction.size() != 2) {
        throw std::runtime_error("Invalid monetary value");
    }

    return std::stoll(rupees) * 100 + std::stoll(fraction);
}


bool exists(DatabaseConnection& db, const std::string& query) {
    MYSQL_RES* raw = db.executeSelect(query);
    if (!raw) return false;

    std::unique_ptr<MYSQL_RES, decltype(&mysql_free_result)>
        result(raw, &mysql_free_result);

    MYSQL_ROW row = mysql_fetch_row(result.get());

    return row && row[0] && std::stoi(row[0]) > 0;
}


// Create temporary test accounts, stock and seller holding.
bool createFixtures(
    DatabaseConnection& db,
    const std::string& suffix,
    int& buyerId,
    int& sellerId,
    int& stockId
) {
    if (!db.beginTransaction()) return false;

    try {
        std::string buyerEmail =
            "txbuyer_" + suffix + "@example.test";

        std::string sellerEmail =
            "txseller_" + suffix + "@example.test";

        if (!executeSQL(db,
            "INSERT INTO users "
            "(name,email,password_hash,balance,reserved_balance) "
            "VALUES ('Test Buyer','" + buyerEmail +
            "','test_hash',1000.00,0.00)")) {
            throw std::runtime_error("Could not create buyer");
        }

        buyerId = static_cast<int>(getLastInsertId(db));

        if (!executeSQL(db,
            "INSERT INTO users "
            "(name,email,password_hash,balance,reserved_balance) "
            "VALUES ('Test Seller','" + sellerEmail +
            "','test_hash',1000.00,0.00)")) {
            throw std::runtime_error("Could not create seller");
        }

        sellerId = static_cast<int>(getLastInsertId(db));

        // Short symbol: compatible with VARCHAR(10) or larger.
        std::string symbol = "T" + suffix;

        if (!executeSQL(db,
            "INSERT INTO stocks "
            "(symbol,company_name,current_price) VALUES ('" +
            symbol + "','TradeX Integration Test',100.00)")) {
            throw std::runtime_error("Could not create test stock");
        }

        stockId = static_cast<int>(getLastInsertId(db));

        if (!executeSQL(db,
            "INSERT INTO holdings "
            "(user_id,stock_id,quantity,reserved_quantity,average_price) "
            "VALUES (" + std::to_string(sellerId) + "," +
            std::to_string(stockId) + ",10,0,90.00)")) {
            throw std::runtime_error("Could not create seller holding");
        }

        if (!db.commit()) {
            throw std::runtime_error("Could not commit test fixtures");
        }

        std::cout << "Temporary buyer, seller and stock created.\n";
        return true;
    }
    catch (const std::exception& error) {
        std::cout << "Fixture error: " << error.what() << '\n';
        if (db.isTransactionActive()) db.rollback();
        return false;
    }
}


bool readAccount(
    DatabaseConnection& db,
    int userId,
    long long& balance,
    long long& reserved
) {
    std::string query =
        "SELECT balance,reserved_balance FROM users WHERE user_id=" +
        std::to_string(userId);

    MYSQL_RES* raw = db.executeSelect(query);
    if (!raw) return false;

    std::unique_ptr<MYSQL_RES, decltype(&mysql_free_result)>
        result(raw, &mysql_free_result);

    MYSQL_ROW row = mysql_fetch_row(result.get());
    if (!row) return false;

    balance = decimalToPaise(row[0]);
    reserved = decimalToPaise(row[1]);
    return true;
}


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
        "FROM holdings WHERE user_id=" + std::to_string(userId) +
        " AND stock_id=" + std::to_string(stockId);

    MYSQL_RES* raw = db.executeSelect(query);
    if (!raw) return false;

    std::unique_ptr<MYSQL_RES, decltype(&mysql_free_result)>
        result(raw, &mysql_free_result);

    MYSQL_ROW row = mysql_fetch_row(result.get());
    if (!row) return false;

    quantity = std::stoi(row[0]);
    reserved = std::stoi(row[1]);
    averagePrice = decimalToPaise(row[2]);
    return true;
}


bool readOrder(
    DatabaseConnection& db,
    long long orderId,
    std::string& status,
    int& remaining
) {
    std::string query =
        "SELECT status,remaining_quantity FROM orders WHERE order_id=" +
        std::to_string(orderId);

    MYSQL_RES* raw = db.executeSelect(query);
    if (!raw) return false;

    std::unique_ptr<MYSQL_RES, decltype(&mysql_free_result)>
        result(raw, &mysql_free_result);

    MYSQL_ROW row = mysql_fetch_row(result.get());
    if (!row) return false;

    status = row[0];
    remaining = std::stoi(row[1]);
    return true;
}


int countTrades(
    DatabaseConnection& db,
    long long buyId,
    long long sellId
) {
    std::string query =
        "SELECT COUNT(*) FROM trades WHERE buy_order_id=" +
        std::to_string(buyId) + " AND sell_order_id=" +
        std::to_string(sellId);

    MYSQL_RES* raw = db.executeSelect(query);
    if (!raw) return -1;

    std::unique_ptr<MYSQL_RES, decltype(&mysql_free_result)>
        result(raw, &mysql_free_result);

    MYSQL_ROW row = mysql_fetch_row(result.get());
    if (!row || !row[0]) return -1;

    return std::stoi(row[0]);
}


// Remove only records belonging to our temporary users and stock.
bool cleanupFixtures(
    DatabaseConnection& db,
    int buyerId,
    int sellerId,
    int stockId
) {
    if (!db.beginTransaction()) return false;

    try {
        std::string users =
            "user_id IN (" + std::to_string(buyerId) + "," +
            std::to_string(sellerId) + ")";

        std::string orderIds =
            "SELECT order_id FROM orders WHERE " + users;

        if (!executeSQL(db,
            "DELETE FROM transactions WHERE " + users)) {
            throw std::runtime_error("Could not delete transactions");
        }

        if (!executeSQL(db,
            "DELETE FROM trades WHERE buy_order_id IN (" + orderIds +
            ") OR sell_order_id IN (" + orderIds + ")")) {
            throw std::runtime_error("Could not delete trades");
        }

        if (!executeSQL(db,
            "DELETE FROM orders WHERE " + users)) {
            throw std::runtime_error("Could not delete orders");
        }

        if (!executeSQL(db,
            "DELETE FROM holdings WHERE " + users)) {
            throw std::runtime_error("Could not delete holdings");
        }

        if (!executeSQL(db,
            "DELETE FROM stocks WHERE stock_id=" +
            std::to_string(stockId))) {
            throw std::runtime_error("Could not delete stock");
        }

        if (!executeSQL(db,
            "DELETE FROM users WHERE " + users)) {
            throw std::runtime_error("Could not delete users");
        }

        if (!db.commit()) {
            throw std::runtime_error("Cleanup commit failed");
        }

        return true;
    }
    catch (const std::exception& error) {
        std::cout << "Cleanup error: " << error.what() << '\n';
        if (db.isTransactionActive()) db.rollback();
        return false;
    }
}


bool runIntegrationTest(
    DatabaseConnection& db,
    int buyerId,
    int sellerId,
    int stockId
) {
    PersistentTradingService service(db);

    std::cout << "\n========== TEST 1: SELL ORDER ==========\n";

    OrderRequest sell;
    sell.userId = sellerId;
    sell.stockId = stockId;
    sell.side = OrderSide::SELL;
    sell.type = OrderType::LIMIT;
    sell.quantity = 5;
    sell.limitPricePaise = 10000;

    OrderSubmissionResult sellResult = service.placeOrder(sell);

    if (!sellResult.success) {
        std::cout << "SELL failed: " << sellResult.message << '\n';
        return false;
    }

    long long sellId = sellResult.orderId;
    std::cout << "SELL order created: " << sellId << '\n';


    std::cout << "\n========== TEST 2: BUY AND MATCH ==========\n";

    OrderRequest buy;
    buy.userId = buyerId;
    buy.stockId = stockId;
    buy.side = OrderSide::BUY;
    buy.type = OrderType::LIMIT;
    buy.quantity = 3;
    buy.limitPricePaise = 10500;

    OrderSubmissionResult buyResult = service.placeOrder(buy);

    if (!buyResult.success) {
        std::cout << "BUY failed: " << buyResult.message << '\n';
        return false;
    }

    long long buyId = buyResult.orderId;

    if (buyResult.trades.size() != 1) return false;

    const Trade& trade = buyResult.trades[0];

    if (trade.getBuyOrderId() != buyId ||
        trade.getSellOrderId() != sellId ||
        trade.getQuantity() != 3 ||
        trade.getExecutionPricePaise() != 10000) {
        std::cout << "Incorrect trade details.\n";
        return false;
    }

    trade.display();


    long long buyerBalance = 0, buyerReserved = 0;
    long long sellerBalance = 0, sellerReserved = 0;

    if (!readAccount(db,buyerId,buyerBalance,buyerReserved) ||
        !readAccount(db,sellerId,sellerBalance,sellerReserved)) {
        return false;
    }

    if (buyerBalance != 70000 || buyerReserved != 0 ||
        sellerBalance != 130000 || sellerReserved != 0) {
        std::cout << "Balance verification failed.\n";
        return false;
    }

    std::cout << "Buyer balance: INR " << buyerBalance / 100.0 << '\n';
    std::cout << "Seller balance: INR " << sellerBalance / 100.0 << '\n';


    int bq = 0, br = 0, sq = 0, sr = 0;
    long long ba = 0, sa = 0;

    if (!readHolding(db,buyerId,stockId,bq,br,ba) ||
        !readHolding(db,sellerId,stockId,sq,sr,sa)) {
        return false;
    }

    if (bq != 3 || br != 0 || ba != 10000 ||
        sq != 7 || sr != 2 || sa != 9000) {
        std::cout << "Holding verification failed.\n";
        return false;
    }

    std::cout << "Buyer holdings: " << bq << '\n';
    std::cout << "Seller holdings: " << sq
              << ", reserved: " << sr << '\n';


    std::string buyStatus, sellStatus;
    int buyRemaining = -1, sellRemaining = -1;

    if (!readOrder(db,buyId,buyStatus,buyRemaining) ||
        !readOrder(db,sellId,sellStatus,sellRemaining)) {
        return false;
    }

    if (buyStatus != "FILLED" || buyRemaining != 0 ||
        sellStatus != "PARTIALLY_FILLED" || sellRemaining != 2 ||
        countTrades(db,buyId,sellId) != 1) {
        std::cout << "Order/trade persistence verification failed.\n";
        return false;
    }

    std::cout << "Order statuses and trade record verified.\n";


    std::cout << "\n========== TEST 3: CANCELLATION ==========\n";

    std::string message;

    if (!service.cancelOrder(sellId,message)) {
        std::cout << message << '\n';
        return false;
    }

    std::cout << message << '\n';

    if (!readOrder(db,sellId,sellStatus,sellRemaining) ||
        sellStatus != "CANCELLED" || sellRemaining != 2) {
        return false;
    }

    if (!readHolding(db,sellerId,stockId,sq,sr,sa) ||
        sq != 7 || sr != 0) {
        std::cout << "Share reservation release failed.\n";
        return false;
    }

    std::cout << "Cancellation and reservation release verified.\n";


    std::cout << "\n========== TEST 4: ROLLBACK ==========\n";

    OrderRequest selfSell;
    selfSell.userId = sellerId;
    selfSell.stockId = stockId;
    selfSell.side = OrderSide::SELL;
    selfSell.type = OrderType::LIMIT;
    selfSell.quantity = 2;
    selfSell.limitPricePaise = 10000;

    OrderSubmissionResult selfSellResult = service.placeOrder(selfSell);

    if (!selfSellResult.success) {
        std::cout << selfSellResult.message << '\n';
        return false;
    }

    OrderRequest selfBuy;
    selfBuy.userId = sellerId;
    selfBuy.stockId = stockId;
    selfBuy.side = OrderSide::BUY;
    selfBuy.type = OrderType::LIMIT;
    selfBuy.quantity = 2;
    selfBuy.limitPricePaise = 10000;

    OrderSubmissionResult selfBuyResult = service.placeOrder(selfBuy);

    if (selfBuyResult.success) {
        std::cout << "ERROR: Self-trade was accepted.\n";
        return false;
    }

    std::cout << "Self-trade rejected: "
              << selfBuyResult.message << '\n';

    // A failed order must have been rolled back.
    if (selfBuyResult.orderId > 0 &&
        exists(db,
            "SELECT COUNT(*) FROM orders WHERE order_id=" +
            std::to_string(selfBuyResult.orderId))) {
        std::cout << "Failed BUY order still exists.\n";
        return false;
    }

    if (!readAccount(db,sellerId,sellerBalance,sellerReserved) ||
        sellerBalance != 130000 || sellerReserved != 0) {
        std::cout << "Balance rollback verification failed.\n";
        return false;
    }

    if (!readHolding(db,sellerId,stockId,sq,sr,sa) ||
        sq != 7 || sr != 2) {
        std::cout << "Existing SELL reservation changed.\n";
        return false;
    }

    std::cout << "Failed BUY order rolled back successfully.\n";

    if (!service.cancelOrder(selfSellResult.orderId,message)) {
        std::cout << "Could not cancel test SELL: " << message << '\n';
        return false;
    }

    std::cout << "Rollback-test SELL cancelled.\n";

    std::cout << "\n========== ALL INTEGRATION CHECKS PASSED ==========\n";
    return true;
}


int main() {

    std::cout << "========== TradeX Persistent Trading Test ==========\n";

    std::string password;
    std::cout << "Enter MySQL password for tradex_app: ";
    std::getline(std::cin,password);

    DatabaseConnection db;

    if (!db.connect(
            "localhost","tradex_app",password,"tradex_db",3306)) {
        std::cout << "Connection failed: " << db.getLastError() << '\n';
        return 1;
    }

    std::cout << "Connected to TradeX database.\n";

    // Six decimal digits make the stock symbol short enough
    // for a typical VARCHAR(10) symbol column.
    long long timestamp =
        std::chrono::system_clock::now()
        .time_since_epoch().count();

    std::string suffix = std::to_string(timestamp % 1000000);

    int buyerId = 0;
    int sellerId = 0;
    int stockId = 0;

    if (!createFixtures(
            db,suffix,buyerId,sellerId,stockId)) {
        std::cout << "Could not create test fixtures.\n";
        return 1;
    }

    std::cout << "Buyer ID: " << buyerId << '\n';
    std::cout << "Seller ID: " << sellerId << '\n';
    std::cout << "Stock ID: " << stockId << '\n';

    bool testPassed = false;

    try {
        testPassed = runIntegrationTest(
            db,buyerId,sellerId,stockId);
    }
    catch (const std::exception& error) {
        std::cout << "Test exception: " << error.what() << '\n';
    }

    std::cout << "\n========== CLEANUP ==========\n";

    bool cleanupPassed = cleanupFixtures(
        db,buyerId,sellerId,stockId);

    if (cleanupPassed) {
        std::cout << "Temporary test data removed.\n";
    } else {
        std::cout << "WARNING: Cleanup failed.\n";
    }

    if (!testPassed || !cleanupPassed) {
        std::cout << "\nPERSISTENT TRADING TEST FAILED.\n";
        return 1;
    }

    std::cout << "\nPERSISTENT TRADING TEST PASSED!\n";
    return 0;
}
