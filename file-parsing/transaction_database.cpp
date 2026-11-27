/// @file Implements batch setup, parameterized inserts, and commits.
#include "transaction_database.h"

#include <sqlite3.h>

#include <stdexcept>

TransactionDatabase::TransactionDatabase(const char* path)
    : db_(nullptr, sqlite3_close), insert_(nullptr, sqlite3_finalize) {
    sqlite3* connection = nullptr;
    const int open_result = sqlite3_open(path, &connection);
    db_.reset(connection);
    if (!db_) {
        throw std::runtime_error("could not allocate SQLite connection");
    }
    check(open_result, SQLITE_OK);
    check(sqlite3_busy_timeout(db_.get(), 5000), SQLITE_OK);

    execute("BEGIN");
    execute(R"sql(
        CREATE TABLE IF NOT EXISTS transactions (
            transaction_id TEXT NOT NULL,
            amount TEXT NOT NULL,
            transaction_date TEXT NOT NULL,
            currency TEXT NOT NULL,
            transaction_location TEXT NOT NULL
        )
    )sql");

    sqlite3_stmt* statement = nullptr;
    const int prepare_result = sqlite3_prepare_v2(db_.get(), R"sql(
        INSERT INTO transactions (
            transaction_id, amount, transaction_date, currency, transaction_location
        ) VALUES (?, ?, ?, ?, ?)
    )sql", -1, &statement, nullptr);
    insert_.reset(statement);
    check(prepare_result, SQLITE_OK);
}

void TransactionDatabase::insert(const Transaction& transaction) {
    const std::string* values[] = {
        &transaction.id, &transaction.amount, &transaction.date,
        &transaction.currency, &transaction.location
    };
    int parameter = 1;
    for (const auto* value : values) {
        check(sqlite3_bind_text64(insert_.get(), parameter, value->data(), value->size(),
            SQLITE_TRANSIENT, SQLITE_UTF8), SQLITE_OK);
        ++parameter;
    }
    check(sqlite3_step(insert_.get()), SQLITE_DONE);
    // Reset the prepared statement for the next record, which will bind all five fields again.
    check(sqlite3_reset(insert_.get()), SQLITE_OK);
}

void TransactionDatabase::commit() {
    execute("COMMIT");
}

void TransactionDatabase::execute(const char* sql) {
    check(sqlite3_exec(db_.get(), sql, nullptr, nullptr, nullptr), SQLITE_OK);
}

void TransactionDatabase::check(int result, int expected) const {
    if (result != expected) {
        throw std::runtime_error(sqlite3_errmsg(db_.get()));
    }
}
