#ifndef THREAD_POOL_H
#define THREAD_POOL_H

/* Fixed-size thread pool with a bounded task queue (C11 + pthreads). */

#include <stddef.h>

#ifdef __cplusplus
extern "C" {
#endif

typedef void (*tp_task_fn)(void *arg);
typedef struct thread_pool thread_pool;

/* Start nthreads workers and a FIFO queue holding up to queue_cap pending tasks.
 * Returns NULL if nthreads or queue_cap is 0, or on any allocation or
 * pthread_create failure (with nothing leaked and no threads left running). */
thread_pool *tp_create(unsigned nthreads, size_t queue_cap);

/* Queue fn(arg). Blocks while the queue is full. Returns 0 on success, and -1 if fn
 * is NULL or tp_destroy has been called. Safe to call from inside a task (it then
 * blocks only if the queue is full). */
int tp_submit(thread_pool *p, tp_task_fn fn, void *arg);

/* Block until the queue is empty and no task is running, including tasks that
 * running tasks submitted. Must not be called from inside a task. */
void tp_wait_idle(thread_pool *p);

/* Shut down: from this point tp_submit returns -1. With drain != 0, every queued task
 * still runs. With drain == 0, queued tasks that haven't started are dropped.
 * Either way, waits for running tasks, joins every worker and frees the pool.
 * Returns the number of dropped tasks. NULL is a no-op that returns 0.
 * Must not be called from inside a task. */
size_t tp_destroy(thread_pool *p, int drain);

#ifdef __cplusplus
}
#endif

#endif /* THREAD_POOL_H */
