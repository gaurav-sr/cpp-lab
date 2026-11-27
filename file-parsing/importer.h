/// @file Declares the CSV-to-SQLite import entry point.
#pragma once

#include <cstddef>
#include <iosfwd>

/// Appends transaction records from a seekable CSV stream to the SQLite database.
/// The stream must be positioned at the start of the CSV, before its header.
/// Returns the number of rows committed. Throws std::runtime_error on CSV or SQLite errors.
/// If an error occurs during the batch, SQLite rolls back its changes.
std::size_t import_csv(std::istream& input, const char* database_path);
