# 05 Hotspots: perf record, report, annotate and flame graphs

## What it runs

`bin/hotspots SIZE` runs a five-stage pipeline over SIZE records of 16 B, repeated for about 2 s.

```
main
'- run_pipeline
   |- generate_records   xorshift fill
   |- checksum_fnv       byte-wise FNV-1a over each 8 B key
   |- sort_keys          copy the keys, std::sort them
   |- score_records    -> modmix(rounds = 2)
   '- validate_records -> modmix(rounds = 1)
```

| Function | Work per record | Critical path per record |
|---|---|---|
| `generate_records` | one xorshift64, two stores | xorshift chain, about 6 cycles |
| `checksum_fnv` | 8 × (`xor`, `imul`) | 8 × (1 + 3) = 32 cycles, every step depends on the last |
| `sort_keys` | a copy, then about log2(N) comparisons with unpredictable branches | about 20 comparisons at N = 1M, many mispredicted |
| `modmix` | `rounds` × (`imul`, `add`, 32-bit `div`) | about 30 cycles per round, the `div` chain |

`modmix` is reached through **two callers** (`score_records` and `validate_records`). That makes a flat profile and a call-graph profile disagree about where its time belongs.

## Depends on

- Sampling (`check.sh`: "sampling on cpu-clock", or "sampling on hardware events" for `-e cycles`).
- Call graphs: "call graphs (-g)" (at paranoid 2 add `--user-callchains`, as in every command below), and "call graphs (--call-graph dwarf)".
- Flame graphs: "FlameGraph scripts" or "perf script report flamegraph".

## Predict first

Givens: the table above, branch mispredict penalty about 15–20 cycles, `div r32` latency about 26 cycles, `imul` 3 cycles. Assume `std::sort` on N random 64-bit keys does about N log2 N comparisons and mispredicts about half of the data-dependent branches.

1. Percentage of samples in each function at SIZE = 1M (`perf report --no-children`). Write cycles per record for each function first, then normalize.
2. Of `modmix`'s share, how much comes through `score_records` and how much through `validate_records`?
3. In `perf report --children`, what is the "Children" percentage of `run_pipeline` and of `main`? Of `sort_keys`?
4. In `perf annotate` of `modmix`, which instruction collects the most samples? (Think about timer-interrupt sampling and when an instruction "is executing".)
5. Sampling `instructions` instead of `cpu-clock`: which function gains share, and which loses?
6. At SIZE = 64K and 16M, does `sort_keys` take a bigger or smaller share than at 1M?

## Run

```
cd perf-lab

# 1. Flat profile and call graph, frame-pointer unwinding
./roi.sh perf record -e cpu-clock -F 999 -g --user-callchains -o fp.data -- bin/hotspots 1M
perf report -i fp.data --stdio --no-children --sort symbol -g none        # flat: self time
perf report -i fp.data --stdio --children --sort symbol -g none           # self + callees
perf report -i fp.data --stdio --no-children --symbol-filter=modmix -G    # who calls modmix
perf report -i fp.data                                                    # interactive (TUI)

# 2. The same with DWARF unwinding
./roi.sh perf record -e cpu-clock -F 999 --call-graph dwarf --user-callchains -o dwarf.data -- bin/hotspots 1M
perf report -i dwarf.data --stdio --no-children --symbol-filter=modmix -G

# 3. Annotate one function (C++ names need the full demangled signature)
perf annotate -i fp.data --stdio -s 'modmix(Record const*, unsigned long, unsigned int, int)'

# 4. Sample something other than time
./roi.sh perf record -e instructions -o ins.data -- bin/hotspots 1M
perf report -i ins.data --stdio --no-children --sort symbol -g none
./roi.sh perf record -e branch-misses -o bm.data -- bin/hotspots 1M
perf report -i bm.data --stdio --no-children --sort symbol -g none

# 5. Flame graph (FlameGraph scripts are perl, no build step)
git clone https://github.com/brendangregg/FlameGraph ~/FlameGraph
perf script -i dwarf.data | ~/FlameGraph/stackcollapse-perf.pl > hotspots.folded
~/FlameGraph/flamegraph.pl hotspots.folded > hotspots.svg
explorer.exe "$(wslpath -w hotspots.svg)"   # WSL2: opens in the Windows browser

# 6. Size dependence
for s in 64K 16M; do
  ./roi.sh perf record -q -e cpu-clock -o h$s.data -- bin/hotspots $s
  perf report -i h$s.data --stdio --no-children --sort symbol -g none
done
```

## Reading the output

1. **`--no-children` (self)** charges each sample to the function the sampled instruction is in. Percentages add up to 100%. Use it to find where the CPU is.
2. **`--children`** also charges each sample to every caller on the stack. `main` gets about 100%, and the percentages no longer add up. Use it to find which subtree to work on.
3. **`-G`** (`--inverted`, caller-based graph) shows, under a function, the paths that led to it, with each path's share.
4. **Template and inlined frames.** `std::sort` shows as `std::__introsort_loop<...>` plus `(inlined)` frames such as `std::__unguarded_partition`. perf reads inlining from the DWARF info that `-g` put in the binary.
5. **Frame pointers vs. DWARF.** `-g` (frame pointers) is cheap and small. It walks the `rbp` chain, so a function without a frame-pointer setup breaks it. GCC 15 gives no frame pointer to a *leaf* function that needs no stack frame, even with `-fno-omit-frame-pointer -mno-omit-leaf-frame-pointer`. When a sample lands in such a leaf (`modmix`, `checksum_fnv`, `generate_records`), `rbp` still points at the caller's frame, and the unwinder skips the caller. `--call-graph dwarf` copies 8 KiB of stack per sample and unwinds it afterwards with the DWARF CFI, so it gets every frame right, at 50–100 times the file size.
6. **`perf annotate`** prints each instruction with its share of the function's samples, and source lines from `-g`. With timer sampling (`cpu-clock`) or a non-precise hardware event, a sample is charged to the instruction the core would execute next when the interrupt arrived. A long-latency instruction is blamed on the instruction *after* it: the "skid".
7. **Sampling `instructions`** gives "where instructions retire", not "where time goes". A function with high IPC gains share, a function with low IPC loses it.
8. **Kernel samples** appear as `[k] 0xffffffff...` when `kernel.kptr_restrict` hides kernel symbols. With `roi.sh` there are almost none.

## Expected values and why

<details>
<summary>Open after you have written your predictions</summary>

Reasoning, per record at N = 1M (2^20):

1. `generate_records` about 6 cycles. `checksum_fnv` 32 cycles. `modmix` 3 rounds in total × about 30 = 90 cycles. `sort_keys`: about 20 comparisons per key, about 10 mispredicts × 20 cycles = 200 cycles plus the comparisons and moves, about 250. Total about 380, so sort about 65%, modmix about 24%, FNV about 8%, generate about 2%.
2. `score_records` runs 2 rounds and `validate_records` 1, so modmix splits 2:1.
3. `--children`: `main` and `run_pipeline` 100% (minus a few samples outside the loop). `sort_keys` about 65% (its own copy loop plus all of `std::sort`).
4. Annotate: the `div` instructions themselves get few samples. The instruction right after each `div` gets most of them.
5. Sampling `instructions`: `checksum_fnv` (2 instructions per 4 cycles, a relatively high IPC) gains share. `sort_keys` (mispredicts, low IPC) and `modmix` (one `div` per 30 cycles) lose share.
6. `sort_keys` costs N log N, the others N, so its share grows slowly with N.

Measured here (i7-8565U, WSL2, perf 7.0, GCC 15.2, 1M records):

| Function (self, `cpu-clock`) | Share |
|---|---|
| `std::__introsort_loop` (inside `sort_keys`) | 57.7% |
| `modmix` | 21.8% |
| `sort_keys` (key copy plus inlined `std::__final_insertion_sort`) | 9.8% |
| `checksum_fnv` | 8.9% |
| `generate_records` | 1.7% |

1. **Callers of `modmix` with `-g` (frame pointers):** one path, `main → run_pipeline → modmix`, 21.8%. `score_records` and `validate_records` are missing, because `modmix` is a leaf without a frame pointer.
2. **The same with `--call-graph dwarf`:** `run_pipeline → score_records → modmix` 14.9% and `run_pipeline → validate_records → modmix` 7.3%, the 2:1 split. The `dwarf.data` file was 26 MB against 331 KB for `fp.data`.
3. **`--children`:** `run_pipeline` 89% with frame pointers (the samples in leaf functions skip it), 100% with DWARF.
4. **Annotate `modmix`:** 30% of its samples on the `mov %edx,%eax` right after one `div`, 26% on the `cmp` after another, and only 1–2% on the `div` instructions.
5. **Sampling `instructions`** (SIZE 256K): `checksum_fnv` 28% (from 9% of time), `std::__introsort_loop` 42%, `modmix` out of the top 3.
6. **Size:** at 64K, introsort 51% and modmix 26%. At 16M, introsort 54% and modmix 24%.
7. **Branch-miss samples:** 87% in `std::__introsort_loop`, 13% in `sort_keys` (the inlined insertion sort), essentially none elsewhere.

</details>

## If something is unavailable

| Missing | Use instead |
|---|---|
| Hardware-event sampling (`-e cycles`) | `-e cpu-clock` (a timer, always available) |
| `:pp` precise sampling (no PEBS in WSL2) | Plain events, and read the annotate output with skid in mind |
| `-g` at paranoid 2 | `-g --user-callchains` (kernel callchains are what paranoid 2 refuses) |
| `--call-graph dwarf` (perf built without libdw/libunwind) | `-g`, and remember the missing leaf callers. Or make the hot leaf non-leaf for the experiment |
| LBR call stacks (`--call-graph lbr`, needs a real PMU) | `--call-graph dwarf` |
| FlameGraph scripts (no network) | `perf report --stdio --children` gives the same tree as text, and `perf script report flamegraph` exists in perf builds with Python scripting |

## Follow-ups

1. Make `checksum_fnv` faster without changing its result. Predict the new profile first.
2. Replace `std::sort` with a radix sort. How does the profile change at 64K and at 16M?
3. Record with `-e cycles` and with `-e cpu-clock` at the same frequency (`-F 999`). Do the two profiles agree, and should they?
