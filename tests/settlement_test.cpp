
#include <iostream>
#include <string>
#include <vector>
#include <memory>
#include <exception>

#include "DatabaseConnection.h"
#include "TradeSettlementRepository.h"

using namespace std;


vector<string> getRow(
    DatabaseConnection& db,
    const string& query
) {

    MYSQL_RES* raw = db.executeSelect(query);

    if (raw == nullptr) {
        throw runtime_error(db.getLastError());
    }

    unique_ptr<MYSQL_RES, decltype(&mysql_free_result)>
        result(raw, &mysql_free_result);

    MYSQL_ROW row = mysql_fetch_row(result.get());

    if (row == nullptr) {
        throw runtime_error("Expected database row not found");
    }

    vector<string> values;

    unsigned int columns = mysql_num_fields(result.get());

    for (unsigned int i = 0; i < columns; i++) {
        values.push_back(row[i] == nullptr ? "NULL" : row[i]);
    }

    return values;
}


void executeOne(
    DatabaseConnection& db,
    const string& query
) {

    if (!db.execute(query)) {
        throw runtime_error(db.getLastError());
    }

    auto result = getRow(db, "SELECT ROW_COUNT()");

    if (stoll(result[0]) != 1) {
        throw runtime_error("Expected exactly one affected row");
    }
}


int main() {

    DatabaseConnection db;

    try {

        string password;

        cout << "Enter tradex_app password: ";
        getline(cin, password);

        if (!db.connect(
                "127.0.0.1",
                "tradex_app",
                password,
                "tradex_db",
                3306
            )) {

            throw runtime_error(db.getLastError());
        }

        cout << "\nConnected to TradeX database!\n";

        const long long buyOrderId = 930001;
        const long long sellOrderId = 930002;


        // Clean previous test records.

        if (!db.execute(
            "DELETE FROM transactions WHERE reference_id IN "
            "(SELECT trade_id FROM trades "
            "WHERE buy_order_id IN (930001,930002) "
            "OR sell_order_id IN (930001,930002))"
        )) {
            throw runtime_error(db.getLastError());
        }

        if (!db.execute(
            "DELETE FROM trades "
            "WHERE buy_order_id IN (930001,930002) "
            "OR sell_order_id IN (930001,930002)"
        )) {
            throw runtime_error(db.getLastError());
        }

        if (!db.execute(
            "DELETE FROM orders "
            "WHERE order_id IN (930001,930002)"
        )) {
            throw runtime_error(db.getLastError());
        }


        // Record original balances.

        auto aliceBefore = getRow(
            db,
            "SELECT balance, reserved_balance "
            "FROM users WHERE user_id = 1"
        );

        auto bobBefore = getRow(
            db,
            "SELECT balance, reserved_balance "
            "FROM users WHERE user_id = 2"
        );

        cout << "\nOriginal Alice balance: INR "
             << aliceBefore[0] << '\n';

        cout << "Original Alice reserved: INR "
             << aliceBefore[1] << '\n';

        cout << "Original Bob balance: INR "
             << bobBefore[0] << '\n';


        // Begin transaction.

        if (!db.beginTransaction()) {
            throw runtime_error(db.getLastError());
        }

        cout << "\nDatabase transaction started!\n";


        // Reserve INR 7,000 for Alice.
        // 2 shares x INR 3,500 limit price.

        executeOne(
            db,
            "UPDATE users "
            "SET reserved_balance = reserved_balance + 7000.00 "
            "WHERE user_id = 1 "
            "AND balance - reserved_balance >= 7000.00"
        );


        // Add 2 reserved TCS shares to Bob.

        if (!db.execute(
            "INSERT INTO holdings "
            "(user_id, stock_id, quantity, reserved_quantity, average_price) "
            "VALUES (2, 1, 2, 2, 3000.00) "
            "ON DUPLICATE KEY UPDATE "
            "average_price = ROUND("
            "((quantity * average_price) + (2 * 3000.00)) "
            "/ (quantity + 2), 2), "
            "quantity = quantity + 2, "
            "reserved_quantity = reserved_quantity + 2"
        )) {

            throw runtime_error(db.getLastError());
        }


        // Alice's BUY order.

        if (!db.execute(
            "INSERT INTO orders "
            "(order_id, user_id, stock_id, side, order_type, "
            "limit_price, quantity, remaining_quantity, status) "
            "VALUES "
            "(930001, 1, 1, 'BUY', 'LIMIT', "
            "3500.00, 2, 2, 'PENDING')"
        )) {

            throw runtime_error(db.getLastError());
        }


        // Bob's SELL order.

        if (!db.execute(
            "INSERT INTO orders "
            "(order_id, user_id, stock_id, side, order_type, "
            "limit_price, quantity, remaining_quantity, status) "
            "VALUES "
            "(930002, 2, 1, 'SELL', 'LIMIT', "
            "3000.00, 2, 2, 'PENDING')"
        )) {

            throw runtime_error(db.getLastError());
        }

        cout << "\nTest orders and reservations created!\n";
        cout << "Alice reservation: INR 7000.00\n";


        // Create the executed trade.

        Trade trade(
            buyOrderId,
            sellOrderId,
            1,
            300000,
            2
        );

        vector<Trade> trades = {trade};

        TradeSettlementRepository repository;

        cout << "\n--- Settling Trade ---\n";

        repository.settleAll(db, trades);

        cout << "Trade settlement completed successfully!\n";


        // Check Alice's account.

        cout << "\n========== ALICE ACCOUNT ==========\n";

        auto aliceAfter = getRow(
            db,
            "SELECT balance, reserved_balance "
            "FROM users WHERE user_id = 1"
        );

        cout << "Balance: INR " << aliceAfter[0] << '\n';
        cout << "Reserved Balance: INR " << aliceAfter[1] << '\n';


        // Check Bob's account.

        cout << "\n========== BOB ACCOUNT ==========\n";

        auto bobAfter = getRow(
            db,
            "SELECT balance, reserved_balance "
            "FROM users WHERE user_id = 2"
        );

        cout << "Balance: INR " << bobAfter[0] << '\n';
        cout << "Reserved Balance: INR " << bobAfter[1] << '\n';


        // Check holdings.

        cout << "\n========== HOLDINGS ==========\n";

        auto aliceHolding = getRow(
            db,
            "SELECT quantity, reserved_quantity, average_price "
            "FROM holdings WHERE user_id = 1 AND stock_id = 1"
        );

        auto bobHolding = getRow(
            db,
            "SELECT quantity, reserved_quantity, average_price "
            "FROM holdings WHERE user_id = 2 AND stock_id = 1"
        );

        cout << "Alice TCS: "
             << aliceHolding[0] << " shares, reserved "
             << aliceHolding[1] << ", average price INR "
             << aliceHolding[2] << '\n';

        cout << "Bob TCS: "
             << bobHolding[0] << " shares, reserved "
             << bobHolding[1] << ", average price INR "
             << bobHolding[2] << '\n';


        // Check order statuses.

        cout << "\n========== ORDER STATUS ==========\n";

        auto orderResults = getRow(
            db,
            "SELECT COUNT(*) FROM orders "
            "WHERE order_id IN (930001,930002) "
            "AND status = 'FILLED' "
            "AND remaining_quantity = 0"
        );

        cout << "Fully filled orders: "
             << orderResults[0] << '\n';


        // Check trade record.

        auto tradeResults = getRow(
            db,
            "SELECT trade_id FROM trades "
            "WHERE buy_order_id = 930001 "
            "AND sell_order_id = 930002"
        );

        long long tradeId = stoll(tradeResults[0]);

        // Check two ledger entries.

        auto ledgerResults = getRow(
            db,
            "SELECT COUNT(*) FROM transactions "
            "WHERE reference_id = " + to_string(tradeId)
        );

        cout << "Trade ID: " << tradeId << '\n';

        cout << "Ledger entries created: "
             << ledgerResults[0] << '\n';


        // Validate the settlement.

        if (stoll(orderResults[0]) != 2 ||
            stoll(ledgerResults[0]) != 2 ||
            stoll(aliceHolding[0]) < 2 ||
            stoll(bobHolding[1]) > stoll(bobHolding[0])) {

            throw runtime_error("Settlement verification failed");
        }

        cout << "\nSUCCESS: All settlement updates verified!\n";


        // Roll back test data.

        if (!db.rollback()) {
            throw runtime_error(db.getLastError());
        }

        cout << "\nTest transaction rolled back!\n";


        // Verify Alice's original balance and reservation.

        auto aliceRestored = getRow(
            db,
            "SELECT balance, reserved_balance "
            "FROM users WHERE user_id = 1"
        );

        if (aliceRestored[0] != aliceBefore[0] ||
            aliceRestored[1] != aliceBefore[1]) {

            throw runtime_error("Rollback verification failed");
        }

        cout << "Alice's original balance restored: INR "
             << aliceRestored[0] << '\n';

        cout << "Alice's original reservation restored: INR "
             << aliceRestored[1] << '\n';


        // Verify test orders disappeared.

        auto fixtureCount = getRow(
            db,
            "SELECT COUNT(*) FROM orders "
            "WHERE order_id IN (930001,930002)"
        );

        if (stoll(fixtureCount[0]) != 0) {
            throw runtime_error("Test orders still exist after rollback");
        }

        cout << "Test orders removed by rollback!\n";

        cout << "\n========== SETTLEMENT TEST PASSED ==========\n";

    }
    catch (const exception& e) {

        if (db.isTransactionActive()) {
            db.rollback();
        }

        cerr << "\nERROR: " << e.what() << '\n';

        return 1;
    }

    return 0;
}
