# 12 Barrier shoot-out at 32, 64 and 128 threads (C11 + pthreads)

## Problem

Implement four barriers behind one interface in `barriers.c`, then a timing harness, and compare them at 32, 64 and 128 threads.

1. `BARRIER_PTHREAD`: a thin wrapper around `pthread_barrier_t`. This is the baseline. glibc implements it with a mutex-free counter and a futex, so waiters sleep in the kernel instead of spinning.
2. `BARRIER_SENSE`: a centralized sense-reversing barrier. One shared counter, one shared sense flag, and a thread-local sense that flips every episode. The last arriver resets the counter and flips the shared sense.
3. `BARRIER_TREE`: a software combining tree (Yew, Tzeng and Lawrie 1987). Threads are grouped `fan_in` to a leaf node. Each node has its own counter, the last arriver at a node climbs to the parent, and the last arriver at the root flips a global sense (or walks back down the tree to wake each subtree).
4. `BARRIER_DISSEMINATION`: a dissemination barrier (Hensgen, Finkel and Manber 1988). In round r (r = 0 .. ceil(log2 N) − 1), thread i signals thread (i + 2^r) mod N and waits for thread (i − 2^r) mod N. There is no last arriver and no shared counter.
5. `barrier_bench_ns`: start N threads, line them up, time `episodes` back-to-back barrier episodes, and return ns per episode.

`bench_main.c` is a provided driver that prints a table for 32, 64 and 128 threads, with the tree at fan-in 2, 4 and 8. It is its own executable (`barrier_bench_main`) and not a CTest test.

```
cmake --preset release && cmake --build --preset release --target barrier_bench_main
./build/release/problems/concurrency/12_barrier_bench/barrier_bench_main          # 2000 episodes per point
./build/release/problems/concurrency/12_barrier_bench/barrier_bench_main 20000    # more episodes, less noise
```

## Requirements

- C11 `<stdatomic.h>` with explicit memory orders. Be ready to justify every `memory_order` you pick.
- Pad every per-thread flag and per-node counter to `BARRIER_CACHE_LINE` so two spinners never share a line.
- Reusable across episodes with no reinitialization. Thread counts need not be a power of two or a multiple of `fan_in`.
- **Must make progress when threads outnumber CPUs.** The tests run 128 threads, and an 8-CPU laptop (for example an i7-8565U, 4 cores and 8 threads) cannot run them all at once. A pure spin loop then burns whole scheduler quanta while the thread it waits for is descheduled. Spin a bounded number of iterations with a pause (`__builtin_ia32_pause()` on x86, `yield` or `isb` on Arm), then fall back to `sched_yield()`.
- The tests must pass under ThreadSanitizer: `cmake --preset tsan && cmake --build --preset tsan && ctest --preset tsan`.

## Designing the timing harness

These are the decisions an interviewer will ask you to defend.

1. **Line the threads up first.** Thread creation takes tens of microseconds each, so starting the clock in `main` before `pthread_create` measures thread startup. Have every thread finish its warm-up episodes, then cross one more barrier, and start the clock after that.
2. **Which clock reading?** Take the start time in one thread right after the start barrier, and the end time after the last thread leaves the final episode (join, then read the clock, or have every thread record its own exit time and take the max). Divide by the episode count.
3. **Warm-up** brings the barrier's lines into the right caches and states, faults in the stacks, and lets the frequency governor settle.
4. **Run several times and report the minimum or median.** Barrier timings have a long tail from interrupts and scheduler preemption.
5. **Pinning.** With `pthread_setaffinity_np` (a GNU extension, so it needs `_GNU_SOURCE`) you can pin thread i to CPU i mod ncpus. Compare pinned against unpinned. Pinning helps when threads fit on the CPUs and can hurt when they are oversubscribed.

## What to expect, and why

Count the coherence traffic per episode for N threads (the method is from Hennessy and Patterson, 6th ed., Section 5.5 and Appendix I, and Mellor-Crummey and Scott, "Algorithms for Scalable Synchronization on Shared-Memory Multiprocessors", ACM TOCS 1991).

| Barrier | Remote writes per episode | Critical path | Hot spot |
|---|---|---|---|
| Sense-reversing | N atomic RMWs on one line, then 1 write that invalidates N spinners | O(N) serialized RMWs | One counter line and one flag line |
| Combining tree, fan-in k | About N·k/(k−1) RMWs spread over about N/(k−1) lines | O(k·log_k N) | None, each node is touched by k threads |
| Dissemination | N·ceil(log2 N) flag writes, no RMWs | ceil(log2 N) rounds | None, each flag has one writer and one reader |
| pthread | Futex syscalls, a few microseconds each, plus a wake of N − 1 sleepers | Kernel wake-up | The futex word |

What that predicts on real hardware:

1. **When threads fit on the cores** (for example 32 threads on a 64-core AMD EPYC 9554 or Intel Xeon 8480+), the central barrier's serialized RMWs on one line dominate. Each one moves the line between cores, at roughly 20 ns inside one AMD CCD, 70–120 ns across CCDs or across a Sapphire Rapids mesh, and more across sockets. At 64 threads that is several microseconds per episode. The tree and dissemination barriers finish in a few hundred nanoseconds to a couple of microseconds. pthread is the slowest, because every episode puts waiters to sleep and the wake-ups cost microseconds.
2. **When threads outnumber CPUs** (32, 64 and 128 threads on an 8-CPU laptop, or 128 threads on a 64-core part with SMT off), every design gets slower by orders of magnitude, from microseconds to tens of microseconds or milliseconds per episode. The scheduler quantum and your yield policy set the cost now, not the cache. What matters is how many times a thread must be scheduled before the episode can finish.
   - The sense-reversing barrier needs each thread to run once to arrive, and a single store releases everyone. It tends to win here.
   - The tree adds a handful of dependent hand-offs up the tree, and a larger fan-in mostly adds yield rounds at each node.
   - Dissemination has ceil(log2 N) rounds, each waiting on one specific partner that may be descheduled, so it degrades the most.
   - pthread puts waiters to sleep in the kernel. That frees the CPU for threads that still have to arrive, but each episode pays futex sleeps and N − 1 wake-ups. On an idle machine it usually loses to a spin-then-yield barrier. It wins when other processes need the CPUs, or when waits are long enough that spinning wastes power.
   - One reference run on an i7-8565U (4 cores, 8 threads) under WSL2, with 2000 episodes, gave sense fastest, then the trees (the fan-in order changed between thread counts), then dissemination, with pthread slowest. pthread took about 0.7–2.7 ms per episode and sense about 30–110 µs. Expect your numbers to vary from run to run, and explain why.
3. **SMT siblings** share an L1D, so a spin on a line written by the sibling thread costs almost nothing, while the `pause` latency (about 140 cycles on Skylake-derived cores such as the i7-8565U, versus about 10 on Broadwell and earlier) sets how quickly a spinner notices the flag.
4. **Fan-in.** A larger k makes the tree shorter but puts more RMWs on each node line. On a mesh or ring interconnect, k = 4 is usually near the minimum. Measure 2, 4 and 8 and explain the curve.

Write down your machine (`lscpu`), thread counts and results, and explain each line with the coherence counts above.

## Edge cases to ask about

- One thread.
- A thread that leaves episode k and races into episode k+1 while others are still spinning on k's flag. What stops it from corrupting the count? (Sense reversal, or per-round parity flags in the dissemination barrier.)
- Where does the release/acquire pair sit in each design? Which loads can be relaxed?
- Thread counts that are not a power of two, in the dissemination barrier (the partner wraps mod N) and in the tree (leaves with fewer than k children).
- `pthread_barrier_wait` returns `PTHREAD_BARRIER_SERIAL_THREAD` to exactly one thread. Does that matter to callers?

## Follow-ups

1. Add the tournament barrier and the MCS tree barrier (4-ary arrival tree, binary wake-up tree, each thread spins only on its own flag). Which one has the fewest remote references on a machine without coherent caches?
2. Replace the yield fallback with a futex wait (`syscall(SYS_futex, ...)`, or C++20 `std::atomic::wait`). How does that change the oversubscribed numbers?
3. Lay out the tree so each node's children are on the same core complex (an AMD CCD or an Apple P/E cluster), so that only the root crosses the slow link.
4. How would you model each barrier's latency in a cycle-level simulator? Which parameters of the coherence protocol and the interconnect does the result depend on?

## Run the unit tests

```
ctest --preset debug -L 12_barrier_bench
ctest --preset tsan                       # 09_barrier and 12_barrier_bench under TSan
```
