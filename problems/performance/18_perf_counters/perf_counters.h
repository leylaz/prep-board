#ifndef PERF_COUNTERS_H
#define PERF_COUNTERS_H

/* Hardware performance counters through perf_event_open(2), plus two microbenchmarks (C11, Linux only). */

#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

/* ---- Counter group ------------------------------------------------------- */

enum {
    COUNTER_CYCLES = 0,       /* PERF_COUNT_HW_CPU_CYCLES, the group leader */
    COUNTER_INSTRUCTIONS,     /* PERF_COUNT_HW_INSTRUCTIONS */
    COUNTER_L1D_READ_MISSES,  /* PERF_TYPE_HW_CACHE: L1D, OP_READ, RESULT_MISS */
    COUNTER_BRANCH_MISSES,    /* PERF_COUNT_HW_BRANCH_MISSES */
    COUNTER_COUNT
};

typedef struct {
    int fd[COUNTER_COUNT]; /* -1 when not open. fd[COUNTER_CYCLES] is the group leader. */
} counter_group;

typedef struct {
    uint64_t cycles;
    uint64_t instructions;
    uint64_t l1d_read_misses;
    uint64_t branch_misses;
    uint64_t time_enabled; /* ns the group was enabled (PERF_FORMAT_TOTAL_TIME_ENABLED) */
    uint64_t time_running; /* ns it was actually on the PMU. Less than time_enabled means multiplexing. */
} counter_values;

/*
 * Open the four counters as one group (all scheduled on the PMU together or not at all),
 * for the calling thread on any CPU, user space only (exclude_kernel and exclude_hv set),
 * created disabled. Read format: PERF_FORMAT_GROUP plus both TOTAL_TIME flags.
 * Returns 0, or -errno from the first perf_event_open that failed, after closing any
 * counters already opened. Typical failures:
 *   -EACCES / -EPERM: perf_event_paranoid (or a container) blocks access.
 *   -ENOENT / -EOPNOTSUPP / -ENODEV: no PMU (many VMs, WSL2) or an event this CPU lacks.
 */
int counters_open(counter_group *g);

/* Reset and enable the whole group (PERF_IOC_FLAG_GROUP). Returns 0 or -errno. */
int counters_start(counter_group *g);

/* Disable the whole group and read it into *out. Returns 0 or -errno. */
int counters_stop(counter_group *g, counter_values *out);

/* Close every open fd and set it to -1. Safe to call twice. */
void counters_close(counter_group *g);

/* instructions / cycles. Returns 0 when cycles is 0. */
double counters_ipc(const counter_values *v);

/* events per 1000 instructions. Returns 0 when instructions is 0. */
double counters_mpki(uint64_t events, uint64_t instructions);

/* ---- Microbenchmarks ----------------------------------------------------- */

/* One node per 64 B cache line. */
typedef struct chase_node {
    struct chase_node *next;
    char pad[56];
} chase_node;

/*
 * Allocate bytes / 64 nodes (64-byte aligned) and link them into one random cycle
 * (Sattolo's algorithm, with your own seeded PRNG) so that every load misses in the
 * caches and the prefetchers cannot guess the next address.
 * Returns node 0 of the allocation (the cycle passes through every node, so any start
 * works, and chase_destroy can free from it), or NULL if bytes < 64 or allocation fails.
 */
chase_node *chase_build(size_t bytes, uint64_t seed);

/* Free a list from chase_build. */
void chase_destroy(chase_node *head);

/* Follow next `steps` times from start and return where it ends. Each load depends on the last. */
chase_node *chase_run(chase_node *start, size_t steps);

/* Sum a[0..n). Independent loads, so the hardware prefetcher and out-of-order core can overlap them. */
uint64_t stream_sum(const uint64_t *a, size_t n);

#ifdef __cplusplus
}
#endif

#endif /* PERF_COUNTERS_H */
