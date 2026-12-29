# 22 Modulo

Map a hash to a slot of a table whose size is a run-time value.

- **Slow:** `%` by a run-time value
- **Fast:** Power-of-two mask

```
./compare.py 22                 # run from perf-lab/
bin/modulo_vs_mask slow         # one variant by hand
```

Read the `slow` variant in `modulo_vs_mask.cpp`, predict what `perf` will show, then run it.

<details>
<summary>Open after you have made your diagnosis</summary>

Measured on the i7-8565U under WSL2: 8.63 / 1.38 ns per op, a speedup of 6.3x.

- **Signature:** the divider is active for 9 cycles per lookup, and the lookup takes 25 cycles instead of 4.
- **Why:** 64-bit `div` on a Skylake core is microcoded, with a latency of tens of cycles. Ice Lake and later are much faster, but still slower than an `and`.
- **Fix:** power-of-two sizes and `& (n - 1)`. This is why ring buffers and hash tables have those sizes.
- **Trade-off:** up to 2x the memory, and a mask uses only the low bits of the hash, so the hash must mix well.
- **Asked:** and `x % 1000` with a constant? The compiler turns it into a multiply and a shift. Only run-time divisors are slow.

</details>
