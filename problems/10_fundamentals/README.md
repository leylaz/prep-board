# 10 Bit-manipulation fundamentals

## Problem

Quick warm-ups that come up as the first 10 minutes of a performance or modeling interview. Implement each function in `fundamentals.cpp` without compiler builtins or `<bit>`:

1. `popcount64(x)`: count the set bits.
2. `isolate_lowest_set_bit(x)` and `clear_lowest_set_bit(x)`.
3. `is_pow2(x)`.
4. `next_pow2(x)`: round up to the next power of two.
5. `reverse_bits(x)` for a `uint32_t`.
6. `align_up(addr, a)` and `align_down(addr, a)` for a power-of-two `a`: page, huge page and cache line boundaries.

## Constraints

- O(1) or O(log w) operations for word width w. A loop over all 64 bits is a fine first answer, but expect to be asked for something better.
- Avoid undefined behavior: no shifts by 64, no signed overflow.

## Edge cases to ask about

- `x == 0` for each function.
- `next_pow2` for inputs above 2^63, where the result doesn't fit.
- `align_up` near `UINT64_MAX`, where it overflows.
- Alignment of 1.

## Follow-ups

1. Count set bits in a 4 KiB bitmap as fast as possible. Compare a table lookup, SWAR, `POPCNT`/`CNT` (NEON), and how you'd measure the difference.
2. ARMv8 has `RBIT` and `CLZ`, so how would you build `next_pow2` and `reverse_bits` from them? What does the compiler emit for your portable version at `-O2`?

## Run

```
ctest --preset debug -L 10_fundamentals
```
