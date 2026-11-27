/// @file Implements transaction header validation and CSV field mapping.
#include "transaction_csv_reader.h"

#include <algorithm>
#include <stdexcept>

TransactionCsvReader::TransactionCsvReader(std::istream& input) : reader_(input) {
    const std::array<std::string, 5> columns = {
        "transaction_id", "amount", "transaction_date", "currency", "transaction_location"
    };
    if (!reader_.read(row_) || row_.size() != columns.size()) {
        throw std::runtime_error("expected a CSV header with five columns");
    }
    // Map the expected schema order to the actual CSV field positions.
    for (std::size_t i = 0; i < columns.size(); ++i) {
        const auto found = std::find(row_.begin(), row_.end(), columns[i]);
        if (found == row_.end()) {
            throw std::runtime_error("missing CSV column: " + columns[i]);
        }
        positions_[i] = static_cast<std::size_t>(found - row_.begin());
    }
}

bool TransactionCsvReader::read(Transaction& transaction) {
    try {
        ++record_;
        while (reader_.read(row_)) {
            if (row_.size() == 1 && row_.front().empty()) {
                ++record_;
                continue;
            }
            if (row_.size() != positions_.size()) {
                throw std::runtime_error("expected five fields");
            }
            transaction = {
                row_[positions_[0]], row_[positions_[1]], row_[positions_[2]],
                row_[positions_[3]], row_[positions_[4]]
            };
            return true;
        }
    } catch (const std::exception& error) {
        throw std::runtime_error("CSV record " + std::to_string(record_) + ": " + error.what());
    }
    return false;
}
