
#include <iostream>
#include <string>
#include <exception>

#include "UserRepository.h"

using namespace std;

int main() {

    try {

        DatabaseConnection db;

        string password;

        cout << "Enter MySQL root password: ";

        getline(cin, password);

        // Connect to database

        if (!db.connect(
                "127.0.0.1",
                "root",
                password,
                "tradex_db",
                3306
            )) {

            cout << "Connection failed: "
                 << db.getLastError() << '\n';

            return 1;
        }

        cout << "\nConnected to TradeX database!\n";


        // Create repository

        UserRepository repository;


        // Retrieve all users

        cout << "\n========== ALL USERS ==========\n";

        auto users = repository.findAll(db);

        cout << "Total users loaded: "
             << users.size() << '\n';

        for (const auto& user : users) {
            user->displayInfo();
        }


        // Retrieve Alice using her user ID

        cout << "\n========== FIND USER BY ID ==========\n";

        auto alice = repository.findById(db, 1);

        if (alice != nullptr) {

            cout << "User found successfully!\n";

            alice->displayInfo();

        } else {

            cout << "User not found!\n";
        }


        cout << "\nRepository test completed!\n";

    }
    catch (const exception& e) {

        cerr << "\nError: " << e.what() << '\n';

        return 1;
    }

    return 0;
}
