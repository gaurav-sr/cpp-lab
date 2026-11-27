/// @file Tests CSV parsing and verifies imports against a temporary SQLite database.
#include "csv_reader.h"
#include "file_importer.h"
#include "importer.h"

#include <sqlite3.h>

#include <fstream>
#include <iostream>
#include <memory>
#include <sstream>
#include <stdexcept>
#include <string>
#include <vector>

namespace {

/// Fails the current test with its diagnostic when a check is false.
void require(bool condition, const char* message) {
    if (!condition) {
        throw std::runtime_error(message);
    }
}

/// Verifies that an action throws a runtime error containing the expected text.
template <typename Action>
void require_error(Action action, const char* message) {
    try {
        action();
    } catch (const std::runtime_error& error) {
        require(std::string(error.what()).find(message) != std::string::npos, error.what());
        return;
    }
    throw std::runtime_error(std::string("expected error: ") + message);
}

/// Verifies BOM handling, quoted fields, and empty fields at end of input.
void test_csv_reader() {
    std::istringstream input("\xEF\xBB\xBF\"a,b\",\"c\"\"d\",\"e\r\nf\"\r\nlast,,");
    CsvReader reader(input);
    CsvReader::Row row;
    require(reader.read(row) && row == CsvReader::Row{"a,b", "c\"d", "e\r\nf"},
            "expected quoted fields and a skipped UTF-8 BOM");
    require(reader.read(row) && row == CsvReader::Row{"last", "", ""},
            "expected trailing empty fields without a final newline");
    require(!reader.read(row), "expected end of CSV");
}

/// Verifies that misplaced and unterminated quotes produce parse errors.
void test_invalid_quoting() {
    for (const char* sample : {"ab\"cd", "\"ab\"cd"}) {
        std::istringstream input(sample);
        CsvReader reader(input);
        CsvReader::Row row;
        require_error([&] { reader.read(row); }, "invalid CSV quoting");
    }
    std::istringstream input("\"unterminated");
    CsvReader reader(input);
    CsvReader::Row row;
    require_error([&] { reader.read(row); }, "unterminated quoted field");
}

/// Verifies that empty input and a duplicate header are rejected.
void test_invalid_headers() {
    std::istringstream empty;
    require_error([&] { import_csv(empty, ":memory:"); }, "expected a CSV header");
    std::istringstream duplicate("transaction_id,amount,transaction_date,currency,currency\n");
    require_error([&] { import_csv(duplicate, ":memory:"); },
                  "missing CSV column: transaction_location");
}

/// Verifies column mapping, repeat imports, and rollback after a partial batch.
void test_database_import(const char* path) {
    const std::string header = "currency,transaction_location,transaction_id,transaction_date,amount\n";
    const std::string valid_record = "EUR,\"Dublin, Ireland\",001,2026-11-27,019.950";
    std::istringstream source(header + "\n" + valid_record);
    require(import_csv(source, path) == 1, "expected one record and a skipped blank line");

    std::istringstream repeated(header + valid_record);
    require(import_csv(repeated, path) == 1, "expected repeat import to append");

    std::istringstream invalid(header + "USD,Boston,002,2026-11-28,4.10\nUSD,Boston,003");
    require_error([&] { import_csv(invalid, path); }, "CSV record 3: expected five fields");

    sqlite3* connection = nullptr;
    const int opened = sqlite3_open(path, &connection);
    const std::unique_ptr<sqlite3, decltype(&sqlite3_close)> db(connection, sqlite3_close);
    require(opened == SQLITE_OK, "could not open imported database");
    std::vector<CsvReader::Row> rows;
    // Collect each SQLite result row so the test can compare the stored field values.
    const auto collect_row = [](void* context, int count, char** values, char**) {
        auto& result = *static_cast<std::vector<CsvReader::Row>*>(context);
        result.emplace_back(values, values + count);
        return 0;
    };
    require(sqlite3_exec(db.get(),
                "SELECT transaction_id, amount, transaction_date, currency, transaction_location "
                "FROM transactions ORDER BY rowid",
                collect_row, &rows, nullptr) == SQLITE_OK,
            "could not query imported transactions");
    const CsvReader::Row expected{"001", "019.950", "2026-11-27", "EUR", "Dublin, Ireland"};
    require(rows == std::vector<CsvReader::Row>{expected, expected},
            "expected exact field values and rollback of the failed import");
}

/// Exercises queue backpressure, rollback after written batches, and later imports.
void test_concurrent_import(const std::string& base) {
    const std::string first = base + ".first.csv";
    const std::string invalid = base + ".invalid.csv";
    const std::string last = base + ".last.csv";
    const std::string database = base + ".batch";
    const char* header = "transaction_id,amount,transaction_date,currency,transaction_location\n";

    for (const auto& path : {first, invalid, last}) {
        std::ofstream file(path);
        file << header;
        const bool malformed = path == invalid;
        const int rows = path == last ? 1 : 1000;
        const char* id = malformed ? "bad" : (path == first ? "first" : "last");
        for (int i = 0; i < rows; ++i) {
            file << id << ",19.95,2026-11-27,EUR,Dublin\n";
        }
        if (malformed) {
            file << "too,few\n";
        }
        file.close();
        require(static_cast<bool>(file), "could not write batch CSV fixture");
    }

    const auto results = import_files({first, invalid, base + ".missing.csv", last}, database.c_str(), 2);
    require(results.size() == 4, "expected one result per file");
    require(results[0].rows == 1000 && results[0].error.empty(), "first file failed");
    require(results[1].rows == 0 && results[1].error.find("CSV record 1002") != std::string::npos,
            "expected the malformed file to fail");
    require(results[2].rows == 0 && !results[2].error.empty(), "expected the missing file to fail");
    require(results[3].rows == 1 && results[3].error.empty(), "last file failed");

    sqlite3* connection = nullptr;
    const int opened = sqlite3_open(database.c_str(), &connection);
    const std::unique_ptr<sqlite3, decltype(&sqlite3_close)> db(connection, sqlite3_close);
    require(opened == SQLITE_OK, "could not open batch database");
    std::vector<std::string> ids;
    const auto collect_id = [](void* context, int, char** values, char**) {
        static_cast<std::vector<std::string>*>(context)->emplace_back(values[0]);
        return 0;
    };
    require(sqlite3_exec(db.get(), "SELECT transaction_id FROM transactions ORDER BY rowid",
                         collect_id, &ids, nullptr) == SQLITE_OK, "could not query batch results");
    std::vector<std::string> expected(1000, "first");
    expected.emplace_back("last");
    require(ids == expected, "expected successful rows in file order and no partial failed import");
}

}  // namespace

/// Runs the tests using the temporary database path created by make test.
int main(int argc, char* argv[]) {
    if (argc != 2) {
        std::cerr << "Usage: transaction-tests <temporary-database-path>\n";
        return 1;
    }
    int result = 0;
    try {
        test_csv_reader();
        test_invalid_quoting();
        test_invalid_headers();
        test_database_import(argv[1]);
        test_concurrent_import(argv[1]);
        std::cout << "Passed 5 tests\n";
    } catch (const std::exception& error) {
        std::cerr << "Test failed: " << error.what() << '\n';
        result = 1;
    }
    return result;
}
