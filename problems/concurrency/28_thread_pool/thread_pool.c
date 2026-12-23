#include "thread_pool.h"

#include <pthread.h>
#include <stdlib.h>

/* TODO: your fields (mutex, condition variables, ring buffer of tasks, workers). */
struct thread_pool {
    pthread_mutex_t m;
};

thread_pool *tp_create(unsigned nthreads, size_t queue_cap) {
    (void)nthreads;
    (void)queue_cap;
    return NULL; /* not implemented */
}

int tp_submit(thread_pool *p, tp_task_fn fn, void *arg) {
    (void)p;
    (void)fn;
    (void)arg;
    return -1; /* not implemented */
}

void tp_wait_idle(thread_pool *p) {
    (void)p;
}

size_t tp_destroy(thread_pool *p, int drain) {
    (void)p;
    (void)drain;
    return 0; /* not implemented */
}
