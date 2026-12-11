#include <iostream>
#include <exception>

#include "Trader.h"
#include "Stock.h"

using namespace std;

int main() {

    try {

        // Create TCS stock
        Stock tcs(
            1,
            "TCS",
            "Tata Consultancy Services",
            350000
        );

        tcs.displayInfo();

        // Create Alice
        Trader alice(
            1,
            "Alice",
            "alice@tradex.com",
            10000000
        );

        // Alice owns 20 TCS shares
        Portfolio& portfolio = alice.getPortfolio();

        cout << "\n--- Adding TCS Shares ---\n";

        if (portfolio.addShares(1, 20, 350000)) {
            cout << "20 TCS shares added!\n";
        }

        portfolio.display();

        // Try selling 30 shares
        cout << "\n--- Attempt to Sell 30 Shares ---\n";

        if (portfolio.reserveShares(1, 30)) {
            cout << "Sell order accepted!\n";
        } else {
            cout << "Order rejected: Insufficient shares!\n";
        }

        // Try selling 10 shares
        cout << "\n--- Attempt to Sell 10 Shares ---\n";

        if (portfolio.reserveShares(1, 10)) {
            cout << "10 shares reserved successfully!\n";
        }

        portfolio.display();

        // Execute sale of 5 shares
        cout << "\n--- Execute SELL Trade ---\n";

        if (portfolio.settleSell(1, 5)) {
            cout << "5 shares sold successfully!\n";
        }

        portfolio.display();

        // Release remaining 5 reserved shares
        cout << "\n--- Release Remaining Reservation ---\n";

        if (portfolio.releaseShares(1, 5)) {
            cout << "5 reserved shares released!\n";
        }

        portfolio.display();

    }
    catch (const exception& e) {

        cerr << "Error: " << e.what() << endl;

        return 1;
    }

    return 0;
}