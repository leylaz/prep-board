# 30 Lock-free ring vs. mutex queue, and one index line vs. two

One producer sends the integers 0 to ops - 1 to one consumer, which returns their sum. The containers are your own solutions of problem [21](../../problems/concurrency/21_spsc_ring/README.md) (`SpscRing`) and problem [32](../../problems/concurrency/32_queue_thread_pool/README.md) (`BoundedQueue`), included by path and not copied. Solve both first: with the stubs it builds, but `check` is skipped and the variants do not run.

## What it runs

`bin/ring_vs_queue VARIANT` starts two threads, pinned to CPU 0 (producer) and CPU 2 (consumer). One op is one item. All variants move `uint64_t` items through 1024 slots.

| VARIANT | Container | Index members | When full or empty |
|---|---|---|---|
| `queue` | `BoundedQueue<uint64_t>`, one mutex and two condition variables | Plain integers, protected by the mutex | Sleeps on a condition variable |
| `ring-shared` | `SpscRing<uint64_t, 1024, 8>` | Both indices and both cached copies in one 64 B line, with no slots in it | Retries in a spin loop |
| `ring-padded` | `SpscRing<uint64_t, 1024>`, as written for problem 21 | Producer's pair and consumer's pair on separate lines, 128 B apart | Retries in a spin loop |

The two ring variants run the same templated transfer function. Only the `alignas` on the index members differs. The program checks both layouts at startup and exits with an error if they are wrong.

## Depends on

Counting (`check.sh`: "cycles and instructions", "HITM and memory-ordering clears").

## Predict first

Givens: the [machine table](../README.md#this-machine-wsl2-on-an-i7-8565u-whiskey-lake-skylake-core), and the source of the two containers.

1. ns per item for `queue`, `ring-shared` and `ring-padded`.
2. `mem_load_l3_hit_retired.xsnp_hitm` per item for `ring-shared` and for `ring-padded`.
3. `mem_inst_retired.lock_loads` per item for `queue` and for the rings.
4. Time in the kernel for `queue`, in percent.

## Run

```
cd perf-lab
make
bin/ring_vs_queue check                          # all checksums must match
python3 compare.py 30 --runs 5 --seconds 1       # the three variants side by side

# One variant by hand. perf prints a percentage after a count if it was multiplexed.
E=cycles,instructions,branch-misses,mem_load_l3_hit_retired.xsnp_hitm,machine_clears.memory_ordering,mem_inst_retired.lock_loads
./roi.sh perf stat -e $E -- bin/ring_vs_queue ring-padded --seconds 1
```

`cycles` and `instructions` use fixed counters. The other four fill the 4 programmable counters this CPU has per thread with SMT on, so a fifth would be multiplexed.

## Reading the output

**perf sums every count over both threads.** `ops` is the number of items transferred, not pushes plus pops. A count per item is therefore the cost of one push plus one pop, including failed attempts.

1. **`ns per item`** is wall time divided by items. The two threads run at the same time, so it is not the sum of a push and a pop.
2. **`cycles` and `instructions` per item** cover both threads. Spinning adds to both.
3. **`mem_load_l3_hit_retired.xsnp_hitm` per item** counts retired loads whose data came from a line Modified in another core. It counts loads only. A store that takes a line from the other core is not in it.
4. **`machine_clears.memory_ordering` per item** counts pipeline flushes because another core took a line that a load had already read speculatively.
5. **`mem_inst_retired.lock_loads` per item** counts locked instructions such as `lock cmpxchg` and `xchg`.
6. **`branch-misses` per item** includes the exits from spin loops.
7. **`time in the kernel`** comes from `getrusage`, not from perf. It is the kernel's share of the CPU time of both threads. At `perf_event_paranoid` 2 the perf counts cover user space only, so this row is the only one that sees kernel work.

## Limits

- **This compares two designs, not only a lock against no lock.** The ring spins when it is full or empty and keeps two cores at 100%. The queue sleeps. A spinning queue with a lock, or a ring that blocks, would give other numbers.
- **WSL2 makes kernel wakeups more expensive than bare metal.** That counts against `queue` only.
- **It measures throughput with both sides running flat out.** It says nothing about the latency of one item, or about a queue that is mostly idle.
- **The host decides where vCPUs run**, so CPU 0 and CPU 2 are not guaranteed to stay on the same two physical cores.

## Measured results and why

<details>
<summary>Open after you have written your predictions</summary>

Measured on the i7-8565U under WSL2, GCC 15.2, glibc 2.43, with `compare.py 30 --runs 5 --seconds 1` (each column is the run with the median time):

| Per item | `queue` | `ring-shared` | `ring-padded` |
|---|---|---|---|
| ns | 127 | 15.6 | 8.74 |
| Speedup over `queue` | 1.0x | 8.1x | 14.5x |
| Cycles | 312 | 118 | 60.3 |
| Instructions | 242 | 36.8 | 32.5 |
| `branch-misses` | 0.25 | 0.21 | 0.17 |
| `xsnp_hitm` | 0.40 | 0.12 | 0.14 |
| `machine_clears.memory_ordering` | 0.12 | 0.49 | 0.12 |
| `lock_loads` | 4.87 | 0 | 0 |
| Time in the kernel | 34% | 0% | 0% |

**How noisy it is.** Seven more 1-second runs of each variant with `roi.sh` gave:

| ns per item | Lowest | Highest |
|---|---|---|
| `queue` | 139 | 164 |
| `ring-shared` | 14.8 | 19.1 |
| `ring-padded` | 4.06 | 11.3 |

The ranking never changed, but `ring-padded` moves by almost 3x, so do not quote its speedup as one number. The `queue` median in the first table is also below all seven later runs.

**The surprise: `xsnp_hitm` does not show the false sharing.** It is about the same for both rings (0.088 to 0.145 for `ring-shared` and 0.045 to 0.169 for `ring-padded` over the seven runs), although `ring-shared` is about 1.8x slower. Three more runs of each ring with other events show where the misses went:

| Per item | `ring-shared` | `ring-padded` |
|---|---|---|
| `mem_load_retired.fb_hit` | 1.43 to 1.49 | 0.20 to 0.46 |
| `l2_rqsts.rfo_miss` | 0.64 to 0.82 | 0.10 to 0.28 |
| `machine_clears.memory_ordering` (from the first four runs) | 0.45 to 0.53 | 0.04 to 0.16 |

1. **`ring-shared`:** every push writes `tail_` and every pop writes `head_`, and both are in one line. The two cores keep taking it from each other, mostly with stores (`rfo_miss`).
2. **Why HITM misses it:** a load that finds its line already on the way, for example because of this core's own earlier store, counts as `fb_hit` and not as HITM. That fits the high `fb_hit`, but these counters cannot prove which access started each fill.
3. **Memory-ordering clears are the clearest sign among the default events**, about 4x higher for `ring-shared`. The other core takes the line while this core has speculative loads from it in flight, and the pipeline is flushed.
4. **`ring-padded` still has HITM loads.** The slots themselves have to move from producer to consumer, and each side sometimes reloads the other side's index. Slow runs of `ring-padded` had more HITM loads and more clears than fast ones. A likely reason is how full the ring stays: when it is nearly empty, the consumer reloads `tail_` on almost every pop. This was not measured.
5. **Locked instructions:** x86 release stores and acquire loads are plain `mov`s, so the rings have none. For the queue, one push plus one pop without contention measures 4.00: a lock and an unlock on each side. The other 0.8 or so comes from contention.
6. **Kernel time in `queue`:** about a third of the CPU time (34% to 39%). `br_inst_retired.far_branch:u`, which counts kernel entries, is about 0.24 per item, so roughly one system call per 4 items. Without contention it is 0. But the threads block only 0.0006 to 0.0007 times per item, about once per 1,500 items. So most of these `futex` calls do not put a thread to sleep. Likely ones are a wait that returns at once because the lock changed, and a wake that finds nobody asleep.
7. **`queue` is slow for more than one reason:** 4.87 locked instructions, about 7x the instructions of a ring, the mutex and index lines moving between the cores, and the kernel time. This benchmark does not separate them.

To repeat the extra counts:

```
./roi.sh perf stat -e mem_load_l3_hit_retired.xsnp_hitm,mem_load_retired.l1_miss,mem_load_retired.fb_hit,l2_rqsts.rfo_miss -- bin/ring_vs_queue ring-shared --seconds 1
./roi.sh perf stat -e br_inst_retired.far_branch,mem_load_retired.l1_miss,l2_rqsts.rfo_miss -- bin/ring_vs_queue queue --seconds 1
```

</details>

## Interview question

<details>
<summary>Open after you have read the results</summary>

**Asked:** you suspect false sharing between the two indices of a ring. You count HITM loads before and after padding, and the count per item does not change. Do you drop the idea?

**Answer:** no.

- **HITM loads are only part of the traffic.** The event counts retired loads. Lines taken by stores show up as RFO misses, and loads that merge with a fill already in flight show up as `fb_hit`.
- **Some HITM is real communication.** The items have to move between the cores in both layouts, and padding does not remove that.
- **Check time per item and a second signal.** Here padding cut the time and the memory-ordering clears, with the same instructions in the loop. Changing only the layout is the strongest evidence.
- **On bare metal, use `perf c2c`.** It names the line and the offsets inside it.

</details>
