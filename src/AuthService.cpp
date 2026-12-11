
#include "AuthService.h"
#include "DatabaseConnection.h"

#include <sodium.h>
#include <mysql.h>

#include <memory>
#include <string>
#include <vector>
#include <chrono>
#include <stdexcept>
#include <limits>
#include <algorithm>


namespace {

// ---------------------------------------------------------
// Encode arbitrary text as a safe MySQL UTF-8 hex expression.
// ---------------------------------------------------------

std::string mysqlTextExpression(const std::string& value) {

    static const char digits[] = "0123456789ABCDEF";

    std::string hex;
    hex.reserve(value.size() * 2);

    for (unsigned char byte : value) {
        hex += digits[byte >> 4];
        hex += digits[byte & 0x0F];
    }

    return "CONVERT(0x" + hex + " USING utf8mb4)";
}


// ---------------------------------------------------------
// Base64 URL-safe encoding, without padding.
// ---------------------------------------------------------

std::string base64UrlEncode(
    const unsigned char* data,
    std::size_t length
) {

    static const char alphabet[] =
        "ABCDEFGHIJKLMNOPQRSTUVWXYZ"
        "abcdefghijklmnopqrstuvwxyz"
        "0123456789-_";

    std::string output;

    int buffer = 0;
    int bits = -6;

    for (std::size_t i = 0; i < length; ++i) {

        buffer = (buffer << 8) | data[i];
        bits += 8;

        while (bits >= 0) {
            output.push_back(
                alphabet[(buffer >> bits) & 0x3F]
            );

            bits -= 6;
        }
    }

    if (bits > -6) {
        output.push_back(
            alphabet[((buffer << 8) >> (bits + 8)) & 0x3F]
        );
    }

    return output;
}


std::string base64UrlEncode(const std::string& value) {

    return base64UrlEncode(
        reinterpret_cast<const unsigned char*>(value.data()),
        value.size()
    );
}


// ---------------------------------------------------------
// Base64 URL-safe decoding.
// ---------------------------------------------------------

bool base64UrlDecode(
    const std::string& input,
    std::vector<unsigned char>& output
) {

    static const std::string alphabet =
        "ABCDEFGHIJKLMNOPQRSTUVWXYZ"
        "abcdefghijklmnopqrstuvwxyz"
        "0123456789-_";

    output.clear();

    int buffer = 0;
    int bits = -8;

    for (unsigned char character : input) {

        std::size_t value = alphabet.find(
            static_cast<char>(character)
        );

        if (value == std::string::npos) {
            return false;
        }

        buffer = (buffer << 6) | static_cast<int>(value);
        bits += 6;

        if (bits >= 0) {
            output.push_back(
                static_cast<unsigned char>(
                    (buffer >> bits) & 0xFF
                )
            );

            bits -= 8;
        }
    }

    return true;
}


// ---------------------------------------------------------
// Parse an integer claim from JWT payload.
// ---------------------------------------------------------

bool readJsonInteger(
    const std::string& json,
    const std::string& key,
    long long& value
) {

    std::string marker = "\"" + key + "\":";

    std::size_t position = json.find(marker);

    if (position == std::string::npos) {
        return false;
    }

    position += marker.size();

    while (
        position < json.size() &&
        (json[position] == ' ' || json[position] == '\t')
    ) {
        ++position;
    }

    std::size_t end = position;

    while (
        end < json.size() &&
        json[end] >= '0' &&
        json[end] <= '9'
    ) {
        ++end;
    }

    if (end == position) {
        return false;
    }

    try {
        value = std::stoll(json.substr(position, end - position));
        return true;
    }
    catch (...) {
        return false;
    }
}


// ---------------------------------------------------------
// Registration input validation.
// ---------------------------------------------------------

bool validName(const std::string& name) {

    if (name.size() < 2 || name.size() > 100) {
        return false;
    }

    for (unsigned char character : name) {
        if (character < 32) {
            return false;
        }
    }

    return true;
}


bool validEmail(const std::string& email) {

    if (email.size() < 6 || email.size() > 150) {
        return false;
    }

    std::size_t at = email.find('@');

    if (
        at == std::string::npos ||
        at == 0 ||
        at == email.size() - 1 ||
        email.find('@', at + 1) != std::string::npos
    ) {
        return false;
    }

    std::size_t dot = email.find('.', at + 1);

    if (
        dot == std::string::npos ||
        dot == at + 1 ||
        dot == email.size() - 1
    ) {
        return false;
    }

    for (unsigned char character : email) {
        if (character <= 32 || character == 127) {
            return false;
        }
    }

    return true;
}


// ---------------------------------------------------------
// Retrieve generated user ID.
// ---------------------------------------------------------

int getLastUserId(DatabaseConnection& db) {

    MYSQL_RES* raw =
        db.executeSelect("SELECT LAST_INSERT_ID()");

    if (raw == nullptr) {
        throw std::runtime_error(db.getLastError());
    }

    std::unique_ptr<MYSQL_RES, decltype(&mysql_free_result)>
        result(raw, &mysql_free_result);

    MYSQL_ROW row = mysql_fetch_row(result.get());

    if (row == nullptr || row[0] == nullptr) {
        throw std::runtime_error(
            "Could not retrieve generated user ID"
        );
    }

    long long id = std::stoll(row[0]);

    if (
        id <= 0 ||
        id > std::numeric_limits<int>::max()
    ) {
        throw std::runtime_error("Invalid generated user ID");
    }

    return static_cast<int>(id);
}

} // namespace


// =========================================================
// Constructor: derive a 32-byte JWT signing key.
// =========================================================

AuthService::AuthService(const std::string& secret) {

    if (secret.size() < 32) {
        throw std::invalid_argument(
            "TRADEX_JWT_SECRET must contain at least 32 characters"
        );
    }

    if (sodium_init() < 0) {
        throw std::runtime_error(
            "Could not initialize libsodium"
        );
    }

    if (
        crypto_generichash(
            jwtKey.data(),
            jwtKey.size(),
            reinterpret_cast<const unsigned char*>(secret.data()),
            static_cast<unsigned long long>(secret.size()),
            nullptr,
            0
        ) != 0
    ) {
        throw std::runtime_error(
            "Could not derive JWT signing key"
        );
    }
}


AuthService::~AuthService() {
    sodium_memzero(jwtKey.data(), jwtKey.size());
}


// =========================================================
// Generate a one-hour HS256 JWT.
// =========================================================

std::string AuthService::createToken(int userId) const {

    if (userId <= 0) {
        throw std::invalid_argument("Invalid user ID");
    }

    const std::string header =
        R"({"alg":"HS256","typ":"JWT"})";

    const long long now =
        std::chrono::duration_cast<std::chrono::seconds>(
            std::chrono::system_clock::now().time_since_epoch()
        ).count();

    const long long expiry = now + 3600;

    const std::string payload =
        "{\"sub\":" + std::to_string(userId) +
        ",\"iat\":" + std::to_string(now) +
        ",\"exp\":" + std::to_string(expiry) +
        "}";

    const std::string encodedHeader =
        base64UrlEncode(header);

    const std::string encodedPayload =
        base64UrlEncode(payload);

    const std::string signingInput =
        encodedHeader + "." + encodedPayload;

    unsigned char signature[
        crypto_auth_hmacsha256_BYTES
    ];

    if (
        crypto_auth_hmacsha256(
            signature,
            reinterpret_cast<const unsigned char*>(
                signingInput.data()
            ),
            static_cast<unsigned long long>(
                signingInput.size()
            ),
            jwtKey.data()
        ) != 0
    ) {
        throw std::runtime_error(
            "Could not sign authentication token"
        );
    }

    std::string encodedSignature =
        base64UrlEncode(signature, sizeof(signature));

    sodium_memzero(signature, sizeof(signature));

    return signingInput + "." + encodedSignature;
}


// =========================================================
// Register a new account.
//
// NEW ACCOUNT:
// Balance          = Rs. 100000.00
// Reserved balance = Rs. 0.00
// Available balance = Rs. 100000.00
// =========================================================

AuthResult AuthService::registerAccount(
    DatabaseConnection& db,
    const std::string& name,
    const std::string& email,
    const std::string& password
) const {

    AuthResult result;

    try {

        if (!db.isConnected()) {
            throw std::runtime_error(
                "Database is not connected"
            );
        }

        if (!validName(name)) {
            throw std::invalid_argument(
                "Name must contain 2 to 100 characters"
            );
        }

        if (!validEmail(email)) {
            throw std::invalid_argument(
                "Enter a valid email address"
            );
        }

        if (password.size() < 12 || password.size() > 128) {
            throw std::invalid_argument(
                "Password must contain 12 to 128 characters"
            );
        }

        // Hash password using Argon2id.
        char passwordHash[crypto_pwhash_STRBYTES];

        if (
            crypto_pwhash_str_alg(
                passwordHash,
                password.c_str(),
                static_cast<unsigned long long>(
                    password.size()
                ),
                crypto_pwhash_OPSLIMIT_INTERACTIVE,
                crypto_pwhash_MEMLIMIT_INTERACTIVE,
                crypto_pwhash_ALG_ARGON2ID13
            ) != 0
        ) {
            throw std::runtime_error(
                "Password hashing failed"
            );
        }

        // Encode user-provided values safely for MySQL.
        //
        // IMPORTANT:
        // Previous version used 0.00 for balance.
        // New accounts now receive Rs. 100000.00.

        std::string query =
            "INSERT INTO users "
            "(name,email,password_hash,balance,reserved_balance) "
            "VALUES (" +
            mysqlTextExpression(name) + ", " +
            mysqlTextExpression(email) + ", " +
            mysqlTextExpression(passwordHash) +
            ", 100000.00, 0.00)";

        sodium_memzero(passwordHash, sizeof(passwordHash));

        if (!db.execute(query)) {
            throw std::runtime_error(
                "Could not register account. "
                "The email may already be registered. Database: " +
                db.getLastError()
            );
        }

        result.userId = getLastUserId(db);

        result.success = true;
        result.name = name;
        result.email = email;
        result.message = "Account created successfully.";

        return result;
    }
    catch (const std::exception& error) {

        result.success = false;
        result.message = error.what();

        return result;
    }
}


// =========================================================
// Login with email and password.
// =========================================================

AuthResult AuthService::login(
    DatabaseConnection& db,
    const std::string& email,
    const std::string& password
) const {

    AuthResult result;

    try {

        if (!db.isConnected()) {
            throw std::runtime_error(
                "Database is not connected"
            );
        }

        if (
            !validEmail(email) ||
            password.empty() ||
            password.size() > 128
        ) {
            throw std::invalid_argument(
                "Invalid email or password"
            );
        }

        std::string query =
            "SELECT user_id,name,email,password_hash "
            "FROM users WHERE email = " +
            mysqlTextExpression(email) +
            " LIMIT 1";

        MYSQL_RES* raw = db.executeSelect(query);

        if (raw == nullptr) {
            throw std::runtime_error(db.getLastError());
        }

        std::unique_ptr<MYSQL_RES, decltype(&mysql_free_result)>
            databaseResult(raw, &mysql_free_result);

        MYSQL_ROW row = mysql_fetch_row(databaseResult.get());

        if (
            row == nullptr ||
            row[0] == nullptr ||
            row[1] == nullptr ||
            row[2] == nullptr ||
            row[3] == nullptr
        ) {
            result.message = "Invalid email or password";
            return result;
        }

        int userId = std::stoi(row[0]);

        std::string name(row[1]);
        std::string storedEmail(row[2]);
        std::string storedHash(row[3]);

        // Verify Argon2id password hash.
        if (
            crypto_pwhash_str_verify(
                storedHash.c_str(),
                password.c_str(),
                static_cast<unsigned long long>(
                    password.size()
                )
            ) != 0
        ) {
            result.message = "Invalid email or password";
            return result;
        }

        result.token = createToken(userId);

        result.success = true;
        result.userId = userId;
        result.name = name;
        result.email = storedEmail;
        result.message = "Login successful.";

        return result;
    }
    catch (const std::exception& error) {

        result.success = false;
        result.message = error.what();

        return result;
    }
}


// =========================================================
// Verify JWT signature and expiry.
// =========================================================

std::optional<int> AuthService::verifyToken(
    const std::string& token
) const {

    try {

        if (token.empty() || token.size() > 4096) {
            return std::nullopt;
        }

        std::size_t firstDot = token.find('.');

        if (firstDot == std::string::npos) {
            return std::nullopt;
        }

        std::size_t secondDot =
            token.find('.', firstDot + 1);

        if (
            secondDot == std::string::npos ||
            token.find('.', secondDot + 1) != std::string::npos
        ) {
            return std::nullopt;
        }

        std::string encodedHeader =
            token.substr(0, firstDot);

        std::string encodedPayload =
            token.substr(
                firstDot + 1,
                secondDot - firstDot - 1
            );

        std::string encodedSignature =
            token.substr(secondDot + 1);

        // Accept only the exact HS256 JWT header.
        const std::string expectedHeader =
            base64UrlEncode(
                R"({"alg":"HS256","typ":"JWT"})"
            );

        if (encodedHeader != expectedHeader) {
            return std::nullopt;
        }

        // Decode supplied signature.
        std::vector<unsigned char> suppliedSignature;

        if (
            !base64UrlDecode(
                encodedSignature,
                suppliedSignature
            )
        ) {
            return std::nullopt;
        }

        if (
            suppliedSignature.size() !=
            crypto_auth_hmacsha256_BYTES
        ) {
            return std::nullopt;
        }

        // Recompute HMAC over header.payload.
        std::string signingInput =
            encodedHeader + "." + encodedPayload;

        unsigned char expectedSignature[
            crypto_auth_hmacsha256_BYTES
        ];

        if (
            crypto_auth_hmacsha256(
                expectedSignature,
                reinterpret_cast<const unsigned char*>(
                    signingInput.data()
                ),
                static_cast<unsigned long long>(
                    signingInput.size()
                ),
                jwtKey.data()
            ) != 0
        ) {
            return std::nullopt;
        }

        bool signatureMatches =
            sodium_memcmp(
                expectedSignature,
                suppliedSignature.data(),
                crypto_auth_hmacsha256_BYTES
            ) == 0;

        sodium_memzero(
            expectedSignature,
            sizeof(expectedSignature)
        );

        if (!signatureMatches) {
            return std::nullopt;
        }

        // Decode and validate payload claims.
        std::vector<unsigned char> payloadBytes;

        if (
            !base64UrlDecode(
                encodedPayload,
                payloadBytes
            )
        ) {
            return std::nullopt;
        }

        std::string payload(
            payloadBytes.begin(),
            payloadBytes.end()
        );

        long long userId = 0;
        long long issuedAt = 0;
        long long expiry = 0;

        if (
            !readJsonInteger(payload, "sub", userId) ||
            !readJsonInteger(payload, "iat", issuedAt) ||
            !readJsonInteger(payload, "exp", expiry)
        ) {
            return std::nullopt;
        }

        if (
            userId <= 0 ||
            userId > std::numeric_limits<int>::max()
        ) {
            return std::nullopt;
        }

        const long long now =
            std::chrono::duration_cast<std::chrono::seconds>(
                std::chrono::system_clock::now().time_since_epoch()
            ).count();

        if (
            issuedAt > now + 60 ||
            expiry <= now ||
            expiry <= issuedAt ||
            expiry - issuedAt > 3600
        ) {
            return std::nullopt;
        }

        return static_cast<int>(userId);
    }
    catch (...) {
        return std::nullopt;
    }
}
