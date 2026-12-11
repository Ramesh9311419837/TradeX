#pragma once

#include <string>

class Stock {
private:
    int stockId;
    std::string symbol;
    std::string companyName;

    // Price stored in paise
    long long currentPricePaise;

public:
    // Constructor
    Stock(
        int stockId,
        const std::string& symbol,
        const std::string& companyName,
        long long currentPricePaise
    );

    // Getters
    int getStockId() const;
    const std::string& getSymbol() const;
    const std::string& getCompanyName() const;
    long long getCurrentPricePaise() const;

    // Update stock price
    bool updatePrice(long long newPricePaise);

    // Display stock details
    void displayInfo() const;
};