#include "engine.h"

#include <assert.h>
#include <stdio.h>
#include <string.h>

static Book make_book(int id, const char *isbn,
                      const char *title, int year, double price)
{
    Book book;

    memset(&book, 0, sizeof(book));
    book.book_id = id;
    snprintf(book.isbn, sizeof(book.isbn), "%s", isbn);
    snprintf(book.title, sizeof(book.title), "%s", title);
    snprintf(book.author, sizeof(book.author), "Author %d", id);
    snprintf(book.category, sizeof(book.category), "Category");
    book.year = year;
    book.price = price;
    book.copies_available = id % 5;
    return book;
}

int main(void)
{
    Catalog *catalog = catalog_create();
    Catalog *loaded = catalog_create();
    Book a = make_book(1, "ISBN-A", "Zulu", 2001, 10.0);
    Book b = make_book(2, "ISBN-B", "Alpha", 1999, 25.0);
    Book duplicate_id = make_book(1, "ISBN-C", "Duplicate ID", 2020, 5.0);
    Book duplicate_isbn = make_book(3, "ISBN-A", "Duplicate ISBN", 2020, 5.0);
    CmpCtx ctx;

    assert(catalog != NULL);
    assert(loaded != NULL);
    assert(catalog_size(catalog) == 0);
    assert(catalog_sorted_field(catalog) == BOOK_FIELD_NONE);

    assert(catalog_add(catalog, &a));
    assert(catalog_add(catalog, &b));
    assert(catalog_size(catalog) == 2);
    assert(catalog_sorted_field(catalog) == BOOK_FIELD_NONE);

    assert(!catalog_add(catalog, &duplicate_id));
    assert(!catalog_add(catalog, &duplicate_isbn));
    assert(catalog_size(catalog) == 2);
    printf("  Duplicate ID and ISBN rejected; catalog still has %zu books.\n",
           catalog_size(catalog));

    assert(catalog_find_by_isbn(catalog, "ISBN-A") == catalog_get(catalog, 0));
    assert(catalog_find_by_isbn(catalog, "ISBN-B") == catalog_get(catalog, 1));
    assert(catalog_find_by_isbn(catalog, "ISBN-MISSING") == NULL);

    /* At the fresh prime capacity 17, K8 and K10 have the same FNV index (8).
       Verify each lookup counts only its own probes/collisions, not earlier
       insertions or searches. A tombstone continues the probe chain. */
    {
        Catalog *colliding = catalog_create();
        CatalogHashLookupStats stats;
        Book first = make_book(98, "K8", "First", 2020, 10.0);
        Book second = make_book(100, "K10", "Second", 2020, 20.0);
        assert(colliding != NULL);
        assert(catalog_add(colliding, &first));
        assert(catalog_add(colliding, &second));
        assert(catalog_find_by_isbn_with_stats(colliding, "K10", &stats) != NULL);
        assert(stats.capacity == 17 && stats.occupied == 2);
        assert(stats.probes == 2 && stats.collisions == 1);
        printf("  K10 collision lookup: %llu probes, %llu collisions.\n",
               stats.probes, stats.collisions);
        assert(catalog_find_by_isbn_with_stats(colliding, "K8", &stats) != NULL);
        assert(stats.probes == 1 && stats.collisions == 0);
        assert(catalog_remove_by_id(colliding, 98));
        assert(catalog_find_by_isbn_with_stats(colliding, "K10", &stats) != NULL);
        assert(stats.probes == 2 && stats.collisions == 1 && stats.tombstones == 1);
        printf("  After deleting K8: K10 still found, %zu tombstone, %llu probes.\n",
               stats.tombstones, stats.probes);
        assert(catalog_find_by_isbn_with_stats(colliding, "K8", &stats) == NULL);
        assert(stats.probes == 3 && stats.collisions == 2);
        printf("  Deleted K8 lookup: NOT FOUND, %llu probes.\n", stats.probes);
        catalog_destroy(colliding);
    }


    assert(catalog_sort(catalog, BOOK_FIELD_TITLE, SORT_QUICK, &ctx));
    assert(catalog_sorted_field(catalog) == BOOK_FIELD_TITLE);
    assert(strcmp(catalog_get(catalog, 0)->title, "Alpha") == 0);
    printf("  Sort by title: first title is %s.\n", catalog_get(catalog, 0)->title);
    assert(catalog_find_by_isbn(catalog, "ISBN-A") != NULL);
    assert(catalog_find_by_isbn(catalog, "ISBN-B") != NULL);

    assert(catalog_remove_by_id(catalog, 1));
    assert(catalog_size(catalog) == 1);
    assert(catalog_find_by_isbn(catalog, "ISBN-A") == NULL);
    assert(catalog_find_by_isbn(catalog, "ISBN-B") != NULL);
    assert(catalog_sorted_field(catalog) == BOOK_FIELD_NONE);

    assert(catalog_save_csv(catalog, "build/test_engine_catalog.csv"));
    assert(catalog_load_csv(loaded, "build/test_engine_catalog.csv"));
    assert(catalog_size(loaded) == 1);
    assert(catalog_find_by_isbn(loaded, "ISBN-B") != NULL);
    printf("  Delete / CSV save-load: %zu record restored; ISBN-B found.\n", catalog_size(loaded));

    /* Regression: adding right after sort must not write past capacity. */
    {
        Book c = make_book(3, "ISBN-C", "New book", 2024, 12.0);
        assert(catalog_sort(catalog, BOOK_FIELD_ID, SORT_QUICK, &ctx));
        assert(catalog_add(catalog, &c));
        assert(catalog_find_by_isbn(catalog, "ISBN-C") != NULL);
        assert(catalog_sorted_field(catalog) == BOOK_FIELD_NONE);
        catalog_clear(catalog);
        assert(catalog_sort(catalog, BOOK_FIELD_ID, SORT_QUICK, &ctx));
        assert(catalog_add(catalog, &c));
        assert(catalog_find_by_isbn(catalog, "ISBN-C") != NULL);

        puts("  Add after normal and empty sort: new ISBN found, no capacity failure.");

        /* Malformed CSV must not replace the current catalog. */
        FILE *bad = fopen("build/test_engine_catalog.csv", "w");
        assert(bad != NULL);
        fputs("book_id,isbn,title,author,category,year,price,copies_available\n"
              "4oops,ISBN-D,Title,Author,Category,2024,10,1\n", bad);
        assert(fclose(bad) == 0);
        assert(!catalog_load_csv(catalog, "build/test_engine_catalog.csv"));
        assert(catalog_size(catalog) == 1);
        assert(catalog_find_by_isbn(catalog, "ISBN-C") != NULL);
        printf("  Malformed CSV rejected; original %zu record retained.\n", catalog_size(catalog));

        /* Commas and escaped quotation marks round-trip. */
        Book quoted = make_book(4, "ISBN-D", "C, a \"guide\"", 2024, 10.0);
        assert(catalog_add(catalog, &quoted));
        assert(catalog_save_csv(catalog, "build/test_engine_catalog.csv"));
        assert(catalog_load_csv(loaded, "build/test_engine_catalog.csv"));
        assert(strcmp(catalog_find_by_isbn(loaded, "ISBN-D")->title, quoted.title) == 0);
        printf("  CSV quoted title restored: %s.\n",
               catalog_find_by_isbn(loaded, "ISBN-D")->title);
    }

    assert(catalog_generate_random(catalog, 100, 2026u));
    assert(catalog_size(catalog) == 100);
    assert(catalog_sorted_field(catalog) == BOOK_FIELD_NONE);
    assert(catalog_generate_random(catalog, 100, 2026u));
    assert(catalog_size(catalog) == 100);
    printf("  Seeded generation run twice: %zu records (seed 2026).\n", catalog_size(catalog));

    catalog_clear(catalog);
    assert(catalog_size(catalog) == 0);
    assert(catalog_data(catalog) == NULL);
    printf("  Clear catalog: %zu records, no data.\n", catalog_size(catalog));
    assert(catalog_sorted_field(catalog) == BOOK_FIELD_NONE);

    catalog_destroy(catalog);
    catalog_destroy(loaded);
    puts("test_engine.c: PASS");
    return 0;
}
