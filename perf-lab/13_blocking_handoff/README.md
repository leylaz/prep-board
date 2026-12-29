# 13 Blocking vs. busy polling

A market-data thread wakes a strategy thread and waits for its answer. One op is a round trip: two handoffs.

- **Slow:** Condition variable handoff
- **Fast:** Busy polling

```
./compare.py 13                 # run from perf-lab/
bin/blocking_handoff slow       # one variant by hand
```

Read the `slow` variant in `blocking_handoff.cpp`, predict what `perf` will show, then run it.

<details>
<summary>Open after you have made your diagnosis</summary>

Measured on the i7-8565U under WSL2: 117,276 / 77.2 ns per op, a speedup of 1519x.

- **Signature:** 2 voluntary context switches per round trip, 96% kernel time, and few user cycles compared to the elapsed time.
- **Why:** waking a sleeping thread takes a futex call, an inter-processor interrupt, a scheduler pass, and possibly leaving an idle state. Polling takes one line transfer. In this VM the gap is extreme. On bare metal a futex wake is typically a few microseconds, still well over an order of magnitude slower.
- **Fix:** the thread owns an isolated core and spins. Kernel-bypass networking does the same thing with the NIC's receive queue.
- **Trade-off:** one core per polling thread, always at 100%. With fewer cores than spinning threads it becomes much slower than blocking.
- **Asked:** how do you keep other work off that core? `isolcpus` and `nohz_full`, IRQ affinity, and pinning with `pthread_setaffinity_np`.

</details>
