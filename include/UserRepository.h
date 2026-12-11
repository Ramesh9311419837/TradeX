
#pragma once

#include "DatabaseConnection.h"
#include "Trader.h"

#include <memory>
#include <vector>

class UserRepository {

public:

    // Retrieve all users
    std::vector<std::shared_ptr<Trader>>
    findAll(DatabaseConnection& db) const;

    // Retrieve one user by ID
    std::shared_ptr<Trader>
    findById(DatabaseConnection& db, int userId) const;
};
