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
- `results/`: benchmark measurements and the exact synthetic input datasets.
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

## Generate and inspect datasets in the menu

From the project root, run `make run`.

- Option **1** asks how many books to generate (1–10,000), using the fixed seed 2026.
- Option **3** saves your current catalog to a CSV path you type (for example, `books_1000.csv`).
- Option **4** lists every book and shows the total count.
- Option **13** executes the same benchmark harness as `make bench`, prints the measurement tables, and exports both the results and the exact inputs. It does not replace the catalog you are currently working with.

## Benchmark outputs

Run `make bench` from the project root, or select option 13 in the menu. The program creates `results/` automatically and writes these measurements:

- `sorting_bench.csv`
- `hash_bench.csv`
- `search_break_even.csv`
- `dcg_bench.csv`

The same run also writes the following **input datasets**, separately from the measurements:

| File in `results/` | Contents |
|---|---|
| `dataset_sort_<pattern>_<size>.csv` | 12 book CSVs: sorted, reverse and random order, each with 100, 500, 1,000 or 5,000 books |
| `dataset_search_5000.csv` | 5,000 books in price order (the starting order used for the sort and linear search) |
| `dataset_hash_operations.csv` | Exact measured key operations in order, grouped by target load, with expected outcomes |
| `dataset_acquisition_items.csv` | Individual item prices, demands, seed, and budget for every random/correlated experiment and the hand-made counterexample |

The book datasets can be opened in Excel/VS Code or loaded through menu option 2. For example, enter `results/dataset_sort_random_5000.csv` and then select option 4 to see the 5,000 books. The hash and acquisition inputs have different CSV formats because they represent operations and item requests rather than books.

Sorting measurements cover 100, 500, 1,000, and 5,000 records across sorted, reversed, and random inputs (three runs per case). The patterns use the same unique book IDs and ISBNs, with a deterministic shuffle for random order. Dataset export is outside the measured sorting time. Old measurements from before the shuffle change should be regenerated. Search uses ID `(i * 7919u) % 5000 + 1` for query number i (zero-based), 20,000 linear queries and 1,000,000 binary queries on the ID-sorted version of the same dataset. The search CSV reports predicted aggregate costs using measured per-operation costs, not independently timed query batches.

Hash comparisons use average probes per operation at target loads 0.25, 0.50, 0.75, and 0.90; the fixed capacity is 1009. The hash benchmark checks each lookup, deletion, and the surviving probe chains.

All CPU timings are measured with `clock()` and are reported as newly measured values, not preselected benchmark claims. The data are synthetic, not an actual library's records. Timings depend on the machine. Running benchmarks again replaces the CSVs, and `make clean` deletes them. The generated `results/` folder is ignored by Git by default; to share the benchmark evidence on GitHub after reviewing it, use `git add -f results/*.csv` and commit it. Alternatively, share the CSVs directly.

## Demo checklist

1. Run `make test` and `make bench` from the project root.
2. Run `make run`, pick option 2, enter `data/books.csv`, then list the catalog (4).
3. Try binary search (9) before sorting; it should refuse. Sort by ID (7), then search ID 2 (8 and 9).
4. Look up ISBN `9780000000028` (10), add a new book (5), look it up, remove it (6), then confirm it is absent.
5. Run the acquisition counterexample (11), then search recommendation (12).
6. Select option 13 and open the generated CSV inputs and measurements in results/

## Team roles


| Role | Member(s) | Responsibilities | Main files |
|---|---|---|---|
| A: Search Architect | Rohnahx Sajulga | Linear search, binary search, and the decision framework for when to use each | `src/search.c`, `tests/test_search.c` |
| B: Sort & Measure Engineer | Nina Tayo, Carl Joshua | Insertion, merge, heap, and quick sort; performance measurement and reporting | `src/sort.c`, `src/bench.c`, `tests/test_sort.c` |
| C: Hash & Integration Lead | Kurt Cambonga, Kier Villacura | Hash table and collision handling, integration of all modules, CO/PO/HW mapping | `src/hash.c`, `src/engine.c`, `src/main.c`, `tests/test_hash.c`, `tests/test_engine.c`, `tests/test_integration.c` |
| D: Divide-and-Conquer & Greedy Analyst | Joe Vincent Miranda | Formulating, implementing, and comparing the divide-and-conquer and greedy solutions | `src/dcg.c`, `tests/test_dcg.c` |
