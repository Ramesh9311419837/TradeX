#include "crow_all.h"

int main() {

    crow::SimpleApp app;

    CROW_ROUTE(app, "/health")([]() {

        crow::json::wvalue response;

        response["status"] = "ok";
        response["project"] = "TradeX";

        return response;
    });

    app.bindaddr("127.0.0.1")
       .port(18080)
       .multithreaded()
       .run();

    return 0;
}