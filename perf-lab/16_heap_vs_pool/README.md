# 16 malloc vs. a pool

Create and destroy orders with a few thousand in flight, in random order.

- **Slow:** `new` and `delete`
- **Fast:** Preallocated pool

```
./compare.py 16                 # run from perf-lab/
bin/heap_vs_pool slow           # one variant by hand
```

Read the `slow` variant in `heap_vs_pool.cpp`, predict what `perf` will show, then run it.

<details>
<summary>Open after you have made your diagnosis</summary>

Measured on the i7-8565U under WSL2: 19.6 / 4.11 ns per op, a speedup of 4.8x.

- **Signature:** 123 instructions and 1.7 L1D misses per order against 28 and 0.5.
- **Why:** glibc keeps a small cache per size and thread. Random frees leave it, and then malloc searches bins, splits and merges chunks.
- **Fix:** reserve everything at startup and hand out slots from a free list. LIFO order returns the slot that is most likely still in L1D.
- **Trade-off:** a fixed capacity and one object size. You must decide what happens when it runs out.
- **Asked:** the mean is only 15 ns better, so why bother? The tail. malloc sometimes takes a lock, a `brk` or an `mmap` followed by page faults.

</details>
