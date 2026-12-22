# Library Book Catalog System

A C11 Data Structures course project implementing catalog storage, sorting, searching, hashing, knapsack optimization, and measured benchmarks.

## Build and run

```sh
make
make run
make bench
make test
```

Executables are placed in `build/`. Benchmarks write CSV files into `results/`.

Requirements: GCC and the C11 standard library. The project has no third-party dependencies.

## Files

- `include/`: public and internal headers.
- `src/`: catalog, search, sort, hash, knapsack, benchmark, and menu implementations.
- `tests/`: six test programs covering search, sort, hash, catalog, acquisition, and integration.
- `build/`: object files and executables.
- `data/`: sample CSV input.
- `results/`: benchmark CSV output.
- `docs/`: course project PDFs.

## Data structures

- Dynamic array of fixed-size `Book` records.
- Prime-sized open-addressed hash table mapping ISBN to array position.
- Tombstones preserve linear-probing chains after deletion.
- Merge sort uses a `Book` buffer. Other sorts use in-place array operations.
- Divide-and-conquer knapsack computes 0/1 knapsack DP arrays for each half, then combines them for every budget split.

## CSV format

The first row is a header:

```csv
book_id,isbn,title,author,category,year,price,copies_available
```

Loading replaces existing catalog contents. Quoted CSV fields and doubled quotes are supported. Records must use one physical line each; malformed, oversized, and duplicate records are rejected without replacing the existing catalog. Saving preserves the current array order, including a sorted order.

## Seeded generation

`catalog_generate_random(catalog, count, seed)` replaces catalog contents. It generates unique IDs and ISBNs and is repeatable with the same seed and catalog count.

## Complexity summary

- Linear search: average/worst `Θ(n)`, auxiliary `Θ(1)`.
- Binary search: `Θ(log n)` average/worst; iterative `Θ(1)` auxiliary, recursive `O(log n)` stack. These versions continue left after finding a match to return the first duplicate.
- Insertion sort: `Θ(n)` sorted, `Θ(n²)` average/worst.
- Recursive/iterative merge: `Θ(n log n)` all cases, `Θ(n)` auxiliary.
- Heap sort: `Θ(n log n)` average/worst, `Θ(1)` auxiliary.
- Quick sort: `Θ(n log n)` average, `Θ(n²)` worst, `Θ(log n)` stack with smaller-side recursion.
- Hash average: expected `Θ(1)` probing at controlled load; worst `Θ(m)` for table capacity m. Resize/rebuild costs are separate.
- Greedy knapsack: typically `O(n log n)` assuming an efficient library qsort, with `Θ(n)` additional copied-item storage.
- Divide-and-conquer knapsack: worst-case `O(nB + n log n)` including zero-budget children; `O(B + log n)` working storage. With positive prices and ordinary budgets, the dominant DP work is O(nB).

Catalog sorting also copies the records and rebuilds the ISBN index, so its end-to-end extra memory is O(n + m), even when the standalone sort is in-place.

## Benchmark outputs

`bench` writes:

- `sorting_bench.csv`
- `hash_bench.csv`
- `search_break_even.csv`
- `dcg_bench.csv`

Sorting measurements cover 100, 500, 1,000, and 5,000 records across sorted, reversed, and random inputs (three runs per case). Hash comparisons use average probes per operation at target loads 0.25, 0.50, 0.75, and 0.90; the fixed capacity is 1009. The hash benchmark checks each lookup, deletion, and the surviving probe chains.

All CPU timings are measured with `clock()` and are reported as newly measured values, not preselected benchmark claims.

## Demo checklist

1. Run `make test` and `make bench` from the project root.
2. Run `make run`, pick option 2, enter `data/books.csv`, then list the catalog (4).
3. Try binary search (9) before sorting; it should refuse. Sort by ID (7), then search ID 2 (8 and 9).
4. Look up ISBN `9780000000028` (10), add a new book (5), look it up, remove it (6), then confirm it is absent.
5. Run the acquisition counterexample (11), then search recommendation (12).

## Team roles


| Role | Member(s) | Responsibilities | Main files |
|---|---|---|---|
| A: Search Architect | Rohnahx Sajulga | Linear search, binary search, and the decision framework for when to use each | `src/search.c`, `tests/test_search.c` |
| B: Sort & Measure Engineer | Nina Tayo, Carl Joshua | Insertion, merge, heap, and quick sort; performance measurement and reporting | `src/sort.c`, `src/bench.c`, `tests/test_sort.c` |
| C: Hash & Integration Lead | Kurt Cambonga, Kier Villacura | Hash table and collision handling, integration of all modules, CO/PO/HW mapping | `src/hash.c`, `src/engine.c`, `src/main.c`, `tests/test_hash.c`, `tests/test_engine.c`, `tests/test_integration.c` |
| D: Divide-and-Conquer & Greedy Analyst | Joe Vincent Miranda | Formulating, implementing, and comparing the divide-and-conquer and greedy solutions | `src/dcg.c`, `tests/test_dcg.c` |
