#include "sort.h"

#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

static Book make_book(int id,
                      int value,
                      const char *tag)
{
    Book book;

    memset(&book, 0, sizeof(book));
    book.book_id = id;
    snprintf(book.isbn, sizeof(book.isbn), "%s-%04d", tag, id);
    snprintf(book.title, sizeof(book.title), "Title-%04d", value);
    snprintf(book.author, sizeof(book.author), "Author-%04d", value);
    snprintf(book.category, sizeof(book.category), "Category-%04d", value);
    book.year = 1980 + (value % 40);
    book.price = (double)(value % 100) + 0.25;
    book.copies_available = value % 7;
    return book;
}

static int compare_original_id(const void *left, const void *right)
{
    const Book *a = (const Book *)left;
    const Book *b = (const Book *)right;
    return (a->book_id > b->book_id) - (a->book_id < b->book_id);
}

static int compare_original_isbn(const void *left, const void *right)
{
    const Book *a = (const Book *)left;
    const Book *b = (const Book *)right;
    return strcmp(a->isbn, b->isbn);
}

static int compare_field(const Book *left,
                         const Book *right,
                         BookField field)
{
    switch (field) {
        case BOOK_FIELD_ID:
            return (left->book_id > right->book_id)
                 - (left->book_id < right->book_id);
        case BOOK_FIELD_ISBN:
            return strcmp(left->isbn, right->isbn);
        case BOOK_FIELD_TITLE:
            return strcmp(left->title, right->title);
        case BOOK_FIELD_AUTHOR:
            return strcmp(left->author, right->author);
        case BOOK_FIELD_YEAR:
            return (left->year > right->year)
                 - (left->year < right->year);
        case BOOK_FIELD_PRICE:
            if (left->price < right->price) return -1;
            if (left->price > right->price) return 1;
            return 0;
        default:
            return 0;
    }
}

static void verify_sorted(const Book *array,
                          size_t length,
                          BookField field)
{
    size_t i;

    for (i = 1; i < length; ++i) {
        assert(compare_field(&array[i - 1], &array[i], field) <= 0);
    }
}

static void verify_ids(const Book *before,
                       const Book *after,
                       size_t length)
{
    Book *before_sorted;
    Book *after_sorted;

    if (length == 0) {
        return;
    }

    before_sorted = (Book *)malloc(length * sizeof(*before_sorted));
    after_sorted = (Book *)malloc(length * sizeof(*after_sorted));
    assert(before_sorted != NULL);
    assert(after_sorted != NULL);

    memcpy(before_sorted, before, length * sizeof(*before_sorted));
    memcpy(after_sorted, after, length * sizeof(*after_sorted));
    qsort(before_sorted, length, sizeof(*before_sorted), compare_original_id);
    qsort(after_sorted, length, sizeof(*after_sorted), compare_original_id);

    assert(memcmp(before_sorted, after_sorted,
                  length * sizeof(*before_sorted)) == 0);

    free(before_sorted);
    free(after_sorted);
}

static void verify_isbns(const Book *before,
                         const Book *after,
                         size_t length)
{
    Book *before_sorted;
    Book *after_sorted;

    if (length == 0) {
        return;
    }

    before_sorted = (Book *)malloc(length * sizeof(*before_sorted));
    after_sorted = (Book *)malloc(length * sizeof(*after_sorted));
    assert(before_sorted != NULL);
    assert(after_sorted != NULL);

    memcpy(before_sorted, before, length * sizeof(*before_sorted));
    memcpy(after_sorted, after, length * sizeof(*after_sorted));
    qsort(before_sorted, length, sizeof(*before_sorted), compare_original_isbn);
    qsort(after_sorted, length, sizeof(*after_sorted), compare_original_isbn);

    assert(memcmp(before_sorted, after_sorted,
                  length * sizeof(*before_sorted)) == 0);

    free(before_sorted);
    free(after_sorted);
}

static void force_field_equal(Book *array,
                              size_t length,
                              BookField field)
{
    size_t i;

    for (i = 1; i < length; ++i) {
        switch (field) {
            case BOOK_FIELD_ID:
                array[i].book_id = array[0].book_id;
                break;
            case BOOK_FIELD_ISBN:
                strcpy(array[i].isbn, array[0].isbn);
                break;
            case BOOK_FIELD_TITLE:
                strcpy(array[i].title, array[0].title);
                break;
            case BOOK_FIELD_AUTHOR:
                strcpy(array[i].author, array[0].author);
                break;
            case BOOK_FIELD_YEAR:
                array[i].year = array[0].year;
                break;
            case BOOK_FIELD_PRICE:
                array[i].price = array[0].price;
                break;
            default:
                break;
        }
    }
}

static void run_case(size_t length,
                     int pattern,
                     BookField field,
                     SortAlgorithm algorithm)
{
    Book *array;
    Book *copy;
    CmpCtx ctx;
    size_t i;

    array = length == 0 ? NULL : (Book *)malloc(length * sizeof(*array));
    copy = length == 0 ? NULL : (Book *)malloc(length * sizeof(*copy));
    if (length != 0) {
        assert(array != NULL);
        assert(copy != NULL);
    }

    for (i = 0; i < length; ++i) {
        int value;

        if (pattern == 1) {
            value = (int)i;
        } else if (pattern == 2) {
            value = (int)(length - i);
        } else if (pattern == 3) {
            value = (int)((i * 37 + 11) % 101);
        } else {
            value = 50;
        }

        array[i] = make_book((int)i + 1, value, "ISBN");
    }

    if (pattern == 4) {
        force_field_equal(array, length, field);
    }

    if (length != 0) {
        memcpy(copy, array, length * sizeof(*copy));
    }

    ctx.comparisons = 999;
    ctx.swaps_or_moves = 999;
    ctx.swaps = 999;
    ctx.elapsed_seconds = 99.0;

    assert(sort_books(array, length, field, algorithm, &ctx));
    assert(ctx.comparisons != 999);
    assert(ctx.elapsed_seconds >= 0.0);
    assert(ctx.swaps != 999);
    assert(ctx.swaps <= ctx.swaps_or_moves / 3);
    if (algorithm == SORT_INSERTION || algorithm == SORT_MERGE_RECURSIVE ||
        algorithm == SORT_MERGE_ITERATIVE || length < 2) {
        assert(ctx.swaps == 0);
    }
    if (algorithm == SORT_HEAP) {
        assert(ctx.swaps_or_moves == 3 * ctx.swaps);
    }

    verify_sorted(array, length, field);
    if (pattern == 4 && field == BOOK_FIELD_ID) {
        verify_isbns(copy, array, length);
    } else {
        verify_ids(copy, array, length);
    }

    free(copy);
    free(array);
}

int main(void)
{
    static const BookField fields[] = {
        BOOK_FIELD_ID,
        BOOK_FIELD_ISBN,
        BOOK_FIELD_TITLE,
        BOOK_FIELD_AUTHOR,
        BOOK_FIELD_YEAR,
        BOOK_FIELD_PRICE
    };
    static const SortAlgorithm algorithms[] = {
        SORT_INSERTION,
        SORT_MERGE_RECURSIVE,
        SORT_MERGE_ITERATIVE,
        SORT_HEAP,
        SORT_QUICK
    };
    static const size_t sizes[] = {0, 1, 2, 7, 64};
    size_t f;
    size_t a;
    size_t s;
    size_t completed = 0;

    srand((unsigned int)time(NULL));

    for (f = 0; f < sizeof(fields) / sizeof(fields[0]); ++f) {
        for (a = 0; a < sizeof(algorithms) / sizeof(algorithms[0]); ++a) {
            for (s = 0; s < sizeof(sizes) / sizeof(sizes[0]); ++s) {
                run_case(sizes[s], 1, fields[f], algorithms[a]);
                run_case(sizes[s], 2, fields[f], algorithms[a]);
                run_case(sizes[s], 3, fields[f], algorithms[a]);
                run_case(sizes[s], 4, fields[f], algorithms[a]);
                completed += 4;
            }
        }
    }

    printf("  Executed %zu sort combinations (5 algorithms x 6 fields x 5 sizes x 4 patterns).\n",
           completed);
    puts("  Sizes: 0, 1, 2, 7, 64; sorted, reverse, mixed and equal keys.");
    puts("  Verified ordering, preservation of records, timing and reset counters.");
    puts("  Verified swaps: insertion/merge variants have zero swaps; heap moves = 3*swaps.");
    puts("test_sort.c: PASS");
    return 0;
}
