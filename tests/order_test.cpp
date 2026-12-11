#include <iostream>

#include "Order.h"
#include "LimitOrder.h"
#include "MarketOrder.h"

using namespace std;

void displayOrder(const Order& order) {

    cout << "\n----- ORDER DETAILS -----\n";

    cout << "Order ID: "
         << order.getOrderId() << '\n';

    cout << "User ID: "
         << order.getUserId() << '\n';

    cout << "Stock ID: "
         << order.getStockId() << '\n';

    cout << "Side: "
         << toString(order.getSide()) << '\n';

    cout << "Type: "
         << toString(order.getType()) << '\n';

    cout << "Quantity: "
         << order.getQuantity() << '\n';

    cout << "Filled Quantity: "
         << order.getFilledQuantity() << '\n';

    cout << "Remaining Quantity: "
         << order.getRemainingQuantity() << '\n';

    cout << "Status: "
         << toString(order.getStatus()) << '\n';

    if (order.getLimitPricePaise().has_value()) {

        long long price = *order.getLimitPricePaise();

        cout << "Limit Price: INR "
             << price / 100 << "."
             << price % 100 << '\n';

    } else {

        cout << "Limit Price: Not applicable\n";
    }
}

int main() {

    // Create Alice's BUY limit order

    LimitOrder aliceOrder(
        101,
        1,
        1,
        OrderSide::BUY,
        50,
        350000,
        1
    );

    cout << "\n===== ALICE'S LIMIT ORDER =====\n";

    displayOrder(aliceOrder);

    // Partially execute Alice's order

    cout << "\n--- Execute 20 Shares ---\n";

    aliceOrder.fill(20);

    displayOrder(aliceOrder);

    // Cancel remaining quantity

    cout << "\n--- Cancel Remaining Order ---\n";

    aliceOrder.cancel();

    displayOrder(aliceOrder);

    // Create Bob's SELL market order

    MarketOrder bobOrder(
        102,
        2,
        1,
        OrderSide::SELL,
        20,
        2
    );

    cout << "\n===== BOB'S MARKET ORDER =====\n";

    displayOrder(bobOrder);

    // Execute entire market order

    cout << "\n--- Execute 20 Shares ---\n";

    bobOrder.fill(20);

    displayOrder(bobOrder);

    return 0;
}