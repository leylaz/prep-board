# 40 A free list with a 16-byte head (double-width CAS)

## Problem

Write `DwcasStack<Node>` in `dwcas_stack.hpp`: a lock-free stack of nodes that the caller owns, as in an object pool. The head is a full pointer plus a 64-bit tag. Part 2 of problem [33](../33_lockfree_stack_reclamation/README.md) packs an index and a tag into 64 bits instead.

The exact contract is in the comments of the header. The private members are yours to design.

## What to write

1. `push`.
2. `pop`.
3. `tag`.

## Constraints

- Use `Atomic128` from `atomic128.hpp`. It is finished, so there is nothing to write there.
- A failed `compare_exchange` already gives you the current head. Don't load it again.
- The tag goes up by 1 on every successful push and pop, also when the stack becomes empty.

## Your memory orders

Fill in this table before you run the tests.

| Operation | My order | Pairs with (operation, thread) | What breaks if it is weaker |
|---|---|---|---|
| Store of `next` in `push` | | | |
| Load of `next` in `pop` | | | |

## What the tests check

- Empty stack, and last in first out.
- The tag goes up by exactly 1 per change.
- 8 threads over 10 nodes: a node never has two owners, and none is lost.

The 16-byte CAS is always sequentially consistent, so only the two accesses to `next` are left to choose. ThreadSanitizer checks that a node's plain data is handed over properly.

## More to code (not tested)

1. Build an `ObjectPool<T>` on top of the stack, with `acquire` and `release`.
2. Give each thread a private cache of up to 16 nodes, and count how often the shared stack is still used.
3. Replace `Atomic128::load` with two 8-byte loads. Benchmark both.

## Run

`ctest` doesn't rebuild, so build first.

```
cmake --preset debug && cmake --build --preset debug --target test_dwcas_stack && ctest --preset debug -L 40_double_width_cas
cmake --preset asan  && cmake --build --preset asan  --target test_dwcas_stack && ctest --preset asan  -L 40_double_width_cas
cmake --preset tsan  && cmake --build --preset tsan  --target test_dwcas_stack && ctest --preset tsan  -L 40_double_width_cas
```
