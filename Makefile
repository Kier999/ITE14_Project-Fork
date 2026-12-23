CC := gcc
CFLAGS := -std=c11 -Wall -Wextra -Wpedantic -O2 -Iinclude

BUILD_DIR := build
SRC_DIR := src
TEST_DIR := tests
INCLUDE_DIR := include
RESULT_DIR := results

LIB_OBJECTS := $(BUILD_DIR)/engine.o $(BUILD_DIR)/search.o $(BUILD_DIR)/sort.o $(BUILD_DIR)/hash.o $(BUILD_DIR)/dcg.o

.PHONY: all clean run bench test

all: $(BUILD_DIR)/library_system $(BUILD_DIR)/bench $(BUILD_DIR)/test_hash $(BUILD_DIR)/test_sort $(BUILD_DIR)/test_engine $(BUILD_DIR)/test_search $(BUILD_DIR)/test_dcg $(BUILD_DIR)/test_integration

$(BUILD_DIR)/library_system: $(BUILD_DIR)/main.o $(BUILD_DIR)/bench.o $(LIB_OBJECTS)
	$(CC) $(CFLAGS) -o $@ $(BUILD_DIR)/main.o $(BUILD_DIR)/bench.o $(LIB_OBJECTS)

$(BUILD_DIR)/bench: $(BUILD_DIR)/bench_main.o $(BUILD_DIR)/bench.o $(LIB_OBJECTS)
	$(CC) $(CFLAGS) -o $@ $(BUILD_DIR)/bench_main.o $(BUILD_DIR)/bench.o $(LIB_OBJECTS)

$(BUILD_DIR)/test_hash: $(BUILD_DIR)/test_hash.o $(BUILD_DIR)/hash.o
	$(CC) $(CFLAGS) -o $@ $(BUILD_DIR)/test_hash.o $(BUILD_DIR)/hash.o

$(BUILD_DIR)/test_sort: $(BUILD_DIR)/test_sort.o $(BUILD_DIR)/sort.o
	$(CC) $(CFLAGS) -o $@ $(BUILD_DIR)/test_sort.o $(BUILD_DIR)/sort.o

$(BUILD_DIR)/main.o: $(SRC_DIR)/main.c $(INCLUDE_DIR)/bench.h $(INCLUDE_DIR)/engine.h $(INCLUDE_DIR)/dcg.h $(INCLUDE_DIR)/hash.h $(INCLUDE_DIR)/sort.h
	mkdir -p $(BUILD_DIR)
	$(CC) $(CFLAGS) -c $(SRC_DIR)/main.c -o $@

$(BUILD_DIR)/engine.o: $(SRC_DIR)/engine.c $(INCLUDE_DIR)/engine.h $(INCLUDE_DIR)/hash.h $(INCLUDE_DIR)/sort.h
	mkdir -p $(BUILD_DIR)
	$(CC) $(CFLAGS) -c $(SRC_DIR)/engine.c -o $@

$(BUILD_DIR)/search.o: $(SRC_DIR)/search.c $(INCLUDE_DIR)/engine.h
	mkdir -p $(BUILD_DIR)
	$(CC) $(CFLAGS) -c $(SRC_DIR)/search.c -o $@

$(BUILD_DIR)/sort.o: $(SRC_DIR)/sort.c $(INCLUDE_DIR)/sort.h $(INCLUDE_DIR)/engine.h
	mkdir -p $(BUILD_DIR)
	$(CC) $(CFLAGS) -c $(SRC_DIR)/sort.c -o $@

$(BUILD_DIR)/dcg.o: $(SRC_DIR)/dcg.c $(INCLUDE_DIR)/dcg.h
	mkdir -p $(BUILD_DIR)
	$(CC) $(CFLAGS) -c $(SRC_DIR)/dcg.c -o $@

$(BUILD_DIR)/hash.o: $(SRC_DIR)/hash.c $(INCLUDE_DIR)/hash.h
	mkdir -p $(BUILD_DIR)
	$(CC) $(CFLAGS) -c $(SRC_DIR)/hash.c -o $@

$(BUILD_DIR)/bench.o: $(SRC_DIR)/bench.c $(INCLUDE_DIR)/bench.h $(INCLUDE_DIR)/engine.h $(INCLUDE_DIR)/sort.h $(INCLUDE_DIR)/hash.h $(INCLUDE_DIR)/dcg.h
	mkdir -p $(BUILD_DIR)
	$(CC) $(CFLAGS) -c $(SRC_DIR)/bench.c -o $@

$(BUILD_DIR)/bench_main.o: $(SRC_DIR)/bench_main.c $(INCLUDE_DIR)/bench.h
	mkdir -p $(BUILD_DIR)
	$(CC) $(CFLAGS) -c $(SRC_DIR)/bench_main.c -o $@

$(BUILD_DIR)/test_hash.o: $(TEST_DIR)/test_hash.c $(INCLUDE_DIR)/hash.h
	mkdir -p $(BUILD_DIR)
	$(CC) $(CFLAGS) -c $(TEST_DIR)/test_hash.c -o $@

$(BUILD_DIR)/test_sort.o: $(TEST_DIR)/test_sort.c $(INCLUDE_DIR)/sort.h $(INCLUDE_DIR)/engine.h
	mkdir -p $(BUILD_DIR)
	$(CC) $(CFLAGS) -c $(TEST_DIR)/test_sort.c -o $@

$(BUILD_DIR)/test_engine.o: $(TEST_DIR)/test_engine.c $(INCLUDE_DIR)/engine.h
	mkdir -p $(BUILD_DIR)
	$(CC) $(CFLAGS) -c $(TEST_DIR)/test_engine.c -o $@

$(BUILD_DIR)/test_engine: $(BUILD_DIR)/test_engine.o $(LIB_OBJECTS)
	$(CC) $(CFLAGS) -o $@ $(BUILD_DIR)/test_engine.o $(LIB_OBJECTS)

$(BUILD_DIR)/test_search.o: $(TEST_DIR)/test_search.c $(INCLUDE_DIR)/engine.h
	mkdir -p $(BUILD_DIR)
	$(CC) $(CFLAGS) -c $(TEST_DIR)/test_search.c -o $@

$(BUILD_DIR)/test_search: $(BUILD_DIR)/test_search.o $(LIB_OBJECTS)
	$(CC) $(CFLAGS) -o $@ $(BUILD_DIR)/test_search.o $(LIB_OBJECTS)

$(BUILD_DIR)/test_dcg.o: $(TEST_DIR)/test_dcg.c $(INCLUDE_DIR)/dcg.h
	mkdir -p $(BUILD_DIR)
	$(CC) $(CFLAGS) -c $(TEST_DIR)/test_dcg.c -o $@

$(BUILD_DIR)/test_dcg: $(BUILD_DIR)/test_dcg.o $(BUILD_DIR)/dcg.o
	$(CC) $(CFLAGS) -o $@ $(BUILD_DIR)/test_dcg.o $(BUILD_DIR)/dcg.o

$(BUILD_DIR)/test_integration.o: $(TEST_DIR)/test_integration.c $(INCLUDE_DIR)/engine.h
	mkdir -p $(BUILD_DIR)
	$(CC) $(CFLAGS) -c $(TEST_DIR)/test_integration.c -o $@

$(BUILD_DIR)/test_integration: $(BUILD_DIR)/test_integration.o $(LIB_OBJECTS)
	$(CC) $(CFLAGS) -o $@ $(BUILD_DIR)/test_integration.o $(LIB_OBJECTS)

run: $(BUILD_DIR)/library_system
	$(BUILD_DIR)/library_system

bench: $(BUILD_DIR)/bench
	$(BUILD_DIR)/bench

test: $(BUILD_DIR)/test_hash $(BUILD_DIR)/test_sort $(BUILD_DIR)/test_engine $(BUILD_DIR)/test_search $(BUILD_DIR)/test_dcg $(BUILD_DIR)/test_integration
	@printf '\nAUTOMATED TEST RESULTS\n'; \
	border='+----------------------+--------+'; \
	printf '%s\n| %-20s | %-6s |\n%s\n' "$$border" 'Test suite' 'Status' "$$border"; \
	failures=0; \
	for test in $^; do \
	    name=$${test##*/}; \
	    if output=$$("$$test" 2>&1); then \
	        printf '| %-20s | %-6s |\n' "$$name" PASS; \
	    else \
	        printf '| %-20s | %-6s |\n' "$$name" FAIL; \
	        printf '%s\n' "$$output" >&2; \
	        failures=$$((failures + 1)); \
	    fi; \
	done; \
	printf '%s\n' "$$border"; \
	if [ "$$failures" -eq 0 ]; then printf 'All 6 test suites passed.\n'; \
	else printf '%s test suite(s) failed.\n' "$$failures"; exit 1; fi

clean:
	rm -rf $(BUILD_DIR)
	rm -f $(RESULT_DIR)/*.csv build/test_engine_catalog.csv build/test_integration.csv
