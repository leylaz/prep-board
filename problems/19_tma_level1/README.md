# 19 Top-down (TMA) Level-1 calculator

## Problem

Write `tma_level1` in `tma.cpp`: take raw counter values for a region and return the Level-1 top-down breakdown from Yasin, "A Top-Down Method for Performance Analysis and Counters Architecture" (ISPASS 2014). The paper's machine is 4-wide. Generalize the width to `pipeline_width`, and the tests use a 6-wide machine.

Every issue slot in every cycle falls into exactly one of four categories.

| Category | Meaning | Formula (fraction of slots) |
|---|---|---|
| Frontend Bound | The back end could take a uop, but the front end delivered none | fetch_bubbles / slots |
| Bad Speculation | Slots spent on uops that never retire, plus slots lost recovering | (uops_issued − uops_retired + W × recovery_cycles) / slots |
| Retiring | Slots that issued a uop that retired | uops_retired / slots |
| Backend Bound | Everything else: the back end was full | 1 − (the other three) |

Here slots = W × cycles, and W is the pipeline width.

On Intel cores the inputs map to `IDQ_UOPS_NOT_DELIVERED.CORE`, `UOPS_ISSUED.ANY`, `UOPS_RETIRED.RETIRE_SLOTS` and `INT_MISC.RECOVERY_CYCLES`. Keep the function generic, since any core with the same four counts works.

## What the tests check

- An all-retiring run gives Retiring = 1, and an all-stalled run gives Backend Bound = 1.
- Two hand-computed examples (in the test file, with every step) to 1e-12.
- The four categories are each in [0, 1] and sum to 1 over 10,000 random valid inputs.
- Each invariant in `tma.hpp` is rejected with `std::invalid_argument`.

## Constraints

- Do the checks in integer arithmetic on the raw counts, before converting to `double`, so that rounding cannot hide a violation.
- No division by zero on any input.

## Edge cases to ask about

- Why is Backend Bound computed as the remainder and not measured? What happens to it when the other counters are noisy, or collected in different multiplexing groups?
- `uops_issued − uops_retired` counts wrongly speculated uops. What about uops that retire as part of a macro-fused or micro-fused pair, so that issued and retired count different units?
- A frontend bubble in a cycle where the back end was stalled anyway: which category gets it, and why does the counter's definition matter?
- What if the region is so short that one mispredict's recovery cycles dominate?

## Follow-ups

1. Level 2. Split Backend Bound into Memory Bound and Core Bound, and Frontend Bound into Latency and Bandwidth. Which extra counters do you need?
2. A workload shows Retiring = 0.35 on a 6-wide core. What is its IPC in uops per cycle? Is it slow?
3. Where would you count each category in a cycle-level simulator? Add the four counters to an issue stage model and check that they sum to W every cycle.
4. Compare with the Arm Neoverse top-down method (`STALL_SLOT_FRONTEND`, `STALL_SLOT_BACKEND`, `OP_SPEC`, `OP_RETIRED`). Which formulas carry over directly?

## Run

```
ctest --preset debug -L 19_tma_level1
```
