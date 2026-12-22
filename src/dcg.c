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
                     size_t *selected)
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

    return dc_solve(items, middle, best_split, value, selected)
        && dc_solve(items + middle, count - middle,
                    budget - best_split, value, selected);
}

/* Worst-case: O(n(B+1) + n log n), see dc_solve(). Space: O(B + log n). */
AcquisitionResult dc_acquisition(const AcquisitionItem *items,
                                 size_t count,
                                 int budget)
{
    AcquisitionResult result;
    clock_t start;

    memset(&result, 0, sizeof(result));
    if (!valid_input(items, count, budget)) {
        return result;
    }

    start = clock();
    if (!dc_solve(items, count, budget, &result.value,
                  &result.selected_count)) {
        result.value = 0;
        result.selected_count = 0;
    }
    result.elapsed_seconds = (double)(clock() - start)
                           / (double)CLOCKS_PER_SEC;
    return result;
}