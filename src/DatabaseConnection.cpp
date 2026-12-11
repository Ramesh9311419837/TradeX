
// #include "DatabaseConnection.h"

// DatabaseConnection::DatabaseConnection()
//     : connection(nullptr),
//       transactionActive(false) {
// }


// DatabaseConnection::~DatabaseConnection() {
//     disconnect();
// }


// // Connect to MySQL or TiDB Cloud.
// // When sslCaPath is provided, require TLS and verify
// // the server certificate using the supplied CA.

// bool DatabaseConnection::connect(
//     const std::string& host,
//     const std::string& username,
//     const std::string& password,
//     const std::string& database,
//     unsigned int port,
//     const std::string& sslCaPath
// ) {

//     disconnect();

//     connection = mysql_init(nullptr);

//     if (connection == nullptr) {
//         lastError = "MySQL initialization failed";
//         return false;
//     }

//     unsigned long clientFlags = 0;

//     if (!sslCaPath.empty()) {

//         // Configure the trusted root CA.
//         if (mysql_options(
//                 connection,
//                 MYSQL_OPT_SSL_CA,
//                 sslCaPath.c_str()
//             ) != 0) {

//             lastError =
//                 std::string("Could not configure TLS CA: ") +
//                 mysql_error(connection);

//             mysql_close(connection);
//             connection = nullptr;
//             return false;
//         }

//         // Verify the server certificate.
//         my_bool verifyServerCertificate = 1;

//         if (mysql_options(
//                 connection,
//                 MYSQL_OPT_SSL_VERIFY_SERVER_CERT,
//                 &verifyServerCertificate
//             ) != 0) {

//             lastError =
//                 std::string("Could not enable TLS certificate verification: ") +
//                 mysql_error(connection);

//             mysql_close(connection);
//             connection = nullptr;
//             return false;
//         }

//         // Require an encrypted connection.
//         clientFlags |= CLIENT_SSL;
//     }

//     if (mysql_real_connect(
//             connection,
//             host.c_str(),
//             username.c_str(),
//             password.c_str(),
//             database.c_str(),
//             port,
//             nullptr,
//             clientFlags
//         ) == nullptr) {

//         lastError = mysql_error(connection);

//         mysql_close(connection);
//         connection = nullptr;

//         return false;
//     }

//     lastError.clear();

//     return true;
// }


// // Disconnect from MySQL or TiDB.

// void DatabaseConnection::disconnect() {

//     if (connection != nullptr) {

//         // Never leave an unfinished transaction open.

//         if (transactionActive) {
//             mysql_rollback(connection);
//             transactionActive = false;
//         }

//         mysql_close(connection);

//         connection = nullptr;
//     }
// }


// // Check connection.

// bool DatabaseConnection::isConnected() const {
//     return connection != nullptr;
// }


// // Execute INSERT, UPDATE, DELETE.

// bool DatabaseConnection::execute(
//     const std::string& query
// ) {

//     if (connection == nullptr) {
//         lastError = "Database is not connected";
//         return false;
//     }

//     if (mysql_query(connection, query.c_str()) != 0) {

//         lastError = mysql_error(connection);

//         return false;
//     }

//     lastError.clear();

//     return true;
// }


// // Execute SELECT.

// MYSQL_RES* DatabaseConnection::executeSelect(
//     const std::string& query
// ) {

//     if (connection == nullptr) {
//         lastError = "Database is not connected";
//         return nullptr;
//     }

//     if (mysql_query(connection, query.c_str()) != 0) {

//         lastError = mysql_error(connection);

//         return nullptr;
//     }

//     MYSQL_RES* result = mysql_store_result(connection);

//     if (result == nullptr &&
//         mysql_field_count(connection) > 0) {

//         lastError = mysql_error(connection);

//         return nullptr;
//     }

//     lastError.clear();

//     return result;
// }


// // BEGIN TRANSACTION.

// bool DatabaseConnection::beginTransaction() {

//     if (connection == nullptr) {
//         lastError = "Database is not connected";
//         return false;
//     }

//     if (transactionActive) {
//         lastError = "A transaction is already active";
//         return false;
//     }

//     if (mysql_query(connection, "START TRANSACTION") != 0) {

//         lastError = mysql_error(connection);

//         return false;
//     }

//     transactionActive = true;

//     lastError.clear();

//     return true;
// }


// // COMMIT TRANSACTION.

// bool DatabaseConnection::commit() {

//     if (connection == nullptr || !transactionActive) {
//         lastError = "No active transaction";
//         return false;
//     }

//     if (mysql_commit(connection) != 0) {

//         lastError = mysql_error(connection);

//         return false;
//     }

//     transactionActive = false;

//     lastError.clear();

//     return true;
// }


// // ROLLBACK TRANSACTION.

// bool DatabaseConnection::rollback() {

//     if (connection == nullptr || !transactionActive) {
//         lastError = "No active transaction";
//         return false;
//     }

//     if (mysql_rollback(connection) != 0) {

//         lastError = mysql_error(connection);

//         return false;
//     }

//     transactionActive = false;

//     lastError.clear();

//     return true;
// }


// // Check transaction status.

// bool DatabaseConnection::isTransactionActive() const {
//     return transactionActive;
// }


// // Get last database error.

// std::string DatabaseConnection::getLastError() const {
//     return lastError;
// }









#include "DatabaseConnection.h"

DatabaseConnection::DatabaseConnection()
    : connection(nullptr),
      transactionActive(false) {
}

DatabaseConnection::~DatabaseConnection() {
    disconnect();
}


// Connect to MySQL or TiDB Cloud using verified TLS.

bool DatabaseConnection::connect(
    const std::string& host,
    const std::string& username,
    const std::string& password,
    const std::string& database,
    unsigned int port,
    const std::string& sslCaPath
) {
    disconnect();

    connection = mysql_init(nullptr);

    if (connection == nullptr) {
        lastError = "MySQL initialization failed";
        return false;
    }

    unsigned long clientFlags = 0;

    if (!sslCaPath.empty()) {

        // Force TLS 1.2 for compatibility testing.
        const char* tlsVersion = "TLSv1.2";

        if (mysql_optionsv(
                connection,
                MARIADB_OPT_TLS_VERSION,
                (void*)tlsVersion
            ) != 0) {

            lastError =
                std::string("Could not set TLS version: ") +
                mysql_error(connection);

            mysql_close(connection);
            connection = nullptr;
            return false;
        }

        // Configure the trusted CA certificate.
        if (mysql_optionsv(
                connection,
                MYSQL_OPT_SSL_CA,
                (void*)sslCaPath.c_str()
            ) != 0) {

            lastError =
                std::string("Could not configure TLS CA: ") +
                mysql_error(connection);

            mysql_close(connection);
            connection = nullptr;
            return false;
        }

        // Require server certificate verification.
        my_bool verifyServerCertificate = 1;

        if (mysql_optionsv(
                connection,
                MYSQL_OPT_SSL_VERIFY_SERVER_CERT,
                (void*)&verifyServerCertificate
            ) != 0) {

            lastError =
                std::string("Could not enable certificate verification: ") +
                mysql_error(connection);

            mysql_close(connection);
            connection = nullptr;
            return false;
        }

        clientFlags |= CLIENT_SSL;
    }

    if (mysql_real_connect(
            connection,
            host.c_str(),
            username.c_str(),
            password.c_str(),
            database.c_str(),
            port,
            nullptr,
            clientFlags
        ) == nullptr) {

        lastError = mysql_error(connection);

        mysql_close(connection);
        connection = nullptr;

        return false;
    }

    lastError.clear();
    return true;
}


void DatabaseConnection::disconnect() {

    if (connection != nullptr) {

        if (transactionActive) {
            mysql_rollback(connection);
            transactionActive = false;
        }

        mysql_close(connection);
        connection = nullptr;
    }
}


bool DatabaseConnection::isConnected() const {
    return connection != nullptr;
}


bool DatabaseConnection::execute(
    const std::string& query
) {
    if (connection == nullptr) {
        lastError = "Database is not connected";
        return false;
    }

    if (mysql_query(connection, query.c_str()) != 0) {
        lastError = mysql_error(connection);
        return false;
    }

    lastError.clear();
    return true;
}


MYSQL_RES* DatabaseConnection::executeSelect(
    const std::string& query
) {
    if (connection == nullptr) {
        lastError = "Database is not connected";
        return nullptr;
    }

    if (mysql_query(connection, query.c_str()) != 0) {
        lastError = mysql_error(connection);
        return nullptr;
    }

    MYSQL_RES* result = mysql_store_result(connection);

    if (result == nullptr &&
        mysql_field_count(connection) > 0) {

        lastError = mysql_error(connection);
        return nullptr;
    }

    lastError.clear();
    return result;
}


bool DatabaseConnection::beginTransaction() {

    if (connection == nullptr) {
        lastError = "Database is not connected";
        return false;
    }

    if (transactionActive) {
        lastError = "A transaction is already active";
        return false;
    }

    if (mysql_query(connection, "START TRANSACTION") != 0) {
        lastError = mysql_error(connection);
        return false;
    }

    transactionActive = true;
    lastError.clear();
    return true;
}


bool DatabaseConnection::commit() {

    if (connection == nullptr || !transactionActive) {
        lastError = "No active transaction";
        return false;
    }

    if (mysql_commit(connection) != 0) {
        lastError = mysql_error(connection);
        return false;
    }

    transactionActive = false;
    lastError.clear();
    return true;
}


bool DatabaseConnection::rollback() {

    if (connection == nullptr || !transactionActive) {
        lastError = "No active transaction";
        return false;
    }

    if (mysql_rollback(connection) != 0) {
        lastError = mysql_error(connection);
        return false;
    }

    transactionActive = false;
    lastError.clear();
    return true;
}


bool DatabaseConnection::isTransactionActive() const {
    return transactionActive;
}


std::string DatabaseConnection::getLastError() const {
    return lastError;
}
