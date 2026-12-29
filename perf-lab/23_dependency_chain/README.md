# 23 Dependency chain

Sum of price x size over 2048 trades that fit in L1D (a VWAP numerator).

- **Slow:** One accumulator
- **Fast:** Eight accumulators

```
./compare.py 23                 # run from perf-lab/
bin/dependency_chain slow       # one variant by hand
```

Read the `slow` variant in `dependency_chain.cpp`, predict what `perf` will show, then run it.

<details>
<summary>Open after you have made your diagnosis</summary>

Measured on the i7-8565U under WSL2: 1.05 / 0.34 ns per op, a speedup of 3.1x.

- **Signature:** 3.95 cycles per trade and IPC 1, with no misses at all. That is the 4-cycle latency of an FP add.
- **Why:** `s += x` needs the previous `s`. The core could start two adds per cycle, but there is only ever one ready.
- **Fix:** several independent accumulators, combined at the end. You need latency x throughput of them: 4 x 2 = 8.
- **Trade-off:** the rounding changes, because FP addition is not associative. That is why `-O2` and `-O3` leave the loop alone and only `-ffast-math` (or `-fassociative-math`) rewrites it.
- **Asked:** would integers have the problem? Much less. An integer add takes 1 cycle and is associative, so the compiler is free to vectorize it.

</details>
