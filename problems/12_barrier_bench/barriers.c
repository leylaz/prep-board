#include "barriers.h"

#include <pthread.h>
#include <sched.h>
#include <stdatomic.h>
#include <stdlib.h>
#include <time.h>

/* TODO: define struct barrier. One way is a kind tag plus a union (or a pointer)
 * holding the state for each implementation. */
struct barrier {
    barrier_kind kind;
};

barrier *barrier_create(barrier_kind kind, unsigned nthreads, unsigned fan_in) {
    (void)kind;
    (void)nthreads;
    (void)fan_in;
    return NULL; /* not implemented */
}

void barrier_wait(barrier *b, unsigned tid) {
    (void)b;
    (void)tid;
}

void barrier_destroy(barrier *b) {
    (void)b;
}

const char *barrier_name(barrier_kind kind) {
    (void)kind;
    return NULL; /* not implemented */
}

double barrier_bench_ns(barrier_kind kind, unsigned nthreads, unsigned fan_in,
                        unsigned warmup, unsigned episodes) {
    (void)kind;
    (void)nthreads;
    (void)fan_in;
    (void)warmup;
    (void)episodes;
    return -1.0; /* not implemented */
}
