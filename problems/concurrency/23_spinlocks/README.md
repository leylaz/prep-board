# 23 Spinlock shoot-out (C11 + pthreads)

## Problem

Implement four spinlocks behind one interface in `locks.c`, plus the throughput harness, and compare them with `pthread_mutex_t` from 1 to 32 threads.

1. `LOCK_TAS`: `atomic_exchange(true)` in a loop.
2. `LOCK_TTAS_BACKOFF`: spin on a plain load until the lock looks free, then try the exchange. On failure, back off for a delay that doubles up to a cap (Anderson, "The Performance of Spin Lock Alternatives for Shared-Memory Multiprocessors", IEEE TPDS 1990).
3. `LOCK_TICKET`: `fetch_add` on `next_ticket`, then wait until `now_serving` equals your ticket. FIFO.
4. `LOCK_MCS`: each waiter appends its own node to a queue with one `exchange` on the tail and spins on a flag in its own node. The releaser hands the lock to its successor directly (Mellor-Crummey and Scott, ACM TOCS 1991). The caller passes the node in, as `lock_node`.
5. `LOCK_PTHREAD`: the baseline. glibc's mutex spins briefly in user space, then sleeps on a futex.
6. `lock_bench_ops_per_us`: line the threads up, then time `ops_per_thread` acquire, increment, release iterations per thread.
7. `cpu_relax` in `cpu_relax.h`, and `lock_set_pause` to switch it off for a measurement. See [Pause and backoff](#pause-and-backoff).

`23_spinlocks` and `21_spsc_ring` both have a TTAS lock. Here the point is to compare locks against each other.

```
cmake --preset release && cmake --build --preset release --target locks_bench_main
./build/release/problems/concurrency/23_spinlocks/locks_bench_main                # 400000 acquisitions per point
./build/release/problems/concurrency/23_spinlocks/locks_bench_main 400000 20      # 20 shared increments inside each critical section
```

## Requirements

- Explicit memory orders, and be ready to justify each one: acquire on the operation that takes the lock, release on the one that hands it over.
- Pad each lock word and each MCS node to `LOCK_CACHE_LINE`.
- **Must make progress when threads outnumber CPUs.** Spin a bounded number of times with `pause`, then `sched_yield()`.
- The tests run under ThreadSanitizer: `cmake --preset tsan && cmake --build --preset tsan && ctest --preset tsan -L 23_spinlocks`.

## Coherence cost per handoff

Count what moves between caches each time the lock changes hands, with N waiters (Hennessy and Patterson, 6th ed., Section 5.5, and Mellor-Crummey and Scott):

| Lock | Traffic per handoff | Fair? |
|---|---|---|
| TAS | Every waiter keeps doing exchanges, so the line moves on every attempt by anyone | No |
| TTAS + backoff | One invalidation, then up to N waiters re-read the line and race their exchanges. Backoff spreads them out | No |
| Ticket | One store to `now_serving` invalidates all N spinners, which all re-read it. Only one proceeds | FIFO |
| MCS | One store into the successor's own node. Nobody else is disturbed | FIFO |

On a machine where every thread has its own core, that predicts MCS ≥ ticket > TTAS > TAS as N grows.

## What one run measured, and why it doesn't match the table

One run on an i7-8565U (4 cores, 8 threads) under WSL2, with the reference solution (spin 128 times, then yield), at 1 shared increment per critical section, in acquisitions per µs:

| Lock | T=1 | T=2 | T=4 | T=8 | T=16 | T=32 |
|---|---|---|---|---|---|---|
| tas | 114 | 21 | 18 | 12 | 10 | 10 |
| ttas_backoff | 118 | 67 | 53 | 24 | 18 | 18 |
| ticket | 72 | 22 | 1.8 | 0.95 | 0.08 | 0.02 |
| mcs | 50 | 5.6 | 4.0 | 0.05 | 0.05 | 0.03 |
| pthread | 33 | 11 | 9.2 | 5.7 | 5.4 | 6.2 |

1. **One thread** measures the uncontended path: a single `lock xchg` for TAS and TTAS, against an extra RMW (ticket) or a node exchange plus a CAS on release (MCS).
2. **The FIFO locks collapse.** Ticket and MCS fall by 10 to 1000 times. A FIFO lock must hand the lock to one specific waiter. If that waiter's thread is not running, because it yielded, was preempted, or its vCPU was descheduled by the hypervisor, nobody can take the lock until it runs again. This is the lock-waiter preemption problem, and it dominates once threads outnumber CPUs (T=16 and T=32 here) or a VM's vCPUs share physical cores. Unfair locks (TAS, TTAS) let whichever thread is running take the lock, so they degrade gently.
3. **TTAS with backoff** wins every column here. The backoff keeps waiters off the line while the holder works.
4. **pthread** has the slowest uncontended path of the five, but it is stable. Sleeping waiters free their CPU for the holder.

Run it yourself, explain each row, then repeat with `cs_work` = 20, and with thread counts at or below your core count. The ordering on a 64-core server with one thread per core is closer to the table above.

## Pause and backoff

Write `cpu_relax()` in `cpu_relax.h`: `pause` on x86-64, and the equivalent on AArch64. Use it in every spin and backoff loop. The lock to measure is the `LOCK_TTAS_BACKOFF` you already have, with its capped exponential backoff.

`lock_set_pause(0)` turns the instruction off and leaves everything else alone, so the two runs differ in one thing:

```
cmake --preset release && cmake --build --preset release --target pause_bench_main
./build/release/problems/concurrency/23_spinlocks/pause_bench_main            # 400000 acquisitions per point
./build/release/problems/concurrency/23_spinlocks/pause_bench_main 400000 20  # longer critical sections
```

Write down what you expect before you run it, then fill in your numbers (acquisitions per µs):

| Threads | No pause | Pause | Why |
|---|---|---|---|
| 1 | | | |
| 2 | | | |
| 4 | | | |
| 8 | | | |
| 16 | | | |

Questions:

1. What does `pause` do for the pipeline when the spin loop exits?
2. What does it do for the SMT sibling? Which shared resources does a spin loop without `pause` take?
3. What does it do for power?
4. With `pause` off, the backoff loop runs the same number of iterations. Is it still the same backoff? How would you make the comparison fair?
5. Pin two threads to one core, then to two cores (`taskset -c`, and `lscpu -e` for the numbering). Where does `pause` matter more, and why?
6. Why does the backoff need a cap? What decides a good value for it?
7. Which AArch64 instruction did you pick, and what does it do on a core without SMT?

## Edge cases to ask about

- What exactly goes wrong in TAS if `lock` uses `memory_order_relaxed`? And in `unlock`?
- The ticket counter wraps at 2^32. Is that a problem?
- MCS release when `next` is still NULL: the CAS on the tail fails because a new waiter has swapped itself in but hasn't linked into your node yet. You must wait for the link.
- When should a spinlock give up and sleep? Linux's `qspinlock` is an MCS variant packed into 32 bits, and its mutexes spin only while the owner is running on another CPU.

## Follow-ups

1. Why is pause latency (about 140 cycles on Skylake-derived cores, about 10 on Broadwell and earlier) part of the backoff design?
2. Paravirtual spinlocks: how does a hypervisor-aware lock avoid the FIFO collapse above?
3. How would a NUMA-aware lock (cohort locks, Dice, Marathe and Shavit, PPoPP 2012) keep the lock on one socket for several handoffs?

## Run the unit tests

```
ctest --preset debug -L 23_spinlocks
```
