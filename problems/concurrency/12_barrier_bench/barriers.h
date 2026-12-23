#ifndef BARRIERS_H
#define BARRIERS_H

/* Barrier implementations and a timing harness (C11 atomics + pthreads). */

#include <stddef.h>

#ifdef __cplusplus
extern "C" {
#endif

/* Cache-line size used for padding. 64 B on x86, 128 B covers Apple M-series and
 * Intel's adjacent-line prefetcher, which pulls lines in 128 B pairs. */
#define BARRIER_CACHE_LINE 128

/* Most threads any barrier must support. */
#define BARRIER_MAX_THREADS 256

typedef enum {
    BARRIER_PTHREAD = 0,   /* wrapper around pthread_barrier_t */
    BARRIER_SENSE,         /* centralized sense-reversing: one counter, one sense flag */
    BARRIER_TREE,          /* software combining tree with fan-in `fan_in` */
    BARRIER_DISSEMINATION, /* dissemination barrier: ceil(log2 N) rounds of pairwise flags */
    BARRIER_KIND_COUNT
} barrier_kind;

typedef struct barrier barrier; /* opaque: define it in barriers.c */

/*
 * Create a barrier for exactly `nthreads` threads (1 <= nthreads <= BARRIER_MAX_THREADS).
 * `fan_in` (>= 2) is used only by BARRIER_TREE, the others ignore it.
 * Returns NULL on invalid arguments or allocation failure.
 * Per-thread and per-node data must be padded to BARRIER_CACHE_LINE.
 */
barrier *barrier_create(barrier_kind kind, unsigned nthreads, unsigned fan_in);

/*
 * Called once per episode by each thread with its own tid in [0, nthreads).
 * Returns only after all nthreads threads have called it for this episode.
 * Everything a thread wrote before calling it must be visible to every thread
 * after it returns (release on arrival, acquire on departure).
 * Must be reusable for any number of episodes without reinitialization, and must
 * make progress when there are more threads than CPUs (spin, then yield).
 */
void barrier_wait(barrier *b, unsigned tid);

/* Free a barrier. NULL is a no-op. No thread may be inside barrier_wait. */
void barrier_destroy(barrier *b);

/* Short name for printing: "pthread", "sense", "tree", "dissemination". NULL for a bad kind. */
const char *barrier_name(barrier_kind kind);

/*
 * Timing harness. Create a barrier of `kind`, start `nthreads` threads, have each
 * one run `warmup` untimed episodes and then `episodes` timed episodes that do
 * nothing but call barrier_wait, and return the average nanoseconds per episode.
 * Measure with CLOCK_MONOTONIC. The timed region must start only after every
 * thread is ready, and must end only after the last thread leaves the last episode.
 * Returns a negative value on failure (bad arguments, thread creation failure).
 */
double barrier_bench_ns(barrier_kind kind, unsigned nthreads, unsigned fan_in,
                        unsigned warmup, unsigned episodes);

#ifdef __cplusplus
}
#endif

#endif /* BARRIERS_H */
