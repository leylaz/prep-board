# 27 Reader-writer lock and seqlock (C11 + pthreads)

## Problem

Two ways to let many readers share data that a few writers change. The contracts are in `rwseq.h`.

1. **Writer-preferring reader-writer lock** on one `pthread_mutex_t` and condition variables. Readers share the lock, a writer holds it alone, and once a writer is waiting, new readers queue behind it.
2. **Seqlock** over 4 64-bit words. A writer makes the sequence number odd, writes, and makes it even again. A reader reads the sequence, the data, and the sequence again, and retries if it changed or was odd. Readers never write shared memory.

## Constraints

- The rwlock blocks on condition variables. No spinning.
- The seqlock must be data-race free under the C11 model: data words are atomics accessed `memory_order_relaxed`, ordered against the sequence number with `atomic_thread_fence`. That is what makes it pass TSan. Boehm's MSPC 2012 paper, "Can Seqlocks Get Along with Programming Language Memory Models?", works through exactly which fences you need and why a plain acquire load of the sequence is not enough at the end of the read.
- Several writers may call `seqlock_write` at once, so serialize them inside it.

## Edge cases to ask about

- **Reader preference versus writer preference.** With reader preference (the default for `pthread_rwlock_t` in glibc, `PTHREAD_RWLOCK_PREFER_READER_NP`), a steady stream of readers starves writers forever. With writer preference, a steady stream of writers starves readers. What would a fair (phase-fair) lock do? (reader and writer starvation)
- Upgrading a read lock to a write lock: why do two readers that both try to upgrade deadlock? (lock upgrade deadlock)
- Which condition variable does `wrunlock` signal, and why `broadcast` for readers but `signal` for writers? (condition variable wakeups)
- **Seqlock writer starvation of readers.** A writer that updates in a tight loop can make readers retry forever. When is that acceptable (the Linux kernel's `jiffies` and timekeeping data, written by one timer interrupt)? (reader starvation)
- **Seqlock data with pointers.** A reader may see a torn snapshot before it discards it. Why must it never dereference a pointer from the data before the sequence check passes? (torn read)

## Follow-ups

1. Count the cache-line transfers per read for each design when 16 cores read at once. The rwlock's reader count line moves on every `rdlock` and `rdunlock`, while seqlock readers only share the line. That is why a read-mostly rwlock stops scaling well before the seqlock does (Hennessy and Patterson, 6th ed., Section 5.5, on why even read-only synchronization generates coherence traffic). (reader count bouncing)
2. How do per-CPU reader counters (Linux `percpu_rw_semaphore`, or "big reader" locks) remove the shared reader count, and what does that cost the writer? (per-CPU reader counters)
3. RCU gives readers zero writes and no retries. What does it make the writer do instead? (grace period)

## Run

```
ctest --preset debug -L 27_rwlock_seqlock
cmake --preset tsan && cmake --build --preset tsan && ctest --preset tsan -L 27_rwlock_seqlock
```
