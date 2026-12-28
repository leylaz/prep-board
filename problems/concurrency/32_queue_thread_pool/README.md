# 32 Bounded blocking queue and a thread pool

## Problem

Write a thread pool in C++20, using only the standard library. You have 45 minutes.

1. **Part 1, about 20 minutes.** Write `BoundedQueue<T>`, a blocking FIFO queue with a fixed capacity. Many threads push and many threads pop. It can be closed: pushes then fail, and pops drain what is left.
2. **Part 2, about 25 minutes.** Write `ThreadPool` on top of it. It has a fixed number of workers and a bounded task queue. Shutting it down finishes the queued work, and a task that throws doesn't take the pool down.

Everything goes in `thread_pool.hpp`. The exact contract is in its comments, and the private members are yours to design.

## Questions to ask before coding

- How many threads push, and how many pop?
- Is the capacity fixed at construction? Is 0 allowed?
- What should `push` do when the queue is full: block, fail, or drop something?
- What happens to items still in the queue when it is closed?
- What happens to threads that are already blocked when it is closed?
- Do the element types have to be copyable?
- Does shutdown finish the queued tasks or discard them?
- Who may call shutdown, and can it be called more than once?
- Can a task submit another task?
- What should happen when a task throws?
- Does the caller need a task's result, or a way to know when it has finished?
- Does the order in which tasks start or finish matter?

## Explain aloud

1. Why does `wait` need a predicate?
2. Where is `notify_one` enough, and where do you need `notify_all`?
3. Should you notify with the lock held or after releasing it? What changes?
4. What is a lost wakeup, and how does your code prevent one?
5. What happens if every worker calls `submit` on a full queue?
6. Why must the workers be joined before the queue is destroyed?

## Follow-ups (not tested)

1. Make `submit` return a `std::future<R>`. Why doesn't a `std::packaged_task` fit in a `std::function`?
2. Add a shutdown that discards the queued work. What should the callers who submitted it see?
3. Where does the single mutex become the bottleneck? How would you measure it?
4. Give each worker its own queue, with work stealing. What gets faster, and what gets harder?
5. When would you use an SPSC ring instead (problem [21](../21_spsc_ring/README.md))?
6. Why shouldn't a hot trading thread block on this queue? What should it do when the queue is full?

## Run

`ctest` doesn't rebuild, so build first. A deadlocked test fails when its 120 s CTest timeout expires.

```
cmake --preset debug
cmake --build --preset debug --target test_queue_thread_pool

ctest --preset debug -R "32_queue_thread_pool.BoundedQueue"   # Part 1
ctest --preset debug -R "32_queue_thread_pool.ThreadPool"     # Part 2
ctest --preset debug -L 32_queue_thread_pool                  # both
```

The same under the sanitizers:

```
cmake --preset asan && cmake --build --preset asan --target test_queue_thread_pool && ctest --preset asan -L 32_queue_thread_pool
cmake --preset tsan && cmake --build --preset tsan --target test_queue_thread_pool && ctest --preset tsan -L 32_queue_thread_pool
```
