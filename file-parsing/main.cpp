/// @file Provides single-file and concurrent batch import commands.
#include "file_importer.h"
#include "importer.h"

#include <charconv>
#include <fstream>
#include <iostream>
#include <stdexcept>
#include <string>
#include <string_view>
#include <vector>

namespace {

constexpr const char* default_database = "transactions.sqlite";

/// Runs the original positional command for one CSV and an optional database.
int run_single(const char* path, const char* database_path) {
    std::ifstream input(path, std::ios::binary);
    if (!input) {
        throw std::runtime_error("could not open CSV file: " + std::string(path));
    }
    const auto count = import_csv(input, database_path);
    std::cout << "Imported " << count << " transaction(s) into " << database_path << '\n';
    return 0;
}

/// Reads batch options, then reports the outcome for every input file.
int run_batch(int argc, char* argv[]) {
    const char* database_path = default_database;
    std::size_t jobs = 2;
    int index = 1;
    for (; index < argc; ++index) {
        const std::string_view option = argv[index];
        if (option == "--") {
            ++index;
            break;
        }
        if (option != "--database" && option != "--jobs") {
            if (option.substr(0, 1) == "-") {
                throw std::invalid_argument("unknown option: " + std::string(option));
            }
            break;
        }
        ++index;
        if (index == argc) {
            throw std::invalid_argument("missing value for " + std::string(option));
        }
        if (option == "--database") {
            database_path = argv[index];
        } else {
            const std::string_view value = argv[index];
            const auto end = value.data() + value.size();
            const auto parsed = std::from_chars(value.data(), end, jobs);
            if (parsed.ec != std::errc{} || parsed.ptr != end || jobs == 0) {
                throw std::invalid_argument("--jobs requires a positive integer");
            }
        }
    }
    if (index == argc) {
        throw std::invalid_argument("provide at least one CSV file");
    }

    const std::vector<std::string> paths(argv + index, argv + argc);
    const auto results = import_files(paths, database_path, jobs);
    int status = 0;
    for (std::size_t i = 0; i < paths.size(); ++i) {
        if (results[i].error.empty()) {
            std::cout << paths[i] << ": imported " << results[i].rows
                      << " transaction(s) into " << database_path << '\n';
        } else {
            std::cerr << paths[i] << ": import failed: " << results[i].error << '\n';
            status = 1;
        }
    }
    return status;
}

}  // namespace

/// Selects the legacy positional command or the option-based batch command.
int main(int argc, char* argv[]) {
    if (argc == 1 || std::string_view(argv[1]) == "--help") {
        std::ostream& out = argc == 1 ? std::cerr : std::cout;
        out << "Usage: " << argv[0] << " <transactions.csv> [database.sqlite]\n"
            << "       " << argv[0] << " --database <database.sqlite> [--jobs N] <csv>...\n"
            << "       " << argv[0] << " --jobs N <csv>...\n";
        return argc == 1 ? 1 : 0;
    }

    try {
        if (std::string_view(argv[1]).substr(0, 2) == "--") {
            return run_batch(argc, argv);
        }
        if (argc > 3) {
            throw std::invalid_argument("use --database or --jobs before the CSV paths for batch imports");
        }
        return run_single(argv[1], argc == 3 ? argv[2] : default_database);
    } catch (const std::exception& error) {
        std::cerr << "Import failed: " << error.what() << '\n';
        return 1;
    }
}
