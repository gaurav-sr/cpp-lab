/// @file Declares transaction data and the SQLite batch writer.
#pragma once

#include <memory>
#include <string>

struct sqlite3;
struct sqlite3_stmt;

/// A transaction record whose fields preserve the original CSV text.
struct Transaction {
    std::string id;
    std::string amount;
    std::string date;
    std::string currency;
    std::string location;
};

/// Owns a SQLite connection and prepared insert statement for one import batch.
/// Destroying the writer with an open transaction rolls back the batch.
class TransactionDatabase {
public:
    /// Opens or creates the database at path, starts a transaction, and prepares its insert statement.
    /// Throws std::runtime_error if SQLite cannot complete setup.
    explicit TransactionDatabase(const char* path);
    /// Adds one transaction to the open batch and throws std::runtime_error on a SQLite error.
    void insert(const Transaction& transaction);
    /// Persists the batch and ends the transaction. Call once after the last insert.
    /// Throws std::runtime_error if SQLite cannot commit.
    void commit();

private:
    /// Executes SQL that needs no parameters or returned rows.
    void execute(const char* sql);
    /// Throws with SQLite’s error message when an operation returns an unexpected status.
    void check(int result, int expected) const;

    // Destroy the prepared statement before closing the connection.
    std::unique_ptr<sqlite3, int (*)(sqlite3*)> db_;
    std::unique_ptr<sqlite3_stmt, int (*)(sqlite3_stmt*)> insert_;
};
