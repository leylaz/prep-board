#ifndef LOCKS_H
#define LOCKS_H

/* Spinlock variants and a throughput harness (C11 atomics + pthreads). */

#include <stddef.h>

#ifdef __cplusplus
extern "C" {
#endif

/* Cache-line size used for padding. 128 B covers Apple M-series and Intel's
 * adjacent-line prefetcher, which pulls lines in 128 B pairs. */
#define LOCK_CACHE_LINE 128

#ifdef __cplusplus
#define LOCK_ALIGNAS(n) alignas(n)
#else
#define LOCK_ALIGNAS(n) _Alignas(n)
#endif

typedef enum {
    LOCK_TAS = 0,      /* test-and-set: exchange(true) in a loop */
    LOCK_TTAS_BACKOFF, /* test-and-test-and-set with bounded exponential backoff */
    LOCK_TICKET,       /* next_ticket / now_serving, FIFO */
    LOCK_MCS,          /* Mellor-Crummey and Scott queue lock, each waiter spins on its own node */
    LOCK_PTHREAD,      /* pthread_mutex_t, the baseline */
    LOCK_KIND_COUNT
} lock_kind;

typedef struct spinlock spinlock; /* opaque: define it in locks.c */

/* Per-acquisition queue node owned by the caller. Only LOCK_MCS uses it, the other
 * kinds ignore it. Cast it to your own node type inside locks.c (static_assert that
 * yours fits). The node passed to lock_release must be the one passed to the
 * matching lock_acquire, and it must stay alive until lock_release returns. */
typedef struct {
    LOCK_ALIGNAS(LOCK_CACHE_LINE) unsigned char opaque[LOCK_CACHE_LINE];
} lock_node;

/* Returns NULL for a bad kind or allocation failure. */
spinlock *lock_create(lock_kind kind);
void lock_acquire(spinlock *l, lock_node *me);
void lock_release(spinlock *l, lock_node *me);
/* Free a lock. NULL is a no-op. The lock must not be held. */
void lock_destroy(spinlock *l);

/* "tas", "ttas_backoff", "ticket", "mcs", "pthread". NULL for a bad kind. */
const char *lock_name(lock_kind kind);

/*
 * Every lock must make progress when threads outnumber CPUs: spin a bounded number
 * of iterations with a pause instruction, then fall back to sched_yield().
 */

/*
 * Turns cpu_relax() (cpu_relax.h) in the spin and backoff loops of every spinlock on
 * (nonzero, the default) or off (0), for the whole process. Call it only while no lock is
 * in use. Off removes only the instruction: every loop still runs the same number of
 * iterations, so make sure that the compiler can't delete an empty delay loop.
 */
void lock_set_pause(int enabled);
/* 1 if cpu_relax() is on, 0 if it is off. */
int lock_pause_enabled(void);

/*
 * Throughput harness. Start nthreads threads, line them up, then have each one do
 * ops_per_thread iterations of: acquire, increment one shared non-atomic counter
 * cs_work times, release. Return total acquisitions per microsecond, measured with
 * CLOCK_MONOTONIC from when all threads are lined up until the last one finishes.
 * Check the shared counter at the end and return a negative value if it is wrong
 * (a broken lock), or on bad arguments or thread creation failure.
 */
double lock_bench_ops_per_us(lock_kind kind, unsigned nthreads, unsigned ops_per_thread, unsigned cs_work);

#ifdef __cplusplus
}
#endif

#endif /* LOCKS_H */
