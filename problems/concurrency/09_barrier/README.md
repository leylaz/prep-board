# 09 Thread barrier

## Problem

Implement two reusable spinning barriers in `barrier.hpp`. Each thread calls `arrive_and_wait(tid)` with its own `tid`, and no thread may leave episode *k* until every thread has arrived at episode *k*.

1. `CentralBarrier`: a centralized sense-reversing barrier with one shared arrival counter and one shared sense flag.
2. `TreeBarrier`: a combining-tree barrier. Threads arrive in groups of `fan_in` at the leaves, the last arriver at each node continues to the parent, and the root's last arriver releases everyone.

Requirements:

- Use `std::atomic` with explicit memory orders, and be ready to justify each one.
- Pad per-thread and per-node data to `kCacheLine` (`std::hardware_destructive_interference_size` if available, otherwise 128) to avoid false sharing.
- The barrier must be reusable across episodes without being reinitialized.

## Constraints

- Up to 64 threads. Thread counts need not be a power of two or a multiple of `fan_in`.
- Arrival is O(1) amortized for the central barrier and O(log_fan_in N) for the tree.
- The tests must also pass under ThreadSanitizer: `cmake --preset tsan`, `cmake --build --preset tsan`, `ctest --preset tsan`.

## Edge cases to ask about

- One thread.
- A thread that races ahead into episode *k+1* while others are still leaving episode *k*. What stops it from corrupting the count?
- Which loads and stores need acquire/release, and which can be relaxed?
- Spinning versus yielding versus futex wait when there are more threads than cores.

## Follow-ups

1. On a 16-core part, why does the central barrier's counter stop scaling? Count the coherence transactions per episode for each design.
2. How would you lay out the tree so that each core's spin location is local to its cluster (Apple P/E clusters, or the dies of a chiplet CPU)?

## Run

```
ctest --preset debug -L 09_barrier
cmake --preset tsan && cmake --build --preset tsan && ctest --preset tsan
```
