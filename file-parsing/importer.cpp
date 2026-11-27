/// @file Imports one CSV stream into SQLite on the calling thread.
#include "importer.h"
#include "transaction_csv_reader.h"

std::size_t import_csv(std::istream& input, const char* database_path) {
    TransactionCsvReader reader(input);
    TransactionDatabase database(database_path);
    Transaction transaction;
    std::size_t count = 0;
    while (reader.read(transaction)) {
        database.insert(transaction);
        ++count;
    }
    database.commit();
    return count;
}
