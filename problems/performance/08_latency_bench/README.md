# 08 Memory latency microbenchmark (C11)

## Problem

Write a load-to-use latency benchmark in C11 (`latency_bench.c`).

1. `sattolo_cycle(next, n, seed)`: fill `next[]` with a random **cyclic** permutation using Sattolo's algorithm, so that following `next[]` from any index visits all `n` indices exactly once. Bring your own seeded PRNG (e.g. xorshift or splitmix64), not `rand()`.
2. `chase_ns_per_load(bytes, loads, seed)`: lay out one element per cache line over a `bytes`-sized working set, link the elements in Sattolo order, pointer-chase `loads` dependent loads, and return ns per load.

`bench_main.c` is a provided driver that sweeps working sets from 4 KiB to 512 MiB. It is its own executable (`latency_bench_main`) and not a CTest test. The unit tests only check that the permutation is a single cycle.

```
cmake --build --preset release --target latency_bench_main
./build/release/problems/performance/08_latency_bench/latency_bench_main
```

## Constraints

- `sattolo_cycle` must be O(n).
- Each load's address must depend on the previous load's value. Otherwise out-of-order execution overlaps the misses and you measure bandwidth, not latency.
- The compiler must not delete the chase loop. Use the final pointer (e.g. return or print it).

## Edge cases to ask about

- Why Sattolo and not Fisher–Yates? A random permutation can split into many short cycles, and a short cycle stays in L1.
- Why random order? A sequential or strided chase gets caught by the hardware prefetchers.
- Which pointer width and element stride? Use the line size: 64 B on x86, 128 B on Apple M-series. What changes if your stride is smaller than a line?
- Timer resolution and overhead: `clock_gettime(CLOCK_MONOTONIC)` around millions of loads, not around one load.

## Reading the latency curve

Plot ns/load against log2(working set). You get a staircase:

1. **Plateaus are cache levels.** Each plateau's height is that level's load-to-use latency, and the knee where it ends is roughly the level's capacity. The knee is soft because of associativity conflicts, replacement policy, and other data (stack, page tables) sharing the cache.
2. **Typical values (published measurements, approximate):**
   - Apple M1 P-core (about 3.2 GHz): L1D 128 KiB at about 3 cycles (about 1 ns), shared L2 12 MiB at about 16–18 cycles (about 5–6 ns), DRAM about 95–110 ns. The M1's 8 MiB SLC is smaller than its L2, so you won't see a separate SLC step. On M1 Pro/Max (24/48 MiB SLC), a step appears between L2 and DRAM.
   - Intel Golden Cove: L1D 48 KiB at 5 cycles, L2 1.25–2 MiB at about 15 cycles, L3 tens of MiB at about 60–80 cycles, DRAM about 80–110 ns.
3. **TLB reach shows up as extra steps** that don't line up with a cache size. TLB reach = entries × page size. Past the L1 DTLB reach, each load adds an L2 TLB lookup. Past the L2 TLB reach, each load adds a page walk, which may itself hit in the caches.
   - Golden Cove with 4 KiB pages: 96-entry L1 DTLB gives 384 KiB, and the 2048-entry STLB gives 8 MiB.
   - Apple M1 with 16 KiB pages: 160-entry L1 DTLB gives about 2.5 MiB, and the about 3072-entry L2 TLB gives about 48 MiB.
4. **Separating the TLB steps from the cache steps:** rerun with 2 MiB huge pages (`madvise(MADV_HUGEPAGE)` or hugetlbfs on Linux). Steps that disappear came from the TLB. Another trick is a stride of one element per page, which stresses the TLB with only a few lines per set.
5. **Sanity checks:** latency should not decrease as the working set grows. Run each size more than once and take the minimum. Pin the thread to one core and watch out for frequency scaling (P-cores versus E-cores on Apple and Intel hybrid parts).

## Follow-ups

1. How would you change the benchmark to measure bandwidth instead of latency, and why do multiple independent chains (memory-level parallelism) change the result?
2. Under WSL2 or a VM, which parts of the curve can you still trust, given virtualized page tables and two-dimensional page walks?

## Run the unit tests

```
ctest --preset debug -L 08_latency_bench
```
