#include "bench.h"
#include "dcg.h"
#include "engine.h"
#include "hash.h"
#include "sort.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <errno.h>
#include <sys/stat.h>
#ifdef _WIN32
#include <direct.h>
#endif

/* Both the menu and make bench use the same project-root output directory. */
static bool ensure_results_directory(void)
{
#ifdef _WIN32
    int status = _mkdir("results");
#else
    int status = mkdir("results", 0777);
#endif
    return status == 0 || errno == EEXIST;
}

static FILE *open_result(const char *filename)
{
    char path[256];
    int n = snprintf(path, sizeof(path), "results/%s", filename);
    if (n < 0 || (size_t)n >= sizeof(path)) return NULL;
    FILE *file = fopen(path, "w");
    if (file == NULL) fprintf(stderr, "Could not create %s\n", path);
    return file;
}

static bool close_result(FILE *file)
{
    bool ok = !ferror(file);
    if (fclose(file) != 0) ok = false;
    if (!ok) fprintf(stderr, "Could not finish writing benchmark CSV.\n");
    return ok;
}

/* The CSVs retain seconds as their canonical timing unit. */
static void format_ms_us(char value[32], double seconds)
{
    int written = snprintf(value, 32, "%.6f / %.3f",
                           seconds * 1000.0, seconds * 1e6);
    if (written > 24)
        snprintf(value, 32, "%.5g / %.5g", seconds * 1000.0, seconds * 1e6);
}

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

    /* The same unique records appear in every pattern; only their order
       changes. This also makes all exported datasets loadable in the menu. */
    for (i = 0; i < length; ++i) {
        array[i] = make_benchmark_book(i, &state);
    }
    if (pattern == 2) {
        for (i = 0; i < length / 2; ++i) {
            Book tmp = array[i];
            array[i] = array[length - 1 - i];
            array[length - 1 - i] = tmp;
        }
    } else if (pattern == 3) {
        /* Seeded Fisher-Yates shuffle. */
        for (i = length; i > 1; --i) {
            size_t j = (size_t)state_next(&state) % i;
            Book tmp = array[i - 1];
            array[i - 1] = array[j];
            array[j] = tmp;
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

/* Synthetic book fields have no commas, quotes or embedded newlines.
   Write the actual array before the timers, not a separately generated sample. */
static bool save_sort_dataset(const Book *array, size_t length, int pattern)
{
    char filename[100];
    snprintf(filename, sizeof(filename), "dataset_sort_%s_%zu.csv",
             pattern_name(pattern), length);
    FILE *file = open_result(filename);
    if (!file) return false;
    fprintf(file, "book_id,isbn,title,author,category,year,price,copies_available\n");
    for (size_t i = 0; i < length; ++i) {
        const Book *b = &array[i];
        fprintf(file, "%d,%s,%s,%s,%s,%d,%.2f,%d\n", b->book_id, b->isbn,
                b->title, b->author, b->category, b->year, b->price,
                b->copies_available);
    }
    return close_result(file);
}

static bool benchmark_sorting(void)
{
    FILE *csv = open_result("sorting_bench.csv");
    static const SortAlgorithm algorithms[] = {
        SORT_INSERTION, SORT_MERGE_RECURSIVE, SORT_MERGE_ITERATIVE,
        SORT_HEAP, SORT_QUICK
    };
    size_t si, ai, pi;

    static const char *border =
        "+----------+-----------------+--------+--------------------------+--------------+--------------+--------------+";
    puts("\nSORTING BENCHMARK | Average CPU time per sort (3 runs)");
    puts("CPU time: milliseconds / microseconds (1 ms = 1000 us).");
    if (csv == NULL) {
        return false;
    }
    fprintf(csv, "pattern,algorithm,size,cpu_seconds,comparisons,moves,swaps\n");

    for (pi = 1; pi <= 3; ++pi) {
        printf("\nInput pattern: %s\n", pattern_name((int)pi));
        puts(border);
        printf("| %-8s | %-15s | %6s | %24s | %12s | %12s | %12s |\n",
               "Pattern", "Algorithm", "Books", "CPU (ms / us)", "Comparisons", "Moves", "Swaps");
        puts(border);
        for (ai = 0; ai < sizeof(algorithms) / sizeof(algorithms[0]); ++ai) {
            for (si = 0; si < SORT_SIZES_COUNT; ++si) {
                double seconds = 0.0;
                unsigned long long comparisons = 0;
                unsigned long long moves = 0;
                unsigned long long swaps = 0;
                size_t repeat;

                for (repeat = 0; repeat < SORT_REPEATS; ++repeat) {
                    Book *array = (Book *)malloc(sort_sizes[si] * sizeof(*array));
                    CmpCtx ctx;

                    if (array == NULL) {
                        fprintf(stderr, "Out of memory in sorting benchmark\n");
                        fclose(csv);
                        return false;
                    }
                    fill_pattern(array, sort_sizes[si], (int)pi);
                    if (ai == 0 && repeat == 0 &&
                        !save_sort_dataset(array, sort_sizes[si], (int)pi)) {
                        free(array);
                        fclose(csv);
                        return false;
                    }
                    if (!sort_books(array, sort_sizes[si], BOOK_FIELD_ID,
                                    algorithms[ai], &ctx)) {
                        free(array);
                        fclose(csv);
                        return false;
                    }
                    seconds += ctx.elapsed_seconds;
                    comparisons += ctx.comparisons;
                    moves += ctx.swaps_or_moves;
                    swaps += ctx.swaps;
                    free(array);
                }

                seconds /= (double)SORT_REPEATS;
                comparisons /= SORT_REPEATS;
                moves /= SORT_REPEATS;
                swaps /= SORT_REPEATS;
                char duration[32];
                format_ms_us(duration, seconds);
                printf("| %-8s | %-15s | %6zu | %24s | %12llu | %12llu | %12llu |\n",
                       pattern_name((int)pi), algorithm_name(algorithms[ai]),
                       sort_sizes[si], duration,
                       (unsigned long long)comparisons,
                       (unsigned long long)moves,
                       (unsigned long long)swaps);
                fprintf(csv, "%s,%s,%zu,%.9f,%llu,%llu,%llu\n",
                        pattern_name((int)pi), algorithm_name(algorithms[ai]),
                        sort_sizes[si], seconds,
                        (unsigned long long)comparisons,
                        (unsigned long long)moves,
                        (unsigned long long)swaps);
            }
            puts(border);
        }
    }
    return close_result(csv);
}

static bool benchmark_hashing(void)
{
    static const double load_factors[] = {0.25, 0.50, 0.75, 0.90};
    FILE *csv = open_result("hash_bench.csv");
    size_t lf;
    FILE *dataset = open_result("dataset_hash_operations.csv");

    static const char *border =
        "+--------+--------+----------+----------+----------+----------+";
    puts("\nHASH BENCHMARK | Average probes per operation");
    puts("Fixed prime table, no resize");
    puts(border);
    printf("| %6s | %6s | %8s | %8s | %8s | %8s |\n",
           "Target", "Actual", "Insert", "Hit", "Miss", "Delete");
    puts(border);
    if (!csv || !dataset) {
        if (csv) fclose(csv);
        if (dataset) fclose(dataset);
        return false;
    }
    fprintf(dataset, "target_load,capacity,operation,key,expected_position,expected_success\n");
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

        if (table == NULL) goto failed;
        for (i = 0; i < count; ++i) {
            char isbn[20];
            snprintf(isbn, sizeof(isbn), "K%d", (int)i);
            fprintf(dataset, "%.2f,%zu,insert,%s,%zu,1\n", load_factors[lf], capacity, isbn, i);
            if (!hash_insert(table, isbn, i)) goto failed;
        }
        actual = (double)hash_size(table) / hash_capacity(table);
        insert = hash_get_stats(table);
        hash_reset_stats(table);
        for (i = 0; i < count; ++i) {
            char isbn[20];
            size_t position;
            snprintf(isbn, sizeof(isbn), "K%d", (int)i);
            fprintf(dataset, "%.2f,%zu,find_hit,%s,%zu,1\n", load_factors[lf], capacity, isbn, i);
            if (!hash_find(table, isbn, &position) || position != i) goto failed;
        }
        hit = hash_get_stats(table);
        hash_reset_stats(table);
        for (i = 0; i < count; ++i) {
            char isbn[20];
            snprintf(isbn, sizeof(isbn), "M%d", (int)i);
            fprintf(dataset, "%.2f,%zu,find_miss,%s,,0\n", load_factors[lf], capacity, isbn);
            if (hash_find(table, isbn, NULL)) goto failed;
        }
        miss = hash_get_stats(table);
        hash_reset_stats(table);
        for (i = 0; i < count / 2; ++i) {
            char isbn[20];
            snprintf(isbn, sizeof(isbn), "K%d", (int)i);
            fprintf(dataset, "%.2f,%zu,delete,%s,%zu,1\n", load_factors[lf], capacity, isbn, i);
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
        fclose(dataset);
        fprintf(stderr, "Hash benchmark correctness check failed\n");
        return false;
    }
    puts(border);
    bool ok = close_result(csv);
    return close_result(dataset) && ok;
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
static bool benchmark_search_break_even(void)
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
        return false;
    }
    if (!catalog_generate_random(catalog, length, 2026u)) {
        catalog_destroy(catalog);
        return false;
    }
    memset(&key, 0, sizeof(key));

    /* Sort cost. Ordering by price first scrambles the IDs (untimed), so
       every timed run sorts unsorted data. Includes the hash rebuild,
       because catalog_sort() always does it. */
    for (run = 0; run < SORT_RUNS; ++run) {
        bool ok;
        if (!catalog_sort(catalog, BOOK_FIELD_PRICE, SORT_MERGE_RECURSIVE, &ctx)) {
            catalog_destroy(catalog);
            return false;
        }
        if (run == 0 && !catalog_save_csv(catalog, "results/dataset_search_5000.csv")) {
            fprintf(stderr, "Could not save search dataset.\n");
            catalog_destroy(catalog);
            return false;
        }
        start = clock();
        ok = catalog_sort(catalog, BOOK_FIELD_ID, SORT_QUICK, &ctx);
        sort_ticks += clock() - start;
        if (!ok) {
            catalog_destroy(catalog);
            return false;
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
        return false;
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
        return false;
    }

    printf("catalog size:            %zu books\n", length);
    printf("one sort (avg of %d):    %.6f ms / %.3f us\n", SORT_RUNS, sort_cost * 1000.0, sort_cost * 1e6);
    printf("one linear search (avg): %.6f ms / %.3f us\n", linear_cost * 1000.0, linear_cost * 1e6);
    printf("one binary search (avg): %.6f ms / %.3f us\n", binary_cost * 1000.0, binary_cost * 1e6);
    if (linear_cost > binary_cost) {
        printf("break-even: sorting pays off after about %.0f queries\n",
               sort_cost / (linear_cost - binary_cost));
    } else {
        puts("break-even: none, binary search was not faster per query");
    }

    /* Save the measured component costs as well as the derived query totals.
       Option 15 reads these exact costs, not rounded terminal estimates. */
    FILE *metrics = open_result("search_metrics.csv");
    if (!metrics) {
        catalog_destroy(catalog);
        return false;
    }
    fprintf(metrics, "books,sort_repeats,linear_queries,binary_queries,sort_seconds,linear_seconds_per_query,binary_seconds_per_query\n");
    fprintf(metrics, "%zu,%d,%d,%d,%.12f,%.12f,%.12f\n",
            length, SORT_RUNS, LINEAR_QUERIES, BINARY_QUERIES,
            sort_cost, linear_cost, binary_cost);
    if (!close_result(metrics)) {
        catalog_destroy(catalog);
        return false;
    }

    csv = open_result("search_break_even.csv");
    if (csv == NULL) {
        catalog_destroy(catalog);
        return false;
    } else {
        fprintf(csv, "queries,linear_cpu_seconds,sort_plus_binary_cpu_seconds,recommended_strategy\n");
    }

    benchmark.field = BOOK_FIELD_ID;
    benchmark.catalog_size = catalog_size(catalog);
    benchmark.linear_cost_per_query = linear_cost;
    benchmark.binary_cost_per_query = binary_cost;
    benchmark.sort_cost = sort_cost;

    /* The catalog is unsorted by ID here, so the decision includes sort_cost. */
    const char *border = "+----------+--------------------------+--------------------------+-----------------------+";
    puts("\nSEARCH STRATEGY COMPARISON | Estimated total CPU time (ms / us)");
    puts(border);
    printf("| %8s | %24s | %24s | %-21s |\n",
           "Queries", "Linear (ms / us)", "Sort+binary (ms / us)", "Recommended");
    puts(border);
    for (q = 1; q <= 4096; q *= 2) {
        bool needs_sort = false;
        SearchStrategy strategy = catalog_decide_search(
            catalog, BOOK_FIELD_ID, q, &benchmark, true, &needs_sort);
        const char *name = strategy == SEARCH_LINEAR
                         ? "linear" : "binary_iterative+sort";
        double linear_total = linear_cost * (double)q;
        double binary_total = sort_cost + binary_cost * (double)q;

        char linear_duration[32], binary_duration[32];
        format_ms_us(linear_duration, linear_total);
        format_ms_us(binary_duration, binary_total);
        printf("| %8zu | %24s | %24s | %-21s |\n",
               q, linear_duration, binary_duration, name);
        if (csv != NULL) {
            fprintf(csv, "%zu,%.9f,%.9f,%s\n", q, linear_total, binary_total, name);
        }
    }

    puts(border);
    catalog_destroy(catalog);
    return close_result(csv);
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

static bool benchmark_dcg(void)
{
    enum { SEEDS = 5 };
    static const size_t sizes[] = {10, 100, 1000};
    static const char *kind_names[] = {"random", "correlated"};
    FILE *csv = open_result("dcg_bench.csv");
    FILE *dataset = open_result("dataset_acquisition_items.csv");
    AcquisitionItem items[1000];
    AcquisitionResult greedy, divide;
    size_t s, k;
    int seed, counter_greedy = 0, counter_optimal = 0;
    double trial_gaps[2][sizeof(sizes) / sizeof(sizes[0])][SEEDS] = {{{0}}};

    static const char *border =
        "+----------------+-------+-----------+-----------+-----------+----------+----------+--------------------------+--------------------------+";
    puts("\nDIVIDE-AND-CONQUER VS GREEDY");
    puts("Budget = one third of total price; average of 5 seeds (except counterexample).");
    puts("Average CPU time per acquisition: milliseconds / microseconds.");
    puts(border);
    printf("| %-14s | %5s | %9s | %9s | %9s | %8s | %8s | %24s | %24s |\n",
           "Case", "Items", "Budget", "Greedy", "D&C", "Avg gap%", "Max gap%", "Greedy (ms / us)", "D&C (ms / us)");
    puts(border);
    if (!csv || !dataset) {
        if (csv) fclose(csv);
        if (dataset) fclose(dataset);
        return false;
    }
    fprintf(dataset, "case,items,seed,budget,item_number,price,demand\n");
    {
        fprintf(csv, "case,items,avg_budget,avg_greedy_value,avg_dc_value,avg_gap_percent,max_gap_percent,avg_runtime_greedy,avg_runtime_dc\n");
    }

    /* The hand-made counterexample: greedy is provably not optimal. */
    {
        AcquisitionItem trap[] = {{10, 60}, {20, 100}, {30, 120}};

        for (size_t i = 0; i < 3; ++i) {
            fprintf(dataset, "counterexample,3,,50,%zu,%d,%d\n",
                    i + 1, trap[i].price, trap[i].demand);
        }
        greedy = greedy_acquisition(trap, 3, 50);
        divide = dc_acquisition(trap, 3, 50);
        counter_greedy = greedy.value;
        counter_optimal = divide.value;
        double gt = dcg_time(greedy_acquisition, trap, 3, 50);
        double dt = dcg_time(dc_acquisition, trap, 3, 50);
        char greedy_duration[32], dc_duration[32];
        format_ms_us(greedy_duration, gt);
        format_ms_us(dc_duration, dt);
        printf("| %-14s | %5d | %9d | %9d | %9d | %8.1f | %8.1f | %24s | %24s |\n",
               "counterexample", 3, 50, greedy.value, divide.value,
               100.0 * (divide.value - greedy.value) / divide.value,
               100.0 * (divide.value - greedy.value) / divide.value,
               greedy_duration, dc_duration);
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
                for (size_t i = 0; i < sizes[s]; ++i) {
                    fprintf(dataset, "%s,%zu,%u,%d,%zu,%d,%d\n",
                            kind_names[k], sizes[s], (unsigned int)(seed * 7919),
                            budget, i + 1, items[i].price, items[i].demand);
                }
                budget_sum += budget;
                greedy = greedy_acquisition(items, sizes[s], budget);
                divide = dc_acquisition(items, sizes[s], budget);
                if (greedy.value > divide.value) {
                    fprintf(stderr, "ERROR: greedy beat the optimal DP\n");
                    fclose(csv);
                    fclose(dataset);
                    return false;
                }
                gap = divide.value > 0
                    ? 100.0 * (divide.value - greedy.value) / divide.value : 0.0;
                gv += greedy.value;
                dv += divide.value;
                trial_gaps[k][s][seed - 1] = gap;
                gap_sum += gap;
                if (gap > gap_max) {
                    gap_max = gap;
                }
                gt += dcg_time(greedy_acquisition, items, sizes[s], budget);
                dt += dcg_time(dc_acquisition, items, sizes[s], budget);
            }
            char greedy_duration[32], dc_duration[32];
            format_ms_us(greedy_duration, gt / SEEDS);
            format_ms_us(dc_duration, dt / SEEDS);
            printf("| %-14s | %5zu | %9.1f | %9.1f | %9.1f | %8.3f | %8.3f | %24s | %24s |\n",
                   kind_names[k], sizes[s], budget_sum / SEEDS, gv / SEEDS, dv / SEEDS,
                   gap_sum / SEEDS, gap_max, greedy_duration, dc_duration);
            if (csv != NULL) {
                fprintf(csv, "%s,%zu,%.2f,%.2f,%.2f,%.4f,%.4f,%.9f,%.9f\n",
                        kind_names[k], sizes[s], budget_sum / SEEDS, gv / SEEDS,
                        dv / SEEDS, gap_sum / SEEDS, gap_max,
                        gt / SEEDS, dt / SEEDS);
            }
        }
    }
    puts(border);

    /* Explain the exact average-gap measurements, using the same captured
       per-trial gaps. Printing is outside the timed acquisition calls. */
    puts("\nDCG FORMULAS AND TRIAL GAP CALCULATIONS");
    puts("Budget (generated) = max(1, floor(total price / 3)).");
    puts("Greedy ranks demand / price. D&C maximizes demand within the budget.");
    puts("Gap (%) = (D&C demand - greedy demand) / D&C demand * 100.");
    if (counter_optimal > 0) {
        printf("Counterexample: (%d - %d) / %d * 100 = %.4f%%.\n",
               counter_optimal, counter_greedy, counter_optimal,
               100.0 * (counter_optimal - counter_greedy) / counter_optimal);
    }
    puts("Avg gap (%) = (gap 1 + gap 2 + gap 3 + gap 4 + gap 5) / 5.");
    puts("Displayed trial values are rounded; averages use full precision.");
    static const char *trial_border =
        "+------------+-------+----------+----------+----------+----------+----------+----------+";
    puts(trial_border);
    printf("| %-10s | %5s | %8s | %8s | %8s | %8s | %8s | %8s |\n",
           "Case", "Items", "Gap 1%", "Gap 2%", "Gap 3%", "Gap 4%", "Gap 5%", "Average");
    puts(trial_border);
    for (k = 0; k < 2; ++k) {
        for (s = 0; s < sizeof(sizes) / sizeof(sizes[0]); ++s) {
            double sum = 0.0;
            printf("| %-10s | %5zu ", kind_names[k], sizes[s]);
            for (seed = 0; seed < SEEDS; ++seed) {
                sum += trial_gaps[k][s][seed];
                printf("| %8.4f ", trial_gaps[k][s][seed]);
            }
            printf("| %8.4f |\n", sum / SEEDS);
        }
    }
    puts(trial_border);
    bool ok = close_result(csv);
    return close_result(dataset) && ok;
}

bool benchmark_run_all(void)
{
    if (!ensure_results_directory()) {
        fprintf(stderr, "Could not create results directory.\n");
        return false;
    }
    puts("\nRunning benchmarks. This may take several seconds.");
    clock_t start = clock();
    if (!benchmark_sorting() || !benchmark_hashing() ||
        !benchmark_search_break_even() || !benchmark_dcg()) {
        fprintf(stderr, "Benchmark did not finish. Some CSV files may be incomplete.\n");
        return false;
    }
    clock_t finish = clock();
    puts("\nBenchmark complete! Open results/ in VS Code.");
    if (start != (clock_t)-1 && finish != (clock_t)-1 && finish >= start) {
        double elapsed = (double)(finish - start) / CLOCKS_PER_SEC;
        puts("+---------------------------+------------------------+");
        printf("| %-25s | %22.6f |\n", "Total benchmark CPU (s)", elapsed);
        printf("| %-25s | %22.3f |\n", "Total benchmark CPU (ms)", elapsed * 1000.0);
        printf("| %-25s | %22.3f |\n", "Total benchmark CPU (us)", elapsed * 1e6);
        puts("+---------------------------+------------------------+");
        puts("Total CPU includes dataset generation/export and benchmark overhead.");
        puts("Per-algorithm timings above exclude CSV output.");
    } else {
        puts("Total benchmark CPU time unavailable.");
    }
    puts("Measurements: sorting_bench.csv, hash_bench.csv, search_break_even.csv,");
    puts("              search_metrics.csv, dcg_bench.csv");
    puts("Use main menu option 15 to review the presentation evidence.");
    puts("Inputs: dataset_sort_<pattern>_<size>.csv (12 files), dataset_search_5000.csv,");
    puts("        dataset_hash_operations.csv, dataset_acquisition_items.csv");
    return true;
}

/* Read-only evidence: never write over measurements or substitute old slides
   for an experimental result. Each reader expects the generated CSV format. */
static FILE *read_evidence(const char *name)
{
    char path[256], header[512];
    snprintf(path, sizeof(path), "results/%s", name);
    FILE *file = fopen(path, "r");
    if (file && fgets(header, sizeof(header), file)) return file;
    if (file) fclose(file);
    printf("Missing or empty %s. Run option 13 (or make bench).\n", path);
    return NULL;
}

static void evidence_incomplete(void)
{
    puts("CSV is incomplete or in an older format. Run option 13 again.");
}

static void evidence_search(void)
{
    FILE *file = read_evidence("search_metrics.csv");
    size_t n, sorts, linear_queries, binary_queries;
    double s, l, b;
    if (!file) return;
    int fields = fscanf(file, "%zu,%zu,%zu,%zu,%lf,%lf,%lf",
                        &n, &sorts, &linear_queries, &binary_queries, &s, &l, &b);
    fclose(file);
    if (fields != 7 || n != 5000 || !sorts || !linear_queries || !binary_queries ||
        s < 0 || l < 0 || b < 0) {
        evidence_incomplete();
        return;
    }
    puts("\nSLIDES 2, 6 AND 8 | SEARCH BREAK-EVEN");
    printf("%zu books; %zu sorts, %zu linear queries, %zu binary queries.\n",
           n, sorts, linear_queries, binary_queries);
    const char *border = "+--------------------------+----------------+----------------+";
    puts(border);
    printf("| %-24s | %14s | %14s |\n", "Measured component", "Milliseconds", "Microseconds");
    puts(border);
    printf("| %-24s | %14.6f | %14.3f |\n", "One sort (S)", s * 1000.0, s * 1e6);
    printf("| %-24s | %14.6f | %14.3f |\n", "One linear search (L)", l * 1000.0, l * 1e6);
    printf("| %-24s | %14.6f | %14.3f |\n", "One binary search (B)", b * 1000.0, b * 1e6);
    puts(border);
    puts("Linear total = Q * L; sort + binary total = S + Q * B.");
    if (l > b) {
        double threshold = s / (l - b);
        printf("Q > S / (L - B) = %.3f / (%.3f - %.3f) = %.2f queries.\n",
               s * 1e6, l * 1e6, b * 1e6, threshold);
        if (b > 0) printf("Per-query speedup = L / B = %.2fx.\n", l / b);
    } else {
        puts("No break-even: measured binary cost is not lower than linear cost.");
    }
    puts("Totals below are estimated from measured component costs.");
    border = "+----------+--------------------------+--------------------------+------------------+";
    puts(border);
    printf("| %8s | %24s | %24s | %-16s |\n",
           "Queries", "Linear (ms / us)", "Sort+bin (ms / us)", "Cheaper");
    puts(border);
    const size_t queries[] = {1, 64, 256, 512, 4096};
    for (size_t i = 0; i < sizeof(queries) / sizeof(queries[0]); ++i) {
        double lt = queries[i] * l, bt = s + queries[i] * b;
        char linear_duration[32], binary_duration[32];
        format_ms_us(linear_duration, lt);
        format_ms_us(binary_duration, bt);
        printf("| %8zu | %24s | %24s | %-16s |\n",
               queries[i], linear_duration, binary_duration, lt <= bt ? "Linear" : "Sort + binary");
    }
    puts(border);
}

static void evidence_sorting(void)
{
    FILE *file = read_evidence("sorting_bench.csv");
    char line[512], pattern[20], algorithm[32];
    size_t n, rows = 0;
    double seconds, fastest = -1.0;
    char fastest_name[32] = "";
    unsigned long long comparisons, moves, swaps;
    unsigned long long sorted = 0, random1000 = 0, random5000 = 0, merge = 0;
    if (!file) return;
    puts("\nSLIDES 3, 6 AND 7 | SORTING 5,000 BOOKS");
    puts("Four sorting families, five implementations; averages of three runs.");
    const char *border =
        "+----------+-----------------+--------------------------+-------------+-------------+-------------+";
    puts(border);
    printf("| %-8s | %-15s | %24s | %11s | %11s | %11s |\n",
           "Pattern", "Algorithm", "CPU (ms / us)", "Comparisons", "Moves", "Swaps");
    puts(border);
    while (fgets(line, sizeof(line), file)) {
        if (sscanf(line, "%19[^,],%31[^,],%zu,%lf,%llu,%llu,%llu",
                   pattern, algorithm, &n, &seconds, &comparisons, &moves, &swaps) != 7) {
            fclose(file); puts(border); evidence_incomplete(); return;
        }
        if (!strcmp(pattern, "random") && !strcmp(algorithm, "insertion") && n == 1000)
            random1000 = comparisons;
        if (n != 5000) continue;
        char duration[32];
        format_ms_us(duration, seconds);
        printf("| %-8s | %-15s | %24s | %11llu | %11llu | %11llu |\n",
               pattern, algorithm, duration, comparisons, moves, swaps);
        ++rows;
        if (!strcmp(pattern, "sorted") && !strcmp(algorithm, "insertion"))
            sorted = comparisons;
        if (!strcmp(pattern, "random")) {
            if (!strcmp(algorithm, "insertion")) random5000 = comparisons;
            if (!strcmp(algorithm, "merge_recursive")) merge = comparisons;
            if (fastest < 0 || seconds < fastest) {
                fastest = seconds;
                snprintf(fastest_name, sizeof(fastest_name), "%s", algorithm);
            }
        }
    }
    fclose(file);
    puts(border);
    if (rows != 15 || !sorted || !random1000 || !random5000 || !merge) {
        evidence_incomplete(); return;
    }
    printf("Sorted insertion: n - 1 = 4999; measured = %llu.\n", sorted);
    printf("Random insertion: %llu -> %llu comparisons (1000 -> 5000 books).\n",
           random1000, random5000);
    printf("Work grew %.2fx; a 5x input predicts about 5^2 = 25x quadratic work.\n",
           (double)random5000 / random1000);
    printf("Recursive merge: %llu comparisons versus n * log2(n) ~ 61439.\n", merge);
    printf("Fastest random case in this run: %s (%.6f ms / %.3f us).\n",
           fastest_name, fastest * 1000.0, fastest * 1e6);
    puts("Insertion: nearly sorted; merge/heap: O(n log n) worst case.");
    puts("Quick: O(n log n) average, O(n^2) worst case.");
    puts("Recursive merge uses stack frames; iterative merge avoids recursion.");
}

void benchmark_show_hash_explanation(void)
{
    FILE *file = read_evidence("hash_bench.csv");
    const size_t capacity = 1009;
    char line[512];
    double target, actual, insert_avg, hit_avg, miss_avg, delete_avg;
    size_t inserts, tombstones, rows = 0;
    unsigned long long insert, collisions, hit, miss, deletion;
    size_t count75 = 0, count90 = 0;
    unsigned long long miss75 = 0, miss90 = 0;
    double avg25 = 0.0;
    puts("\nSLIDE 4 | WHY USE A 0.75 HASH LOAD FACTOR?");
    puts("Load factor (alpha) = occupied slots / total capacity.");
    puts("Linear probing checks the next slot after a collision.");
    puts("At 0.75, about one slot out of four is empty before deletions.");
    puts("More empty slots generally mean shorter probe chains, especially for misses.");
    puts("The normal hash table grows before an insertion would exceed 75% live load.");
    puts("This is a practical space/speed trade-off, not a mathematical optimum.");
    puts("The benchmark disables resizing to compare all four target load levels.");
    if (!file) return;

    const char *border =
        "+--------+----------+--------+--------+----------+----------+----------+------------+";
    puts(border);
    printf("| %6s | %8s | %6s | %6s | %8s | %8s | %8s | %10s |\n",
           "Target", "Actual", "Used", "Empty", "Hit avg", "Miss avg", "Tombs", "Collisions");
    puts(border);
    while (fgets(line, sizeof(line), file)) {
        if (sscanf(line, "%lf,%lf,%zu,%llu,%llu,%llu,%llu,%llu,%zu,%lf,%lf,%lf,%lf",
                   &target, &actual, &inserts, &insert, &collisions, &hit, &miss,
                   &deletion, &tombstones, &insert_avg, &hit_avg, &miss_avg, &delete_avg) != 13
            || !inserts || inserts > capacity) {
            fclose(file); puts(border); evidence_incomplete(); return;
        }
        printf("| %6.2f | %8.6f | %6zu | %6zu | %8.2f | %8.2f | %8zu | %10llu |\n",
               target, actual, inserts, capacity - inserts, hit_avg, miss_avg, tombstones, collisions);
        ++rows;
        if (target == 0.25) avg25 = (double)miss / inserts;
        if (target == 0.75) { count75 = inserts; miss75 = miss; }
        if (target == 0.90) { count90 = inserts; miss90 = miss; }
    }
    fclose(file);
    puts(border);
    if (rows != 4 || !count75 || !count90 || !miss75 || avg25 <= 0) {
        evidence_incomplete(); return;
    }
    double avg75 = (double)miss75 / count75;
    double avg90 = (double)miss90 / count90;
    printf("Fixed capacity: %zu slots (before deletion).\n", capacity);
    printf("At target 0.75: %zu / %zu = %.6f; %zu empty slots.\n",
           count75, capacity, (double)count75 / capacity, capacity - count75);
    puts("Average unsuccessful probes = total unsuccessful probes / misses.");
    printf("0.75: %llu / %zu = %.2f probes per miss.\n", miss75, count75, avg75);
    printf("0.90: %llu / %zu = %.2f probes per miss.\n", miss90, count90, avg90);
    printf("0.90 needs %.2fx as many miss probes as 0.75, and %.2fx as many as 0.25.\n",
           avg90 / avg75, avg90 / avg25);
    puts("Tombstones mark deleted keys; searches must keep probing through them.");
    puts("Hit/miss averages were measured BEFORE deletion; tombstones are counted AFTER.");
    puts("Expected O(1) hashing assumes a good key distribution and controlled load.");
    puts("Worst case is O(n) when collisions produce long probe chains.");
}

static void evidence_dcg(void)
{
    FILE *file = read_evidence("dcg_bench.csv");
    char line[512], name[24];
    size_t items, rows = 0;
    double budget, greedy, exact, gap, max_gap, greedy_s, exact_s;
    if (!file) return;
    puts("\nSLIDE 5 | DIVIDE-AND-CONQUER VS GREEDY");
    const char *border =
        "+----------------+-------+------------+------------+------------+----------+--------------------------+--------------------------+";
    puts(border);
    printf("| %-14s | %5s | %10s | %10s | %10s | %8s | %24s | %24s |\n",
           "Case", "Books", "Avg budget", "Greedy", "Optimal", "Avg gap%", "Greedy (ms / us)", "D&C (ms / us)");
    puts(border);
    while (fgets(line, sizeof(line), file)) {
        if (sscanf(line, "%23[^,],%zu,%lf,%lf,%lf,%lf,%lf,%lf,%lf",
                   name, &items, &budget, &greedy, &exact, &gap, &max_gap,
                   &greedy_s, &exact_s) != 9) {
            fclose(file); puts(border); evidence_incomplete(); return;
        }
        char greedy_duration[32], dc_duration[32];
        format_ms_us(greedy_duration, greedy_s);
        format_ms_us(dc_duration, exact_s);
        printf("| %-14s | %5zu | %10.2f | %10.2f | %10.2f | %8.4f | %24s | %24s |\n",
               name, items, budget, greedy, exact, gap, greedy_duration, dc_duration);
        ++rows;
    }
    fclose(file);
    puts(border);
    if (rows != 7) { evidence_incomplete(); return; }
    puts("Gap = (optimal demand - greedy demand) / optimal demand * 100.");
    puts("Generated cases: each gap is calculated per trial, then averaged over five trials.");
    puts("The 3-book counterexample is one trial, not an average of five.");
    puts("Use option 11 to show selected books, formulas, custom budgets and the 0/1 DP table.");
}

void benchmark_show_defense_evidence(void)
{
    puts("\n+---------------------------------------------------------+");
    puts("| PRESENTATION EVIDENCE: CURRENT SAVED BENCHMARK RESULTS  |");
    puts("+---------------------------------------------------------+");
    puts("Results are read from CSVs produced by option 13 or make bench.");
    puts("Rerun all benchmarks before your defense; CPU timings vary by run.");
    evidence_search();
    evidence_sorting();
    benchmark_show_hash_explanation();
    evidence_dcg();
    puts("\nSLIDES 1, 7 AND 8 | VALIDATION AND INFORMATION HIDING");
    puts("Use 'make test' in the terminal for the six real test-suite outcomes.");
    puts("Catalog internals are hidden in engine.c; engine.h exposes the public API.");
    puts("Loading a file resets sorted state and rebuilds the ISBN hash table.");
    puts("Use option 14 to open the exact measurement files and input datasets.");
}

void benchmark_show_presentation_reference(void)
{
    puts("\n+---------------------------------------------------------+");
    puts("| ORIGINAL SLIDES: HISTORICAL REFERENCE, NOT A NEW RESULT |");
    puts("+---------------------------------------------------------+");
    puts("The following numbers were reported in the supplied presentation.");
    puts("They do not all match the saved CSVs or the revised benchmark inputs.");
    puts("Do not report them as a newly reproduced run; use current evidence instead.");
    puts("\nSlide 1/8: 5,000 books; 6/6 suites reported passing.");
    puts("Slide 2/6/8: sort 3606.425 us, linear 8.820 us, binary 0.136 us;");
    puts("             break-even ~415 searches; ~65x per-query speedup.");
    puts("Slide 3: random insertion 143.148 ms, recursive merge 4.956 ms,");
    puts("         heap 5.359 ms, quick 2.621 ms;");
    puts("         sorted insertion 0.271 ms, reverse insertion 253.081 ms.");
    puts("Slide 4: 1009 slots; reported miss probes 1.86 (0.25), 31.5 (0.90), ~17x;");
    puts("         recommended ceiling 0.75; tombstones 126, 252, 378, 454.");
    puts("Slide 5: budget 50, greedy 160, exact 220, gap 27.3%;");
    puts("         current evidence shows all random/correlated chart gaps.");
    puts("Slide 6: sorted insertion 4999 comparisons; random 248712 -> 6241449;");
    puts("         random recursive merge 55248 comparisons vs ~61439.");
    puts("Slide 7: recursive merge 55248 comparisons, 4.956 ms, 123616 moves;");
    puts("         iterative merge 56864 comparisons, 4.979 ms, 130000 moves.");
    puts("\nUse the current evidence menu, not these old values, to update the slides.");
}
