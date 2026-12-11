
#include <iostream>
#include <memory>

#include "OrderBook.h"
#include "LimitOrder.h"

using namespace std;

int main() {

    // Create an order book for TCS (stock ID = 1)
    OrderBook book;

    // Bob arrives first: BUY 40 at INR 3400
    shared_ptr<Order> bob = make_shared<LimitOrder>(
        101, 2, 1,
        OrderSide::BUY,
        40,
        340000,
        1
    );

    // Alice arrives second: BUY 30 at INR 3500
    shared_ptr<Order> alice = make_shared<LimitOrder>(
        102, 1, 1,
        OrderSide::BUY,
        30,
        350000,
        2
    );

    // Charlie arrives third: BUY 15 at INR 3500
    shared_ptr<Order> charlie = make_shared<LimitOrder>(
        103, 3, 1,
        OrderSide::BUY,
        15,
        350000,
        3
    );

    // David: SELL 20 at INR 3550
    shared_ptr<Order> david = make_shared<LimitOrder>(
        104, 4, 1,
        OrderSide::SELL,
        20,
        355000,
        4
    );

    // Eva: SELL 10 at INR 3450
    shared_ptr<Order> eva = make_shared<LimitOrder>(
        105, 5, 1,
        OrderSide::SELL,
        10,
        345000,
        5
    );

    // Add orders to the order book

    cout << "\n--- Adding Orders ---\n";

    cout << "Bob: "
         << book.addOrder(bob) << '\n';

    cout << "Alice: "
         << book.addOrder(alice) << '\n';

    cout << "Charlie: "
         << book.addOrder(charlie) << '\n';

    cout << "David: "
         << book.addOrder(david) << '\n';

    cout << "Eva: "
         << book.addOrder(eva) << '\n';

    // Display complete order book

    book.display();

    // Find the best BUY order

    cout << "\n--- Best BUY Order ---\n";

    auto bestBuy = book.getBestBuy();

    if (bestBuy != nullptr) {
        cout << "Order ID: "
             << bestBuy->getOrderId() << '\n';

        cout << "User ID: "
             << bestBuy->getUserId() << '\n';

        cout << "Sequence: "
             << bestBuy->getSequenceNumber() << '\n';
    }

    // Find the best SELL order

    cout << "\n--- Best SELL Order ---\n";

    auto bestSell = book.getBestSell();

    if (bestSell != nullptr) {
        cout << "Order ID: "
             << bestSell->getOrderId() << '\n';

        cout << "User ID: "
             << bestSell->getUserId() << '\n';

        cout << "Sequence: "
             << bestSell->getSequenceNumber() << '\n';
    }

    // Partially fill Alice's order

    cout << "\n--- Partial Execution of Alice's Order ---\n";

    alice->fill(10);

    cout << "Remaining quantity: "
         << alice->getRemainingQuantity() << '\n';

    cout << "Status: "
         << toString(alice->getStatus()) << '\n';

    // Cancel Alice's remaining order

    cout << "\n--- Cancel Alice's Remaining Order ---\n";

    alice->cancel();

    book.removeOrder(alice->getOrderId());

    // Check next BUY order

    auto nextBuy = book.getBestBuy();

    if (nextBuy != nullptr) {
        cout << "Next BUY Order ID: "
             << nextBuy->getOrderId() << '\n';
    }

    // Final order book

    book.display();

    cout << "\nTotal BUY Orders: "
         << book.getBuyOrderCount() << '\n';

    cout << "Total SELL Orders: "
         << book.getSellOrderCount() << '\n';

    return 0;
}
