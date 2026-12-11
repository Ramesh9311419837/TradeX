
#include "DatabaseConnection.h"

#include <cstdlib>
#include <iostream>
#include <memory>
#include <string>

int main() {

    const char* host = std::getenv("TRADEX_DB_HOST");
    const char* portText = std::getenv("TRADEX_DB_PORT");
    const char* username = std::getenv("TRADEX_DB_USER");
    const char* password = std::getenv("TRADEX_DB_PASSWORD");
    const char* database = std::getenv("TRADEX_DB_NAME");
    const char* sslCa = std::getenv("TRADEX_DB_SSL_CA");

    if (!host || !portText || !username ||
        !password || !database || !sslCa) {

        std::cerr << "Database environment variables are missing.\n";
        return 1;
    }

    unsigned int port = 0;

    try {
        std::size_t position = 0;
        unsigned long parsed = std::stoul(portText, &position);

        if (position != std::string(portText).size() ||
            parsed == 0 || parsed > 65535) {
            throw std::invalid_argument("Invalid port");
        }

        port = static_cast<unsigned int>(parsed);
    }
    catch (...) {
        std::cerr << "Invalid database port.\n";
        return 1;
    }

    DatabaseConnection db;

    std::cout << "Connecting to TiDB Cloud...\n";

    if (!db.connect(
            host,
            username,
            password,
            database,
            port,
            sslCa)) {

        std::cerr << "Connection failed: "
                  << db.getLastError() << '\n';

        return 1;
    }

    std::cout << "Connected successfully!\n";

    MYSQL_RES* raw = db.executeSelect(
        "SELECT DATABASE(), VERSION()"
    );

    if (raw == nullptr) {
        std::cerr << "Query failed: "
                  << db.getLastError() << '\n';
        return 1;
    }

    std::unique_ptr<MYSQL_RES, decltype(&mysql_free_result)>
        result(raw, &mysql_free_result);

    MYSQL_ROW row = mysql_fetch_row(result.get());

    if (row == nullptr) {
        std::cerr << "No database information returned.\n";
        return 1;
    }

    std::cout << "Database: "
              << (row[0] ? row[0] : "unknown") << '\n';

    std::cout << "Server version: "
              << (row[1] ? row[1] : "unknown") << '\n';

    MYSQL_RES* countRaw = db.executeSelect(
        "SELECT "
        "(SELECT COUNT(*) FROM users), "
        "(SELECT COUNT(*) FROM stocks), "
        "(SELECT COUNT(*) FROM orders), "
        "(SELECT COUNT(*) FROM trades), "
        "(SELECT COUNT(*) FROM holdings), "
        "(SELECT COUNT(*) FROM transactions)"
    );

    if (countRaw == nullptr) {
        std::cerr << "Table verification failed: "
                  << db.getLastError() << '\n';
        return 1;
    }

    std::unique_ptr<MYSQL_RES, decltype(&mysql_free_result)>
        countResult(countRaw, &mysql_free_result);

    MYSQL_ROW counts = mysql_fetch_row(countResult.get());

    if (counts == nullptr) {
        std::cerr << "Could not read table counts.\n";
        return 1;
    }

    const char* names[] = {
        "users", "stocks", "orders",
        "trades", "holdings", "transactions"
    };

    std::cout << "\nCloud database record counts:\n";

    for (int i = 0; i < 6; ++i) {
        std::cout << names[i] << ": "
                  << (counts[i] ? counts[i] : "NULL") << '\n';
    }

    std::cout << "\nTiDB connection test passed.\n";

    return 0;
}
