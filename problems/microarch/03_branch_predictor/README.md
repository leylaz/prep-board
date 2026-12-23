# 03 Branch predictor

## Problem

Implement trace-driven branch predictors in `branch_predictor.hpp`.

1. `Bimodal`: a table of 2-bit saturating counters indexed by PC.
2. `Gshare`: a table of 2-bit counters indexed by PC XOR global history.
3. `simulate`: for each `(pc, taken)` record, predict, count a misprediction if wrong, then update.
4. `mpki`: mispredictions per 1000 instructions.
5. Trace runner: `read_trace` parses a text trace of `(pc, taken)` pairs, and `run_trace` reports accuracy and MPKI for a given instruction count.
6. Extension `TageLite`: a base bimodal table plus one tagged table indexed and tagged with hashes of PC and history. You choose the allocation and usefulness policy.

The header fixes the counter encoding, initial value, PC alignment and history convention so the expected counts in the tests are exact.

The full multi-table TAGE is problem [15](../15_tage/README.md). It plugs into the `Predictor` interface and trace runner from this problem.

## Reference configurations

The `Day1Config` tests and the trace runner use two fixed configurations.

| Predictor | Construction | State |
|---|---|---|
| Bimodal | `Bimodal(14)`, 2^14 counters indexed by PC bits [15:2] | 2^14 × 2 bits = 4 KiB |
| Gshare | `Gshare(16, 16)`, 16 bits of global history XOR PC bits [17:2] | 2^16 × 2 bits = 16 KiB |

## Trace format

One branch per line, `<pc> <outcome>`. The PC is hex, with or without `0x`/`0X`. The outcome is `1`/`T` (taken) or `0`/`N` (not-taken). Blank lines and `#` comments are skipped, and anything else throws `std::invalid_argument`.

```
# pc        outcome
0x400a10    1
0x400a14    N
```

The runner is a separate executable (`bp_trace_runner`), not a CTest test. It prints accuracy and MPKI for both reference configurations.

```
cmake --build --preset release --target bp_trace_runner
./build/release/problems/microarch/03_branch_predictor/bp_trace_runner trace.txt 100000000
```

The instruction count has to come from outside the branch trace, for example from the trace header or from `perf stat -e instructions` on the same run.

## What the tests check

- Counter encoding, saturation at 0 and 3, and that the low 2 PC bits are dropped.
- An always-taken branch (bimodal misses once, gshare misses once per new history while it warms up).
- An alternating T/N branch, where gshare learns the pattern and bimodal misses every time.
- Loops with trip counts 4, 8 and 12. Bimodal misses every exit, and history-based predictors learn the exit.
- MPKI arithmetic, and that 0 instructions is rejected.
- Trace parsing (formats, comments, malformed lines), and that `run_trace` reports exact accuracy and MPKI.

## Constraints

- `predict` and `update` are O(1).
- Table sizes are powers of two given as index bits. Gshare history length is at most the index width.
- Instructions are 4 bytes and 4-byte aligned (AArch64).

## Edge cases to ask about

- What do the counters start at? Weakly taken and weakly not-taken give different warm-up behavior.
- Is the history updated speculatively at predict time or at resolve time? How does a real core repair it after a misprediction?
- What happens if `history_bits` is larger than `index_bits`?
- What does MPKI mean when there are 0 instructions?
- Should accuracy count conditional branches only? (Unconditional branches are always "taken" and inflate it.)

## Follow-ups

1. Gshare suffers from aliasing between unrelated branches. How do the agree predictor, bi-mode and TAGE's tags each address it?
2. Your TAGE-lite has one tagged table. What do geometric history lengths across several tables buy you, and what does the usefulness counter protect against?
3. Accuracy of 97% sounds good. At 1 conditional branch per 5 instructions and a 15-cycle refill, what MPKI and what CPI penalty is that?

## Run

```
ctest --preset debug -L 03_branch_predictor
```
