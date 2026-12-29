# 19 Page faults

Append records to a 64 MiB arena, one write per 4 KiB page.

- **Slow:** First touch on the hot path
- **Fast:** Prefaulted arena

```
./compare.py 19                 # run from perf-lab/
bin/page_faults slow            # one variant by hand
```

Read the `slow` variant in `page_faults.cpp`, predict what `perf` will show, then run it.

<details>
<summary>Open after you have made your diagnosis</summary>

Measured on the i7-8565U under WSL2: 1,672 / 12.5 ns per op, a speedup of 134x.

- **Signature:** exactly 1 page fault per page, and 6 instructions per page that take 1.7 microseconds.
- **Why:** `mmap` and large `malloc` calls only reserve addresses. The first write traps, and the kernel finds a page, zeroes it and maps it.
- **Fix:** `MAP_POPULATE` or write to every page at startup, then `mlockall(MCL_CURRENT | MCL_FUTURE)`, and reuse the memory.
- **Trade-off:** slower startup and memory that is held all day.
- **Asked:** does `vector::reserve` prevent this? No. It avoids the reallocation. The pages are still untouched.

</details>
