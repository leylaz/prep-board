# 28 Exceptions for control flow

Validate orders when 1 in 10 is rejected.

- **Slow:** Exception for a rejected order
- **Fast:** Error code

```
./compare.py 28                 # run from perf-lab/
bin/exceptions slow             # one variant by hand
```

Read the `slow` variant in `exceptions.cpp`, predict what `perf` will show, then run it.

<details>
<summary>Open after you have made your diagnosis</summary>

Measured on the i7-8565U under WSL2: 166 / 1.82 ns per op, a speedup of 91x.

- **Signature:** 1,326 instructions per order, although only 1 in 10 throws. One throw costs about 1.6 microseconds.
- **Why:** a throw allocates the exception, then walks the stack twice (find a handler, then clean up) and looks up unwind tables for each frame.
- **Fix:** return an error code, `std::optional` or `std::expected` for outcomes you expect.
- **Trade-off:** the caller can forget to check. `[[nodiscard]]` helps.
- **Asked:** so should you compile with `-fno-exceptions`? Not for speed on the normal path. With table-based unwinding a `try` that does not throw executes no extra instructions.

</details>
