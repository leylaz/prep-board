#pragma once

// Top-down microarchitecture analysis, Level 1 (Yasin, "A Top-Down Method for Performance
// Analysis and Counters Architecture", ISPASS 2014).

#include <cstdint>

// Raw counts for one measured region. A "slot" is one issue opportunity: one of
// pipeline_width positions at the issue (allocation) stage in one core cycle.
struct TmaCounters {
    std::uint64_t slots = 0;            // pipeline_width × core cycles
    std::uint64_t uops_issued = 0;      // uops the front end delivered and the back end accepted
    std::uint64_t uops_retired = 0;     // retire slots used
    std::uint64_t fetch_bubbles = 0;    // slots where the back end could accept a uop but the front end delivered none
    std::uint64_t recovery_cycles = 0;  // cycles issue was stalled recovering from a mispredict or machine clear
    unsigned pipeline_width = 0;        // issue width, 6 in the tests
};

// Each value is a fraction of all slots, and the four sum to 1.
struct TmaLevel1 {
    double frontend_bound = 0.0;
    double bad_speculation = 0.0;
    double retiring = 0.0;
    double backend_bound = 0.0;
};

// Compute the Level-1 breakdown with Yasin's formulas, generalized to pipeline_width.
//
// Throws std::invalid_argument if the counts cannot come from a real run:
//   - pipeline_width == 0, or slots == 0, or slots is not a multiple of pipeline_width
//   - uops_retired > uops_issued (retiring a uop requires issuing it)
//   - uops_issued > slots, or fetch_bubbles > slots
//   - recovery_cycles > slots / pipeline_width (more recovery cycles than cycles)
//   - the first three categories add up to more than all slots (Backend Bound < 0)
TmaLevel1 tma_level1(const TmaCounters& c);
