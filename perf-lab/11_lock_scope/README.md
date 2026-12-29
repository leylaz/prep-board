# 11 Work inside the lock

Four threads format an order and add it to a shared total under a mutex.

- **Slow:** Formatting inside the lock
- **Fast:** Outside the lock, then batched

```
./compare.py 11                 # run from perf-lab/
bin/lock_scope slow             # one variant by hand
```

Read the `slow` variant in `lock_scope.cpp`, predict what `perf` will show, then run it.

<details>
<summary>Open after you have made your diagnosis</summary>

Measured on the i7-8565U under WSL2: 606 / 232 / 86.6 ns per op, a speedup of 2.6x / 7.0x.

- **Signature:** 71% of the time in the kernel and context switches, although the program makes no system call of its own. That is `futex`.
- **Why:** the critical section is as long as the formatting, so four threads run one at a time and the waiters go to sleep.
- **Fix:** prepare everything private first, and lock only for the shared update. Then batch, so the lock is taken 64 times less often.
- **Trade-off:** batching delays when others see the data, and a crash loses up to a batch.
- **Asked:** what does an uncontended mutex cost? Two locked instructions, about 20 ns or less, and no system call. The contention is what hurts.

</details>
