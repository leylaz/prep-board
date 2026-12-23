# 02 Linked-list pointer chasing vs. array traversal

## What it runs

`bin/pointer_chase MODE SIZE [--thp]` visits SIZE / 64 nodes of 64 B (one node per cache line), one load per node, in three ways.

| MODE | Loop | Dependence | Addresses | Instructions per node |
|---|---|---|---|---|
| `array` | `s += nodes[i].value` | Independent loads | Sequential lines | 4 |
| `list-seq` | `p = p->next`, next is the following node | Each load needs the previous load's result | Sequential lines | 2.5 (GCC unrolls by 2: `mov (%rax),%rax` twice, `add`, `cmp`, `jne`) |
| `list-rand` | `p = p->next` around one random cycle (Sattolo) | Dependent | Random lines | 2.5 |

All three touch exactly the same lines. `array` vs. `list-seq` changes only dependence. `list-seq` vs. `list-rand` changes only predictability of the addresses. Problem [08](../../problems/performance/08_latency_bench/README.md) builds the same Sattolo cycle.

Sizes: **16K**, **128K**, **4M**, **256M** (L1, L2, L3, DRAM, as in [01](../01_traversal/README.md)).

## Depends on

- Counting only (`check.sh`: "cycles and instructions"). `--thp` needs "transparent huge pages".

## Predict first

Givens: the [machine table](../README.md#this-machine-wsl2-on-an-i7-8565u-whiskey-lake-skylake-core) (L1 4 cycles, L2 about 12, L3 about 40, DRAM about 80–100 ns on bare metal, about 10 L1D fill buffers, 2 page walkers), the instruction counts above. Assume nothing else runs.

1. Cycles per node for `list-rand` at each size. Which latency is it measuring?
2. Cycles per node for `array` at each size. Why can it be far below the `list-rand` number at the same size?
3. Cycles per node for `list-seq`. Its loads are dependent like `list-rand`, but its addresses are sequential. Which of the two does it behave like at 16K, and at 256M?
4. IPC for each mode at 256M.
5. Per node: line fills, L2 misses, L3 misses, page walks. Does `list-seq` 256M have as many L3 misses as `list-rand` 256M?
6. What should `--thp` change for `list-rand 256M` on bare metal, and in WSL2 (see 01)?

## Run

```
cd perf-lab
E=cycles,instructions,l1d.replacement,mem_load_retired.l2_miss,mem_load_retired.l3_miss,dtlb_load_misses.walk_completed
for s in 16K 128K 4M 256M; do
  for m in array list-seq list-rand; do ./roi.sh perf stat -e $E -- bin/pointer_chase $m $s; done
done
./roi.sh perf stat -e $E -- bin/pointer_chase list-rand 256M --thp

# How long are loads outstanding? (Skylake: cycles with a demand load waiting on L3/DRAM)
./roi.sh perf stat -e cycles,cycle_activity.stalls_l3_miss,cycle_activity.stalls_mem_any,l1d_pend_miss.pending,l1d_pend_miss.pending_cycles -- bin/pointer_chase array 256M
./roi.sh perf stat -e cycles,cycle_activity.stalls_l3_miss,cycle_activity.stalls_mem_any,l1d_pend_miss.pending,l1d_pend_miss.pending_cycles -- bin/pointer_chase list-rand 256M

# Setup cost: the Sattolo shuffle is in here, but not in the roi.sh run
perf stat -e cycles,instructions -- bin/pointer_chase list-rand 256M
```

Divide by the `node` count the benchmark prints.

## Reading the output

1. **`list-rand` cycles per node is load-to-use latency**, because each load waits for the previous one. It is the number problem 08 plots.
2. **`array` cycles per node is throughput.** Independent misses overlap, up to the number of L1D fill buffers, and the L2 streamer prefetches ahead.
3. **Memory-level parallelism.** `l1d_pend_miss.pending / l1d_pend_miss.pending_cycles` is the average number of L1D misses outstanding while at least one is. About 1 for `list-rand`, several for `array`.
4. **IPC near 0.01** means almost every cycle the core waits on one load. Everything else in the window is waiting for the same load.
5. **Setup.** The run without `roi.sh` shows how many cycles go to the shuffle. For a short run it can be most of the total.

## Expected values and why

<details>
<summary>Open after you have written your predictions</summary>

Reasoning, per node:

1. **`list-rand`** follows the latency staircase: 16K about 4–5 cycles (L1), 128K about 12 (L2), 4M about 40 (L3) plus 9 for the STLB (4 MiB is 1024 pages, more than the 64-entry L1 DTLB), 256M DRAM plus a page walk for nearly every node, a few hundred cycles. IPC 2.5 / cycles, so about 0.01 at 256M.
2. **`array`** at 16K about 1 cycle. Beyond L1 it streams: 2–4 cycles at L2 and L3, at 256M limited by DRAM bandwidth, about 64 B per 5 ns, so 10 cycles at 2 GHz.
3. **`list-seq`:** at 16K the same as `list-rand` (both are 4-cycle L1 hits). Beyond L1 much faster than `list-rand`, because the prefetchers see a sequential stream and the data is in L1 or a fill buffer before the dependent load asks. It cannot overlap misses itself (each address needs the previous load), so it stays slower than `array`.
4. **Misses:** `list-seq 256M` has about as many line fills as `list-rand`, but far fewer demand L3 misses, because prefetched lines count as hits.
5. **`--thp`:** on bare metal, no walks. In WSL2 the walks stay (host 4 KiB pages) and only get shorter.

Measured here (i7-8565U, WSL2, `roi.sh`, per node):

| Size | `array` cycles | `list-seq` cycles | `list-rand` cycles | `list-rand` L2 miss | `list-rand` L3 miss | `list-rand` walks |
|---|---|---|---|---|---|---|
| 16K | 1.4 | 3.6 | 3.7 | 0 | 0 | 0 |
| 128K | 2.0 | 8.2 | 12.2 | 0.009 | 0 | 0 |
| 4M | 4.4 | 11.1 | 61.7 | 0.98 | 0.08 | 0.002 |
| 256M | 10.0 | 15.9 | 336 | 1.01 | 1.00 | 0.98 |
| 256M `--thp` | – | – | 280 | 1.01 | 1.00 | 0.98 |

1. **IPC at 256M:** `array` 0.40, `list-seq` 0.16, `list-rand` 0.01.
2. **Memory-level parallelism at 256M** (`l1d_pend_miss.pending / pending_cycles`): `array` 8.4 misses outstanding on average, `list-rand` 1.00.
3. **`list-seq` 256M:** 1.01 line fills per node, but only 0.024 L2 misses and 0.023 L3 misses per node. The prefetchers did the work.
4. **`list-rand` 256M:** 3.7 line fills per node (the data line plus page-table lines for the 2D walk) and 336 cycles, about 200 ns at the 1.67 GHz of that run. Two to three times bare-metal DRAM latency, because each node also needs a nested page walk.
5. **16K at 3.6 cycles is below the 4-cycle L1 minimum.** That is the WSL2 vPMU reading `cycles` about 9% low (see the [top-level README](../README.md#what-wsl2-changes)), not a faster L1.
6. **`list-rand 4M` at 62 cycles** is above the textbook L3 + STLB of about 50. The 8% of nodes that went to DRAM (L3 misses 0.08 per node, about 8% of 300+ cycles each) cover the difference. The L3 is shared with whatever the host runs.

</details>

## If something is unavailable

| Missing | Use instead |
|---|---|
| `perf mem` (WSL2 has no PEBS) | It would give per-load latency histograms. Here, `list-rand` cycles per node *is* the average latency, since there is exactly one outstanding load at a time |
| `l1d_pend_miss.*` | Compare `array` and `list-rand` cycles per node at the same size: the ratio is roughly the memory-level parallelism |
| `mem_load_retired.*` | `L1-dcache-load-misses` and `cache-misses` |

## Follow-ups

1. Interleave 2, 4, 8 and 16 independent random chains in one loop. At what count does cycles per node stop falling at 256M, and what does that say about fill buffers and page walkers?
2. Add a software prefetch of `p->next->next` in `list-seq`. Why can it not help `list-rand`?
3. Lay out `list-rand` nodes with a 128 B stride (2 lines each, only the first used). Does `list-seq` lose its advantage, and why (adjacent-line prefetch)?
