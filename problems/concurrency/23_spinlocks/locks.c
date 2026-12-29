#include "cpu_relax.h"
#include "locks.h"

#include <pthread.h>
#include <sched.h>
#include <stdatomic.h>
#include <stdlib.h>
#include <time.h>

/* TODO: define struct spinlock (a kind tag plus the state for each kind) and your
 * MCS node type. */
struct spinlock {
    lock_kind kind;
};

spinlock *lock_create(lock_kind kind) {
    (void)kind;
    return NULL; /* not implemented */
}

void lock_acquire(spinlock *l, lock_node *me) {
    (void)l;
    (void)me;
}

void lock_release(spinlock *l, lock_node *me) {
    (void)l;
    (void)me;
}

void lock_destroy(spinlock *l) {
    (void)l;
}

const char *lock_name(lock_kind kind) {
    (void)kind;
    return NULL; /* not implemented */
}

void lock_set_pause(int enabled) {
    (void)enabled;
}

int lock_pause_enabled(void) {
    return -1; /* not implemented */
}

double lock_bench_ops_per_us(lock_kind kind, unsigned nthreads, unsigned ops_per_thread, unsigned cs_work) {
    (void)kind;
    (void)nthreads;
    (void)ops_per_thread;
    (void)cs_work;
    return -1.0; /* not implemented */
}
