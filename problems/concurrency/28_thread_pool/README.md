# 28 Thread pool (C11 + pthreads)

## Problem

Write a fixed-size thread pool with a bounded FIFO task queue in `thread_pool.c`. The contract is in `thread_pool.h`.

1. `tp_create`: start the workers. On a `pthread_create` failure, stop the workers already started and free everything.
2. `tp_submit`: queue a task, blocking while the queue is full. It fails once shutdown has started.
3. `tp_wait_idle`: block until nothing is queued and nothing is running, including tasks submitted by running tasks.
4. `tp_destroy(p, drain)`: stop accepting tasks, then either run everything still queued (`drain != 0`) or drop it, wait for running tasks, join the workers and free the pool.

`20_bounded_queue` builds the queue itself in C++. Here the queue is part of a larger lifecycle, and most of the bugs are in shutdown.

## Constraints

- One mutex and condition variables: `not_empty` for workers, `not_full` for submitters, and `idle` for `tp_wait_idle`.
- Every wait is in a `while` loop that rechecks its condition (spurious wake-ups, and a second thread taking the item first).
- Tasks run with the mutex unlocked.
- The tests run under the `asan` and `tsan` presets, and must leave nothing leaked after 200 create and destroy cycles.

## Edge cases to ask about

- **Idle means "queued == 0 and running == 0".** Checking only the queue returns while the last task is still running, or just before it submits a child.
- **Shutdown while submitters are blocked on a full queue.** `tp_destroy` must wake them (`broadcast` on `not_full`) so they can return -1.
- **Lost wake-up.** A worker checks "queue empty", then a submitter pushes and signals before the worker waits. Why does holding the mutex across the check and the `pthread_cond_wait` prevent this?
- `signal` or `broadcast`? One new task needs one worker. Shutdown needs all of them.
- A task that calls `tp_destroy` or `tp_wait_idle` on its own pool deadlocks. Can you detect it cheaply (a thread-local "current pool" pointer)?
- Every worker blocked in `tp_submit` from inside a task, with the queue full: nobody is left to drain the queue. How do real pools handle that (run the task inline, or grow the queue)?

## Follow-ups

1. **One shared queue versus per-worker deques with work stealing** (Cilk, Intel TBB, Go's scheduler, Rust's rayon). Where does the shared queue's mutex become the bottleneck, in tasks per second, and why does a work-stealing deque let the owner push and pop without atomics in the common case (Chase and Lev, SPAA 2005)?
2. How would you return a result from a task (a future: a small struct with its own mutex and condition variable)?
3. Thread count: why `nproc` for CPU-bound tasks and more for tasks that block on I/O? What does SMT change?
4. Pin each worker to a core, or not? Think about cache warmth against the OS's ability to move threads off a busy core.

## Run

```
ctest --preset debug -L 28_thread_pool
cmake --preset tsan && cmake --build --preset tsan && ctest --preset tsan -L 28_thread_pool
cmake --preset asan && cmake --build --preset asan && ctest --preset asan -L 28_thread_pool
```
