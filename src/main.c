#include "bench.h"
#include "edge_cases.h"
#include "dcg.h"
#include "engine.h"
#include "hash.h"
#include "sort.h"

#include <stdio.h>
#include <limits.h>
#include <errno.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

/* ASCII borders work in Codespaces, VS Code and ordinary terminals. */
static void menu_border(int width)
{
    putchar('+');
    for (int i = 0; i < width + 2; ++i) putchar('-');
    puts("+");
}

static void menu_line(int width, const char *text)
{
    printf("| %-*s |\n", width, text);
}

static void metric_border(void)
{
    puts("+----------------------------+-----------------------------+");
}

static void metric_row(const char *label, const char *value)
{
    printf("| %-26s | %-27s |\n", label, value);
}

/* CPU measurements use clock(), not wall-clock or terminal printing time. */
static double cpu_seconds_since(clock_t start)
{
    clock_t finish = clock();
    if (start == (clock_t)-1 || finish == (clock_t)-1 || finish < start)
        return -1.0;
    return (double)(finish - start) / CLOCKS_PER_SEC;
}

static void metric_time_pair(const char *label, double seconds)
{
    char value[64];
    if (seconds < 0.0)
        snprintf(value, sizeof(value), "Unavailable");
    else {
        int written = snprintf(value, sizeof(value), "%.6f / %.3f",
                               seconds * 1000.0, seconds * 1e6);
        if (written > 27)
            snprintf(value, sizeof(value), "%.5g / %.5g", seconds * 1000.0, seconds * 1e6);
    }
    metric_row(label, value);
}

static void show_acquisition_timings(const char *method, double greedy, double exact)
{
    puts("\nACQUISITION CPU TIME | Measured algorithm calls");
    metric_border();
    metric_row("Method", "Milliseconds / microseconds");
    metric_border();
    metric_time_pair("Greedy", greedy);
    metric_time_pair(method, exact);
    metric_border();
    puts("Single very fast calls may display zero at the clock's resolution.");
}

static void print_menu(void)
{
    static const char *options[] = {
        "1  Generate seeded random catalog",
        "2  Load catalog from CSV",
        "3  Save catalog to CSV",
        "4  List catalog",
        "5  Add book",
        "6  Remove book by ID",
        "7  Sort catalog",
        "8  Linear search",
        "9  Binary searches",
        "10 ISBN hash lookup",
        "11 Divide-and-conquer vs greedy",
        "12 Runtime search recommendation",
        "13 Run benchmarks and export datasets",
        "14 Open benchmark datasets/results",
        "15 Presentation benchmark evidence",
        "16 Edge case demonstration",
        "17 View last automated test report",
        "0  Exit"
    };
    size_t i;
    puts("\n+---------------------------------------+");
    printf("| %-37s |\n", "LIBRARY BOOK CATALOG SYSTEM");
    puts("+---------------------------------------+");
    for (i = 0; i < sizeof(options) / sizeof(options[0]); ++i) {
        printf("| %-37s |\n", options[i]);
    }
    puts("+---------------------------------------+");
}

/* Print one catalog row, wrapping long values instead of cutting them off. */
static void catalog_row(const char *cells[])
{
    static const int widths[] = {5, 19, 24, 14, 5, 10, 6};
    size_t offsets[7] = {0};
    bool more;
    size_t i;

    do {
        more = false;
        for (i = 0; i < 7; ++i) {
            size_t remaining = strlen(cells[i] + offsets[i]);
            size_t chunk = remaining < (size_t)widths[i]
                         ? remaining : (size_t)widths[i];
            /* Prefer whole words when the cell contains a space. */
            if (remaining > chunk && cells[i][offsets[i] + chunk] != ' ') {
                size_t cut = chunk;
                while (cut > 0 && cells[i][offsets[i] + cut] != ' ') --cut;
                if (cut > 0) chunk = cut;
            }
            printf("| %-*.*s ", widths[i], (int)chunk, cells[i] + offsets[i]);
            offsets[i] += chunk;
            while (cells[i][offsets[i]] == ' ') ++offsets[i];
            if (cells[i][offsets[i]] != '\0') more = true;
        }
        puts("|");
    } while (more);
}

static const char *catalog_border =
    "+-------+---------------------+--------------------------+----------------+-------+------------+--------+";

static void catalog_header(void)
{
    const char *headers[] = {"ID", "ISBN", "Title", "Author", "Year", "Price", "Copies"};
    puts(catalog_border);
    catalog_row(headers);
    puts(catalog_border);
}

static void print_book_row(const Book *book)
{
    char id[32], year[32], price[32], copies[32];
    snprintf(id, sizeof(id), "%d", book->book_id);
    snprintf(year, sizeof(year), "%d", book->year);
    snprintf(price, sizeof(price), "%.2f", book->price);
    if (strlen(price) >= sizeof(price) - 1)
        snprintf(price, sizeof(price), "%.6g", book->price);
    snprintf(copies, sizeof(copies), "%d", book->copies_available);
    const char *cells[] = {id, book->isbn, book->title,
                          book->author, year, price, copies};
    catalog_row(cells);
    puts(catalog_border);
}

static int read_int(const char *prompt);

/* Pagination changes only the displayed range, never the catalog order. */
static void list_catalog(Catalog *catalog)
{
    enum { PAGE_SIZE = 20 };
    const size_t total = catalog_size(catalog);
    if (total == 0) {
        puts("\nBOOK CATALOG | Total books: 0");
        puts("No books in the catalog.");
        return;
    }
    const size_t pages = (total - 1) / PAGE_SIZE + 1;
    size_t page = 1;
    for (;;) {
        size_t start = (page - 1) * PAGE_SIZE;
        size_t count = total - start < PAGE_SIZE ? total - start : PAGE_SIZE;
        size_t end = start + count;

        printf("\nBOOK CATALOG | Total books: %zu | Page %zu of %zu\n",
               total, page, pages);
        printf("Showing books %zu-%zu of %zu (20 books per page).\n",
               start + 1, end, total);
        catalog_header();
        for (size_t i = start; i < end; ++i) {
            const Book *book = catalog_get(catalog, i);
            if (book != NULL) print_book_row(book);
        }
        for (;;) {
            menu_border(52);
            menu_line(52, "1 Next page      2 Previous page");
            menu_line(52, "3 Jump to page   4 First page   5 Last page");
            menu_line(52, "0 Back to main menu");
            menu_border(52);
            int choice = read_int("Choose page action: ");
            if (choice == 0 || feof(stdin)) return;
            if (choice == 1 && page < pages) { ++page; break; }
            if (choice == 2 && page > 1) { --page; break; }
            if (choice == 3) {
                int requested = read_int("Enter page number: ");
                if (feof(stdin)) return;
                if (requested > 0 && (size_t)requested <= pages) {
                    page = (size_t)requested;
                    break;
                }
                printf("Choose a page from 1 to %zu.\n", pages);
            } else if (choice == 4) { page = 1; break; }
            else if (choice == 5) { page = pages; break; }
            else if (choice == 1) puts("You are already on the last page.");
            else if (choice == 2) puts("You are already on the first page.");
            else puts("Invalid page action.");
        }
    }
}

/* Reuse the catalog's border and headings for a single search match. */
static void show_search_result(const char *method, const Book *book)
{
    printf("\n%s | %s\n", method, book == NULL ? "NOT FOUND" : "FOUND");
    if (book != NULL) {
        catalog_header();
        print_book_row(book);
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
    char token[64], *end;
    long value;
    printf("%s", prompt);
    if (scanf("%63s", token) != 1) return INT_MIN;
    errno = 0;
    value = strtol(token, &end, 10);
    if (errno || *end || value < INT_MIN || value > INT_MAX) {
        puts("Please enter a valid integer.");
        return INT_MIN;
    }
    return (int)value;
}

/* The benchmark writes plain CSV fields without quoted commas or newlines.
   Preserve empty fields (e.g. the counterexample's seed). Catalog CSVs are
   loaded via catalog_load_csv(), not through this viewer. */
enum { CSV_PAGE_SIZE = 20, CSV_MAX_COLUMNS = 16, CSV_LINE_SIZE = 1024,
       CSV_PANEL_WIDTH = 104, CSV_ROW_NUMBER_WIDTH = 6 };

static size_t split_benchmark_row(char *line, char *fields[])
{
    size_t count = 1;
    line[strcspn(line, "\r\n")] = '\0';
    fields[0] = line;
    for (char *c = line; *c != '\0'; ++c) {
        if (*c == ',') {
            if (count == CSV_MAX_COLUMNS) return 0;
            *c = '\0';
            fields[count++] = c + 1;
        }
    }
    return count;
}

static void csv_panel_border(const int widths[], size_t first, size_t end)
{
    putchar('+');
    for (int j = 0; j < CSV_ROW_NUMBER_WIDTH + 2; ++j) putchar('-');
    putchar('+');
    for (size_t col = first; col < end; ++col) {
        for (int j = 0; j < widths[col] + 2; ++j) putchar('-');
        putchar('+');
    }
    putchar('\n');
}

static void show_csv_page(char *headings[], char *cells[][CSV_MAX_COLUMNS],
                          size_t columns, size_t rows, size_t shown)
{
    int widths[CSV_MAX_COLUMNS];

    for (size_t col = 0; col < columns; ++col) {
        widths[col] = (int)strlen(headings[col]);
        for (size_t row = 0; row < rows; ++row) {
            int length = (int)strlen(cells[row][col]);
            if (length > widths[col]) widths[col] = length;
        }
    }

    /* Wide tables (especially hash and DCG metrics) are split across
       stacked panels, retaining each row index so no values are lost. */
    for (size_t first = 0; first < columns;) {
        size_t end = first;
        int panel_width = CSV_ROW_NUMBER_WIDTH + 4;
        while (end < columns &&
               (end == first || panel_width + widths[end] + 3 <= CSV_PANEL_WIDTH)) {
            panel_width += widths[end] + 3;
            ++end;
        }

        printf("\nColumns %zu-%zu of %zu | Rows %zu-%zu\n",
               first + 1, end, columns, shown + 1, shown + rows);
        csv_panel_border(widths, first, end);
        printf("| %*s ", CSV_ROW_NUMBER_WIDTH, "Row");
        for (size_t col = first; col < end; ++col)
            printf("| %-*s ", widths[col], headings[col]);
        puts("|");
        csv_panel_border(widths, first, end);
        for (size_t row = 0; row < rows; ++row) {
            printf("| %*zu ", CSV_ROW_NUMBER_WIDTH, shown + row + 1);
            for (size_t col = first; col < end; ++col)
                printf("| %-*s ", widths[col], cells[row][col]);
            puts("|");
        }
        csv_panel_border(widths, first, end);
        first = end;
    }
}

static void view_benchmark_csv(const char *path)
{
    FILE *file = fopen(path, "r");
    char header[CSV_LINE_SIZE], line[CSV_LINE_SIZE];
    char page[CSV_PAGE_SIZE][CSV_LINE_SIZE];
    char *headings[CSV_MAX_COLUMNS], *cells[CSV_PAGE_SIZE][CSV_MAX_COLUMNS];
    size_t shown = 0, columns;
    bool more, malformed = false;

    if (file == NULL) {
        printf("Could not open %s. Run option 13 (or make bench) first.\n", path);
        return;
    }
    if (fgets(header, sizeof(header), file) == NULL ||
        (columns = split_benchmark_row(header, headings)) == 0) {
        puts("CSV is empty or has an unreadable header.");
        fclose(file);
        return;
    }
    printf("\nCSV VIEWER | %s\n", path);
    more = fgets(line, sizeof(line), file) != NULL;
    if (!more) puts("No data rows in this CSV.");
    while (more) {
        size_t rows = 0;
        while (more && rows < CSV_PAGE_SIZE) {
            if (strchr(line, '\n') == NULL && !feof(file)) {
                malformed = true;
                break;
            }
            strcpy(page[rows], line);
            if (split_benchmark_row(page[rows], cells[rows]) != columns) {
                malformed = true;
                break;
            }
            ++rows;
            more = fgets(line, sizeof(line), file) != NULL;
        }
        if (rows > 0) {
            show_csv_page(headings, cells, columns, rows, shown);
            shown += rows;
            printf("Rows shown so far: %zu%s\n", shown, more ? "" : " (end of file)");
        }
        if (malformed) {
            puts("CSV has an unexpected or oversized row. Regenerate benchmarks with option 13.");
            break;
        }
        if (more && read_int("1 Next page, 0 Back to main menu: ") != 1) break;
    }
    if (ferror(file)) puts("A read error occurred while viewing the CSV.");
    fclose(file);
}

/* Make all 20 files from benchmark_run_all available without typing paths.
   Only book-formatted datasets can replace the current catalog. */
static void dcg_demo(void);

static void benchmark_dataset_menu(Catalog *catalog)
{
    static const struct {
        const char *name;
        const char *filename;
        bool books;
    } entries[] = {
        {"Sorted - 100 books", "dataset_sort_sorted_100.csv", true},
        {"Sorted - 500 books", "dataset_sort_sorted_500.csv", true},
        {"Sorted - 1000 books", "dataset_sort_sorted_1000.csv", true},
        {"Sorted - 5000 books", "dataset_sort_sorted_5000.csv", true},
        {"Reverse - 100 books", "dataset_sort_reverse_100.csv", true},
        {"Reverse - 500 books", "dataset_sort_reverse_500.csv", true},
        {"Reverse - 1000 books", "dataset_sort_reverse_1000.csv", true},
        {"Reverse - 5000 books", "dataset_sort_reverse_5000.csv", true},
        {"Random - 100 books", "dataset_sort_random_100.csv", true},
        {"Random - 500 books", "dataset_sort_random_500.csv", true},
        {"Random - 1000 books", "dataset_sort_random_1000.csv", true},
        {"Random - 5000 books", "dataset_sort_random_5000.csv", true},
        {"Search benchmark - 5000 books", "dataset_search_5000.csv", true},
        {"Hash operations dataset", "dataset_hash_operations.csv", false},
        {"Acquisition books: price, demand, run case", "dataset_acquisition_items.csv", false},
        {"Sorting benchmark results", "sorting_bench.csv", false},
        {"Hashing benchmark results", "hash_bench.csv", false},
        {"Search break-even results", "search_break_even.csv", false},
        {"Divide-and-conquer vs greedy results", "dcg_bench.csv", false},
        {"Measured search component costs", "search_metrics.csv", false}
    };
    const size_t total = sizeof(entries) / sizeof(entries[0]);
    int choice;
    char path[256];
    size_t i;

    puts("");
    menu_border(54);
    menu_line(54, "BENCHMARK DATASETS AND RESULTS");
    menu_border(54);
    for (i = 0; i < total; ++i) {
        char entry[80];
        if (i == 0) menu_line(54, "SORTING DATASETS (load into catalog)");
        if (i == 12) {
            menu_border(54);
            menu_line(54, "OTHER INPUT DATASETS");
        }
        if (i == 15) {
            menu_border(54);
            menu_line(54, "BENCHMARK MEASUREMENTS");
        }
        snprintf(entry, sizeof(entry), "%2zu. %s", i + 1, entries[i].name);
        menu_line(54, entry);
    }
    menu_border(54);
    menu_line(54, " 0. Back to main menu");
    menu_border(54);
    puts("Entries 1-13 replace the catalog. Save your old catalog first if needed.");
    puts("Entries 14-20 show benchmark data/results without changing your catalog.");
    choice = read_int("Choose a dataset or result: ");
    if (choice == 0) return;
    if (choice < 1 || (size_t)choice > total) {
        puts("Invalid dataset choice.");
        return;
    }
    i = (size_t)choice - 1;
    snprintf(path, sizeof(path), "results/%s", entries[i].filename);
    if (entries[i].books) {
        if (!catalog_load_csv(catalog, path)) {
            printf("Could not load %s. Run option 13 first, or check the file.\n", path);
            puts("Your previous catalog has been preserved.");
            return;
        }
        printf("\nLoaded benchmark dataset: %s\n", path);
        printf("Total books loaded: %zu (original benchmark input order)\n",
               catalog_size(catalog));
        puts("Preview of first 10 books:");
        catalog_header();
        for (size_t j = 0; j < 10 && j < catalog_size(catalog); ++j) {
            print_book_row(catalog_get(catalog, j));
        }
        puts("Use option 4 to list all books, 7 to sort, 8-10 to search,");
        puts("or 3 to save a copy. For binary search, sort by ID first with option 7.");
    } else if (choice == 15) {
        dcg_demo();
    } else {
        view_benchmark_csv(path);
    }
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

    if (book.book_id == INT_MIN || book.year == INT_MIN || book.copies_available == INT_MIN) {
        puts("Invalid numeric input.");
        return;
    }
    if (catalog_add(catalog, &book)) {
        puts("Book added.");
    } else {
        puts("Could not add: invalid data or duplicate ID/ISBN.");
    }
}

static void sort_demo(Catalog *catalog)
{
    puts("");
    menu_border(42);
    menu_line(42, "SORT BY FIELD");
    menu_border(42);
    menu_line(42, "1 ID      2 ISBN      3 Title");
    menu_line(42, "4 Author  5 Year      6 Price");
    menu_border(42);
    int field_choice = read_int("Choose field: ");
    menu_border(42);
    menu_line(42, "SORTING ALGORITHM");
    menu_border(42);
    menu_line(42, "1 Insertion");
    menu_line(42, "2 Merge (recursive)");
    menu_line(42, "3 Merge (iterative)");
    menu_line(42, "4 Heap");
    menu_line(42, "5 Quick");
    menu_border(42);
    int algorithm_choice = read_int("Choose algorithm: ");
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
        printf("\nSORT RESULT | Field: %s\n", field_name(fields[field_choice - 1]));
        puts("+----------------------+------------------------+");
        printf("| %-20s | %22s |\n", "Metric", "Result");
        puts("+----------------------+------------------------+");
        printf("| %-20s | %22llu |\n", "Comparisons", ctx.comparisons);
        printf("| %-20s | %22llu |\n", "Swaps", ctx.swaps);
        printf("| %-20s | %22llu |\n", "Moves", ctx.swaps_or_moves);
        printf("| %-20s | %22.9f |\n", "CPU time (seconds)", ctx.elapsed_seconds);
        printf("| %-20s | %22.6f |\n", "CPU time (ms)", ctx.elapsed_seconds * 1000.0);
        printf("| %-20s | %22.3f |\n", "CPU time (us)", ctx.elapsed_seconds * 1e6);
        puts("+----------------------+------------------------+");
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
    clock_t start = clock();
    found = catalog_linear_search(catalog, BOOK_FIELD_ID, key, &ctx);
    double seconds = cpu_seconds_since(start);
    show_search_result("LINEAR SEARCH", found);
    char comparison[32];
    snprintf(comparison, sizeof(comparison), "%llu", ctx.comparisons);
    metric_border();
    metric_row("Comparisons", comparison);
    metric_time_pair("CPU time (ms / us)", seconds);
    metric_border();
    puts("A zero timing means the call was too fast for clock() to resolve.");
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
    clock_t start = clock();
    iterative = catalog_binary_search_iterative(catalog, BOOK_FIELD_ID, key, &ctx1);
    double iterative_seconds = cpu_seconds_since(start);
    start = clock();
    recursive = catalog_binary_search_recursive(catalog, BOOK_FIELD_ID, key, &ctx2);
    double recursive_seconds = cpu_seconds_since(start);
    show_search_result("BINARY SEARCH (ITERATIVE)", iterative);
    show_search_result("BINARY SEARCH (RECURSIVE)", recursive);
    puts("+-------------------+----------------------+");
    printf("| %-17s | %20s |\n", "Method", "Comparisons");
    puts("+-------------------+----------------------+");
    printf("| %-17s | %20llu |\n", "Iterative", ctx1.comparisons);
    printf("| %-17s | %20llu |\n", "Recursive", ctx2.comparisons);
    puts("+-------------------+----------------------+");
    metric_border();
    metric_row("Method", "CPU time (ms / us)");
    metric_border();
    metric_time_pair("Iterative", iterative_seconds);
    metric_time_pair("Recursive", recursive_seconds);
    metric_border();
    puts("A zero timing means the call was too fast for clock() to resolve.");
}

static void isbn_demo(Catalog *catalog)
{
    char isbn[20];
    printf("ISBN: ");
    if (scanf("%19s", isbn) == 1) {
        CatalogHashLookupStats stats;
        clock_t start = clock();
        const Book *found = catalog_find_by_isbn_with_stats(catalog, isbn, &stats);
        double seconds = cpu_seconds_since(start);
        show_search_result("ISBN HASH LOOKUP", found);

        char value[64];
        puts("\nHASH LOOKUP STATISTICS | This search only");
        metric_border();
        metric_row("Metric", "Result");
        metric_border();
        snprintf(value, sizeof(value), "%llu", stats.probes);
        metric_row("Probes", value);
        snprintf(value, sizeof(value), "%llu", stats.collisions);
        metric_row("Collisions", value);
        snprintf(value, sizeof(value), "%zu", stats.capacity);
        metric_row("Table capacity", value);
        snprintf(value, sizeof(value), "%zu", stats.occupied);
        metric_row("Occupied slots", value);
        snprintf(value, sizeof(value), "%zu", stats.tombstones);
        metric_row("Tombstones", value);
        snprintf(value, sizeof(value), "%.4f",
                 stats.capacity ? (double)stats.occupied / stats.capacity : 0.0);
        metric_row("Load factor (occupied/cap)", value);
        metric_time_pair("CPU time (ms / us)", seconds);
        metric_border();
        puts("A zero timing means the call was too fast for clock() to resolve.");
        puts("Probe = one inspected slot (including the matching or empty slot).");
        puts("Collision = a mismatching occupied slot or tombstone passed.");
        puts("Linear probing checks the next slot, wrapping around the table.");
        puts("The normal catalog resizes before live occupancy exceeds 0.75.");
    }
}

/* Load one exact acquisition input from the benchmark's combined CSV.
   Unlike the catalog CSV, these synthetic candidate books contain integer
   price and expected demand, not inventory availability. */
static bool load_dcg_case(const char *kind, int count, int seed,
                          AcquisitionItem *items, int *budget)
{
    FILE *file = fopen("results/dataset_acquisition_items.csv", "r");
    char line[256], row_kind[24], seed_text[16], suffix;
    int row_count, row_budget, number, price, demand, loaded = 0;
    bool valid = true;
    if (file == NULL) return false;
    if (!fgets(line, sizeof(line), file)) {
        fclose(file);
        return false;
    }
    line[strcspn(line, "\r\n")] = '\0';
    if (strcmp(line, "case,items,seed,budget,item_number,price,demand") != 0) {
        fclose(file);
        return false;
    }
    while (fgets(line, sizeof(line), file)) {
        /* The handmade counterexample has a blank seed field. */
        if (strncmp(line, "counterexample,", 15) == 0) {
            strcpy(row_kind, "counterexample");
            strcpy(seed_text, "0");
            if (sscanf(line, "counterexample,%d,,%d,%d,%d,%d %c",
                       &row_count, &row_budget, &number, &price, &demand,
                       &suffix) != 5) {
                valid = false;
                break;
            }
        } else if (sscanf(line, "%23[^,],%d,%15[^,],%d,%d,%d,%d %c",
                          row_kind, &row_count, seed_text, &row_budget,
                          &number, &price, &demand, &suffix) != 7) {
            valid = false;
            break;
        }
        char expected_seed[16];
        snprintf(expected_seed, sizeof(expected_seed), "%d", seed);
        if (strcmp(row_kind, kind) != 0 || row_count != count ||
            strcmp(seed_text, expected_seed) != 0) continue;
        if (loaded >= count || number != loaded + 1 ||
            row_budget < 0 || row_budget > 100000 ||
            price < 0 || price > 100 || demand < 0 || demand > 120 ||
            (loaded != 0 && row_budget != *budget)) {
            valid = false;
            break;
        }
        *budget = row_budget;
        items[loaded++] = (AcquisitionItem){price, demand};
    }
    if (ferror(file)) valid = false;
    fclose(file);
    return valid && loaded == count;
}

/* Show the actual numeric values used in the preceding DCG result.
   This is explanatory output, separate from the measured algorithms. */
static void show_dcg_formulas(const AcquisitionItem *items, size_t count,
                              int budget, bool generated_budget,
                              AcquisitionResult greedy, AcquisitionResult divide)
{
    char line[128];
    long long total_price = 0;
    double gap = divide.value > 0
        ? 100.0 * (divide.value - greedy.value) / divide.value : 0.0;
    for (size_t i = 0; i < count; ++i) total_price += items[i].price;

    puts("");
    menu_border(72);
    menu_line(72, "DCG FORMULAS | How these results were calculated");
    menu_border(72);
    menu_line(72, "1. Budget: max(1, floor(sum of all prices / 3)) for generated data.");
    if (generated_budget) {
        snprintf(line, sizeof(line), "   Actual: max(1, floor(%lld / 3)) = %d",
                 total_price, budget);
    } else {
        snprintf(line, sizeof(line), "   Fixed/custom budget = %d (not generated using / 3).", budget);
    }
    menu_line(72, line);
    menu_border(72);
    menu_line(72, "2. Greedy priority = demand / price (largest ratio first).");
    if (items[0].price > 0) {
        snprintf(line, sizeof(line), "   First book: %d / %d = %.4f",
                 items[0].demand, items[0].price,
                 (double)items[0].demand / items[0].price);
    } else {
        snprintf(line, sizeof(line), "   First book is free: price = 0.");
    }
    menu_line(72, line);
    snprintf(line, sizeof(line), "   Greedy total demand = sum of selected demands = %d", greedy.value);
    menu_line(72, line);
    menu_border(72);
    menu_line(72, "3. D&C: best demand = max over all budget splits s:");
    menu_line(72, "   left_DP[s] + right_DP[B - s], where B is the total budget.");
    menu_line(72, "   Inside each half: DP = max(skip, demand + DP before this book).");
    snprintf(line, sizeof(line), "   Optimal demand at B = %d: %d", budget, divide.value);
    menu_line(72, line);
    menu_border(72);
    menu_line(72, "4. Gap (%) = (D&C demand - Greedy demand) / D&C demand * 100");
    if (divide.value > 0) {
        snprintf(line, sizeof(line), "   Actual: (%d - %d) / %d * 100 = %.4f%%",
                 divide.value, greedy.value, divide.value, gap);
    } else {
        snprintf(line, sizeof(line), "   Optimal demand is zero; gap is defined as 0%%.");
    }
    menu_line(72, line);
    menu_border(72);
    menu_line(72, "5. Average gap = (gap1 + gap2 + gap3 + gap4 + gap5) / 5");
    menu_line(72, "   Option 13 runs five trials and shows this calculation.");
    menu_border(72);
}

/* A small, deliberately transparent 0/1 knapsack lesson. It builds a
   full DP table and reconstructs a feasible optimal combination, then
   verifies its result using the actual D&C and greedy routines.
   The full teaching table is NOT used in the timed benchmarks. */
static void knapsack_demo(void)
{
    enum { BOOKS = 3, MAX_BUDGET = 60 };
    static const AcquisitionItem books[BOOKS] = {{10, 60}, {20, 100}, {30, 120}};
    static const char *row_names[] = {"None", "A", "A + B", "A + B + C"};
    int dp[BOOKS + 1][MAX_BUDGET + 1] = {{0}};
    bool optimal_choices[BOOKS] = {false};
    bool greedy_choices[BOOKS] = {false};
    int shown_budgets[MAX_BUDGET / 10 + 2];
    size_t shown_count = 0;

    puts("");
    menu_border(54);
    menu_line(54, "0/1 KNAPSACK DEMONSTRATION");
    menu_border(54);
    menu_line(54, "0 = skip the book; 1 = buy the book once.");
    menu_line(54, "Goal: maximize total demand within the budget.");
    menu_line(54, "Enter budget 50 to reproduce the benchmark example.");
    menu_border(54);
    puts("+-------+-------+--------+----------+");
    printf("| %-5s | %5s | %6s | %8s |\n", "Book", "Price", "Demand", "Ratio");
    puts("+-------+-------+--------+----------+");
    for (int i = 0; i < BOOKS; ++i) {
        printf("| %-5c | %5d | %6d | %8.2f |\n", 'A' + i,
               books[i].price, books[i].demand,
               (double)books[i].demand / books[i].price);
    }
    puts("+-------+-------+--------+----------+");

    const int budget = read_int("Enter purchase budget (0-60): ");
    if (budget < 0 || budget > MAX_BUDGET) {
        puts("Please enter an integer budget from 0 to 60.");
        return;
    }

    /* Each row uses only the previous row. A book can never be bought
       twice: dp[i-1][...] excludes the current book from the earlier state. */
    for (int i = 1; i <= BOOKS; ++i) {
        for (int b = 0; b <= budget; ++b) {
            int skip = dp[i - 1][b];
            int take = -1; /* infeasible unless the book fits */
            if (books[i - 1].price <= b) {
                take = books[i - 1].demand + dp[i - 1][b - books[i - 1].price];
            }
            dp[i][b] = take > skip ? take : skip;
        }
    }

    int remaining = budget, optimal_cost = 0, optimal_count = 0;
    for (int i = BOOKS; i >= 1; --i) {
        /* Strict improvement means this book was included. On ties skip it. */
        if (dp[i][remaining] > dp[i - 1][remaining]) {
            optimal_choices[i - 1] = true;
            remaining -= books[i - 1].price;
            optimal_cost += books[i - 1].price;
            ++optimal_count;
        }
    }

    /* Ratios are in strict descending order (A = 6, B = 5, C = 4).
       This reproduces the greedy choices for this fixed teaching example. */
    int greedy_cost = 0, greedy_value = 0, greedy_count = 0;
    remaining = budget;
    for (int i = 0; i < BOOKS; ++i) {
        if (books[i].price <= remaining) {
            greedy_choices[i] = true;
            remaining -= books[i].price;
            greedy_cost += books[i].price;
            greedy_value += books[i].demand;
            ++greedy_count;
        }
    }

    AcquisitionResult greedy = greedy_acquisition(books, BOOKS, budget);
    AcquisitionResult divide = dc_acquisition(books, BOOKS, budget);
    if (divide.value != dp[BOOKS][budget] ||
        greedy.value != greedy_value ||
        greedy.selected_count != (size_t)greedy_count ||
        optimal_cost > budget || greedy_cost > budget) {
        puts("Demonstration verification failed.");
        return;
    }

    /* Show all capacities divisible by 10 plus the exact user budget.
       Every integer capacity has actually been computed above. */
    for (int b = 0; b <= budget; b += 10)
        shown_budgets[shown_count++] = b;
    if (budget % 10 != 0) shown_budgets[shown_count++] = budget;

    printf("\nDP TABLE | Best total demand at each budget (max %d)\n", budget);
    puts("Each row uses only the books listed so far.");
    puts("DP = max(skip, demand + previous row at remaining budget).");
    for (int i = 0; i <= BOOKS; ++i) {
        if (i == 0) {
            printf("+-----------+");
            for (size_t col = 0; col < shown_count; ++col) printf("-------+");
            putchar('\n');
            printf("| %-9s |", "Books");
            for (size_t col = 0; col < shown_count; ++col)
                printf(" %5d |", shown_budgets[col]);
            putchar('\n');
        }
        printf("+-----------+");
        for (size_t col = 0; col < shown_count; ++col) printf("-------+");
        putchar('\n');
        printf("| %-9s |", row_names[i]);
        for (size_t col = 0; col < shown_count; ++col)
            printf(" %5d |", dp[i][shown_budgets[col]]);
        putchar('\n');
    }
    printf("+-----------+");
    for (size_t col = 0; col < shown_count; ++col) printf("-------+");
    putchar('\n');

    puts("\nBOOK SELECTION | 0 = skip, 1 = buy");
    puts("+-------+-------+--------+--------+---------+");
    printf("| %-5s | %5s | %6s | %6s | %7s |\n",
           "Book", "Price", "Demand", "Greedy", "Optimal");
    puts("+-------+-------+--------+--------+---------+");
    for (int i = 0; i < BOOKS; ++i) {
        printf("| %-5c | %5d | %6d | %6d | %7d |\n",
               'A' + i, books[i].price, books[i].demand,
               greedy_choices[i] ? 1 : 0, optimal_choices[i] ? 1 : 0);
    }
    puts("+-------+-------+--------+--------+---------+");

    puts("\nFINAL COMPARISON");
    puts("+----------------------+-------+-----------+--------+--------+");
    printf("| %-20s | %5s | %9s | %6s | %6s |\n",
           "Method", "Books", "Cost", "Demand", "Left");
    puts("+----------------------+-------+-----------+--------+--------+");
    printf("| %-20s | %5d | %9d | %6d | %6d |\n",
           "Greedy", greedy_count, greedy_cost, greedy.value, budget - greedy_cost);
    printf("| %-20s | %5d | %9d | %6d | %6d |\n",
           "0/1 knapsack", optimal_count, optimal_cost, divide.value, budget - optimal_cost);
    puts("+----------------------+-------+-----------+--------+--------+");

    show_acquisition_timings("D&C verification", greedy.elapsed_seconds, divide.elapsed_seconds);
    printf("D&C verifies the optimal demand: %d\n", divide.value);
    puts("");
    menu_border(72);
    menu_line(72, "0/1 KNAPSACK | Worked calculations");
    menu_border(72);
    char calculation[128];
    snprintf(calculation, sizeof(calculation),
             "Greedy demand: %d*60 + %d*100 + %d*120 = %d",
             greedy_choices[0], greedy_choices[1], greedy_choices[2], greedy.value);
    menu_line(72, calculation);
    snprintf(calculation, sizeof(calculation),
             "Optimal demand: %d*60 + %d*100 + %d*120 = %d",
             optimal_choices[0], optimal_choices[1], optimal_choices[2], divide.value);
    menu_line(72, calculation);
    snprintf(calculation, sizeof(calculation),
             "Optimal cost: %d*10 + %d*20 + %d*30 = %d (budget %d)",
             optimal_choices[0], optimal_choices[1], optimal_choices[2], optimal_cost, budget);
    menu_line(72, calculation);
    menu_border(72);
    menu_line(72, "DP[i][b] = max(DP[i-1][b], demand + DP[i-1][b-price]) if it fits.");
    if (books[BOOKS - 1].price <= budget) {
        snprintf(calculation, sizeof(calculation),
                 "DP[3][%d] = max(%d, %d + %d) = %d",
                 budget, dp[2][budget], books[2].demand,
                 dp[2][budget - books[2].price], dp[3][budget]);
    } else {
        snprintf(calculation, sizeof(calculation),
                 "DP[3][%d] = DP[2][%d] = %d (book C does not fit)",
                 budget, budget, dp[3][budget]);
    }
    menu_line(72, calculation);
    menu_border(72);
    show_dcg_formulas(books, BOOKS, budget, false, greedy, divide);
    puts("The demonstration uses a full DP table for teaching; the benchmark");
    puts("uses the existing memory-efficient divide-and-conquer solver.");
}

/* Summarize selections in the original CSV order. Using the original
   item numbers avoids confusing identical prices/demands after sorting. */
static bool acquisition_selection_cost(const AcquisitionItem *items, size_t count,
                                       const bool *selected, int budget,
                                       AcquisitionResult result, int *cost)
{
    int total_cost = 0, total_demand = 0;
    size_t selected_count = 0;
    for (size_t i = 0; i < count; ++i) {
        if (!selected[i]) continue;
        if (items[i].price > budget - total_cost ||
            items[i].demand > INT_MAX - total_demand) return false;
        total_cost += items[i].price;
        total_demand += items[i].demand;
        ++selected_count;
    }
    *cost = total_cost;
    return total_demand == result.value && selected_count == result.selected_count;
}

static void show_dcg_selections(const AcquisitionItem *items, size_t count,
                                const bool *greedy_chosen, const bool *dc_chosen)
{
    size_t total = 0, shown = 0, index = 0;
    for (size_t i = 0; i < count; ++i)
        if (greedy_chosen[i] || dc_chosen[i]) ++total;

    puts("\nSELECTED BOOKS | 1 = chosen, 0 = skipped");
    puts("Book numbers refer to the original acquisition dataset rows.");
    if (total == 0) {
        puts("No books selected by either algorithm.");
        return;
    }

    while (shown < total) {
        size_t rows = 0;
        puts("+----------+------------+------------+----------+----------+");
        printf("| %-8s | %10s | %10s | %8s | %8s |\n",
               "Book #", "Price", "Demand", "Greedy", "D&C");
        puts("+----------+------------+------------+----------+----------+");
        while (index < count && rows < 20) {
            size_t i = index++;
            if (!greedy_chosen[i] && !dc_chosen[i]) continue;
            printf("| %8zu | %10d | %10d | %8d | %8d |\n",
                   i + 1, items[i].price, items[i].demand,
                   greedy_chosen[i] ? 1 : 0, dc_chosen[i] ? 1 : 0);
            ++rows;
            ++shown;
        }
        puts("+----------+------------+------------+----------+----------+");
        printf("Selected rows shown: %zu of %zu (books skipped by both are omitted).\n",
               shown, total);
        if (shown < total && read_int("1 Next selected page, 0 Continue to formulas: ") != 1)
            break;
    }
}

static void dcg_demo(void)
{
    AcquisitionItem items[1000] = {{10, 60}, {20, 100}, {30, 120}};
    const char *kind = "counterexample";
    int count = 3, seed = 0, budget = 50;
    int choice, page, original_budget;
    bool custom_budget = false;
    bool greedy_chosen[1000], dc_chosen[1000];

    puts("");
    menu_border(58);
    menu_line(58, "ACQUISITION DATASETS (candidate books)");
    menu_border(58);
    menu_line(58, "1 Built-in 3-book counterexample");
    menu_line(58, "2 Load benchmark random books");
    menu_line(58, "3 Load benchmark correlated books (demand = price + 10)");
    menu_line(58, "4 View the complete acquisition CSV");
    menu_line(58, "5 0/1 knapsack demonstration (choose your budget)");
    menu_line(58, "6 Use custom budget with example or benchmark books");
    menu_line(58, "0 Back");
    menu_border(58);
    choice = read_int("Choose a case: ");
    if (choice == 0 || choice == INT_MIN) return;
    if (choice == 4) {
        view_benchmark_csv("results/dataset_acquisition_items.csv");
        return;
    }
    if (choice == 5) {
        knapsack_demo();
        return;
    }
    if (choice == 6) {
        custom_budget = true;
        puts("");
        menu_border(46);
        menu_line(46, "CUSTOM BUDGET | Choose candidate books");
        menu_border(46);
        menu_line(46, "1 Built-in 3-book counterexample");
        menu_line(46, "2 Load benchmark random books");
        menu_line(46, "3 Load benchmark correlated books");
        menu_line(46, "0 Back");
        menu_border(46);
        choice = read_int("Choose dataset: ");
        if (choice == 0 || choice == INT_MIN) return;
        if (choice < 1 || choice > 3) {
            puts("Invalid dataset choice.");
            return;
        }
    }
    if (choice == 2 || choice == 3) {
        kind = choice == 2 ? "random" : "correlated";
        count = read_int("Number of candidate books (10, 100, 1000): ");
        if (count != 10 && count != 100 && count != 1000) {
            puts("Choose 10, 100, or 1000.");
            return;
        }
        seed = read_int("Benchmark trial (1-5): ");
        if (seed < 1 || seed > 5) {
            puts("Choose a trial from 1 to 5.");
            return;
        }
        seed *= 7919;
        if (!load_dcg_case(kind, count, seed, items, &budget)) {
            puts("Could not load the exact benchmark case. Run option 13 first.");
            return;
        }
    } else if (choice != 1) {
        puts("Invalid choice.");
        return;
    }

    original_budget = budget;
    if (custom_budget) {
        int total_price = 0;
        for (int i = 0; i < count; ++i) total_price += items[i].price;
        printf("Original benchmark/example budget: %d\n", original_budget);
        printf("Price of all candidate books: %d\n", total_price);
        budget = read_int("Enter your own budget (0 to total price): ");
        if (budget < 0 || budget > total_price) {
            puts("Invalid budget. Enter a value from 0 to the total price.");
            return;
        }
        puts("This custom experiment will not replace the saved benchmark results.");
    }

    printf("\nACQUISITION DATASET | Case: %s | Books: %d | Seed: %d | Budget: %d\n",
           kind, count, seed, budget);
    puts("Demand is a simulated score for expected interest, not copies available.");
    puts("Each candidate book can be purchased at most once.");
    for (int start = 0; start < count; start += 20) {
        int end = start + 20 < count ? start + 20 : count;
        puts("+----------+------------+------------+");
        printf("| %-8s | %10s | %10s |\n", "Book", "Price", "Demand");
        puts("+----------+------------+------------+");
        for (int i = start; i < end; ++i) {
            printf("| %8d | %10d | %10d |\n", i + 1, items[i].price, items[i].demand);
        }
        puts("+----------+------------+------------+");
        printf("Showing books %d-%d of %d.\n", start + 1, end, count);
        if (end < count) {
            page = read_int("1 Next 20 books, 0 Run acquisition comparison: ");
            if (page != 1) break;
        }
    }

    AcquisitionResult greedy, dc;
    int greedy_cost, dc_cost;
    if (!greedy_acquisition_selected(items, (size_t)count, budget, greedy_chosen, &greedy) ||
        !dc_acquisition_selected(items, (size_t)count, budget, dc_chosen, &dc) ||
        !acquisition_selection_cost(items, (size_t)count, greedy_chosen,
                                    budget, greedy, &greedy_cost) ||
        !acquisition_selection_cost(items, (size_t)count, dc_chosen,
                                    budget, dc, &dc_cost)) {
        puts("Acquisition could not generate or verify the selected books.");
        return;
    }
    double gap = dc.value > 0 ? 100.0 * (dc.value - greedy.value) / dc.value : 0.0;
    puts(custom_budget ? "\nACQUISITION COMPARISON (custom experiment)"
                       : "\nACQUISITION COMPARISON (one benchmark trial)");
    puts("+----------------------+------------+------------+--------+------------+");
    printf("| %-20s | %10s | %10s | %6s | %10s |\n",
           "Method", "Demand", "Total cost", "Books", "Remaining");
    puts("+----------------------+------------+------------+--------+------------+");
    printf("| %-20s | %10d | %10d | %6zu | %10d |\n",
           "Greedy", greedy.value, greedy_cost, greedy.selected_count, budget - greedy_cost);
    printf("| %-20s | %10d | %10d | %6zu | %10d |\n",
           "Divide-and-conquer", dc.value, dc_cost, dc.selected_count, budget - dc_cost);
    puts("+----------------------+------------+------------+--------+------------+");
    char difference[32], gap_text[32];
    snprintf(difference, sizeof(difference), "%d", dc.value - greedy.value);
    snprintf(gap_text, sizeof(gap_text), "%.4f%%", gap);
    metric_border();
    metric_row("Demand difference", difference);
    metric_row("Optimality gap", gap_text);
    metric_border();
    show_acquisition_timings("Divide-and-conquer", greedy.elapsed_seconds, dc.elapsed_seconds);
    show_dcg_selections(items, (size_t)count, greedy_chosen, dc_chosen);
    show_dcg_formulas(items, (size_t)count, budget,
                      !custom_budget && (choice == 2 || choice == 3), greedy, dc);
    puts(custom_budget ? "Custom budget is separate from the original benchmark averages."
                       : "Benchmark summaries average five trials per size and case.");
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
        clock_t ticks = 0;
        double elapsed;
        size_t i;

        /* Only the ID sort is timed; price sort prepares scrambled input. */
        for (i = 0; i < rounds; ++i) {
            clock_t start;
            if (!catalog_sort(catalog, BOOK_FIELD_PRICE, SORT_QUICK, &ctx)) return -1.0;
            start = clock();
            if (!catalog_sort(catalog, BOOK_FIELD_ID, SORT_QUICK, &ctx)) return -1.0;
            ticks += clock() - start;
        }
        elapsed = (double)ticks / CLOCKS_PER_SEC;
        if (elapsed >= MIN_MEASURE_SECONDS || rounds >= 1000000u) {
            return elapsed / (double)rounds;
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

    char value[64];
    printf("\nSEARCH COSTS | %zu books\n", n);
    metric_border();
    metric_row("Metric", "CPU time (ms / us)");
    metric_border();
    metric_time_pair("One sort by ID", sort_cost);
    metric_time_pair("One linear search", linear_cost);
    metric_time_pair("One binary search", binary_cost);
    metric_border();
    if (linear_cost > binary_cost) {
        snprintf(value, sizeof(value), "About %.0f searches", sort_cost / (linear_cost - binary_cost));
        metric_row("Break-even", value);
    } else {
        metric_row("Break-even", "None (binary not faster)");
    }
    metric_border();
    printf("\nESTIMATED COSTS | %d searches\n", queries);
    metric_border();
    metric_row("Strategy", "CPU time (ms / us)");
    metric_border();
    metric_time_pair("Linear only", linear_cost * queries);
    if (catalog_sorted_field(catalog) == BOOK_FIELD_ID) {
        metric_time_pair("Binary (already sorted)", binary_cost * queries);
    } else {
        metric_time_pair("Sort + binary", sort_cost + binary_cost * queries);
    }
    metric_border();
    metric_row("Recommended", strategy == SEARCH_LINEAR ? "Linear search" : "Binary search");
    metric_row("Needs sort", needs_sort ? "Yes (option 7, ID)" : "No");
    metric_border();
}

static void defense_evidence_menu(void)
{
    menu_border(54);
    menu_line(54, "PRESENTATION BENCHMARK EVIDENCE");
    menu_border(54);
    menu_line(54, "1 Current saved results (all slide comparisons)");
    menu_line(54, "2 Why 0.75 hashing? Formula and measured probes");
    menu_line(54, "3 Original slide numbers (historical reference)");
    menu_line(54, "0 Back");
    menu_border(54);
    switch (read_int("Choose evidence: ")) {
        case 1: benchmark_show_defense_evidence(); break;
        case 2: benchmark_show_hash_explanation(); break;
        case 3: benchmark_show_presentation_reference(); break;
        case 0: break;
        default: puts("Invalid evidence choice."); break;
    }
}

static void edge_case_menu(void)
{
    menu_border(52);
    menu_line(52, "EDGE CASE DEMONSTRATION");
    menu_border(52);
    menu_line(52, "1 Sorting: empty, single, sorted, reverse, ties");
    menu_line(52, "2 Catalog, validation and searching");
    menu_line(52, "3 Hashing: collisions, tombstones, full table");
    menu_line(52, "4 DCG: zero, insufficient, negative budgets");
    menu_line(52, "5 Run all edge cases");
    menu_line(52, "0 Back");
    menu_border(52);
    int choice = read_int("Choose an example group: ");
    if (choice == 0) return;
    if (choice < EDGE_SORTING || choice > EDGE_ALL) {
        puts("Invalid edge case choice.");
        return;
    }
    (void)edge_cases_run((EdgeCaseGroup)choice);
}

/* Read the saved report rather than invoking shell commands from the app. */
static void view_test_report(void)
{
    FILE *report = fopen("results/test_report.txt", "r");
    char line[512];
    if (report == NULL) {
        puts("No saved test report. Run 'make test' from the project root.");
        return;
    }
    puts("\nLAST SAVED AUTOMATED TEST REPORT");
    puts("This is the last test run, not a new run. Run make test to refresh it.");
    while (fgets(line, sizeof(line), report) != NULL)
        fputs(line, stdout);
    if (ferror(report)) puts("\nCould not finish reading the test report.");
    fclose(report);
}

int main(int argc, char *argv[])
{
    if (argc == 2 && strcmp(argv[1], "--edge-cases") == 0)
        return edge_cases_run(EDGE_ALL) ? EXIT_SUCCESS : EXIT_FAILURE;
    if (argc != 1) {
        fprintf(stderr, "Usage: %s [--edge-cases]\n", argv[0]);
        return EXIT_FAILURE;
    }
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
            case 1: {
                int count = read_int("How many books (1-10000): ");
                if (count < 1 || count > 10000) {
                    puts("Enter a number from 1 to 10000.");
                    break;
                }
                if (!catalog_generate_random(catalog, (size_t)count, 2026u)) {
                    puts("Random generation failed.");
                } else {
                    printf("Generated %zu repeatable records (seed 2026).\n", catalog_size(catalog));
                    puts("Use option 3 to save them to CSV or option 4 to view them.");
                }
                break;
            }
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
            case 13:
                if (!benchmark_run_all()) puts("Benchmark failed; check messages above.");
                break;
            case 14:
                benchmark_dataset_menu(catalog);
                break;
            case 15:
                defense_evidence_menu();
                break;
            case 16:
                edge_case_menu();
                break;
            case 17:
                view_test_report();
                break;
            default:
                puts("Invalid choice.");
                break;
        }
    }

    catalog_destroy(catalog);
    return EXIT_SUCCESS;
}
