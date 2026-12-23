#ifndef BENCH_H
#define BENCH_H

#include <stdbool.h>

/* Print all benchmark tables and save their results and inputs under results/. */
bool benchmark_run_all(void);

/* Read the saved benchmark outputs without modifying the catalog or CSVs. */
void benchmark_show_defense_evidence(void);
void benchmark_show_hash_explanation(void);
void benchmark_show_presentation_reference(void);

#endif
