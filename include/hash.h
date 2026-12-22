#ifndef HASH_H
#define HASH_H

#include <stdbool.h>
#include <stddef.h>

#ifdef __cplusplus
extern "C" {
#endif

typedef struct HashTable HashTable;

/* Cumulative operations statistics. */
typedef struct {
    unsigned long long probes;
    unsigned long long collisions;
    unsigned long long insertions;
    unsigned long long successful_searches;
    unsigned long long unsuccessful_searches;
    unsigned long long deletions;
} HashStats;

/*
 * Creates a table with a prime capacity at least capacity.
 * Set auto_resize false for fixed-size benchmarks and load-factor tests.
 * Set true for normal catalog use.
 */
HashTable *hash_create(size_t capacity, bool auto_resize);
void hash_destroy(HashTable *table);
void hash_clear(HashTable *table);

/* Inserts ISBN at catalog array position. Duplicate and full-table insertions fail. */
bool hash_insert(HashTable *table, const char *isbn, size_t position);

/* Finds ISBN and writes its array position. Returns false for missing/invalid input. */
bool hash_find(const HashTable *table, const char *isbn, size_t *position);

/* Deletes an ISBN using a tombstone. Returns false if it is missing. */
bool hash_delete(HashTable *table, const char *isbn);

/* Updates an existing ISBN entry after array positions change. */
bool hash_update_position(HashTable *table, const char *isbn, size_t position);

void hash_reset_stats(HashTable *table);
HashStats hash_get_stats(const HashTable *table);

size_t hash_size(const HashTable *table);
size_t hash_capacity(const HashTable *table);
size_t hash_tombstone_count(const HashTable *table);
size_t hash_scan_limit(const HashTable *table);

#ifdef __cplusplus
}
#endif

#endif
