/// @file Coordinates bounded CSV read-ahead and serialized writes.
#include "file_importer.h"
#include "transaction_csv_reader.h"

#include <algorithm>
#include <condition_variable>
#include <deque>
#include <exception>
#include <fstream>
#include <mutex>
#include <stdexcept>
#include <thread>
#include <utility>

namespace {

using Batch = std::vector<Transaction>;

/// Reads one CSV on a background thread and hands off a bounded number of batches.
class FileReader {
public:
    explicit FileReader(const std::string& path) : worker_([this, path] { produce(path); }) {}

    /// Stops a producer waiting on a full queue, then joins before destroying its state.
    ~FileReader() {
        {
            std::lock_guard<std::mutex> lock(mutex_);
            cancelled_ = true;
        }
        ready_.notify_all();
        worker_.join();
    }

    /// Takes the next batch or returns false at EOF. Rethrows a reader failure.
    bool take(Batch& batch) {
        std::unique_lock<std::mutex> lock(mutex_);
        ready_.wait(lock, [&] { return !batches_.empty() || finished_; });
        if (error_) {
            std::rethrow_exception(error_);
        }
        if (batches_.empty()) {
            return false;
        }
        batch = std::move(batches_.front());
        batches_.pop_front();
        ready_.notify_all();
        return true;
    }

private:
    static constexpr std::size_t batch_size = 256;
    static constexpr std::size_t queue_capacity = 2;

    /// Waits for buffer space and publishes a completed batch unless cancelled.
    bool publish(Batch batch) {
        std::unique_lock<std::mutex> lock(mutex_);
        ready_.wait(lock, [&] { return batches_.size() < queue_capacity || cancelled_; });
        if (cancelled_) {
            return false;
        }
        batches_.push_back(std::move(batch));
        ready_.notify_all();
        return true;
    }

    /// Parses records until EOF, failure, or writer cancellation.
    void produce(const std::string& path) {
        std::exception_ptr error;
        try {
            std::ifstream input(path, std::ios::binary);
            if (!input) {
                throw std::runtime_error("could not open CSV file: " + path);
            }
            TransactionCsvReader reader(input);
            bool more = true;
            while (more) {
                Batch batch;
                batch.reserve(batch_size);
                Transaction transaction;
                while (batch.size() < batch_size && (more = reader.read(transaction))) {
                    batch.push_back(std::move(transaction));
                }
                if (!batch.empty() && !publish(std::move(batch))) {
                    break;
                }
            }
        } catch (...) {
            error = std::current_exception();
        }
        {
            std::lock_guard<std::mutex> lock(mutex_);
            error_ = error;
            finished_ = true;
        }
        ready_.notify_all();
    }

    std::mutex mutex_;
    std::condition_variable ready_;
    std::deque<Batch> batches_;
    std::exception_ptr error_;
    bool cancelled_ = false;
    bool finished_ = false;
    std::thread worker_;
};

/// Drains one reader within a SQLite transaction, committing only after clean EOF.
std::size_t write_file(FileReader& reader, const char* database_path) {
    Batch batch;
    bool more = reader.take(batch);
    TransactionDatabase database(database_path);
    std::size_t count = 0;
    while (more) {
        for (const auto& transaction : batch) {
            database.insert(transaction);
            ++count;
        }
        more = reader.take(batch);
    }
    database.commit();
    return count;
}

}  // namespace

std::vector<FileImportResult> import_files(const std::vector<std::string>& paths,
                                          const char* database_path, std::size_t jobs) {
    if (jobs == 0) {
        throw std::invalid_argument("reader count must be positive");
    }
    std::vector<FileImportResult> results(paths.size());
    std::deque<FileReader> readers;
    const auto limit = std::min(jobs, paths.size());
    for (std::size_t i = 0; i < limit; ++i) {
        readers.emplace_back(paths[i]);
    }
    std::size_t next = limit;
    for (auto& result : results) {
        try {
            result.rows = write_file(readers.front(), database_path);
        } catch (const std::exception& error) {
            result.error = error.what();
        }
        readers.pop_front();
        if (next < paths.size()) {
            readers.emplace_back(paths[next++]);
        }
    }
    return results;
}
