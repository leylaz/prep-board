# 15 Order book: std::map vs. sorted vector

The bid side of an order book: add or remove quantity at a price, then read the best bid. Updates cluster near the top of the book, as they do in reality.

- **Slow:** `std::map` order book
- **Fast:** Sorted vector, best price at the back

```
./compare.py 15                 # run from perf-lab/
bin/order_book slow             # one variant by hand
```

Read the `slow` variant in `order_book.cpp`, predict what `perf` will show, then run it.

<details>
<summary>Open after you have made your diagnosis</summary>

Measured on the i7-8565U under WSL2: 35.0 / 15.8 ns per op, a speedup of 2.2x.

- **Signature:** 142 instructions and 1.76 branch misses per update against 80 and 1.27. Hardly any cache misses in either, because this small book fits in the L1D and L2.
- **Why:** the tree walks about 10 levels with an unpredictable comparison at each, and allocates and frees nodes. In the vector most updates touch the last few elements.
- **Fix:** contiguous storage with the best price at the back, searched linearly from the back. David Gross's CppCon 2024 talk "When Nanoseconds Matter" goes through this design.
- **Trade-off:** an insert deep in the book moves many elements. It pays off because real updates cluster at the top. The map also looks better here than in production, where other data competes for the cache.
- **Asked:** why not binary search? It mispredicts about half its comparisons, and for a hit within the first few elements a linear scan does less.

</details>
