#include "engine.h"

#include <assert.h>
#include <stdio.h>
#include <string.h>

static Book make_book(int id, const char *isbn, int year, double price)
{
    Book book;

    memset(&book, 0, sizeof(book));
    book.book_id = id;
    snprintf(book.isbn, sizeof(book.isbn), "%s", isbn);
    snprintf(book.title, sizeof(book.title), "Title-%d", id);
    snprintf(book.author, sizeof(book.author), "Author");
    snprintf(book.category, sizeof(book.category), "Category");
    book.year = year;
    book.price = price;
    book.copies_available = 1;
    return book;
}

int main(void)
{
    Catalog *catalog = catalog_create();
    CmpCtx ctx;
    SearchKey key;
    const Book *found;

    assert(catalog != NULL);

    key.integer_value = 1;
    ctx.comparisons = 999;
    found = catalog_linear_search(catalog, BOOK_FIELD_ID, key, &ctx);
    assert(found == NULL);
    assert(ctx.comparisons == 0);

    assert(catalog_binary_search_iterative(catalog, BOOK_FIELD_ID, key, &ctx) == NULL);
    assert(ctx.comparisons == 0);
    assert(catalog_binary_search_recursive(catalog, BOOK_FIELD_ID, key, &ctx) == NULL);
    assert(ctx.comparisons == 0);
    printf("  Empty catalog: all three searches return NULL; %llu comparisons.\n",
           ctx.comparisons);

    {
        Book a = make_book(5, "ISBN-5", 2005, 50.0);
        Book b = make_book(2, "ISBN-2", 2002, 20.0);
        Book c = make_book(6, "ISBN-6-DUP", 2005, 50.0);
        Book d = make_book(9, "ISBN-9", 2009, 90.0);

        assert(catalog_add(catalog, &a));
        assert(catalog_add(catalog, &b));
        assert(catalog_add(catalog, &c));
        assert(catalog_add(catalog, &d));

        key.integer_value = 2005;
        ctx.comparisons = 999;
        found = catalog_linear_search(catalog, BOOK_FIELD_YEAR, key, &ctx);
        assert(found != NULL);
        assert(found->isbn[0] != '\0');
        assert(found == catalog_get(catalog, 0));
        assert(ctx.comparisons == 1);
        printf("  Linear match: year %d, %llu comparison(s).\n", found->year, ctx.comparisons);

        /* Binary search must refuse while the catalog is unsorted. */
        assert(catalog_binary_search_iterative(catalog, BOOK_FIELD_YEAR,
                                              key, &ctx) == NULL);
        assert(catalog_binary_search_recursive(catalog, BOOK_FIELD_YEAR,
                                               key, &ctx) == NULL);

        puts("  Unsorted binary lookup: iterative and recursive refused.");
        assert(catalog_sort(catalog, BOOK_FIELD_YEAR, SORT_QUICK, &ctx));

        found = catalog_binary_search_iterative(catalog, BOOK_FIELD_YEAR,
                                                key, &ctx);
        assert(found != NULL);
        assert(found->year == 2005);
        assert(found == catalog_get(catalog, 1));

        found = catalog_binary_search_recursive(catalog, BOOK_FIELD_YEAR,
                                                key, &ctx);
        assert(found != NULL);
        assert(found->year == 2005);
        assert(found == catalog_get(catalog, 1));

        printf("  Sorted duplicate-year lookup: both returned first match, year %d.\n", found->year);
        key.integer_value = 777;
        assert(catalog_linear_search(catalog, BOOK_FIELD_YEAR, key, &ctx) == NULL);
        assert(catalog_binary_search_iterative(catalog, BOOK_FIELD_YEAR,
                                               key, &ctx) == NULL);
        assert(catalog_binary_search_recursive(catalog, BOOK_FIELD_YEAR,
                                               key, &ctx) == NULL);

        puts("  Missing year 777: all three searches returned NULL.");
        {
            SearchBenchmark benchmark;
            bool needs_sort = false;
            SearchStrategy strategy;

            benchmark.field = BOOK_FIELD_YEAR;
            benchmark.catalog_size = catalog_size(catalog);
            benchmark.linear_cost_per_query = 100.0;
            benchmark.binary_cost_per_query = 1.0;
            benchmark.sort_cost = 50.0;

            strategy = catalog_decide_search(catalog, BOOK_FIELD_YEAR, 10,
                                             &benchmark, true, &needs_sort);
            assert(strategy == SEARCH_BINARY_ITERATIVE);
            assert(!needs_sort);
            puts("  Strategy (teaching costs): already sorted -> iterative binary, no sort.");

            catalog_clear(catalog);
            assert(catalog_add(catalog, &a));
            assert(catalog_add(catalog, &b));
            benchmark.catalog_size = catalog_size(catalog);

            needs_sort = false;
            strategy = catalog_decide_search(catalog, BOOK_FIELD_YEAR, 1,
                                             &benchmark, false, &needs_sort);
            assert(strategy == SEARCH_BINARY_RECURSIVE);
            assert(needs_sort);
            puts("  Strategy (teaching costs): unsorted -> recursive binary + sort.");

            benchmark.catalog_size = 999;
            needs_sort = true;
            assert(catalog_decide_search(catalog, BOOK_FIELD_YEAR, 10,
                                         &benchmark, true,
                                         &needs_sort) == SEARCH_LINEAR);
            assert(!needs_sort);
            puts("  Mismatched benchmark catalog size: safe fallback to linear.");
        }
    }

    catalog_destroy(catalog);
    puts("test_search.c: PASS");
    return 0;
}
