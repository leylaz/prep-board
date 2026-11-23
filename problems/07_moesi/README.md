# 07 MOESI

## Problem

Implement the MOESI cache coherence protocol for one line in one private cache as a pure function:

```
transition(state, event, others_have_copy) -> { next state, actions }
```

- States: M, O, E, S, I.
- Events: local read, local write, remote read (BusRd), remote write or invalidate (BusRdX), eviction.
- Actions: issue BusRd, issue BusRdX, issue an upgrade (invalidate the other copies), send data to the requester, write back to memory.

The test file holds the full expected table. Try to write your own table before you open it.

## Conventions

These choices vary between textbooks and real implementations, so they are fixed here:

- `others_have_copy` is the snoop "shared" response. It only matters for a local read that misses (I).
- Only a dirty owner (M or O) supplies data on remote requests. For clean lines, memory supplies the data.
- A local write to a line that is already present but shared uses an upgrade, not a BusRdX.
- Clean evictions are silent.

## Constraints

- O(1) per call. Any representation works: a switch, a 2-D table, or something else.
- No global state.

## Edge cases to ask about

- What does the O state save compared with MESI, and where does the up-to-date data live while a line is in O here and S elsewhere?
- What happens if the owner (O) evicts while other caches hold S copies? Who has the dirty data now?
- Can a remote BusRdX hit a line in O or S in this cache while another cache already holds it in M? (It can't in a correct system. Explain why.)

## Follow-ups

1. Add the MESIF F state, or Arm CHI's UniqueDirty/SharedDirty naming. How do they map onto MOESI?
2. Snooping doesn't scale past a few dozen cores. With a directory, which of these transitions become explicit messages, and what new transient states do you need?

## Run

```
ctest --preset debug -L 07_moesi
```
