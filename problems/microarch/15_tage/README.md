# 15 TAGE

## Problem

Implement a simplified TAGE predictor in `tage.hpp`, on top of problem [03](../03_branch_predictor/README.md)'s `Predictor` interface and trace runner. Problem 03's `Gshare` must work first, because the tests compare against it.

1. `FoldedHistory`: a folded (compressed) history register that keeps the XOR-fold of the newest L history bits in C bits, updated in O(1) per branch.
2. `Tage`: a bimodal base predictor plus 4 tagged tables, with these parameters (`TageConfig`).

| Parameter | Value |
|---|---|
| Base | 2^14 2-bit counters, problem 03's Bimodal conventions |
| Tagged tables | 4, numbered 0..3 |
| History lengths | 5, 15, 44, 130 (roughly geometric, ratio about 3) |
| Entries per tagged table | 1K (10 index bits) |
| Tag | 9 bits |
| Prediction counter | 3-bit signed, −4..3, taken iff ≥ 0 |
| Useful counter | 2 bits, 0..3 |
| Useful aging period | 2^18 branches |

3. Provider and altpred selection, allocation on a mispredict in a longer-history table, and the periodic aging of the useful counters. The header states the exact rules the tests rely on.
4. Run it through the trace runner: `tage_trace_runner` prints bimodal, gshare and TAGE side by side.

Storage: each tagged entry is 9 + 3 + 2 = 14 bits, so 4 × 1K × 14 bits = 7 KiB, plus 4 KiB for the base, about 11 KiB in all. That is less than the 16 KiB `Gshare(16, 16)`.

## Hashing

The index and tag hash functions are yours to pick, but the standard choice (from Seznec's reference code) is:

- index_t = PC ⊕ (PC >> (10 − t)) ⊕ fold_t(L_t → 10 bits), keeping 10 bits
- tag_t = PC ⊕ fold_t(L_t → 9 bits) ⊕ (fold_t(L_t → 8 bits) << 1), keeping 9 bits

The two tag folds have different widths so that the same history pattern does not cancel out of the tag. Every table therefore needs three `FoldedHistory` registers.

The fold is defined as value = XOR over i of (h[i] << (i mod C)), with h[0] the newest outcome. The O(1) update rotates left by 1, XORs the new bit into bit 0, and XORs the outgoing bit (age L) in at bit L mod C.

## What the tests check

- `FoldedHistory` matches a brute-force fold after every update, for every history length against the 10-, 9- and 8-bit folds, including a history shorter than its fold.
- A fresh predictor predicts from the base.
- Allocation happens only on a mispredict, at most one entry per branch, and the very first mispredict allocates.
- A trip-count-20 loop ends up predicted by the 44- or 130-bit table.
- On a branch B that repeats the outcome of a random branch A 100 branches earlier, gshare (16 bits of history) mispredicts B over 35% of the time and TAGE under 5%.
- Useful counters become nonzero, two aging steps clear them, and aging fires every 2^18 updates.
- TAGE has a lower MPKI than gshare through `run_trace`.

## Constraints

- `predict` is const and has no side effects. `update` does all training and history updates.
- `update` is O(number of tables). No loops over the history length.
- The global history must hold at least 131 bits (the longest length plus the outgoing bit). A circular bit buffer or a `std::bitset<256>` both work.

## Edge cases to ask about

- What should the predictor do on its very first branch, when every table misses?
- A newly allocated entry has a weak counter. Should it be trusted over altpred? (Seznec's `USE_ALT_ON_NA` counter learns this globally.)
- Allocation fails because every candidate is useful. What stops a hard-to-predict branch from thrashing the tables? (Decrementing u, and in the full design, randomizing the starting table.)
- What happens to the history and the folded registers on a pipeline flush? Speculative history needs a checkpoint per branch.

## Follow-ups

1. Why are the history lengths geometric and not linear? What happens to the 130-bit table's hit rate on short loops?
2. Count the reads and writes per branch. Which can be done at predict time, and which must wait for resolve? How does a real front end handle back-to-back branches in one cycle?
3. Add a loop predictor and a statistical corrector (TAGE-SC-L, the CBP-5 winner). Which branch classes does each one fix?
4. The test trace has 99 always-taken branches between A and B. What happens if they are random instead? Why does path history (PC bits) help there?

## Run

```
ctest --preset debug -L 15_tage
cmake --build --preset release --target tage_trace_runner
./build/release/problems/microarch/15_tage/tage_trace_runner trace.txt 100000000
```
