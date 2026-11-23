# 14 Allocators next to malloc (C11)

## Problem

Four smaller allocators that interviewers ask for before, after or instead of a full malloc. The contracts are in `allocators.h`.

1. **`aligned_malloc` / `aligned_free` on top of `malloc`** (medium). Over-allocate, round the pointer up, and stash what `aligned_free` needs right before the returned address. This is the classic warm-up.
2. **Fixed-size pool** (medium). Carve a buffer into equal slots. The free list is intrusive: each free slot holds the pointer (or index) of the next free slot, so the pool needs no memory beyond the slots. O(1) alloc and free.
3. **Bump allocator with marks** (medium). One pointer moves forward. `arena_mark` and `arena_reset_to` free everything after a mark in O(1). This is how compilers, game engines and per-request servers allocate.
4. **Lock-free pool** (hard). The same pool, safe under concurrent `alloc` and `free`, built as a Treiber stack with an ABA-safe head.

## Constraints

- No locks in `lfpool`. Only C11 atomics with explicit memory orders.
- `pool`, `arena` and `lfpool` keep their control block inside the caller's buffer, and must cope with a buffer start that isn't aligned.
- The tests must pass under the `asan` preset, and `14_allocators` also runs in the `tsan` preset.

## Edge cases to ask about

- `aligned_malloc`: alignment 1, alignments smaller than `sizeof(void *)`, and `size + align + sizeof(void *)` overflowing `size_t`.
- Pool objects smaller than a pointer: the slot must still hold the free-list link.
- Bump allocator: padding for alignment that pushes a request past the end, and `size` near `SIZE_MAX` making `pos + padding + size` wrap.
- **ABA in the Treiber stack.** Thread 1 reads head = A and next = B, then stalls. Thread 2 pops A, pops B, pushes A back. Thread 1's CAS still sees head = A and installs B, which is now allocated. A version tag that changes on every successful CAS turns the second A into a different value. Why does the tag need enough bits not to wrap during one stall?
- The popper reads `next` of an object that another thread may already have taken and be writing. Why is that read harmless in a pool (the memory is never unmapped), and why would it be a use-after-free in a general linked stack? (That is the problem hazard pointers and epoch-based reclamation solve.)

## Follow-ups

1. Where should the lock-free pool's head live so that it doesn't share a line with anything else, and what does its contention cost compared with a per-thread cache of free objects (tcmalloc's design)?
2. x86-64 has `cmpxchg16b`, and Armv8.1 LSE has `CASP`, for a 128-bit pointer plus tag. What do you gain and lose against a 32-bit index plus a 32-bit tag?
3. Slab allocators (Bonwick 1994, Linux SLUB) are pools per object type with per-CPU caches. What do they add on top of this pool (constructors, coloring for cache-set spread, partial slabs)?
4. When does a bump allocator beat malloc by an order of magnitude, and how would you measure it?

## Run

```
ctest --preset debug -L 14_allocators
cmake --preset tsan && cmake --build --preset tsan && ctest --preset tsan -L 14_allocators
```
