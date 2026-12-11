#include "Portfolio.h"

#include <iostream>
#include <iomanip>
#include <limits>

// Add shares after a BUY trade

bool Portfolio::addShares(
    int stockId,
    int quantity,
    long long purchasePricePaise
) {

    if (stockId <= 0 ||
        quantity <= 0 ||
        purchasePricePaise <= 0) {

        return false;
    }

    Holding& holding = holdings[stockId];

    // Prevent integer overflow
    if (quantity > std::numeric_limits<int>::max()
                       - holding.quantity) {

        return false;
    }

    // Check multiplication overflow
    if (purchasePricePaise >
        std::numeric_limits<long long>::max() / quantity) {

        return false;
    }

    long long additionalCost =
        purchasePricePaise * quantity;

    // Check total cost overflow
    if (holding.totalCostPaise >
        std::numeric_limits<long long>::max() - additionalCost) {

        return false;
    }

    holding.quantity += quantity;
    holding.totalCostPaise += additionalCost;

    return true;
}


// Reserve shares for a SELL order

bool Portfolio::reserveShares(
    int stockId,
    int quantity
) {

    if (stockId <= 0 || quantity <= 0) {
        return false;
    }

    auto it = holdings.find(stockId);

    if (it == holdings.end()) {
        return false;
    }

    Holding& holding = it->second;

    int available =
        holding.quantity - holding.reservedQuantity;

    if (quantity > available) {
        return false;
    }

    holding.reservedQuantity += quantity;

    return true;
}


// Release reserved shares

bool Portfolio::releaseShares(
    int stockId,
    int quantity
) {

    if (quantity <= 0) {
        return false;
    }

    auto it = holdings.find(stockId);

    if (it == holdings.end()) {
        return false;
    }

    Holding& holding = it->second;

    if (quantity > holding.reservedQuantity) {
        return false;
    }

    holding.reservedQuantity -= quantity;

    return true;
}


// Complete a SELL trade

bool Portfolio::settleSell(
    int stockId,
    int quantity
) {

    if (quantity <= 0) {
        return false;
    }

    auto it = holdings.find(stockId);

    if (it == holdings.end()) {
        return false;
    }

    Holding& holding = it->second;

    // Shares must already be reserved
    if (quantity > holding.reservedQuantity ||
        quantity > holding.quantity) {

        return false;
    }

    // Remove the proportionate purchase cost
    // associated with shares being sold.

    long long costToRemove = 0;

    if (quantity == holding.quantity) {

        costToRemove = holding.totalCostPaise;

    } else {

        long long baseCost =
            holding.totalCostPaise / holding.quantity;

        long long remainder =
            holding.totalCostPaise % holding.quantity;

        costToRemove =
            baseCost * quantity +
            (remainder * quantity) / holding.quantity;
    }

    holding.quantity -= quantity;

    holding.reservedQuantity -= quantity;

    holding.totalCostPaise -= costToRemove;

    // Remove the entry if no shares remain
    if (holding.quantity == 0) {
        holdings.erase(it);
    }

    return true;
}


// Get total quantity

int Portfolio::getQuantity(int stockId) const {

    auto it = holdings.find(stockId);

    if (it == holdings.end()) {
        return 0;
    }

    return it->second.quantity;
}


// Get reserved quantity

int Portfolio::getReservedQuantity(int stockId) const {

    auto it = holdings.find(stockId);

    if (it == holdings.end()) {
        return 0;
    }

    return it->second.reservedQuantity;
}


// Get available quantity

int Portfolio::getAvailableQuantity(int stockId) const {

    auto it = holdings.find(stockId);

    if (it == holdings.end()) {
        return 0;
    }

    return it->second.quantity -
           it->second.reservedQuantity;
}


// Get average purchase price

long long Portfolio::getAveragePurchasePricePaise(
    int stockId
) const {

    auto it = holdings.find(stockId);

    if (it == holdings.end() || it->second.quantity == 0) {
        return 0;
    }

    return it->second.totalCostPaise /
           it->second.quantity;
}


// Display portfolio

void Portfolio::display() const {

    std::cout << "\n========== PORTFOLIO ==========\n";

    if (holdings.empty()) {
        std::cout << "No shares available.\n";
        return;
    }

    for (const auto& entry : holdings) {

        int stockId = entry.first;
        const Holding& holding = entry.second;

        long long averagePrice =
            holding.totalCostPaise / holding.quantity;

        std::cout << "\nStock ID: " << stockId << '\n';

        std::cout << "Total Shares: "
                  << holding.quantity << '\n';

        std::cout << "Reserved Shares: "
                  << holding.reservedQuantity << '\n';

        std::cout << "Available Shares: "
                  << holding.quantity -
                     holding.reservedQuantity << '\n';

        std::cout << "Average Purchase Price: INR "
                  << averagePrice / 100
                  << "."
                  << std::setw(2)
                  << std::setfill('0')
                  << averagePrice % 100
                  << std::setfill(' ')
                  << '\n';
    }
}