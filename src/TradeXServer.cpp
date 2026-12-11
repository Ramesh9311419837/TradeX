
#include "crow_all.h"

#include "DatabaseConnection.h"
#include "PersistentTradingService.h"
#include "AuthService.h"
#include "WalletService.h"

#include <mysql.h>

#include <iostream>
#include <string>
#include <memory>
#include <mutex>
#include <cstdint>
#include <stdexcept>
#include <optional>
#include <cstdlib>

std::mutex databaseMutex;

using MySQLResult = std::unique_ptr<
    MYSQL_RES,
    decltype(&mysql_free_result)
>;


// =========================================================
// JSON HELPERS
// =========================================================

crow::response jsonResponse(
    int statusCode,
    crow::json::wvalue body
) {
    crow::response response;

    response.code = statusCode;
    response.set_header("Content-Type", "application/json");
    response.set_header("Cache-Control", "no-store");
    response.body = body.dump();

    return response;
}


crow::response errorResponse(
    int statusCode,
    const std::string& message
) {
    crow::json::wvalue body;

    body["success"] = false;
    body["error"] = message;
    body["message"] = message;

    return jsonResponse(statusCode, std::move(body));
}


MySQLResult selectQuery(
    DatabaseConnection& db,
    const std::string& query
) {
    MYSQL_RES* raw = db.executeSelect(query);

    if (raw == nullptr) {
        throw std::runtime_error(db.getLastError());
    }

    return MySQLResult(raw, &mysql_free_result);
}


// =========================================================
// JWT AUTHENTICATION
// =========================================================

std::optional<int> getAuthenticatedUserId(
    const crow::request& request,
    const AuthService& authService
) {
    const std::string authorization =
        request.get_header_value("Authorization");

    const std::string prefix = "Bearer ";

    if (
        authorization.size() <= prefix.size() ||
        authorization.compare(0, prefix.size(), prefix) != 0
    ) {
        return std::nullopt;
    }

    return authService.verifyToken(
        authorization.substr(prefix.size())
    );
}


crow::response unauthorizedResponse() {
    return errorResponse(
        401,
        "Missing or invalid bearer token"
    );
}


crow::response forbiddenResponse() {
    return errorResponse(
        403,
        "You are not allowed to access this user's data"
    );
}


// =========================================================
// REGISTER
// =========================================================

crow::response registerAccount(
    DatabaseConnection& db,
    const AuthService& authService,
    const crow::request& request
) {
    auto body = crow::json::load(request.body);

    if (!body) {
        return errorResponse(400, "Invalid JSON body");
    }

    try {
        if (
            !body.has("name") ||
            !body.has("email") ||
            !body.has("password")
        ) {
            return errorResponse(
                400,
                "Required fields: name, email, password"
            );
        }

        AuthResult result = authService.registerAccount(
            db,
            body["name"].s(),
            body["email"].s(),
            body["password"].s()
        );

        if (!result.success) {
            return errorResponse(400, result.message);
        }

        crow::json::wvalue response;

        response["success"] = true;
        response["userId"] = result.userId;
        response["name"] = result.name;
        response["email"] = result.email;
        response["token"] = result.token;
        response["message"] = result.message;

        return jsonResponse(201, std::move(response));
    }
    catch (const std::exception& error) {
        return errorResponse(400, error.what());
    }
}


// =========================================================
// LOGIN
// =========================================================

crow::response loginAccount(
    DatabaseConnection& db,
    const AuthService& authService,
    const crow::request& request
) {
    auto body = crow::json::load(request.body);

    if (!body) {
        return errorResponse(400, "Invalid JSON body");
    }

    try {
        if (!body.has("email") || !body.has("password")) {
            return errorResponse(
                400,
                "Required fields: email, password"
            );
        }

        AuthResult result = authService.login(
            db,
            body["email"].s(),
            body["password"].s()
        );

        if (!result.success) {
            return errorResponse(
                401,
                result.message.empty()
                    ? "Invalid email or password"
                    : result.message
            );
        }

        crow::json::wvalue response;

        response["success"] = true;
        response["userId"] = result.userId;
        response["name"] = result.name;
        response["email"] = result.email;
        response["token"] = result.token;
        response["message"] = result.message;

        return jsonResponse(200, std::move(response));
    }
    catch (const std::exception& error) {
        return errorResponse(400, error.what());
    }
}


// =========================================================
// HEALTH
// =========================================================

crow::response getHealth(DatabaseConnection& db) {
    crow::json::wvalue response;

    response["success"] = true;
    response["project"] = "TradeX";
    response["status"] = "running";
    response["database"] =
        db.isConnected() ? "connected" : "disconnected";

    return jsonResponse(200, std::move(response));
}


// =========================================================
// GET WALLET
// =========================================================

crow::response getWallet(
    DatabaseConnection& db,
    int userId
) {
    if (userId <= 0) {
        return errorResponse(400, "Invalid user ID");
    }

    try {
        std::string query =
            "SELECT "
            "CAST(balance AS CHAR), "
            "CAST(reserved_balance AS CHAR), "
            "CAST(balance - reserved_balance AS CHAR) "
            "FROM users WHERE user_id = " +
            std::to_string(userId);

        auto result = selectQuery(db, query);

        MYSQL_ROW row = mysql_fetch_row(result.get());

        if (row == nullptr) {
            return errorResponse(404, "User not found");
        }

        if (!row[0] || !row[1] || !row[2]) {
            throw std::runtime_error("Invalid wallet data");
        }

        crow::json::wvalue response;

        response["success"] = true;
        response["userId"] = userId;
        response["balance"] = row[0];
        response["reservedBalance"] = row[1];
        response["availableBalance"] = row[2];

        return jsonResponse(200, std::move(response));
    }
    catch (const std::exception& error) {
        return errorResponse(500, error.what());
    }
}


// =========================================================
// POST VIRTUAL DEPOSIT / WITHDRAWAL
// =========================================================

crow::response walletOperation(
    WalletService& walletService,
    const crow::request& request,
    int authenticatedUserId,
    bool isDeposit
) {
    auto body = crow::json::load(request.body);

    if (!body) {
        return errorResponse(400, "Invalid JSON body");
    }

    try {
        if (!body.has("amountPaise")) {
            return errorResponse(
                400,
                "Required field: amountPaise"
            );
        }

        const long long amountPaise =
            body["amountPaise"].i();

        if (amountPaise <= 0) {
            return errorResponse(
                400,
                "Amount must be positive"
            );
        }

        WalletOperationResult result =
            isDeposit
                ? walletService.addVirtualFunds(
                    authenticatedUserId,
                    amountPaise
                )
                : walletService.withdrawVirtualFunds(
                    authenticatedUserId,
                    amountPaise
                );

        if (!result.success) {
            return errorResponse(409, result.message);
        }

        crow::json::wvalue response;

        response["success"] = true;
        response["userId"] = authenticatedUserId;
        response["transactionId"] =
            static_cast<std::int64_t>(result.transactionId);
        response["message"] = result.message;

        return jsonResponse(201, std::move(response));
    }
    catch (const std::exception& error) {
        return errorResponse(400, error.what());
    }
}


// =========================================================
// WALLET TRANSACTION HISTORY
// =========================================================

crow::response getTransactions(
    DatabaseConnection& db,
    int userId
) {
    try {
        std::string query =
            "SELECT transaction_id, type, "
            "CAST(amount AS CHAR), reference_id, created_at "
            "FROM transactions WHERE user_id = " +
            std::to_string(userId) +
            " ORDER BY created_at DESC, transaction_id DESC "
            "LIMIT 100";

        auto result = selectQuery(db, query);

        crow::json::wvalue::list transactions;

        MYSQL_ROW row;

        while (
            (row = mysql_fetch_row(result.get())) != nullptr
        ) {
            crow::json::wvalue transaction;

            transaction["transactionId"] =
                static_cast<std::int64_t>(std::stoll(row[0]));

            transaction["type"] = row[1] ? row[1] : "";
            transaction["amount"] = row[2] ? row[2] : "";

            transaction["referenceId"] =
                row[3] ? row[3] : "";

            transaction["createdAt"] =
                row[4] ? row[4] : "";

            transactions.push_back(std::move(transaction));
        }

        crow::json::wvalue response;

        response["success"] = true;
        response["transactions"] = std::move(transactions);

        return jsonResponse(200, std::move(response));
    }
    catch (const std::exception& error) {
        return errorResponse(500, error.what());
    }
}


// =========================================================
// STOCKS
// =========================================================

crow::response getStocks(DatabaseConnection& db) {
    try {
        auto result = selectQuery(
            db,
            "SELECT stock_id, symbol, company_name, current_price "
            "FROM stocks ORDER BY symbol"
        );

        crow::json::wvalue::list stocks;

        MYSQL_ROW row;

        while (
            (row = mysql_fetch_row(result.get())) != nullptr
        ) {
            crow::json::wvalue stock;

            stock["stockId"] = std::stoi(row[0]);
            stock["symbol"] = row[1] ? row[1] : "";
            stock["companyName"] = row[2] ? row[2] : "";
            stock["currentPrice"] = row[3] ? row[3] : "";

            stocks.push_back(std::move(stock));
        }

        crow::json::wvalue response;

        response["success"] = true;
        response["count"] = static_cast<int>(stocks.size());
        response["stocks"] = std::move(stocks);

        return jsonResponse(200, std::move(response));
    }
    catch (const std::exception& error) {
        return errorResponse(500, error.what());
    }
}


// =========================================================
// PORTFOLIO
// =========================================================

crow::response getPortfolio(
    DatabaseConnection& db,
    int userId
) {
    try {
        std::string query =
            "SELECT s.stock_id, s.symbol, s.company_name, "
            "h.quantity, h.reserved_quantity, h.average_price "
            "FROM holdings h "
            "JOIN stocks s ON s.stock_id = h.stock_id "
            "WHERE h.user_id = " + std::to_string(userId) +
            " ORDER BY s.symbol";

        auto result = selectQuery(db, query);

        crow::json::wvalue::list holdings;

        MYSQL_ROW row;

        while (
            (row = mysql_fetch_row(result.get())) != nullptr
        ) {
            int quantity = std::stoi(row[3]);
            int reserved = std::stoi(row[4]);

            crow::json::wvalue holding;

            holding["stockId"] = std::stoi(row[0]);
            holding["symbol"] = row[1] ? row[1] : "";
            holding["companyName"] = row[2] ? row[2] : "";
            holding["quantity"] = quantity;
            holding["reservedQuantity"] = reserved;
            holding["availableQuantity"] = quantity - reserved;
            holding["averagePrice"] = row[5] ? row[5] : "";

            holdings.push_back(std::move(holding));
        }

        crow::json::wvalue response;

        response["success"] = true;
        response["userId"] = userId;
        response["holdings"] = std::move(holdings);

        return jsonResponse(200, std::move(response));
    }
    catch (const std::exception& error) {
        return errorResponse(500, error.what());
    }
}


// =========================================================
// ORDERS
// =========================================================

crow::response getOrders(
    DatabaseConnection& db,
    int userId
) {
    try {
        std::string query =
            "SELECT order_id, stock_id, side, order_type, "
            "limit_price, quantity, remaining_quantity, "
            "status, created_at FROM orders "
            "WHERE user_id = " + std::to_string(userId) +
            " ORDER BY created_at DESC, order_id DESC";

        auto result = selectQuery(db, query);

        crow::json::wvalue::list orders;

        MYSQL_ROW row;

        while (
            (row = mysql_fetch_row(result.get())) != nullptr
        ) {
            crow::json::wvalue order;

            order["orderId"] =
                static_cast<std::int64_t>(std::stoll(row[0]));

            order["stockId"] = std::stoi(row[1]);
            order["side"] = row[2] ? row[2] : "";
            order["type"] = row[3] ? row[3] : "";
            order["limitPrice"] = row[4] ? row[4] : "";
            order["quantity"] = std::stoi(row[5]);
            order["remainingQuantity"] = std::stoi(row[6]);
            order["status"] = row[7] ? row[7] : "";
            order["createdAt"] = row[8] ? row[8] : "";

            orders.push_back(std::move(order));
        }

        crow::json::wvalue response;

        response["success"] = true;
        response["userId"] = userId;
        response["orders"] = std::move(orders);

        return jsonResponse(200, std::move(response));
    }
    catch (const std::exception& error) {
        return errorResponse(500, error.what());
    }
}


// =========================================================
// TRADES
// =========================================================

crow::response getTrades(
    DatabaseConnection& db,
    int userId
) {
    try {
        std::string user = std::to_string(userId);

        std::string query =
            "SELECT "
            "t.trade_id, t.buy_order_id, t.sell_order_id, "
            "t.execution_price, t.quantity, t.executed_at, "
            "st.symbol, "
            "CASE WHEN b.user_id = " + user +
            " THEN 'BUY' ELSE 'SELL' END, "
            "CASE WHEN b.user_id = " + user +
            " THEN s.user_id ELSE b.user_id END "
            "FROM trades t "
            "JOIN orders b ON b.order_id = t.buy_order_id "
            "JOIN orders s ON s.order_id = t.sell_order_id "
            "JOIN stocks st ON st.stock_id = b.stock_id "
            "WHERE b.user_id = " + user +
            " OR s.user_id = " + user +
            " ORDER BY t.executed_at DESC, t.trade_id DESC";

        auto result = selectQuery(db, query);

        crow::json::wvalue::list trades;

        MYSQL_ROW row;

        while (
            (row = mysql_fetch_row(result.get())) != nullptr
        ) {
            crow::json::wvalue trade;

            trade["tradeId"] =
                static_cast<std::int64_t>(std::stoll(row[0]));

            trade["buyOrderId"] =
                static_cast<std::int64_t>(std::stoll(row[1]));

            trade["sellOrderId"] =
                static_cast<std::int64_t>(std::stoll(row[2]));

            trade["executionPrice"] = row[3] ? row[3] : "";
            trade["quantity"] = std::stoi(row[4]);
            trade["executedAt"] = row[5] ? row[5] : "";
            trade["symbol"] = row[6] ? row[6] : "";
            trade["side"] = row[7] ? row[7] : "";
            trade["counterpartyUserId"] = std::stoi(row[8]);

            trades.push_back(std::move(trade));
        }

        crow::json::wvalue response;

        response["success"] = true;
        response["userId"] = userId;
        response["trades"] = std::move(trades);

        return jsonResponse(200, std::move(response));
    }
    catch (const std::exception& error) {
        return errorResponse(500, error.what());
    }
}


// =========================================================
// ORDER BOOK
// =========================================================

crow::response getOrderBook(
    DatabaseConnection& db,
    int stockId
) {
    try {
        std::string baseQuery =
            "SELECT order_id, limit_price, remaining_quantity, created_at "
            "FROM orders WHERE stock_id = " +
            std::to_string(stockId) +
            " AND order_type = 'LIMIT' "
            "AND status IN ('PENDING','PARTIALLY_FILLED') "
            "AND remaining_quantity > 0 AND side = '";

        auto buyResult = selectQuery(
            db,
            baseQuery +
            "BUY' ORDER BY limit_price DESC, created_at ASC, order_id ASC"
        );

        auto sellResult = selectQuery(
            db,
            baseQuery +
            "SELL' ORDER BY limit_price ASC, created_at ASC, order_id ASC"
        );

        crow::json::wvalue::list bids;
        crow::json::wvalue::list asks;

        MYSQL_ROW row;

        while (
            (row = mysql_fetch_row(buyResult.get())) != nullptr
        ) {
            crow::json::wvalue order;

            order["orderId"] =
                static_cast<std::int64_t>(std::stoll(row[0]));

            order["price"] = row[1] ? row[1] : "";
            order["remainingQuantity"] = std::stoi(row[2]);
            order["createdAt"] = row[3] ? row[3] : "";

            bids.push_back(std::move(order));
        }

        while (
            (row = mysql_fetch_row(sellResult.get())) != nullptr
        ) {
            crow::json::wvalue order;

            order["orderId"] =
                static_cast<std::int64_t>(std::stoll(row[0]));

            order["price"] = row[1] ? row[1] : "";
            order["remainingQuantity"] = std::stoi(row[2]);
            order["createdAt"] = row[3] ? row[3] : "";

            asks.push_back(std::move(order));
        }

        crow::json::wvalue response;

        response["success"] = true;
        response["stockId"] = stockId;
        response["bids"] = std::move(bids);
        response["asks"] = std::move(asks);

        return jsonResponse(200, std::move(response));
    }
    catch (const std::exception& error) {
        return errorResponse(500, error.what());
    }
}


// =========================================================
// PLACE ORDER
// =========================================================

crow::response placeOrder(
    PersistentTradingService& service,
    const crow::request& request,
    int authenticatedUserId
) {
    auto body = crow::json::load(request.body);

    if (!body) {
        return errorResponse(400, "Invalid JSON body");
    }

    try {
        if (
            !body.has("stockId") ||
            !body.has("side") ||
            !body.has("type") ||
            !body.has("quantity") ||
            !body.has("limitPricePaise")
        ) {
            return errorResponse(
                400,
                "Required fields: stockId, side, type, quantity, limitPricePaise"
            );
        }

        if (
            body.has("userId") &&
            static_cast<int>(body["userId"].i()) != authenticatedUserId
        ) {
            return forbiddenResponse();
        }

        OrderRequest orderRequest;
        orderRequest.userId = authenticatedUserId;
        orderRequest.stockId = static_cast<int>(body["stockId"].i());
        orderRequest.quantity = static_cast<int>(body["quantity"].i());

        std::string side = body["side"].s();
        std::string type = body["type"].s();

        if (side == "BUY") {
            orderRequest.side = OrderSide::BUY;
        }
        else if (side == "SELL") {
            orderRequest.side = OrderSide::SELL;
        }
        else {
            return errorResponse(400, "side must be BUY or SELL");
        }

        if (type != "LIMIT") {
            return errorResponse(
                400,
                "Only LIMIT orders are currently supported"
            );
        }

        orderRequest.type = OrderType::LIMIT;
        orderRequest.limitPricePaise = body["limitPricePaise"].i();

        if (
            orderRequest.stockId <= 0 ||
            orderRequest.quantity <= 0 ||
            *orderRequest.limitPricePaise <= 0
        ) {
            return errorResponse(
                400,
                "Stock ID, quantity and limit price must be positive"
            );
        }

        OrderSubmissionResult result =
            service.placeOrder(orderRequest);

        crow::json::wvalue response;

        response["success"] = result.success;
        response["userId"] = authenticatedUserId;
        response["orderId"] =
            static_cast<std::int64_t>(result.orderId);
        response["status"] = toString(result.status);
        response["remainingQuantity"] = result.remainingQuantity;
        response["message"] = result.message;

        if (!result.success) {
            response["error"] = result.message;

            if (
                result.message.find(
                    "Insufficient available buyer balance"
                ) != std::string::npos
            ) {
                response["code"] = "INSUFFICIENT_BALANCE";
            }
            else if (
                result.message.find(
                    "Insufficient available shares"
                ) != std::string::npos
            ) {
                response["code"] = "INSUFFICIENT_SHARES";
            }
            else {
                response["code"] = "ORDER_REJECTED";
            }
        }

        crow::json::wvalue::list trades;

        for (const Trade& trade : result.trades) {
            crow::json::wvalue item;

            item["buyOrderId"] =
                static_cast<std::int64_t>(trade.getBuyOrderId());

            item["sellOrderId"] =
                static_cast<std::int64_t>(trade.getSellOrderId());

            item["quantity"] = trade.getQuantity();

            item["executionPricePaise"] =
                static_cast<std::int64_t>(
                    trade.getExecutionPricePaise()
                );

            trades.push_back(std::move(item));
        }

        response["trades"] = std::move(trades);

        return jsonResponse(
            result.success ? 201 : 409,
            std::move(response)
        );
    }
    catch (const std::exception& error) {
        return errorResponse(400, error.what());
    }
}


// =========================================================
// CANCEL ORDER
// =========================================================

crow::response cancelOrder(
    DatabaseConnection& db,
    PersistentTradingService& service,
    const std::string& orderIdText,
    int authenticatedUserId
) {
    try {
        std::size_t position = 0;

        long long orderId = std::stoll(
            orderIdText,
            &position
        );

        if (
            position != orderIdText.size() ||
            orderId <= 0
        ) {
            return errorResponse(400, "Invalid order ID");
        }

        auto ownerResult = selectQuery(
            db,
            "SELECT user_id FROM orders WHERE order_id = " +
            std::to_string(orderId)
        );

        MYSQL_ROW ownerRow = mysql_fetch_row(ownerResult.get());

        if (ownerRow == nullptr) {
            return errorResponse(404, "Order not found");
        }

        const int orderOwnerId = std::stoi(ownerRow[0]);

        if (orderOwnerId != authenticatedUserId) {
            return forbiddenResponse();
        }

        std::string message;

        bool success = service.cancelOrder(orderId, message);

        crow::json::wvalue response;

        response["success"] = success;
        response["orderId"] =
            static_cast<std::int64_t>(orderId);
        response["message"] = message;

        if (!success) {
            response["error"] = message;
        }

        return jsonResponse(
            success ? 200 : 409,
            std::move(response)
        );
    }
    catch (const std::exception& error) {
        return errorResponse(400, error.what());
    }
}


// =========================================================
// MAIN
// =========================================================

int main() {
    std::cout << "========== TradeX REST API ==========\n";

    const char* jwtSecret =
        std::getenv("TRADEX_JWT_SECRET");

    if (jwtSecret == nullptr || *jwtSecret == '\0') {
        std::cerr << "TRADEX_JWT_SECRET is not set.\n";
        return 1;
    }

    AuthService authService(jwtSecret);

    std::string password;

    std::cout << "Enter MySQL password for tradex_app: ";
    std::getline(std::cin, password);

    DatabaseConnection db;

    if (!db.connect(
        "localhost",
        "tradex_app",
        password,
        "tradex_db",
        3306
    )) {
        std::cerr << "Database connection failed: "
                  << db.getLastError() << '\n';

        return 1;
    }

    std::cout << "Connected to TradeX database.\n";

    PersistentTradingService tradingService(db);
    WalletService walletService(db);

    crow::SimpleApp app;


    // HEALTH

    CROW_ROUTE(app, "/health")
    ([&]() {
        std::lock_guard<std::mutex> lock(databaseMutex);
        return getHealth(db);
    });

    CROW_ROUTE(app, "/api/health")
    ([&]() {
        std::lock_guard<std::mutex> lock(databaseMutex);
        return getHealth(db);
    });


    // PUBLIC AUTHENTICATION

    CROW_ROUTE(app, "/api/auth/register")
    .methods(crow::HTTPMethod::POST)
    ([&](const crow::request& request) {
        std::lock_guard<std::mutex> lock(databaseMutex);
        return registerAccount(db, authService, request);
    });

    CROW_ROUTE(app, "/api/auth/login")
    .methods(crow::HTTPMethod::POST)
    ([&](const crow::request& request) {
        std::lock_guard<std::mutex> lock(databaseMutex);
        return loginAccount(db, authService, request);
    });


    // PROTECTED WALLET READ

    CROW_ROUTE(app, "/api/wallet/<int>")
    ([&](const crow::request& request, int userId) {
        auto authenticatedUserId =
            getAuthenticatedUserId(request, authService);

        if (!authenticatedUserId) return unauthorizedResponse();
        if (*authenticatedUserId != userId) return forbiddenResponse();

        std::lock_guard<std::mutex> lock(databaseMutex);
        return getWallet(db, userId);
    });


    // PROTECTED VIRTUAL DEPOSIT

    CROW_ROUTE(app, "/api/wallet/deposit")
    .methods(crow::HTTPMethod::POST)
    ([&](const crow::request& request) {
        auto authenticatedUserId =
            getAuthenticatedUserId(request, authService);

        if (!authenticatedUserId) return unauthorizedResponse();

        std::lock_guard<std::mutex> lock(databaseMutex);

        return walletOperation(
            walletService,
            request,
            *authenticatedUserId,
            true
        );
    });


    // PROTECTED VIRTUAL WITHDRAWAL

    CROW_ROUTE(app, "/api/wallet/withdraw")
    .methods(crow::HTTPMethod::POST)
    ([&](const crow::request& request) {
        auto authenticatedUserId =
            getAuthenticatedUserId(request, authService);

        if (!authenticatedUserId) return unauthorizedResponse();

        std::lock_guard<std::mutex> lock(databaseMutex);

        return walletOperation(
            walletService,
            request,
            *authenticatedUserId,
            false
        );
    });


    // PROTECTED WALLET TRANSACTION HISTORY

    CROW_ROUTE(app, "/api/transactions/<int>")
    ([&](const crow::request& request, int userId) {
        auto authenticatedUserId =
            getAuthenticatedUserId(request, authService);

        if (!authenticatedUserId) return unauthorizedResponse();
        if (*authenticatedUserId != userId) return forbiddenResponse();

        std::lock_guard<std::mutex> lock(databaseMutex);
        return getTransactions(db, userId);
    });


    // PUBLIC STOCK LIST

    CROW_ROUTE(app, "/api/stocks")
    ([&]() {
        std::lock_guard<std::mutex> lock(databaseMutex);
        return getStocks(db);
    });


    // PROTECTED PORTFOLIO

    CROW_ROUTE(app, "/api/portfolio/<int>")
    ([&](const crow::request& request, int userId) {
        auto authenticatedUserId =
            getAuthenticatedUserId(request, authService);

        if (!authenticatedUserId) return unauthorizedResponse();
        if (*authenticatedUserId != userId) return forbiddenResponse();

        std::lock_guard<std::mutex> lock(databaseMutex);
        return getPortfolio(db, userId);
    });


    // PROTECTED ORDER HISTORY

    CROW_ROUTE(app, "/api/orders/<int>")
    ([&](const crow::request& request, int userId) {
        auto authenticatedUserId =
            getAuthenticatedUserId(request, authService);

        if (!authenticatedUserId) return unauthorizedResponse();
        if (*authenticatedUserId != userId) return forbiddenResponse();

        std::lock_guard<std::mutex> lock(databaseMutex);
        return getOrders(db, userId);
    });


    // PROTECTED TRADE HISTORY

    CROW_ROUTE(app, "/api/trades/<int>")
    ([&](const crow::request& request, int userId) {
        auto authenticatedUserId =
            getAuthenticatedUserId(request, authService);

        if (!authenticatedUserId) return unauthorizedResponse();
        if (*authenticatedUserId != userId) return forbiddenResponse();

        std::lock_guard<std::mutex> lock(databaseMutex);
        return getTrades(db, userId);
    });


    // PUBLIC ORDER BOOK

    CROW_ROUTE(app, "/api/orderbook/<int>")
    ([&](int stockId) {
        std::lock_guard<std::mutex> lock(databaseMutex);
        return getOrderBook(db, stockId);
    });


    // PROTECTED PLACE ORDER

    CROW_ROUTE(app, "/api/orders")
    .methods(crow::HTTPMethod::POST)
    ([&](const crow::request& request) {
        auto authenticatedUserId =
            getAuthenticatedUserId(request, authService);

        if (!authenticatedUserId) return unauthorizedResponse();

        std::lock_guard<std::mutex> lock(databaseMutex);

        return placeOrder(
            tradingService,
            request,
            *authenticatedUserId
        );
    });


    // PROTECTED CANCEL ORDER

    CROW_ROUTE(app, "/api/orders/<string>/cancel")
    .methods(crow::HTTPMethod::POST)
    ([&](const crow::request& request, std::string orderId) {
        auto authenticatedUserId =
            getAuthenticatedUserId(request, authService);

        if (!authenticatedUserId) return unauthorizedResponse();

        std::lock_guard<std::mutex> lock(databaseMutex);

        return cancelOrder(
            db,
            tradingService,
            orderId,
            *authenticatedUserId
        );
    });


    std::cout << "\nTradeX API endpoints:\n";
    std::cout << "GET  /api/health\n";
    std::cout << "POST /api/auth/register\n";
    std::cout << "POST /api/auth/login\n";
    std::cout << "GET  /api/wallet/<userId>\n";
    std::cout << "POST /api/wallet/deposit\n";
    std::cout << "POST /api/wallet/withdraw\n";
    std::cout << "GET  /api/transactions/<userId>\n";
    std::cout << "GET  /api/stocks\n";
    std::cout << "GET  /api/portfolio/<userId>\n";
    std::cout << "GET  /api/orders/<userId>\n";
    std::cout << "GET  /api/trades/<userId>\n";
    std::cout << "GET  /api/orderbook/<stockId>\n";
    std::cout << "POST /api/orders\n";
    std::cout << "POST /api/orders/<orderId>/cancel\n";

    std::cout << "\nStarting server at http://127.0.0.1:18080\n";

    app.loglevel(crow::LogLevel::Warning);

    app.bindaddr("127.0.0.1")
       .port(18080)
       .multithreaded()
       .run();

    db.disconnect();

    return 0;
}
