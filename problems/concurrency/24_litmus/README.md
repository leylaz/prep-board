# 24 Memory-ordering litmus tests (C11 + pthreads)

## Problem

1. In `litmus.c`, write three tiny two-thread programs (message passing, store buffering, load buffering) with `atomic_load_explicit`, `atomic_store_explicit` and, if you want, `atomic_thread_fence`. Pick the weakest memory orders that rule out each test's forbidden outcome under the C11 model. The programs and forbidden outcomes are in `litmus.h`.
2. Write `litmus_run`, the stress harness. It runs the two halves on two threads many times, resets the variables in between, and counts each (r0, r1) outcome.
3. Run `litmus_main` to see the histogram for your versions and for the all-relaxed versions in `litmus_relaxed.c`.

```
cmake --preset release && cmake --build --preset release --target litmus_main
./build/release/problems/concurrency/24_litmus/litmus_main 1000000
```

## Constraints

- Your memory orders must be correct for the C11 model, not just on x86. "It passes on x86" proves nothing for MP or LB, because x86 never reorders those.
- The harness must make the halves overlap within tens of nanoseconds, or reorderings never show up. The tests check that relaxed SB produces (0,0) at least once in 1,000,000 runs, and that both sequential orders appear.

## Harness tips

- Keep both threads alive for the whole run. Creating a thread per iteration costs tens of microseconds, far longer than the window you are trying to hit.
- Start each iteration with a release store of an iteration number that the other thread spins on, and end it by waiting for the other thread to report done.
- Add a small random delay (a few `pause`s) before one side, so each thread sometimes goes first.
- Keep x and y on different cache lines (`litmus_vars.h` already does).

## What to expect

| Test | x86-64 (TSO) | AArch64 |
|---|---|---|
| MP relaxed | Never (stores stay in order, loads stay in order) | Allowed and observed |
| SB relaxed | **Observed**: a load can pass an older store to a different address (the store buffer) | Allowed and observed |
| LB relaxed | Never (a store never passes an older load) | Allowed by the architecture, seen rarely on real cores |

One run on an i7-8565U under WSL2, with a reference harness and 1,000,000 iterations each:

| Test | (0,0) | (0,1) | (1,0) | (1,1) | Forbidden |
|---|---|---|---|---|---|
| MP relaxed | 210,109 | 7,045 | 0 | 782,846 | 0 |
| SB relaxed | 56,933 | 589,177 | 353,732 | 158 | **56,933** |
| LB relaxed | 39,775 | 816,797 | 143,428 | 0 | 0 |
| SB with seq_cst | 0 | 739,045 | 255,173 | 5,782 | 0 |

About 6% of relaxed SB runs saw (0,0). Neither relaxed MP nor relaxed LB ever hit its forbidden outcome, as TSO promises. That doesn't make relaxed correct for them, because the compiler may still reorder relaxed accesses.

Sources:
- Hennessy and Patterson, 6th ed., Section 5.6 (models of memory consistency).
- Sewell et al., "x86-TSO", CACM 2010.
- Alglave, Maranget and Tautschnig, "Herding Cats", TOPLAS 2014, for Arm and Power.
- The Intel SDM Vol. 3A, "Memory Ordering" section.

## Edge cases to ask about

- What does each of your choices compile to? On x86-64, `seq_cst` stores become `xchg` (or `mov` + `mfence`), and everything else is a plain `mov`. On AArch64, acquire loads become `ldar`, release stores become `stlr`, and `seq_cst` uses the same instructions. Compare with `22_aarch64_atomics`.
- SB needs `seq_cst` on all four accesses, or a `seq_cst` fence between the store and the load in each thread. Why can't release/acquire forbid (0,0)?
- LB: one acquire load per thread is enough, and so is one release store per thread. Why? What would "out-of-thin-air" values mean for LB with relaxed?
- The (1,0) bin of MP is always 0, even relaxed. Why?

## Follow-ups

1. Add IRIW (independent reads of independent writes). Two writers, two readers that read in opposite orders. Which architectures allow the readers to disagree (Power), and what does C11 `seq_cst` promise?
2. Why does the store buffer exist at all, and how much IPC would a CPU lose if every load had to wait for the store buffer to drain?
3. How would you check these programs exhaustively instead of by stress (herd7, CDSChecker, GenMC)?

## Run the unit tests

```
ctest --preset debug -L 24_litmus
```
