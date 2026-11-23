# 06 Scheduler select

## Problem

An issue queue has 64 entries. Bit `i` of a `uint64_t` ready mask is set when entry `i` has all its operands and can issue, and a lower index means an older entry. Implement:

- `select_oldest(ready, n)`: the indices of the oldest `n` ready entries (or fewer if fewer are ready), in ascending order.
- `ready_count(ready)`: how many entries are ready.

Use `std::countr_zero` and `std::popcount` from `<bit>`.

## Constraints

- O(n) bit operations, not a 64-iteration scan.
- `n` ranges from 0 to 64. Typical values are 1 to 4 ports per scheduler.

## Edge cases to ask about

- `ready == 0` (and what `std::countr_zero(0)` returns).
- Bit 63, and shifts by 64, which are undefined behavior on a `uint64_t`.
- `n == 0`, or `n` greater than the number of ready entries.

## Follow-ups

1. Real issue queues are collapsing (shifted to keep age order) or non-collapsing with an age matrix. How would you select the oldest ready entry from an age matrix, and what does each design cost in power and area?
2. In hardware, selecting N = 2 from 64 is two cascaded find-first-set trees. How would you shorten that critical path?

## Run

```
ctest --preset debug -L 06_scheduler_select
```
