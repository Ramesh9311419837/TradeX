#pragma once

#include <map>

class Portfolio {

private:

    struct Holding {
        int quantity = 0;
        int reservedQuantity = 0;

        // Total purchase cost, stored in paise
        long long totalCostPaise = 0;
    };

    // Key = Stock ID
    // Value = Holding information
    std::map<int, Holding> holdings;

public:

    // Add shares after a BUY trade
    bool addShares(
        int stockId,
        int quantity,
        long long purchasePricePaise
    );

    // Reserve shares for a SELL order
    bool reserveShares(int stockId, int quantity);

    // Release reserved shares
    bool releaseShares(int stockId, int quantity);

    // Complete a SELL trade
    bool settleSell(int stockId, int quantity);

    // Getter functions
    int getQuantity(int stockId) const;

    int getReservedQuantity(int stockId) const;

    int getAvailableQuantity(int stockId) const;

    long long getAveragePurchasePricePaise(int stockId) const;

    // Display holdings
    void display() const;
};