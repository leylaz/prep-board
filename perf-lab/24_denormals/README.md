# 24 Denormals

Exponential moving averages of symbols that have gone quiet (input is 0).

- **Slow:** Denormals
- **Fast:** Flush to zero

```
./compare.py 24                 # run from perf-lab/
bin/denormals slow              # one variant by hand
```

Read the `slow` variant in `denormals.cpp`, predict what `perf` will show, then run it.

<details>
<summary>Open after you have made your diagnosis</summary>

Measured on the i7-8565U under WSL2: 18.8 / 0.23 ns per op, a speedup of 80x.

- **Signature:** `fp_assist.any` above 0. It is 0.5 per update because GCC vectorized the loop, so one assist covers two values.
- **Why:** below 2.2e-308 a double loses its implicit leading 1, and the multiplier hands the case to microcode, about 140 cycles each time. A decaying average of zeros gets stuck there: the smallest denormal times 0.9 rounds back to itself.
- **Fix:** set FTZ and DAZ in MXCSR at the start of every thread that does FP math.
- **Trade-off:** results below 2.2e-308 become 0, which no trading signal will notice.
- **Asked:** how would you spot this in production? A strategy that gets slower when the market goes quiet.

</details>
