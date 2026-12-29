# 29 Accidental copies

Walk 1000 open orders and add up the quantity.

- **Slow:** `for (auto o : orders)`
- **Fast:** `for (const auto& o : orders)`

```
./compare.py 29                 # run from perf-lab/
bin/accidental_copies slow      # one variant by hand
```

Read the `slow` variant in `accidental_copies.cpp`, predict what `perf` will show, then run it.

<details>
<summary>Open after you have made your diagnosis</summary>

Measured on the i7-8565U under WSL2: 12.4 / 0.38 ns per op, a speedup of 32x.

- **Signature:** `malloc`, `free` and `memcpy` in the profile of a loop that only reads. 137 instructions per order against 4.
- **Why:** `auto` drops the reference. The id has 20 characters, more than the 15 that fit inside a libstdc++ `std::string`, so each copy allocates.
- **Fix:** `const auto&`, and `const T&` or `std::string_view` for parameters.
- **Where else it hides:** by-value function parameters, lambdas that capture with `[=]`, a `vector` that grows without `reserve`, `std::function` with a large capture, and `const` members that block moves.
- **Asked:** when is by value right? For small trivially copyable types (up to about 16 bytes), and when the function keeps its own copy anyway (take by value, then `std::move`).

</details>
