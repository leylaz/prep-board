# 20 Failed store forwarding

Build a 64-bit key from two 32-bit halves and use it right away.

- **Slow:** Two narrow stores, one wide load
- **Fast:** Combine in a register

```
./compare.py 20                 # run from perf-lab/
bin/store_forwarding slow       # one variant by hand
```

Read the `slow` variant in `store_forwarding.cpp`, predict what `perf` will show, then run it.

<details>
<summary>Open after you have made your diagnosis</summary>

Measured on the i7-8565U under WSL2: 5.89 / 2.13 ns per op, a speedup of 2.8x.

- **Signature:** exactly 1 `ld_blocks.store_forward` per key and 14 extra cycles, with no cache miss.
- **Why:** a load can take its data from the store buffer only if one older store covers all of its bytes. Here two 4-byte stores feed one 8-byte load, so the load waits until both have reached L1D.
- **Fix:** combine in a register, or load with the same widths you stored.
- **Where it hides:** unions and `memcpy` type punning, bit-fields, filling a struct field by field and then copying it with a vector load.
- **Asked:** does the opposite case work? Yes. An 8-byte store followed by a 4-byte load inside it forwards.

</details>
