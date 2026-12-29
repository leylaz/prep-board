# 12 shared_ptr by value

Four threads read the same immutable risk limits for every order.

- **Slow:** `shared_ptr` by value
- **Fast:** `const T&`

```
./compare.py 12                 # run from perf-lab/
bin/shared_ptr_copy slow        # one variant by hand
```

Read the `slow` variant in `shared_ptr_copy.cpp`, predict what `perf` will show, then run it.

<details>
<summary>Open after you have made your diagnosis</summary>

Measured on the i7-8565U under WSL2: 55.7 / 0.48 ns per op, a speedup of 115x.

- **Signature:** about 2 locked instructions and more than 1 HITM per call, in code that only reads.
- **Why:** copying a `shared_ptr` increments the reference count and destroying the copy decrements it. The count is one shared, written variable for all threads.
- **Fix:** pass `const T&` or a raw pointer when the callee does not keep the object. Pass `shared_ptr` only to transfer or share ownership.
- **Trade-off:** the caller has to guarantee the lifetime.
- **Asked:** is `shared_ptr` thread-safe? The count is. The pointed-to object is not, and neither is one `shared_ptr` variable that several threads read and write.

</details>
