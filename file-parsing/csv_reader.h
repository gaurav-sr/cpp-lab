/// @file Declares the stream-based CSV record reader.
#pragma once

#include <iosfwd>
#include <string>
#include <vector>

/// Reads one logical CSV record at a time, including quoted fields spanning lines.
class CsvReader {
public:
    /// Fields in their original column order, with CSV quoting decoded.
    using Row = std::vector<std::string>;

    /// Starts at the current position of a seekable input stream and skips a UTF-8 BOM if present.
    /// The caller must keep the stream alive for the lifetime of the reader.
    explicit CsvReader(std::istream& input);
    /// Replaces row with the next complete record and returns true.
    /// Returns false at end of input and throws std::runtime_error on malformed CSV or a read failure.
    bool read(Row& row);

private:
    std::istream& input_;
};
