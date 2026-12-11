#pragma once

#include <string>

class User {
protected:
    int userId;
    std::string name;
    std::string email;

    // All money values are stored in paise.
    long long balancePaise;
    long long reservedBalancePaise;

public:
    // Constructor
    User(
        int userId,
        const std::string& name,
        const std::string& email,
        long long balancePaise,
        long long reservedBalancePaise = 0
    );

    // Virtual destructor
    virtual ~User() = default;

    // Getter functions
    int getUserId() const;
    const std::string& getName() const;
    const std::string& getEmail() const;

    long long getBalancePaise() const;
    long long getReservedBalancePaise() const;
    long long getAvailableBalancePaise() const;

    // Pure virtual function: makes User an abstract class
    virtual std::string getRole() const = 0;

    // Display user information
    virtual void displayInfo() const;
};