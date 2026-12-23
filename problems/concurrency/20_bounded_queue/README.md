# 20 Thread-safe bounded queue and a false-sharing benchmark

## Problem

1. Implement `BoundedQueue<T>` in `bounded_queue.hpp`: a FIFO with a capacity fixed at construction, built on `std::mutex` and `std::condition_variable`.
   - Blocking `push` and `pop`.
   - Non-blocking `try_push` and `try_pop`.
   - `close()`, which wakes every blocked thread. Consumers drain what is left, then `pop` returns false.
2. Implement `run_false_sharing` in `false_sharing.cpp`. 8 threads each increment their own counter 100M times, once with the counters packed next to each other and once with each counter `alignas(64)`. The provided `bench_main.cpp` prints both times.

```
cmake --preset release && cmake --build --preset release --target false_sharing_bench
./build/release/problems/concurrency/20_bounded_queue/false_sharing_bench          # 8 threads, 100M each
./build/release/problems/concurrency/20_bounded_queue/false_sharing_bench 4 50000000
```

The exact queue semantics are in the header comment.

## What the tests check

- Zero capacity is rejected, `try_pop` on an empty queue returns false, and `try_push` on a full one returns false.
- FIFO order across ring-buffer wraparound, and move-only element types.
- After `close()`, pushes fail, the remaining items drain, and then pops fail without blocking.
- One producer and one consumer through a 16-entry queue: 200,000 items, all in order.
- 4 producers and 4 consumers through a 64-entry queue: 400,000 unique items, none lost, none duplicated, and each producer's items stay in order.
- `close()` wakes 3 consumers blocked in `pop`, and a producer blocked in `push`. A full queue makes `push` block until a `pop`.
- The false-sharing function counts every increment in both layouts.

## Constraints

- No busy waiting. Blocked threads sleep on a condition variable.
- Use `wait` with a predicate (or a loop), because condition variables have spurious wakeups.
- The tests must pass under ThreadSanitizer: `cmake --preset tsan && cmake --build --preset tsan && ctest --preset tsan`.

## Expected benchmark result

With packed counters, 8 counters × 8 B fit in one 64 B line, so every increment needs that line in Modified state in its own core's L1D. The line bounces between cores on every write (an RFO each time), so each increment costs a cache-to-cache transfer, tens of nanoseconds instead of about 1 ns. Expect the packed run to be several times slower, often 5–20× on a desktop part. Padding gives each counter its own line, and the threads scale.

If you see no difference, check that the compiler did not keep the counter in a register (look at the `-O3` assembly), and that the threads actually run on different cores.

## Edge cases to ask about

- `notify_one` or `notify_all`? Which one does `close()` need, and why can `push` use `notify_one`?
- Notify while holding the lock, or after releasing it?
- What does `pop` return for a closed queue that still has items?
- Should `push` take `const T&`, `T&&` or `T` by value? (By value, then move in, covers both with one function.)
- Is 64 B the right padding everywhere? (Apple M-series uses 128 B lines, and Intel's L2 adjacent-line prefetcher pairs 64 B lines, so 128 B padding is the conservative choice. See `std::hardware_destructive_interference_size`.)

## Follow-ups

1. Measure queue throughput with 1, 2, 4 and 8 producer and consumer pairs. Where does the single mutex become the bottleneck?
2. Replace the mutex with two locks (one for the head, one for the tail), as in Michael and Scott's two-lock queue. What changes for the empty and full checks?
3. Move the false-sharing threads to SMT siblings of one core. Why does the packed slowdown almost disappear?
4. Use `perf c2c` (problem 18's counters, or `perf stat -e` on HITM events) to find the false sharing without reading the code.

## Run

```
ctest --preset debug -L 20_bounded_queue
ctest --preset tsan -L 20_bounded_queue
```
