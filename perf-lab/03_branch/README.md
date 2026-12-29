# 03 A data-dependent branch on sorted vs. unsorted data

## What it runs

`bin/branch MODE SIZE` loops over SIZE bytes, each uniform in [0, 255], and adds the ones that are at least 128.

| MODE | Data | Code (from `make disasm`) | Instructions per element |
|---|---|---|---|
| `unsorted` | Random | `movzbl`, `cmp $0x7f`, `jbe` (skip), `add`, `add`, `cmp`, `jne` | 6.5 (the `add` runs half the time) |
| `sorted` | The same bytes, sorted | Same code | 6.5 |
| `branchless` | Random | `movzbl`, `cmp`, `cmovbe`, `add`, `add`, `cmp`, `jne` | 7 |

Each element has **2 branches**: the data branch (`jbe`) and the loop branch (`jne`). GCC would normally turn the `if` into a `cmov` or vectorize the loop. An empty `asm volatile` in the taken path stops it, so the branch you came to measure exists. `branchless` is the fix: the condition becomes a mask, and only the loop branch is left.

Sizes: **32K** for the main runs (fits L1D, so memory is not a factor), then **1K**, **256**, and **1M** to see the predictor's history at work.

## Depends on

- Counting (`check.sh`: "cycles and instructions", "branch-misses").
- Finding the branch with `perf record -e branch-misses`: "sampling on hardware events". If that is missing, sample `cpu-clock` instead (see below).
- The top-down part: "tma1.sh events" or "perf stat -M TopdownL1".

## Predict first

Givens: 2 branches and 6.5–7 instructions per element (above), branch mispredict penalty about 15–20 cycles, 4-wide core, all data in L1D.

1. Branch-miss rate (`branch-misses / branches`) and mispredicts per element for `unsorted`, `sorted`, `branchless`.
2. Cycles per element and IPC for each. Write the `unsorted` estimate as base cycles + mispredicts per element × penalty.
3. Which is faster, `sorted` or `branchless`, and why?
4. `uops_issued.any` minus `uops_retired.retire_slots` per element for `unsorted`. What are those uops?
5. Top-down Level 1 for `unsorted`: which category is largest?
6. At SIZE 1K and 256, the same random sequence repeats every pass. Does the miss rate stay at the 32K value?

## Run

```
cd perf-lab
E=cycles,instructions,branches,branch-misses,uops_issued.any,uops_retired.retire_slots
for m in unsorted sorted branchless; do ./roi.sh perf stat -e $E -- bin/branch $m 32K; done
for s in 256 1K 1M; do ./roi.sh perf stat -e $E -- bin/branch unsorted $s; done

# Which instruction mispredicts? (sampling on a hardware event)
./roi.sh perf record -e branch-misses -o br.data -- bin/branch unsorted 32K
perf annotate -i br.data --stdio -s 'sum_if(unsigned char const*, unsigned long)'

# Top-down Level 1 (on WSL2, -M TopdownL1 shows nan, use tma1.sh)
./tma1.sh --roi bin/branch unsorted 32K
./tma1.sh --roi bin/branch sorted 32K
```

## Reading the output

1. **`branches` and `branch-misses`** here are `BR_INST_RETIRED.ALL_BRANCHES` and `BR_MISP_RETIRED.ALL_BRANCHES`: retired branches only. Wrong-path branches executed after a mispredict are not counted.
2. **Mispredict rate per branch hides the per-element story.** 25% of branches is 50% of the data branches, because half the branches (the loop branch) never miss.
3. **Wasted uops.** `uops_issued.any - uops_retired.retire_slots` counts uops issued on the wrong path and then thrown away. Divide by mispredicts to see how far ahead the front end ran before each recovery.
4. **`perf annotate` with a sampled event.** The percentage column is the share of `branch-misses` samples per instruction. Without PEBS (no `:pp`, as in WSL2) samples skid: the hot line is usually the instruction right after the mispredicted `jbe`, often its target.
5. **Top-down.** A mispredict costs Bad Speculation slots (wrong-path work and recovery) and also Frontend Bound slots (the front end restarting at the right target, with an empty uop queue).

## Expected values and why

<details>
<summary>Open after you have written your predictions</summary>

Reasoning, per element:

1. **`unsorted`:** the data branch is a coin flip, so about 0.5 mispredicts per element, 25% of all branches. Base cost about 2 cycles (6.5 instructions on a 4-wide core), plus 0.5 × about 20 = 10 cycles, so 12 cycles or so. IPC about 0.5.
2. **`sorted`:** the branch goes one way for the first half of the array and the other way for the second half: 1 mispredict per pass, 0 per element. About 2 cycles, IPC above 3.
3. **`branchless`:** no data branch, so 1 branch per element and no misses. One more instruction and a `cmov` dependency, so slightly slower than `sorted`. It wins over `unsorted` by about 6× and does not depend on the data.
4. **Wasted uops:** each mispredict throws away what the front end issued past the branch, about 4 uops per cycle for the 15–20 cycles until the branch resolved. Expect roughly 20 per mispredict, 10 per element.
5. **Top-down `unsorted`:** Bad Speculation and Frontend Bound dominate, Retiring is small.
6. **Short arrays:** the predictor keeps long global history (TAGE-like on Skylake), so a short sequence that repeats can be partly learned. At 1K the miss rate drops below 50% of data branches, at 256 further.

Measured here (i7-8565U, WSL2, `roi.sh`, per element):

| Run | Cycles | IPC | Branches | Misses | Issued − retired uops |
|---|---|---|---|---|---|
| unsorted 32K | 13.9 | 0.47 | 2.0 | 0.500 | 10.1 |
| unsorted 1M | 14.0 | 0.47 | 2.0 | 0.501 | 10.3 |
| unsorted 1K | 12.0 | 0.55 | 2.0 | 0.42 | 8.2 |
| unsorted 256 | – | – | 2.0 | 0.15 | – |
| sorted 1M | 1.9 | 3.41 | 2.0 | 0.0000 | 0 |
| branchless 1M | 2.2 | 3.23 | 1.0 | 0.0000 | 0 |

1. **Penalty:** (13.9 − 1.9) / 0.5 = 24 cycles per mispredict, a little above the textbook 15–20. The data branch resolves only after its load (4 cycles) and the compare, and the vPMU reads cycles about 9% low, which would make the real number even larger.
2. **Wasted uops:** 10.1 per element, 20 per mispredict.
3. **Short arrays:** at 256 elements only 0.15 mispredicts per element (7% of branches). The predictor has learned most of a 256-outcome sequence that repeats every pass.
4. **Annotate:** 50% of the `branch-misses` samples on `add $0x1,%rdi` (the `jbe` target) and 39% on the `cmp` after it, under 1% on the `jbe` itself. That is skid.
5. **Top-down `unsorted 32K` (`tma1.sh`):** Frontend Bound 38%, Bad Speculation 41%, Retiring 8%, Backend Bound 13%.

</details>

## If something is unavailable

| Missing | Use instead |
|---|---|
| Sampling on `branch-misses` | `perf record -e cpu-clock` and `perf annotate`. The samples pile up after the `jbe` because that is where the time is lost |
| Precise sampling (`branch-misses:pp`) | Plain `branch-misses`, and read the skid as described above |
| `uops_issued.any`, `uops_retired.retire_slots` (non-Intel) | `branches`, `branch-misses`, `cycles` only. The penalty estimate in item 1 still works |
| `-M TopdownL1` (`nan` in WSL2) | `./tma1.sh` |
| LBR (`perf record -b`, needs a real PMU) | Not available in a VM. It would show taken-branch history and mispredict flags per branch |

## Follow-ups

1. Change the threshold from 128 to 16 (taken 94% of the time). Predict the miss rate first.
2. Make the data periodic (0, 255, 0, 255, ...). How long a period can the predictor learn? Compare with problem [15](../../problems/microarch/15_tage/README.md) (TAGE).
3. Remove the `asm volatile("")` and rebuild. What did GCC emit, and what happened to `unsorted`?

## Interview notes

- **Fix:** turn the condition into data: an array index, a mask, or a `cmov`.
- **Trade-off:** branchless code always waits for its inputs. When the branch is predictable, the branch is faster, because prediction breaks the dependency.
- **Asked:** does `[[likely]]` fix this? No. It only changes the code layout. The hardware predictor decides at run time.
