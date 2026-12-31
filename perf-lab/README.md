# perf-lab: learning Linux perf with microbenchmarks

30 small C++ programs in two parts. **01 to 07** teach `perf` itself, one hardware effect at a time. **[08 to 30](#slow-vs-fast-low-latency-problems-and-their-fixes-08-to-30)** are pairs of naive and production low-latency code to compare.

The first seven are each built to make one hardware effect show up clearly in `perf`. For each one you first **predict** the numbers (IPC, cache and TLB misses per load, branch-miss rate, where the time goes), then run the exact `perf` commands given, then compare.

This directory is separate from `problems/`. Nothing here is a stub. There is nothing to implement, and CMake and CI ignore it. It builds with its own `Makefile`.

| # | Exercise | Effect | Main perf tools | Needs (see `check.sh`) |
|---|---|---|---|---|
| 01 | [Sequential vs. random traversal](01_traversal/README.md) | Cache levels, prefetchers, TLB reach, huge pages | `perf stat`, model-specific cache and TLB events | counting, `--thp` optional, `:k` optional |
| 02 | [Pointer chasing vs. array](02_pointer_chase/README.md) | Latency vs. throughput, memory-level parallelism | `perf stat` | counting |
| 03 | [Sorted vs. unsorted branch](03_branch/README.md) | Branch prediction, mispredict penalty, cmov | `perf stat`, `perf record -e branch-misses`, `perf annotate` | counting, hardware sampling optional |
| 04 | [Row- vs. column-major matrix](04_matrix/README.md) | Spatial locality, set conflicts from power-of-two strides, TLB | `perf stat` | counting |
| 05 | [Hotspots](05_hotspots/README.md) | Where the time goes | `perf record`, `perf report`, `perf annotate`, flame graphs | sampling, call graphs, FlameGraph scripts |
| 06 | [False sharing](06_false_sharing/README.md) | Coherence ping-pong, padding | `perf stat` HITM events (`perf c2c` where it works) | counting, `perf c2c` optional |
| 07 | [Top-down](07_topdown/README.md) | Retiring vs. Backend Bound | `perf stat -M TopdownL1`, `--topdown`, `./tma1.sh` | Skylake-family events for `tma1.sh` |

## Slow vs. fast: low-latency problems and their fixes (08 to 30)

Finished pairs of naive code (`slow`) and the fix used in production low-latency code (`fast`, sometimes also `best`). All variants of one exercise do the same work and return the same checksum. The goal is to see a `perf` profile, name the problem and know the fix.

**[30](30_ring_vs_queue/README.md)** is different: it measures your own solutions of problems 21 and 32 (`queue`, `ring-shared`, `ring-padded`), so it runs only after you have solved them.

```
./compare.py 14          # slow and fast side by side, with perf counters
./compare.py 03 06 21    # several
./compare.py all         # everything that has a pair, about two minutes
make check               # all variants must return the same checksum
```

`compare.py` also covers 01 to 04 and 06, with one fixed pair each (for 06: `shared` against `padded`, with counts summed over its two threads, so halve them to get one increment). To choose other events: `./compare.py 14 --events l2_rqsts.miss,mem_load_retired.l2_miss`. Keep it to about 4 events beyond cycles and instructions, or they are multiplexed.

How to practise:

1. Read only the `slow` variant in the `.cpp`. Say what is wrong and what `perf` will show.
2. Run `./compare.py NN` and check your prediction.
3. Find the hot instruction with `perf record` and `perf annotate`:
   ```
   ./roi.sh perf record -e cycles:u -- bin/virtual_dispatch slow
   perf report --stdio
   perf annotate --stdio 'mixed_virtual(unsigned long)'   # the full symbol name from perf report
   ```
   For 25, 26, 28 and 29 you also want the callers: `./roi.sh perf record --user-callchains --call-graph dwarf -e cycles:u -- bin/message_parsing slow --seconds 0.3`.
4. Open the explanation in the exercise's README and answer its interview question out loud.
5. A week later, start from the symptom table and cover the right-hand columns.

### From symptom to cause

| What perf shows | Usual cause | Examples |
|---|---|---|
| Low IPC, high `xsnp_hitm`, gets worse with more threads | A cache line written by several cores (true or false sharing) | 06, 08, 12 |
| `machine_clears.memory_ordering` above 0 | A line another core writes is being read speculatively | 10 |
| Low IPC, `lock_loads` near 1 per op, one thread | An unneeded seq_cst store, or an uncontended lock | 09 |
| High kernel time and context switches | Blocking on a mutex or a condition variable | 11, 13 |
| High kernel time and page faults | Memory touched for the first time on the hot path | 19 |
| High kernel time, neither of those | System calls | 27 |
| Low IPC, L1D or L3 misses near 1 per op | Data layout, or pointer chasing | 02, 04, 14, 17, 18 |
| Low IPC, one page walk per op | Working set larger than the TLB reach | 01, 04 |
| `branch-misses` near 0.5 per op | A branch on random data | 03 |
| `branch-misses` near 1 per op, time around an indirect `call` | Virtual calls with mixed types | 21 |
| Hundreds of instructions per op, IPC fine | Too much work: allocation, formatting, copies | 16, 25, 26, 28, 29 |
| Low IPC, no misses of any kind | A latency-bound chain or a slow instruction | 20, 22, 23, 24 |

The last two rows matter most in an interview. A high IPC does not mean fast code, and a low IPC does not have to be a cache miss.

### Results

One run on the i7-8565U under WSL2, GCC 15.2. Each number is the median of 3 short runs. Expect 10 to 20% of movement, and more for the multi-threaded ones.

| # | Slow | Fast | ns per op | Speedup |
|---|---|---|---|---|
| | **Threads** | | | |
| 08 | [CAS loop](08_cas_vs_fetch_add/README.md) | `fetch_add`, then one counter per thread | 91.4 / 31.8 / 0.53 | 2.9x / 171x |
| 09 | [seq_cst store](09_seq_cst_store/README.md) | release store | 6.89 / 1.10 | 6.3x |
| 10 | [SPSC ring that reads both indices](10_spsc_cached_index/README.md) | Cached copy of the other index | 18.4 / 12.4 | 1.5x |
| 11 | [Formatting inside the lock](11_lock_scope/README.md) | Outside the lock, then batched | 606 / 232 / 86.6 | 2.6x / 7.0x |
| 12 | [`shared_ptr` by value](12_shared_ptr_copy/README.md) | `const T&` | 55.7 / 0.48 | 115x |
| 13 | [Condition variable handoff](13_blocking_handoff/README.md) | Busy polling | 117,276 / 77.2 | 1519x |
| | **Memory** | | | |
| 14 | [Array of structs](14_aos_vs_soa/README.md) | Struct of arrays | 5.36 / 0.46 | 11.6x |
| 15 | [`std::map` order book](15_order_book/README.md) | Sorted vector, best price at the back | 35.0 / 15.8 | 2.2x |
| 16 | [`new` and `delete`](16_heap_vs_pool/README.md) | Preallocated pool | 19.6 / 4.11 | 4.8x |
| 17 | [Map keyed by `std::string`](17_symbol_lookup/README.md) | Integer key, then array by dense id | 49.4 / 11.4 / 1.12 | 4.3x / 44x |
| 18 | [One lookup at a time](18_batch_prefetch/README.md) | Prefetch the whole batch | 70.9 / 36.6 | 1.9x |
| 19 | [First touch on the hot path](19_page_faults/README.md) | Prefaulted arena | 1,672 / 12.5 | 134x |
| 20 | [Two narrow stores, one wide load](20_store_forwarding/README.md) | Combine in a register | 5.89 / 2.13 | 2.8x |
| | **Core** | | | |
| 21 | [Mixed virtual calls](21_virtual_dispatch/README.md) | One vector per type, inlined | 7.70 / 0.54 | 14x |
| 22 | [`%` by a run-time value](22_modulo_vs_mask/README.md) | Power-of-two mask | 8.63 / 1.38 | 6.3x |
| 23 | [One accumulator](23_dependency_chain/README.md) | Eight accumulators | 1.05 / 0.34 | 3.1x |
| 24 | [Denormals](24_denormals/README.md) | Flush to zero | 18.8 / 0.23 | 80x |
| | **Software overhead** | | | |
| 25 | [Streams and strings](25_message_parsing/README.md) | Parse in place | 701 / 57.7 | 12x |
| 26 | [`fprintf` on the hot path](26_hot_path_logging/README.md) | Binary records, background thread | 506 / 4.76 | 106x |
| 27 | [One system call per message](27_syscall_batching/README.md) | One per 64 messages | 620 / 8.93 | 69x |
| 28 | [Exception for a rejected order](28_exceptions/README.md) | Error code | 166 / 1.82 | 91x |
| 29 | [`for (auto o : orders)`](29_accidental_copies/README.md) | `for (const auto& o : orders)` | 12.4 / 0.38 | 32x |

30, [lock-free ring vs. mutex queue](30_ring_vs_queue/README.md), is not in the table. Its results are in its own README, so you can predict them first.

How to read these numbers:

1. **ns per op is wall time divided by the total ops of all threads. Cycles are summed over all threads.** In a 4-thread example, cycles per op can stay flat while ns per op falls.
2. **The kernel examples (11, 13, 19, 27) look worse here than on a tuned server.** WSL2 is a virtual machine and this CPU runs with Meltdown, MDS and Spectre mitigations. The gap on bare metal is smaller, but the ranking is the same.
3. **These are averages of throughput loops.** A trading system is judged on tail latency (p99, p99.9). Several fixes here (16, 19, 26, 13) matter even more for the tail than for the mean, because the slow variant is sometimes much slower than its average.
4. **At `perf_event_paranoid` 2, perf counts user space only.** In 13, 19 and 27 the cycles do not explain the time. The "time in the kernel" row does.

Left out, because they would give away problems in this repo: spinlock variants and `pause` (23), rwlock vs. seqlock (27), open-addressing hash tables (29).

### Adding a pair

1. Create `NN_name/name.cpp` with the next free number, and include `../common/lab.hpp`. The Makefile and `compare.py` find it by name.
2. Start with a comment that says what the program does, then a line `// perf: event, event` with up to 3 events that show the problem.
3. Pass the variants to `lab::run`, slowest first.
4. Run `make check`, then make sure the event really moves. If it does not, the compiler has probably removed the problem.

## Files

| File | What it is |
|---|---|
| `NN_name/name.cpp` | One benchmark per directory |
| `NN_name/README.md` | Predictions, exact commands, how to read the output |
| `common/bench.hpp` | Size parsing, optimization guards, calibrated timing loop, region-of-interest support |
| `common/lab.hpp` | Harness for the variants in 08 to 30 |
| `compare.py` | Runs the variants of an exercise under `perf stat` and prints them side by side |
| `Makefile` | Builds `bin/<name>` with `-O2 -g -fno-omit-frame-pointer` |
| `check.sh` | Reports what perf can do on this machine |
| `roi.sh` | Runs `perf stat` or `perf record` on the measured loop only |
| `tma1.sh` | Top-down Level 1 from raw events, for when `-M TopdownL1` shows `nan` |

## Quick start

```
cd perf-lab
make              # builds bin/traversal, bin/pointer_chase, ...
make smoke        # 0.2 s per benchmark, fails if a loop was optimized away
./check.sh        # what works here, and what to use instead of what does not
```

Requirements: Linux (or WSL2), `g++` with C++20, `make`, `perf`. On Ubuntu `perf` comes from `linux-tools-generic` (WSL2 has no `linux-tools-$(uname -r)` package, but the generic one works).

## 01 to 07 have the same interface

(08 to 29 take `bin/<name> slow|fast [--seconds S] [--ops N]`. 30 takes `queue|ring-shared|ring-padded` instead of `slow|fast`.)

```
bin/<name> MODE SIZE [--seconds S] [--reps N] [--thp]
```

1. **MODE** picks the variant (`seq`/`rand`, `sorted`/`unsorted`, ...).
2. **SIZE** is the working-set size. It takes `K`, `M`, `G` suffixes (binary: `4M` = 4 MiB). For `matrix` it is the dimension N, for `false_sharing` it is the gap between the two counters in bytes.
3. **`--seconds S`** (default 2): the measured loop repeats the kernel until about S seconds have passed. A short untimed calibration run picks the repeat count first, so every run lasts about 1–5 s whatever the size.
4. **`--reps N`** fixes the repeat count instead (for differential runs: two `--reps` values, subtract the counts).
5. **`--thp`** asks for 2 MiB transparent huge pages (`madvise(MADV_HUGEPAGE)`). Without it the benchmark asks for 4 KiB pages explicitly (`MADV_NOHUGEPAGE`).

Each run prints the repeat count, the number of operations, the time, **ns per operation** and a checksum. Divide perf's counts by the number of operations to get "per load" or "per element" numbers, which are easier to reason about than totals.

### How the loops are kept alive at -O2

The compiler is free to delete or hoist work whose result is never used, which would make a benchmark measure nothing. Guards in `common/bench.hpp`:

1. Every kernel is `noinline` and returns a value that depends on all of its work (a sum, the final pointer of a chase).
2. The values are folded into a checksum that is printed.
3. `clobber_memory()` (an empty `asm volatile` with a `"memory"` clobber) runs between repetitions, so the compiler cannot reuse the previous call's result.
4. Where `-O2` would change *what* is measured, an empty `asm volatile` blocks it. `03_branch` keeps its branch (GCC would otherwise turn it into `cmov`), and `07_topdown` keeps its scalar loop (GCC would vectorize it).
5. At run time, `report()` exits with status 3 if a loop ran faster than 20 operations per ns, which no core can do. `make smoke` stops on that.

`make disasm` writes `bin/<name>.s` with source interleaved. Check that the loop you think you are measuring is there.

## Permissions: `kernel.perf_event_paranoid`

```
cat /proc/sys/kernel/perf_event_paranoid
sudo sysctl kernel.perf_event_paranoid=1     # until reboot (WSL: until wsl --shutdown)
```

| Value | What an unprivileged user can do |
|---|---|
| 4, 3 | Nothing (Debian and Ubuntu patch) |
| 2 | Count and sample **your own processes in user space only** |
| 1 | Also kernel time of your processes (`:k`, kernel callchains) |
| 0 | Also CPU-wide events (`-a`), still no raw tracepoints |
| −1 | Everything |

**At 2, perf adds `:u` to every event for you** (`cycles` becomes `cycles:u`), refuses `cycles:k` with `<not supported>`, and refuses `perf record -g` because it wants kernel callchains too. Add `--user-callchains` to `perf record -g` at 2. Everything in this lab works at 2. Level 1 adds kernel time, which matters only for the page-fault questions in 01.

## Reading `perf stat` output

A real run (paranoid 1, so `:u` and `:k` are explicit here):

```
$ ./roi.sh perf stat -e task-clock,cycles:u,instructions:u,cycles:k,l1d.replacement,\
mem_load_retired.l1_miss,mem_load_retired.l2_miss,mem_load_retired.l3_miss,\
dtlb_load_misses.walk_completed -- bin/traversal rand 256M
Events disabled
Events enabled
Events disabled
traversal rand 256M
  reps          1
  load          3.355e+07
  time          2.193 s
  ns/load       65.351
  checksum      a0bfe230d8ab205c

 Performance counter stats for 'bin/traversal rand 256M':

           2192.82 msec task-clock
        2616256256      cycles:u                                         (62.25%)
         503932885      instructions:u                                   (74.85%)
          26431796      cycles:k                                         (74.93%)
         125583204      l1d.replacement                                  (75.10%)
          33578965      mem_load_retired.l1_miss                         (75.19%)
          33589745      mem_load_retired.l2_miss                         (75.20%)
          33191200      mem_load_retired.l3_miss                         (75.06%)
          32846480      dtlb_load_misses.walk_completed                  (49.70%)
```

Per load (÷ 3.355e7): 78 user cycles, 15 instructions (IPC 0.19), 1.0 L1, L2 and L3 miss, 0.98 page walks, and 3.7 lines brought into L1 (the data line plus page-table lines). Kernel cycles are 1% of user cycles because `roi.sh` left the page faults of the setup phase out. Without `roi.sh`, `cycles:k` is about 400 million here, from 65,536 page faults.

1. **First column:** the count. With `-x,` perf prints CSV instead (value, unit, event, run time, percent running, ...), which is easier to parse. See `tma1.sh` for an example.
2. **Suffixes on the event name** are the privilege filter the event actually ran with:
   - `:u` counts only user space (ring 3).
   - `:k` counts only the kernel (ring 0).
   - No suffix counts both.
   - `:h` counts only the hypervisor (host), `:G`/`:H` count only guest or host under KVM. In a WSL2 guest, `:h` is not meaningful.
   - Precision modifiers `:p`, `:pp`, `:ppp` ask for PEBS-precise samples (only matters for `perf record`).

   If you asked for `cycles` and perf printed `cycles:u`, perf added the `:u` because of `perf_event_paranoid`. Kernel work (page faults, syscalls) is then invisible, and only the `user`/`sys` seconds at the bottom tell you how much there was.
3. **A `#` column**, when perf prints one (with the default event set, `-M` metrics, or `cycles` next to `instructions`), is a derived metric: GHz, insn per cycle, "of all branches". Check what it divides by before trusting it.
4. **The percentage in parentheses at the end is multiplexing.** A core has a few programmable counters: 4 per hardware thread on Skylake-family cores with SMT on (8 with SMT off), plus fixed counters for instructions, cycles and ref-cycles. The run above asks for 6 programmable events plus `cycles` twice (`:u` and `:k` need separate counters), so the kernel time-slices them. `(49.70%)` means that event was counted during 49.70% of the run, and perf **scaled** the count up by 1/0.4970 to estimate the full run. Scaling assumes the program behaves the same in every slice. That is roughly true for a steady loop and wrong for a program with phases.
   - No percentage (or 100%) means the event counted the whole time and the value is exact.
   - Put events whose ratio you want (misses and loads, for example) in one **group** with braces, `-e '{cycles,instructions,mem_load_retired.l1_miss}'`. A group is scheduled all at once or not at all, so the ratio comes from the same instructions even if the group as a whole is multiplexed.
   - A group that cannot fit at all prints `<not counted>`.
5. **`<not supported>`** means the event does not exist on this PMU or this privilege level (`cycles:k` at paranoid 2, `LLC-load-misses` on many Intel client parts, AnyThread events under a hypervisor).
6. **`task-clock`, `CPUs utilized`, GHz:** `cycles / task-clock` is the average frequency while running. On a laptop it moves a lot between runs. **Reason in cycles and per-operation counts, not in ns.** `CPUs utilized` below 1 for a single-threaded benchmark means it was descheduled (a VM losing time to the host shows up here).
7. Under `./roi.sh`, perf also prints `Events disabled` / `Events enabled` lines. Those are the region-of-interest switches, not errors.

### Turning counts into the numbers in the exercises

| Metric | Formula |
|---|---|
| IPC | instructions / cycles |
| Per operation | event count / operations (the benchmark prints the operation count) |
| MPKI (misses per kilo-instruction) | 1000 × misses / instructions |
| Branch-miss rate | branch-misses / branches |
| Average frequency | cycles / task-clock |

MPKI depends on how many instructions the loop has. "Misses per load" or "per element" do not, so the exercises use those first and MPKI second.

## Counting only the measured loop: `roi.sh`

Each benchmark allocates memory, faults its pages in, maybe shuffles or sorts, and runs an untimed calibration before the timed loop. Plain `perf stat bin/...` counts all of that. For `pointer_chase list-rand 256M`, the Sattolo shuffle alone is several hundred million random writes.

```
./roi.sh perf stat -e cycles,instructions -- bin/pointer_chase list-rand 256M
./roi.sh perf record -e cpu-clock -g -- bin/hotspots 1M
```

`roi.sh` starts perf with events disabled (`-D -1`) and a control FIFO (`--control fifo:ctl,ack`, perf 5.10+). The benchmark writes `enable` just before the timed loop and `disable` just after. Use it for every per-operation number in this lab. Compare once with and once without it to see how much the setup costs.

## This machine: WSL2 on an i7-8565U (Whiskey Lake, Skylake core)

The predictions in the exercises use these parameters. Look up your own (`lscpu --caches`, Intel's optimization reference manual, Agner Fog's tables, Hennessy & Patterson ch. 2 and appendix B for the cache and TLB models) if your CPU differs.

| Structure | Skylake client core (i7-8565U) |
|---|---|
| Width | 4 uops/cycle allocate and retire, 8 execution ports (port 0, 1, 5, 6 ALUs, port 2, 3 loads, port 4 store data, port 7 store address) |
| L1D | 32 KiB, 8-way, 64 sets, 64 B lines, 4 cycles load-to-use for a pointer chase (5 with complex addressing) |
| L2 | 256 KiB, 4-way, 1024 sets, about 12 cycles |
| L3 (LLC) | 8 MiB shared, 16-way, 4 slices, about 40 cycles, inclusive |
| DRAM | about 80–100 ns on bare metal, more in a VM |
| L1 DTLB | 64 entries for 4 KiB pages (256 KiB reach), 32 for 2 MiB |
| L2 TLB (STLB) | 1536 entries shared by 4 KiB and 2 MiB pages (6 MiB reach with 4 KiB pages), 2 page walkers |
| Branch mispredict | about 15–20 cycles from resolution to the right path |
| `div r32` | about 26 cycles latency |
| `imul r64` | 3 cycles latency |

### What WSL2 changes

`./check.sh` tells you which of these apply. On the i7-8565U under WSL2 (Hyper-V), on 2026-12-10, with perf 7.0:

1. **Counting works**, including model-specific events (`mem_load_retired.*`, `dtlb_load_misses.*`, `mem_load_l3_hit_retired.xsnp_hitm`).
2. **Generic `LLC-loads`/`LLC-load-misses` are `<not supported>`.** Use `mem_load_retired.l3_miss` (demand loads that missed L3) or `cache-misses` (`LONGEST_LAT_CACHE.MISS`, all LLC misses, prefetches included).
3. **Sampling works on hardware events, but not precisely.** `perf record -e cycles` works, `-e cycles:pp` fails (no PEBS in the guest). Samples skid a few instructions past the instruction that caused them. `-e cpu-clock` (a timer, no PMU needed) always works.
4. **`perf mem` and `perf c2c` do not work** ("memory events not supported"). Both need PEBS load-latency sampling. Exercises 01, 02 and 06 give the `perf stat` alternatives.
5. **`perf stat -M TopdownL1` and `--topdown` print `nan`** for Backend Bound and Bad Speculation. They need `INT_MISC.RECOVERY_CYCLES_ANY` (the AnyThread bit), which Hyper-V blocks. `./tma1.sh` computes Level 1 from per-thread events that do count.
6. **`cycles` reads about 9% low.** A dependent pointer chase in L1 cannot go faster than 4 cycles per load on this core, yet it measures 3.6–3.7 cycles per load here, by two independent methods (`roi.sh` and a two-`--reps` difference). Instruction counts are exact. Treat cycle-based numbers as ±10%.
7. **2 MiB pages do not reduce the TLB miss count**, only the walk time. Every walk still completes as a 4 KiB walk, which is what you see when the host backs guest memory with 4 KiB pages: the TLB then caches a guest 2 MiB page as 4 KiB pieces. See 01.
8. **vCPU numbers are virtual.** `lscpu` says CPUs 0 and 1 are SMT siblings, but the host decides where vCPUs run.
9. **The frequency moves a lot** (1.1–2.5 GHz between runs on this laptop) and the host takes some time slices (`CPUs utilized` below 1). Use cycles and per-operation counts.

## Event cheat sheet (Skylake family)

`perf list` gives the full list, `perf list -v <name>` the description. `./check.sh` prints the cache, branch and TLB subset.

| You want | Generic event | Skylake event | Notes |
|---|---|---|---|
| Lines brought into L1D | `L1-dcache-load-misses` | `l1d.replacement` | Counts fills, prefetches included |
| Loads that missed L1D | | `mem_load_retired.l1_miss` | Retired demand loads only. A load that hits a line already on its way (fill buffer) counts as `mem_load_retired.fb_hit` instead |
| Loads that missed L2 / L3 | `LLC-load-misses` (not here) | `mem_load_retired.l2_miss`, `mem_load_retired.l3_miss` | Demand loads, so prefetched lines count as hits |
| All LLC misses | `cache-misses` | `longest_lat_cache.miss` | Includes prefetches and code |
| Page walks | `dTLB-load-misses` | `dtlb_load_misses.walk_completed` | `miss_causes_a_walk` also counts walks that were started and abandoned |
| STLB hits | | `dtlb_load_misses.stlb_hit` | Missed the L1 DTLB, hit the STLB (about 9 cycles extra) |
| Cycles spent walking | | `dtlb_load_misses.walk_active` | Divide by `walk_completed` for cycles per walk |
| Branch mispredicts | `branch-misses` | `br_misp_retired.all_branches` | Same counter here |
| Stalls waiting on memory | | `cycle_activity.stalls_mem_any`, `cycle_activity.stalls_l3_miss` | Cycles with nothing executing and a load outstanding |
| Line stolen by another core | | `mem_load_l3_hit_retired.xsnp_hitm` | Load hit a line Modified in another core's cache |
| Top-down Level 1 | `-M TopdownL1` | see `tma1.sh` | |
