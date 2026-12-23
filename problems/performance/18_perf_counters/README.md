# 18 Reading perf counters with perf_event_open (C11, Linux only)

## Problem

Write a small C library in `perf_counters.c` that reads hardware counters around a region of code, then use it to compare two microbenchmarks.

1. `counters_open`: open cycles, instructions, L1D read misses and branch misses with `perf_event_open(2)` as **one group** (cycles is the leader). User space only, created disabled.
2. `counters_start`: reset and enable the group with one `ioctl` each (`PERF_IOC_FLAG_GROUP`).
3. `counters_stop`: disable the group and read all four values, plus `time_enabled` and `time_running`, with one `read()` (`PERF_FORMAT_GROUP`).
4. `counters_ipc` and `counters_mpki`.
5. Two microbenchmarks.
   - `chase_build` and `chase_run`: a pointer chase over a 64 MiB random linked list, one node per cache line, linked with Sattolo's algorithm. (Problem [08](../08_latency_bench/README.md) builds the same permutation.)
   - `stream_sum`: a sequential sum over a 64 MiB array.
6. `bench_main.c` (provided) prints IPC, L1D MPKI and branch MPKI for each.

```
cmake --preset release && cmake --build --preset release --target perf_counters_main
./build/release/problems/performance/18_perf_counters/perf_counters_main
```

## Why a group?

The PMU has a few programmable counters (often 4 to 8 per core, fewer with SMT on). If you open more events than fit, the kernel time-slices them (multiplexing) and scales the counts. Events in one group are scheduled together or not at all, so the ratio of two of them (IPC, MPKI) always comes from the same instructions. `time_running < time_enabled` tells you multiplexing happened.

## What the tests check

- IPC and MPKI arithmetic, including division by zero.
- The pointer-chase list is one cycle through every 64 B line, aligned, and `chase_run` follows it.
- `stream_sum` is correct.
- With counters available: the group opens, starts, stops and closes without errors, instructions are above 0, `counters_start` resets the counts, and the pointer chase has a lower IPC (and below 0.5) and a higher L1D MPKI than the streaming sum.

The counter tests **skip** (they do not fail) when `perf_event_open` returns `EACCES` or `EPERM`, which is what `perf_event_paranoid` causes. They also skip on `ENOENT`, `EOPNOTSUPP` and `ENODEV`, which is what you get with no PMU. A stub that returns `ENOSYS` fails.

## Getting access

| `perf_event_paranoid` | Unprivileged user-space counting of your own process |
|---|---|
| 4 (Debian and Ubuntu patch, default on recent Ubuntu) | Blocked |
| 3 (Debian and Ubuntu patch) | Blocked |
| 2 (upstream default) | Allowed, user space only (`exclude_kernel = 1`) |
| 1, 0, −1 | Allowed, and more (kernel profiling, CPU-wide events) |

```
cat /proc/sys/kernel/perf_event_paranoid
sudo sysctl kernel.perf_event_paranoid=2
```

**VMs and WSL2.** A guest only sees hardware counters if the hypervisor virtualizes the PMU. Recent WSL2 kernels on recent Windows builds do, so the tests run there at paranoid 2. Older hosts, many cloud VMs and nested setups expose no PMU, and the counter tests skip. For KVM, use `-cpu host`.

## Constraints

- No libpfm or PAPI. Raw `syscall(SYS_perf_event_open, ...)` only.
- `counters_open` must close what it opened when a later event fails.
- The two benchmarks must not be optimized away. `chase_run` returns the final node, and `stream_sum` returns the sum.

## Edge cases to ask about

- What does the generic `PERF_COUNT_HW_CACHE_L1D | READ | MISS` event map to on your CPU? Is it every L1D miss, or only demand loads? Does it count misses to lines already in flight (fill buffer hits)?
- Where do the extra instructions in a "measure nothing" region come from? (The `ioctl` return path, user-space only.)
- Should `exclude_kernel` stay on for the pointer chase? Page faults and TLB-miss handling (if the page walker traps on your machine) would be hidden.
- Turbo and frequency scaling: is `cycles` core cycles or reference cycles? Which one should IPC use?

## Follow-ups

1. Predict the pointer chase IPC: about 3 instructions per step (load, decrement, branch) at roughly 80–100 ns of DRAM latency per step on a 3–4 GHz core. Compare with what you measure.
2. Add dTLB load misses. A 64 MiB random chase with 4 KiB pages touches 16K pages, far more than the L2 TLB holds (a few thousand entries). Rerun with `madvise(MADV_HUGEPAGE)` and compare.
3. Add a third benchmark: the same chase, but with 8 independent chains interleaved. What happens to IPC, and what does that say about memory-level parallelism and the number of L1D fill buffers?
4. Use `rdpmc` from user space (`mmap` the leader fd and check `cap_user_rdpmc`) to read the counters without a syscall. When is that worth it?

## Run the unit tests

```
ctest --preset debug -L 18_perf_counters
```
