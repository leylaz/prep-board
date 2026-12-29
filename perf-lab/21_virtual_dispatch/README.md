# 21 Virtual dispatch

Update 65,536 signals of four different kinds on every tick.

- **Slow:** Mixed virtual calls
- **Fast:** One vector per type, inlined

```
./compare.py 21                 # run from perf-lab/
bin/virtual_dispatch slow       # one variant by hand
```

Read the `slow` variant in `virtual_dispatch.cpp`, predict what `perf` will show, then run it.

<details>
<summary>Open after you have made your diagnosis</summary>

Measured on the i7-8565U under WSL2: 7.70 / 0.54 ns per op, a speedup of 14x.

- **Signature:** 0.68 mispredicts per call, all on the indirect call, and IPC 0.43.
- **Why:** with four types in random order the target cannot be predicted. The call also blocks inlining, which is why even well-predicted virtual calls cost something in a tight loop.
- **Fix:** group by type so each loop knows its type at compile time. When there is one strategy per binary, make it a template parameter (or CRTP), so there is no dispatch at all.
- **Trade-off:** more code to compile, and types fixed at build time.
- **Asked:** would `std::variant` and `std::visit` help here? It removes the pointer and allows inlining, but the branch on the type is just as random. Grouping is what removes the mispredicts.

</details>
