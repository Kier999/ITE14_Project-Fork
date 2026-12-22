#include "hash.h"

#include <stdint.h>
#include <stdlib.h>
#include <string.h>

/*
 * Open-addressed hash table (ISBN -> array position).
 *
 * Average: insert/find/delete Θ(1) at low load.
 * Worst: insert/find/delete Θ(n).
 * Ω(1) for the first probe.
 * Space: Θ(n), including one tombstone slot per deletion until rebuild.
 * No recursion: no recurrence.
 */

typedef enum {
    HASH_EMPTY = 0,
    HASH_OCCUPIED,
    HASH_TOMBSTONE
} HashSlotState;

typedef struct {
    char *isbn;
    size_t position;
    HashSlotState state;
} HashEntry;

struct HashTable {
    HashEntry *entries;
    size_t capacity;
    size_t size;
    size_t tombstones;
    bool auto_resize;
    HashStats stats;
};

static bool is_prime(size_t n)
{
    size_t i;

    if (n < 2) {
        return false;
    }
    if (n % 2 == 0) {
        return n == 2;
    }
    for (i = 3; i <= n / i; i += 2) {
        if (n % i == 0) {
            return false;
        }
    }
    return true;
}

static size_t next_prime(size_t n)
{
    if (n < 3) {
        n = 3;
    }
    if (n % 2 == 0) {
        ++n;
    }
    while (!is_prime(n)) {
        n += 2;
    }
    return n;
}

static uint64_t hash_string(const char *s)
{
    uint64_t hash = 14695981039346656037ULL;

    while (*s != '\0') {
        hash ^= (unsigned char)*s++;
        hash *= 1099511628211ULL;
    }
    return hash;
}

static size_t hash_index(const HashTable *table, const char *isbn)
{
    return (size_t)(hash_string(isbn) % table->capacity);
}

static bool copy_isbn(char *destination, size_t destination_size,
                      const char *source)
{
    size_t length;

    if (source == NULL) {
        return false;
    }
    length = strlen(source);
    if (length == 0 || length >= destination_size) {
        return false;
    }
    memcpy(destination, source, length + 1);
    return true;
}

HashTable *hash_create(size_t capacity, bool auto_resize)
{
    HashTable *table;

    table = (HashTable *)calloc(1, sizeof(*table));
    if (table == NULL) {
        return NULL;
    }

    table->capacity = next_prime(capacity);
    table->entries = (HashEntry *)calloc(table->capacity, sizeof(*table->entries));
    if (table->entries == NULL) {
        free(table);
        return NULL;
    }

    table->auto_resize = auto_resize;
    table->size = 0;
    table->tombstones = 0;
    memset(&table->stats, 0, sizeof(table->stats));
    return table;
}

void hash_destroy(HashTable *table)
{
    size_t i;

    if (table == NULL) {
        return;
    }
    for (i = 0; i < table->capacity; ++i) {
        free(table->entries[i].isbn);
    }
    free(table->entries);
    free(table);
}

/* Clear existing slots without allocating memory; safe even when memory is low. */
void hash_clear(HashTable *table)
{
    size_t i;
    if (table == NULL) return;
    for (i = 0; i < table->capacity; ++i) {
        free(table->entries[i].isbn);
    }
    memset(table->entries, 0, table->capacity * sizeof(*table->entries));
    table->size = 0;
    table->tombstones = 0;
    hash_reset_stats(table);
}

static bool resize_table(HashTable *table, size_t new_capacity)
{
    HashEntry *old_entries;
    size_t old_capacity;
    size_t i;

    old_entries = table->entries;
    old_capacity = table->capacity;

    table->capacity = next_prime(new_capacity);
    table->entries = (HashEntry *)calloc(table->capacity, sizeof(*table->entries));
    if (table->entries == NULL) {
        table->entries = old_entries;
        table->capacity = old_capacity;
        return false;
    }

    table->size = 0;
    table->tombstones = 0;

    for (i = 0; i < old_capacity; ++i) {
        if (old_entries[i].state == HASH_OCCUPIED) {
            size_t slot = hash_index(table, old_entries[i].isbn);
            while (table->entries[slot].state == HASH_OCCUPIED) {
                slot = (slot + 1) % table->capacity;
            }
            table->entries[slot] = old_entries[i];
            table->entries[slot].state = HASH_OCCUPIED;
            ++table->size;
        }
    }

    for (i = 0; i < old_capacity; ++i) {
        if (old_entries[i].state != HASH_OCCUPIED) {
            free(old_entries[i].isbn);
        }
    }
    free(old_entries);
    return true;
}

static bool find_internal(const HashTable *table, const char *isbn,
                         size_t *found_slot)
{
    size_t start;
    size_t slot;
    size_t i;

    if (table == NULL || isbn == NULL || isbn[0] == '\0') {
        return false;
    }

    start = hash_index(table, isbn);
    for (i = 0; i < table->capacity; ++i) {
        slot = (start + i) % table->capacity;
        if (table->entries[slot].state == HASH_EMPTY) {
            return false;
        }
        if (table->entries[slot].state == HASH_OCCUPIED
            && strcmp(table->entries[slot].isbn, isbn) == 0) {
            if (found_slot != NULL) {
                *found_slot = slot;
            }
            return true;
        }
    }
    return false;
}

bool hash_insert(HashTable *table, const char *isbn, size_t position)
{
    size_t start;
    size_t slot;
    size_t i;
    size_t tombstone_slot = table != NULL ? table->capacity : 0;
    char *isbn_copy;

    if (table == NULL || isbn == NULL || isbn[0] == '\0') {
        return false;
    }
    if (table->auto_resize
        && (table->size + 1) * 4 > table->capacity * 3) {
        if (!resize_table(table, table->capacity * 2)) {
            return false;
        }
    }
    tombstone_slot = table->capacity;
    start = hash_index(table, isbn);
    for (i = 0; i < table->capacity; ++i) {
        slot = (start + i) % table->capacity;
        ++table->stats.probes;

        if (table->entries[slot].state == HASH_TOMBSTONE) {
            if (tombstone_slot == table->capacity) {
                tombstone_slot = slot;
            }
            ++table->stats.collisions;
            continue;
        }

        if (table->entries[slot].state == HASH_EMPTY) {
            slot = (tombstone_slot != table->capacity) ? tombstone_slot : slot;
            isbn_copy = (char *)malloc(strlen(isbn) + 1);
            if (isbn_copy == NULL) {
                return false;
            }
            if (!copy_isbn(isbn_copy, strlen(isbn) + 1, isbn)) {
                free(isbn_copy);
                return false;
            }
            table->entries[slot].isbn = isbn_copy;
            table->entries[slot].position = position;
            table->entries[slot].state = HASH_OCCUPIED;
            ++table->size;
            if (tombstone_slot != table->capacity
                && tombstone_slot == slot) {
                --table->tombstones;
            }
            ++table->stats.insertions;
            return true;
        }

        if (strcmp(table->entries[slot].isbn, isbn) == 0) {
            return false;
        }
        ++table->stats.collisions;
    }

    if (tombstone_slot != table->capacity) {
        isbn_copy = (char *)malloc(strlen(isbn) + 1);
        if (isbn_copy == NULL) {
            return false;
        }
        if (!copy_isbn(isbn_copy, strlen(isbn) + 1, isbn)) {
            free(isbn_copy);
            return false;
        }
        table->entries[tombstone_slot].isbn = isbn_copy;
        table->entries[tombstone_slot].position = position;
        table->entries[tombstone_slot].state = HASH_OCCUPIED;
        ++table->size;
        --table->tombstones;
        ++table->stats.insertions;
        return true;
    }

    return false;
}

bool hash_find(const HashTable *table, const char *isbn, size_t *position)
{
    size_t start;
    size_t slot;
    size_t i;
    HashTable *mutable_table;

    if (table == NULL || isbn == NULL || isbn[0] == '\0') {
        return false;
    }

    mutable_table = (HashTable *)table;
    start = hash_index(table, isbn);
    for (i = 0; i < table->capacity; ++i) {
        slot = (start + i) % table->capacity;
        ++mutable_table->stats.probes;

        if (table->entries[slot].state == HASH_EMPTY) {
            ++mutable_table->stats.unsuccessful_searches;
            return false;
        }
        if (table->entries[slot].state == HASH_OCCUPIED
            && strcmp(table->entries[slot].isbn, isbn) == 0) {
            if (position != NULL) {
                *position = table->entries[slot].position;
            }
            ++mutable_table->stats.successful_searches;
            return true;
        }
        ++mutable_table->stats.collisions;
    }

    ++mutable_table->stats.unsuccessful_searches;
    return false;
}

bool hash_delete(HashTable *table, const char *isbn)
{
    size_t slot = table == NULL ? 0 : table->capacity;

    if (table == NULL || isbn == NULL || isbn[0] == '\0') {
        return false;
    }

    {
        size_t start = hash_index(table, isbn);
        size_t i;

        for (i = 0; i < table->capacity; ++i) {
            size_t candidate = (start + i) % table->capacity;
            ++table->stats.probes;

            if (table->entries[candidate].state == HASH_EMPTY) {
                return false;
            }
            if (table->entries[candidate].state == HASH_OCCUPIED
                && strcmp(table->entries[candidate].isbn, isbn) == 0) {
                slot = candidate;
                break;
            }
            ++table->stats.collisions;
        }
    }

    if (slot == table->capacity) {
        return false;
    }

    free(table->entries[slot].isbn);
    table->entries[slot].isbn = NULL;
    table->entries[slot].position = 0;
    table->entries[slot].state = HASH_TOMBSTONE;
    --table->size;
    ++table->tombstones;
    ++table->stats.deletions;

    if (table->tombstones * 2 > table->capacity
        && table->capacity > 3) {
        (void)resize_table(table, table->capacity);
    }
    return true;
}

bool hash_update_position(HashTable *table, const char *isbn, size_t position)
{
    size_t slot;

    if (table == NULL || !find_internal(table, isbn, &slot)) {
        return false;
    }
    table->entries[slot].position = position;
    return true;
}

void hash_reset_stats(HashTable *table)
{
    if (table != NULL) {
        memset(&table->stats, 0, sizeof(table->stats));
    }
}

HashStats hash_get_stats(const HashTable *table)
{
    HashStats empty;

    memset(&empty, 0, sizeof(empty));
    return table == NULL ? empty : table->stats;
}

size_t hash_size(const HashTable *table)
{
    return table == NULL ? 0 : table->size;
}

size_t hash_capacity(const HashTable *table)
{
    return table == NULL ? 0 : table->capacity;
}

size_t hash_tombstone_count(const HashTable *table)
{
    return table == NULL ? 0 : table->tombstones;
}

size_t hash_scan_limit(const HashTable *table)
{
    return table == NULL ? 0 : table->capacity;
}
