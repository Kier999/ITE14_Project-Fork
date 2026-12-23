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
- Option **4** shows 20 books per page, total count, and the current page. Use 1 for next, 2 for previous, 3 to jump to a page, 4 for first, 5 for last, and 0 to return to the main menu.
- Option **13** executes the same benchmark harness as `make bench`, prints the measurement tables, and exports both the results and the exact inputs. It does not replace the catalog you are currently working with.
- Option **14** opens a menu of all 20 generated CSV files. Choices 1–13 load the original book datasets into the catalog and preview the first 10 books. Choices 14–20 view the hash/acquisition input records and the five benchmark measurement CSVs, 20 rows per page, without replacing the catalog.

## Benchmark outputs

Run `make bench` from the project root, or select option 13 in the menu. The program creates `results/` automatically and writes these measurements:

- `sorting_bench.csv` (time, comparisons, record moves and actual swaps)
- `hash_bench.csv`
- `search_break_even.csv`
- `search_metrics.csv` (measured sort and per-query costs, with sample counts)
- `dcg_bench.csv`

The same run also writes the following **input datasets**, separately from the measurements:

| File in `results/` | Contents |
|---|---|
| `dataset_sort_<pattern>_<size>.csv` | 12 book CSVs: sorted, reverse and random order, each with 100, 500, 1,000 or 5,000 books |
| `dataset_search_5000.csv` | 5,000 books in price order (the starting order used for the sort and linear search) |
| `dataset_hash_operations.csv` | Exact measured key operations in order, grouped by target load, with expected outcomes |
| `dataset_acquisition_items.csv` | Individual item prices, demands, seed, and budget for every random/correlated experiment and the hand-made counterexample |

The book datasets can be opened in Excel/VS Code, loaded through menu option 14 by number, or loaded through option 2 by supplying their paths. For example, after running the benchmarks, select option 14, then choice 12 (random - 5000 books). The exact original input order is imported, and the first 10 records are displayed. Menu option 4 lets you browse all 5,000 books in 250 pages of 20; options 7–10 allow you to sort and search them. Loading replaces the current catalog, so save it first if needed. Loading does not certify a sorted state; use option 7 before binary search.

The hash and acquisition inputs and benchmark measurements have different CSV formats because they are not regular catalog records. With option 14, select entries 14–20 to explore them without changing your book catalog. Entry 15 opens the acquisition case loader; the other entries open the original CSV viewer. Enter 1 for the next CSV page or 0 to return to the main menu. If a file has not been created, run option 13 or `make bench` first.

Sorting measurements cover 100, 500, 1,000, and 5,000 records across sorted, reversed, and random inputs (three runs per case). The patterns use the same unique book IDs and ISBNs, with a deterministic shuffle for random order. Dataset export is outside the measured sorting time. A swap exchanges two book records and counts as three record moves (temporary copy, first assignment, second assignment). The separate `swaps` column counts exchanges only; insertion and both merge variants use shifts/copies instead of pairwise exchanges, so they may have zero swaps even when their move counts are high. Menu option 7 reports both counts for a sort. Old measurements from before the shuffle change should be regenerated. Search uses ID `(i * 7919u) % 5000 + 1` for query number i (zero-based), 20,000 linear queries and 1,000,000 binary queries on the ID-sorted version of the same dataset. The search CSV reports predicted aggregate costs using measured per-operation costs, not independently timed query batches.

Hash comparisons use average probes per operation at target loads 0.25, 0.50, 0.75, and 0.90; the fixed capacity is 1009. The hash benchmark checks each lookup, deletion, and the surviving probe chains.

All CPU timings are measured with `clock()` and are reported as newly measured values, not preselected benchmark claims. The data are synthetic, not an actual library's records. Timings depend on the machine. Running benchmarks again replaces the CSVs. `make clean` removes the build/ directory only and preserves all files in results/. The generated `results/` folder is ignored by Git by default; to share the benchmark evidence on GitHub after reviewing it, use `git add -f results/*.csv` and commit it. Alternatively, share the CSVs directly.

## Demo checklist

1. Run `make test` and `make bench` from the project root.
2. Run `make run`, pick option 2, enter `data/books.csv`, then list the catalog (4).
3. Try binary search (9) before sorting; it should refuse. Sort by ID (7), then search ID 2 (8 and 9).
4. Look up ISBN `9780000000028` (10), add a new book (5), look it up, remove it (6), then confirm it is absent.
5. Run the acquisition counterexample (11), then search recommendation (12).
6. Select option 13 to generate the CSV inputs and measurements in `results/`.
7. Select option 14, then 12 to load the 5,000-book random sorting input. Select 14 again and choose 16 to inspect the saved sorting benchmark measurements.

## Team roles


| Role | Member(s) | Responsibilities | Main files |
|---|---|---|---|
| A: Search Architect | Rohnahx Sajulga | Linear search, binary search, and the decision framework for when to use each | `src/search.c`, `tests/test_search.c` |
| B: Sort & Measure Engineer | Nina Tayo, Carl Joshua | Insertion, merge, heap, and quick sort; performance measurement and reporting | `src/sort.c`, `src/bench.c`, `tests/test_sort.c` |
| C: Hash & Integration Lead | Kurt Cambonga, Kier Villacura | Hash table and collision handling, integration of all modules, CO/PO/HW mapping | `src/hash.c`, `src/engine.c`, `src/main.c`, `tests/test_hash.c`, `tests/test_engine.c`, `tests/test_integration.c` |
| D: Divide-and-Conquer & Greedy Analyst | Joe Vincent Miranda | Formulating, implementing, and comparing the divide-and-conquer and greedy solutions | `src/dcg.c`, `tests/test_dcg.c` |

### Explore the DCG benchmark inputs and book demand

Run option **13** (or `make bench`) first to export the exact acquisition
inputs. Then use option **11** (also available from option **14**, entry 15)
to choose the random or correlated dataset, 10/100/1000 candidate books,
and trial 1–5. The loader reads the original price, demand, and budget
from `results/dataset_acquisition_items.csv`, shows 20 rows per page,
and reruns both acquisition algorithms on that one exact dataset.
The built-in 3-book counterexample is available without generating files.
Choose 4 in the acquisition menu to browse the complete original CSV.

Demand is a simulated score for expected interest in a candidate book;
it is not the catalog's inventory (copies available). The separate
acquisition dataset preserves the catalog's CSV format and sorting
benchmark record size. The reported benchmark summary averages five
trials per size and case; the loaded trial is an individual result.

### Read benchmark tables in the terminal

The benchmark and acquisition menus, individual sorting/search measurements,
and acquisition comparisons use ASCII borders. Option 14 displays the saved
CSV values in aligned, bordered columns, with 20 rows per page. If a table
has too many columns for a normally sized terminal, it is split into
stacked panels with matching original row numbers. The CSV contents,
algorithm inputs, and benchmark calculations are unchanged.

### Interactive 0/1 knapsack demonstration

Select main menu **11**, then **5**, and enter a budget from 0 through 60.
The three candidate books are the existing benchmark counterexample:
A (price 10, demand 60), B (20, 100), and C (30, 120). The demonstration
displays demand/price ratios, a bordered dynamic programming table, the
0/1 decision for each book, each strategy's total cost and demand,
remaining budget, and optimality gap.

The teaching table uses the include-or-skip recurrence
`dp[i][b] = max(dp[i-1][b], demand[i-1] + dp[i-1][b-price[i-1]])`
when the book fits (otherwise it skips the book). Each row reads only the
previous row, so each book is selected at most once. The final table is
traced backward to reconstruct an optimal selection, and the result is
verified against the existing divide-and-conquer solver. The demo shows
every tenth capacity plus the exact chosen budget; all integer capacities
up to the chosen budget are calculated. Budget 50 yields greedy demand
160 and optimal demand 220 (27.2727% gap).

This small table is for explanation, not part of the timing benchmark.
The existing benchmark algorithms, files, and experimental inputs are
unchanged, and the demo does not modify the catalog.

### DCG formulas and benchmark calculations

The menu 11 comparisons show the actual budget calculation, an example
demand/price ratio, the divide-and-conquer budget-split relationship,
and the substituted optimality-gap calculation. The knapsack lesson
also shows the selected-book demand/cost arithmetic and the final DP
cell calculation. Option 13 (or `make bench`) shows a bordered table
of each of the five individual gap percentages and their mean for
each generated dataset size and pattern. The average uses the full
precision gap values, not the rounded display values.

For a generated input, budget is `max(1, floor(total price / 3))`.
The fixed counterexample or interactive teaching budget is supplied
separately. Gap percentage is
`100 * (optimal demand - greedy demand) / optimal demand`, defined
as zero when optimal demand is zero. Mean gap is the sum of the five
trial gaps divided by five, **not** a gap calculated from the mean
demand values. The timed algorithm implementations and CSV schemas
are unchanged.

### Selected books, custom acquisition budget, and hash lookup statistics

Option **11**, entries **1–3**, now shows the selected book numbers for both
algorithms, with a 0/1 decision, price and demand. The numbers refer to the
original candidate rows in the acquisition dataset, not the regular catalog.
The comparison also reports total cost, chosen count, and remaining budget.
Books skipped by both algorithms are omitted; the selected rows are paginated
20 at a time. The program verifies each selection's summed cost, demand, and
selected count before displaying it. Equal greedy candidate records may be
interchanged without changing the objective; the interactive version uses
the original item number as a deterministic tie-breaker. D&C traces the
original recursion's chosen items directly.

Select **11 → 6** to load the built-in example, random or correlated
benchmark items and supply a budget from zero to the sum of all their prices.
Custom experiments are separated from the saved benchmark averages and do
not modify the CSVs or the regular catalog. Entry 5 remains the smaller
step-by-step DP teaching demonstration.

Option **10** displays the number of probes and collisions for **that one
ISBN lookup**, plus the hash table's live occupancy, capacity, tombstones,
and load factor (occupied slots / capacity). A probe is a slot inspected,
including a matching or empty slot; this project's collision counter counts
nonmatching occupied slots and skipped tombstones. The counters are obtained
as the difference between the hash table's real cumulative counters before
and after the lookup, without resetting them. The normal table resizes
before the live occupancy would exceed 0.75.

The existing benchmark inputs and non-timing measurements are preserved.
The new trace functions do not replace the compact greedy benchmark path;
D&C's optional selection flags are used only for interactive output.
CPU timings may vary when rerunning the benchmarks.


### Presentation evidence and why the load-factor ceiling is 0.75

Run `make bench` or option 13 first. Option **15** reads the generated
CSV files; it does not run another timed benchmark or change the catalog.
Choose 1 for the slide-by-slide current evidence: search component costs,
break-even calculation and query totals, sorting timings/comparisons/moves/
swaps for 5,000 books, growth checks, merge variants, hash probes/tombstones,
and acquisition gap results. Run `make test` to verify the six test suites.
Option 14 also exposes the underlying input datasets and measurements.

Choose 2 for the hash-load explanation using the actual saved probe totals.
Load factor = live keys / capacity. A 0.75 ceiling leaves about 25% of slots
empty before deletions, balancing memory use with short probe chains. In
the normal catalog, the hash table grows before an insertion would exceed
75% live load. In the fixed-capacity benchmark, resizing is disabled, so
the program can compare 0.25, 0.50, 0.75 and 0.90 directly. The evidence
shows occupied and empty slots, total misses divided by the number of miss
queries, and the ratio of miss probes at 0.90 versus 0.75. Hit and miss
measurements precede deletion; tombstone counts follow deletion. There is
no universally optimal threshold, and poor key distribution can still
produce O(n) worst-case lookups.

Choose 3 to reference numerical claims in the original defense deck. These
are explicitly historical slide-reported values, not measurements produced
by this version. The earlier supplied results and the revised benchmark
do not reproduce every old slide number. Use option 15, choice 1, to
replace outdated slide numbers with the latest real measurements. The
measured CPU times vary; input changes can also affect operation counts.

### Catalog pagination and timing units

Option 4 shows 20 records at a time and supports next/previous, page jump,
first and last page. Changing the displayed page does not change the
catalog, sort order, or saved dataset.

The live sorting, linear search, binary search, ISBN lookup, acquisition,
knapsack comparison, and runtime search recommendation display CPU
timings in milliseconds (ms) and microseconds (us). One millisecond is
1,000 microseconds. Single very fast searches can read zero because
`clock()` has finite resolution. Use repeated benchmark averages for
more dependable comparisons. The 0/1 knapsack demonstration reports the
greedy and D&C verification routines' timing, not the teaching table.
The benchmark and presentation evidence show converted timings; the
existing CSV columns remain in seconds so previous tools remain compatible.
Search totals are estimated from measured component costs, and per-sort
and acquisition benchmark timings are averages, not total run duration.
The benchmark also prints the total CPU time for the entire benchmark run
(including dataset generation/export and overhead).

`make clean` only removes compiled files and temporary test outputs under
`build/`; it deliberately leaves `results/` and its CSVs alone.
`make bench` or option 13 still overwrites the named benchmark outputs,
so commit or copy a run before rerunning if you need its exact historical
measurements.


### Edge case demonstration (option 16)

Select option 16 and choose sorting, catalog/search validation, hashing,
acquisition, or all examples. Each case shows the expected result, actual
function output, explanation, source function, and PASS/FAIL. All examples
operate on scratch data, not your active catalog or benchmark CSVs.
The intentionally invalid CSV fixture is `data/edge_invalid_catalog.csv`;
it contains a valid first book and a duplicate ID in the second row, so
the import must be rejected and the scratch catalog preserved.

Run `make edge` to execute all demonstrations from the terminal; it returns
a nonzero status if any demonstrated case fails. `make test` still runs the
six original automated test suites. The implementation lives in
`src/edge_cases.c`, using the existing functions from sort.c, search.c,
engine.c, hash.c, and dcg.c. The demo does not change the algorithms,
measurement CSVs, or their schemas. It also explains that checkout and
multiple-copy bounded knapsack are outside the current system's scope.


### Detailed automated test report (option 17)

Run `make test` in the project root. It runs the six existing test
executables, prints their real exit status plus observations printed after
assertions, and saves the output to `results/test_report.txt`. The sorting
suite reports the number of combinations tested; DCG reports its
brute-force cross-checks and the actual three-book counterexample.
A failed test still produces a report and a nonzero exit status.
Select option 17 to read the last saved report inside the catalog system.
The report has a UTC run timestamp; rerun `make test` after changing the
code. `make clean` preserves it along with the benchmark CSVs.
The edge case demonstration (option 16 or `make edge`) is separate.
