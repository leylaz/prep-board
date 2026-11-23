# 02 Cache simulator

## Problem

Implement a set-associative cache simulator (`Cache` in `cache_sim.hpp`).

1. Geometry: configurable total size, ways and line size. `decompose(addr)` splits an address into tag, set index and line offset.
2. Replacement: true LRU and binary-tree pseudo-LRU (tree-PLRU), selectable per cache.
3. Write policy: write-back + write-allocate. Count hits, misses and writebacks of dirty victims.
4. Stride prefetcher (`StridePrefetcher`): a per-PC table where each entry learns a stride and builds confidence with a saturating counter. Once confident, it prefetches `degree` lines ahead. Hook it into the cache and report prefetches issued and useful prefetches.

The header comments pin down every convention the tests depend on: which way gets filled first, the tree-PLRU bit meaning, what counts as "issued" and "useful", and the prefetcher's observable contract.

## Configs used in the tests

| Config | Size | Ways | Line | Sets |
|---|---|---|---|---|
| Apple M-series P-core style L1D | 128 KiB | 8 | 64 B | 256 |
| Intel Golden Cove style L1D | 48 KiB | 12 | 64 B | 64 |
| Arm Cortex-A53 style L1D (PLRU tests) | 32 KiB | 4 | 64 B | 128 |

## Constraints

- An access should cost O(ways) or better.
- Addresses are 64-bit. Sizes, line size and set count are powers of two. Reject anything else with `std::invalid_argument`.
- Tree-PLRU needs power-of-two ways, so a 12-way tree-PLRU cache is invalid.

## Edge cases to ask about

- Does a write miss allocate? (Yes here.) What changes under write-through + no-write-allocate?
- Does a prefetch fill update replacement state like a demand fill? Should prefetched lines go in at a lower priority?
- What happens to a prefetch whose line is already present, or already in flight?
- Should the prefetcher train on every access or only on misses? (Every demand access here.)
- How does a negative stride behave?

## Follow-ups

1. Make this cache an L1 in front of an inclusive L2. How do you handle back-invalidation when L2 evicts a line that L1 still holds?
2. Coverage alone can look great while accuracy is poor. Define accuracy and timeliness, and say how you would measure lateness given that this simulator has no notion of time.

## Run

```
ctest --preset debug -L 02_cache_sim
```
