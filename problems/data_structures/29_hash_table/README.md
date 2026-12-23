# 29 Open-addressing hash table (C11)

## Problem

Write a `uint64_t` to `uint64_t` hash table with open addressing and linear probing in `hash_table.c`. The contract is in `hash_table.h`.

1. `ht_put`, `ht_get` and `ht_remove`, with tombstones for removed slots.
2. Resize: keep (live + tombstones) / capacity at or below 0.75. Grow when live entries pass half the capacity, otherwise rehash at the same size to clear tombstones.
3. `ht_probe_length`, so the tests can check that probe sequences stay short.

## Constraints

- Every key is legal, 0 and `UINT64_MAX` included, so slot state lives in its own control byte (or bit) array.
- Capacity is a power of two, so the home slot is `hash(key) & (capacity - 1)`.
- The hash has to mix high bits into low ones. The tests insert keys `k << 20`, which an identity hash maps to only a handful of slots.

## Why linear probing

Linear probing has the worst clustering of the classic schemes, yet it is what fast tables use, because a probe sequence walks consecutive slots. Each 64-byte line holds 8 keys, or 64 control bytes, and the hardware prefetcher follows the walk. Knuth (*The Art of Computer Programming*, Vol. 3, Section 6.4) gives the expected probes at load factor a:

| Load factor a | Successful search, (1 + 1/(1−a)) / 2 | Unsuccessful search, (1 + 1/(1−a)²) / 2 |
|---|---|---|
| 0.50 | 1.5 | 2.5 |
| 0.75 | 2.5 | 8.5 |
| 0.90 | 5.5 | 50.5 |

The unsuccessful column is why the limit is 0.75 and why tombstones count toward it: a miss has to walk until it finds an empty slot, and a tombstone is not empty.

## Edge cases to ask about

- `ht_put` of a key that is already present after a tombstone on its probe path. You must keep searching past the tombstone to find the existing key before reusing the tombstone slot.
- Insert and remove churn at a constant size: without same-size rehashing the table fills with tombstones and every miss scans the whole table.
- A failed allocation during growth must leave the table unchanged.
- Keys that are all multiples of a power of two (pointers aligned to 16 bytes, page numbers shifted left by 12).

## Follow-ups

1. **Backward-shift deletion** removes tombstones entirely for linear probing: after removing a slot, move later entries of the same cluster back. When is it cheaper than tombstones?
2. **Robin Hood hashing** (Celis 1986) swaps entries during insertion so that probe lengths stay even, which bounds the worst case and lets a miss stop early.
3. **SIMD control bytes.** Google's SwissTable (Abseil `flat_hash_map`) and Rust's hashbrown store 7 hash bits per slot in a control byte, and compare 16 control bytes at once with one SSE2 instruction. How many cache lines does a typical lookup touch, compared with `std::unordered_map`'s node-based chaining?
4. How would you measure lookup cost against load factor, and where do you expect the curve to bend once the table no longer fits in the L2 (256 KiB on an i7-8565U, 1.25–2 MiB on Golden Cove)?

## Run

```
ctest --preset debug -L 29_hash_table
cmake --preset asan && cmake --build --preset asan && ctest --preset asan -L 29_hash_table
```
