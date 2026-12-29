# 27 One system call per message

Send 64-byte messages to a file descriptor.

- **Slow:** One system call per message
- **Fast:** One per 64 messages

```
./compare.py 27                 # run from perf-lab/
bin/syscall_batching slow       # one variant by hand
```

Read the `slow` variant in `syscall_batching.cpp`, predict what `perf` will show, then run it.

<details>
<summary>Open after you have made your diagnosis</summary>

Measured on the i7-8565U under WSL2: 620 / 8.93 ns per op, a speedup of 69x.

- **Signature:** 46 user instructions per message but 620 ns, more than half of it in the kernel, for a device that does nothing.
- **Why:** the entry and exit, plus the speculation mitigations on every crossing, plus the caches and predictors the kernel leaves behind.
- **Fix:** batch (`writev`, `sendmmsg`), use `io_uring`, or bypass the kernel (DPDK, Solarflare's Onload and ef_vi).
- **Trade-off:** batching adds latency to the first message in the batch. For orders the answer is kernel bypass, for logs and market-data recording it is batching.
- **Asked:** is `clock_gettime` a system call? Normally not. The vDSO runs it in user space.

</details>
