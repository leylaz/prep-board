# 10 SPSC ring with cached indices

One producer, one consumer, lock-free ring. Both variants are correct and both keep head and tail on separate lines.

**Spoiler:** this shows follow-up 1 of problem [21](../../problems/concurrency/21_spsc_ring/README.md).

- **Slow:** SPSC ring that reads both indices
- **Fast:** Cached copy of the other index

```
./compare.py 10                 # run from perf-lab/
bin/spsc_cached_index slow      # one variant by hand
```

Read the `slow` variant in `spsc_cached_index.cpp`, predict what `perf` will show, then run it.

<details>
<summary>Open after you have made your diagnosis</summary>

Measured on the i7-8565U under WSL2: 18.4 / 12.4 ns per op, a speedup of 1.5x.

- **Signature:** the fast ring has a third of the HITM loads (0.12 against 0.38 per item) and a third of the machine clears.
- **Why:** the naive `push` reads `head`, which the consumer has just written, so almost every call can miss on a line owned by the other core. The producer does not need the exact value. It needs to know there is room.
- **Fix:** keep the last value you saw and reload only when the ring looks full or empty. A stale index is always on the safe side.
- **Trade-off:** none in correctness. The gain depends on how far apart the two sides run. When the ring is nearly empty all the time, the consumer reloads on almost every pop.
- **Asked:** why are `tail` and `head_cache` allowed to share a line? Both are written by the producer only.

</details>
