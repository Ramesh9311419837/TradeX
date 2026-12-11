
#include <iostream>
#include <string>
#include <exception>

#include "StockRepository.h"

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

        StockRepository repository;

        cout << "\n========== ALL STOCKS ==========\n";

        auto stocks = repository.findAll(db);

        for (const Stock& stock : stocks) {
            stock.displayInfo();
        }

        cout << "\n========== STOCK BY ID ==========\n";

        Stock tcs = repository.findById(db, 1);

        tcs.displayInfo();

        cout << "\nStock repository test completed!\n";

    }
    catch (const exception& e) {

        cerr << "ERROR: " << e.what() << '\n';

        return 1;
    }

    return 0;
}
