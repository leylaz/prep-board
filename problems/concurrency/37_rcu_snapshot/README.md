# 37 Replace an object while others read it (RCU, grace period)

## Problem

Write `RcuCell<T>` in `rcu_cell.hpp`. Readers use the current object in place. The writer swaps in a new one, waits until no reader can still use the old one, and deletes it.

The exact contract is in the comments of the header. The private members are yours to design.

## What to write

1. `attach` and `~Reader`: claim and give back a slot.
2. `read`: announce the epoch, load the pointer, run the callback, clear the slot.
3. `update`: swap, start a new epoch, wait for the old readers, delete.

## Constraints

- `read` takes no lock and never retries.
- The slot is cleared even if the callback throws.
- `update` doesn't wait for readers that arrived after the swap.
- Each slot is on its own cache line.

## Your memory orders

Fill in this table before you run the tests.

| Operation | My order | Pairs with (operation, thread) | What breaks if it is weaker |
|---|---|---|---|
| `read`: load of the epoch | | | |
| `read`: store to the slot | | | |
| `read`: load of the pointer | | | |
| `read`: clearing the slot | | | |
| `update`: exchange of the pointer | | | |
| `update`: new epoch | | | |
| `update`: loads of the slots | | | |

## What the tests check

- The old object is deleted by the time `update` returns.
- Slots run out and are reused.
- A callback that throws ends the read.
- `update` waits for an old reader, but not for a new one.
- 4 readers against 5,000 updates: no reader sees a deleted object.

The objects are plain, so the `asan` and `tsan` presets find most early deletes. They don't find every missing `seq_cst`.

## More to code (not tested)

1. Add `update_later(next)`, which doesn't wait but keeps a list of old objects and frees them when it can.
2. Allow nested `read` calls on one Reader.
3. Replace the slots with quiescent states: each reader calls `quiescent()` once per loop, and `read` writes nothing.

## Run

`ctest` doesn't rebuild, so build first.

```
cmake --preset debug && cmake --build --preset debug --target test_rcu_cell && ctest --preset debug -L 37_rcu_snapshot
cmake --preset asan  && cmake --build --preset asan  --target test_rcu_cell && ctest --preset asan  -L 37_rcu_snapshot
cmake --preset tsan  && cmake --build --preset tsan  --target test_rcu_cell && ctest --preset tsan  -L 37_rcu_snapshot
```
