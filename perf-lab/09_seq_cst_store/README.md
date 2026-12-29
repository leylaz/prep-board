# 09 seq_cst store vs. release store

A publisher writes a quote, then publishes its sequence number.

- **Slow:** seq_cst store
- **Fast:** release store

```
./compare.py 09                 # run from perf-lab/
bin/seq_cst_store slow          # one variant by hand
```

Read the `slow` variant in `seq_cst_store.cpp`, predict what `perf` will show, then run it.

<details>
<summary>Open after you have made your diagnosis</summary>

Measured on the i7-8565U under WSL2: 6.89 / 1.10 ns per op, a speedup of 6.3x.

- **Signature:** exactly 1 locked load per publish, 25 cycles instead of 4, with a single thread and no contention.
- **Why:** x86 lets a load pass an older store to a different address. A seq_cst store must forbid that, so GCC emits `xchg`, which drains the store buffer. A release store only has to stay behind earlier loads and stores, and x86 does that for every ordinary `mov`.
- **Fix:** `store(x, std::memory_order_release)` paired with an acquire load.
- **Trade-off:** release/acquire does not order your store before your own later load of another variable. Dekker-style "I set my flag, then check yours" really does need seq_cst.
- **Asked:** what does a seq_cst load cost on x86? Nothing extra. It is a plain `mov`. The cost is on the store side.

</details>
