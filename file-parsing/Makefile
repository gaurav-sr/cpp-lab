# Build the importer and test runner from shared modules.
CXXFLAGS ?= -O2 -Wall -Wextra -Wpedantic
LDLIBS ?= -lsqlite3

modules := csv_reader.o transaction_csv_reader.o importer.o file_importer.o transaction_database.o

transaction-import: main.o $(modules)
	$(CXX) -pthread $(LDFLAGS) $^ $(LDLIBS) -o $@

transaction-tests: tests/test_importer.o $(modules)
	$(CXX) -pthread $(LDFLAGS) $^ $(LDLIBS) -o $@

# Generate header dependencies so header changes rebuild the affected objects.
%.o: %.cpp
	$(CXX) $(CPPFLAGS) $(CXXFLAGS) -pthread -std=c++17 -I. -MMD -MP -c $< -o $@

.PHONY: test clean
test: transaction-tests
	@dir=$$(mktemp -d) && trap 'rm -f "$$dir"/transactions.sqlite*; rmdir "$$dir"' EXIT && ./transaction-tests "$$dir/transactions.sqlite"

clean:
	rm -f transaction-import transaction-tests *.o *.d tests/*.o tests/*.d

-include main.d $(modules:.o=.d) tests/test_importer.d
