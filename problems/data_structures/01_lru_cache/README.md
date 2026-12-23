# 01 LRU cache

## Problem

Implement `LRUCache` in `lru_cache.hpp` / `lru_cache.cpp`, a fixed-capacity cache that maps `int` keys to `int` values and evicts the least recently used key when it is full.

- `get(key)` returns the value and marks the key as most recently used, or returns `std::nullopt` on a miss.
- `put(key, value)` inserts or updates. In both cases the key becomes most recently used. Inserting a new key into a full cache first evicts the least recently used key.
- `size()` and `capacity()` report occupancy and the fixed capacity.

## Constraints

- `get` and `put` must be O(1) average time.
- Capacity is at least 1 and fixed at construction.
- Use the STL only.

## Edge cases to ask about

- Does a miss change recency? (Here it doesn't.)
- Does updating an existing key count as a use? (Here it does.)
- What should happen with capacity 0?
- Must the structure be thread-safe? (Not here.)

## Follow-ups

1. Make it safe for many concurrent readers and writers. Where does a single lock become the bottleneck, and how would you shard it?
2. Hardware caches don't use true LRU above about 4 ways. Why not, and what approximations do they use instead? (See `02_cache_sim`.)

## Run

```
ctest --preset debug -L 01_lru_cache
```
