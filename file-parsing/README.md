# CSV transaction importer

## Build and run

You need a C++17 compiler, Make, and SQLite development headers. On Debian or
Ubuntu, install them with:

```sh
sudo apt install g++ make libsqlite3-dev
```

From the project directory, build the importer and run it with your CSV:

```sh
make
./transaction-import transactions.csv transactions.sqlite
```

The database path is optional and defaults to `transactions.sqlite` in the
current working directory. The importer creates the `transactions` table,
appends the rows, and prints the number imported. Reimporting a CSV appends its
rows again. If a record fails, SQLite rolls back that import.

## Import several files concurrently

```sh
./transaction-import --database transactions.sqlite --jobs 4 january.csv february.csv march.csv
./transaction-import --jobs 2 january.csv february.csv
```

Put options before the file paths. Batch mode defaults to two readers and
`transactions.sqlite`. Each reader buffers a limited number of rows. One
SQLite writer commits files in the order listed, with a separate transaction
for each file. Failed files are reported individually and their rows are rolled
back. Other files can still succeed. The command exits with status 1 if any
file fails.

Use `--jobs 1` as a baseline when measuring the effect of adding readers.
Multiple readers can overlap CSV parsing with writes. The SQLite write rate
still limits throughput. Use a fresh database for each benchmark run.

## CSV format

The file must have these five headers, in any order:

```csv
transaction_id,amount,transaction_date,currency,transaction_location
001,19.95,2026-11-27,EUR,"Dublin, Ireland"
```

Quoted fields can contain commas, double quotes escaped as `""`, and line
breaks. All fields are stored as SQLite `TEXT` to preserve values such as
leading zeros in IDs and the original amount and date formats. The importer
validates CSV structure and accepts field values as supplied.

## Tests

```sh
make test
```

The tests cover CSV quoting, empty fields, invalid headers, column mapping,
duplicate imports, rollback, and a concurrent batch with valid and failed files. The SQLite tests use a temporary database.

## Source layout

- `main.cpp` handles command-line arguments and reports the result.
- `CsvReader` in `csv_reader.h` and `csv_reader.cpp` reads one logical record at a time from a seekable stream.
- `TransactionCsvReader` validates the header and maps fields by column name.
- `import_csv` imports a single stream. `import_files` coordinates background readers and the shared SQLite writer.
- `TransactionDatabase` in `transaction_database.h` and `transaction_database.cpp` owns the SQLite connection and reuses a prepared insert for each record.
- `tests/test_importer.cpp` contains the parser and SQLite tests.
