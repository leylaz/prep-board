# 22 Atomics on AArch64 and a NEON loop

## Problem

1. Fill in the one-line atomics in `atomics.cpp`: relaxed load, acquire load, release store, seq_cst store, seq_cst `fetch_add`, seq_cst `compare_exchange_strong` and a seq_cst fence.
2. Compile `atomics.cpp` for AArch64 with and without `-march=armv8.1-a` (LSE atomics), read the assembly, and fill in the table below.
3. Write `sum_f32_neon` with NEON intrinsics, with a scalar fallback for builds without NEON, so the tests pass on x86 too.

## Compiling for AArch64

On Ubuntu or WSL, install a cross compiler: `sudo apt install g++-aarch64-linux-gnu`. Clang also works with `--target=aarch64-linux-gnu`.

```
cd problems/concurrency/22_aarch64_atomics

# Baseline Armv8.0: no LSE. Without -mno-outline-atomics, GCC 10+ calls
# __aarch64_ldadd8_acq_rel and friends, which pick LSE or LL/SC at run time.
aarch64-linux-gnu-g++ -std=c++20 -O2 -march=armv8-a -mno-outline-atomics -S -o - atomics.cpp | c++filt

# The same, with outline atomics left on (the default), to see the helper calls.
aarch64-linux-gnu-g++ -std=c++20 -O2 -march=armv8-a -S -o - atomics.cpp | c++filt

# Armv8.1-a: LSE atomics (ldadd, cas, swp) are available.
aarch64-linux-gnu-g++ -std=c++20 -O2 -march=armv8.1-a -S -o - atomics.cpp | c++filt
```

If you have no cross compiler, Compiler Explorer (godbolt.org) with "ARM64 gcc" and the same flags works too. To run the tests on real Arm hardware or under `qemu-aarch64`, configure the project with the cross compiler as `CMAKE_CXX_COMPILER`.

## Fill in this table

Write the instruction sequence for each function. If a cell is a loop, write the loop (for example `ldaxr` / `add` / `stlxr` / `cbnz`).

| Function | C++ | Armv8.0, `-mno-outline-atomics` | Armv8.0, outline atomics | Armv8.1-a |
|---|---|---|---|---|
| `load_relaxed` | `load(relaxed)` | | | |
| `load_acquire` | `load(acquire)` | | | |
| `store_release` | `store(release)` | | | |
| `store_seq_cst` | `store(seq_cst)` | | | |
| `fetch_add_seq_cst` | `fetch_add(seq_cst)` | | | |
| `cas_strong_seq_cst` | `compare_exchange_strong(seq_cst)` | | | |
| `fence_seq_cst` | `atomic_thread_fence(seq_cst)` | | | |

The instructions you should expect to see somewhere in the table are `ldr`, `str`, `ldar`, `stlr`, an `ldxr`/`stxr` (or `ldaxr`/`stlxr`) loop, `ldaddal`, `casal` and `dmb ish`.

Then answer:

1. Why does a seq_cst store need no `dmb` on AArch64, when it needs an `xchg` (or `mov` plus `mfence`) on x86-64? (The Armv8 `ldar`/`stlr` pair is RCsc: a `stlr` followed by an `ldar` is not reordered.)
2. Where does `dmb ish` show up, and what does `ish` (inner shareable) mean?
3. Why is the LL/SC `compare_exchange_strong` a loop, while `compare_exchange_weak` need not be?
4. Add `-march=armv8.3-a` (RCpc) and look at `load_acquire` again. When is `ldapr` allowed instead of `ldar`?
5. Under contention, why is `ldaddal` usually much faster than an `ldaxr`/`stlxr` loop? (Think about where the add happens: near the core, or at the cache that owns the line.)

## The NEON loop

- Use 2 to 4 independent `float32x4_t` accumulators. With one accumulator, every `vaddq_f32` waits for the previous one (FP add latency is 2 to 4 cycles), so the loop runs at a fraction of the vector units' throughput.
- Reduce at the end with `vaddq_f32` across accumulators, then `vaddvq_f32`, then add the scalar tail.
- `vld1q_f32` has no alignment requirement.
- The result differs from the scalar sum in the last bits, because float addition is not associative. The tests compare within a tolerance, not exactly.

## What the tests check

- Each atomic does what its name says, `fetch_add` returns the old value and is atomic across 4 threads, and a failed CAS returns the current value through `expected`.
- `sum_f32_scalar` is within tolerance of a double-precision reference.
- `sum_f32_neon` matches the scalar sum within tolerance for lengths 0, 1, 3, 16 and 1001, and exactly on small integers from an unaligned start.

On x86 the "NEON" function is the scalar fallback, so the NEON code is only tested when you build for Arm.

## Edge cases to ask about

- Length 0, and a null pointer with length 0.
- Lengths that are not a multiple of 4 (or of 16, with 4 accumulators).
- Does `-O3 -ffast-math` auto-vectorize the scalar loop? Why not without `-ffast-math`?
- `std::atomic<std::uint64_t>` must be 8-byte aligned for these instructions to be single-copy atomic. What happens with a misaligned atomic?

## Follow-ups

1. Rewrite `sum_f32_neon` with SVE (`svwhilelt`, `svld1`, `svaddv`). Which tail handling disappears?
2. Measure the NEON sum with 1, 2 and 4 accumulators on an L1-resident array. Explain the speedups from the FP add latency and the number of FP pipes.
3. Write a seqlock reader and writer and say which of the table's instructions each step uses.

## Run

```
ctest --preset debug -L 22_aarch64_atomics
```
