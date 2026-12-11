
#include <iostream>
#include <memory>

#include "Exchange.h"
#include "LimitOrder.h"
#include "MarketOrder.h"

using namespace std;

void showResult(const OrderSubmissionResult& result) {

    cout << result.message << '\n';

    for (const Trade& trade : result.trades) {
        trade.display();
    }
}

int main() {

    try {

        Exchange exchange;

        // Create four traders

        auto alice = make_shared<Trader>(
            1, "Alice", "alice@tradex.com", 50000000
        );

        auto bob = make_shared<Trader>(
            2, "Bob", "bob@tradex.com", 10000000
        );

        auto charlie = make_shared<Trader>(
            3, "Charlie", "charlie@tradex.com", 0
        );

        auto david = make_shared<Trader>(
            4, "David", "david@tradex.com", 0
        );

        // Initialize seller holdings for testing

        charlie->getPortfolio().addShares(
            1, 30, 340000
        );

        david->getPortfolio().addShares(
            1, 40, 345000
        );

        // Register traders

        exchange.addTrader(alice);
        exchange.addTrader(bob);
        exchange.addTrader(charlie);
        exchange.addTrader(david);

        // Register TCS

        exchange.addStock(1);

        cout << "\n========== INITIAL ACCOUNTS ==========\n";

        alice->displayInfo();
        charlie->getPortfolio().display();
        david->getPortfolio().display();


        // Charlie places SELL 30 at INR 3400

        cout << "\n========== CHARLIE SELL ORDER ==========\n";

        auto charlieOrder = make_shared<LimitOrder>(
            201, 3, 1,
            OrderSide::SELL,
            30,
            340000,
            1
        );

        auto result1 = exchange.submitOrder(charlieOrder);

        showResult(result1);


        // David places SELL 40 at INR 3450

        cout << "\n========== DAVID SELL ORDER ==========\n";

        auto davidOrder = make_shared<LimitOrder>(
            202, 4, 1,
            OrderSide::SELL,
            40,
            345000,
            2
        );

        auto result2 = exchange.submitOrder(davidOrder);

        showResult(result2);


        // Alice places BUY 50 at INR 3500

        cout << "\n========== ALICE BUY ORDER ==========\n";

        auto aliceOrder = make_shared<LimitOrder>(
            203, 1, 1,
            OrderSide::BUY,
            50,
            350000,
            3
        );

        auto result3 = exchange.submitOrder(aliceOrder);

        showResult(result3);


        // Check final accounts after first matching

        cout << "\n========== AFTER FIRST EXECUTION ==========\n";

        alice->displayInfo();
        alice->getPortfolio().display();

        charlie->displayInfo();
        charlie->getPortfolio().display();

        david->displayInfo();
        david->getPortfolio().display();


        // Bob places BUY 10 at INR 3300.
        // It should remain pending.

        cout << "\n========== BOB LIMIT BUY ==========\n";

        auto bobOrder = make_shared<LimitOrder>(
            204, 2, 1,
            OrderSide::BUY,
            10,
            330000,
            4
        );

        auto result4 = exchange.submitOrder(bobOrder);

        showResult(result4);

        bob->displayInfo();


        // Alice places SELL 5 at INR 3200.
        // It should match Bob's resting BUY at INR 3300.

        cout << "\n========== ALICE SELL ORDER ==========\n";

        auto aliceSell = make_shared<LimitOrder>(
            205, 1, 1,
            OrderSide::SELL,
            5,
            320000,
            5
        );

        auto result5 = exchange.submitOrder(aliceSell);

        showResult(result5);


        // Check both accounts after this execution

        cout << "\n========== AFTER SECOND EXECUTION ==========\n";

        alice->displayInfo();
        alice->getPortfolio().display();

        bob->displayInfo();
        bob->getPortfolio().display();


        // Cancel Bob's remaining BUY quantity

        cout << "\n========== CANCEL BOB'S ORDER ==========\n";

        if (exchange.cancelOrder(2, 204)) {
            cout << "Bob's remaining order cancelled!\n";
        } else {
            cout << "Cancellation failed!\n";
        }

        bob->displayInfo();


        // Try overselling David's reserved shares

        cout << "\n========== TEST OVERSELLING ==========\n";

        auto davidExtraSell = make_shared<LimitOrder>(
            206, 4, 1,
            OrderSide::SELL,
            1,
            340000,
            6
        );

        auto result6 = exchange.submitOrder(davidExtraSell);

        showResult(result6);


        // Try placing an unaffordable BUY order

        cout << "\n========== TEST INSUFFICIENT BALANCE ==========\n";

        auto aliceExtraBuy = make_shared<LimitOrder>(
            207, 1, 1,
            OrderSide::BUY,
            100,
            350000,
            7
        );

        auto result7 = exchange.submitOrder(aliceExtraBuy);

        showResult(result7);


        // Market SELL: no buyer is available.
        // Unfilled shares must be released.

        cout << "\n========== MARKET SELL WITHOUT BUYERS ==========\n";

        auto aliceMarketSell = make_shared<MarketOrder>(
            208, 1, 1,
            OrderSide::SELL,
            10,
            8
        );

        auto result8 = exchange.submitOrder(aliceMarketSell);

        showResult(result8);

        cout << "Market SELL status: "
             << toString(aliceMarketSell->getStatus()) << '\n';

        alice->getPortfolio().display();


        cout << "\n========== EXCHANGE TEST COMPLETED ==========\n";

    }
    catch (const exception& e) {

        cerr << "\nERROR: " << e.what() << endl;

        return 1;
    }

    return 0;
}
