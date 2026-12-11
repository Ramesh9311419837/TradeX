
#include <iostream>
#include <string>
#include <memory>
#include <exception>

#include "DatabaseConnection.h"
#include "OrderRepository.h"
#include "LimitOrder.h"

using namespace std;

int main() {

    try {

        DatabaseConnection db;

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

            cout << "Connection failed: "
                 << db.getLastError() << '\n';

            return 1;
        }

        cout << "\nConnected to TradeX database!\n";

        OrderRepository repository;

        // Clean up this test ID if the test is run again.
        if (!db.execute(
            "DELETE FROM orders WHERE order_id = 900001"
        )) {
            throw runtime_error(db.getLastError());
        }

        // Create Alice's BUY limit order.
        auto order = make_shared<LimitOrder>(
            900001,       // Order ID
            1,            // Alice
            1,            // TCS
            OrderSide::BUY,
            5,            // Quantity
            340000,       // INR 3400
            1             // Sequence
        );

        // Save initial order.

        cout << "\n--- Saving Order ---\n";

        if (!repository.save(db, *order)) {
            throw runtime_error(
                "Order insert failed: " + db.getLastError()
            );
        }

        cout << "Order saved successfully!\n";


        // Simulate partial execution of 2 shares.

        cout << "\n--- Partial Execution ---\n";

        order->fill(2);

        if (!repository.update(db, *order)) {
            throw runtime_error(
                "Order update failed: " + db.getLastError()
            );
        }

        cout << "Order updated successfully!\n";


        // Read the saved order from MySQL.

        MYSQL_RES* raw = db.executeSelect(
            "SELECT order_id, user_id, stock_id, side, "
            "order_type, limit_price, quantity, "
            "remaining_quantity, status "
            "FROM orders WHERE order_id = 900001"
        );

        if (raw == nullptr) {
            throw runtime_error(db.getLastError());
        }

        unique_ptr<MYSQL_RES, decltype(&mysql_free_result)>
            result(raw, &mysql_free_result);

        MYSQL_ROW row = mysql_fetch_row(result.get());

        if (row == nullptr) {
            throw runtime_error("Saved order not found");
        }

        cout << "\n========== MYSQL ORDER RECORD ==========\n";

        cout << "Order ID: " << row[0] << '\n';
        cout << "User ID: " << row[1] << '\n';
        cout << "Stock ID: " << row[2] << '\n';
        cout << "Side: " << row[3] << '\n';
        cout << "Type: " << row[4] << '\n';
        cout << "Limit Price: " << row[5] << '\n';
        cout << "Original Quantity: " << row[6] << '\n';
        cout << "Remaining Quantity: " << row[7] << '\n';
        cout << "Status: " << row[8] << '\n';

        result.reset();


        // Cancel the remaining order and persist its status.

        cout << "\n--- Cancel Order ---\n";

        order->cancel();

        if (!repository.update(db, *order)) {
            throw runtime_error(
                "Cancellation update failed: " + db.getLastError()
            );
        }

        cout << "Cancellation saved to MySQL!\n";

        cout << "Final status: "
             << toString(order->getStatus()) << '\n';


        cout << "\nOrder repository test completed!\n";

    }
    catch (const exception& e) {

        cerr << "\nERROR: " << e.what() << '\n';

        return 1;
    }

    return 0;
}
