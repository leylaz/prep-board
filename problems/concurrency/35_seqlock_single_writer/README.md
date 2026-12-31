# 35 One writer, many readers of a struct (seqlock)

## Problem

Write `Seqlock<T>` in `seqlock.hpp`. One thread publishes a struct, and many threads copy it without ever writing shared memory. Problem [27](../27_rwlock_seqlock/README.md) has a C11 seqlock with fences and several writers. This one is C++20, works for any trivially copyable struct, and uses no fences.

The exact contract is in the comments of the header. The private members are yours to design.

## What to write

1. The constructor and `sequence()`.
2. `store`: odd, data, even.
3. `try_load`: one attempt.
4. `load`: retry until it works.

## Constraints

- Exactly one writer, so no CAS and no lock in `store`.
- Keep the shared copy in 64-bit atomics, and no `std::atomic_thread_fence`.
- `sizeof(T)` need not be a multiple of 8.

## Your memory orders

Fill in this table before you run the tests.

| Operation | My order | Pairs with (operation, thread) | What breaks if it is weaker |
|---|---|---|---|
| `store`: sequence goes odd | | | |
| `store`: data words | | | |
| `store`: sequence goes even | | | |
| `try_load`: first sequence load | | | |
| `try_load`: data words | | | |
| `try_load`: second sequence load | | | |

## What the tests check

- The initial value, and a sequence number that goes up by 2 per store.
- Structs of 1, 7, 9 and 100 bytes.
- 4 readers against 300,000 stores: no torn copy, and never an older value than before.

All shared data is atomic here, so ThreadSanitizer has no race to report even if an order is too weak. The table is the real check.

## More to code (not tested)

1. Add `bool try_load_for(T& out, int attempts)`, which gives up after a number of tries.
2. Allow several writers with a CAS from even to odd.
3. Write a benchmark: reads per second with 1, 2 and 4 readers, against a `std::shared_mutex`.

## Run

`ctest` doesn't rebuild, so build first.

```
cmake --preset debug && cmake --build --preset debug --target test_seqlock && ctest --preset debug -L 35_seqlock_single_writer
cmake --preset asan  && cmake --build --preset asan  --target test_seqlock && ctest --preset asan  -L 35_seqlock_single_writer
cmake --preset tsan  && cmake --build --preset tsan  --target test_seqlock && ctest --preset tsan  -L 35_seqlock_single_writer
```
