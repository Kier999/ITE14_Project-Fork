#include "dcg.h"
#include "engine.h"
#include "hash.h"
#include "sort.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

static void print_menu(void)
{
    puts("\nLibrary Book Catalog System");
    puts("1 Generate seeded random catalog");
    puts("2 Load catalog from CSV");
    puts("3 Save catalog to CSV");
    puts("4 List catalog");
    puts("5 Add book");
    puts("6 Remove book by ID");
    puts("7 Sort catalog");
    puts("8 Linear search");
    puts("9 Binary searches");
    puts("10 ISBN hash lookup");
    puts("11 Divide-and-conquer vs greedy");
    puts("12 Runtime search recommendation");
    puts("0 Exit");
}

static void list_catalog(Catalog *catalog)
{
    size_t i;

    printf("Catalog size: %zu\n", catalog_size(catalog));
    for (i = 0; i < catalog_size(catalog); ++i) {
        const Book *book = catalog_get(catalog, i);
        if (book != NULL) {
            printf("%d | %s | %s | %s | %d | %.2f | copies=%d\n",
                   book->book_id, book->isbn, book->title,
                   book->author, book->year, book->price,
                   book->copies_available);
        }
    }
}

static const char *field_name(BookField field)
{
    switch (field) {
        case BOOK_FIELD_ID: return "ID";
        case BOOK_FIELD_ISBN: return "ISBN";
        case BOOK_FIELD_TITLE: return "title";
        case BOOK_FIELD_AUTHOR: return "author";
        case BOOK_FIELD_YEAR: return "year";
        case BOOK_FIELD_PRICE: return "price";
        default: return "none";
    }
}

static int read_int(const char *prompt)
{
    int value;
    printf("%s", prompt);
    if (scanf("%d", &value) != 1) {
        return 0;
    }
    return value;
}

static void add_demo_book(Catalog *catalog)
{
    Book book;
    memset(&book, 0, sizeof(book));
    book.book_id = read_int("Book ID: ");
    printf("ISBN: "); if (scanf("%19s", book.isbn) != 1) book.isbn[0] = '\0';
    printf("Title: "); if (scanf(" %127[^\n]", book.title) != 1) book.title[0] = '\0';
    printf("Author: "); if (scanf(" %127[^\n]", book.author) != 1) book.author[0] = '\0';
    printf("Category: "); if (scanf(" %63[^\n]", book.category) != 1) book.category[0] = '\0';
    book.year = read_int("Year: ");
    printf("Price: ");
    if (scanf("%lf", &book.price) != 1) book.price = -1.0;
    book.copies_available = read_int("Copies: ");

    if (catalog_add(catalog, &book)) {
        puts("Book added.");
    } else {
        puts("Could not add: invalid data or duplicate ID/ISBN.");
    }
}

static void sort_demo(Catalog *catalog)
{
    int field_choice = read_int("Field (1 ID, 2 ISBN, 3 title, 4 author, 5 year, 6 price): ");
    int algorithm_choice = read_int("Algorithm (1 insertion, 2 merge-rec, 3 merge-it, 4 heap, 5 quick): ");
    static const BookField fields[] = {
        BOOK_FIELD_ID, BOOK_FIELD_ISBN, BOOK_FIELD_TITLE,
        BOOK_FIELD_AUTHOR, BOOK_FIELD_YEAR, BOOK_FIELD_PRICE
    };
    static const SortAlgorithm algorithms[] = {
        SORT_INSERTION, SORT_MERGE_RECURSIVE,
        SORT_MERGE_ITERATIVE, SORT_HEAP, SORT_QUICK
    };
    CmpCtx ctx;

    if (field_choice < 1 || field_choice > 6
        || algorithm_choice < 1 || algorithm_choice > 5) {
        puts("Invalid choice.");
        return;
    }
    if (catalog_sort(catalog, fields[field_choice - 1],
                     algorithms[algorithm_choice - 1], &ctx)) {
        printf("Sorted by %s; comparisons=%llu moves=%llu CPU=%.9f sec\n",
               field_name(fields[field_choice - 1]),
               ctx.comparisons, ctx.swaps_or_moves,
               ctx.elapsed_seconds);
    } else {
        puts("Sort failed (invalid choice or allocation failure).");
    }
}

static void linear_search_demo(Catalog *catalog)
{
    int id = read_int("Search ID: ");
    SearchKey key;
    CmpCtx ctx;
    const Book *found;

    key.integer_value = id;
    found = catalog_linear_search(catalog, BOOK_FIELD_ID, key, &ctx);
    if (found != NULL) {
        printf("Found %s (comparisons=%llu)\n", found->title, ctx.comparisons);
    } else {
        printf("Not found (comparisons=%llu)\n", ctx.comparisons);
    }
}

static void binary_search_demo(Catalog *catalog)
{
    int id = read_int("Search ID: ");
    SearchKey key;
    CmpCtx ctx1, ctx2;
    const Book *iterative;
    const Book *recursive;

    if (catalog_sorted_field(catalog) != BOOK_FIELD_ID) {
        puts("Sort by ID first (option 7).");
        return;
    } //k added

    key.integer_value = id;
    iterative = catalog_binary_search_iterative(catalog, BOOK_FIELD_ID, key, &ctx1);
    recursive = catalog_binary_search_recursive(catalog, BOOK_FIELD_ID, key, &ctx2);
    printf("Iterative: %s (comparisons=%llu)\n",
           iterative == NULL ? "not found" : iterative->title, ctx1.comparisons);
    printf("Recursive: %s (comparisons=%llu)\n",
           recursive == NULL ? "not found" : recursive->title, ctx2.comparisons);
}

static void isbn_demo(Catalog *catalog)
{
    char isbn[20];
    printf("ISBN: ");
    if (scanf("%19s", isbn) == 1) {
        const Book *found = catalog_find_by_isbn(catalog, isbn);
        if (found != NULL) {
            printf("Found: %s by %s\n", found->title, found->author);
        } else {
            puts("ISBN not found.");
        }
    }
}

static void dcg_demo(void)
{
    AcquisitionItem small[] = {
        {10, 60}, {20, 100}, {30, 120}
    };
    AcquisitionResult greedy = greedy_acquisition(small, 3, 50);
    AcquisitionResult dc = dc_acquisition(small, 3, 50);

    printf("Counterexample budget=50: greedy=%d DC=%d gap=%d\n",
           greedy.value, dc.value, dc.value - greedy.value);
}

/*
 * Option 12 helpers. Each one runs its operation again and again, doubling the
 * number of repetitions until at least MIN_MEASURE_SECONDS of CPU time has
 * passed, then divides by the repetitions. This is needed because clock() is
 * coarse (about 1 ms on Windows), so one search on 100 books cannot be timed.
 * All three return seconds per operation, or a negative number on failure.
 */
#define MIN_MEASURE_SECONDS 0.05

static Catalog *copy_catalog(const Catalog *source)
{
    Catalog *copy = catalog_create();
    size_t i;

    if (copy == NULL) {
        return NULL;
    }
    for (i = 0; i < catalog_size(source); ++i) {
        if (!catalog_add(copy, catalog_get(source, i))) {
            catalog_destroy(copy);
            return NULL;
        }
    }
    return copy;
}

/* Seconds for ONE sort by ID of data that is not sorted by ID. */
static double measure_sort_cost(Catalog *catalog)
{
    size_t rounds = 4;
    CmpCtx ctx;

    for (;;) {
        clock_t start = clock();
        double elapsed;
        size_t i;

        /* Sorting by price, then by ID, so every sort gets scrambled input. */
        for (i = 0; i < rounds; ++i) {
            if (!catalog_sort(catalog, BOOK_FIELD_PRICE, SORT_QUICK, &ctx)
                || !catalog_sort(catalog, BOOK_FIELD_ID, SORT_QUICK, &ctx)) {
                return -1.0;
            }
        }
        elapsed = (double)(clock() - start) / CLOCKS_PER_SEC;
        if (elapsed >= MIN_MEASURE_SECONDS || rounds >= 1000000u) {
            return elapsed / (double)(2 * rounds);
        }
        rounds *= 2;
    }
}

/* Seconds for ONE search by ID. use_binary needs the catalog sorted by ID. */
static double measure_search_cost(const Catalog *catalog, bool use_binary)
{
    size_t n = catalog_size(catalog);
    size_t reps = 1024;
    CmpCtx ctx;

    for (;;) {
        clock_t start = clock();
        double elapsed;
        size_t i, found = 0;

        for (i = 0; i < reps; ++i) {
            SearchKey key;
            key.integer_value = catalog_get(catalog, (i * 7919u) % n)->book_id;
            found += (use_binary
                      ? catalog_binary_search_iterative(catalog, BOOK_FIELD_ID, key, &ctx)
                      : catalog_linear_search(catalog, BOOK_FIELD_ID, key, &ctx)) != NULL;
        }
        elapsed = (double)(clock() - start) / CLOCKS_PER_SEC;
        if (found != reps) {
            return -1.0;
        }
        if (elapsed >= MIN_MEASURE_SECONDS || reps >= 200000000u) {
            return elapsed / (double)reps;
        }
        reps *= 2;
    }
}

static void strategy_demo(Catalog *catalog)
{
    SearchBenchmark benchmark;
    SearchStrategy strategy;
    bool needs_sort;
    Catalog *scratch;
    CmpCtx ctx;
    double sort_cost, binary_cost, linear_cost;
    int queries = read_int("How many searches do you expect to run? ");
    size_t n = catalog_size(catalog);

    if (n < 2) {
        puts("Need at least 2 books. Use option 1 to generate a catalog first.");
        return;
    }
    if (queries < 1) {
        puts("Please enter a number of at least 1.");
        return;
    }

    /* Measure on a private copy so your catalog keeps its current order. */
    puts("Measuring on this machine (about half a second)...");
    scratch = copy_catalog(catalog);
    if (scratch == NULL) {
        puts("Could not copy the catalog for measuring.");
        return;
    }

    sort_cost = measure_sort_cost(scratch);              /* ends sorted by ID */
    binary_cost = sort_cost < 0.0 ? -1.0 : measure_search_cost(scratch, true);
    linear_cost = -1.0;
    if (binary_cost >= 0.0
        && catalog_sort(scratch, BOOK_FIELD_PRICE, SORT_QUICK, &ctx)) {
        linear_cost = measure_search_cost(scratch, false); /* not sorted by ID */
    }
    catalog_destroy(scratch);

    if (sort_cost < 0.0 || binary_cost < 0.0 || linear_cost < 0.0) {
        puts("Measurement failed.");
        return;
    }

    benchmark.field = BOOK_FIELD_ID;
    benchmark.catalog_size = n;
    benchmark.linear_cost_per_query = linear_cost;
    benchmark.binary_cost_per_query = binary_cost;
    benchmark.sort_cost = sort_cost;

    strategy = catalog_decide_search(catalog, BOOK_FIELD_ID,
                                     (size_t)queries, &benchmark, true,
                                     &needs_sort);

    printf("\nMeasured on %zu books:\n", n);
    printf("  one sort by ID        : %.3f microseconds\n", sort_cost * 1e6);
    printf("  one linear search     : %.4f microseconds\n", linear_cost * 1e6);
    printf("  one binary search     : %.4f microseconds\n", binary_cost * 1e6);
    if (linear_cost > binary_cost) {
        printf("  break-even            : about %.0f searches\n",
               sort_cost / (linear_cost - binary_cost));
    } else {
        puts("  break-even            : none (binary was not faster here)");
    }
    printf("\nFor %d searches:\n", queries);
    printf("  linear only           : %.3f microseconds total\n",
           linear_cost * queries * 1e6);
    if (catalog_sorted_field(catalog) == BOOK_FIELD_ID) {
        printf("  binary (already sorted): %.3f microseconds total\n",
               binary_cost * queries * 1e6);
    } else {
        printf("  sort + binary         : %.3f microseconds total\n",
               (sort_cost + binary_cost * queries) * 1e6);
    }
    printf("Recommended: %s; needs_sort=%s\n",
           strategy == SEARCH_LINEAR ? "linear search" : "binary search",
           needs_sort ? "yes (sort by ID first, option 7)" : "no");
}

int main(void)
{
    Catalog *catalog = catalog_create();
    int choice;

    if (catalog == NULL) {
        fprintf(stderr, "Could not allocate catalog.\n");
        return EXIT_FAILURE;
    }

    for (;;) {
        print_menu();
        printf("Choice: ");
        if (scanf("%d", &choice) != 1) {
            if (feof(stdin)) {
                break;
            }
            /* Not a number: throw away the rest of the line and ask again. */
            if (scanf("%*[^\n]") < 0) {
                break;
            }
            puts("Please type a number.");
            continue;
        }

        if (choice == 0) {
            break;
        }
        switch (choice) {
            case 1:
                if (!catalog_generate_random(catalog, 100, 2026u)) {
                    puts("Random generation failed.");
                } else {
                    puts("Generated 100 repeatable records.");
                }
                break;
            case 2: {
                char filename[256];
                printf("CSV filename: ");
                filename[0] = '\0';
                if (scanf("%255s", filename) != 1) {
                    puts("Invalid filename.");
                } else {
                    puts(catalog_load_csv(catalog, filename)
                         ? "Loaded." : "Load failed.");
                }
                break;
            }
            case 3: {
                char filename[256];
                printf("CSV filename: ");
                filename[0] = '\0';
                if (scanf("%255s", filename) != 1) {
                    puts("Invalid filename.");
                } else {
                    puts(catalog_save_csv(catalog, filename)
                         ? "Saved." : "Save failed.");
                }
                break;
            }
            case 4:
                list_catalog(catalog);
                break;
            case 5:
                add_demo_book(catalog);
                break;
            case 6:
                if (catalog_remove_by_id(catalog,
                                         read_int("Book ID to remove: "))) {
                    puts("Removed.");
                } else {
                    puts("Not found.");
                }
                break;
            case 7:
                sort_demo(catalog);
                break;
            case 8:
                linear_search_demo(catalog);
                break;
            case 9:
                binary_search_demo(catalog);
                break;
            case 10:
                isbn_demo(catalog);
                break;
            case 11:
                dcg_demo();
                break;
            case 12:
                strategy_demo(catalog);
                break;
            default:
                puts("Invalid choice.");
                break;
        }
    }

    catalog_destroy(catalog);
    return EXIT_SUCCESS;
}
