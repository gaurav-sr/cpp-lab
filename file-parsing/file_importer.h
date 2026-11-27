/// @file Declares concurrent CSV file import with one SQLite writer.
#pragma once

#include <cstddef>
#include <string>
#include <vector>

/// Outcome of one file import. Failed files report an error and zero committed rows.
struct FileImportResult {
    std::size_t rows = 0;
    std::string error;
};

/// Reads up to jobs files concurrently and commits them in input order.
/// Returns one result per path. A failed file does not prevent later imports.
std::vector<FileImportResult> import_files(const std::vector<std::string>& paths,
                                          const char* database_path, std::size_t jobs);
