/// @file Declares the reader that maps CSV columns to transaction fields.
#pragma once

#include "csv_reader.h"
#include "transaction_database.h"

#include <array>
#include <cstddef>

/// Validates the header once and reads transactions in CSV record order.
class TransactionCsvReader {
public:
    /// Reads and validates the header of a seekable CSV stream.
    explicit TransactionCsvReader(std::istream& input);

    /// Reads the next transaction, skipping blank records. Returns false at EOF.
    /// Throws std::runtime_error with the record number when a record is invalid.
    bool read(Transaction& transaction);

private:
    CsvReader reader_;
    CsvReader::Row row_;
    std::array<std::size_t, 5> positions_{};
    std::size_t record_ = 1;
};
