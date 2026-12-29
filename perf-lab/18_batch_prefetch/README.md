# 18 Batching with prefetch

A packet carries 16 order executions. Each one looks up an order in a table far larger than the L3 cache: index entry first, then the order itself.

- **Slow:** One lookup at a time
- **Fast:** Prefetch the whole batch

```
./compare.py 18                 # run from perf-lab/
bin/batch_prefetch slow         # one variant by hand
```

Read the `slow` variant in `batch_prefetch.cpp`, predict what `perf` will show, then run it.

<details>
<summary>Open after you have made your diagnosis</summary>

Measured on the i7-8565U under WSL2: 70.9 / 36.6 ns per op, a speedup of 1.9x.

- **Signature:** cycles stalled on an L3 miss drop from 103 to 14 per execution, and demand L3 misses go to nearly 0. The data still comes from DRAM, but the prefetches take the misses.
- **Why:** the branch on loaded data mispredicts half the time. Lookups fetched after a wrong guess are thrown away, so the misses barely overlap. The prefetch passes have no such branch, and up to 10 misses run in parallel.
- **Fix:** when you know several addresses ahead of time, start all the misses first and use the data afterwards.
- **Trade-off:** useless when the data is already cached, and harmful when prefetched lines are evicted before use. It needs a batch, so never wait for one to fill up.
- **Asked:** the second pass still loads `index[id]`. Why is that fine? The first pass has already started those misses.

</details>
