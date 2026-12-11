#include "User.h"

#include <iostream>
#include <iomanip>
#include <sstream>
#include <stdexcept>

// Helper function to display paise as rupees
namespace {
    std::string formatMoney(long long amountPaise) {
        std::ostringstream output;

        output << "INR "
               << amountPaise / 100
               << "."
               << std::setw(2)
               << std::setfill('0')
               << amountPaise % 100;

        return output.str();
    }
}

// Constructor
User::User(
    int userId,
    const std::string& name,
    const std::string& email,
    long long balancePaise,
    long long reservedBalancePaise
) {
    if (userId <= 0 ||
        balancePaise < 0 ||
        reservedBalancePaise < 0 ||
        reservedBalancePaise > balancePaise) {

        throw std::invalid_argument("Invalid user account details");
    }

    this->userId = userId;
    this->name = name;
    this->email = email;
    this->balancePaise = balancePaise;
    this->reservedBalancePaise = reservedBalancePaise;
}

// Getter functions
int User::getUserId() const {
    return userId;
}

const std::string& User::getName() const {
    return name;
}

const std::string& User::getEmail() const {
    return email;
}

long long User::getBalancePaise() const {
    return balancePaise;
}

long long User::getReservedBalancePaise() const {
    return reservedBalancePaise;
}

// Calculate available balance
long long User::getAvailableBalancePaise() const {
    return balancePaise - reservedBalancePaise;
}

// Display user information
void User::displayInfo() const {
    std::cout << "\n----- User Information -----\n";

    std::cout << "User ID: " << userId << '\n';
    std::cout << "Name: " << name << '\n';
    std::cout << "Email: " << email << '\n';
    std::cout << "Role: " << getRole() << '\n';

    std::cout << "Total Balance: "
              << formatMoney(balancePaise) << '\n';

    std::cout << "Reserved Balance: "
              << formatMoney(reservedBalancePaise) << '\n';

    std::cout << "Available Balance: "
              << formatMoney(getAvailableBalancePaise()) << '\n';
}