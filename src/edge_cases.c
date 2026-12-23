#include "edge_cases.h"
#include "engine.h"
#include "sort.h"
#include "hash.h"
#include "dcg.h"

#include <stdio.h>
#include <string.h>

typedef struct {
    size_t passed;
    size_t failed;
} EdgeResults;

static void edge_section(const char *name)
{
    printf("\n=== %s ===\n", name);
}

/* Each observed value comes from an actual function call, not a prewritten
   PASS. Keep the explanation and source pointer next to the result. */
static void edge_result(EdgeResults *results, const char *name,
                        const char *expected, const char *observed,
                        const char *handling, const char *source, bool ok)
{
    const char *border = "+------------+------------------------------------------------------------------+";
    puts(border);
    printf("| %-10s | %-64s |\n", "Case", name);
    printf("| %-10s | %-64s |\n", "Expected", expected);
    printf("| %-10s | %-64s |\n", "Actual", observed);
    printf("| %-10s | %-64s |\n", "Handling", handling);
    printf("| %-10s | %-64s |\n", "Source", source);
    printf("| %-10s | %-64s |\n", "Status", ok ? "PASS" : "FAIL");
    puts(border);
    if (ok) ++results->passed;
    else ++results->failed;
}

static Book edge_book(int id, const char *isbn)
{
    Book book = {0};
    book.book_id = id;
    snprintf(book.isbn, sizeof(book.isbn), "%s", isbn);
    snprintf(book.title, sizeof(book.title), "Demo book %d", id);
    snprintf(book.author, sizeof(book.author), "Demo author");
    snprintf(book.category, sizeof(book.category), "Demo");
    book.year = 2026;
    book.price = 10.0;
    book.copies_available = 5;
    return book;
}

static void sorting_cases(EdgeResults *results)
{
    static const SortAlgorithm algorithms[] = {
        SORT_INSERTION, SORT_MERGE_RECURSIVE, SORT_MERGE_ITERATIVE,
        SORT_HEAP, SORT_QUICK
    };
    char actual[65];
    size_t empty_ok = 0, single_ok = 0, equal_ok = 0;

    edge_section("SORTING");
    for (size_t a = 0; a < sizeof(algorithms) / sizeof(algorithms[0]); ++a) {
        CmpCtx ctx;
        bool ok = sort_books(NULL, 0, BOOK_FIELD_ID, algorithms[a], &ctx);
        if (ok && ctx.comparisons == 0 && ctx.swaps == 0 &&
            ctx.swaps_or_moves == 0) ++empty_ok;

        Book one = edge_book(7, "ONE");
        ok = sort_books(&one, 1, BOOK_FIELD_ID, algorithms[a], &ctx);
        if (ok && one.book_id == 7 && ctx.comparisons == 0 &&
            ctx.swaps == 0 && ctx.swaps_or_moves == 0) ++single_ok;

        Book tied[] = {edge_book(1, "A"), edge_book(2, "B"), edge_book(3, "C")};
        bool seen[3] = {false};
        ok = sort_books(tied, 3, BOOK_FIELD_PRICE, algorithms[a], &ctx);
        for (size_t i = 0; i < 3; ++i) {
            int id = tied[i].book_id;
            if (id < 1 || id > 3 || tied[i].price != 10.0) ok = false;
            else if (seen[id - 1]) ok = false;
            else seen[id - 1] = true;
        }
        if (ok) ++equal_ok;
    }
    snprintf(actual, sizeof(actual), "%zu/5 algorithms: success with zero operations", empty_ok);
    edge_result(results, "Empty array (0 books)",
                "Success; no comparisons, moves or swaps", actual,
                "Length < 2 returns before sorting.",
                "src/sort.c: sort_books()", empty_ok == 5);
    snprintf(actual, sizeof(actual), "%zu/5 algorithms: record unchanged; zero operations", single_ok);
    edge_result(results, "One book",
                "Success; same record and zero operations", actual,
                "A single book is already sorted.",
                "src/sort.c: sort_books()", single_ok == 5);
    snprintf(actual, sizeof(actual), "%zu/5 algorithms preserved all three IDs", equal_ok);
    edge_result(results, "Three books with equal prices (different IDs)",
                "All 3 records remain; none lost", actual,
                "Equal sort keys are allowed; unique ISBNs remain distinct.",
                "src/sort.c: sort_books(), compare_books()", equal_ok == 5);

    /* Exact counts for this insertion-sort implementation, per the move
       accounting in sort.c. These are observations from real executions. */
    for (int reversed = 0; reversed <= 1; ++reversed) {
        Book books[5];
        CmpCtx ctx;
        for (int i = 0; i < 5; ++i)
            books[i] = edge_book(reversed ? 5 - i : i + 1, "DEMO");
        bool ok = sort_books(books, 5, BOOK_FIELD_ID, SORT_INSERTION, &ctx);
        for (int i = 0; i < 5; ++i) if (books[i].book_id != i + 1) ok = false;
        ok = ok && ctx.comparisons == (reversed ? 10u : 4u)
            && ctx.swaps_or_moves == (reversed ? 18u : 8u) && ctx.swaps == 0;
        snprintf(actual, sizeof(actual), "%llu comparisons; %llu moves; %llu swaps",
                 ctx.comparisons, ctx.swaps_or_moves, ctx.swaps);
        edge_result(results, reversed ? "Reverse IDs [5,4,3,2,1]" : "Sorted IDs [1,2,3,4,5]",
                    reversed ? "Sorted; 10 comparisons, 18 moves, 0 swaps"
                             : "Sorted; 4 comparisons, 8 moves, 0 swaps",
                    actual, reversed ? "Shifts every smaller key to its correct position."
                                     : "No shifting; only key copies and writes.",
                    "src/sort.c: insertion_sort(), move_book()", ok);
    }
}

static void catalog_cases(EdgeResults *results)
{
    Catalog *catalog = catalog_create();
    CmpCtx ctx;
    SearchKey key = {.integer_value = 11};
    char actual[65];
    edge_section("CATALOG, VALIDATION AND SEARCH");
    if (catalog == NULL) {
        edge_result(results, "Create scratch catalog", "Allocated", "Allocation failed",
                    "Cannot run catalog demonstration.", "src/engine.c: catalog_create()", false);
        return;
    }
    const Book *found = catalog_linear_search(catalog, BOOK_FIELD_ID, key, &ctx);
    snprintf(actual, sizeof(actual), "%s; %llu comparison(s)",
             found == NULL ? "NOT FOUND" : "FOUND", ctx.comparisons);
    edge_result(results, "Search ID 11 in empty catalog",
                "NOT FOUND; zero comparisons", actual,
                "Empty catalog has no searchable records.",
                "src/search.c: catalog_linear_search()", found == NULL && ctx.comparisons == 0);

    Book first = edge_book(22, "EDGE-22"), second = edge_book(11, "EDGE-11");
    if (!catalog_add(catalog, &first) || !catalog_add(catalog, &second)) {
        edge_result(results, "Create two scratch records", "Both accepted", "Setup failed",
                    "Cannot run remaining catalog cases.", "src/engine.c: catalog_add()", false);
        catalog_destroy(catalog);
        return;
    }
    Book dup = edge_book(22, "EDGE-DUP-ID");
    bool accepted = catalog_add(catalog, &dup);
    snprintf(actual, sizeof(actual), "%s; %zu books",
             accepted ? "Accepted" : "Rejected", catalog_size(catalog));
    edge_result(results, "Duplicate book ID 22", "Rejected; 2 original books", actual,
                "IDs must be unique.", "src/engine.c: is_duplicate(), catalog_add()",
                !accepted && catalog_size(catalog) == 2);
    dup = edge_book(33, "EDGE-11");
    accepted = catalog_add(catalog, &dup);
    snprintf(actual, sizeof(actual), "%s; %zu books",
             accepted ? "Accepted" : "Rejected", catalog_size(catalog));
    edge_result(results, "Duplicate ISBN EDGE-11", "Rejected; 2 original books", actual,
                "ISBN identifies one catalog record.", "src/engine.c: is_duplicate(), catalog_add()",
                !accepted && catalog_size(catalog) == 2);

    Book invalid = edge_book(33, "EDGE-33");
    invalid.price = -1.0;
    accepted = catalog_add(catalog, &invalid);
    snprintf(actual, sizeof(actual), "%s; %zu books",
             accepted ? "Accepted" : "Rejected", catalog_size(catalog));
    edge_result(results, "Negative price (-1)", "Rejected; 2 original books", actual,
                "Price must be finite and nonnegative.", "src/engine.c: valid_book(), catalog_add()",
                !accepted && catalog_size(catalog) == 2);
    invalid.price = 10.0;
    invalid.copies_available = -2;
    accepted = catalog_add(catalog, &invalid);
    snprintf(actual, sizeof(actual), "%s; %zu books",
             accepted ? "Accepted" : "Rejected", catalog_size(catalog));
    edge_result(results, "Negative available copies (-2)", "Rejected; 2 original books", actual,
                "Stock cannot be negative.", "src/engine.c: valid_book(), catalog_add()",
                !accepted && catalog_size(catalog) == 2);

    found = catalog_binary_search_iterative(catalog, BOOK_FIELD_ID, key, &ctx);
    bool iterative_refused = found == NULL && ctx.comparisons == 0;
    found = catalog_binary_search_recursive(catalog, BOOK_FIELD_ID, key, &ctx);
    bool recursive_refused = found == NULL && ctx.comparisons == 0;
    snprintf(actual, sizeof(actual), "Iterative: %s; recursive: %s",
             iterative_refused ? "refused" : "unexpected",
             recursive_refused ? "refused" : "unexpected");
    edge_result(results, "Binary search on unsorted IDs [22,11]",
                "Both return NULL without comparisons", actual,
                "Sort by ID first using menu option 7.",
                "src/search.c: catalog_binary_search_iterative()/recursive()",
                iterative_refused && recursive_refused);

    bool sorted = catalog_sort(catalog, BOOK_FIELD_ID, SORT_QUICK, &ctx);
    key.integer_value = 999;
    found = catalog_binary_search_iterative(catalog, BOOK_FIELD_ID, key, &ctx);
    snprintf(actual, sizeof(actual), "%s; %llu comparison(s)",
             found == NULL ? "NOT FOUND" : "FOUND", ctx.comparisons);
    edge_result(results, "Search for missing ID 999 after sorting",
                "NOT FOUND without reading outside the array", actual,
                "Binary search stops when its range is exhausted.",
                "src/search.c: catalog_binary_search_iterative()", sorted && found == NULL);

    key.integer_value = 11;
    found = catalog_binary_search_iterative(catalog, BOOK_FIELD_ID, key, &ctx);
    bool found_first = found != NULL && found->book_id == 11;
    key.integer_value = 22;
    found = catalog_binary_search_recursive(catalog, BOOK_FIELD_ID, key, &ctx);
    bool found_last = found != NULL && found->book_id == 22;
    snprintf(actual, sizeof(actual), "First: %s; last: %s",
             found_first ? "FOUND" : "NOT FOUND", found_last ? "FOUND" : "NOT FOUND");
    edge_result(results, "Search at first and last array positions",
                "Both IDs found", actual, "Search bounds include both ends.",
                "src/search.c: both binary search functions", sorted && found_first && found_last);

    bool removed = catalog_remove_by_id(catalog, 999);
    snprintf(actual, sizeof(actual), "%s; %zu books",
             removed ? "Removed" : "NOT FOUND", catalog_size(catalog));
    edge_result(results, "Remove nonexistent ID 999", "NOT FOUND; 2 original books", actual,
                "A missing ID cannot delete another unrelated record.",
                "src/engine.c: catalog_remove_by_id()", !removed && catalog_size(catalog) == 2);

    /* Read a committed fixture, never create/delete any file during a demo.
       A missing fixture is not accepted as a successful malformed-file test. */
    const char *fixture = "data/edge_invalid_catalog.csv";
    FILE *file = fopen(fixture, "r");
    if (file == NULL) {
        edge_result(results, "CSV containing a duplicate ID", "Fixture available", "Fixture missing",
                    "Run from project root; check data/ directory.",
                    "data/edge_invalid_catalog.csv", false);
    } else {
        fclose(file);
        bool loaded = catalog_load_csv(catalog, fixture);
        bool preserved = catalog_size(catalog) == 2
                      && catalog_find_by_isbn(catalog, "EDGE-11") != NULL
                      && catalog_find_by_isbn(catalog, "EDGE-22") != NULL
                      && catalog_find_by_isbn(catalog, "EDGE-CSV-1") == NULL
                      && catalog_sorted_field(catalog) == BOOK_FIELD_ID;
        snprintf(actual, sizeof(actual), "Import %s; originals %s",
                 loaded ? "accepted" : "rejected", preserved ? "preserved" : "changed");
        edge_result(results, "CSV: valid first row, duplicate ID on second row",
                    "Reject whole import; original catalog preserved", actual,
                    "Loads into replacement; commits only after validation.",
                    "src/engine.c: catalog_load_csv()", !loaded && preserved);
    }

    /* A bad denominator should not force a binary recommendation.
       The values here are teaching inputs, not measured benchmarks. */
    SearchBenchmark example = {
        .field = BOOK_FIELD_ID, .catalog_size = catalog_size(catalog),
        .linear_cost_per_query = 0.000001,
        .binary_cost_per_query = 0.000002, .sort_cost = 0.001
    };
    bool needs_sort = true;
    SearchStrategy strategy = catalog_decide_search(catalog, BOOK_FIELD_ID, 100,
                                                     &example, true, &needs_sort);
    snprintf(actual, sizeof(actual), "Recommended: %s; needs sort: %s",
             strategy == SEARCH_LINEAR ? "linear" : "binary",
             needs_sort ? "yes" : "no");
    edge_result(results, "Teaching costs: linear 1us, binary 2us",
                "Linear; no break-even for these costs", actual,
                "Binary is slower per query; no sort savings.",
                "src/search.c: catalog_decide_search()", strategy == SEARCH_LINEAR && !needs_sort);

    catalog_destroy(catalog);
}

static void hashing_cases(EdgeResults *results)
{
    char actual[65];
    size_t position = 0;
    edge_section("HASHING");
    /* At capacity 17, K8 and K10 collide under the existing hash. */
    HashTable *table = hash_create(17, false);
    if (table != NULL && hash_insert(table, "K8", 8) && hash_insert(table, "K10", 10)) {
        hash_reset_stats(table);
        bool found = hash_find(table, "K10", &position);
        HashStats stats = hash_get_stats(table);
        snprintf(actual, sizeof(actual), "%s; probes=%llu; collisions=%llu",
                 found ? "FOUND" : "NOT FOUND", stats.probes, stats.collisions);
        edge_result(results, "Two keys collide: K8 and K10 (17 slots)",
                    "K10 found after 2 probes and 1 collision", actual,
                    "Linear probing checks the next slot.",
                    "src/hash.c: hash_insert(), hash_find()",
                    found && position == 10 && stats.probes == 2 && stats.collisions == 1);

        bool deleted = hash_delete(table, "K8");
        hash_reset_stats(table);
        found = hash_find(table, "K10", &position);
        stats = hash_get_stats(table);
        snprintf(actual, sizeof(actual), "%s; tombstones=%zu; probes=%llu",
                 found ? "FOUND" : "NOT FOUND", hash_tombstone_count(table), stats.probes);
        edge_result(results, "Delete K8, then look up K10 behind it",
                    "K10 found; 1 tombstone; 2 probes", actual,
                    "Tombstone is not an empty slot; probing continues.",
                    "src/hash.c: hash_delete(), hash_find()",
                    deleted && found && position == 10 &&
                    hash_tombstone_count(table) == 1 && stats.probes == 2);
    } else {
        edge_result(results, "Create collision example", "Both keys inserted", "Setup failed",
                    "Cannot run collision demonstration.", "src/hash.c: hash_create()", false);
    }
    hash_destroy(table);

    table = hash_create(3, false);
    if (table != NULL && hash_insert(table, "A", 0) && hash_insert(table, "B", 1)
        && hash_insert(table, "C", 2)) {
        bool added = hash_insert(table, "D", 3);
        snprintf(actual, sizeof(actual), "%s; occupied=%zu/%zu",
                 added ? "Accepted" : "Rejected", hash_size(table), hash_capacity(table));
        edge_result(results, "Fixed table full: attempt fourth key",
                    "Reject; preserve all 3 entries", actual,
                    "Bounded probe loop stops after capacity slots.",
                    "src/hash.c: hash_insert()", !added && hash_size(table) == 3);
        hash_reset_stats(table);
        bool found = hash_find(table, "MISSING", &position);
        HashStats stats = hash_get_stats(table);
        snprintf(actual, sizeof(actual), "%s; probes=%llu",
                 found ? "FOUND" : "NOT FOUND", stats.probes);
        edge_result(results, "Missing ISBN in a full fixed table",
                    "NOT FOUND after at most 3 probes", actual,
                    "Probe limit prevents an infinite loop.",
                    "src/hash.c: hash_find()", !found && stats.probes <= 3);
    } else {
        edge_result(results, "Create full fixed table", "3 keys inserted", "Setup failed",
                    "Cannot run fixed-table cases.", "src/hash.c: hash_create()", false);
    }
    hash_destroy(table);

    table = hash_create(3, true);
    if (table != NULL && hash_insert(table, "A", 0) && hash_insert(table, "B", 1)) {
        size_t before = hash_capacity(table);
        bool added = hash_insert(table, "C", 2);
        size_t after = hash_capacity(table);
        bool preserved = hash_find(table, "A", NULL) && hash_find(table, "B", NULL)
                      && hash_find(table, "C", NULL);
        snprintf(actual, sizeof(actual), "Capacity %zu -> %zu; keys %s",
                 before, after, preserved ? "preserved" : "missing");
        edge_result(results, "Auto-resize: next insert exceeds 0.75 load",
                    "Grow table and preserve all 3 keys", actual,
                    "Growth condition: (size+1)*4 > capacity*3.",
                    "src/hash.c: hash_insert(), resize_table()", added && after > before && preserved);
    } else {
        edge_result(results, "Create auto-resize table", "2 keys inserted", "Setup failed",
                    "Cannot run resize demonstration.", "src/hash.c: hash_create()", false);
    }
    hash_destroy(table);
}

static void acquisition_example(EdgeResults *results, const char *name,
                                const AcquisitionItem items[], size_t count,
                                int budget, int expected_value,
                                const char *handling)
{
    bool g_chosen[3], d_chosen[3];
    AcquisitionResult g, d;
    char expected[65], actual[65];
    bool g_ok = greedy_acquisition_selected(items, count, budget, g_chosen, &g);
    bool d_ok = dc_acquisition_selected(items, count, budget, d_chosen, &d);
    int g_cost = 0, d_cost = 0, g_value = 0, d_value = 0;
    size_t g_count = 0, d_count = 0;
    if (g_ok && d_ok) {
        for (size_t i = 0; i < count; ++i) {
            if (g_chosen[i]) { g_cost += items[i].price; g_value += items[i].demand; ++g_count; }
            if (d_chosen[i]) { d_cost += items[i].price; d_value += items[i].demand; ++d_count; }
        }
        snprintf(actual, sizeof(actual), "Greedy=%d (%zu books); D&C=%d (%zu books)",
                 g.value, g.selected_count, d.value, d.selected_count);
    } else {
        snprintf(actual, sizeof(actual), "Greedy %s; D&C %s",
                 g_ok ? "accepted" : "failed", d_ok ? "accepted" : "failed");
    }
    snprintf(expected, sizeof(expected), "Both total demand = %d; within budget", expected_value);
    edge_result(results, name, expected, actual, handling,
                "src/dcg.c: greedy_acquisition_selected(), dc_solve()",
                g_ok && d_ok && g.value == expected_value && d.value == expected_value
                && g_cost <= budget && d_cost <= budget
                && g_value == g.value && d_value == d.value
                && g_count == g.selected_count && d_count == d.selected_count);
}

static void acquisition_cases(EdgeResults *results)
{
    const AcquisitionItem items[] = {{10,60},{20,100},{30,120}};
    const AcquisitionItem free_items[] = {{0,5},{0,7},{1,9}};
    AcquisitionResult g, d;
    bool g_chosen[3], d_chosen[3];
    char actual[65];
    edge_section("DCG / 0-1 KNAPSACK");
    acquisition_example(results, "Budget 0; prices 10,20,30", items, 3, 0, 0,
                        "No positive-price item fits.");
    acquisition_example(results, "Budget 5; cheapest book costs 10", items, 3, 5, 0,
                        "Unaffordable books are skipped.");
    acquisition_example(results, "Budget 60; all prices total 60", items, 3, 60, 280,
                        "All three positive-demand books fit.");
    acquisition_example(results, "Budget 0; free books have demands 5 and 7", free_items, 3, 0, 12,
                        "Zero-price items fit; ratios avoid dividing by zero.");

    bool g_ok = greedy_acquisition_selected(items, 3, -1, g_chosen, &g);
    bool d_ok = dc_acquisition_selected(items, 3, -1, d_chosen, &d);
    snprintf(actual, sizeof(actual), "Greedy: %s; D&C: %s",
             g_ok ? "accepted" : "rejected", d_ok ? "accepted" : "rejected");
    edge_result(results, "Negative budget (-1)", "Both reject", actual,
                "Budget must be nonnegative.", "src/dcg.c: valid_input()", !g_ok && !d_ok);

    g_ok = greedy_acquisition_selected(items, 3, 0, g_chosen, &g);
    d_ok = dc_acquisition_selected(items, 3, 0, d_chosen, &d);
    /* Same guarded formula used by dcg_demo() and benchmark_dcg(). */
    if (g_ok && d_ok) {
        double gap = d.value > 0 ? 100.0 * (d.value - g.value) / d.value : 0.0;
        snprintf(actual, sizeof(actual), "Optimal demand=%d; gap=%.4f%%", d.value, gap);
        edge_result(results, "Optimal demand 0 (zero denominator)",
                    "Gap displayed as 0.0000%", actual,
                    "If optimal demand is zero, skip division.",
                    "src/main.c: dcg_demo(); src/bench.c: benchmark_dcg()",
                    d.value == 0 && gap == 0.0);
    } else {
        edge_result(results, "Optimal demand 0 (zero denominator)",
                    "Successful zero-demand computation", "Acquisition failed",
                    "Cannot calculate gap without valid results.",
                    "src/dcg.c: dc_acquisition_selected()", false);
    }
}

bool edge_cases_run(EdgeCaseGroup group)
{
    EdgeResults results = {0};
    if (group < EDGE_SORTING || group > EDGE_ALL) return false;
    puts("\n+-------------------------------------------------------------------------------+");
    printf("| %-77s |\n", "EDGE CASE DEMONSTRATION | Actual results vs expected behavior");
    puts("+-------------------------------------------------------------------------------+");
    puts("Temporary examples only; your active catalog and results/ CSVs are untouched.");
    if (group == EDGE_SORTING || group == EDGE_ALL) sorting_cases(&results);
    if (group == EDGE_CATALOG_SEARCH || group == EDGE_ALL) catalog_cases(&results);
    if (group == EDGE_HASHING || group == EDGE_ALL) hashing_cases(&results);
    if (group == EDGE_ACQUISITION || group == EDGE_ALL) acquisition_cases(&results);
    printf("\nEDGE CASE SUMMARY: %zu/%zu passed; %zu failed.\n",
           results.passed, results.passed + results.failed, results.failed);
    puts("A PASS means this specific example produced the expected behavior.");
    puts("Use make test for the six broader automated test suites.");
    if (group == EDGE_CATALOG_SEARCH || group == EDGE_ACQUISITION || group == EDGE_ALL) {
        puts("\nSCOPE LIMITATION (not a test):");
        puts("Customer checkout / automatic stock deduction is not implemented.");
        puts("The catalog stores copies_available; DCG selects each candidate at most once.");
        puts("Multiple-copy acquisition requires bounded knapsack; do not claim it is implemented.");
    }
    return results.failed == 0 && results.passed != 0;
}
