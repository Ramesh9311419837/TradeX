#include <iostream>
#include <string>
#include <memory>
#include <exception>

#include "DatabaseConnection.h"

using namespace std;


// Read Alice's balance from MySQL

string getAliceBalance(DatabaseConnection& db) {

    MYSQL_RES* raw = db.executeSelect(
        "SELECT balance FROM users WHERE user_id = 1"
    );

    if (raw == nullptr) {
        throw runtime_error(db.getLastError());
    }

    unique_ptr<MYSQL_RES, decltype(&mysql_free_result)>
        result(raw, &mysql_free_result);

    MYSQL_ROW row = mysql_fetch_row(result.get());

    if (row == nullptr || row[0] == nullptr) {
        throw runtime_error("Alice not found");
    }

    return row[0];
}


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

        cout << "\nConnected successfully!\n";


        // Record original balance

        string originalBalance = getAliceBalance(db);

        cout << "\nOriginal balance: INR "
             << originalBalance << '\n';


        // Start transaction

        if (!db.beginTransaction()) {
            throw runtime_error(db.getLastError());
        }

        cout << "\nTransaction started!\n";


        // Temporarily increase Alice's balance by INR 100

        if (!db.execute(
            "UPDATE users "
            "SET balance = balance + 100.00 "
            "WHERE user_id = 1"
        )) {

            db.rollback();

            throw runtime_error(db.getLastError());
        }

        cout << "Temporary balance: INR "
             << getAliceBalance(db) << '\n';


        // Undo the transaction

        if (!db.rollback()) {
            throw runtime_error(db.getLastError());
        }

        cout << "\nTransaction rolled back!\n";


        // Verify balance

        string finalBalance = getAliceBalance(db);

        cout << "Final balance: INR "
             << finalBalance << '\n';


        if (finalBalance == originalBalance) {
            cout << "\nSUCCESS: Rollback verified!\n";
        } else {
            cout << "\nERROR: Balance does not match!\n";
            return 1;
        }


        cout << "\nTransaction test completed!\n";

    }
    catch (const exception& e) {

        cerr << "\nERROR: " << e.what() << '\n';

        return 1;
    }

    return 0;
}