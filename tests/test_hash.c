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

    assert(hash_delete(table, "A"));
    assert(!hash_find(table, "A", &position));
    assert(hash_find(table, "C", &position));
    assert(position == 12);

    assert(hash_update_position(table, "C", 42));
    assert(hash_find(table, "C", &position));
    assert(position == 42);

    assert(hash_insert(table, "D", 13));
    assert(hash_find(table, "D", &position));
    assert(position == 13);

    hash_clear(table);
    assert(hash_size(table) == 0);
    assert(hash_tombstone_count(table) == 0);
    assert(!hash_find(table, "C", &position));
    assert(hash_insert(table, "C", 100));
    assert(hash_find(table, "C", &position) && position == 100);
    hash_destroy(table);
    puts("test_hash.c: PASS");
    return 0;
}
