
#pragma once

#include "User.h"
#include "Portfolio.h"

class Trader : public User {

private:
    Portfolio portfolio;

public:

    Trader(
        int userId,
        const std::string& name,
        const std::string& email,
        long long balancePaise,
        long long reservedBalancePaise = 0
    );

    std::string getRole() const override;

    // Access trader's portfolio
    Portfolio& getPortfolio();
    const Portfolio& getPortfolio() const;

    // Reserve money for a BUY order
    bool reserveFunds(long long amountPaise);

    // Release reserved money
    bool releaseFunds(long long amountPaise);

    // Deduct money after a BUY trade executes
    bool settleBuy(long long executionCostPaise);

    // Credit money after a SELL trade executes
    bool creditFunds(long long proceedsPaise);
};
