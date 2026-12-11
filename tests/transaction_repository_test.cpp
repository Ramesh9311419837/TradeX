#include <iostream>
#include <string>
#include <exception>
#include <memory>

#include "DatabaseConnection.h"
#include "TransactionRepository.h"

using namespace std;

int main() {

    try {

        DatabaseConnection db;

        string password;

        cout << "Enter tradex_app password: ";
        getline(cin, password);

        if (!db.connect(
                "127.0.0.1",
                "tradex_app",
                password,
                "tradex_db",
                3306
            )) {

            throw runtime_error(db.getLastError());
        }

        cout << "\nConnected to TradeX database!\n";

        TransactionRepository repository;

        const long long testReferenceId = 920001;

        // Remove an earlier test record, if present.

        if (!db.execute(
            "DELETE FROM `transactions` "
            "WHERE user_id = 1 "
            "AND `type` = 'DEPOSIT' "
            "AND reference_id = 920001"
        )) {

            throw runtime_error(db.getLastError());
        }

        // Create test transaction of INR 12.34.

        TransactionRecord entry;

        entry.userId = 1;
        entry.type = TransactionType::DEPOSIT;
        entry.amountPaise = 1234;
        entry.referenceId = testReferenceId;

        cout << "\n--- Saving Transaction ---\n";

        if (!repository.save(db, entry)) {
            throw runtime_error(
                "Transaction save failed: " + db.getLastError()
            );
        }

        cout << "Transaction saved successfully!\n";


        // Retrieve Alice's transaction history.

        cout << "\n--- Retrieving Transaction History ---\n";

        auto transactions = repository.findByUser(db, 1);

        bool found = false;

        for (const auto& transaction : transactions) {

            if (transaction.referenceId != testReferenceId) {
                continue;
            }

            found = true;

            cout << "\nTransaction ID: "
                 << transaction.transactionId << '\n';

            cout << "User ID: "
                 << transaction.userId << '\n';

            cout << "Type: "
                 << toString(transaction.type) << '\n';

            cout << "Amount (paise): "
                 << transaction.amountPaise << '\n';

            cout << "Reference ID: "
                 << transaction.referenceId << '\n';

            if (transaction.userId != 1 ||
                transaction.type != TransactionType::DEPOSIT ||
                transaction.amountPaise != 1234) {

                throw runtime_error("Transaction data verification failed");
            }
        }

        if (!found) {
            throw runtime_error("Test transaction was not retrieved");
        }

        cout << "\nSUCCESS: Transaction saved and verified!\n";


        // Remove only the test record.

        if (!db.execute(
            "DELETE FROM `transactions` "
            "WHERE user_id = 1 "
            "AND `type` = 'DEPOSIT' "
            "AND reference_id = 920001"
        )) {

            throw runtime_error(
                "Test record cleanup failed: " + db.getLastError()
            );
        }

        cout << "Test record cleaned up successfully!\n";

        cout << "\nTransaction repository test completed!\n";

    }
    catch (const exception& e) {

        cerr << "\nERROR: " << e.what() << '\n';

        return 1;
    }

    return 0;
}