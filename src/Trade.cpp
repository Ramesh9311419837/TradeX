#include "Trade.h"

#include <iostream>
#include <iomanip>
#include <stdexcept>

Trade::Trade(
    long long buyOrderId,
    long long sellOrderId,
    int stockId,
    long long executionPricePaise,
    int quantity
)
    : buyOrderId(buyOrderId),
      sellOrderId(sellOrderId),
      stockId(stockId),
      executionPricePaise(executionPricePaise),
      quantity(quantity) {

    if (buyOrderId <= 0 ||
        sellOrderId <= 0 ||
        stockId <= 0 ||
        executionPricePaise <= 0 ||
        quantity <= 0) {

        throw std::invalid_argument("Invalid trade information");
    }
}

long long Trade::getBuyOrderId() const {
    return buyOrderId;
}

long long Trade::getSellOrderId() const {
    return sellOrderId;
}

int Trade::getStockId() const {
    return stockId;
}

long long Trade::getExecutionPricePaise() const {
    return executionPricePaise;
}

int Trade::getQuantity() const {
    return quantity;
}

void Trade::display() const {

    std::cout << "\n----- EXECUTED TRADE -----\n";

    std::cout << "Buy Order ID: "
              << buyOrderId << '\n';

    std::cout << "Sell Order ID: "
              << sellOrderId << '\n';

    std::cout << "Stock ID: "
              << stockId << '\n';

    std::cout << "Execution Price: INR "
              << executionPricePaise / 100
              << "."
              << std::setw(2)
              << std::setfill('0')
              << executionPricePaise % 100
              << std::setfill(' ')
              << '\n';

    std::cout << "Quantity: "
              << quantity << '\n';

    std::cout << "Trade Value: INR "
              << (executionPricePaise * quantity) / 100
              << '\n';
}