# 16 Store-set memory dependence predictor

## Problem

Out-of-order cores issue loads before older stores whose addresses are still unknown. When a load runs ahead of a store to the same address, it reads stale data, and the core must flush and replay (a memory-order violation). A memory dependence predictor decides, at dispatch, which loads must wait and for which store.

Implement the store-set predictor of Chrysos and Emer (ISCA 1998) in `store_sets.hpp`.

1. **SSIT** (store set ID table): 4K entries indexed by PC, each holding an optional store set ID.
2. **LFST** (last fetched store table): 128 entries indexed by SSID, each holding the sequence number of the set's most recent unissued store.
3. `dispatch_load`, `dispatch_store` and `store_issued`: look up and maintain the LFST.
4. `violation`: merge the load and the store into one store set using the five merge rules in the header.
5. `simulate_store_sets`: run a stream of memory ops `(pc, is_store, addr, seq)` through a small timing model and count violations, false dependences and correct predictions.

The header fixes the SSID allocation order, the merge winner and the timing model so the tests are exact.

## How it works

1. At dispatch, a load looks up its SSID in the SSIT, then the LFST entry of that set. If the entry is valid, the load waits for that store.
2. At dispatch, a store looks up its SSID. If the set has an unissued store, the new store waits for it (stores in a set stay in order), and then it replaces it in the LFST.
3. When a store issues, it clears its set's LFST entry, but only if the entry still names it.
4. When a violation is detected, the load and the store are put in the same set.

A set can hold many loads and many stores. One store feeding several loads (a spilled register) and several stores feeding one load (an `if`/`else` that writes `x` on both paths) both fit.

## What the tests check

- Fresh tables are empty, and a store with no set touches nothing.
- The first violation creates set 0 for both instructions, and the load then waits for the store's next instance.
- A second load that conflicts with the same store joins its set.
- A second store joins the load's set, and stores in one set are ordered.
- Merging two sets moves only the instruction with the larger SSID.
- The LFST entry is cleared when its store issues, and not when an older instance issues.
- SSIT indexing, SSIT clearing and SSID wraparound.
- In the timing model: independent ops never wait, a store-to-load pair is learned after 1 violation, false dependences are counted, a load dispatched after its store issued does not wait, and the producer is the youngest older aliasing store.

## Constraints

- Every operation is O(1).
- No PC tags in the SSIT. Aliasing between PCs is part of the design.

## Edge cases to ask about

- What happens to the LFST on a pipeline flush? (The paper invalidates squashed stores' entries, or the whole LFST.)
- SSIDs wrap, so two unrelated sets can end up with the same ID. Is that a correctness problem or only a performance one?
- Store sets only grow. What does periodic SSIT clearing (every 1M cycles in the paper) fix, and what does it cost right after a clear?
- What if the load and store PCs alias in the SSIT?

## Follow-ups

1. Compare with the simpler policies: never wait (blind speculation), always wait for all older stores, and the Alpha 21264's wait table (one bit per load PC, cleared periodically). Where does each lose?
2. Add store-to-load forwarding prediction (memory renaming, or NoSQ). How does knowing the producing store let you skip the store queue search entirely?
3. A violation costs a flush. With a 15-cycle refill and 0.5 violations per 1000 instructions, how much IPC is lost on a 4-wide core retiring 2.5 IPC?
4. How would you size the SSIT and LFST for a 512-entry ROB with 192 loads and 114 stores in flight?

## Run

```
ctest --preset debug -L 16_store_sets
```
