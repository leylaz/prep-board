# 35 Atomics concepts: ABA, tagged pointers, one writer with many readers

Conceptual questions, to answer aloud. There is nothing to build. The name of the concept is in parentheses after each question, so you can search for it.

| Part | Concept | Code it in |
|---|---|---|
| 1 | Treiber stack | [33](../33_lockfree_stack_reclamation/README.md), part 1 |
| 2 | ABA problem | [33](../33_lockfree_stack_reclamation/README.md), part 1 |
| 3 | Tagged pointer | [33](../33_lockfree_stack_reclamation/README.md), part 2 |
| 4 | Double-width CAS | |
| 5 | Safe memory reclamation: hazard pointers, epochs | [33](../33_lockfree_stack_reclamation/README.md), part 3 |
| 6 | Seqlock: one writer, many readers of a struct | [27](../27_rwlock_seqlock/README.md) |
| 7 | RCU and atomic pointer swap | |
| 8 | Double and triple buffering | |
| 9 | SPMC broadcast ring | |
| 10 | Bounded MPMC queue | |
| 11 | Choosing between them | |

## Part 1: the lock-free stack (Treiber stack)

```cpp
void push(Node* n) {
    n->next = head.load(relaxed);
    while (!head.compare_exchange_weak(n->next, n, release, relaxed)) {}
}
```

1. Why does the loop not reload `head` itself when the CAS fails? (compare_exchange updates expected)
2. Why is the successful CAS `release`? What does the thread that pops the node need in return? (release/acquire publication)
3. Why may the failure order be relaxed here? (CAS failure ordering)
4. When is `compare_exchange_weak` the right choice, and when would you want the strong form? (spurious failure)
5. The stack is lock-free. Can one unlucky thread still loop forever? (lock-free vs wait-free)
6. With 16 threads pushing and popping, why does throughput fall as you add threads, although nobody holds a lock? (cache-line contention)

## Part 2: the same value is not the same state (ABA problem)

1. A stack holds A → B → C. Thread 1 starts a pop: it reads `head` = A and `next` = B, then stalls. Give a sequence of operations by thread 2 that makes thread 1's CAS succeed and corrupts the stack. (ABA problem)
2. What does the CAS compare, and what did the programmer wish it compared? (ABA problem)
3. Why is ABA likely with a memory pool or a fast allocator, and not just a theoretical risk? (address reuse)
4. Can ABA break `push`, if `pop` is safe? Why, or why not? (ABA problem)
5. Why can ABA not happen in a stack that never reuses a node while any thread is running? (address reuse)
6. A thread CASes a counter from 5 to 6, and meanwhile the counter went 5 → 7 → 5. Is that a bug? What makes the stack different? (benign ABA)
7. On AArch64, a store-exclusive fails if the line was written since the load-exclusive, even if the value is the same again. Why does that not help you when you write `compare_exchange` in C++? (LL/SC)

## Part 3: a version number beside the pointer (tagged pointer)

1. How does a tag stop ABA? Go through your sequence from part 2 again with a tag. (tagged pointer)
2. Must every pop change the tag? Must every push? What is the least that is still safe? (tagged pointer)
3. User-space addresses on x86-64 with 4-level paging use the low 47 bits. How many bits does that leave for a tag, and what do you gain if nodes are 64-byte aligned? What changes with 5-level paging? (pointer packing)
4. Why do many designs store a 32-bit index into a pool instead of a pointer? (index plus tag)
5. A 16-bit tag at 20 million successful CASes per second: how long until it wraps? What else has to line up for the wrap to do harm? (tag wraparound)
6. The tag prevents ABA. Why is it still unsafe to `delete` a popped node? (safe memory reclamation)
7. A slow thread may read `next` from a node that was popped and reused. Why must `next` be atomic, although the thread's CAS will fail anyway? (data race)

## Part 4: a 16-byte head (double-width CAS)

1. What do you gain with a full 64-bit pointer and a 64-bit tag instead of packing both into 64 bits? (double-width CAS)
2. Which x86-64 instruction does it, and what alignment does it need? (cmpxchg16b)
3. How long does a 64-bit tag take to wrap at 100 million CASes per second? (tag wraparound)
4. `std::atomic<T>` of a 16-byte struct may report `is_lock_free() == false`. What may happen behind your back then, and how do you check at compile time? (is_always_lock_free)
5. A 16-byte atomic load is sometimes done with `cmpxchg16b`. What does that do to the cache line when many threads only want to read? (load that needs ownership)
6. You load the pointer and the tag with two separate 8-byte loads, and then do the 16-byte CAS. Which order of the two loads is safe, or are both? (torn read, validated by CAS)

## Part 5: when may a node be freed? (safe memory reclamation)

1. Thread 1 has read `head` and is about to read `head->next`. Thread 2 pops that node and deletes it. What exactly goes wrong, and why does no memory order fix it? (use-after-free)
2. How does a reader announce what it is using, and what does the freeing thread do with that? (hazard pointers)
3. After it publishes the hazard pointer, the reader loads `head` again. What can go wrong without that second load? (hazard pointers)
4. Why does "store my hazard, then load `head`" need more than release and acquire, even on x86? (store-load reordering)
5. Epochs protect a whole section of code instead of one node. What gets cheaper, and what happens if one reader is descheduled inside the section? (epoch-based reclamation)
6. Your trading system never frees nodes during the day and takes them all from a fixed pool. Which of these problems disappear, and which one stays? (type-stable memory)
7. Why is `std::shared_ptr` per node usually not the answer on a hot path? What does each reader write? (atomic reference count)

## Part 6: one writer, many readers of the same struct (seqlock)

One thread updates a 64-byte quote (bid, ask, sizes, timestamp). Many strategy threads read it.

```cpp
// reader
do {
    s1 = seq.load(acquire);
    copy = data;          // word by word, atomically
    s2 = seq.load(relaxed);
} while (s1 != s2 || (s1 & 1));
```

1. Why can you not just make the struct `std::atomic<Quote>`? What would the library do with 64 bytes? (is_lock_free)
2. What does the writer do to the sequence number, and what do odd and even mean? (seqlock)
3. Give a sequence of steps where a reader ends up with the new bid and the old ask, if there is no sequence number. (torn read)
4. Which check catches a writer that was already active when the reader started? Which one catches a writer that started later? (seqlock)
5. The second load of `seq` is relaxed. What stops the data loads from moving below it? Name two ways to get that guarantee. (acquire fence, or acquire loads of the data)
6. On the writer side, what stops the data stores from becoming visible before `seq` turns odd? Why is a release store of the odd value not enough? (release fence, StoreStore ordering)
7. The reader throws a torn copy away. Why is a plain `memcpy` still undefined behavior in C++? (data race)
8. Why does having only one writer matter? What do you add for two writers? (single-writer principle)
9. Readers never write shared memory. Why does that matter so much with 16 readers, compared with a reader-writer lock? (shared state vs. reader count bouncing)
10. Which side can starve, and when is that acceptable? (reader starvation)
11. The struct contains a pointer. Why must the reader not follow it before the check passes, and why is it risky even after? (seqlock with pointers)
12. The writer is descheduled while `seq` is odd. What do the readers do, and why do trading firms pin the writer to its own core? (writer preemption, core pinning)

## Part 7: publish a new copy (RCU, atomic pointer swap)

1. How does a writer replace a large, rarely changed config without readers ever seeing half of it? (atomic pointer swap)
2. Which memory order does the swap need, and which does the reader's load of the pointer need? (release/acquire publication)
3. After the swap, why can the writer not delete the old copy at once? What does it wait for? (grace period)
4. Does it have to wait for readers that arrive after the swap? (grace period)
5. Readers of a seqlock copy and may retry. What do RCU readers do instead, and what does the writer pay for it? (read-copy-update)
6. Two readers read at the same moment, and one gets the old version. Is that a bug? (stale but consistent)
7. A thread polls in a loop and holds no references between two rounds. How can that alone tell the writer that it is safe to free? (quiescent state)
8. What does `std::atomic<std::shared_ptr<T>>` do for you here, and what does it cost every reader? (atomic shared_ptr)

## Part 8: hand over the latest value without retries (double and triple buffering)

1. The writer fills the spare one of two buffers and then flips an index. How can a slow reader still see a torn value? (double buffering)
2. How does a third buffer fix that? Who owns each of the three at any time? (triple buffering)
3. Publishing is one atomic exchange. Why does it need both acquire and release? (acq_rel exchange)
4. Why does this work for one reader, but not for many? (SPSC ownership)
5. Compare it with a seqlock: who can be delayed, how many copies are made, and may the payload be a `std::vector`? (triple buffering vs seqlock)

## Part 9: every reader sees every message (SPMC broadcast ring)

1. A seqlock gives a reader only the latest value. When is that right for market data, and when do you need every message? (conflation)
2. How is a broadcast ring different from a queue with one producer and many consumers? Who removes a message? (broadcast vs work sharing)
3. The writer never waits for readers. What happens to a reader that falls more than one ring behind? (lapping)
4. Each slot has its own sequence number. How does a reader use it to tell "not written yet", "ready" and "overwritten"? (per-slot sequence number)
5. Why does the reader check the slot's sequence number again after copying? (seqlock per slot)
6. A design like the LMAX Disruptor makes the writer wait for the slowest reader instead. What do you gain, and what can one stuck reader now do? (backpressure)
7. A reader finds out that it lost 300 order-book updates. What must it do before it trades again? (gap recovery)

## Part 10: many producers and many consumers (bounded MPMC queue)

1. An SPSC ring needs no CAS. What breaks if two producers use it? (single-writer principle)
2. A producer claims a position with a CAS on the tail, and only then writes its value. How does a consumer know that the value is there? (per-slot sequence number, Vyukov queue)
3. In that design, the CAS on the tail can be relaxed. Which operation does publish the value? (release store of the slot sequence)
4. A producer stalls between its CAS and its write. What happens to the consumers? Is the queue really lock-free? (lock-free vs blocking)
5. The positions are 64-bit and only go up. Why does that make ABA a non-issue? (monotonic counter)
6. Why do many low-latency systems use several SPSC rings instead of one MPMC queue? (single-writer principle, contention)

## Part 11: which one would you pick? (trade-offs)

For each case, name the structure, say why, and say what would change your mind.

1. One feed thread, 8 strategy threads, a 48-byte top-of-book quote, 2 million updates per second. Only the latest matters. (seqlock)
2. One feed thread, 8 strategy threads that each must see every trade. (SPMC broadcast ring)
3. A 2 MB table of symbol data, replaced once a minute and read on every order. (RCU)
4. A pool of 4,096 order objects that any of 6 threads can take from and give back to. (tagged index free list)
5. One thread hands a 200 KB risk snapshot to one monitoring thread that polls when it has time. (triple buffering)
6. One 8-byte price, one writer, many readers. (plain std::atomic)

Then fill in the table.

| | Reader writes shared memory? | Reader can retry? | Writer can wait? | Payload may hold pointers? | Reader sees every update? |
|---|---|---|---|---|---|
| Seqlock | | | | | |
| RCU | | | | | |
| Triple buffer | | | | | |
| SPMC broadcast ring | | | | | |
| Reader-writer lock | | | | | |
