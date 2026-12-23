CC := gcc
CFLAGS := -std=c11 -Wall -Wextra -Wpedantic -O2 -Iinclude

BUILD_DIR := build
SRC_DIR := src
TEST_DIR := tests
INCLUDE_DIR := include
RESULT_DIR := results

LIB_OBJECTS := $(BUILD_DIR)/engine.o $(BUILD_DIR)/search.o $(BUILD_DIR)/sort.o $(BUILD_DIR)/hash.o $(BUILD_DIR)/dcg.o

.PHONY: all clean run bench test edge

all: $(BUILD_DIR)/library_system $(BUILD_DIR)/bench $(BUILD_DIR)/test_hash $(BUILD_DIR)/test_sort $(BUILD_DIR)/test_engine $(BUILD_DIR)/test_search $(BUILD_DIR)/test_dcg $(BUILD_DIR)/test_integration

$(BUILD_DIR)/library_system: $(BUILD_DIR)/main.o $(BUILD_DIR)/bench.o $(BUILD_DIR)/edge_cases.o $(LIB_OBJECTS)
	$(CC) $(CFLAGS) -o $@ $(BUILD_DIR)/main.o $(BUILD_DIR)/bench.o $(BUILD_DIR)/edge_cases.o $(LIB_OBJECTS)

$(BUILD_DIR)/bench: $(BUILD_DIR)/bench_main.o $(BUILD_DIR)/bench.o $(LIB_OBJECTS)
	$(CC) $(CFLAGS) -o $@ $(BUILD_DIR)/bench_main.o $(BUILD_DIR)/bench.o $(LIB_OBJECTS)

$(BUILD_DIR)/test_hash: $(BUILD_DIR)/test_hash.o $(BUILD_DIR)/hash.o
	$(CC) $(CFLAGS) -o $@ $(BUILD_DIR)/test_hash.o $(BUILD_DIR)/hash.o

$(BUILD_DIR)/test_sort: $(BUILD_DIR)/test_sort.o $(BUILD_DIR)/sort.o
	$(CC) $(CFLAGS) -o $@ $(BUILD_DIR)/test_sort.o $(BUILD_DIR)/sort.o

$(BUILD_DIR)/main.o: $(SRC_DIR)/main.c $(INCLUDE_DIR)/edge_cases.h $(INCLUDE_DIR)/bench.h $(INCLUDE_DIR)/engine.h $(INCLUDE_DIR)/dcg.h $(INCLUDE_DIR)/hash.h $(INCLUDE_DIR)/sort.h
	mkdir -p $(BUILD_DIR)
	$(CC) $(CFLAGS) -c $(SRC_DIR)/main.c -o $@

$(BUILD_DIR)/edge_cases.o: $(SRC_DIR)/edge_cases.c $(INCLUDE_DIR)/edge_cases.h $(INCLUDE_DIR)/engine.h $(INCLUDE_DIR)/sort.h $(INCLUDE_DIR)/hash.h $(INCLUDE_DIR)/dcg.h
	mkdir -p $(BUILD_DIR)
	$(CC) $(CFLAGS) -c $(SRC_DIR)/edge_cases.c -o $@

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

edge: $(BUILD_DIR)/library_system
	$(BUILD_DIR)/library_system --edge-cases

bench: $(BUILD_DIR)/bench
	$(BUILD_DIR)/bench

test: $(BUILD_DIR)/test_hash $(BUILD_DIR)/test_sort $(BUILD_DIR)/test_engine $(BUILD_DIR)/test_search $(BUILD_DIR)/test_dcg $(BUILD_DIR)/test_integration
	@mkdir -p "$(RESULT_DIR)"
	@report=$$(mktemp "$(RESULT_DIR)/.test_report.XXXXXX") || exit 1; \
	failures=0; details=''; \
	{ \
	    printf 'AUTOMATED TEST RESULTS\n'; \
	    printf 'Run started (UTC): %s\n' "$$(date -u '+%Y-%m-%d %H:%M:%S')"; \
	    border='+----------------------+--------+'; \
	    printf '%s\n| %-20s | %-6s |\n%s\n' "$$border" 'Test suite' 'Status' "$$border"; \
	    for test in $^; do \
	        name=$$(basename "$$test"); \
	        if output=$$("$$test" 2>&1); then \
	            status=PASS; \
	        else \
	            status=FAIL; failures=$$((failures + 1)); \
	        fi; \
	        printf '| %-20s | %-6s |\n' "$$name" "$$status"; \
	        details=$$(printf '%s\n\n--- %s (%s) ---\n%s\n' "$$details" "$$name" "$$status" "$$output"); \
	    done; \
	    printf '%s\n' "$$border"; \
	    if [ "$$failures" -eq 0 ]; then printf 'All 6 test suites passed.\n'; \
	    else printf '%s test suite(s) failed.\n' "$$failures"; fi; \
	    printf '\nWHAT EACH SUITE TESTED / ACTUAL VERIFIED OUTCOMES\n%s\n' "$$details"; \
	    printf '\nA PASS covers the assertions that ran, not every possible input.\n'; \
	} > "$$report" || { rm -f "$$report"; exit 1; }; \
	mv "$$report" "$(RESULT_DIR)/test_report.txt" || { rm -f "$$report"; exit 1; }; \
	cat "$(RESULT_DIR)/test_report.txt" || exit 1; \
	printf '\nSaved report: %s/test_report.txt\n' "$(RESULT_DIR)"; \
	test "$$failures" -eq 0

clean:
	rm -rf $(BUILD_DIR)
	@echo "Build cleaned; benchmark CSV files in $(RESULT_DIR)/ preserved."
