# 36 Latest value for one reader, without retries (triple buffering)

## Problem

Write `TripleBuffer<T>` in `triple_buffer.hpp`. One writer hands the latest value to one reader. Neither waits or retries, and the payload is plain data.

The exact contract is in the comments of the header. The private members are yours to design.

## What to write

1. Three buffers, and one atomic byte that holds the middle index and a "new" bit.
2. `write_buffer` and `publish`.
3. `update` and `read_buffer`.

## Constraints

- One atomic variable in total.
- `update` must not write shared memory when there is nothing new.
- The three buffers are on separate cache lines.

## Your memory orders

Fill in this table before you run the tests.

| Operation | My order | Pairs with (operation, thread) | What breaks if it is weaker |
|---|---|---|---|
| `publish`: exchange | | | |
| `update`: check of the new bit | | | |
| `update`: exchange | | | |

## What the tests check

- Each value is reported as new once, and the reader skips to the newest.
- The writer never touches the buffer that the reader holds.
- The buffers are on different cache lines.
- 500,000 values between two threads: none torn, always newer.

The payload is plain, so ThreadSanitizer finds a missing acquire or release here.

## More to code (not tested)

1. Add a counter of values that were replaced before the reader saw them.
2. Build a version for N readers out of N triple buffers.
3. Benchmark it against your seqlock from problem 35 with a 64-byte and a 64 KiB payload.

## Run

`ctest` doesn't rebuild, so build first.

```
cmake --preset debug && cmake --build --preset debug --target test_triple_buffer && ctest --preset debug -L 36_triple_buffer
cmake --preset asan  && cmake --build --preset asan  --target test_triple_buffer && ctest --preset asan  -L 36_triple_buffer
cmake --preset tsan  && cmake --build --preset tsan  --target test_triple_buffer && ctest --preset tsan  -L 36_triple_buffer
```
