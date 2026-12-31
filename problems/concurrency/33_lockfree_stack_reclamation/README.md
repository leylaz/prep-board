# 33 Lock-free stack and safe memory reclamation

## Problem

Write the same lock-free stack three times, in C++20. The push and pop are short. The hard part is deciding when a popped node may be freed.

1. **Part 1, `leaky_stack.hpp`.** A Treiber stack that never frees a popped node until the stack is destroyed.
2. **Part 2, `tagged_stack.hpp`.** A stack over a fixed pool of nodes, with an index and a tag packed into one 64-bit head. Nodes are recycled.
3. **Part 3, `hazard_stack.hpp`.** Nodes come from `new` and go back with `delete` while other threads are still popping. Hazard pointers decide when that is safe.

Do them in order. The exact contracts are in the comments of each header, and the private members are yours to design. Each part has its own header, library and test executable, so the later parts can stay stubs.

> **Spoilers.** Part 4 of problem [14](../../lib_internals/14_allocators/README.md) is a lock-free pool with a tagged head (C11). Its README and header answer several of the questions below. Do this problem first.

## Constraints

- No mutexes in `push`, `try_push` or `try_pop`.
- Give every atomic operation an explicit memory order, and be ready to justify it.
- Use atomic operations, not `std::atomic_thread_fence`, so that ThreadSanitizer can check your code.
- The tests must pass under the `debug`, `asan` and `tsan` presets.

## Part 1: the stack that leaks (Treiber stack)

### Explain aloud

1. Which operation makes a push visible to other threads? Which one makes a node yours after a pop? (release/acquire publication)
2. Suppose `try_pop` called `delete` on the node right after its CAS succeeded. Which read in which other thread becomes a use-after-free? Fill in the first timeline. (use-after-free)
3. What is the ABA problem? Fill in the second timeline, with a stack that starts as A → B → C. (ABA problem)
4. Can ABA happen in the stack you wrote for this part? Why, or why not? (ABA problem, address reuse)
5. How does your destructor find the nodes that were popped? Does keeping track of them disturb a thread that is still in the middle of a pop? (deferred reclamation)
6. Why is `compare_exchange_weak` a good fit here? When would you want the strong form? (spurious failure)

### Timeline 1: use-after-free on `old->next`

One action per row. Add rows as you need them.

| Step | Thread 1 (`try_pop`) | Thread 2 (`try_pop`, then `delete`) | Stack after this step |
|---|---|---|---|
| 1 | | | |
| 2 | | | |
| 3 | | | |
| 4 | | | |
| 5 | | | |

### Timeline 2: ABA

| Step | Thread 1 (`try_pop`) | Thread 2 | `head` | Stack after this step |
|---|---|---|---|---|
| 1 | | | | A → B → C |
| 2 | | | | |
| 3 | | | | |
| 4 | | | | |
| 5 | | | | |
| 6 | | | | |

What is wrong with the stack at the end?

## Part 2: the tagged head (tagged pointer)

### Explain aloud

1. Why does the tag prevent ABA? Go through your second timeline again with a tag. (tagged pointer)
2. Which operations have to change the tag? Does the free list need one too? (tagged pointer)
3. The tag doesn't by itself make it safe to return a node's memory to the allocator. Why not? (safe memory reclamation)
4. The tag has 32 bits. What happens when it wraps? What exactly has to line up for that to break the stack, and how long does it take at 50 million successful CASes per second? (tag wraparound)
5. Does a recycled node's `next` field have to be atomic? Why, or why not? (data race)
6. And the node's value? (data race)
7. What would a 128-bit head with a full pointer and a 64-bit tag gain, and what would it cost? (double-width CAS)

## Part 3: hazard pointers

`try_pop` does this:

1. Load the head.
2. Publish it in this thread's hazard slot.
3. Load the head again. If it has changed, start over.
4. Read `next`.
5. CAS the head from the old node to `next`. If that fails, start over.
6. Take the value.
7. Clear the hazard slot.
8. Retire the node.

`retire` puts the node on the thread's own list and calls `scan` when the list reaches the threshold. `scan` frees only the nodes that no hazard slot holds.

Leftover nodes:

- **When a thread exits,** its handle clears the slot and scans once. Nodes that are still held stay in the record, and the next thread that attaches to the record inherits them.
- **When the stack is destroyed,** everything is freed. No handle may be left by then.

### Your memory orders

Fill in this table before you run the tests.

| Atomic operation | My order | Pairs with (operation, thread) | What breaks if it is weaker |
|---|---|---|---|
| `try_pop`: first head load | | | |
| `try_pop`: hazard store | | | |
| `try_pop`: head re-check | | | |
| `try_pop`: CAS success | | | |
| `try_pop`: CAS failure | | | |
| `try_pop`: hazard clear | | | |
| `scan`: hazard loads | | | |
| `push`: CAS | | | |
| `attach`: claim a record | | | |
| `~Handle`: give the record back | | | |

### Who writes what

Fill in one column per thread. A flag is any atomic that another thread reads to decide what it may do.

| | Thread 1: in `try_pop`, before its CAS | Thread 2: popped the same node, now in `retire` and `scan` | Thread 3: in `push` |
|---|---|---|---|
| Plain data it writes | | | |
| Plain data it reads | | | |
| Flag it writes | | | |
| Flags it reads | | | |
| What must happen before what | | | |

### Explain aloud

1. Why does the hazard store followed by the head re-check need more than acquire and release? Write down the execution that goes wrong, with one line per thread. (store-load reordering)
2. Is it still needed on x86? Why, or why not? (TSO, store buffer)
3. Which instruction does it cost? Find it in the disassembly of `try_pop`. (full fence)
4. Why is the re-check needed at all? What can happen between the first head load and the hazard store? (hazard pointers)
5. Why can't ABA happen here, although the head has no tag? (ABA problem)
6. Why must the scan threshold be larger than the number of hazard slots? (amortized scan)
7. How many nodes can be waiting to be freed at most, over all threads? (bounded garbage)
8. How do hazard pointers compare with epoch-based reclamation and RCU? Fill in the table. (safe memory reclamation)

| | Hazard pointers | Epoch-based reclamation | RCU |
|---|---|---|---|
| Cost for a reader, per node | | | |
| Cost for a reader, per operation | | | |
| Work for the thread that frees | | | |
| Unfreed memory if one reader stalls | | | |
| What you must add to existing code | | | |

## What the tests check

- **All parts:** last in, first out on one thread, and popping an empty stack. With 8 threads, every value is popped exactly once.
- **Part 1:** popped nodes stay allocated, and the destructor frees every node.
- **Part 2:** the pool holds exactly `capacity` nodes and recycles them, a replaced head never comes back, and no node is lost under contention.
- **Part 3:**
  - A node in a hazard slot survives `scan`, and is freed after the slot clears.
  - Slots don't share a cache line.
  - Leftover nodes are inherited or freed.
  - The number of live nodes stays bounded, and nothing leaks.

A green run doesn't prove that your memory orders are right. The tests, ThreadSanitizer included, only see the executions that happen on your machine. The tables are the real check.

## Follow-ups (not tested)

1. Every push and pop still fights over one cache line. What does an elimination-backoff stack do about that (Hendler, Shavit and Yerushalmi, SPAA 2004)?
2. What would you change so that each thread can hold two hazards at once? Which data structure needs that?
3. `scan` compares every retired node with every slot. How do you make it cheaper with 128 threads?
4. When would you use `std::atomic<std::shared_ptr<Node>>` instead? What does it cost per pop?

Hazard pointers come from Michael, "Hazard Pointers: Safe Memory Reclamation for Lock-Free Objects", IEEE TPDS 2004. The stack is from Treiber, "Systems Programming: Coping with Parallelism", IBM RJ 5118, 1986. Read them after you have filled in the tables.

## Run

`ctest` doesn't rebuild, so build first. A push or pop that never returns fails when its 120 s CTest timeout expires.

```
cmake --preset debug

cmake --build --preset debug --target test_leaky_stack  && ctest --preset debug -R "33_lockfree_stack_reclamation.LeakyStack"    # Part 1
cmake --build --preset debug --target test_tagged_stack && ctest --preset debug -R "33_lockfree_stack_reclamation.TaggedStack"   # Part 2
cmake --build --preset debug --target test_hazard_stack && ctest --preset debug -R "33_lockfree_stack_reclamation.Hazard"        # Part 3
```

For the sanitizers, run the same commands with `asan` or `tsan` in place of `debug`.
