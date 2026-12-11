
#pragma once

#include <mysql.h>
#include <string>

class DatabaseConnection {

private:
    MYSQL* connection;
    std::string lastError;
    bool transactionActive;

public:
    DatabaseConnection();

    ~DatabaseConnection();

    DatabaseConnection(const DatabaseConnection&) = delete;

    DatabaseConnection& operator=(
        const DatabaseConnection&
    ) = delete;

    // Connect to MySQL or TiDB Cloud.
    // If sslCaPath is provided, TLS and server verification
    // are enabled using that CA certificate.
    bool connect(
        const std::string& host,
        const std::string& username,
        const std::string& password,
        const std::string& database,
        unsigned int port = 3306,
        const std::string& sslCaPath = ""
    );

    void disconnect();

    bool isConnected() const;

    bool execute(const std::string& query);

    MYSQL_RES* executeSelect(const std::string& query);

    bool beginTransaction();
    bool commit();
    bool rollback();

    bool isTransactionActive() const;

    std::string getLastError() const;
};
