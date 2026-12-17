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
- `tests/`: hash and sort edge-case tests.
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

Loading replaces existing catalog contents. Quoted CSV fields and doubled quotes are supported. Saving preserves the current array order, including a sorted order.

## Seeded generation

`catalog_generate_random(catalog, count, seed)` replaces catalog contents. It generates unique IDs and ISBNs and is repeatable with the same seed and catalog count.

## Complexity summary

- Linear search: average/worst `Θ(n)`, auxiliary `Θ(1)`.
- Binary search: `Θ(log n)` average/worst, recursive auxiliary `Θ(log n)`.
- Insertion sort: `Θ(n)` sorted, `Θ(n²)` average/worst.
- Recursive/iterative merge: `Θ(n log n)` all cases, `Θ(n)` auxiliary.
- Heap sort: `Θ(n log n)` average/worst, `Θ(1)` auxiliary.
- Quick sort: `Θ(n log n)` average, `Θ(n²)` worst, `Θ(log n)` stack with smaller-side recursion.
- Hash average: expected `Θ(1)` operations; worst `Θ(n)` probing.
- Greedy knapsack: `Θ(n log n)` due to sorting and `Θ(n)` auxiliary.
- Divide-and-conquer knapsack: `Θ(nB)` and `Θ(n+B)` working storage.

## Benchmark outputs

`bench` writes:

- `sorting_bench.csv`
- `hash_bench.csv`
- `search_break_even.csv`
- `dcg_bench.csv`

All CPU timings are measured with `clock()` and are reported as newly measured values, not preselected benchmark claims.

## Team roles

## Team roles

| Role | Member(s) | Responsibilities | Main files |
|---|---|---|---|
| A: Search Architect | Rohnahx Sajulga | Linear search, binary search, and the decision framework for when to use each | `src/search.c`, `tests/test_search.c` |
| B: Sort & Measure Engineer | Nina Tayo, Carl Joshua | Insertion, merge, heap, and quick sort; performance measurement and reporting | `src/sort.c`, `src/bench.c`, `tests/test_sort.c` |
| C: Hash & Integration Lead | Kurt Cambonga, Kier Villacura | Hash table and collision handling, integration of all modules, CO/PO/HW mapping | `src/hash.c`, `src/engine.c`, `src/main.c`, `tests/test_hash.c`, `tests/test_engine.c`, `tests/test_integration.c` |
| D: Divide-and-Conquer & Greedy Analyst | Joe Vincent Miranda | Formulating, implementing, and comparing the divide-and-conquer and greedy solutions | `src/dcg.c`, `tests/test_dcg.c` |
