#include "tage.hpp"

#include <gtest/gtest.h>

#include <cstdint>
#include <deque>
#include <random>
#include <stdexcept>
#include <utility>
#include <vector>

namespace {

// Brute-force fold of the newest orig_len bits: XOR of h[i] << (i % comp_len).
std::uint32_t BruteFold(const std::deque<bool>& h, unsigned orig_len, unsigned comp_len) {
    std::uint32_t v = 0;
    for (unsigned i = 0; i < orig_len && i < h.size(); ++i)
        if (h[i]) v ^= std::uint32_t{1} << (i % comp_len);
    return v;
}

constexpr std::uint64_t kBranchA = 0x0000'0000'0040'1000;  // the early, random branch
constexpr std::uint64_t kBranchB = 0x0000'0000'0040'2000;  // repeats A's outcome 100 branches later

}  // namespace

// ---- FoldedHistory ----------------------------------------------------------

class FoldedVsBrute : public ::testing::TestWithParam<std::pair<unsigned, unsigned>> {};

TEST_P(FoldedVsBrute, MatchesAfterEveryUpdate) {
    const auto [orig, comp] = GetParam();
    FoldedHistory f(orig, comp);
    EXPECT_EQ(f.orig_len(), orig);
    EXPECT_EQ(f.comp_len(), comp);
    EXPECT_EQ(f.value(), 0u);
    std::deque<bool> h;  // h[0] newest
    std::mt19937_64 rng(orig * 131 + comp);
    for (int step = 0; step < 2000; ++step) {
        const bool b = rng() & 1;
        h.push_front(b);
        const bool outgoing = h.size() > orig ? h[orig] : false;
        f.update(b, outgoing);
        ASSERT_EQ(f.value(), BruteFold(h, orig, comp)) << "step " << step;
        ASSERT_LT(f.value(), std::uint32_t{1} << comp) << "value must fit in comp_len bits";
        if (h.size() > orig + 1) h.pop_back();
    }
}

// The index fold (10 bits) and the two tag folds (9 and 8 bits) for every history length,
// including the 5-bit history that is shorter than its fold.
INSTANTIATE_TEST_SUITE_P(TageLengths, FoldedVsBrute,
                         ::testing::Values(std::pair{5u, 10u}, std::pair{5u, 9u}, std::pair{5u, 8u},
                                           std::pair{15u, 10u}, std::pair{15u, 9u}, std::pair{15u, 8u},
                                           std::pair{44u, 10u}, std::pair{44u, 9u}, std::pair{44u, 8u},
                                           std::pair{130u, 10u}, std::pair{130u, 9u}, std::pair{130u, 8u},
                                           std::pair{130u, 1u}, std::pair{31u, 31u}));

TEST(FoldedHistory, RejectsBadLengths) {
    EXPECT_THROW(FoldedHistory(0, 8), std::invalid_argument);
    EXPECT_THROW(FoldedHistory(130, 0), std::invalid_argument);
    EXPECT_THROW(FoldedHistory(130, 32), std::invalid_argument);
}

// ---- Provider and allocation ------------------------------------------------

TEST(Tage, FreshPredictorUsesBase) {
    Tage t;
    EXPECT_EQ(t.provider(kBranchA), -1);
    EXPECT_FALSE(t.predict(kBranchA)) << "base counters start weakly not-taken";
    EXPECT_EQ(t.allocations(), 0u);
    EXPECT_EQ(t.useful_sum(), 0u);
}

TEST(Tage, FirstMispredictAllocates) {
    Tage t;
    ASSERT_FALSE(t.predict(kBranchA));
    t.update(kBranchA, true);  // wrong, provider is the base, every u is 0
    EXPECT_EQ(t.allocations(), 1u);
}

TEST(Tage, CorrectPredictionNeverAllocates) {
    Tage t;
    ASSERT_FALSE(t.predict(kBranchA));
    t.update(kBranchA, false);  // right
    EXPECT_EQ(t.allocations(), 0u);
}

TEST(Tage, AllocatesOnlyOnMispredict) {
    Tage t;
    std::mt19937_64 rng(13);
    std::uint64_t mispredicts = 0;
    for (int i = 0; i < 50000; ++i) {
        // 64 branches, each mostly biased one way, with some noise.
        const std::uint64_t pc = 0x40'0000 + 4 * (rng() % 64);
        const bool taken = ((pc >> 2) & 1) ? (rng() % 10 != 0) : (rng() % 10 == 0);
        const bool pred = t.predict(pc);
        const std::uint64_t before = t.allocations();
        t.update(pc, taken);
        const std::uint64_t added = t.allocations() - before;
        ASSERT_LE(added, 1u) << "at most one allocation per branch";
        if (added) {
            ASSERT_NE(pred, taken) << "allocated after a correct prediction at branch " << i;
        }
        mispredicts += pred != taken;
    }
    EXPECT_GT(t.allocations(), 0u);
    EXPECT_LT(t.allocations(), mispredicts + 1);
}

TEST(Tage, LongestTableTakesOverRepeatingHistory) {
    // A loop with trip count 20 needs more than 15 bits of history to see its exit coming.
    Tage t;
    std::vector<bool> trip(19, true);
    trip.push_back(false);
    for (int rep = 0; rep < 300; ++rep)
        for (bool b : trip) {
            (void)t.predict(0x40'3000);
            t.update(0x40'3000, b);
        }
    // Just before the exit, the 44- or 130-bit table must be providing.
    for (int i = 0; i < 19; ++i) {
        (void)t.predict(0x40'3000);
        t.update(0x40'3000, true);
    }
    EXPECT_GE(t.provider(0x40'3000), 2);
    EXPECT_FALSE(t.predict(0x40'3000)) << "should predict the loop exit";
}

// ---- Beating gshare ---------------------------------------------------------

TEST(Tage, BeatsGshareOnCorrelationHundredBranchesBack) {
    // Branch A is random. 99 always-taken branches follow (straight-line code with
    // distinct PCs), then branch B repeats A's outcome. Only a history of >= 100 bits
    // can see A from B, so gshare's 16 bits see a constant all-taken history.
    Tage tage;
    Gshare gshare(16, 16);  // problem 03's Day 1 configuration
    std::mt19937_64 rng(2026);
    std::uint64_t b_count = 0, tage_b_miss = 0, gshare_b_miss = 0;
    const int kIters = 2000;
    for (int it = 0; it < kIters; ++it) {
        const bool a = rng() & 1;
        auto step = [&](std::uint64_t pc, bool taken, bool measure) {
            const bool pt = tage.predict(pc);
            const bool pg = gshare.predict(pc);
            tage.update(pc, taken);
            gshare.update(pc, taken);
            if (measure) {
                ++b_count;
                tage_b_miss += pt != taken;
                gshare_b_miss += pg != taken;
            }
        };
        step(kBranchA, a, false);
        for (int f = 0; f < 99; ++f) step(0x50'0000 + 4 * f, true, false);
        step(kBranchB, a, it >= kIters / 2);  // measure B over the second half
    }
    const double tage_rate = static_cast<double>(tage_b_miss) / b_count;
    const double gshare_rate = static_cast<double>(gshare_b_miss) / b_count;
    EXPECT_GT(gshare_rate, 0.35) << "gshare cannot see 100 branches back";
    EXPECT_LT(tage_rate, 0.05) << "the 130-bit table should learn B from A";
}

// ---- Useful counters --------------------------------------------------------

TEST(Tage, UsefulCountersAgeToZero) {
    Tage t;
    std::mt19937_64 rng(5);
    for (int it = 0; it < 500; ++it) {
        const bool a = rng() & 1;
        (void)t.predict(kBranchA);
        t.update(kBranchA, a);
        for (int f = 0; f < 99; ++f) {
            (void)t.predict(0x50'0000 + 4 * f);
            t.update(0x50'0000 + 4 * f, true);
        }
        (void)t.predict(kBranchB);
        t.update(kBranchB, a);
    }
    ASSERT_GT(t.useful_sum(), 0u) << "entries that beat altpred must become useful";
    const std::uint64_t resets = t.useful_resets();
    t.age_useful();  // clear the high bits
    t.age_useful();  // clear the low bits
    EXPECT_EQ(t.useful_sum(), 0u);
    EXPECT_EQ(t.useful_resets(), resets + 2);
}

TEST(Tage, AgingIsPeriodic) {
    Tage t;
    for (std::uint64_t i = 0; i < TageConfig::kUResetPeriod; ++i) {
        (void)t.predict(0x40'4000);
        t.update(0x40'4000, true);
    }
    EXPECT_EQ(t.useful_resets(), 1u);
    for (std::uint64_t i = 0; i < TageConfig::kUResetPeriod - 1; ++i) {
        (void)t.predict(0x40'4000);
        t.update(0x40'4000, true);
    }
    EXPECT_EQ(t.useful_resets(), 1u);
    (void)t.predict(0x40'4000);
    t.update(0x40'4000, true);
    EXPECT_EQ(t.useful_resets(), 2u);
}

// ---- Through the trace runner -------------------------------------------------

TEST(Tage, RunsThroughTraceRunner) {
    std::vector<BranchRecord> trace;
    std::mt19937_64 rng(77);
    for (int it = 0; it < 1000; ++it) {
        const bool a = rng() & 1;
        trace.push_back({kBranchA, a});
        for (int f = 0; f < 99; ++f) trace.push_back({0x50'0000 + 4u * f, true});
        trace.push_back({kBranchB, a});
    }
    Tage tage;
    Gshare gshare(16, 16);
    const std::uint64_t instructions = trace.size() * 5;
    const TraceReport rt = run_trace(tage, trace, instructions);
    const TraceReport rg = run_trace(gshare, trace, instructions);
    EXPECT_EQ(rt.branches, trace.size());
    EXPECT_LT(rt.mpki, rg.mpki);
}
