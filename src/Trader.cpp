
#include "Trader.h"

#include <limits>

Trader::Trader(
    int userId,
    const std::string& name,
    const std::string& email,
    long long balancePaise,
    long long reservedBalancePaise
)
    : User(
        userId,
        name,
        email,
        balancePaise,
        reservedBalancePaise
    ) {
}

std::string Trader::getRole() const {
    return "TRADER";
}

Portfolio& Trader::getPortfolio() {
    return portfolio;
}

const Portfolio& Trader::getPortfolio() const {
    return portfolio;
}


// Reserve money for a BUY order

bool Trader::reserveFunds(long long amountPaise) {

    if (amountPaise <= 0) {
        return false;
    }

    if (amountPaise > getAvailableBalancePaise()) {
        return false;
    }

    reservedBalancePaise += amountPaise;

    return true;
}


// Release reserved money

bool Trader::releaseFunds(long long amountPaise) {

    if (amountPaise <= 0 ||
        amountPaise > reservedBalancePaise) {

        return false;
    }

    reservedBalancePaise -= amountPaise;

    return true;
}


// Settle an executed BUY trade

bool Trader::settleBuy(long long executionCostPaise) {

    if (executionCostPaise <= 0 ||
        executionCostPaise > reservedBalancePaise ||
        executionCostPaise > balancePaise) {

        return false;
    }

    balancePaise -= executionCostPaise;
    reservedBalancePaise -= executionCostPaise;

    return true;
}


// Credit proceeds after a SELL trade

bool Trader::creditFunds(long long proceedsPaise) {

    if (proceedsPaise <= 0) {
        return false;
    }

    if (proceedsPaise >
        std::numeric_limits<long long>::max() - balancePaise) {

        return false;
    }

    balancePaise += proceedsPaise;

    return true;
}
