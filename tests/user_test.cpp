#include <iostream>
#include <exception>
#include "Trader.h"

using namespace std;

int main() {

    try {

        // Create Alice with INR 1,00,000
        // 1 rupee = 100 paise
        Trader alice(
            1,
            "Alice",
            "alice@tradex.com",
            10000000
        );

        alice.displayInfo();

        // First BUY order requires INR 60,000
        cout << "\n--- First BUY Order ---\n";

        if (alice.reserveFunds(6000000)) {
            cout << "INR 60,000 reserved successfully!\n";
        } else {
            cout << "Reservation failed!\n";
        }

        alice.displayInfo();

        // Second BUY order requires INR 50,000
        cout << "\n--- Second BUY Order ---\n";

        if (alice.reserveFunds(5000000)) {
            cout << "INR 50,000 reserved successfully!\n";
        } else {
            cout << "Order rejected: Insufficient balance!\n";
        }

        alice.displayInfo();

        // First order executes for INR 55,000
        cout << "\n--- BUY Trade Execution ---\n";

        if (alice.settleBuy(5500000)) {
            cout << "Trade executed for INR 55,000!\n";
        } else {
            cout << "Trade settlement failed!\n";
        }

        alice.displayInfo();

        // Release unused INR 5,000 reservation
        cout << "\n--- Release Remaining Reservation ---\n";

        if (alice.releaseFunds(500000)) {
            cout << "Remaining INR 5,000 released!\n";
        } else {
            cout << "Release failed!\n";
        }

        alice.displayInfo();

    }
    catch (const exception& e) {
        cerr << "Error: " << e.what() << endl;
        return 1;
    }

    return 0;
}