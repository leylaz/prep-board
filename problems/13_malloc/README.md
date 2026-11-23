# 13 malloc (C11)

## Problem

Write a general-purpose allocator in `heap.c` that manages a caller-provided arena. The interface mirrors the C library, with an explicit `heap *` so tests can run several heaps side by side.

1. `heap_init`: lay out an empty heap inside the arena. All metadata lives in the arena.
2. `heap_malloc` and `heap_free`, with coalescing of free neighbours.
3. `heap_calloc`, with the multiplication overflow check.
4. `heap_realloc`, growing in place when the next block is free.
5. `heap_aligned_alloc` for any power-of-two alignment, without leaking the padding.
6. `heap_usable_size` and `heap_largest_free`, for introspection.
7. `heap_check`: a consistency checker. Write it early. It finds your bugs faster than the tests do.
8. `my_malloc`, `my_free` and `my_realloc` in `my_alloc.c`: the familiar global interface over one static 1 MiB arena, built on the functions above. `my_heap` exposes that heap to the tests, and `my_reset` empties it between tests.

Placement must be **first fit**, with **block splitting**. The tests check that a freed block is reused, that the first hole that fits wins over a tighter one later in the list, and that a split hole's remainder is used for the next request.

The exact semantics, including the edge cases the tests check, are in `heap.h` and `my_alloc.h`.

## What the tests check

- Arguments `heap_init` rejects, and that metadata stays inside the arena.
- 16-byte alignment, disjoint blocks, `malloc(0)` and `free(NULL)`.
- Huge requests and out-of-memory return NULL and leave the heap usable.
- Coalescing in forward, backward and alternating free orders.
- First fit, splitting and reuse of a freed block.
- `calloc` zeroing and overflow, `realloc` growing, shrinking, failing and growing in place, `aligned_alloc` up to 64 KiB.
- The same properties through `my_malloc` on the static arena.
- Random malloc, free, realloc and aligned_alloc stress runs against a shadow copy of every block, with `heap_check` every few hundred operations.

## A standard design (CS:APP 9.9, Knuth's boundary tags)

- **Block = header + payload (+ footer when free).** The header holds the block size, and since sizes are multiples of 16 the low bits are free for flags: bit 0 = this block is allocated, bit 1 = the previous block is allocated. With the "previous allocated" bit, allocated blocks need no footer, which saves 8 B per block.
- **Explicit free list.** Free blocks store `next` and `prev` pointers in their payload, so the minimum block is 32 B (header, two links, footer).
- **Prologue and epilogue.** An allocated sentinel at each end of the arena removes the boundary checks from coalescing.
- **Coalescing** on free checks the previous block (through its footer, or the "previous allocated" bit) and the next block (through its header). That gives four cases: neither, previous, next, both free.
- **Placement**: first fit (required here), next fit or best fit. **Splitting** a free block only when the remainder can hold a minimum block.
- **Free-list order.** LIFO insertion makes `free` O(1). Address order makes first fit behave much like best fit, but `free` must search for its place in the list.
- **Static arena.** `my_alloc.c` holds a file-scope `_Alignas(16) unsigned char` array of `MY_ARENA_SIZE` bytes and calls `heap_init` on it the first time it is needed.

## Constraints

- No calls to the system allocator, `sbrk` or `mmap`.
- `heap_malloc` and `heap_free` should be O(free blocks) or better. Coalescing must be O(1) per free.
- Small allocations: a 64 KiB arena must fit at least 1300 16-byte blocks (about 48 B per block, all overhead included).
- The tests must pass under the `asan` preset too.

## Edge cases to ask about

- `malloc(0)`, `free(NULL)`, `realloc(NULL, n)`, `realloc(p, 0)`.
- Size rounding that overflows: `malloc(SIZE_MAX - 15)` must fail, not wrap to a tiny block.
- `calloc(n, size)` where `n * size` overflows. Use `__builtin_mul_overflow` or check `size != 0 && n > SIZE_MAX / size`.
- `realloc` that fails: the old block must stay valid and unchanged.
- `aligned_alloc` with large alignments: where does the padding before the aligned payload go? (Split it off as its own free block, or merge it into the previous block.)
- Double free and freeing a pointer the heap didn't return. What can you detect cheaply? (glibc checks that the pointer is aligned, that the size is sane, and that the block isn't already the head of its bin.)

## Follow-ups

1. **Thread safety.** One global lock serializes every allocation. Describe glibc's arenas plus tcache (per-thread caches of up to 7 blocks per size class, 64 classes up to 1032 B), and tcmalloc's or jemalloc's per-CPU or per-thread caches with central free lists. What happens when one thread frees memory another thread allocated?
2. **Large allocations.** glibc serves requests above `M_MMAP_THRESHOLD` (128 KiB by default, raised dynamically up to 32 MiB on 64-bit) with `mmap`. Why not put a 100 MiB block in the heap?
3. **Fragmentation.** Construct an allocation sequence where first fit leaves the heap mostly free yet unable to serve a request. How does a buddy allocator (Linux's page allocator) bound fragmentation, and what does it cost?
4. **Performance.** Which allocator data structures cause cache misses on the hot path? Why does a size-class design with per-thread caches usually beat boundary tags on throughput? How would you benchmark that (for example with a producer-consumer pattern that frees on another thread)?
5. **Memory returned to the OS.** When can `free` give pages back (`madvise(MADV_DONTNEED)` or trimming the top of the heap), and why is it rarely worth doing on every free?
6. **Segregated free lists.** Size classes in powers of two, or finer, turn first fit into nearly best fit at O(1) cost. That is what dlmalloc, glibc and jemalloc do. Which of this problem's placement tests would a segregated design fail, and why is that acceptable in practice?
7. **The global interface.** `my_malloc` has hidden state, so two threads calling it race. What is the smallest change that makes it safe, and what does it cost per call?

## Run

```
ctest --preset debug -L 13_malloc
cmake --preset asan && cmake --build --preset asan && ctest --preset asan -L 13_malloc
```
