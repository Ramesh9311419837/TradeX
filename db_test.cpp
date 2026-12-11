#include <iostream>
#include <string>
#include "include/DatabaseConnection.h"

using namespace std;

int main() {

    DatabaseConnection db;

    string password;

    cout << "Enter MySQL root password: ";
    getline(cin, password);

    // Connect to TradeX database
    if (!db.connect(
            "127.0.0.1",
            "root",
            password,
            "tradex_db",
            3306
        )) {

        cout << "Connection failed: "
             << db.getLastError() << endl;

        return 1;
    }

    cout << "\nConnected to TradeX database!" << endl;

    // Fetch users
    MYSQL_RES* result =
        db.executeSelect("SELECT user_id, name, balance FROM users");

    if (result == nullptr) {
        cout << "Query failed: "
             << db.getLastError() << endl;

        return 1;
    }

    MYSQL_ROW row;

    cout << "\n--- TradeX Users ---\n";

    while ((row = mysql_fetch_row(result)) != nullptr) {
        cout << "ID: " << row[0]
             << " | Name: " << row[1]
             << " | Balance: " << row[2]
             << endl;
    }

    mysql_free_result(result);

    cout << "\nDatabase test completed!" << endl;

    return 0;
}