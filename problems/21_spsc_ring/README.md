# 21 Spinlock and lock-free SPSC ring buffer

## Problem

Implement two lock-free building blocks in `spsc.hpp` and `spinlock.cpp`, and justify every memory order you pick.

1. `Spinlock`: a test-and-test-and-set (TTAS) lock on a `std::atomic<bool>`. Spin on a load until the lock looks free, then try the `exchange`. Use the weakest memory orders that are still correct.
2. `SpscRing<T, Capacity = 1024>`: a single-producer, single-consumer ring buffer with a power-of-two capacity. The producer publishes with a release store of the tail and the consumer observes it with an acquire load, and the same in the other direction for the head. Put the head and tail indices on separate cache lines.

## Justify every memory order

Fill in this table before you run the tests. For each row, say what would break with a weaker order, and name the release/acquire pair it belongs to.

| Operation | Order | Why it is enough, and why weaker breaks |
|---|---|---|
| `lock`: spin load of `locked_` | | |
| `lock`: `exchange(true)` | | |
| `try_lock`: `exchange(true)` (or a load first?) | | |
| `unlock`: store `false` | | |
| `try_push`: load own `tail` | | |
| `try_push`: load `head` (the consumer's index) | | |
| `try_push`: store `tail` | | |
| `try_pop`: load own `head` | | |
| `try_pop`: load `tail` (the producer's index) | | |
| `try_pop`: store `head` | | |
| `size_approx`: both loads | | |

Questions to answer along the way:

- On x86-64 (TSO), which of your orders compile to a plain `mov`? Which one does not, and why can a release store never need a fence there?
- On AArch64, which ones become `ldar`, `stlr` or `ldapr`? (Problem [22](../22_aarch64_atomics/README.md) has you check this in the assembly.)
- Why is `memory_order_consume` not the answer for the consumer's tail load, even though the slot index depends on it?

## What the tests check

- `try_lock` succeeds on a free lock and fails on a held one.
- 8 threads × 200,000 increments of a non-atomic counter under the spinlock lose nothing.
- Data written under the lock is visible to the next thread that takes it.
- The default capacity is 1024, and the ring holds exactly `Capacity` items.
- Pop from an empty ring fails, push to a full ring fails, and the ring wraps around 1000 times in order.
- The head and tail indices are on different cache lines, inside the object.
- 10M items pass in order between a producer and a consumer thread.
- A two-word payload is never stale or torn (the slot write is published with the index).

## Constraints

- No mutexes and no `seq_cst` unless you can say why it is needed (it is not needed here).
- `try_push` and `try_pop` never block and never spin.
- The tests must pass under ThreadSanitizer: `cmake --preset tsan && cmake --build --preset tsan && ctest --preset tsan`.

## Edge cases to ask about

- Free-running indices or wrapped indices? With wrapped indices, how do you tell full from empty? (Waste a slot, or keep a count.)
- What happens when a 64-bit free-running index wraps? (At 1 item per ns, never in practice. Why is unsigned wraparound still correct?)
- The spinlock under oversubscription: 8 threads on 4 cores. What does a holder that gets descheduled do to the spinners, and what should the spin loop do (a pause or `yield` hint, then back off)?
- Is the TTAS lock fair? What lock would be?

## Follow-ups

1. Cache the other side's index: the producer keeps a private copy of `head` and only reloads it when the ring looks full. How many cache-line transfers per item does that save?
2. Batch: push n items with one release store of the tail. What happens to throughput?
3. Replace the TTAS lock with a ticket lock and with an MCS lock. Measure with 2, 4 and 8 threads, and explain the curve with the coherence traffic of each.
4. Why does an MPMC queue need a CAS (or a per-slot sequence number, as in Vyukov's bounded MPMC queue) where SPSC needs none?

## Run

```
ctest --preset debug -L 21_spsc_ring
ctest --preset tsan -L 21_spsc_ring
```
