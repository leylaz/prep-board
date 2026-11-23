# 03 Branch predictor

## Problem

Implement trace-driven branch predictors in `branch_predictor.hpp`.

1. `Bimodal`: a table of 2-bit saturating counters indexed by PC.
2. `Gshare`: a table of 2-bit counters indexed by PC XOR global history.
3. `simulate`: for each `(pc, taken)` record, predict, count a misprediction if wrong, then update.
4. `mpki`: mispredictions per 1000 instructions.
5. Extension `TageLite`: a base bimodal table plus one tagged table indexed and tagged with hashes of PC and history. You choose the allocation and usefulness policy.

The header fixes the counter encoding, initial value, PC alignment and history convention so the expected counts in the tests are exact.

## Constraints

- `predict` and `update` are O(1).
- Table sizes are powers of two given as index bits. Gshare history length is at most the index width.
- Instructions are 4 bytes and 4-byte aligned (AArch64).

## Edge cases to ask about

- What do the counters start at? Weakly taken and weakly not-taken give different warm-up behavior.
- Is the history updated speculatively at predict time or at resolve time? How does a real core repair it after a misprediction?
- What happens if `history_bits` is larger than `index_bits`?
- What does MPKI mean when there are 0 instructions?

## Follow-ups

1. Gshare suffers from aliasing between unrelated branches. How do the agree predictor, bi-mode and TAGE's tags each address it?
2. Your TAGE-lite has one tagged table. What do geometric history lengths across several tables buy you, and what does the usefulness counter protect against?

## Run

```
ctest --preset debug -L 03_branch_predictor
```
