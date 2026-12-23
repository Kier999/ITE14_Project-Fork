#include "engine.h"
#include "hash.h"
#include "sort.h"

#include <ctype.h>
#include <limits.h>
#include <math.h>
#include <errno.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

struct Catalog {
    Book *books;
    size_t length;
    size_t capacity;
    HashTable *isbn_table;
    BookField sorted_field;
};

static bool reserve_catalog(Catalog *catalog, size_t needed)
{
    size_t new_capacity;
    Book *new_books;

    if (needed <= catalog->capacity) {
        return true;
    }
    new_capacity = catalog->capacity == 0 ? 16 : catalog->capacity;
    while (new_capacity < needed) {
        if (new_capacity > ((size_t)-1) / 2) {
            new_capacity = needed;
            break;
        }
        new_capacity *= 2;
    }
    if (new_capacity > ((size_t)-1) / sizeof(*catalog->books)) {
        return false;
    }
    new_books = (Book *)realloc(catalog->books,
                                new_capacity * sizeof(*catalog->books));
    if (new_books == NULL) {
        return false;
    }
    catalog->books = new_books;
    catalog->capacity = new_capacity;
    return true;
}

static bool rebuild_hash(Catalog *catalog)
{
    HashTable *replacement;
    size_t i;

    replacement = hash_create(catalog->capacity == 0 ? 16 : catalog->capacity,
                              true);
    if (replacement == NULL) {
        return false;
    }
    for (i = 0; i < catalog->length; ++i) {
        if (!hash_insert(replacement, catalog->books[i].isbn, i)) {
            hash_destroy(replacement);
            return false;
        }
    }
    hash_destroy(catalog->isbn_table);
    catalog->isbn_table = replacement;
    return true;
}

Catalog *catalog_create(void)
{
    Catalog *catalog = (Catalog *)calloc(1, sizeof(*catalog));

    if (catalog == NULL) {
        return NULL;
    }
    catalog->isbn_table = hash_create(16, true);
    if (catalog->isbn_table == NULL) {
        free(catalog);
        return NULL;
    }
    catalog->sorted_field = BOOK_FIELD_NONE;
    return catalog;
}

void catalog_destroy(Catalog *catalog)
{
    if (catalog == NULL) {
        return;
    }
    free(catalog->books);
    hash_destroy(catalog->isbn_table);
    free(catalog);
}

void catalog_clear(Catalog *catalog)
{
    if (catalog == NULL) {
        return;
    }
    hash_clear(catalog->isbn_table);
    catalog->length = 0;
    catalog->sorted_field = BOOK_FIELD_NONE;
}

size_t catalog_size(const Catalog *catalog)
{
    return catalog == NULL ? 0 : catalog->length;
}

const Book *catalog_data(const Catalog *catalog)
{
    if (catalog == NULL || catalog->length == 0) {
        return NULL;
    }
    return catalog->books;
}

const Book *catalog_get(const Catalog *catalog, size_t index)
{
    if (catalog == NULL || index >= catalog->length) {
        return NULL;
    }
    return &catalog->books[index];
}

static bool valid_text(const char *text, size_t size)
{
    return memchr(text, '\0', size) != NULL && text[0] != '\0'
        && strpbrk(text, "\r\n") == NULL;
}

static bool valid_book(const Book *book)
{
    return book != NULL
        && valid_text(book->isbn, sizeof(book->isbn))
        && valid_text(book->title, sizeof(book->title))
        && valid_text(book->author, sizeof(book->author))
        && valid_text(book->category, sizeof(book->category))
        && book->year >= 0
        && isfinite(book->price)
        && book->price >= 0.0
        && book->copies_available >= 0;
}

static bool is_duplicate(Catalog *catalog, const Book *book)
{
    size_t i;

    for (i = 0; i < catalog->length; ++i) {
        if (catalog->books[i].book_id == book->book_id
            || strcmp(catalog->books[i].isbn, book->isbn) == 0) {
            return true;
        }
    }
    return false;
}

bool catalog_add(Catalog *catalog, const Book *book)
{
    if (catalog == NULL || !valid_book(book)
        || is_duplicate(catalog, book)
        || !reserve_catalog(catalog, catalog->length + 1)) {
        return false;
    }

    catalog->books[catalog->length] = *book;
    if (!hash_insert(catalog->isbn_table,
                     catalog->books[catalog->length].isbn,
                     catalog->length)) {
        return false;
    }
    ++catalog->length;
    catalog->sorted_field = BOOK_FIELD_NONE;
    return true;
}

bool catalog_remove_by_id(Catalog *catalog, int book_id)
{
    size_t i;

    if (catalog == NULL) {
        return false;
    }
    for (i = 0; i < catalog->length; ++i) {
        if (catalog->books[i].book_id == book_id) {
            char removed_isbn[20];

            memcpy(removed_isbn, catalog->books[i].isbn,
                   sizeof(removed_isbn));
            if (!hash_delete(catalog->isbn_table, removed_isbn)) {
                return false;
            }

            --catalog->length;
            if (i < catalog->length) {
                size_t last = catalog->length;
                char moved_isbn[20];

                memcpy(moved_isbn, catalog->books[last].isbn,
                       sizeof(moved_isbn));
                catalog->books[i] = catalog->books[last];
                if (!hash_update_position(catalog->isbn_table,
                                          moved_isbn, i)) {
                    rebuild_hash(catalog);
                }
            }
            catalog->sorted_field = BOOK_FIELD_NONE;
            return true;
        }
    }
    return false;
}

bool catalog_sort(Catalog *catalog,
                  BookField field,
                  SortAlgorithm algorithm,
                  CmpCtx *ctx)
{
    Book *sorted_copy;
    HashTable *new_table;
    size_t i;

    if (catalog == NULL
        || field == BOOK_FIELD_NONE
        || field > BOOK_FIELD_PRICE) {
        if (ctx != NULL) {
            ctx->comparisons = 0;
            ctx->swaps_or_moves = 0;
            ctx->swaps = 0;
            ctx->elapsed_seconds = 0.0;
        }
        return false;
    }

    sorted_copy = NULL;
    if (catalog->length != 0) {
        sorted_copy = (Book *)malloc(catalog->length * sizeof(*sorted_copy));
        if (sorted_copy == NULL) {
            return false;
        }
        memcpy(sorted_copy, catalog->books,
               catalog->length * sizeof(*sorted_copy));
    }

    if (!sort_books(sorted_copy,
                    catalog->length,
                    field,
                    algorithm,
                    ctx)) {
        free(sorted_copy);
        return false;
    }

    new_table = hash_create(catalog->length == 0 ? 16 : catalog->length,
                            true);
    if (new_table == NULL) {
        free(sorted_copy);
        return false;
    }
    for (i = 0; i < catalog->length; ++i) {
        if (!hash_insert(new_table, sorted_copy[i].isbn, i)) {
            hash_destroy(new_table);
            free(sorted_copy);
            return false;
        }
    }

    free(catalog->books);
    catalog->books = sorted_copy;
    catalog->capacity = catalog->length; /* allocated exactly length records */
    hash_destroy(catalog->isbn_table);
    catalog->isbn_table = new_table;
    catalog->sorted_field = field;
    return true;
}

BookField catalog_sorted_field(const Catalog *catalog)
{
    return catalog == NULL ? BOOK_FIELD_NONE : catalog->sorted_field;
}

const Book *catalog_find_by_isbn(const Catalog *catalog, const char *isbn)
{
    size_t position;

    if (catalog == NULL || isbn == NULL
        || !hash_find(catalog->isbn_table, isbn, &position)) {
        return NULL;
    }
    if (position >= catalog->length) {
        return NULL;
    }
    return &catalog->books[position];
}

/* Read the actual hash counters immediately before and after one lookup.
   Unlike resetting the counters, this preserves all prior hash statistics. */
const Book *catalog_find_by_isbn_with_stats(const Catalog *catalog,
                                           const char *isbn,
                                           CatalogHashLookupStats *stats)
{
    if (stats == NULL) return catalog_find_by_isbn(catalog, isbn);
    memset(stats, 0, sizeof(*stats));
    if (catalog == NULL) return NULL;

    const HashTable *table = catalog->isbn_table;
    stats->capacity = hash_capacity(table);
    stats->occupied = hash_size(table);
    stats->tombstones = hash_tombstone_count(table);

    HashStats before = hash_get_stats(table);
    const Book *found = catalog_find_by_isbn(catalog, isbn);
    HashStats after = hash_get_stats(table);
    stats->probes = after.probes - before.probes;
    stats->collisions = after.collisions - before.collisions;
    return found;
}

/* One physical line per CSV record; commas and doubled quotes supported. */
static bool csv_field(const char *line, char *field, size_t field_size,
                      size_t *position, bool last)
{
    size_t i = *position, used = 0;
    bool quoted = line[i] == '"';
    if (quoted) {
        ++i;
    }
    for (;;) {
        char c = line[i];
        if (quoted) {
            if (c == '\0') return false; /* unclosed quoted field */
            if (c == '"') {
                if (line[i + 1] == '"') {
                    ++i; /* escaped quote */
                } else {
                    ++i;
                    break;
                }
            }
        } else {
            if (c == ',' || c == '\0') break;
            if (c == '"') return false;
        }
        if (used + 1 >= field_size) return false;
        field[used++] = c;
        ++i;
    }
    field[used] = '\0';
    if (last ? line[i] != '\0' : line[i] != ',') return false;
    *position = i + (last ? 0 : 1);
    return true;
}

static bool parse_int(const char *text, int *result)
{
    char *end;
    long value;
    errno = 0;
    value = strtol(text, &end, 10);
    if (errno || end == text || *end != '\0'
        || value < INT_MIN || value > INT_MAX) return false;
    *result = (int)value;
    return true;
}

static bool parse_price(const char *text, double *result)
{
    char *end;
    errno = 0;
    *result = strtod(text, &end);
    return !errno && end != text && *end == '\0' && isfinite(*result);
}

static void write_csv_field(FILE *file, const char *value)
{
    const char *p;
    bool quote = false;

    for (p = value; *p != '\0'; ++p) {
        if (*p == ',' || *p == '"' || *p == '\n' || *p == '\r') {
            quote = true;
            break;
        }
    }
    if (!quote) {
        fputs(value, file);
        return;
    }
    fputc('"', file);
    for (p = value; *p != '\0'; ++p) {
        if (*p == '"') {
            fputs("\"\"", file);
        } else {
            fputc(*p, file);
        }
    }
    fputc('"', file);
}

bool catalog_load_csv(Catalog *catalog, const char *filename)
{
    FILE *file;
    char line[4096];
    Catalog *replacement;

    if (catalog == NULL || filename == NULL) {
        return false;
    }
    file = fopen(filename, "r");
    if (file == NULL) {
        return false;
    }

    replacement = catalog_create();
    if (replacement == NULL) {
        fclose(file);
        return false;
    }

    if (fgets(line, sizeof(line), file) == NULL) goto invalid;
    line[strcspn(line, "\r\n")] = '\0';
    if (strcmp(line, "book_id,isbn,title,author,category,year,price,copies_available") != 0)
        goto invalid;

    while (fgets(line, sizeof(line), file) != NULL) {
        char id_text[32], year_text[32], price_text[32], copies_text[32];
        size_t position = 0;
        Book book = {0};

        /* A complete valid record always fits in this buffer. */
        if (!strchr(line, '\n') && !feof(file)) goto invalid;
        line[strcspn(line, "\r\n")] = '\0';
        if (!csv_field(line, id_text, sizeof(id_text), &position, false)
            || !csv_field(line, book.isbn, sizeof(book.isbn), &position, false)
            || !csv_field(line, book.title, sizeof(book.title), &position, false)
            || !csv_field(line, book.author, sizeof(book.author), &position, false)
            || !csv_field(line, book.category, sizeof(book.category), &position, false)
            || !csv_field(line, year_text, sizeof(year_text), &position, false)
            || !csv_field(line, price_text, sizeof(price_text), &position, false)
            || !csv_field(line, copies_text, sizeof(copies_text), &position, true)
            || !parse_int(id_text, &book.book_id)
            || !parse_int(year_text, &book.year)
            || !parse_price(price_text, &book.price)
            || !parse_int(copies_text, &book.copies_available)
            || !catalog_add(replacement, &book)) goto invalid;
    }

    if (ferror(file)) goto invalid;
    fclose(file);
    catalog_clear(catalog);
    free(catalog->books);
    catalog->books = replacement->books;
    catalog->length = replacement->length;
    catalog->capacity = replacement->capacity;
    hash_destroy(catalog->isbn_table);
    catalog->isbn_table = replacement->isbn_table;
    catalog->sorted_field = BOOK_FIELD_NONE;
    replacement->books = NULL;
    replacement->isbn_table = NULL;
    catalog_destroy(replacement);
    return true;

invalid:
    catalog_destroy(replacement);
    fclose(file);
    return false;
}

bool catalog_save_csv(const Catalog *catalog, const char *filename)
{
    FILE *file;
    size_t i;

    if (catalog == NULL || filename == NULL) {
        return false;
    }
    file = fopen(filename, "w");
    if (file == NULL) {
        return false;
    }
    fprintf(file, "book_id,isbn,title,author,category,year,price,copies_available\n");
    for (i = 0; i < catalog->length; ++i) {
        const Book *book = &catalog->books[i];

        fprintf(file, "%d,", book->book_id);
        write_csv_field(file, book->isbn); fputc(',', file);
        write_csv_field(file, book->title); fputc(',', file);
        write_csv_field(file, book->author); fputc(',', file);
        write_csv_field(file, book->category); fputc(',', file);
        fprintf(file, "%d,%.2f,%d\n", book->year, book->price,
                book->copies_available);
    }
    if (ferror(file)) {
        fclose(file);
        return false;
    }
    return fclose(file) == 0;
}

static unsigned int random_next(unsigned int *state)
{
    *state = *state * 1664525u + 1013904223u;
    return *state;
}

bool catalog_generate_random(Catalog *catalog, size_t count,
                             unsigned int seed)
{
    Catalog *replacement;
    size_t i;
    unsigned int state = seed;

    if (catalog == NULL || count > INT_MAX) {
        return false;
    }
    replacement = catalog_create();
    if (replacement == NULL) {
        return false;
    }

    for (i = 0; i < count; ++i) {
        Book book;

        memset(&book, 0, sizeof(book));
        book.book_id = (int)(i + 1);
        snprintf(book.isbn, sizeof(book.isbn), "ISBN-%06d", book.book_id);
        snprintf(book.title, sizeof(book.title), "Book Title %zu", i + 1);
        snprintf(book.author, sizeof(book.author), "Author %u",
                 1u + random_next(&state) % 100u);
        snprintf(book.category, sizeof(book.category), "Category %u",
                 1u + random_next(&state) % 10u);
        book.year = 1970 + (int)(random_next(&state) % 57u);
        book.price = (double)(random_next(&state) % 10000u) / 100.0;
        book.copies_available = (int)(random_next(&state) % 20u);

        if (!catalog_add(replacement, &book)) {
            catalog_destroy(replacement);
            return false;
        }
    }

    catalog_clear(catalog);
    free(catalog->books);
    catalog->books = replacement->books;
    catalog->length = replacement->length;
    catalog->capacity = replacement->capacity;
    hash_destroy(catalog->isbn_table);
    catalog->isbn_table = replacement->isbn_table;
    catalog->sorted_field = BOOK_FIELD_NONE;
    replacement->books = NULL;
    replacement->isbn_table = NULL;
    catalog_destroy(replacement);
    return true;
}
