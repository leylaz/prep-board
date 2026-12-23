# 25 memcpy, memmove and memset (C11)

## Problem

Write the three in `mem.c`, plus `byte_memcpy` as a baseline. The contracts are in `mem.h`.

1. `my_memcpy`: copy the unaligned head byte by byte until the destination is 8-byte aligned, then copy 8 bytes at a time (unroll to 32), then finish the tail.
2. `my_memmove`: work out which direction is safe. If the destination starts inside the source, copy backwards.
3. `my_memset`: broadcast the byte into a 64-bit word (`0x0101010101010101 * b`) and store words.

`bench_main.c` is a provided driver that compares GB/s from 64 B to 64 MiB:

```
cmake --preset release && cmake --build --preset release --target mem_bench_main
./build/release/problems/lib_internals/25_memcpy/mem_bench_main
```

## Constraints

- No calls to the library functions. The CMake file passes `-fno-builtin` and, on GCC, `-fno-tree-loop-distribute-patterns`, so the compiler can't turn your loop back into a `memcpy` call.
- No strict-aliasing violations: access the words through a `may_alias` type or `__builtin_memcpy(&w, p, 8)`, which compiles to one unaligned load.
- The tests run every destination and source offset from 0 to 15 against lengths up to 1000, check guard bytes on both sides, and run `memmove` at every overlap shift from −20 to +20. Run them under the `asan` preset too.

## What one run measured

One run on an i7-8565U (L1D 32 KiB, L2 256 KiB, L3 8 MiB) under WSL2, GCC 15 at `-O3`, with a reference solution, in GB/s:

| Bytes | byte loop | my_memcpy | glibc memcpy | my_memcpy, dst+1 |
|---|---|---|---|---|
| 64 | 14 | 12 | 26 | 3.7 |
| 4 KiB | 50 | 35 | 102 | 32 |
| 64 KiB | 38 | 37 | 46 | 26 |
| 1 MiB | 20 | 21 | 24 | 17 |
| 64 MiB | 4.9 | 4.6 | 6.6 | 4.7 |

1. **The "byte loop" isn't one.** At `-O3`, GCC vectorizes the plain byte loop into 16-byte SSE2 copies (`-fno-builtin` doesn't stop that), so it keeps up with the hand-written 8-byte version. Look at the assembly (`objdump -d`), and rebuild with `-fno-tree-vectorize` to see a real byte loop.
2. **glibc is 2–3 times faster while the data fits in L1 or L2.** It picks an AVX2 version at run time through `ifunc`, with 32-byte loads and stores and overlapping head and tail copies instead of byte loops, and for large sizes it uses `rep movsb` (ERMS), which moves whole cache lines.
3. **Beyond the L3, everyone is limited by DRAM**, at a few GB/s for one core of a laptop under WSL2. One core can't keep enough misses in flight to reach the 37.5 GB/s peak of the i7-8565U's dual-channel DDR4-2400 (Little's law: about 10–12 L1D fill buffers × 64 B / about 90 ns latency).
4. **A misaligned destination costs most at small sizes**, where the byte head and tail are a large part of the work.

## Edge cases to ask about

- `n == 0`, `dst == src`, and overlap by exactly 1 byte in each direction.
- Why may `memcpy` assume no overlap, and what really happens if you call it on overlapping buffers (glibc's backward-copying SSSE3 version broke programs, Flash among them, in 2010)?
- Aligning the source or the destination: which one, and why? A misaligned store that crosses a cache line costs more than a misaligned load on most cores.
- 4K aliasing on Intel: a load whose address matches an earlier in-flight store in bits 0–11 is falsely treated as dependent. When `dst − src` is a small multiple of 4096, a copy slows down sharply.

## Follow-ups

1. Rewrite the inner loop with SSE2 or AVX2 intrinsics and overlapping head and tail stores. How close do you get to glibc?
2. Non-temporal stores (`movntdq`) for copies larger than the L3: why do they help (no read-for-ownership of the destination line), and why are they a loss for copies that fit in the cache?
3. When is `rep movsb` the fastest choice, and what are FSRM and ERMS?

## Run the unit tests

```
ctest --preset debug -L 25_memcpy
cmake --preset asan && cmake --build --preset asan && ctest --preset asan -L 25_memcpy
```
