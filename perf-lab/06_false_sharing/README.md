# 06 False sharing between two threads, and the padded fix

## What it runs

`bin/false_sharing GAP [--cpus A,B]` starts two threads. Each does 8 million `fetch_add(1, relaxed)` on its own counter per repetition. The two counters are GAP bytes apart in one 4 KiB-aligned page.

| GAP | Layout |
|---|---|
| `shared` (= 8) | Both counters in one 64 B line |
| `64` | Neighbouring lines in one 128 B-aligned pair |
| `padded` (= 128) | Separate 128 B pairs, the usual fix (`alignas(128)` or padding) |

The loop is `lock addq $1,(%rdi)`, unrolled twice (4 instructions per 2 increments). A locked RMW needs the line in Modified state in this core's L1D, and drains the store buffer first, so every increment has to own the line. That makes each increment a real coherence transaction when the line is shared.

The threads pin themselves before starting. By default they go to CPU 0 and the first CPU on a different physical core according to `/sys/devices/system/cpu/cpu*/topology` (CPU 2 here). `--cpus 0,1` puts them on SMT siblings.

Why not `counter++` with plain loads and stores? Then each load forwards from the core's own store buffer, and buffered stores commit in bursts whenever the line comes back. On this machine that hid most of the effect: 3.4 ns vs. 2.5 ns per increment, instead of the 5× below.

## Depends on

- Counting (`check.sh`: "cycles and instructions", "HITM and memory-ordering clears").
- `perf c2c`: "perf c2c". Not available in WSL2, so the commands below use counting events instead.

## Predict first

Givens: the [machine table](../README.md#this-machine-wsl2-on-an-i7-8565u-whiskey-lake-skylake-core), a `lock add` that hits in L1D in M state takes about 18–20 cycles, and moving a Modified line from one core to another through the L3 takes on the order of 40–60 ns on a client part (snoop of the owner's L1D, data back through the ring).

1. Cycles per increment and ns per increment for `shared`, `64`, `padded`.
2. `mem_load_l3_hit_retired.xsnp_hitm` per increment for each GAP. (A locked RMW starts with a load. HITM means "hit a line that was Modified in another core".) Look at the loop above before you answer: it is unrolled twice.
3. Does GAP = 64 behave like `shared` or like `padded`? On Intel, the L2 spatial prefetcher fetches lines in 128 B-aligned pairs.
4. With `--cpus 0,1` (SMT siblings share one L1D), is `shared` still slow?
5. IPC for `shared`.

## Run

```
cd perf-lab
E=cycles,instructions,mem_load_l3_hit_retired.xsnp_hitm,mem_inst_retired.lock_loads,machine_clears.memory_ordering,l2_rqsts.rfo_miss
for g in shared 64 padded; do ./roi.sh perf stat -e $E -- bin/false_sharing $g; done

# SMT siblings
bin/false_sharing shared --cpus 0,1
bin/false_sharing padded --cpus 0,1

# Where perf c2c works (bare metal, recent Intel or AMD with IBS):
perf c2c record -- bin/false_sharing shared
perf c2c report --stdio
```

perf stat counts both threads (child threads inherit the counters). `incr` in the benchmark output is increments **per thread**, so divide counts by 2 × `incr` for "per increment". Because the two threads run in parallel, cycles summed over both threads ÷ (2 × `incr`) is also the cycles each thread spends on one of its own increments.

## Reading the output

1. **`xsnp_hitm` per increment** is the direct evidence. It counts increments that found the line Modified in the other core.
2. **`mem_inst_retired.lock_loads`** should be exactly 1 per increment, whatever the GAP. That checks your arithmetic.
3. **`machine_clears.memory_ordering`** counts pipeline flushes because a snoop invalidated a line that a speculatively executed load had read. They show up with plain loads to shared data. Locked operations do not run ahead speculatively, so expect about 0 here.
4. **IPC near 0** with almost no instructions per increment means the core is waiting on the line, not working.
5. **`perf c2c report`** (where it works) lists cache lines by HITM count, then for each line the offsets, the code addresses and the CPUs involved. Two different offsets in one line, written from two CPUs, is false sharing. The same offset is true sharing.

## Expected values and why

<details>
<summary>Open after you have written your predictions</summary>

Reasoning, per increment:

1. **`padded`:** each thread owns its line, so a `lock add` costs about 18–20 cycles. **`shared`:** the line has to come back from the other core, about 40–60 ns, several times slower.
2. **`xsnp_hitm`:** 0 for `64` and `padded`. For `shared`, 0.5, not 1. Once a core has stolen the line, the second `lock add` of the unrolled pair runs immediately and hits in its own L1D, before the other core's request takes the line away again. So the line moves once per two increments.
3. **GAP 64:** the spatial prefetcher only prefetches. It does not make the two lines one coherence unit, so 64 behaves like `padded`. Padding to 128 B is still common practice on Intel, because the prefetcher pulling in the neighbour line adds traffic between the two cores. Follow-up 1 asks what your compiler's `std::hardware_destructive_interference_size` is.
4. **SMT siblings:** the line never leaves the core's L1D, so no HITM. But the two threads still contend for the line and for the core, so `shared` stays slower than `padded`.
5. **IPC:** 2 instructions per increment over about 100 cycles, so about 0.02.

Measured here (i7-8565U, WSL2, `roi.sh`, threads on CPUs 0 and 2):

| GAP | ns per increment (per thread) | Cycles per increment | IPC | `xsnp_hitm` per increment | `lock_loads` per increment | Memory-ordering clears |
|---|---|---|---|---|---|---|
| shared (8) | 41.9 | 97 | 0.02 | 0.50 | 1.00 | 0 |
| 64 | 9.0 | 21 | 0.10 | 0 | 1.00 | 0 |
| padded (128) | 8.8 | 20.6 | 0.10 | 0 | 1.00 | 0 |

1. **`shared` is 4.7× slower than `padded`**, and `xsnp_hitm` is exactly 0.50 per increment: the line moves once per unrolled pair.
2. **`padded` at 20.6 cycles** matches a `lock add` that hits in L1D.
3. **SMT siblings (`--cpus 0,1`):** `shared` 36.6 ns, `padded` 7.3 ns. Still 5× slower. But WSL2 vCPUs 0 and 1 are only *labelled* siblings, and the host can place them anywhere, so do not read too much into this row. Rerun it on bare metal.

</details>

## If something is unavailable

| Missing | Use instead |
|---|---|
| `perf c2c` (needs PEBS load-latency sampling, absent in WSL2) | `perf stat` with `mem_load_l3_hit_retired.xsnp_hitm` (above). To find *which* line: `perf record -e cpu-clock` and `perf annotate` the hot loop, then read the addresses in the code |
| `perf mem` | Same as above |
| `mem_load_l3_hit_retired.xsnp_hitm` (non-Intel) | Compare cycles per increment across GAPs. On AMD, `ls_any_fills_from_sys.*` (data from another CCX or core) |
| `offcore_response.demand_rfo.*.snoop_hitm` | `<not supported>` in WSL2 (the offcore response MSRs are not virtualized). `l2_rqsts.rfo_miss` counts RFOs that missed L2 |

## Follow-ups

1. Print `std::hardware_destructive_interference_size` (from `<new>`) with your compiler. Put the two counters in a `struct` with that alignment and check the layout with `offsetof`. Is the gap 64 or 128? Compare with problem [20](../../problems/concurrency/20_bounded_queue/README.md), which has its own false-sharing benchmark.
2. Replace `fetch_add` with a relaxed load plus a relaxed store. Predict, then measure, then explain with the store buffer.
3. Run 4 threads on 4 counters in one line. How does cycles per increment scale with the thread count?

## Interview notes

- **Fix:** `alignas(64)` per writer. Many Intel codebases use 128, because the L2 spatial prefetcher fetches lines in pairs.
- **Trade-off:** 8x the memory. Pad only what different threads write.
- **Asked:** how do you find it in a large program? `perf c2c` on bare metal lists the line, the offsets and the code addresses. It does not work in WSL2.
