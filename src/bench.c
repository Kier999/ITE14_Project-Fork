#include "dcg.h"
#include "engine.h"
#include "hash.h"
#include "sort.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

#define SORT_SIZES_COUNT 4
#define SORT_REPEATS 3

static const size_t sort_sizes[SORT_SIZES_COUNT] = {100, 500, 1000, 5000};

static unsigned int state_next(unsigned int *state)
{
    *state = *state * 1664525u + 1013904223u;
    return *state;
}

static Book make_benchmark_book(size_t i, unsigned int *state)
{
    Book book;
    memset(&book, 0, sizeof(book));
    book.book_id = (int)i + 1;
    snprintf(book.isbn, sizeof(book.isbn), "I%d", (int)i + 1);
    snprintf(book.title, sizeof(book.title), "Title %zu", i + 1);
    snprintf(book.author, sizeof(book.author), "Author %u",
             1u + state_next(state) % 100u);
    snprintf(book.category, sizeof(book.category), "Category %u",
             1u + state_next(state) % 10u);
    book.year = 1970 + (int)(state_next(state) % 57u);
    book.price = (double)(state_next(state) % 10000u) / 100.0;
    book.copies_available = (int)(state_next(state) % 20u);
    return book;
}

static void fill_pattern(Book *array, size_t length, int pattern)
{
    unsigned int state = 123456u;
    size_t i;

    for (i = 0; i < length; ++i) {
        array[i] = make_benchmark_book(i, &state);
        if (pattern == 1) {
            array[i].book_id = (int)i;
        } else if (pattern == 2) {
            array[i].book_id = (int)(length - i);
        } else if (pattern == 3) {
            array[i].book_id = (int)(state_next(&state) % 100000u);
        }
    }
}

static const char *algorithm_name(SortAlgorithm algorithm)
{
    switch (algorithm) {
        case SORT_INSERTION: return "insertion";
        case SORT_MERGE_RECURSIVE: return "merge_recursive";
        case SORT_MERGE_ITERATIVE: return "merge_iterative";
        case SORT_HEAP: return "heap";
        case SORT_QUICK: return "quick";
        default: return "unknown";
    }
}

static const char *pattern_name(int pattern)
{
    if (pattern == 1) return "sorted";
    if (pattern == 2) return "reverse";
    return "random";
}

static void benchmark_sorting(void)
{
    FILE *csv = fopen("sorting_bench.csv", "w");
    static const SortAlgorithm algorithms[] = {
        SORT_INSERTION, SORT_MERGE_RECURSIVE, SORT_MERGE_ITERATIVE,
        SORT_HEAP, SORT_QUICK
    };
    size_t si, ai, pi;

    static const char *border =
        "+----------+-----------------+--------+--------------+--------------+--------------+";
    puts("\nSORTING BENCHMARK | Averages of 3 runs");
    if (csv == NULL) {
        fprintf(stderr, "Could not create sorting_bench.csv\n");
        return;
    }
    fprintf(csv, "pattern,algorithm,size,cpu_seconds,comparisons,moves\n");

    for (pi = 1; pi <= 3; ++pi) {
        printf("\nInput pattern: %s\n", pattern_name((int)pi));
        puts(border);
        printf("| %-8s | %-15s | %6s | %12s | %12s | %12s |\n",
               "Pattern", "Algorithm", "Books", "CPU (sec)", "Comparisons", "Moves");
        puts(border);
        for (ai = 0; ai < sizeof(algorithms) / sizeof(algorithms[0]); ++ai) {
            for (si = 0; si < SORT_SIZES_COUNT; ++si) {
                double seconds = 0.0;
                unsigned long long comparisons = 0;
                unsigned long long moves = 0;
                size_t repeat;

                for (repeat = 0; repeat < SORT_REPEATS; ++repeat) {
                    Book *array = (Book *)malloc(sort_sizes[si] * sizeof(*array));
                    CmpCtx ctx;

                    if (array == NULL) {
                        fprintf(stderr, "Out of memory in sorting benchmark\n");
                        fclose(csv);
                        return;
                    }
                    fill_pattern(array, sort_sizes[si], (int)pi);
                    if (!sort_books(array, sort_sizes[si], BOOK_FIELD_ID,
                                    algorithms[ai], &ctx)) {
                        free(array);
                        continue;
                    }
                    seconds += ctx.elapsed_seconds;
                    comparisons += ctx.comparisons;
                    moves += ctx.swaps_or_moves;
                    free(array);
                }

                seconds /= (double)SORT_REPEATS;
                comparisons /= SORT_REPEATS;
                moves /= SORT_REPEATS;
                printf("| %-8s | %-15s | %6zu | %12.9f | %12llu | %12llu |\n",
                       pattern_name((int)pi), algorithm_name(algorithms[ai]),
                       sort_sizes[si], seconds,
                       (unsigned long long)comparisons,
                       (unsigned long long)moves);
                fprintf(csv, "%s,%s,%zu,%.9f,%llu,%llu\n",
                        pattern_name((int)pi), algorithm_name(algorithms[ai]),
                        sort_sizes[si], seconds,
                        (unsigned long long)comparisons,
                        (unsigned long long)moves);
            }
            puts(border);
        }
    }
    fclose(csv);
}

static void benchmark_hashing(void)
{
    static const double load_factors[] = {0.25, 0.50, 0.75, 0.90};
    FILE *csv = fopen("hash_bench.csv", "w");
    size_t lf;

    static const char *border =
        "+--------+--------+----------+----------+----------+----------+";
    puts("\nHASH BENCHMARK | Average probes per operation");
    puts("Fixed prime table, no resize");
    puts(border);
    printf("| %6s | %6s | %8s | %8s | %8s | %8s |\n",
           "Target", "Actual", "Insert", "Hit", "Miss", "Delete");
    puts(border);
    if (csv == NULL) {
        fprintf(stderr, "Could not create hash_bench.csv\n");
        exit(EXIT_FAILURE);
    }
    fprintf(csv, "target_load,actual_load,inserts,insert_probes,insert_collisions,"
                 "successful_search_probes,unsuccessful_search_probes,delete_probes,"
                 "tombstones,avg_insert_probes,avg_hit_probes,avg_miss_probes,avg_delete_probes\n");

    for (lf = 0; lf < sizeof(load_factors) / sizeof(load_factors[0]); ++lf) {
        const size_t capacity = 1009;
        size_t count = (size_t)(load_factors[lf] * (double)capacity);
        HashTable *table = hash_create(capacity, false);
        size_t i;
        HashStats insert, hit, miss, deletion;
        double actual;

        if (table == NULL) exit(EXIT_FAILURE);
        for (i = 0; i < count; ++i) {
            char isbn[20];
            snprintf(isbn, sizeof(isbn), "K%d", (int)i);
            if (!hash_insert(table, isbn, i)) goto failed;
        }
        actual = (double)hash_size(table) / hash_capacity(table);
        insert = hash_get_stats(table);
        hash_reset_stats(table);
        for (i = 0; i < count; ++i) {
            char isbn[20];
            size_t position;
            snprintf(isbn, sizeof(isbn), "K%d", (int)i);
            if (!hash_find(table, isbn, &position) || position != i) goto failed;
        }
        hit = hash_get_stats(table);
        hash_reset_stats(table);
        for (i = 0; i < count; ++i) {
            char isbn[20];
            snprintf(isbn, sizeof(isbn), "M%d", (int)i);
            if (hash_find(table, isbn, NULL)) goto failed;
        }
        miss = hash_get_stats(table);
        hash_reset_stats(table);
        for (i = 0; i < count / 2; ++i) {
            char isbn[20];
            snprintf(isbn, sizeof(isbn), "K%d", (int)i);
            if (!hash_delete(table, isbn)) goto failed;
        }
        deletion = hash_get_stats(table);
        /* Deleted keys must be absent; other probe chains must still work. */
        for (i = 0; i < count; ++i) {
            char isbn[20];
            size_t position;
            snprintf(isbn, sizeof(isbn), "K%d", (int)i);
            if (hash_find(table, isbn, &position) != (i >= count / 2)) goto failed;
            if (i >= count / 2 && position != i) goto failed;
        }
        printf("| %6.2f | %6.3f | %8.2f | %8.2f | %8.2f | %8.2f |\n",
               load_factors[lf], actual, (double)insert.probes / count,
               (double)hit.probes / count, (double)miss.probes / count,
               (double)deletion.probes / (count / 2));
        fprintf(csv, "%.2f,%.6f,%zu,%llu,%llu,%llu,%llu,%llu,%zu,%.6f,%.6f,%.6f,%.6f\n",
                load_factors[lf], actual, count, insert.probes, insert.collisions,
                hit.probes, miss.probes, deletion.probes, hash_tombstone_count(table),
                (double)insert.probes / count, (double)hit.probes / count,
                (double)miss.probes / count, (double)deletion.probes / (count / 2));
        hash_destroy(table);
        continue;
failed:
        hash_destroy(table);
        fclose(csv);
        fprintf(stderr, "Hash benchmark correctness check failed\n");
        exit(EXIT_FAILURE);
    }
    puts(border);
    fclose(csv);
}

/*
 * Search break-even analysis.
 *
 * On an unsorted catalog we have two choices for answering q queries:
 *   linear:        q * L        (no preparation)
 *   sort + binary: S + q * B    (pay for one sort first)
 * where L and B are the measured costs of one query and S is the measured
 * cost of one sort. Binary search becomes cheaper once q > S / (L - B).
 */
static void benchmark_search_break_even(void)
{
    enum { SORT_RUNS = 40, LINEAR_QUERIES = 20000, BINARY_QUERIES = 1000000 };
    const size_t length = 5000;
    FILE *csv;
    Catalog *catalog = catalog_create();
    SearchBenchmark benchmark;
    SearchKey key;
    CmpCtx ctx;
    clock_t start;
    clock_t sort_ticks = 0;
    double linear_cost, binary_cost, sort_cost;
    size_t i, q, run, found = 0;

    puts("\nMeasured linear/binary/search-sort break-even");
    if (catalog == NULL) {
        return;
    }
    if (!catalog_generate_random(catalog, length, 2026u)) {
        catalog_destroy(catalog);
        return;
    }
    memset(&key, 0, sizeof(key));

    /* Sort cost. Ordering by price first scrambles the IDs (untimed), so
       every timed run sorts unsorted data. Includes the hash rebuild,
       because catalog_sort() always does it. */
    for (run = 0; run < SORT_RUNS; ++run) {
        bool ok;
        if (!catalog_sort(catalog, BOOK_FIELD_PRICE, SORT_MERGE_RECURSIVE, &ctx)) {
            catalog_destroy(catalog);
            return;
        }
        start = clock();
        ok = catalog_sort(catalog, BOOK_FIELD_ID, SORT_QUICK, &ctx);
        sort_ticks += clock() - start;
        if (!ok) {
            catalog_destroy(catalog);
            return;
        }
    }
    sort_cost = (double)sort_ticks / CLOCKS_PER_SEC / SORT_RUNS;

    /* Binary search cost, on the catalog that is now sorted by ID. */
    start = clock();
    for (i = 0; i < BINARY_QUERIES; ++i) {
        key.integer_value = (int)((i * 7919u) % length) + 1;
        found += catalog_binary_search_iterative(catalog, BOOK_FIELD_ID,
                                                 key, &ctx) != NULL;
    }
    binary_cost = (double)(clock() - start) / CLOCKS_PER_SEC / BINARY_QUERIES;

    /* Linear search cost, on an unsorted catalog. */
    if (!catalog_sort(catalog, BOOK_FIELD_PRICE, SORT_MERGE_RECURSIVE, &ctx)) {
        catalog_destroy(catalog);
        return;
    }
    start = clock();
    for (i = 0; i < LINEAR_QUERIES; ++i) {
        key.integer_value = (int)((i * 7919u) % length) + 1;
        found += catalog_linear_search(catalog, BOOK_FIELD_ID, key, &ctx) != NULL;
    }
    linear_cost = (double)(clock() - start) / CLOCKS_PER_SEC / LINEAR_QUERIES;

    if (found != (size_t)BINARY_QUERIES + LINEAR_QUERIES) {
        fprintf(stderr, "Search benchmark error: some keys were not found\n");
        catalog_destroy(catalog);
        return;
    }

    printf("catalog size:            %zu books\n", length);
    printf("one sort (avg of %d):    %.3f microseconds\n", SORT_RUNS, sort_cost * 1e6);
    printf("one linear search (avg): %.3f microseconds\n", linear_cost * 1e6);
    printf("one binary search (avg): %.3f microseconds\n", binary_cost * 1e6);
    if (linear_cost > binary_cost) {
        printf("break-even: sorting pays off after about %.0f queries\n",
               sort_cost / (linear_cost - binary_cost));
    } else {
        puts("break-even: none, binary search was not faster per query");
    }

    csv = fopen("search_break_even.csv", "w");
    if (csv == NULL) {
        fprintf(stderr, "Could not create search_break_even.csv\n");
    } else {
        fprintf(csv, "queries,linear_cpu_seconds,sort_plus_binary_cpu_seconds,recommended_strategy\n");
    }

    benchmark.field = BOOK_FIELD_ID;
    benchmark.catalog_size = catalog_size(catalog);
    benchmark.linear_cost_per_query = linear_cost;
    benchmark.binary_cost_per_query = binary_cost;
    benchmark.sort_cost = sort_cost;

    /* The catalog is unsorted by ID here, so the decision includes sort_cost. */
    const char *border = "+----------+---------------+---------------+-----------------------+";
    puts("\nSEARCH STRATEGY COMPARISON | CPU seconds");
    puts(border);
    printf("| %8s | %13s | %13s | %-21s |\n",
           "Queries", "Linear", "Sort + binary", "Recommended");
    puts(border);
    for (q = 1; q <= 4096; q *= 2) {
        bool needs_sort = false;
        SearchStrategy strategy = catalog_decide_search(
            catalog, BOOK_FIELD_ID, q, &benchmark, true, &needs_sort);
        const char *name = strategy == SEARCH_LINEAR
                         ? "linear" : "binary_iterative+sort";
        double linear_total = linear_cost * (double)q;
        double binary_total = sort_cost + binary_cost * (double)q;

        printf("| %8zu | %13.9f | %13.9f | %-21s |\n",
               q, linear_total, binary_total, name);
        if (csv != NULL) {
            fprintf(csv, "%zu,%.9f,%.9f,%s\n", q, linear_total, binary_total, name);
        }
    }

    puts(border);
    if (csv != NULL) {
        fclose(csv);
    }
    catalog_destroy(catalog);
}

/* Small repeatable random numbers so every machine builds the same items. */
static unsigned int dcg_next(unsigned int *state)
{
    *state = *state * 1103515245u + 12345u;
    return (*state >> 16) & 0x7fffu;
}

/* kind 0: random price and demand. kind 1: demand = price + 10 ("strongly
   correlated"), the classic hard case for the ratio-greedy rule. */
static void dcg_make_items(AcquisitionItem *items, size_t count, int kind,
                           unsigned int seed, int *budget)
{
    unsigned int state = seed;
    long total_price = 0;
    size_t i;

    for (i = 0; i < count; ++i) {
        items[i].price = 1 + (int)(dcg_next(&state) % 100u);
        items[i].demand = kind == 0 ? 1 + (int)(dcg_next(&state) % 100u)
                                    : items[i].price + 10;
        total_price += items[i].price;
    }
    *budget = (int)(total_price / 3);
    if (*budget < 1) {
        *budget = 1;
    }
}

/* Average seconds for one call: repeat until at least 0.02 s has passed. */
static double dcg_time(AcquisitionResult (*fn)(const AcquisitionItem *, size_t, int),
                       const AcquisitionItem *items, size_t count, int budget)
{
    size_t reps = 1, i;

    for (;;) {
        clock_t start = clock();
        double elapsed;

        for (i = 0; i < reps; ++i) {
            (void)fn(items, count, budget);
        }
        elapsed = (double)(clock() - start) / CLOCKS_PER_SEC;
        if (elapsed >= 0.02 || reps >= 1000000u) {
            return elapsed / (double)reps;
        }
        reps *= 4;
    }
}

static void benchmark_dcg(void)
{
    enum { SEEDS = 5 };
    static const size_t sizes[] = {10, 100, 1000};
    static const char *kind_names[] = {"random", "correlated"};
    FILE *csv = fopen("dcg_bench.csv", "w");
    AcquisitionItem items[1000];
    AcquisitionResult greedy, divide;
    size_t s, k;
    int seed;

    static const char *border =
        "+----------------+-------+-----------+-----------+-----------+----------+----------+--------------+--------------+";
    puts("\nDIVIDE-AND-CONQUER VS GREEDY");
    puts("Budget = one third of total price; average of 5 seeds (except counterexample).");
    puts(border);
    printf("| %-14s | %5s | %9s | %9s | %9s | %8s | %8s | %12s | %12s |\n",
           "Case", "Items", "Budget", "Greedy", "D&C", "Avg gap%", "Max gap%", "Greedy(s)", "D&C(s)");
    puts(border);
    if (csv != NULL) {
        fprintf(csv, "case,items,avg_budget,avg_greedy_value,avg_dc_value,avg_gap_percent,max_gap_percent,avg_runtime_greedy,avg_runtime_dc\n");
    }

    /* The hand-made counterexample: greedy is provably not optimal. */
    {
        AcquisitionItem trap[] = {{10, 60}, {20, 100}, {30, 120}};

        greedy = greedy_acquisition(trap, 3, 50);
        divide = dc_acquisition(trap, 3, 50);
        double gt = dcg_time(greedy_acquisition, trap, 3, 50);
        double dt = dcg_time(dc_acquisition, trap, 3, 50);
        printf("| %-14s | %5d | %9d | %9d | %9d | %8.1f | %8.1f | %12.9f | %12.9f |\n",
               "counterexample", 3, 50, greedy.value, divide.value,
               100.0 * (divide.value - greedy.value) / divide.value,
               100.0 * (divide.value - greedy.value) / divide.value,
               gt, dt);
        if (csv != NULL) {
            fprintf(csv, "counterexample,3,50,%d,%d,%.4f,%.4f,%.9f,%.9f\n",
                    greedy.value, divide.value,
                    100.0 * (divide.value - greedy.value) / divide.value,
                    100.0 * (divide.value - greedy.value) / divide.value,
                    gt, dt);
        }
    }

    for (k = 0; k < 2; ++k) {
        for (s = 0; s < sizeof(sizes) / sizeof(sizes[0]); ++s) {
            double gv = 0, dv = 0, gap_sum = 0, gap_max = 0, gt = 0, dt = 0;
            int budget = 0;
            double budget_sum = 0;

            for (seed = 1; seed <= SEEDS; ++seed) {
                double gap;

                dcg_make_items(items, sizes[s], (int)k,
                               (unsigned int)(seed * 7919), &budget);
                budget_sum += budget;
                greedy = greedy_acquisition(items, sizes[s], budget);
                divide = dc_acquisition(items, sizes[s], budget);
                if (greedy.value > divide.value) {
                    fprintf(stderr, "ERROR: greedy beat the optimal DP\n");
                }
                gap = divide.value > 0
                    ? 100.0 * (divide.value - greedy.value) / divide.value : 0.0;
                gv += greedy.value;
                dv += divide.value;
                gap_sum += gap;
                if (gap > gap_max) {
                    gap_max = gap;
                }
                gt += dcg_time(greedy_acquisition, items, sizes[s], budget);
                dt += dcg_time(dc_acquisition, items, sizes[s], budget);
            }
            printf("| %-14s | %5zu | %9.1f | %9.1f | %9.1f | %8.3f | %8.3f | %12.9f | %12.9f |\n",
                   kind_names[k], sizes[s], budget_sum / SEEDS, gv / SEEDS, dv / SEEDS,
                   gap_sum / SEEDS, gap_max, gt / SEEDS, dt / SEEDS);
            if (csv != NULL) {
                fprintf(csv, "%s,%zu,%.2f,%.2f,%.2f,%.4f,%.4f,%.9f,%.9f\n",
                        kind_names[k], sizes[s], budget_sum / SEEDS, gv / SEEDS,
                        dv / SEEDS, gap_sum / SEEDS, gap_max,
                        gt / SEEDS, dt / SEEDS);
            }
        }
    }
    puts(border);
    if (csv != NULL) {
        fclose(csv);
    }
}

int main(void)
{
    benchmark_sorting();
    benchmark_hashing();
    benchmark_search_break_even();
    benchmark_dcg();
    puts("\nCSV output: sorting_bench.csv, hash_bench.csv, search_break_even.csv, dcg_bench.csv");
    return 0;
}