# 25 Message parsing

Pull price (tag 44) and quantity (tag 38) out of a FIX new-order message.

- **Slow:** Streams and strings
- **Fast:** Parse in place

```
./compare.py 25                 # run from perf-lab/
bin/message_parsing slow        # one variant by hand
```

Read the `slow` variant in `message_parsing.cpp`, predict what `perf` will show, then run it.

<details>
<summary>Open after you have made your diagnosis</summary>

Measured on the i7-8565U under WSL2: 701 / 57.7 ns per op, a speedup of 12x.

- **Signature:** 5,629 instructions per message at an IPC of 2.3. The core is busy, with the wrong work.
- **Why:** stream construction, locale checks, a string per field, tag and value, and `stod`.
- **Fix:** walk the bytes in place and keep prices as integers in ticks or cents.
- **Trade-off:** the fast parser trusts its input. Validate where the data enters the system. `std::from_chars` with `std::string_view` is a good middle way: checked, no allocation, no locale.
- **Asked:** why not store prices as `double`? 189.25 is exact but 0.1 is not, and equality of prices is what an order book is built on.

</details>
