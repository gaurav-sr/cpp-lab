/// @file Implements UTF-8 BOM handling and CSV record parsing.
#include "csv_reader.h"

#include <cstdio>
#include <istream>
#include <stdexcept>

CsvReader::CsvReader(std::istream& input) : input_(input) {
    // Skip an optional UTF-8 byte order mark.
    const auto start = input_.tellg();
    char prefix[3];
    if (!input_.read(prefix, sizeof prefix) ||
        std::string(prefix, sizeof prefix) != "\xEF\xBB\xBF") {
        input_.clear();
        input_.seekg(start);
    }
}

bool CsvReader::read(Row& row) {
    // After a closing quote, only a separator, record ending, or second quote is valid.
    // A second quote represents a literal double quote and resumes the quoted field.
    enum class State { start, unquoted, quoted, closed };
    State state = State::start;
    row.assign(1, "");
    bool consumed = false;

    for (int ch; (ch = input_.get()) != EOF;) {
        consumed = true;
        if (state == State::quoted) {
            if (ch == '"') {
                state = State::closed;
            } else {
                row.back() += static_cast<char>(ch);
            }
            continue;
        }
        if (ch == '\n' || ch == '\r') {
            if (ch == '\r' && input_.peek() == '\n') {
                input_.get();
            }
            return true;
        }
        if (ch == ',') {
            row.emplace_back();
            state = State::start;
        } else if (ch == '"' && (state == State::start || state == State::closed)) {
            if (state == State::closed) {
                row.back() += '"';
            }
            state = State::quoted;
        } else if (ch == '"' || state == State::closed) {
            throw std::runtime_error("invalid CSV quoting");
        } else {
            row.back() += static_cast<char>(ch);
            state = State::unquoted;
        }
    }
    if (input_.bad() || !input_.eof()) {
        throw std::runtime_error("could not read CSV");
    }
    if (state == State::quoted) {
        throw std::runtime_error("unterminated quoted field");
    }
    return consumed;
}
