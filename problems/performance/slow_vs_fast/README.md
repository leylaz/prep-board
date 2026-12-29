# Slow vs. fast: 25 low-latency problems and their fixes

Finished code to profile, nothing to implement. Every example is one binary with a naive variant (`slow`) and the fix used in production low-latency code (`fast`, sometimes also `best`). All variants of an example do the same work and return the same checksum, so the only difference is how the hardware (or the kernel) likes it.

The goal is to see a `perf` profile, name the problem, and know the fix.

## Quick start

```
cd problems/performance/slow_vs_fast
make                     # builds bin/01_false_sharing, ...
make check               # every variant must return the same checksum
./compare.py 01          # slow and fast side by side, with perf counters
./compare.py 08 16 17    # several
./compare.py all         # all 25, about two minutes
```

`./compare.py 16` prints this:

```
16_unpredictable_branch
                                 slow        fast
  ns per trade                   4.61        0.96
  speedup                        1.0x        4.8x
  cycles per trade               15.8        3.64
  instructions per trade         12.0        12.0
  IPC                            0.76        3.29
  branch-misses per trade        0.50      0.0000
  branches per trade             2.00        1.00
  time in the kernel               0%          0%
```

Same instruction count, 4.8x the time, and one mispredict every second trade. That is the whole diagnosis.

## How to practise

1. Read only the first comment line of `NN_name.cpp` and the `slow` variant. Say what is wrong with it and what you expect `perf` to show.
2. Run `./compare.py NN` and check your prediction.
3. Find the hot instruction yourself (next section).
4. Open the explanation below, then answer its interview question out loud.
5. A week later, start from the [symptom table](#from-symptom-to-cause) and cover the right-hand columns.

## Running perf by hand

`roi.sh` from [`perf-lab`](../../../perf-lab/README.md) keeps the setup phase out of the counts. It works here too.

```
R=../../../perf-lab/roi.sh

# Count
$R perf stat -e cycles,instructions,branch-misses -- bin/16_unpredictable_branch slow

# Sample, then see which function and which instruction
$R perf record -e cycles:u -- bin/16_unpredictable_branch slow
perf report --stdio
perf annotate --stdio 'branchy(unsigned long)'     # the full symbol name from perf report

# Who calls the expensive function (for 21, 22, 24, 25)
$R perf record --user-callchains --call-graph dwarf -e cycles:u -- bin/21_message_parsing slow --seconds 0.3
perf report --stdio --no-children
```

Other events for one example: `./compare.py 08 --events l2_rqsts.miss,mem_load_retired.l2_miss`. Keep it to about 4 events beyond cycles and instructions, or the counters are multiplexed. The event names are for Skylake-family cores. On another CPU the ones that do not exist print `n/a`.

## From symptom to cause

| What perf shows | Usual cause | Examples |
|---|---|---|
| Low IPC, high `xsnp_hitm`, gets worse with more threads | A cache line written by several cores (true or false sharing) | 01, 02, 06 |
| `machine_clears.memory_ordering` above 0 | A line another core writes is being read speculatively | 01, 04 |
| Low IPC, `lock_loads` near 1 per op, one thread | An unneeded seq_cst store, or an uncontended lock | 03 |
| High kernel time and context switches | Blocking on a mutex or a condition variable | 05, 07 |
| High kernel time and page faults | Memory touched for the first time on the hot path | 14 |
| High kernel time, neither of those | System calls | 23 |
| Low IPC, L1D or L3 misses near 1 per op | Data layout, or pointer chasing | 08, 11, 12 |
| Low IPC, one page walk per op | Working set larger than the TLB reach | 13 |
| `branch-misses` near 0.5 per op | A branch on random data | 16 |
| `branch-misses` near 1 per op, time around an indirect `call` | Virtual calls with mixed types | 17 |
| Hundreds of instructions per op, IPC fine | Too much work: allocation, formatting, copies | 10, 21, 22, 24, 25 |
| Low IPC, no misses of any kind | A latency-bound chain or a slow instruction | 15, 18, 19, 20 |

The last two rows matter most in an interview. A high IPC does not mean fast code, and a low IPC does not have to be a cache miss.

## Results

One run on an i7-8565U (4 cores, Skylake family) under WSL2, GCC 15.2 at `-O2`. Each number is the median of 3 short runs. Expect them to move by 10 to 20% on a laptop, and more for the multi-threaded ones.

| # | Slow | Fast | ns per op | Speedup |
|---|---|---|---|---|
| | **Threads** | | | |
| 01 | Counters of 4 threads in one line | One line per thread | 1.93 / 0.57 | 3.4x |
| 02 | CAS loop | `fetch_add`, then one counter per thread | 91.4 / 31.8 / 0.53 | 2.9x / 171x |
| 03 | seq_cst store | release store | 6.89 / 1.10 | 6.3x |
| 04 | SPSC ring that reads both indices | Cached copy of the other index | 18.4 / 12.4 | 1.5x |
| 05 | Formatting inside the lock | Outside the lock, then batched | 606 / 232 / 86.6 | 2.6x / 7.0x |
| 06 | `shared_ptr` by value | `const T&` | 55.7 / 0.48 | 115x |
| 07 | Condition variable handoff | Busy polling | 117,276 / 77.2 | 1519x |
| | **Memory** | | | |
| 08 | Array of structs | Struct of arrays | 5.36 / 0.46 | 11.6x |
| 09 | `std::map` order book | Sorted vector, best price at the back | 35.0 / 15.8 | 2.2x |
| 10 | `new` and `delete` | Preallocated pool | 19.6 / 4.11 | 4.8x |
| 11 | Map keyed by `std::string` | Integer key, then array by dense id | 49.4 / 11.4 / 1.12 | 4.3x / 44x |
| 12 | One lookup at a time | Prefetch the whole batch | 70.9 / 36.6 | 1.9x |
| 13 | 4 KiB pages | 2 MiB pages | 143 / 114 | 1.3x |
| 14 | First touch on the hot path | Prefaulted arena | 1,672 / 12.5 | 134x |
| 15 | Two narrow stores, one wide load | Combine in a register | 5.89 / 2.13 | 2.8x |
| | **Core** | | | |
| 16 | Branch on random data | Index by the condition | 4.61 / 0.96 | 4.8x |
| 17 | Mixed virtual calls | One vector per type, inlined | 7.70 / 0.54 | 14x |
| 18 | `%` by a run-time value | Power-of-two mask | 8.63 / 1.38 | 6.3x |
| 19 | One accumulator | Eight accumulators | 1.05 / 0.34 | 3.1x |
| 20 | Denormals | Flush to zero | 18.8 / 0.23 | 80x |
| | **Software overhead** | | | |
| 21 | Streams and strings | Parse in place | 701 / 57.7 | 12x |
| 22 | `fprintf` on the hot path | Binary records, background thread | 506 / 4.76 | 106x |
| 23 | One system call per message | One per 64 messages | 620 / 8.93 | 69x |
| 24 | Exception for a rejected order | Error code | 166 / 1.82 | 91x |
| 25 | `for (auto o : orders)` | `for (const auto& o : orders)` | 12.4 / 0.38 | 32x |

How to read these numbers:

1. **ns per op is wall time divided by the total ops of all threads. Cycles are summed over all threads.** In a 4-thread example, cycles per op can stay flat while ns per op falls.
2. **The kernel examples (05, 07, 14, 23) look worse here than on a tuned server.** WSL2 is a virtual machine and this CPU runs with Meltdown, MDS and Spectre mitigations. The gap on bare metal is smaller, but the ranking is the same.
3. **These are averages of throughput loops.** A trading system is judged on tail latency (p99, p99.9). Several fixes here (10, 14, 22, 07) matter even more for the tail than for the mean, because the slow variant is sometimes much slower than its average.
4. **At `perf_event_paranoid` 2, perf counts user space only.** In 07, 14 and 23 the cycles do not explain the time. The "time in the kernel" row does.

## Explanations

### Threads

<details><summary><b>01 False sharing</b></summary>

- **Signature:** the instruction count is the same but cycles are 3.7x higher, with 0.12 memory-ordering machine clears per increment and none in the fast variant.
- **Why:** coherence works on whole 64-byte lines. Four independent counters in one line behave like one contended variable. Each core needs the line in Modified state, which invalidates it everywhere else. When the line is taken away while a speculative load has already read it, the core flushes the pipeline (a machine clear).
- **Fix:** `alignas(64)` per writer. Many Intel codebases use 128, because the L2 spatial prefetcher fetches lines in pairs.
- **Trade-off:** 8x the memory. Pad only what different threads write.
- **Asked:** how do you find it in a large program? `perf c2c` on bare metal lists the line, the offsets and the code addresses. It does not work in WSL2.
</details>

<details><summary><b>02 Compare-exchange vs. fetch_add vs. sharding</b></summary>

- **Signature:** 2.06 locked instructions per increment in the CAS loop, against about 1. So half of the CAS attempts failed. The 0.70 branch misses are the retry loop.
- **Why:** between the load and the CAS another core can change the value, and the attempt is wasted. `lock add` takes the line once and always succeeds.
- **Fix:** use the atomic instruction that does the operation directly. Better, do not share at all: `best` is 60x faster than `fast`, because an uncontended relaxed store never leaves the core.
- **Trade-off:** reading a sharded counter means summing all shards, and the sum is not a snapshot of one instant. Sharding cannot hand out unique sequence numbers.
- **Asked:** when do you need CAS? When the new value depends on the old one in a way no single instruction offers (a maximum, a list head, a state machine).
</details>

<details><summary><b>03 seq_cst store vs. release store</b></summary>

- **Signature:** exactly 1 locked load per publish, 25 cycles instead of 4, with a single thread and no contention.
- **Why:** x86 lets a load pass an older store to a different address. A seq_cst store must forbid that, so GCC emits `xchg`, which drains the store buffer. A release store only has to stay behind earlier loads and stores, and x86 does that for every ordinary `mov`.
- **Fix:** `store(x, std::memory_order_release)` paired with an acquire load.
- **Trade-off:** release/acquire does not order your store before your own later load of another variable. Dekker-style "I set my flag, then check yours" really does need seq_cst.
- **Asked:** what does a seq_cst load cost on x86? Nothing extra. It is a plain `mov`. The cost is on the store side.
</details>

<details><summary><b>04 SPSC ring with cached indices</b></summary>

- **Signature:** the fast ring has a third of the HITM loads (0.12 against 0.38 per item) and a third of the machine clears.
- **Why:** the naive `push` reads `head`, which the consumer has just written, so almost every call can miss on a line owned by the other core. The producer does not need the exact value. It needs to know there is room.
- **Fix:** keep the last value you saw and reload only when the ring looks full or empty. A stale index is always on the safe side.
- **Trade-off:** none in correctness. The gain depends on how far apart the two sides run. When the ring is nearly empty all the time, the consumer reloads on almost every pop.
- **Asked:** why are `tail` and `head_cache` allowed to share a line? Both are written by the producer only.
</details>

<details><summary><b>05 Work inside the lock</b></summary>

- **Signature:** 71% of the time in the kernel and context switches, although the program makes no system call of its own. That is `futex`.
- **Why:** the critical section is as long as the formatting, so four threads run one at a time and the waiters go to sleep.
- **Fix:** prepare everything private first, and lock only for the shared update. Then batch, so the lock is taken 64 times less often.
- **Trade-off:** batching delays when others see the data, and a crash loses up to a batch.
- **Asked:** what does an uncontended mutex cost? Two locked instructions, about 20 ns or less, and no system call. The contention is what hurts.
</details>

<details><summary><b>06 shared_ptr by value</b></summary>

- **Signature:** about 2 locked instructions and more than 1 HITM per call, in code that only reads.
- **Why:** copying a `shared_ptr` increments the reference count and destroying the copy decrements it. The count is one shared, written variable for all threads.
- **Fix:** pass `const T&` or a raw pointer when the callee does not keep the object. Pass `shared_ptr` only to transfer or share ownership.
- **Trade-off:** the caller has to guarantee the lifetime.
- **Asked:** is `shared_ptr` thread-safe? The count is. The pointed-to object is not, and neither is one `shared_ptr` variable that several threads read and write.
</details>

<details><summary><b>07 Blocking vs. busy polling</b></summary>

- **Signature:** 2 voluntary context switches per round trip, 96% kernel time, and few user cycles compared to the elapsed time.
- **Why:** waking a sleeping thread takes a futex call, an inter-processor interrupt, a scheduler pass, and possibly leaving an idle state. Polling takes one line transfer. In this VM the gap is extreme. On bare metal a futex wake is typically a few microseconds, still well over an order of magnitude slower.
- **Fix:** the thread owns an isolated core and spins. Kernel-bypass networking does the same thing with the NIC's receive queue.
- **Trade-off:** one core per polling thread, always at 100%. With fewer cores than spinning threads it becomes much slower than blocking.
- **Asked:** how do you keep other work off that core? `isolcpus` and `nohz_full`, IRQ affinity, and pinning with `pthread_setaffinity_np`.
</details>

### Memory

<details><summary><b>08 Array of structs vs. struct of arrays</b></summary>

- **Signature:** 1.02 lines brought into L1D per order against 0.03.
- **Why:** the scan uses 8 bytes per order and the struct is 64, so 7/8 of the memory bandwidth is wasted. In the SoA layout one line holds 16 prices.
- **Fix:** split the fields that hot loops scan from the rest.
- **Trade-off:** touching all fields of one random order now takes one miss per array. A middle way is hot/cold splitting: a small struct with the hot fields and an index to the cold ones.
- **Asked:** which layout for an order lookup by id? AoS. The access pattern decides, not a rule.
</details>

<details><summary><b>09 Order book: std::map vs. sorted vector</b></summary>

- **Signature:** 142 instructions and 1.76 branch misses per update against 80 and 1.27. Hardly any cache misses in either, because this small book fits in the L1D and L2.
- **Why:** the tree walks about 10 levels with an unpredictable comparison at each, and allocates and frees nodes. In the vector most updates touch the last few elements.
- **Fix:** contiguous storage with the best price at the back, searched linearly from the back. David Gross's CppCon 2024 talk "When Nanoseconds Matter" goes through this design.
- **Trade-off:** an insert deep in the book moves many elements. It pays off because real updates cluster at the top. The map also looks better here than in production, where other data competes for the cache.
- **Asked:** why not binary search? It mispredicts about half its comparisons, and for a hit within the first few elements a linear scan does less.
</details>

<details><summary><b>10 malloc vs. a pool</b></summary>

- **Signature:** 123 instructions and 0.31 branch misses per order against 28 and 0.
- **Why:** glibc keeps a small cache per size and thread. Random frees leave it, and then malloc searches bins, splits and merges chunks.
- **Fix:** reserve everything at startup and hand out slots from a free list. LIFO order returns the slot that is most likely still in L1D.
- **Trade-off:** a fixed capacity and one object size. You must decide what happens when it runs out.
- **Asked:** the mean is only 15 ns better, so why bother? The tail. malloc sometimes takes a lock, a `brk` or an `mmap` followed by page faults.
</details>

<details><summary><b>11 Symbol lookup</b></summary>

- **Signature:** 3 L1D misses per message for the string map, 2.5 for the integer map, 0.6 for the array.
- **Why:** `unordered_map` is an array of bucket pointers plus one heap node per element, so each find is at least two dependent loads. The string version also builds the key, hashes it byte by byte and compares it.
- **Fix:** resolve names once and use small dense integers afterwards. Exchanges help: Nasdaq's ITCH feed puts a numeric Stock Locate code in every message for this purpose.
- **Trade-off:** needs a dense id. When there is none, an open-addressing hash table is the usual answer (problem 29).
- **Asked:** why is the standard not free to make `unordered_map` flat? It guarantees that references to elements stay valid across a rehash.
</details>

<details><summary><b>12 Batching with prefetch</b></summary>

- **Signature:** cycles stalled on an L3 miss drop from 103 to 14 per execution, and demand L3 misses go to nearly 0. The data still comes from DRAM, but the prefetches take the misses.
- **Why:** the branch on loaded data mispredicts half the time. Lookups fetched after a wrong guess are thrown away, so the misses barely overlap. The prefetch passes have no such branch, and up to 10 misses run in parallel.
- **Fix:** when you know several addresses ahead of time, start all the misses first and use the data afterwards.
- **Trade-off:** useless when the data is already cached, and harmful when prefetched lines are evicted before use. It needs a batch, so never wait for one to fill up.
- **Asked:** the second pass still loads `index[id]`. Why is that fine? The first pass has already started those misses.
</details>

<details><summary><b>13 Huge pages</b></summary>

- **Signature:** 0.98 page walks per read, and 72 cycles of walking per read against 21.
- **Why:** the second-level TLB holds 1536 entries. With 4 KiB pages that covers 6 MiB, with 2 MiB pages 3 GiB.
- **Fix:** `madvise(MADV_HUGEPAGE)`, or `hugetlbfs` pages reserved at boot. Trading systems prefer the second, because transparent huge pages can stall a thread while the kernel compacts memory.
- **What this VM hides:** the walk count does not drop, only the walk time. The host backs guest memory with 4 KiB pages. On bare metal the walks go to about 0 and the speedup is larger.
- **Asked:** does it help a small program? No. Below about 6 MiB of touched memory there is nothing to gain.
</details>

<details><summary><b>14 Page faults</b></summary>

- **Signature:** exactly 1 page fault per page, and 6 instructions per page that take 1.7 microseconds.
- **Why:** `mmap` and large `malloc` calls only reserve addresses. The first write traps, and the kernel finds a page, zeroes it and maps it.
- **Fix:** `MAP_POPULATE` or write to every page at startup, then `mlockall(MCL_CURRENT | MCL_FUTURE)`, and reuse the memory.
- **Trade-off:** slower startup and memory that is held all day.
- **Asked:** does `vector::reserve` prevent this? No. It avoids the reallocation. The pages are still untouched.
</details>

<details><summary><b>15 Failed store forwarding</b></summary>

- **Signature:** exactly 1 `ld_blocks.store_forward` per key and 14 extra cycles, with no cache miss.
- **Why:** a load can take its data from the store buffer only if one older store covers all of its bytes. Here two 4-byte stores feed one 8-byte load, so the load waits until both have reached L1D.
- **Fix:** combine in a register, or load with the same widths you stored.
- **Where it hides:** unions and `memcpy` type punning, bit-fields, filling a struct field by field and then copying it with a vector load.
- **Asked:** does the opposite case work? Yes. An 8-byte store followed by a 4-byte load inside it forwards.
</details>

### Core

<details><summary><b>16 Unpredictable branch</b></summary>

- **Signature:** 0.50 mispredicts per trade with the same number of instructions.
- **Why:** each mispredict costs about 16 cycles or more to refill the pipeline. Half of the trades times that is the whole difference.
- **Fix:** turn the condition into data: an array index, a mask, or a `cmov`.
- **Trade-off:** branchless code always waits for its inputs. When the branch is predictable, the branch is faster, because prediction breaks the dependency.
- **Asked:** does `[[likely]]` fix this? No. It only changes the code layout. The hardware predictor decides at run time.
</details>

<details><summary><b>17 Virtual dispatch</b></summary>

- **Signature:** 0.68 mispredicts per call, all on the indirect call, and IPC 0.43.
- **Why:** with four types in random order the target cannot be predicted. The call also blocks inlining, which is why even well-predicted virtual calls cost something in a tight loop.
- **Fix:** group by type so each loop knows its type at compile time. When there is one strategy per binary, make it a template parameter (or CRTP), so there is no dispatch at all.
- **Trade-off:** more code to compile, and types fixed at build time.
- **Asked:** would `std::variant` and `std::visit` help here? It removes the pointer and allows inlining, but the branch on the type is just as random. Grouping is what removes the mispredicts.
</details>

<details><summary><b>18 Modulo</b></summary>

- **Signature:** the divider is active for 9 cycles per lookup, and the lookup takes 25 cycles instead of 4.
- **Why:** 64-bit `div` on a Skylake core is microcoded, with a latency of tens of cycles. Ice Lake and later are much faster, but still slower than an `and`.
- **Fix:** power-of-two sizes and `& (n - 1)`. This is why ring buffers and hash tables have those sizes.
- **Trade-off:** up to 2x the memory, and a mask uses only the low bits of the hash, so the hash must mix well.
- **Asked:** and `x % 1000` with a constant? The compiler turns it into a multiply and a shift. Only run-time divisors are slow.
</details>

<details><summary><b>19 Dependency chain</b></summary>

- **Signature:** 3.95 cycles per trade and IPC 1, with no misses at all. That is the 4-cycle latency of an FP add.
- **Why:** `s += x` needs the previous `s`. The core could start two adds per cycle, but there is only ever one ready.
- **Fix:** several independent accumulators, combined at the end. You need latency x throughput of them: 4 x 2 = 8.
- **Trade-off:** the rounding changes, because FP addition is not associative. That is why `-O2` and `-O3` leave the loop alone and only `-ffast-math` (or `-fassociative-math`) rewrites it.
- **Asked:** would integers have the problem? Much less. An integer add takes 1 cycle and is associative, so the compiler is free to vectorize it.
</details>

<details><summary><b>20 Denormals</b></summary>

- **Signature:** `fp_assist.any` above 0. It is 0.5 per update because GCC vectorized the loop, so one assist covers two values.
- **Why:** below 2.2e-308 a double loses its implicit leading 1, and the multiplier hands the case to microcode, about 140 cycles each time. A decaying average of zeros gets stuck there: the smallest denormal times 0.9 rounds back to itself.
- **Fix:** set FTZ and DAZ in MXCSR at the start of every thread that does FP math.
- **Trade-off:** results below 2.2e-308 become 0, which no trading signal will notice.
- **Asked:** how would you spot this in production? A strategy that gets slower when the market goes quiet.
</details>

### Software overhead

<details><summary><b>21 Message parsing</b></summary>

- **Signature:** 5,629 instructions per message at an IPC of 2.3. The core is busy, with the wrong work.
- **Why:** stream construction, locale checks, a string per field, tag and value, and `stod`.
- **Fix:** walk the bytes in place and keep prices as integers in ticks or cents.
- **Trade-off:** the fast parser trusts its input. Validate where the data enters the system. `std::from_chars` with `std::string_view` is a good middle way: checked, no allocation, no locale.
- **Asked:** why not store prices as `double`? 189.25 is exact but 0.1 is not, and equality of prices is what an order book is built on.
</details>

<details><summary><b>22 Logging on the hot path</b></summary>

- **Signature:** 3,570 instructions per fill, spread over `vfprintf` and its helpers.
- **Why:** converting numbers to text is expensive, and nobody needs the text at that moment.
- **Fix:** copy the raw bytes into a ring and let another thread do the I/O. NanoLog (Yang, Park and Ousterhout, USENIX ATC 2018) also moves the formatting offline.
- **Trade-off:** the last records are lost in a crash unless the ring is in shared memory. Decide what happens when the ring is full: wait or drop.
- **Asked:** what must you never do in such a logger? Store a pointer to data that may be gone when the background thread reads it.
</details>

<details><summary><b>23 One system call per message</b></summary>

- **Signature:** 46 user instructions per message but 620 ns, more than half of it in the kernel, for a device that does nothing.
- **Why:** the entry and exit, plus the speculation mitigations on every crossing, plus the caches and predictors the kernel leaves behind.
- **Fix:** batch (`writev`, `sendmmsg`), use `io_uring`, or bypass the kernel (DPDK, Solarflare's Onload and ef_vi).
- **Trade-off:** batching adds latency to the first message in the batch. For orders the answer is kernel bypass, for logs and market-data recording it is batching.
- **Asked:** is `clock_gettime` a system call? Normally not. The vDSO runs it in user space.
</details>

<details><summary><b>24 Exceptions for control flow</b></summary>

- **Signature:** 1,326 instructions per order, although only 1 in 10 throws. One throw costs about 1.6 microseconds.
- **Why:** a throw allocates the exception, then walks the stack twice (find a handler, then clean up) and looks up unwind tables for each frame.
- **Fix:** return an error code, `std::optional` or `std::expected` for outcomes you expect.
- **Trade-off:** the caller can forget to check. `[[nodiscard]]` helps.
- **Asked:** so should you compile with `-fno-exceptions`? Not for speed on the normal path. With table-based unwinding a `try` that does not throw executes no extra instructions.
</details>

<details><summary><b>25 Accidental copies</b></summary>

- **Signature:** `malloc`, `free` and `memcpy` in the profile of a loop that only reads. 137 instructions per order against 4.
- **Why:** `auto` drops the reference. The id has 20 characters, more than the 15 that fit inside a libstdc++ `std::string`, so each copy allocates.
- **Fix:** `const auto&`, and `const T&` or `std::string_view` for parameters.
- **Where else it hides:** by-value function parameters, lambdas that capture with `[=]`, a `vector` that grows without `reserve`, `std::function` with a large capture, and `const` members that block moves.
- **Asked:** when is by value right? For small trivially copyable types (up to about 16 bytes), and when the function keeps its own copy anyway (take by value, then `std::move`).
</details>

## Left out on purpose

These would give away problems in this repo that are for you to solve: spinlock variants and `pause` (23), rwlock vs. seqlock (27), open-addressing hash tables (29). Matrix loop order and blocking are in 26 and `perf-lab/04_matrix`.

## Adding an example

1. Create `NN_name.cpp` with the next free number. The Makefile and `compare.py` find it by name.
2. Line 1 is a comment that says what the program does. A line `// perf: event, event` lists up to 3 events that show the problem.
3. Pass the variants to `lab::run` (see `lab.hpp`), slowest first.
4. Run `make check`, then make sure the event really moves. If it does not, the compiler has probably removed the problem.
