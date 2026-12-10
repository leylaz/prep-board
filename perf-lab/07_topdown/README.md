# 07 Compute-bound vs. memory-bound: top-down Level 1

## What it runs

`bin/topdown MODE SIZE` runs one of two kernels for about 2 s.

| MODE | Kernel | Per element (from `make disasm`) |
|---|---|---|
| `compute` | 8 independent integer accumulators (`add`, `xor`, `sub`, `or`, shifts) over an array that fits in L1D | 1 load, 19 instructions (4 of them register `mov`s for the shifted copies), 18 uops after `cmp`/`jne` fusion, no chain longer than 1 cycle per element |
| `memory` | STREAM triad `a[i] = b[i] + 3.0 * c[i]` over three arrays, SSE2 | 2 loads, 1 store, about 24 B of traffic per element plus 8 B write-allocate |

`compute` keeps its 8 accumulators in registers through an empty `asm` with `"+r"` operands. That stops GCC from vectorizing it, so the loop stays the one described above.

Sizes: `compute 16K` (2048 elements, half of L1D), `memory 384M` (three arrays of 128 MiB, 48× the L3).

## Depends on

- `check.sh`: "tma1.sh events (Skylake family)" for `./tma1.sh`, or "perf stat -M TopdownL1" / "perf stat --topdown" where those work.
- Counting for the Level 2 hints.

## The four Level 1 categories

Top-down analysis (Yasin, ISPASS 2014) counts **issue slots**: 4 per cycle on this core. Every slot is one of:

| Category | The slot... |
|---|---|
| Retiring | issued a uop that later retired (useful work) |
| Bad Speculation | issued a uop that was thrown away, or was lost recovering from a mispredict or machine clear |
| Frontend Bound | was empty because the front end delivered no uop, while the back end could have taken one |
| Backend Bound | was empty because the back end could not take a uop (a full ROB, RS or load buffer, often because of a long-latency load) |

They add up to 100%. Retiring 100% means 4 uops retire every cycle. A high Retiring share is good, unless the uops themselves are wasteful (scalar where vector would do).

## Predict first

Givens: 4 issue slots per cycle, 4 integer ALUs (port 0, 1, 5, 6), 2 load ports, the per-element counts above, DRAM bandwidth for one core about 10–15 GB/s.

1. IPC for `compute` and `memory`.
2. Level 1 breakdown (four percentages) for each.
3. For `memory`, the bytes per element and the cycles per element if DRAM bandwidth is the limit.
4. `cycle_activity.stalls_mem_any` and `cycle_activity.stalls_l3_miss` as a fraction of cycles, for each.
5. Why does `perf stat -M TopdownL1` print `nan` for two categories in WSL2?

## Run

```
cd perf-lab

# Level 1 from raw per-thread events (works in WSL2)
./tma1.sh --roi bin/topdown compute 16K
./tma1.sh --roi bin/topdown memory 384M

# perf's built-in metrics (on bare metal, or wherever check.sh says they work)
./roi.sh perf stat -M TopdownL1 -- bin/topdown compute 16K
./roi.sh perf stat --topdown -- bin/topdown memory 384M

# Level 2 hints for Backend Bound: is it memory or the core?
E=cycles,instructions,cycle_activity.stalls_total,cycle_activity.stalls_mem_any,cycle_activity.stalls_l3_miss,exe_activity.bound_on_stores
./roi.sh perf stat -e $E -- bin/topdown compute 16K
./roi.sh perf stat -e $E -- bin/topdown memory 384M
```

## Reading the output

1. **`tma1.sh`** prints the four categories and the share of time the group counted (100% means no multiplexing). It uses the Skylake TMA formulas with SMT off:
   - Slots = 4 × `CPU_CLK_UNHALTED.THREAD`
   - Frontend Bound = `IDQ_UOPS_NOT_DELIVERED.CORE` / Slots
   - Bad Speculation = (`UOPS_ISSUED.ANY` − `UOPS_RETIRED.RETIRE_SLOTS` + 4 × `INT_MISC.RECOVERY_CYCLES`) / Slots
   - Retiring = `UOPS_RETIRED.RETIRE_SLOTS` / Slots
   - Backend Bound = 1 − the other three
2. **`-M TopdownL1`** prints each raw event, then `# xx.x % tma_...` next to it. The events are multiplexed (percentages at the end of the lines), and perf applies an SMT correction (`CPU_CLK_UNHALTED.ONE_THREAD_ACTIVE`, `REF_XCLK`) that `tma1.sh` leaves out, so expect a few points of difference.
3. **`--topdown`** prints one row: the four percentages under their headers. In WSL2 two of them are `nan`.
4. **Level 2 hints** (rough, but they work everywhere the Skylake events exist):
   - `stalls_mem_any / cycles`: cycles with nothing executing and a load outstanding. A large share means Backend Bound is mostly **Memory Bound**.
   - `stalls_l3_miss / cycles`: the part of that waiting on DRAM.
   - `bound_on_stores / cycles`: the store buffer was full.
   - `stalls_total − stalls_mem_any`: stalls with no load outstanding, which points at **Core Bound** (a busy port, a divider).

## Expected values and why

<details>
<summary>Open after you have written your predictions</summary>

Reasoning:

1. **`compute`:** 18 uops per element. The 4 ALU ports need 14 / 4 = 3.5 cycles for the ALU uops, but the 4-wide rename and retire need 18 / 4 = 4.5 cycles for all of them (an eliminated `mov` still takes a slot). So about 4.5 cycles per element, IPC 19 / 4.5 = 4.2, Retiring 18 / (4 × 4.5) = 100% at best. In practice Retiring around 90%, Backend Bound a few percent (port conflicts), the other two near 0.
2. **`memory`:** 32 B per element (24 B read and written plus 8 B of write-allocate read for `a`). At 12 GB/s, 2.7 ns per element, about 5 cycles at 2 GHz. The loop has about 7 instructions per element (SSE2 processes 2 doubles per iteration), so IPC about 1.5. Backend Bound well above half, Retiring most of the rest.
3. **Stalls:** `compute` stalls little, and none on L3 misses. `memory` stalls on loads for a large share of cycles, and a part of that is on DRAM (the prefetchers hide some).
4. **`nan`:** `INT_MISC.RECOVERY_CYCLES_ANY` counts for both SMT threads of a core (the AnyThread bit). Hyper-V does not virtualize that bit, so the event is `<not supported>`, and the formulas that use it cannot be computed. The per-thread `INT_MISC.RECOVERY_CYCLES` counts fine.

Measured here (i7-8565U, WSL2, `roi.sh`):

| | `compute 16K` | `memory 384M` |
|---|---|---|
| Cycles per element | 4.9 | 4.3 |
| IPC | 3.90 | 1.62 |
| Frontend Bound | 0.6% | 0.9% |
| Bad Speculation | 0.2% | 0.1% |
| Retiring | 90.7% | 33.2% |
| Backend Bound | 8.5% | 65.8% |
| `stalls_mem_any` / cycles | 6.5% | 40% |
| `stalls_l3_miss` / cycles | 0.1% | 21% |

1. **`-M TopdownL1` on `compute 16K`:** Retiring 95.3%, Frontend Bound 0.4%, Backend Bound and Bad Speculation `nan`.
2. **`--topdown` on `memory 384M`:** Frontend Bound 0.8%, Retiring 35.7%, the other two `nan`.
3. **`memory` at 2.6 ns per element** is 12 GB/s (32 B per element), close to what one core of a dual-channel DDR4 laptop sustains.
4. **Backend Bound 66% but stalls on memory only 40% of cycles:** Backend Bound counts *slots*. A cycle where only 1 of 4 slots retires (the load at the head of the ROB has just returned) counts 3 slots as Backend Bound without being a full stall.

</details>

## If something is unavailable

| Missing | Use instead |
|---|---|
| `-M TopdownL1`, `--topdown` give `nan` (WSL2, most VMs) | `./tma1.sh` |
| `tma1.sh` events (not Skylake family) | On Ice Lake and later, `perf stat -M TopdownL1` uses the `slots` and `topdown-*` fixed counters, and in a VM these may work or not. On AMD Zen 4 and later, `perf stat -M PipelineL1`. Otherwise compare IPC and `cycle_activity.stalls_*` |
| Everything above | IPC alone already separates these two: near 4 vs. near 1.5 |

## Follow-ups

1. Run `tma1.sh` on `bin/branch unsorted 32K` (03) and `bin/pointer_chase list-rand 256M` (02). Which category does each fill, and why is Frontend Bound large for the branch case?
2. Make `compute` vectorize (remove the `asm`). What happens to IPC and to the Level 1 breakdown, and is the new version faster per element?
3. Add a dependent `imul` chain to `compute`. Which category grows?
