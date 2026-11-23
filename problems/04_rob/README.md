# 04 Reorder buffer

## Problem

Implement `ReorderBuffer` in `rob.hpp`, a fixed-size circular buffer that tracks in-flight instructions in program order.

- `allocate(tag)` claims the tail slot and returns its index, or `std::nullopt` when the buffer is full.
- `complete(index)` marks an entry as executed. Completion happens out of order.
- `retire(width)` retires at most `width` entries per cycle, in order from the head, and stops at the first entry that hasn't completed.
- `flush_younger_than(index)` handles a mispredict by removing every entry younger than `index`. The entry at `index` stays, and the next allocation goes right after it. This must work when the live range wraps past the end of the array.

## Constraints

- Every operation except `retire` and `flush_younger_than` is O(1). `retire` is O(width). Aim for an O(1) flush, since you only need to move the tail.
- The tests use real ROB sizes: 320 entries (AMD Zen 4) and 512 (Intel Golden Cove), with a retire width of 8.

## Edge cases to ask about

- With head == tail, how do you tell full from empty? There are several standard answers. Pick one and say why.
- What should `complete` or `flush_younger_than` do with an index that isn't live?
- Capacity 1.
- Flushing at the youngest entry, which should be a no-op.

## Follow-ups

1. Retire width is 8, but allocation is limited by rename width (6 on Golden Cove). What happens to IPC when the ROB is full versus when retire is stalled behind a long-latency load?
2. Real cores identify ROB entries by slot index plus a wrap bit. How does that wrap bit let you compare the ages of two entries in O(1)?

## Run

```
ctest --preset debug -L 04_rob
```
