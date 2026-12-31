# 38 Every reader sees every message (SPMC broadcast ring)

## Problem

Write `BroadcastRing<T, Capacity>` in `broadcast_ring.hpp`. One thread publishes a stream, and every reader gets all of it. The writer never waits, so a slow reader is lapped and must find out.

The exact contract is in the comments of the header. The private members are yours to design.

## What to write

1. The slot type and `publish`.
2. `Reader`: the private cursor and `poll` for the empty and the ready case.
3. `poll` when the reader was lapped: jump to the oldest message left, and count what was lost.

## Constraints

- Readers write nothing shared.
- Check the slot's sequence number again after copying.
- Payload in 64-bit atomics, no `std::atomic_thread_fence`, as in problem 35.

## Your memory orders

Fill in this table before you run the tests.

| Operation | My order | Pairs with (operation, thread) | What breaks if it is weaker |
|---|---|---|---|
| `publish`: slot sequence, before the data | | | |
| `publish`: data words | | | |
| `publish`: slot sequence, after the data | | | |
| `poll`: first load of the slot sequence | | | |
| `poll`: data words | | | |
| `poll`: second load of the slot sequence | | | |

## What the tests check

- Every reader gets every message, and a full ring loses nothing.
- A late reader starts with the next message.
- A lapped reader jumps to the oldest message left, with the right count.
- 3 readers against 400,000 messages in a 64-slot ring: nothing torn, and received plus skipped adds up.

As in problem 35, the payload is atomic, so ThreadSanitizer can't tell you that an order is too weak.

## More to code (not tested)

1. Add `poll_batch(std::span<T>)`, which copies several messages per call.
2. Add a mode in which the writer waits for the slowest reader.
3. Measure the time from `publish` to `poll` with 1, 2 and 3 readers.

## Run

`ctest` doesn't rebuild, so build first.

```
cmake --preset debug && cmake --build --preset debug --target test_broadcast_ring && ctest --preset debug -L 38_broadcast_ring
cmake --preset asan  && cmake --build --preset asan  --target test_broadcast_ring && ctest --preset asan  -L 38_broadcast_ring
cmake --preset tsan  && cmake --build --preset tsan  --target test_broadcast_ring && ctest --preset tsan  -L 38_broadcast_ring
```
