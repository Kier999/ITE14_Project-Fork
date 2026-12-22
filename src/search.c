#include "engine.h"

#include <stdint.h>
#include <math.h>
#include <string.h>

/*
 * Key comparator for linear and binary search.
 * Best: Θ(1).
 * Average/Worst: Θ(1) for each call.
 * Space: Θ(1). The functions do not recurse except in binary recursive search.
 */
static int reset_comparison_ctx(CmpCtx *ctx)
{
    if (ctx != NULL) {
        ctx->comparisons = 0;
        return 1;
    }
    return 0;
}

static int compare_key(const Book *book,
                        BookField field,
                        SearchKey key,
                        CmpCtx *ctx)
{
    int result;

    if (ctx != NULL) {
        ++ctx->comparisons;
    }

    switch (field) {
        case BOOK_FIELD_ID:
            result = (book->book_id > key.integer_value)
                   - (book->book_id < key.integer_value);
            break;
        case BOOK_FIELD_ISBN:
            result = strcmp(book->isbn,
                            key.text_value == NULL ? "" : key.text_value);
            break;
        case BOOK_FIELD_TITLE:
            result = strcmp(book->title,
                            key.text_value == NULL ? "" : key.text_value);
            break;
        case BOOK_FIELD_AUTHOR:
            result = strcmp(book->author,
                            key.text_value == NULL ? "" : key.text_value);
            break;
        case BOOK_FIELD_YEAR:
            result = (book->year > key.integer_value)
                   - (book->year < key.integer_value);
            break;
        case BOOK_FIELD_PRICE:
            if (book->price < key.double_value) {
                result = -1;
            } else if (book->price > key.double_value) {
                result = 1;
            } else {
                result = 0;
            }
            break;
        default:
            result = 0;
            break;
    }
    return result;
}

static bool valid_search_field(BookField field)
{
    return field == BOOK_FIELD_ID
        || field == BOOK_FIELD_ISBN
        || field == BOOK_FIELD_TITLE
        || field == BOOK_FIELD_AUTHOR
        || field == BOOK_FIELD_YEAR
        || field == BOOK_FIELD_PRICE;
}

static bool valid_search_key(BookField field, SearchKey key)
{
    if (!valid_search_field(field)) {
        return false;
    }
    if (field == BOOK_FIELD_ISBN
        || field == BOOK_FIELD_TITLE
        || field == BOOK_FIELD_AUTHOR) {
        return key.text_value != NULL;
    }
    return field != BOOK_FIELD_PRICE || isfinite(key.double_value);
}

/*
 * Linear search.
 * Best: Ω(1), Θ(1) for a match at the first element.
 * Average: Θ(n).
 * Worst: Θ(n) for a missing key or a match at the last element.
 * Space: Θ(1). No recurrence.
 */
const Book *catalog_linear_search(const Catalog *catalog,
                                  BookField field,
                                  SearchKey key,
                                  CmpCtx *ctx)
{
    const Book *array;
    size_t length;
    size_t i;

    (void)reset_comparison_ctx(ctx);
    if (catalog == NULL
        || !valid_search_key(field, key)) {
        return NULL;
    }

    array = catalog_data(catalog);
    length = catalog_size(catalog);
    if (array == NULL) {
        return NULL;
    }

    for (i = 0; i < length; ++i) {
        if (compare_key(&array[i], field, key, ctx) == 0) {
            return &array[i];
        }
    }
    return NULL;
}

/*
 * Iterative binary search.
 * Best: Ω(1); for this first-match algorithm, most paths still shrink the range to a boundary.
 * Average: Θ(log n).
 * Worst: Θ(log n) for missing keys or duplicate-heavy searches.
 * Space: Θ(1). No recurrence.
 */
const Book *catalog_binary_search_iterative(const Catalog *catalog,
                                            BookField field,
                                            SearchKey key,
                                            CmpCtx *ctx)
{
    const Book *array;
    size_t length;
    size_t low;
    size_t high;
    size_t first;

    (void)reset_comparison_ctx(ctx);
    if (catalog == NULL
        || !valid_search_key(field, key)
        || catalog_sorted_field(catalog) != field) {
        return NULL;
    }

    array = catalog_data(catalog);
    length = catalog_size(catalog);
    if (array == NULL) {
        return NULL;
    }

    low = 0;
    high = length;
    first = length;

    while (low < high) {
        size_t middle = low + (high - low) / 2;
        int comparison = compare_key(&array[middle], field, key, ctx);

        if (comparison >= 0) {
            if (comparison == 0) {
                first = middle;
            }
            if (middle == 0) {
                break;
            }
            high = middle;
        } else {
            low = middle + 1;
        }
    }

    return first == length ? NULL : &array[first];
}

static const Book *binary_search_recursive_range(const Book *array,
                                                  size_t low,
                                                  size_t high,
                                                  BookField field,
                                                  SearchKey key,
                                                  CmpCtx *ctx,
                                                  size_t *first)
{
    size_t middle;
    int comparison;

    if (low >= high) {
        return *first == SIZE_MAX ? NULL : &array[*first];
    }

    middle = low + (high - low) / 2;
    comparison = compare_key(&array[middle], field, key, ctx);

    if (comparison >= 0) {
        if (comparison == 0) {
            if (*first == SIZE_MAX || middle < *first) {
                *first = middle;
            }
        }
        if (middle == 0) {
            return *first == SIZE_MAX ? NULL : &array[*first];
        }
        return binary_search_recursive_range(array, low, middle, field,
                                             key, ctx, first);
    }

    return binary_search_recursive_range(array, middle + 1, high, field,
                                         key, ctx, first);
}

/*
 * Recursive binary search.
 * Best: Ω(1); for this first-match algorithm, most paths still shrink the range to a boundary.
 * Average: Θ(log n).
 * Worst: Θ(log n). Duplicates continue in the left half.
 * Space: Θ(log n) recursion stack.
 * Recurrence: T(n)=T(n/2)+Θ(1), T(1)=Θ(1).
 * T(n)=Θ(log n).
 */
const Book *catalog_binary_search_recursive(const Catalog *catalog,
                                            BookField field,
                                            SearchKey key,
                                            CmpCtx *ctx)
{
    const Book *array;
    size_t length;
    size_t first = SIZE_MAX;

    (void)reset_comparison_ctx(ctx);
    if (catalog == NULL
        || !valid_search_key(field, key)
        || catalog_sorted_field(catalog) != field) {
        return NULL;
    }

    array = catalog_data(catalog);
    length = catalog_size(catalog);
    if (array == NULL) {
        return NULL;
    }

    return binary_search_recursive_range(array, 0, length, field,
                                         key, ctx, &first);
}

/*
 * Runtime strategy recommendation.
 * Best/Average/Worst: Θ(1), because no benchmark search or sort is executed.
 * Space: Θ(1).
 */
SearchStrategy catalog_decide_search(const Catalog *catalog,
                                     BookField field,
                                     size_t expected_queries,
                                     const SearchBenchmark *benchmark,
                                     bool iterative,
                                     bool *needs_sort)
{
    double linear_cost;
    double binary_cost;

    if (needs_sort != NULL) {
        *needs_sort = false;
    }

    if (catalog == NULL
        || !valid_search_field(field)
        || benchmark == NULL
        || benchmark->field != field
        || benchmark->catalog_size != catalog_size(catalog)
        || !isfinite(benchmark->linear_cost_per_query)
        || !isfinite(benchmark->binary_cost_per_query)
        || !isfinite(benchmark->sort_cost)
        || benchmark->linear_cost_per_query <= 0.0
        || benchmark->binary_cost_per_query <= 0.0
        || benchmark->sort_cost < 0.0
        || expected_queries == 0) {
        return SEARCH_LINEAR;
    }

    linear_cost = benchmark->linear_cost_per_query
                * (double)expected_queries;

    binary_cost = benchmark->binary_cost_per_query
                * (double)expected_queries;

    if (catalog_sorted_field(catalog) != field) {
        binary_cost += benchmark->sort_cost;
        if (needs_sort != NULL) {
            *needs_sort = true;
        }
    }

    if (binary_cost < linear_cost) {
        return iterative
             ? SEARCH_BINARY_ITERATIVE
             : SEARCH_BINARY_RECURSIVE;
    }

    if (needs_sort != NULL) {
        *needs_sort = false;
    }
    return SEARCH_LINEAR;
}
