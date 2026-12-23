#ifndef SORT_H
#define SORT_H

#include <stdbool.h>
#include <stddef.h>

#include "engine.h"

#ifdef __cplusplus
extern "C" {
#endif

/*
 * Sorting comparison/move accounting used by every sort:
 * - One key comparison is every call to the field comparator.
 * - One element move is one assignment/copy of one complete Book record.
 * - One call to exchange two array records counts as one swap.
 * - A three-assignment swap also counts as three element moves.
 * - Insertion and merge use moves, not pairwise swaps.
 * - Merge buffer copies and copies back each count as element moves.
 * ctx may be NULL. ctx is reset before every sort.
 */
bool sort_books(Book *array,
                size_t length,
                BookField field,
                SortAlgorithm algorithm,
                CmpCtx *ctx);

#ifdef __cplusplus
}
#endif

#endif
