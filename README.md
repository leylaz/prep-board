# prep-board

C++ (plus a little C and Python) practice problems for CPU performance engineering interviews. Each problem has an interface header, a stub solution file to fill in, and GoogleTest tests that fail until the problem is solved.

## Requirements

- CMake 3.25+, Ninja, and GCC 12+ or Clang 16+ (C++20, `<bit>`).
- On Ubuntu or WSL: `sudo apt install build-essential cmake ninja-build`
- GoogleTest is downloaded automatically by CMake (FetchContent). Nothing to install.
- Python 3.10+ for `11_python_sweep` only.

## Build and test

```
cmake --preset debug          # configure into build/debug
cmake --build --preset debug  # build everything
ctest --preset debug          # run all tests
ctest --preset debug -L 02_cache_sim                  # one problem
ctest --preset debug -R "02_cache_sim.Replacement"    # one suite (regex on the test name)
```

| Preset | What it is |
|---|---|
| `debug` | `-O0 -g` |
| `release` | `-O3`, use this for the `08_latency_bench`, `12_barrier_bench`, `18_perf_counters` and `20_bounded_queue` timing runs |
| `asan` | Debug + `-fsanitize=address,undefined` (`ENABLE_SANITIZERS=ON`) |
| `tsan` | Debug + `-fsanitize=thread` (`ENABLE_TSAN=ON`). Its test preset only runs `09_barrier`, `12_barrier_bench`, `14_allocators`, `20_bounded_queue`, `21_spsc_ring`, `23_spinlocks`, `24_litmus`, `27_rwlock_seqlock`, `28_thread_pool`, `32_queue_thread_pool`, `33_lockfree_stack_reclamation`, `34_double_checked_locking`, `35_seqlock_single_writer`, `36_triple_buffer`, `37_rcu_snapshot`, `38_broadcast_ring`, `39_mpmc_queue` and `40_double_width_cas` |

Every CTest name is prefixed with its folder (for example `04_rob.ROB.FlushAcrossWrapPoint`), and every problem has a matching label, so both `-R` and `-L` work.

Run a single test binary directly for full GoogleTest output and filters:

```
./build/debug/problems/data_structures/01_lru_cache/test_lru_cache --gtest_filter='LRUCache.*'
```

### VS Code (CMake Tools)

1. Install the **CMake Tools** and **C/C++** (or clangd) extensions. Under WSL, open the folder with the WSL extension.
2. The status bar shows a preset picker. Choose `debug` (or `asan`, `tsan`).
3. Use **Build** in the status bar (or F7) to build.
4. The **Testing** sidebar (beaker icon) lists every GoogleTest case through CTest. Run or debug individual tests from there.
5. `compile_commands.json` is generated in `build/<preset>/` for IntelliSense and clangd.

Tip for WSL: building under `/mnt/c/...` is noticeably slower than on the Linux filesystem (`~/...`).

## Adding a new problem

1. Create `problems/<category>/NN_name/` with the next free number. Numbers are global across categories, so problem 15 is always TAGE. The categories are listed under [Problems](#problems).
2. Add `name.hpp`, `name.cpp` (stubs that `throw std::logic_error("not implemented")`), `test_name.cpp` and `README.md`.
3. Add `problems/<category>/NN_name/CMakeLists.txt`:
   ```cmake
   prep_add_problem(
     NAME    name
     SOURCES name.cpp
     TESTS   test_name.cpp
     # LIBS  Threads::Threads   # if needed
   )
   ```
4. Re-run `cmake --preset debug`. The top-level `CMakeLists.txt` picks up every `problems/*/*/CMakeLists.txt` automatically.
5. Add a row to its category's table below.

`prep_add_problem` (in `cmake/PrepBoard.cmake`) builds a library and a `test_<name>` executable, turns on `-Wall -Wextra -Wpedantic`, and registers the tests with `gtest_discover_tests`.

## Problems

### Fundamentals (`fundamentals/`)

Language and bit-level warm-ups.

| # | Problem | Topic | Status |
|---|---|---|---|
| 00 | [C++ fundamental and integer types](problems/fundamentals/00_int_types/README.md) | Widths and data models, the three `char` types, signed and unsigned UB, promotions, `<cstdint>`, IEEE-754, layout and aliasing, x86-64 assembly (written questions, C++ and `.S` tasks) | Not started |
| 10 | [Fundamentals](problems/fundamentals/10_fundamentals/README.md) | Bit tricks, alignment | Not started |

### Microarchitecture (`microarch/`)

Models of core and memory-system structures.

| # | Problem | Topic | Status |
|---|---|---|---|
| 02 | [Cache simulator](problems/microarch/02_cache_sim/README.md) | Set-assoc cache, LRU/tree-PLRU, write-back, stride prefetcher | Not started |
| 03 | [Branch predictor](problems/microarch/03_branch_predictor/README.md) | Bimodal, gshare, MPKI, trace runner, TAGE-lite | Not started |
| 04 | [Reorder buffer](problems/microarch/04_rob/README.md) | Circular buffer, in-order retire, mispredict flush | Not started |
| 05 | [Store queue search](problems/microarch/05_store_queue_search/README.md) | Store-to-load forwarding | Not started |
| 06 | [Scheduler select](problems/microarch/06_scheduler_select/README.md) | Oldest-N ready with countr_zero/popcount | Not started |
| 07 | [MOESI](problems/microarch/07_moesi/README.md) | Coherence transition table | Not started |
| 15 | [TAGE](problems/microarch/15_tage/README.md) | 4 tagged tables, geometric histories, folded history, allocation, useful-counter aging | Not started |
| 16 | [Store sets](problems/microarch/16_store_sets/README.md) | SSIT and LFST, merge rules, violations and false dependences | Not started |
| 17 | [Banked L1D](problems/microarch/17_banked_l1d/README.md) | 48 KiB 12-way, 8 banks, plain and XOR bank hashes, conflict rate | Not started |

### Performance measurement (`performance/`)

Microbenchmarks, hardware counters and analysis of results.

| # | Problem | Topic | Status |
|---|---|---|---|
| 08 | [Latency bench](problems/performance/08_latency_bench/README.md) | C11 pointer chase, Sattolo, reading the latency curve | Not started |
| 11 | [Python sweep](problems/performance/11_python_sweep/README.md) | Stats parsing, geomean speedup, plotting (pytest) | Not started |
| 18 | [perf counters](problems/performance/18_perf_counters/README.md) | perf_event_open counter group, IPC and MPKI of a pointer chase and a stream (C11, Linux) | Not started |
| 19 | [TMA Level 1](problems/performance/19_tma_level1/README.md) | Top-down Frontend, Bad Speculation, Retiring, Backend Bound | Not started |
| 26 | [Blocked matmul](problems/performance/26_matmul/README.md) | ijk vs ikj vs tiled multiply, tiled transpose, tile-size sweep (C11) | Not started |

### Concurrency and thread safety (`concurrency/`)

Barriers, locks, lock-free structures, memory ordering and thread pools.

| # | Problem | Topic | Status |
|---|---|---|---|
| 09 | [Barrier](problems/concurrency/09_barrier/README.md) | Sense-reversing and tree barriers, atomics, TSan | Not started |
| 12 | [Barrier shoot-out](problems/concurrency/12_barrier_bench/README.md) | pthread, sense-reversing, combining-tree and dissemination barriers timed at 32/64/128 threads (C11) | Not started |
| 20 | [Bounded queue](problems/concurrency/20_bounded_queue/README.md) | mutex and condition_variable queue, close(), false-sharing benchmark | Not started |
| 21 | [SPSC ring](problems/concurrency/21_spsc_ring/README.md) | TTAS spinlock, lock-free SPSC ring, memory-order justification | Not started |
| 22 | [AArch64 atomics](problems/concurrency/22_aarch64_atomics/README.md) | ldar, stlr, LL/SC, LSE in the assembly, NEON float sum | Not started |
| 23 | [Spinlocks](problems/concurrency/23_spinlocks/README.md) | TAS, TTAS with backoff, ticket and MCS locks against pthread_mutex, throughput at 1 to 32 threads, cost of `pause` (C11) | Not started |
| 24 | [Litmus tests](problems/concurrency/24_litmus/README.md) | MP, SB and LB with your memory orders, a stress harness that counts forbidden outcomes (C11) | Not started |
| 27 | [rwlock and seqlock](problems/concurrency/27_rwlock_seqlock/README.md) | Writer-preferring rwlock on a mutex and condvars, seqlock with C11 fences (C11) | Not started |
| 28 | [Thread pool](problems/concurrency/28_thread_pool/README.md) | Bounded task queue, wait_idle, drain or drop on shutdown (C11) | Not started |
| 32 | [Queue and thread pool](problems/concurrency/32_queue_thread_pool/README.md) | Bounded blocking queue with close(), then a thread pool on top of it: graceful shutdown, throwing tasks | Not started |
| 33 | [Lock-free stack and reclamation](problems/concurrency/33_lockfree_stack_reclamation/README.md) | Treiber stack that leaks, tagged head over a node pool, hazard pointers, ABA, memory-order justification | Not started |
| 34 | [Double-checked locking](problems/concurrency/34_double_checked_locking/README.md) | Lazy<T> with an atomic pointer and a mutex, publication, throwing constructors, against local static and call_once | Not started |
| 35 | [One writer, many readers of a struct (seqlock)](problems/concurrency/35_seqlock_single_writer/README.md) | Seqlock<T> for one writer and many readers, no fences, any trivially copyable struct | Not started |
| 36 | [Latest value for one reader, without retries (triple buffering)](problems/concurrency/36_triple_buffer/README.md) | TripleBuffer<T> with one atomic exchange per side, plain payload of any type | Not started |
| 37 | [Replace an object while others read it (RCU, grace period)](problems/concurrency/37_rcu_snapshot/README.md) | RcuCell<T>: atomic pointer swap, reader slots with epochs, delete after the grace period | Not started |
| 38 | [Every reader sees every message (SPMC broadcast ring)](problems/concurrency/38_broadcast_ring/README.md) | BroadcastRing<T>: per-slot sequence numbers, private cursors, readers that get lapped | Not started |
| 39 | [Many producers, many consumers, no locks (bounded MPMC queue)](problems/concurrency/39_mpmc_queue/README.md) | MpmcQueue<T>: CAS on the positions, a sequence number per slot (Vyukov) | Not started |
| 40 | [A free list with a 16-byte head (double-width CAS)](problems/concurrency/40_double_width_cas/README.md) | DwcasStack<Node>: pointer and 64-bit tag changed together with cmpxchg16b | Not started |

### Data structures and algorithms (`data_structures/`)

Classic structures with performance constraints.

| # | Problem | Topic | Status |
|---|---|---|---|
| 01 | [LRU cache](problems/data_structures/01_lru_cache/README.md) | O(1) hash map + list | Not started |
| 29 | [Hash table](problems/data_structures/29_hash_table/README.md) | Open addressing, linear probing, tombstones, resize and same-size rehash (C11) | Not started |

### Library internals (`lib_internals/`)

Standard library functions written from scratch: allocators and the mem* family.

| # | Problem | Topic | Status |
|---|---|---|---|
| 13 | [malloc](problems/lib_internals/13_malloc/README.md) | Boundary tags, explicit free list, first fit, splitting, coalescing, realloc, aligned_alloc, heap checker, my_malloc over a static 1 MiB arena (C11) | Not started |
| 14 | [Allocators](problems/lib_internals/14_allocators/README.md) | aligned_malloc, fixed-size pool, bump arena, lock-free Treiber pool with ABA tag (C11) | Not started |
| 25 | [memcpy](problems/lib_internals/25_memcpy/README.md) | memcpy, memmove and memset with word-at-a-time copying, overlap and alignment (C11) | Not started |
| 30 | [Aligned allocation on top of malloc](problems/lib_internals/30_aligned_malloc/README.md) | aligned_malloc and aligned_free over malloc, alignments from 1 B to 2 MiB, size overflow, uintptr_t round-up, arrays of alignas(64) structs | Not started |
| 31 | [Slab allocator](problems/lib_internals/31_slab_allocator/README.md) | Fixed-size slots from slabs that grow on demand, typed create and destroy, rejection of invalid frees | Not started |

## perf lab

[`perf-lab/`](perf-lab/README.md) is a separate set of 29 microbenchmarks. The first seven teach Linux `perf`: cache and TLB behavior, pointer chasing, branch prediction, matrix traversal order, profiling with `perf record`/`report`/`annotate` and flame graphs, false sharing, and top-down analysis. Each exercise says what to predict, gives the exact `perf` commands, and explains the output. The other 22 are pairs of naive and production low-latency code (CAS vs. `fetch_add`, order book layout, hot-path logging, page faults, ...), and `./compare.py 08` prints the counters of both side by side. It builds with its own `Makefile` (`cd perf-lab && make`), and CMake and CI do not touch it.

## CI

`.github/workflows/ci.yml` builds the `debug` preset and runs `ctest` on every push (one job on `ubuntu-latest`). It stays red until every problem is solved.
