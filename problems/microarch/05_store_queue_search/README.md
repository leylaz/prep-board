# 05 Store queue search (store-to-load forwarding)

## Problem

A load is about to execute. Given the store queue entries (age, address, size, data-valid) and the load (age, address, size), implement `search_store_queue` to find the youngest store that is older than the load and overlaps it, then classify the outcome:

| Kind | Meaning |
|---|---|
| `NoMatch` | No older store overlaps the load, so read the cache. |
| `FullForward` | The youngest older overlapping store covers every load byte and its data is ready. |
| `PartialOverlap` | That store covers only some of the load bytes. The load must stall or replay. |
| `DataNotReady` | That store covers every byte, but its data hasn't been produced yet. |

`DataNotReady` is a fourth kind added on top of the original three, so the `data_valid` field has a visible effect.

Return the deciding store's position in the input vector.

## Constraints

- O(n) in the number of store queue entries. Entries are not sorted by age.
- Sizes are 1, 2, 4, 8 or 16 bytes. Addresses are 64-bit and may sit near the top of the address space, so don't let `addr + size` overflow your comparisons.
- Real store queue sizes: Golden Cove has 114 entries and Zen 4 has 64.

## Edge cases to ask about

- An older store fully covers the load, but a younger older store partially overlaps it. Which one decides?
- How do you compare ages in hardware, where they are wrapping ROB/SQ indices instead of 64-bit integers?
- Stores with an unknown address. What does a memory dependence predictor let the load do?

## Follow-ups

1. In hardware this is a CAM search plus an age-priority select. Sketch the logic and its critical path for a 114-entry store queue.
2. Some cores can merge bytes from several stores (or from a store and the cache) for a partial overlap. What does it cost, and how often would it matter?

## Run

```
ctest --preset debug -L 05_store_queue_search
```
