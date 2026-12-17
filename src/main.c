#include "dcg.h"
#include "engine.h"
#include "hash.h"
#include "sort.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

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

static void strategy_demo(Catalog *catalog)
{
    SearchBenchmark benchmark;
    bool needs_sort;
    SearchStrategy strategy;

    benchmark.field = BOOK_FIELD_ID;
    benchmark.catalog_size = catalog_size(catalog);
    benchmark.linear_cost_per_query = 0.000001;
    benchmark.binary_cost_per_query = 0.0000001;
    benchmark.sort_cost = 0.0001;

    strategy = catalog_decide_search(catalog, BOOK_FIELD_ID,
                                     100, &benchmark, true,
                                     &needs_sort);
    printf("Recommended: %s; needs_sort=%s (demo benchmark values only)\n",
           strategy == SEARCH_LINEAR ? "linear" : "binary",
           needs_sort ? "yes" : "no");
}

int main(void)
{
    Catalog *catalog = catalog_create();
    int choice;

    if (catalog == NULL) {
        fprintf(stderr, "Could not allocate catalog.\n");
        return EXIT_FAILURE;
    }
            if (scanf("%d", &choice) != 1) { //k added
            break;
        }
                if (scanf("%d", &choice) != 1) {
            if (feof(stdin)) break;
            scanf("%*[^\n]");
            puts("Please type a number.");
            continue;
        } //k added

    for (;;) {
        print_menu();
        printf("Choice: ");
        if (scanf("%d", &choice) != 1) {
            break;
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
