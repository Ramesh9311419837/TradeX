
#include <iostream>
#include <memory>
#include <vector>

#include "MatchingEngine.h"
#include "LimitOrder.h"
#include "MarketOrder.h"

using namespace std;

int main() {

    try {

        // Create matching engine for TCS
        MatchingEngine engine(1);

        // Charlie wants to sell 30 shares at INR 3400
        shared_ptr<Order> charlie = make_shared<LimitOrder>(
            201, 3, 1,
            OrderSide::SELL,
            30,
            340000,
            1
        );

        // David wants to sell 40 shares at INR 3450
        shared_ptr<Order> david = make_shared<LimitOrder>(
            202, 4, 1,
            OrderSide::SELL,
            40,
            345000,
            2
        );

        cout << "\n--- Submit SELL Orders ---\n";

        auto trades1 = engine.submitOrder(charlie);
        auto trades2 = engine.submitOrder(david);

        cout << "Charlie order submitted. Trades: "
             << trades1.size() << '\n';

        cout << "David order submitted. Trades: "
             << trades2.size() << '\n';

        engine.displayOrderBook();


        // Alice wants to BUY 50 shares at INR 3500
        shared_ptr<Order> alice = make_shared<LimitOrder>(
            203, 1, 1,
            OrderSide::BUY,
            50,
            350000,
            3
        );

        cout << "\n--- Submit Alice's BUY Order ---\n";

        vector<Trade> aliceTrades =
            engine.submitOrder(alice);

        cout << "\nTrades generated: "
             << aliceTrades.size() << '\n';

        for (const Trade& trade : aliceTrades) {
            trade.display();
        }

        cout << "\nAlice's Final Order Status: "
             << toString(alice->getStatus()) << '\n';

        cout << "Alice's Filled Quantity: "
             << alice->getFilledQuantity() << '\n';

        engine.displayOrderBook();


        // Submit a MARKET BUY for 25 shares
        shared_ptr<Order> marketBuy = make_shared<MarketOrder>(
            204, 2, 1,
            OrderSide::BUY,
            25,
            4
        );

        cout << "\n--- Submit MARKET BUY Order ---\n";

        vector<Trade> marketTrades =
            engine.submitOrder(marketBuy);

        cout << "\nTrades generated: "
             << marketTrades.size() << '\n';

        for (const Trade& trade : marketTrades) {
            trade.display();
        }

        cout << "\nMarket Order Status: "
             << toString(marketBuy->getStatus()) << '\n';

        cout << "Filled Quantity: "
             << marketBuy->getFilledQuantity() << '\n';

        cout << "Remaining Quantity: "
             << marketBuy->getRemainingQuantity() << '\n';


        // Submit a limit BUY that cannot match
        shared_ptr<Order> pendingBuy = make_shared<LimitOrder>(
            205, 2, 1,
            OrderSide::BUY,
            10,
            330000,
            5
        );

        cout << "\n--- Submit Non-Matching Limit BUY ---\n";

        auto pendingTrades = engine.submitOrder(pendingBuy);

        cout << "Generated Trades: "
             << pendingTrades.size() << '\n';

        cout << "Order Status: "
             << toString(pendingBuy->getStatus()) << '\n';

        engine.displayOrderBook();


        // Cancel the pending order
        cout << "\n--- Cancel Pending BUY Order ---\n";

        if (engine.cancelOrder(205)) {
            cout << "Order cancelled successfully!\n";
        } else {
            cout << "Cancellation failed!\n";
        }

        cout << "Order Status: "
             << toString(pendingBuy->getStatus()) << '\n';

        engine.displayOrderBook();


        // Test market order with no available seller
        shared_ptr<Order> emptyMarketBuy = make_shared<MarketOrder>(
            206, 1, 1,
            OrderSide::BUY,
            5,
            6
        );

        cout << "\n--- Market BUY With No Liquidity ---\n";

        auto emptyTrades =
            engine.submitOrder(emptyMarketBuy);

        cout << "Trades: " << emptyTrades.size() << '\n';

        cout << "Order Status: "
             << toString(emptyMarketBuy->getStatus()) << '\n';

        cout << "Filled Quantity: "
             << emptyMarketBuy->getFilledQuantity() << '\n';

        cout << "Unfilled Quantity: "
             << emptyMarketBuy->getRemainingQuantity() << '\n';


        cout << "\n========== MATCHING TEST COMPLETED ==========\n";

    }
    catch (const exception& e) {

        cerr << "Error: " << e.what() << endl;

        return 1;
    }

    return 0;
}
