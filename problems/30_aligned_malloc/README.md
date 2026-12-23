# 30 Aligned allocation on top of malloc

## Problem

A C++ interview question on alignment (HRT-style): using only `std::malloc` and `std::free`, implement the two functions in `aligned_malloc.cpp`. The contract is in `aligned_malloc.hpp`.

```cpp
#include <cstddef>

// Returns a pointer to at least `size` bytes, aligned to `alignment`.
// `alignment` is a power of 2. Returns nullptr on failure.
void* aligned_malloc(std::size_t size, std::size_t alignment);

// Frees a pointer previously returned by aligned_malloc.
void aligned_free(void* p);
```

`aligned_free` receives only the aligned pointer, not the original pointer `malloc` returned, so `aligned_malloc` has to leave behind whatever `aligned_free` needs to find it.

Problem 14 asks the same warm-up in C11 as one of four allocators. This one is C++ only and goes deeper into alignment: small alignments, overflow, the integer round-up, and over-aligned types.

## Assumptions

- x86-64 Linux, LP64 (`sizeof(void*) == sizeof(std::size_t) == 8`), glibc `malloc`.
- 64-byte cache lines, 4 KiB pages (2 MiB huge pages).
- `alignment` is any power of 2 from 1 up to 2 MiB in the tests, including values below `sizeof(void*)` and `alignof(std::max_align_t)` (16 on x86-64 Linux).
- `aligned_malloc(0, alignment)` returns a non-null pointer that must still be passed to `aligned_free`.
- `aligned_free(nullptr)` is a no-op.

## Constraints

- Only `std::malloc` and `std::free` underneath. No `std::aligned_alloc`, `posix_memalign`, `memalign`, `_aligned_malloc`, aligned `operator new`, or any other platform aligned-allocation API.
- Return `nullptr` instead of a too-small block when the size passed to `malloc` would overflow `std::size_t`.
- The tests must pass under the `asan` preset (`-fsanitize=address,undefined`) with no errors and no leaks reported.

## Follow-ups

1. What is the worst-case memory overhead per allocation, in bytes, as a function of `alignment`?
2. Where do you store the information `aligned_free` needs, and why is that location always safe to write to?
3. What happens if `alignment` is smaller than `sizeof(void*)` or `alignof(std::max_align_t)`? Does your implementation still work?
4. How do you guard against integer overflow when computing the size passed to `malloc`?
5. Why is the pointer-to-integer round-up done with `std::uintptr_t`, and what bit trick rounds an address up to a power-of-2 boundary?
6. How would you use `aligned_malloc` to allocate an array of a struct declared with `alignas(64)` members (for example per-thread counters padded to avoid false sharing), and why did plain `new T[n]` not guarantee this before C++17?

## Run

```
ctest --preset debug -L 30_aligned_malloc
cmake --preset asan && cmake --build --preset asan && ctest --preset asan -L 30_aligned_malloc
```
