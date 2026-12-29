# 17 Symbol lookup

Find the instrument for each incoming message, 8192 listed symbols.

- **Slow:** Map keyed by `std::string`
- **Fast:** Integer key, then array by dense id

```
./compare.py 17                 # run from perf-lab/
bin/symbol_lookup slow          # one variant by hand
```

Read the `slow` variant in `symbol_lookup.cpp`, predict what `perf` will show, then run it.

<details>
<summary>Open after you have made your diagnosis</summary>

Measured on the i7-8565U under WSL2: 49.4 / 11.4 / 1.12 ns per op, a speedup of 4.3x / 44x.

- **Signature:** 3 L1D misses per message for the string map, 2.5 for the integer map, 0.6 for the array.
- **Why:** `unordered_map` is an array of bucket pointers plus one heap node per element, so each find is at least two dependent loads. The string version also builds the key, hashes it byte by byte and compares it.
- **Fix:** resolve names once and use small dense integers afterwards. Exchanges help: Nasdaq's ITCH feed puts a numeric Stock Locate code in every message for this purpose.
- **Trade-off:** needs a dense id. When there is none, an open-addressing hash table is the usual answer (problem 29).
- **Asked:** why is the standard not free to make `unordered_map` flat? It guarantees that references to elements stay valid across a rehash.

</details>
