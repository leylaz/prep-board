#pragma once

// Simplified TAGE (Seznec and Michaud, "A case for (partially) TAgged GEometric history
// length branch prediction", JILP 2006). Uses the Predictor interface from problem 03.
#include "branch_predictor.hpp"

#include <array>
#include <cstdint>

// ---- Folded history ---------------------------------------------------------

// Compresses the newest orig_len bits of global history into comp_len bits, so that
//
//   value() == XOR over i in [0, orig_len) of (h[i] << (i % comp_len))
//
// where h[0] is the newest outcome (1 = taken) and h[i] is the outcome i branches older.
// update() must be O(1): no loop over orig_len.
// Throws std::invalid_argument unless orig_len >= 1 and 1 <= comp_len <= 31.
class FoldedHistory {
public:
    FoldedHistory(unsigned orig_len, unsigned comp_len);

    // Call once per branch, after the new outcome entered the global history.
    //   newest   = h[0], the outcome just shifted in.
    //   outgoing = h[orig_len], the bit that just left the orig_len-bit window
    //              (0 while the history holds orig_len outcomes or fewer).
    void update(bool newest, bool outgoing);

    std::uint32_t value() const;
    unsigned orig_len() const;
    unsigned comp_len() const;

private:
    // TODO: your data members.
};

// ---- TAGE -------------------------------------------------------------------

// Fixed configuration. Tagged tables are numbered 0..3, shortest history first.
struct TageConfig {
    static constexpr unsigned kBaseIndexBits = 14;  // bimodal base: 2^14 2-bit counters
    static constexpr unsigned kNumTables = 4;
    static constexpr std::array<unsigned, kNumTables> kHistLen = {5, 15, 44, 130};
    static constexpr unsigned kIndexBits = 10;  // 1K entries per tagged table
    static constexpr unsigned kTagBits = 9;
    static constexpr int kCtrMin = -4;  // 3-bit signed prediction counter, predict taken iff >= 0
    static constexpr int kCtrMax = 3;
    static constexpr unsigned kUMax = 3;                         // 2-bit useful counter
    static constexpr std::uint64_t kUResetPeriod = 1ull << 18;   // branches between aging steps
};

// Conventions (what the tests check):
//   - The base predictor follows problem 03's Bimodal conventions (counters start at 1,
//     PC low 2 bits dropped). Reusing a Bimodal(14) member is fine.
//   - predict(pc) is const and must not change any state. update(pc, taken) is called
//     right after predict(pc) for the same branch, recomputes what it needs, trains,
//     and then shifts `taken` into the global history and every folded register.
//   - Provider = the longest-history table with a tag hit, or the base if none.
//     Altpred = the next-longest hit below the provider, or the base.
//     You may use altpred instead of a newly allocated, weak provider entry
//     (Seznec's USE_ALT_ON_NA). Your choice, but document it.
//   - Allocation happens only when the overall prediction was wrong and the provider
//     is not table 3. Allocate at most one entry, in a table longer than the provider,
//     whose u == 0. If no candidate has u == 0, decrement u of every candidate instead.
//     A new entry gets the branch's tag, a weak counter in the direction of the
//     outcome (0 for taken, -1 for not-taken) and u = 0.
//   - Useful counters: when the provider and altpred disagree, increment the provider's
//     u if the provider was right, decrement it if it was wrong (saturating 0..kUMax).
//   - Aging: every kUResetPeriod calls to update(), call age_useful(). Alternate between
//     clearing the high bit and the low bit of every u counter, high bit first.
class Tage : public Predictor {
public:
    Tage();
    bool predict(std::uint64_t pc) const override;
    void update(std::uint64_t pc, bool taken) override;

    // ---- Introspection, for tests ----
    // Table (0..3) that provides the prediction for pc right now, or -1 for the base.
    int provider(std::uint64_t pc) const;
    // Entries allocated since construction.
    std::uint64_t allocations() const;
    // Sum of every useful counter in all four tables.
    std::uint64_t useful_sum() const;
    // One aging step (see above). update() calls it every kUResetPeriod branches.
    void age_useful();
    // Aging steps so far, automatic and manual.
    std::uint64_t useful_resets() const;

private:
    // TODO: your data members (base table, four tagged tables, global history of at
    // least 131 bits, and folded registers for the index and the two tag hashes).
};
