# 17 Banked L1D conflict model

## Problem

Multi-ported SRAM is expensive: every extra read port adds a wordline and a bitline pair to every cell. Instead, an L1D that serves several loads per cycle is usually split into banks of single-ported SRAM. Two loads in one cycle are fine if they read different banks, and one of them waits if they collide (a bank conflict).

Model a 48 KiB, 12-way L1D with 64 B lines (64 sets) split into 8 banks, in `banked_l1d.hpp`.

1. `set_of` and `bank_of`: the set index and the bank index, under two bank-index functions.
   - **Plain**: bank = addr[8:6], so line i goes to bank i mod 8.
   - **XOR**: bank = addr[8:6] ⊕ addr[11:9] ⊕ addr[14:12].
2. `arbitrate`: one cycle. Up to 3 loads arrive oldest first, and each bank grants one line read, oldest first.
3. `simulate_banks`: feed a stream of load addresses through the banks, keeping refused loads in their slots for the next cycle, and report conflict rate and average loads completed per cycle.

This models bank conflicts only. Every load is assumed to hit, and tags, ways and misses are out of scope.

## Decide: do two loads to the same line conflict?

`BankConfig::same_line_merges` selects the behavior, and the tests cover both. Before you implement it, write down which default you would build and why. The two options are:

- **Merge.** The bank reads the 64 B line once and each load's port picks its bytes. This needs a comparator on the line address between ports and a wide read (a full line per bank access), but it is cheap when the banks are line-interleaved, and it makes the most common pattern, walking through an array, run at full width.
- **Conflict.** Each port gets its own bank access. Simpler, and the natural choice when banks are interleaved by 8 B word within a line instead of by line.

My choice and why: _(fill in)_

## What the tests check

- 64 sets, and both bank functions, including bits the XOR hash ignores.
- Loads to different banks all complete, a same-bank different-line pair conflicts, and the oldest load wins.
- Same-line loads complete together with merging and conflict without it.
- A sequential line stream runs at 3 loads per cycle with no conflicts.
- A stride-512 B stream (8 lines) hits one bank under the plain hash, giving 1 load per cycle, and spreads out under the XOR hash, giving over 2.8 per cycle.
- A random stream gives between 2.0 and 2.8 loads per cycle under both hashes, and the two hashes are within 0.1 of each other.

## Constraints

- `arbitrate` is O(load_ports²) or better.
- `simulate_banks` is O(stream length × load_ports).

## Edge cases to ask about

- Which bits does each hash use, and which address bits must the hash avoid so that the bank is known before the TLB lookup finishes? (With 4 KiB pages, bits [11:0] are untranslated. The XOR hash above uses bits 12 to 14, which come from the physical page number.)
- Does a refused load keep its slot (as modeled here), or go back to the scheduler to replay? Which costs more?
- Is a store's write to the data array also a bank access that competes with loads?
- What does a load that crosses a line boundary need?

## Follow-ups

1. Compute P(no conflict) for 2, 3 and 4 random loads on 8 and 16 banks. When is a 16-bank design worth its wiring?
2. A real stride that defeats the XOR hash: find one, and explain why every linear hash has some.
3. Model 8 B word interleaving within a line (bank = addr[5:3]). Which patterns get better and which get worse?
4. Add stores: 2 store ports that write at commit, and give loads priority. What happens to store drain bandwidth under a load-heavy stream?

## Run

```
ctest --preset debug -L 17_banked_l1d
```
