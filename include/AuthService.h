
#pragma once

#include <array>
#include <optional>
#include <string>

class DatabaseConnection;

struct AuthResult {

    bool success = false;

    int userId = 0;

    std::string name;
    std::string email;
    std::string token;
    std::string message;
};


class AuthService {

private:

    std::array<unsigned char, 32> jwtKey{};

    std::string createToken(int userId) const;

public:

    // The signing secret must come from an environment variable.
    explicit AuthService(const std::string& secret);

    ~AuthService();

    AuthService(const AuthService&) = delete;
    AuthService& operator=(const AuthService&) = delete;

    // Register a new user with an Argon2id password hash.
    AuthResult registerAccount(
        DatabaseConnection& db,
        const std::string& name,
        const std::string& email,
        const std::string& password
    ) const;

    // Verify credentials and generate a JWT.
    AuthResult login(
        DatabaseConnection& db,
        const std::string& email,
        const std::string& password
    ) const;

    // Return the authenticated user ID, or nullopt for an invalid token.
    std::optional<int> verifyToken(
        const std::string& token
    ) const;
};
