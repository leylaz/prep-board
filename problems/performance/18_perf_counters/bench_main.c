/* Driver for the measurement run (not a test). Prints IPC and MPKI for both microbenchmarks.
 *   cmake --build --preset release --target perf_counters_main
 *   ./build/release/problems/performance/18_perf_counters/perf_counters_main
 */
#include "perf_counters.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define BYTES ((size_t)64 << 20) /* 64 MiB, far bigger than any L2 or LLC slice */

static void print_row(const char *name, const counter_values *v) {
    printf("%-14s %14llu %14llu %6.3f %10.3f %10.3f", name, (unsigned long long)v->cycles,
           (unsigned long long)v->instructions, counters_ipc(v), counters_mpki(v->l1d_read_misses, v->instructions),
           counters_mpki(v->branch_misses, v->instructions));
    if (v->time_running < v->time_enabled) printf("   (multiplexed: ran %.0f%% of the time)",
                                                  100.0 * (double)v->time_running / (double)v->time_enabled);
    printf("\n");
}

int main(void) {
    counter_group g;
    int rc = counters_open(&g);
    if (rc != 0) {
        fprintf(stderr, "counters_open failed: %s\n", strerror(-rc));
        fprintf(stderr, "Check /proc/sys/kernel/perf_event_paranoid (needs <= 2 for user-space counting).\n");
        return 1;
    }

    chase_node *list = chase_build(BYTES, 0x9E3779B97F4A7C15ull);
    uint64_t *array = malloc(BYTES);
    if (!list || !array) {
        fprintf(stderr, "allocation failed (or chase_build is not implemented)\n");
        return 1;
    }
    const size_t n = BYTES / sizeof(uint64_t);
    for (size_t i = 0; i < n; ++i) array[i] = i;

    /* Warm up: fault in every page and train the TLBs before measuring. */
    volatile void *sink = chase_run(list, BYTES / 64);
    volatile uint64_t sum = stream_sum(array, n);

    printf("%-14s %14s %14s %6s %10s %10s\n", "benchmark", "cycles", "instructions", "IPC", "L1D MPKI", "br MPKI");

    counter_values v;
    counters_start(&g);
    sink = chase_run(list, (size_t)20 * 1000 * 1000);
    counters_stop(&g, &v);
    print_row("pointer chase", &v);

    counters_start(&g);
    sum = stream_sum(array, n);
    counters_stop(&g, &v);
    print_row("sequential sum", &v);

    (void)sink;
    (void)sum;
    chase_destroy(list);
    free(array);
    counters_close(&g);
    return 0;
}
