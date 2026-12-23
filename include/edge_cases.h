#ifndef EDGE_CASES_H
#define EDGE_CASES_H

#include <stdbool.h>

typedef enum {
    EDGE_SORTING = 1,
    EDGE_CATALOG_SEARCH,
    EDGE_HASHING,
    EDGE_ACQUISITION,
    EDGE_ALL
} EdgeCaseGroup;

/* Run read-only demonstrations using independent arrays, catalogs and tables.
   No live catalog or benchmark output is modified. */
bool edge_cases_run(EdgeCaseGroup group);

#endif
