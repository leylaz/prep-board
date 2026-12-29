# 26 Logging on the hot path

Log every fill from the trading thread.

- **Slow:** `fprintf` on the hot path
- **Fast:** Binary records, background thread

```
./compare.py 26                 # run from perf-lab/
bin/hot_path_logging slow       # one variant by hand
```

Read the `slow` variant in `hot_path_logging.cpp`, predict what `perf` will show, then run it.

<details>
<summary>Open after you have made your diagnosis</summary>

Measured on the i7-8565U under WSL2: 506 / 4.76 ns per op, a speedup of 106x.

- **Signature:** 3,570 instructions per fill, spread over `vfprintf` and its helpers.
- **Why:** converting numbers to text is expensive, and nobody needs the text at that moment.
- **Fix:** copy the raw bytes into a ring and let another thread do the I/O. NanoLog (Yang, Park and Ousterhout, USENIX ATC 2018) also moves the formatting offline.
- **Trade-off:** the last records are lost in a crash unless the ring is in shared memory. Decide what happens when the ring is full: wait or drop.
- **Asked:** what must you never do in such a logger? Store a pointer to data that may be gone when the background thread reads it.

</details>
