#include "dcg.h"

#include <limits.h>
#include <stdint.h>
#include <stdbool.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

/*
 * Greedy by demand/price ratio.
 * Assuming an O(n log n) library qsort implementation, sorting dominates;
 * C11 itself does not guarantee qsort's algorithm or time bound.
 * Ω(n) for n<=1 or counting the scan.
 * Space: Θ(n) for copied sortable items.
 * No recursion: no recurrence.
 */
static int greedy_compare(const void *left, const void *right)
{
    const AcquisitionItem *a = (const AcquisitionItem *)left;
    const AcquisitionItem *b = (const AcquisitionItem *)right;

    if (a->price == 0 && b->price == 0) {
        return (b->demand > a->demand) - (b->demand < a->demand);
    }
    if (a->price == 0) {
        return -1;
    }
    if (b->price == 0) {
        return 1;
    }

    {
        long long left_ratio = (long long)a->demand * b->price;
        long long right_ratio = (long long)b->demand * a->price;
        if (left_ratio != right_ratio) {
            return left_ratio > right_ratio ? -1 : 1;
        }
    }
    return (b->demand > a->demand) - (b->demand < a->demand);
}

static bool valid_input(const AcquisitionItem *items, size_t count, int budget)
{
    size_t i;
    int total = 0;
    if (items == NULL || count == 0 || budget < 0 || budget == INT_MAX
        || count > SIZE_MAX / sizeof(*items)
        || (size_t)budget + 1 > SIZE_MAX / sizeof(int)) return false;
    for (i = 0; i < count; ++i) {
        if (items[i].price < 0 || items[i].demand < 0
            || items[i].demand > INT_MAX - total) return false;
        total += items[i].demand;
    }
    return true;
}

AcquisitionResult greedy_acquisition(const AcquisitionItem *items,
                                     size_t count,
                                     int budget)
{
    AcquisitionResult result;
    AcquisitionItem *copy;
    size_t i;
    clock_t start;
    int remaining;

    memset(&result, 0, sizeof(result));
    if (!valid_input(items, count, budget)) {
        return result;
    }

    copy = (AcquisitionItem *)malloc(count * sizeof(*copy));
    if (copy == NULL) {
        return result;
    }
    memcpy(copy, items, count * sizeof(*copy));

    start = clock();
    qsort(copy, count, sizeof(*copy), greedy_compare);

    remaining = budget;
    for (i = 0; i < count; ++i) {
        if (copy[i].price >= 0 && copy[i].price <= remaining
            && copy[i].demand > 0) {
            remaining -= copy[i].price;
            result.value += copy[i].demand;
            ++result.selected_count;
        }
    }

    result.elapsed_seconds = (double)(clock() - start)
                           / (double)CLOCKS_PER_SEC;
    free(copy);
    return result;
}

/* Indexed items retain original book numbers after the ratio sort.
   This traced variant shares the benchmark's ratio comparator and rule;
   tied, equivalent items are ordered by their original number. The
   existing benchmark path keeps its original compact record layout. */
typedef struct {
    AcquisitionItem item;
    size_t index;
} RankedItem;

static int ranked_compare(const void *left, const void *right)
{
    const RankedItem *a = left;
    const RankedItem *b = right;
    int order = greedy_compare(&a->item, &b->item);
    if (order != 0) return order;
    return (a->index > b->index) - (a->index < b->index);
}

bool greedy_acquisition_selected(const AcquisitionItem *items, size_t count,
                                 int budget, bool *chosen,
                                 AcquisitionResult *result)
{
    if (result == NULL) return false;
    memset(result, 0, sizeof(*result));
    if (chosen == NULL || !valid_input(items, count, budget) ||
        count > SIZE_MAX / sizeof(RankedItem) ||
        count > SIZE_MAX / sizeof(*chosen)) return false;
    memset(chosen, 0, count * sizeof(*chosen));
    RankedItem *ranked = malloc(count * sizeof(*ranked));
    if (ranked == NULL) return false;
    for (size_t i = 0; i < count; ++i) {
        ranked[i].item = items[i];
        ranked[i].index = i;
    }

    clock_t start = clock();
    qsort(ranked, count, sizeof(*ranked), ranked_compare);
    int remaining = budget;
    for (size_t i = 0; i < count; ++i) {
        const AcquisitionItem *item = &ranked[i].item;
        if (item->price <= remaining && item->demand > 0) {
            remaining -= item->price;
            result->value += item->demand;
            ++result->selected_count;
            chosen[ranked[i].index] = true;
        }
    }
    result->elapsed_seconds = (double)(clock() - start) / CLOCKS_PER_SEC;
    free(ranked);
    return true;
}

/*
 * 0/1 knapsack DP for one block of m items.
 * dp[b] = best total demand using these items with a budget of at most b.
 * Time: O(m(B+1)); loops can be shorter when items exceed the budget.
 * Space: Θ(B). No recursion.
 */
static int *knapsack_half(const AcquisitionItem *items,
                          size_t count,
                          int budget)
{
    int *dp;
    size_t i;
    int b;

    dp = (int *)malloc(((size_t)budget + 1) * sizeof(*dp));
    if (dp == NULL) {
        return NULL;
    }
    for (b = 0; b <= budget; ++b) {
        dp[b] = 0;
    }

    for (i = 0; i < count; ++i) {
        if (items[i].price < 0 || items[i].demand < 0) {
            continue;
        }
        for (b = budget; b >= items[i].price; --b) {
            int candidate = dp[b - items[i].price] + items[i].demand;
            if (candidate > dp[b]) {
                dp[b] = candidate;
            }
        }
    }
    return dp;
}

/*
 * Recursive divide-and-conquer step (Hirschberg-style).
 *   Divide : split the items into a left half and a right half.
 *   Conquer: run the DP on each half, which tells us the best value of each
 *            half for every budget 0..B.
 *   Combine: pick the budget split s that maximises left_dp[s]+right_dp[B-s],
 *            then solve the left half with budget s and the right half with
 *            budget B-s, recursively, until one item is left.
 * The two DP arrays are freed before recursing, so only Θ(B) is held at once.
 *
 * Time: T(n,B) <= O(n(B+1)) + T(n/2,s) + T(n/2,B-s).
 * The child budgets add up to B, so level k's budget-dependent work is
 * O((n/2^k)*B) and the sum
 * over all levels is O(nB + n log n), including per-item overhead
 * when a child budget is zero. Space: Θ(B) arrays plus Θ(log n) recursion depth.
 * Unlike a single split, this also recovers which items were chosen.
 * Returns false on allocation failure.
 */
static bool dc_solve(const AcquisitionItem *items,
                     size_t count,
                     int budget,
                     int *value,
                     size_t *selected,
                     bool *chosen)
{
    int *left_dp;
    int *right_dp;
    size_t middle;
    int split;
    int best_split = 0;
    int best_value = -1;

    if (count == 0 || budget < 0) {
        return true;
    }
    if (count == 1) {
        if (items[0].price >= 0 && items[0].demand > 0
            && items[0].price <= budget) {
            *value += items[0].demand;
            ++*selected;
            if (chosen != NULL) chosen[0] = true;
        }
        return true;
    }

    middle = count / 2;
    left_dp = knapsack_half(items, middle, budget);
    right_dp = knapsack_half(items + middle, count - middle, budget);
    if (left_dp == NULL || right_dp == NULL) {
        free(left_dp);
        free(right_dp);
        return false;
    }

    for (split = 0; split <= budget; ++split) {
        int candidate = left_dp[split] + right_dp[budget - split];
        if (candidate > best_value) {
            best_value = candidate;
            best_split = split;
        }
    }
    free(left_dp);
    free(right_dp);

    return dc_solve(items, middle, best_split, value, selected, chosen)
        && dc_solve(items + middle, count - middle,
                    budget - best_split, value, selected,
                    chosen == NULL ? NULL : chosen + middle);
}

/* Worst-case: O(n(B+1) + n log n), see dc_solve(). Space: O(B + log n).
   For the interactive version, the caller owns the additional count flags. */
static bool dc_acquisition_impl(const AcquisitionItem *items, size_t count,
                                int budget, bool *chosen,
                                AcquisitionResult *result)
{
    if (result == NULL) return false;
    memset(result, 0, sizeof(*result));
    if (!valid_input(items, count, budget)) return false;
    if (chosen != NULL) {
        if (count > SIZE_MAX / sizeof(*chosen)) return false;
        memset(chosen, 0, count * sizeof(*chosen));
    }

    clock_t start = clock();
    bool ok = dc_solve(items, count, budget, &result->value,
                       &result->selected_count, chosen);
    result->elapsed_seconds = (double)(clock() - start) / CLOCKS_PER_SEC;
    if (!ok) {
        result->value = 0;
        result->selected_count = 0;
        if (chosen != NULL) memset(chosen, 0, count * sizeof(*chosen));
    }
    return ok;
}

AcquisitionResult dc_acquisition(const AcquisitionItem *items,
                                 size_t count, int budget)
{
    AcquisitionResult result;
    (void)dc_acquisition_impl(items, count, budget, NULL, &result);
    return result;
}

bool dc_acquisition_selected(const AcquisitionItem *items, size_t count,
                             int budget, bool *chosen,
                             AcquisitionResult *result)
{
    if (chosen == NULL) {
        if (result != NULL) memset(result, 0, sizeof(*result));
        return false;
    }
    return dc_acquisition_impl(items, count, budget, chosen, result);
}
