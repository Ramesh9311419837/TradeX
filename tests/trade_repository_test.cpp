
#include <iostream>
#include <string>
#include <exception>
#include <iomanip>

#include "DatabaseConnection.h"
#include "OrderRepository.h"
#include "TradeRepository.h"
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

            throw runtime_error(db.getLastError());
        }

        cout << "\nConnected to TradeX database!\n";


        const long long buyId = 910001;
        const long long sellId = 910002;

        // Clean previous test records.

        if (!db.execute(
            "DELETE FROM trades WHERE buy_order_id IN (910001,910002) "
            "OR sell_order_id IN (910001,910002)"
        )) {
            throw runtime_error(db.getLastError());
        }

        if (!db.execute(
            "DELETE FROM orders WHERE order_id IN (910001,910002)"
        )) {
            throw runtime_error(db.getLastError());
        }


        // Create a BUY order and a SELL order.

        LimitOrder buyOrder(
            buyId, 1, 1,
            OrderSide::BUY,
            5,
            350000,
            1
        );

        LimitOrder sellOrder(
            sellId, 2, 1,
            OrderSide::SELL,
            5,
            349950,
            2
        );

        // Mark both orders as completely filled for this
        // repository test.

        buyOrder.fill(5);
        sellOrder.fill(5);

        OrderRepository orderRepository;

        cout << "\n--- Saving Test Orders ---\n";

        if (!orderRepository.save(db, buyOrder)) {
            throw runtime_error(db.getLastError());
        }

        if (!orderRepository.save(db, sellOrder)) {
            throw runtime_error(db.getLastError());
        }

        cout << "Both orders saved successfully!\n";


        // Create an executed trade:
        // 5 shares at INR 3499.50.

        Trade trade(
            buyId,
            sellId,
            1,
            349950,
            5
        );

        TradeRepository tradeRepository;

        cout << "\n--- Saving Trade ---\n";

        if (!tradeRepository.save(db, trade)) {
            throw runtime_error(
                "Trade save failed: " + db.getLastError()
            );
        }

        cout << "Trade saved successfully!\n";


        // Retrieve trades associated with the BUY order.

        cout << "\n--- Retrieving Trade ---\n";

        auto savedTrades =
            tradeRepository.findByOrder(db, buyId);

        cout << "Trades retrieved: "
             << savedTrades.size() << '\n';

        for (const Trade& savedTrade : savedTrades) {

            cout << "\nBuy Order ID: "
                 << savedTrade.getBuyOrderId() << '\n';

            cout << "Sell Order ID: "
                 << savedTrade.getSellOrderId() << '\n';

            cout << "Stock ID: "
                 << savedTrade.getStockId() << '\n';

            long long price =
                savedTrade.getExecutionPricePaise();

            cout << "Execution Price: INR "
                 << price / 100 << "."
                 << setw(2) << setfill('0')
                 << price % 100 << setfill(' ')
                 << '\n';

            cout << "Quantity: "
                 << savedTrade.getQuantity() << '\n';
        }


        if (savedTrades.size() != 1 ||
            savedTrades[0].getBuyOrderId() != buyId ||
            savedTrades[0].getSellOrderId() != sellId ||
            savedTrades[0].getExecutionPricePaise() != 349950 ||
            savedTrades[0].getQuantity() != 5) {

            throw runtime_error("Trade verification failed");
        }

        cout << "\nSUCCESS: Trade saved and verified in MySQL!\n";


        cout << "\nTrade repository test completed!\n";

    }
    catch (const exception& e) {

        cerr << "\nERROR: " << e.what() << '\n';

        return 1;
    }

    return 0;
}
