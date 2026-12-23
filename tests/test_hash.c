#include "hash.h"

#include <assert.h>
#include <stdio.h>

int main(void)
{
    HashTable *table = hash_create(3, false);
    size_t position = 0;

    assert(table != NULL);
    assert(hash_insert(table, "A", 10));
    assert(hash_insert(table, "B", 11));
    assert(hash_insert(table, "C", 12));

    assert(!hash_insert(table, "A", 99));
    assert(!hash_insert(table, "D", 13));
    printf("  Full table / duplicate: %zu/%zu occupied; A and D insertions rejected.\n",
           hash_size(table), hash_capacity(table));

    assert(hash_delete(table, "A"));
    assert(!hash_find(table, "A", &position));
    assert(hash_find(table, "C", &position));
    assert(position == 12);
    printf("  Delete A: A absent, C found at %zu (tombstones=%zu).\n",
           position, hash_tombstone_count(table));

    assert(hash_update_position(table, "C", 42));
    assert(hash_find(table, "C", &position));
    assert(position == 42);
    printf("  Update C: lookup returned new position %zu.\n", position);

    assert(hash_insert(table, "D", 13));
    assert(hash_find(table, "D", &position));
    assert(position == 13);
    printf("  Reuse tombstone: D inserted and found at %zu.\n", position);

    hash_clear(table);
    assert(hash_size(table) == 0);
    assert(hash_tombstone_count(table) == 0);
    assert(!hash_find(table, "C", &position));
    printf("  Clear table: %zu keys, %zu tombstones, C absent.\n",
           hash_size(table), hash_tombstone_count(table));
    assert(hash_insert(table, "C", 100));
    assert(hash_find(table, "C", &position) && position == 100);
    printf("  Reinsert C after clear: found at %zu.\n", position);
    hash_destroy(table);
    puts("test_hash.c: PASS");
    return 0;
}
