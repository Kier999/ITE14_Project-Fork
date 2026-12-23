#include "dcg.h"

#include <assert.h>
#include <stdio.h>

static int brute_force(const AcquisitionItem *items, size_t count, int budget)
{
    unsigned int combinations;
    unsigned int limit = 1u << count;
    int best = 0;

    for (combinations = 0; combinations < limit; ++combinations) {
        int value = 0;
        int price = 0;
        size_t i;

        for (i = 0; i < count; ++i) {
            if ((combinations & (1u << i)) != 0u) {
                if (items[i].price < 0 || items[i].demand < 0) {
                    price = budget + 1;
                    break;
                }
                price += items[i].price;
                value += items[i].demand;
            }
        }
        if (price <= budget && value > best) {
            best = value;
        }
    }
    return best;
}

static void verify_selected(const AcquisitionItem *items, size_t count,
                            int budget, const bool *chosen, AcquisitionResult result)
{
    int cost = 0, value = 0;
    size_t selected = 0;
    for (size_t i = 0; i < count; ++i) {
        if (chosen[i]) {
            cost += items[i].price;
            value += items[i].demand;
            ++selected;
        }
    }
    assert(cost <= budget);
    assert(value == result.value);
    assert(selected == result.selected_count);
}

int main(void)
{
    AcquisitionItem standard[] = {
        {2, 3}, {3, 4}, {4, 5}
    };
    AcquisitionItem counterexample[] = {
        {10, 60}, {20, 100}, {30, 120}
    };
    AcquisitionResult greedy;
    AcquisitionResult dc;

    greedy = greedy_acquisition(standard, 3, 5);
    dc = dc_acquisition(standard, 3, 5);
    assert(dc.value == brute_force(standard, 3, 5));
    assert(dc.value == 7);
    printf("  Budget 5: exact optimum=%d, matches brute force.\n", dc.value);

    greedy = greedy_acquisition(counterexample, 3, 50);
    dc = dc_acquisition(counterexample, 3, 50);
    assert(dc.value == brute_force(counterexample, 3, 50));
    assert(dc.value == 220);
    assert(greedy.value == 160);
    assert(greedy.value < dc.value);
    printf("  Budget 50: Greedy=%d, D&C=%d (matches brute-force optimum).\n",
           greedy.value, dc.value);
    {
        bool g[3], d[3];
        AcquisitionResult traced_g, traced_d;
        assert(greedy_acquisition_selected(counterexample, 3, 50, g, &traced_g));
        assert(dc_acquisition_selected(counterexample, 3, 50, d, &traced_d));
        assert(g[0] && g[1] && !g[2]);
        assert(!d[0] && d[1] && d[2]);
        assert(traced_g.value == 160 && traced_d.value == 220);
        printf("  Selected books: greedy 1+2 (%d), D&C 2+3 (%d).\n",
               traced_g.value, traced_d.value);
        assert(greedy_acquisition_selected(counterexample, 3, 40, g, &traced_g));
        assert(dc_acquisition_selected(counterexample, 3, 40, d, &traced_d));
        assert(g[0] && g[1] && !g[2]);
        assert(d[0] && !d[1] && d[2]);
        assert(traced_d.value == 180);
        printf("  Custom budget 40: exact demand=%d, picks books 1+3.\n", traced_d.value);
        assert(!greedy_acquisition_selected(counterexample, 3, -1, g, &traced_g));
        assert(!dc_acquisition_selected(counterexample, 3, -1, d, &traced_d));
        puts("  Negative budget: both traced algorithms rejected input.");
    }


    assert(dc_acquisition(NULL, 0, 50).value == 0);
    assert(greedy_acquisition(NULL, 0, 50).value == 0);
    assert(dc_acquisition(counterexample, 3, 0).value == 0);
    assert(greedy_acquisition(counterexample, 3, 0).value == 0);
    puts("  Empty items and zero budget: both algorithms returned demand 0.");

    {
        AcquisitionItem free_items[] = {{0, 5}, {0, 7}, {1, 9}};
        assert(greedy_acquisition(free_items, 3, 0).value == 12);
        assert(dc_acquisition(free_items, 3, 0).value == 12);
        bool g[3], d[3];
        AcquisitionResult traced_g, traced_d;
        assert(greedy_acquisition_selected(free_items, 3, 0, g, &traced_g));
        assert(dc_acquisition_selected(free_items, 3, 0, d, &traced_d));
        assert(g[0] && g[1] && !g[2]);
        assert(d[0] && d[1] && !d[2]);
        verify_selected(free_items, 3, 0, g, traced_g);
        verify_selected(free_items, 3, 0, d, traced_d);
        printf("  Zero budget with free books: demand=%d, selected=%zu.\n",
               traced_d.value, traced_d.selected_count);

    }

    /* 300 random small cases: D&C must equal brute force, greedy never beats it. */
    {
        unsigned int state = 12345u;
        int round;
        for (round = 0; round < 300; ++round) {
            AcquisitionItem items[12];
            size_t count = 1u + (size_t)(state % 12u);
            size_t i;
            int budget;

            state = state * 1103515245u + 12345u;
            for (i = 0; i < count; ++i) {
                state = state * 1103515245u + 12345u;
                items[i].price = 1 + (int)((state >> 16) % 30u);
                state = state * 1103515245u + 12345u;
                items[i].demand = 1 + (int)((state >> 16) % 50u);
            }
            state = state * 1103515245u + 12345u;
            budget = 1 + (int)((state >> 16) % 80u);

            dc = dc_acquisition(items, count, budget);
            greedy = greedy_acquisition(items, count, budget);
            assert(dc.value == brute_force(items, count, budget));
            assert(greedy.value <= dc.value);
            assert(dc.selected_count <= count);
            assert((dc.value == 0) == (dc.selected_count == 0));
            bool g[12], d[12];
            AcquisitionResult traced_g, traced_d;
            assert(greedy_acquisition_selected(items, count, budget, g, &traced_g));
            assert(dc_acquisition_selected(items, count, budget, d, &traced_d));
            assert(traced_g.value == greedy.value);
            assert(traced_g.selected_count == greedy.selected_count);
            assert(traced_d.value == dc.value);
            assert(traced_d.selected_count == dc.selected_count);
            verify_selected(items, count, budget, g, traced_g);
            verify_selected(items, count, budget, d, traced_d);
        }
        printf("  %d random cases: exact D&C equals brute force; greedy never exceeded it.\n", round);
        puts("  Verified traced selections: cost <= budget, total demand and count agree.");
    }

    /* The recursive version now reports which items it chose. */
    dc = dc_acquisition(counterexample, 3, 50);
    assert(dc.selected_count == 2);

    puts("test_dcg.c: PASS");
    return 0;
}