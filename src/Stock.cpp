#include "Stock.h"

#include <iostream>
#include <iomanip>
#include <stdexcept>

Stock::Stock(
    int stockId,
    const std::string& symbol,
    const std::string& companyName,
    long long currentPricePaise
)
    : stockId(stockId),
      symbol(symbol),
      companyName(companyName),
      currentPricePaise(currentPricePaise) {

    if (stockId <= 0 ||
        symbol.empty() ||
        companyName.empty() ||
        currentPricePaise <= 0) {

        throw std::invalid_argument("Invalid stock information");
    }
}

// Getters

int Stock::getStockId() const {
    return stockId;
}

const std::string& Stock::getSymbol() const {
    return symbol;
}

const std::string& Stock::getCompanyName() const {
    return companyName;
}

long long Stock::getCurrentPricePaise() const {
    return currentPricePaise;
}

// Update price

bool Stock::updatePrice(long long newPricePaise) {

    if (newPricePaise <= 0) {
        return false;
    }

    currentPricePaise = newPricePaise;

    return true;
}

// Display stock information

void Stock::displayInfo() const {

    std::cout << "\n----- Stock Information -----\n";

    std::cout << "Stock ID: " << stockId << '\n';
    std::cout << "Symbol: " << symbol << '\n';
    std::cout << "Company: " << companyName << '\n';

    std::cout << "Current Price: INR "
              << currentPricePaise / 100
              << "."
              << std::setw(2)
              << std::setfill('0')
              << currentPricePaise % 100
              << std::setfill(' ')
              << '\n';
}