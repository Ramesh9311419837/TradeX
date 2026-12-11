#include <iostream>
#include <string>
#include <exception>

#include "UserRepository.h"
#include "PortfolioRepository.h"

using namespace std;

int main() {

    try {

        DatabaseConnection db;

        string password;

        cout << "Enter tradex_app password: ";
        getline(cin, password);

        // Connect using application account

        if (!db.connect(
                "127.0.0.1",
                "tradex_app",
                password,
                "tradex_db",
                3306
            )) {

            cout << "Database connection failed: "
                 << db.getLastError() << '\n';

            return 1;
        }

        cout << "\nConnected to TradeX database!\n";


        // Load Alice from MySQL

        UserRepository userRepository;

        auto alice = userRepository.findById(db, 1);

        if (alice == nullptr) {

            cout << "Alice not found!\n";

            return 1;
        }

        cout << "\n========== USER DETAILS ==========\n";

        alice->displayInfo();


        // Load Alice's actual portfolio from MySQL

        PortfolioRepository portfolioRepository;

        size_t count =
            portfolioRepository.loadForTrader(db, *alice);

        cout << "\nHoldings loaded: "
             << count << '\n';

        cout << "\n========== RESTORED PORTFOLIO ==========\n";

        alice->getPortfolio().display();


        // Verify TCS quantities

        cout << "\n========== TCS VALIDATION ==========\n";

        cout << "Total shares: "
             << alice->getPortfolio().getQuantity(1)
             << '\n';

        cout << "Reserved shares: "
             << alice->getPortfolio().getReservedQuantity(1)
             << '\n';

        cout << "Available shares: "
             << alice->getPortfolio().getAvailableQuantity(1)
             << '\n';


        cout << "\nPortfolio repository test completed!\n";

    }
    catch (const exception& e) {

        cerr << "\nERROR: " << e.what() << '\n';

        return 1;
    }

    return 0;
}