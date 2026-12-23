# 26 Cache-blocked matrix multiply and transpose (C11)

## Problem

Write five functions in `matmul.c`. The contracts are in `matmul.h`.

1. `matmul_ijk`: the textbook loop. The inner loop walks B down a column, a stride of n × 8 bytes.
2. `matmul_ikj`: the same arithmetic reordered so the inner loop walks rows of B and C with stride 1.
3. `matmul_blocked`: split the loops into tile × tile blocks so a block of each matrix is reused while it is still in cache, with ikj order inside each block.
4. `transpose_naive` and `transpose_blocked`: the same idea for a transpose, where either the reads or the writes are strided.

`bench_main.c` is a provided driver that sweeps tile sizes:

```
cmake --preset release && cmake --build --preset release --target matmul_bench_main
./build/release/problems/performance/26_matmul/matmul_bench_main            # 1024 multiply, 4096 transpose
./build/release/problems/performance/26_matmul/matmul_bench_main 2048 8192
```

## Constraints

- Any tile size of 1 or more must work, including tiles that don't divide n (the tests use n = 7, 33 and 100, and tiles up to 200).
- The multiplies overwrite C. They don't add to whatever it held.
- Single-threaded, portable C. No intrinsics.

## Picking the tile size

Hennessy and Patterson (6th ed., Section 2.3, "Compiler optimizations: blocking") and Lam, Rothberg and Wolf ("The Cache Performance and Optimizations of Blocked Algorithms", ASPLOS 1991) size the tile so the working set fits in a cache level. For three b × b blocks of doubles: 3 × 8 × b² bytes.

| Cache on an i7-8565U | Size | Largest b with 3 blocks resident |
|---|---|---|
| L1D | 32 KiB, 8-way | about 36 |
| L2 | 256 KiB, 4-way | about 104 |
| L3 (shared) | 8 MiB | about 590 |

Lam, Rothberg and Wolf also show that conflict misses make the usable tile much smaller than capacity suggests when n is a power of two, because the rows of a tile map to the same few sets.

## What one run measured

One run on an i7-8565U under WSL2, GCC 15 at `-O3` (no `-march=native`, so SSE2 and no FMA), with a reference solution:

| Multiply, n = 1024 | GFLOP/s |
|---|---|
| ijk | 0.57 |
| ikj | 1.9 |
| blocked, tile 16 / 32 / 48 / 64 | 2.5 / 2.7 / 3.9 / 3.8 |
| blocked, tile 128 / 256 | 3.0 / 4.7 |

| Transpose, n = 4096 | GB/s (read + write) |
|---|---|
| naive | 0.29 |
| blocked, tile 8 / 16 / 32 | 3.3 / 1.9 / 3.1 |
| blocked, tile 48 / 64 / 128 | 3.8 / 4.0 / 3.2 |

1. **Loop order alone gives 3.4×** (ijk → ikj). The column walk in ijk steps 8 KiB at a time, so every multiply-add touches a new cache line and a new 4 KiB page.
2. **Blocking adds roughly another 2×**, but the curve is noisy and not the clean "best at b ≈ 36" the capacity rule predicts. With ikj inside each tile, the inner loop streams rows that the L2 prefetcher fetches well, so large tiles that only fit in L2 or L3 still do well. One run is not enough. Repeat the sweep, take the best of several runs, and explain the shape you get.
3. **Everything is far below peak.** One Whiskey Lake core can do 16 double FLOPs per cycle with AVX2 FMA (2 × 256-bit FMA units), over 60 GFLOP/s at turbo. This build is SSE2 without FMA, and the inner loop loads and stores C on every multiply-add. A register-blocked micro-kernel (Goto and van de Geijn, "Anatomy of High-Performance Matrix Multiplication", TOMS 2008) is how BLAS libraries get close to peak.
4. **The naive transpose is about 14× slower than the best blocked one.** With n = 4096, consecutive writes are 32 KiB apart. Every write lands in a different 4 KiB page (a DTLB miss once the 64-entry L1 DTLB is exhausted), and they all map to the same L1D set. A tile of 8 doubles (one 64-byte line) per row already recovers most of the loss.

## Edge cases to ask about

- Tiles that don't divide n: the last block in each dimension is partial.
- Floating-point summation order changes the result in the last bits. The tests compare against a `long double` reference with a tolerance.
- Why is n = 4096 worse than n = 4100 for the naive transpose? Try it.

## Follow-ups

1. Build with `-O3 -march=native` and compare. Then write a 4 × 8 register-blocked micro-kernel with AVX2 FMA intrinsics.
2. Count the misses with `18_perf_counters` (L1D misses and DTLB misses per element) for each tile size, and check them against the model above.
3. A recursive, cache-oblivious transpose needs no tile parameter (Frigo, Leiserson, Prokop and Ramachandran, FOCS 1999). How does it compare?

## Run the unit tests

```
ctest --preset debug -L 26_matmul
```
