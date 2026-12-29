# 01 Sequential vs. random array traversal (caches and TLB)

## What it runs

`bin/traversal MODE SIZE [--thp]` sums 8 B elements of a SIZE-byte array (rounded down to a power of two).

| MODE | Loads per pass | Access pattern | Instructions per load (from `make disasm`) |
|---|---|---|---|
| `seq` | SIZE / 8 | Every element in address order, 8 loads per 64 B line | 4 (`add (mem)`, `add`, `cmp`, `jne`) |
| `line` | SIZE / 64 | One load per line, lines in order | 4 |
| `page` | SIZE / 4096 | One load per 4 KiB page, pages in order, the line inside the page rotates so all 64 L1 sets get used | 10 |
| `rand` | SIZE / 8 | xorshift64 index, independent loads | 15 (the xorshift is 9 of them) |

Sizes to run, chosen against the [machine table](../README.md#this-machine-wsl2-on-an-i7-8565u-whiskey-lake-skylake-core): **16K** (fits L1D 32 KiB), **128K** (fits L2 256 KiB, not L1), **4M** (fits L3 8 MiB, not L2, and fits STLB reach 6 MiB), **256M** (DRAM, 32× the L3 and 43× the STLB reach).

## Depends on

- Counting (`check.sh`: "cycles and instructions"). Everything else is optional.
- `--thp` runs: "transparent huge pages".
- The page-fault question: "kernel counting (:k)".

## Predict first

Givens: the machine table in the [top-level README](../README.md), the instruction counts above, 64 B lines, 4 KiB pages. Assume the sibling SMT thread is idle and the L3 is not shared with another busy program.

For each MODE at each size, write down:

1. Cycles per load and IPC.
2. Lines brought into L1D per load (`l1d.replacement`).
3. Demand loads that miss L1, L2 and L3 per load (`mem_load_retired.l1_miss`, `l2_miss`, `l3_miss`). Should `l1_miss` per load equal line fills per load?
4. Page walks per load (`dtlb_load_misses.walk_completed`). At which sizes does each mode exceed the L1 DTLB reach (256 KiB) and the STLB reach (6 MiB)?
5. For `rand 16K`, the loads all hit L1. What then limits cycles per load?
6. With `--thp` at 256M: how many 2 MiB pages is that, does it fit the STLB, and what happens to walks per load?

## Run

Always through `roi.sh`, so only the measured loop is counted. Four programmable events plus the fixed `cycles` and `instructions` fit without multiplexing.

```
cd perf-lab
E=cycles,instructions,l1d.replacement,mem_load_retired.l1_miss,mem_load_retired.l2_miss,mem_load_retired.l3_miss
for s in 16K 128K 4M 256M; do
  for m in seq line rand; do ./roi.sh perf stat -e $E -- bin/traversal $m $s; done
done

# TLB: one load per page, and random
T=cycles,instructions,dtlb_load_misses.walk_completed,dtlb_load_misses.stlb_hit,dtlb_load_misses.walk_active,dtlb_load_misses.walk_completed_2m_4m
./roi.sh perf stat -e $T -- bin/traversal page 4M
./roi.sh perf stat -e $T -- bin/traversal page 256M
./roi.sh perf stat -e $T -- bin/traversal rand 256M
./roi.sh perf stat -e $T -- bin/traversal rand 256M --thp

# Why seq misses so few L1 loads
./roi.sh perf stat -e cycles,instructions,l1d.replacement,mem_load_retired.l1_miss,mem_load_retired.fb_hit -- bin/traversal seq 256M

# Setup cost, kernel included (paranoid <= 1): page faults
perf stat -e cycles:u,cycles:k,page-faults -- bin/traversal rand 256M
```

Divide every count by the `load` count the benchmark prints.

## Reading the output

1. **`seq` vs. `line` at the same size** separates "how many lines" from "how many loads". `seq` brings in one line per 8 loads (0.125 fills per load), `line` one per load.
2. **`mem_load_retired.l1_miss` is not the number of lines filled.** A demand load that finds its line already on the way (the L1 prefetcher or an earlier load asked for it) is a fill-buffer hit (`mem_load_retired.fb_hit`), not a miss. In `seq`, most loads that touch a new line are fb hits. Use `l1d.replacement` to count lines and the `mem_load_retired.*` events to count what demand loads saw.
3. **The L2 streamer hides DRAM for sequential lines.** `line 256M` should show far fewer `l3_miss` per load than lines fetched, because prefetched lines count as hits.
4. **Walks per load above 1 with `miss_causes_a_walk`.** That event counts walks started, including walks for loads that were later squashed. `walk_completed` is closer to "one per load that missed the TLB".
5. **`walk_active / walk_completed`** is cycles per walk. Compare 4 KiB and `--thp`.
6. **`rand` at small sizes is compute-bound.** The xorshift chain is serial: every step depends on the previous one through `shl`, `xor`, `shr`, `xor`, `shl`, `xor`.

## Expected values and why

<details>
<summary>Open after you have written your predictions</summary>

Reasoning, per load:

1. **`seq` 16K:** 4 instructions, about 1 cycle (one taken branch per cycle), IPC about 4. Zero misses.
2. **`seq` beyond L1:** 0.125 line fills per load in every case. Cycles stay near 1–2 because prefetchers keep ahead of a sequential stream. `mem_load_retired.l1_miss` per load is far below 0.125, since most first touches of a line are fill-buffer hits.
3. **`line`:** 1 fill per load. 128K: 1 L1 miss, L2 hit, a few cycles because the misses overlap. 256M: limited by bandwidth. At about 10–15 GB/s for one core, 64 B per load is 4–6 ns. L3 misses per load well below 1 because of the L2 streamer.
4. **`page`:** 4M is 1024 pages, more than the 64-entry L1 DTLB, so every load is an STLB hit (about 9 cycles extra, overlapped). 256M is 65,536 pages, far past 1536 STLB entries, so about one walk per load, and a walk itself loads page-table lines (more `l1d.replacement` than loads).
5. **`rand` 16K, 128K and 4M:** about 7 cycles per load in all three. The xorshift chain of 6 dependent ALU ops plus the `and` and the load address is the critical path, and the cache misses (L1 at 128K, L2 at 4M) overlap with it because the loads are independent. IPC about 2.
6. **`rand` 256M:** every load misses L3 and the TLB. With about 10 fill buffers the loads overlap, so the cost per load is well below the DRAM latency. Only 2 page walkers exist, so walks limit the overlap. IPC near 0.2.
7. **`--thp` 256M:** 128 pages of 2 MiB fit the 1536-entry STLB, so on bare metal walks per load drop to about 0. Under a hypervisor they do not, see below.

Measured here (i7-8565U, WSL2, GCC 15.2 `-O2`, `roi.sh`, per load):

| Run | Cycles | IPC | L1 fills | L1 miss | L2 miss | L3 miss | Walks |
|---|---|---|---|---|---|---|---|
| seq 16K | 1.3 | 3.0 | 0.001 | 0.0001 | 0 | 0 | 0 |
| seq 128K | 1.3–1.4 | 3.0 | 0.125 | 0.0025 | 0.0001 | 0 | 0 |
| seq 4M | 1.4–1.9 | 2.1–2.8 | 0.125 | 0.0095 | 0.0062 | 0.0031 | 0 |
| seq 256M | 1.9–2.0 | 2.0–2.1 | 0.126 | 0.0158 | 0.0105 | 0.0093 | 0.002 |
| line 128K | 2.3–2.4 | 1.6–1.7 | 1.00 | 0.99 | 0.125 | 0 | 0 |
| line 4M | 4.2–4.4 | 0.9–1.0 | 1.00 | 0.99 | 0.55 | 0.016 | 0 |
| line 256M | 10.5–10.7 | 0.38 | 1.01 | 0.98 | 0.72 | 0.43 | 0.016 |
| page 4M | 4.2 | 2.4 | 1.00 | 1.00 | 0.012 | 0 | 0 (1.00 STLB hits) |
| page 256M | 28–30 | 0.34 | 1.33 | 1.00 | 1.00 | 0.80 | 1.00 |
| rand 16K | 7.4 | 2.0 | 0.007 | 0.004 | 0 | 0 | 0 |
| rand 128K | 7.7–7.9 | 1.9–2.0 | 0.76 | 0.76 | 0.044 | 0 | 0 |
| rand 4M | 8.4–9.8 | 1.5–1.8 | 1.01 | 0.99 | 0.94 | 0.016 | 0.01 (0.93 STLB hits) |
| rand 256M | 78 | 0.19 | 3.74 | 1.00 | 1.00 | 0.99 | 0.98 |
| rand 256M `--thp` | 44–46 | 0.33 | 2.08 | 1.00 | 1.00 | 0.99 | 0.98 |

Ranges are spread over separate runs. `page 256M` fetches 1.33 lines per load: the data line plus page-table lines. One 64 B line of guest PTEs covers 8 consecutive pages, which accounts for 0.125. The rest most likely comes from the host's page tables, which the nested walk under Hyper-V also reads.

`seq 4M`: 0.40 `fb_hit` per load against 0.0095 `l1_miss`. `seq 256M`: 0.60 against 0.016. That is the prefetcher at work.

**The `--thp` surprise.** `/proc/meminfo` showed all 256 MiB as `AnonHugePages`, so the guest did get 2 MiB pages. Yet `walk_completed` stayed at 0.98 per load, and every walk completed as a 4 KiB walk (`walk_completed_2m_4m` = 0). Under nested paging, the TLB caches guest-virtual to host-physical translations at the smaller of the guest and host page sizes. The result is consistent with Hyper-V backing this guest's memory with 4 KiB pages (that is an inference from the counters, the host side is not visible from inside WSL2). What `--thp` does buy is a shorter guest walk: `walk_active` fell from 52 to 20 cycles per load, and cycles per load from 78 to 45. On bare metal the walks themselves would disappear.

**Kernel time.** Without `roi.sh`, at paranoid 1, `rand 256M` shows about 65,600 page faults (256 MiB / 4 KiB = 65,536) and `cycles:k` about 8% of `cycles:u` over a 1 s run. All of it is the `memset` that faults the buffer in during setup.

</details>

## If something is unavailable

| Missing | Use instead |
|---|---|
| `mem_load_retired.*` (not an Intel core) | `L1-dcache-load-misses`, `cache-misses`, and on AMD `ls_any_fills_from_sys.*` |
| `LLC-load-misses` | `mem_load_retired.l3_miss` or `cache-misses` |
| `perf mem` (needs PEBS, absent in WSL2) | The `mem_load_retired.{l1,l2,l3}_{hit,miss}` and `fb_hit` counts above give the same breakdown as totals, without addresses |
| `:k` (paranoid 2) | The `sys` seconds at the bottom of `perf stat`, and `page-faults` (a software event, still counted) |
| THP (`[never]`) | Skip the `--thp` rows |

## Follow-ups

1. Sweep `rand` from 4K to 1G in powers of two and plot cycles per load. Mark the L1, L2, L3, L1 DTLB and STLB capacities. Which knees line up with which structure?
2. Why is `rand 128K` barely slower than `rand 16K`, while `line 128K` is twice as slow as `line 16K`? (Hint: what is on the critical path in each.)
3. Change `sum_rand` to use two independent xorshift streams. What happens to `rand 16K`, and to `rand 256M`?
4. On a bare-metal Linux machine, rerun `rand 256M --thp` and compare walks per load with the WSL2 numbers.

## Interview notes

- **Fix:** `madvise(MADV_HUGEPAGE)`, or `hugetlbfs` pages reserved at boot. Trading systems prefer the second, because transparent huge pages can stall a thread while the kernel compacts memory.
- **Asked:** does it help a small program? No. Below about 6 MiB of touched memory there is nothing to gain.
