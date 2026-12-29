# 14 Array of structs vs. struct of arrays

Sum the notional (price x quantity) of a million orders.

- **Slow:** Array of structs
- **Fast:** Struct of arrays

```
./compare.py 14                 # run from perf-lab/
bin/aos_vs_soa slow             # one variant by hand
```

Read the `slow` variant in `aos_vs_soa.cpp`, predict what `perf` will show, then run it.

<details>
<summary>Open after you have made your diagnosis</summary>

Measured on the i7-8565U under WSL2: 5.36 / 0.46 ns per op, a speedup of 11.6x.

- **Signature:** 1.02 lines brought into L1D per order against 0.03.
- **Why:** the scan uses 8 bytes per order and the struct is 64, so 7/8 of the memory bandwidth is wasted. In the SoA layout one line holds 16 prices.
- **Fix:** split the fields that hot loops scan from the rest.
- **Trade-off:** touching all fields of one random order now takes one miss per array. A middle way is hot/cold splitting: a small struct with the hot fields and an index to the cold ones.
- **Asked:** which layout for an order lookup by id? AoS. The access pattern decides, not a rule.

</details>
