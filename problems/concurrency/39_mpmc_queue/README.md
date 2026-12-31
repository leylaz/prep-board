# 39 Many producers, many consumers, no locks (bounded MPMC queue)

## Problem

Write `MpmcQueue<T>` in `mpmc_queue.hpp`: a bounded queue with a sequence number per slot, after Dmitry Vyukov's design. It is the lock-free counterpart of the queue in problem [32](../32_queue_thread_pool/README.md).

The exact contract is in the comments of the header. The private members are yours to design.

## What to write

1. The slot type and the constructor, with each slot's first sequence number.
2. `try_push`: claim a position, write, hand over.
3. `try_pop`: the same in the other direction, and make the slot ready for the next lap.

## Constraints

- No mutex.
- `try_push` and `try_pop` never wait for another thread. They loop only if they lose a CAS.
- The two positions are on separate cache lines.

## Your memory orders

Fill in this table before you run the tests.

| Operation | My order | Pairs with (operation, thread) | What breaks if it is weaker |
|---|---|---|---|
| Load of the position | | | |
| Load of the slot sequence | | | |
| CAS on the position | | | |
| Store of the slot sequence in `try_push` | | | |
| Store of the slot sequence in `try_pop` | | | |

## What the tests check

- Bad capacities, full, empty, first in first out over 1,000 rounds, move-only types.
- 4 producers and 4 consumers: every value exactly once, also with only 2 slots.
- The values of each producer stay in order.

The slots hold plain `T`, so ThreadSanitizer finds a missing acquire or release.

## More to code (not tested)

1. Write an MPSC version: which CAS can go?
2. Add `try_push_n`, which claims several positions with one CAS.
3. Benchmark it against the blocking queue from problem 32 with 1, 2 and 4 producers and consumers.

## Run

`ctest` doesn't rebuild, so build first.

```
cmake --preset debug && cmake --build --preset debug --target test_mpmc_queue && ctest --preset debug -L 39_mpmc_queue
cmake --preset asan  && cmake --build --preset asan  --target test_mpmc_queue && ctest --preset asan  -L 39_mpmc_queue
cmake --preset tsan  && cmake --build --preset tsan  --target test_mpmc_queue && ctest --preset tsan  -L 39_mpmc_queue
```
