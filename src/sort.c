#include "sort.h"

#include <stdlib.h>
#include <string.h>
#include <time.h>

/*
 * Field comparator.
 * Best/Average/Worst: Θ(1) for one comparator call.
 * Space: Θ(1). No recursion; recurrence T(n)=Θ(1).
 */
static int compare_books(const Book *left,
                         const Book *right,
                         BookField field,
                         CmpCtx *ctx)
{
    int result;

    if (ctx != NULL) {
        ++ctx->comparisons;
    }

    switch (field) {
        case BOOK_FIELD_ID:
            result = (left->book_id > right->book_id)
                   - (left->book_id < right->book_id);
            break;
        case BOOK_FIELD_ISBN:
            result = strcmp(left->isbn, right->isbn);
            break;
        case BOOK_FIELD_TITLE:
            result = strcmp(left->title, right->title);
            break;
        case BOOK_FIELD_AUTHOR:
            result = strcmp(left->author, right->author);
            break;
        case BOOK_FIELD_YEAR:
            result = (left->year > right->year)
                   - (left->year < right->year);
            break;
        case BOOK_FIELD_PRICE:
            if (left->price < right->price) {
                result = -1;
            } else if (left->price > right->price) {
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

static void move_book(Book *destination,
                      const Book *source,
                      CmpCtx *ctx)
{
    *destination = *source;
    if (ctx != NULL) {
        ++ctx->swaps_or_moves;
    }
}

static void swap_books(Book *left, Book *right, CmpCtx *ctx)
{
    Book temporary = *left;

    *left = *right;
    *right = temporary;
    if (ctx != NULL) {
        ++ctx->swaps;
        ctx->swaps_or_moves += 3;
    }
}

/*
 * Insertion sort.
 * Best: Ω(n), Θ(n) when already sorted.
 * Average: Θ(n^2).
 * Worst: Θ(n^2) for reverse-sorted input.
 * Space: Θ(1) auxiliary; no recursion.
 */
static void insertion_sort(Book *array,
                           size_t length,
                           BookField field,
                           CmpCtx *ctx)
{
    size_t i;

    for (i = 1; i < length; ++i) {
        Book key = array[i];
        size_t j = i;

        /* Counting key assignment as one element move. */
        if (ctx != NULL) {
            ++ctx->swaps_or_moves;
        }

        while (j > 0
               && compare_books(&key, &array[j - 1], field, ctx) < 0) {
            move_book(&array[j], &array[j - 1], ctx);
            --j;
        }
        move_book(&array[j], &key, ctx);
    }
}

/*
 * Bottom-up iterative merge sort.
 * Best/Average/Worst: Θ(n log n).
 * Ω(n) for n > 1? Merging levels still visit n entries, so Ω(n log n).
 * Space: Θ(n) auxiliary + Θ(1) stack.
 * Recurrence (mathematical form): T(n)=2T(n/2)+Θ(n), T(1)=Θ(1).
 */
static void iterative_merge_sort(Book *array,
                                 size_t length,
                                 BookField field,
                                 Book *buffer,
                                 CmpCtx *ctx)
{
    size_t width;

    for (width = 1; width < length; width *= 2) {
        size_t left;

        for (left = 0; left < length; left += width * 2) {
            size_t middle = left + width;
            size_t right;
            size_t i;
            size_t j;

            if (middle > length) {
                middle = length;
            }
            right = left + width * 2;
            if (right > length) {
                right = length;
            }

            i = left;
            j = middle;

            /* Copy this merge range to buffer once. */
            for (i = left; i < right; ++i) {
                move_book(&buffer[i], &array[i], ctx);
            }

            i = left;
            j = middle;
            {
                size_t output;
                for (output = left; output < right; ++output) {
                    if (i < middle
                        && (j >= right
                            || compare_books(&buffer[i], &buffer[j], field, ctx) <= 0)) {
                        move_book(&array[output], &buffer[i], ctx);
                        ++i;
                    } else {
                        move_book(&array[output], &buffer[j], ctx);
                        ++j;
                    }
                }
            }
        }
    }
}

/*
 * Recursive merge helper.
 * Best/Average/Worst: Θ(n log n).
 * Space: Θ(n) auxiliary buffer + Θ(log n) recursion stack.
 * Recurrence: T(n)=2T(n/2)+Θ(n), T(1)=Θ(1).
 */
static void recursive_merge(Book *array,
                            size_t left,
                            size_t right,
                            BookField field,
                            Book *buffer,
                            CmpCtx *ctx)
{
    size_t middle;
    size_t i;
    size_t j;
    size_t output;

    if (right - left <= 1) {
        return;
    }

    middle = left + (right - left) / 2;
    recursive_merge(array, left, middle, field, buffer, ctx);
    recursive_merge(array, middle, right, field, buffer, ctx);

    for (i = left; i < right; ++i) {
        move_book(&buffer[i], &array[i], ctx);
    }

    i = left;
    j = middle;
    for (output = left; output < right; ++output) {
        if (i < middle
            && (j >= right
                || compare_books(&buffer[i], &buffer[j], field, ctx) <= 0)) {
            move_book(&array[output], &buffer[i], ctx);
            ++i;
        } else {
            move_book(&array[output], &buffer[j], ctx);
            ++j;
        }
    }
}

static void recursive_merge_sort(Book *array,
                                 size_t length,
                                 BookField field,
                                 Book *buffer,
                                 CmpCtx *ctx)
{
    recursive_merge(array, 0, length, field, buffer, ctx);
}

/*
 * Heap sort.
 * Best: Ω(n) during heap construction plus heap extraction.
 * Average: Θ(n log n).
 * Worst: Θ(n log n).
 * Space: Θ(1) auxiliary; no recursion.
 */
static void heap_sift_down(Book *array,
                           size_t length,
                           size_t root,
                           BookField field,
                           CmpCtx *ctx)
{
    for (;;) {
        size_t largest = root;
        size_t left = root * 2 + 1;
        size_t right = left + 1;

        if (left < length
            && compare_books(&array[left], &array[largest], field, ctx) > 0) {
            largest = left;
        }
        if (right < length
            && compare_books(&array[right], &array[largest], field, ctx) > 0) {
            largest = right;
        }
        if (largest == root) {
            break;
        }
        swap_books(&array[root], &array[largest], ctx);
        root = largest;
    }
}

static void heap_sort(Book *array,
                      size_t length,
                      BookField field,
                      CmpCtx *ctx)
{
    size_t i;

    if (length < 2) {
        return;
    }

    for (i = length / 2; i > 0; --i) {
        heap_sift_down(array, length, i - 1, field, ctx);
    }

    for (i = length - 1; i > 0; --i) {
        swap_books(&array[0], &array[i], ctx);
        heap_sift_down(array, i, 0, field, ctx);
    }
}

static const Book *median_of_three(const Book *a,
                                   const Book *b,
                                   const Book *c,
                                   BookField field,
                                   CmpCtx *ctx)
{
    if (compare_books(a, b, field, ctx) < 0) {
        if (compare_books(b, c, field, ctx) < 0) {
            return b;
        }
        if (compare_books(a, c, field, ctx) < 0) {
            return c;
        }
        return a;
    }

    if (compare_books(a, c, field, ctx) < 0) {
        return a;
    }
    if (compare_books(b, c, field, ctx) < 0) {
        return c;
    }
    return b;
}

static size_t quick_partition(Book *array,
                              size_t low,
                              size_t high,
                              BookField field,
                              CmpCtx *ctx)
{
    size_t middle = low + (high - low) / 2;
    const Book *median;
    Book pivot;
    size_t i;
    size_t j;

    median = median_of_three(&array[low], &array[middle], &array[high],
                             field, ctx);

    if (median == &array[low]) {
        swap_books(&array[low], &array[high], ctx);
    } else if (median == &array[middle]) {
        swap_books(&array[middle], &array[high], ctx);
    }

    move_book(&pivot, &array[high], ctx);

    i = low;
    for (j = low; j < high; ++j) {
        if (compare_books(&array[j], &pivot, field, ctx) <= 0) {
            if (i != j) {
                swap_books(&array[i], &array[j], ctx);
            }
            ++i;
        }
    }
    if (i != high) {
        swap_books(&array[i], &array[high], ctx);
    }
    return i;
}

/*
 * Quick sort with median-of-three pivot and smaller-side recursion.
 * The larger partition is processed iteratively.
 * Best: Ω(n log n), Θ(n log n) for balanced partitions.
 * Average: Θ(n log n).
 * Worst: Θ(n^2) for adversarial/degenerate partitions.
 * Space: Θ(log n) worst stack with smaller-side recursion; Θ(n) in worst
 * theoretical stack before this tail strategy, but this strategy is Θ(log n).
 * Recurrence: T(n)=T(s)+T(n-s-1)+Θ(n), with T(1)=Θ(1).
 * Typical recurrence: T(n)=2T(n/2)+Θ(n).
 */
static void quick_sort(Book *array,
                       size_t low,
                       size_t high,
                       BookField field,
                       CmpCtx *ctx)
{
    while (low < high) {
        size_t partition = quick_partition(array, low, high, field, ctx);

        if (partition - low < high - partition) {
            if (partition > low) {
                quick_sort(array, low, partition - 1, field, ctx);
            }
            low = partition + 1;
        } else {
            if (partition < high) {
                quick_sort(array, partition + 1, high, field, ctx);
            }
            if (partition == 0) {
                break;
            }
            high = partition - 1;
        }
    }
}

bool sort_books(Book *array,
                size_t length,
                BookField field,
                SortAlgorithm algorithm,
                CmpCtx *ctx)
{
    clock_t start;
    clock_t finish;
    Book *merge_buffer = NULL;

    if (array == NULL && length != 0) {
        if (ctx != NULL) {
            ctx->comparisons = 0;
            ctx->swaps_or_moves = 0;
            ctx->swaps = 0;
            ctx->elapsed_seconds = 0.0;
        }
        return false;
    }
    if (field < BOOK_FIELD_ID || field > BOOK_FIELD_PRICE
        || algorithm < SORT_INSERTION || algorithm > SORT_QUICK) {
        if (ctx != NULL) {
            ctx->comparisons = 0;
            ctx->swaps_or_moves = 0;
            ctx->swaps = 0;
            ctx->elapsed_seconds = 0.0;
        }
        return false;
    }

    if (ctx != NULL) {
        ctx->comparisons = 0;
        ctx->swaps_or_moves = 0;
        ctx->swaps = 0;
        ctx->elapsed_seconds = 0.0;
    }

    start = clock();

    if (length < 2) {
        finish = clock();
        if (ctx != NULL) {
            ctx->elapsed_seconds =
                (double)(finish - start) / (double)CLOCKS_PER_SEC;
        }
        return true;
    }

    if (algorithm == SORT_MERGE_RECURSIVE
        || algorithm == SORT_MERGE_ITERATIVE) {
        merge_buffer = (Book *)malloc(length * sizeof(*merge_buffer));
        if (merge_buffer == NULL) {
            finish = clock();
            if (ctx != NULL) {
                ctx->elapsed_seconds =
                    (double)(finish - start) / (double)CLOCKS_PER_SEC;
            }
            return false;
        }
    }

    switch (algorithm) {
        case SORT_INSERTION:
            insertion_sort(array, length, field, ctx);
            break;
        case SORT_MERGE_RECURSIVE:
            recursive_merge_sort(array, length, field, merge_buffer, ctx);
            break;
        case SORT_MERGE_ITERATIVE:
            iterative_merge_sort(array, length, field, merge_buffer, ctx);
            break;
        case SORT_HEAP:
            heap_sort(array, length, field, ctx);
            break;
        case SORT_QUICK:
            quick_sort(array, 0, length - 1, field, ctx);
            break;
        default:
            free(merge_buffer);
            finish = clock();
            if (ctx != NULL) {
                ctx->elapsed_seconds =
                    (double)(finish - start) / (double)CLOCKS_PER_SEC;
            }
            return false;
    }

    free(merge_buffer);
    finish = clock();
    if (ctx != NULL) {
        ctx->elapsed_seconds =
            (double)(finish - start) / (double)CLOCKS_PER_SEC;
    }
    return true;
}
