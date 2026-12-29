# 08 Compare-exchange vs. fetch_add vs. sharding

Four threads bump one global counter (sequence numbers, message totals).

- **Slow:** CAS loop
- **Fast:** `fetch_add`, then one counter per thread

```
./compare.py 08                 # run from perf-lab/
bin/cas_vs_fetch_add slow       # one variant by hand
```

Read the `slow` variant in `cas_vs_fetch_add.cpp`, predict what `perf` will show, then run it.

<details>
<summary>Open after you have made your diagnosis</summary>

Measured on the i7-8565U under WSL2: 91.4 / 31.8 / 0.53 ns per op, a speedup of 2.9x / 171x.

- **Signature:** 2.06 locked instructions per increment in the CAS loop, against about 1. So half of the CAS attempts failed. The 0.70 branch misses are the retry loop.
- **Why:** between the load and the CAS another core can change the value, and the attempt is wasted. `lock add` takes the line once and always succeeds.
- **Fix:** use the atomic instruction that does the operation directly. Better, do not share at all: `best` is 60x faster than `fast`, because an uncontended relaxed store never leaves the core.
- **Trade-off:** reading a sharded counter means summing all shards, and the sum is not a snapshot of one instant. Sharding cannot hand out unique sequence numbers.
- **Asked:** when do you need CAS? When the new value depends on the old one in a way no single instruction offers (a maximum, a list head, a state machine).

</details>
