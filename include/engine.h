#ifndef ENGINE_H
#define ENGINE_H

#include <stdbool.h>
#include <stddef.h>

#ifdef __cplusplus
extern "C" {
#endif

/* Fixed-size Book record. */
typedef struct {
    int book_id;
    char isbn[20];
    char title[128];
    char author[128];
    char category[64];
    int year;
    double price;
    int copies_available;
} Book;

/* Complete catalog internals are hidden in engine.c. */
typedef struct Catalog Catalog;

/* Fields supported by sorting and searching. */
typedef enum {
    BOOK_FIELD_NONE = 0,
    BOOK_FIELD_ID,
    BOOK_FIELD_ISBN,
    BOOK_FIELD_TITLE,
    BOOK_FIELD_AUTHOR,
    BOOK_FIELD_YEAR,
    BOOK_FIELD_PRICE
} BookField;

/* Sorting algorithms available to catalog_sort(). */
typedef enum {
    SORT_INSERTION,
    SORT_MERGE_RECURSIVE,
    SORT_MERGE_ITERATIVE,
    SORT_HEAP,
    SORT_QUICK
} SortAlgorithm;

/* Search strategies recommended by catalog_decide_search(). */
typedef enum {
    SEARCH_LINEAR,
    SEARCH_BINARY_ITERATIVE,
    SEARCH_BINARY_RECURSIVE
} SearchStrategy;

/*
 * Measured benchmark costs. Values must come from repeated bench.c
 * measurements and use the same unit (CPU seconds is recommended).
 * linear/binary values are costs per query; sort_cost is a one-time cost.
 * The field and catalog size must match the current catalog.
 */
typedef struct {
    BookField field;
    size_t catalog_size;
    double linear_cost_per_query;
    double binary_cost_per_query;
    double sort_cost;
} SearchBenchmark;

/*
 * comparison and movement statistics.
 * elapsed_seconds is CPU time from clock(), converted to seconds.
 */
typedef struct {
    unsigned long long comparisons;
    unsigned long long swaps_or_moves; /* total record assignments (moves) */
    unsigned long long swaps;          /* exchanges of two array records */
    double elapsed_seconds;
} CmpCtx;

/* Search key: set one member appropriate to the selected field. */
typedef struct {
    int integer_value;
    double double_value;
    const char *text_value;
} SearchKey;

Catalog *catalog_create(void);
void catalog_destroy(Catalog *catalog);

/*
 * Loading replaces existing contents. It rebuilds the hash table and reset
 * the sorted state. Returns false for invalid arguments, I/O/record errors,
 * duplicate IDs/ISBNs, or allocation failure; the original contents remain
 * unchanged on failure.
 */
bool catalog_load_csv(Catalog *catalog, const char *filename);

/* Saves current contents to a CSV file. Returns false on invalid arguments or I/O failure. */
bool catalog_save_csv(const Catalog *catalog, const char *filename);

/*
 * Replaces catalog contents with repeatable pseudo-random records using seed.
 * Returns false for invalid arguments or allocation failure; the original
 * contents remain unchanged on failure.
 */
bool catalog_generate_random(Catalog *catalog, size_t count, unsigned int seed);

/*
 * Appends book after rejecting duplicate book_id or ISBN.
 * Updates the hash table incrementally and invalidates the sorted state.
 * Returns false for invalid arguments, duplicates, or allocation failure.
 */
bool catalog_add(Catalog *catalog, const Book *book);

/*
 * Removes the matching book_id. It swaps the last record over the removed
 * record, deletes the removed ISBN from the hash table with a tombstone,
 * and updates the stored array position of every ISBN whose position moved.
 * Returns false for NULL catalog or no matching ID.
 */
bool catalog_remove_by_id(Catalog *catalog, int book_id);

/* Clears all records and hash-table entries; invalid/NULL catalog is ignored. */
void catalog_clear(Catalog *catalog);

size_t catalog_size(const Catalog *catalog);

/*
 * Returned pointers are read-only and become invalid after any catalog
 * modification, including sorting.
 * catalog_data returns NULL for NULL/empty catalogs.
 */
const Book *catalog_data(const Catalog *catalog);
const Book *catalog_get(const Catalog *catalog, size_t index);

/*
 * Sorts by field using algorithm. Returns false for invalid arguments or
 * allocation failure, leaving contents, sorted state and hash table unchanged.
 * On success, the sorted state is updated and the hash table is rebuilt.
 */
bool catalog_sort(Catalog *catalog,
                  BookField field,
                  SortAlgorithm algorithm,
                  CmpCtx *ctx);

/* Returns current sorted field, or BOOK_FIELD_NONE after non-sorting modifications or for NULL catalog. */
BookField catalog_sorted_field(const Catalog *catalog);

/*
 * Linear search returns the first match, or NULL for invalid input/no match.
 * ctx may be NULL. ctx->comparisons is reset to zero before counting.
 * swaps_or_moves, swaps and elapsed_seconds are not changed.
 */
const Book *catalog_linear_search(const Catalog *catalog,
                                  BookField field,
                                  SearchKey key,
                                  CmpCtx *ctx);

/*
 * Iterative binary search returns the first duplicate match, or NULL for
 * invalid input/no match/incorrect sorted state. ctx may be NULL and its
 * comparisons field is reset to zero before counting.
 */
const Book *catalog_binary_search_iterative(const Catalog *catalog,
                                            BookField field,
                                            SearchKey key,
                                            CmpCtx *ctx);

/*
 * Recursive binary search returns the first duplicate match, or NULL for
 * invalid input/no match/incorrect sorted state. ctx may be NULL and its
 * comparisons field is reset to zero before counting.
 */
const Book *catalog_binary_search_recursive(const Catalog *catalog,
                                            BookField field,
                                            SearchKey key,
                                            CmpCtx *ctx);

/*
 * Recommends only; it performs no search and does not modify catalog.
 * Returns SEARCH_LINEAR for invalid input, unavailable costs, or benchmark
 * field/size mismatch. When binary search wins, needs_sort indicates that
 * sorting is required; sorting cost is excluded if already sorted.
 */
SearchStrategy catalog_decide_search(const Catalog *catalog,
                                     BookField field,
                                     size_t expected_queries,
                                     const SearchBenchmark *benchmark,
                                     bool iterative,
                                     bool *needs_sort);

/* ISBN lookup; returns matching read-only Book or NULL for invalid/no match. ISBN duplicates are rejected. */
const Book *catalog_find_by_isbn(const Catalog *catalog, const char *isbn);

/* Per-lookup statistics (not cumulative). The hash table itself stays private.
   Collisions include occupied nonmatching slots and skipped tombstones. */
typedef struct {
    unsigned long long probes;
    unsigned long long collisions;
    size_t capacity;
    size_t occupied;
    size_t tombstones;
} CatalogHashLookupStats;

const Book *catalog_find_by_isbn_with_stats(const Catalog *catalog,
                                           const char *isbn,
                                           CatalogHashLookupStats *stats);


#ifdef __cplusplus
}
#endif

#endif
