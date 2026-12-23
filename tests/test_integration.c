#include "engine.h"

#include <assert.h>
#include <stdio.h>
#include <string.h>

int main(void)
{
    Catalog *catalog = catalog_create();
    Catalog *copy = catalog_create();
    CmpCtx sort_ctx;

    assert(catalog != NULL);
    assert(copy != NULL);

    assert(catalog_generate_random(catalog, 40, 314159u));
    assert(catalog_size(catalog) == 40);
    printf("  Generate: %zu books (seed 314159).\n", catalog_size(catalog));

    {
        const Book *first = catalog_get(catalog, 0);
        char first_isbn[20];

        assert(first != NULL);
        memcpy(first_isbn, first->isbn, sizeof(first_isbn));
        assert(catalog_find_by_isbn(catalog, first_isbn) != NULL);

        assert(catalog_remove_by_id(catalog, first->book_id));
        assert(catalog_size(catalog) == 39);
        assert(catalog_find_by_isbn(catalog, first_isbn) == NULL);
        printf("  Remove first book: %zu remain; removed ISBN not found.\n", catalog_size(catalog));
    }

    assert(catalog_sort(catalog, BOOK_FIELD_YEAR, SORT_MERGE_RECURSIVE,
                        &sort_ctx));
    {
        size_t i;
        for (i = 1; i < catalog_size(catalog); ++i) {
            assert(catalog_get(catalog, i - 1)->year
                   <= catalog_get(catalog, i)->year);
        }
        for (i = 0; i < catalog_size(catalog); ++i) {
            const Book *book = catalog_get(catalog, i);
            if (catalog_find_by_isbn(catalog, book->isbn) != book) {
                fprintf(stderr, "Sorted ISBN mismatch at index %zu: %s\n", i, book->isbn);
                assert(catalog_find_by_isbn(catalog, book->isbn) == book);
            }
        }
    }

    printf("  Sort by year: ordering and all %zu ISBN positions verified.\n", catalog_size(catalog));
    assert(catalog_save_csv(catalog, "build/test_integration.csv"));
    assert(catalog_load_csv(copy, "build/test_integration.csv"));
    assert(catalog_size(copy) == catalog_size(catalog));
    {
        size_t i;
        for (i = 0; i < catalog_size(copy); ++i) {
            const Book *book = catalog_get(copy, i);
            if (catalog_find_by_isbn(copy, book->isbn) != book) {
                fprintf(stderr, "ISBN mismatch at index %zu: %s\n", i, book->isbn);
                assert(catalog_find_by_isbn(copy, book->isbn) == book);
            }
        }
    }

    printf("  Save and reload CSV: %zu records; all ISBN lookups match.\n", catalog_size(copy));
    catalog_destroy(copy);
    catalog_destroy(catalog);
    puts("test_integration.c: PASS");
    return 0;
}
