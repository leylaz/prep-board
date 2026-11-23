#include "branch_predictor.hpp"

#include <gtest/gtest.h>

#include <cstdint>
#include <stdexcept>
#include <vector>

namespace {

constexpr std::uint64_t kLoopPc = 0x0000'0001'0000'4A10;
constexpr std::uint64_t kAltPc = 0x0000'0001'0000'4A28;

std::vector<BranchRecord> repeat_pattern(std::uint64_t pc, const std::vector<bool>& pattern, int reps) {
    std::vector<BranchRecord> t;
    for (int r = 0; r < reps; ++r)
        for (bool b : pattern) t.push_back({pc, b});
    return t;
}

}  // namespace

// ---- Bimodal ----------------------------------------------------------------

TEST(Bimodal, AlwaysTakenLoopMissesOnce) {
    Bimodal p(12);  // 4096 counters
    auto r = simulate(p, repeat_pattern(kLoopPc, {true}, 1000));
    EXPECT_EQ(r.branches, 1000u);
    EXPECT_EQ(r.mispredictions, 1u);  // weakly not-taken -> wrong once, then taken
}

TEST(Bimodal, CounterSaturates) {
    Bimodal p(12);
    EXPECT_EQ(p.counter(kLoopPc), 1);
    EXPECT_FALSE(p.predict(kLoopPc));
    for (int i = 0; i < 10; ++i) p.update(kLoopPc, true);
    EXPECT_EQ(p.counter(kLoopPc), 3);
    p.update(kLoopPc, false);
    EXPECT_EQ(p.counter(kLoopPc), 2);
    EXPECT_TRUE(p.predict(kLoopPc));  // hysteresis: one not-taken doesn't flip it
    for (int i = 0; i < 10; ++i) p.update(kLoopPc, false);
    EXPECT_EQ(p.counter(kLoopPc), 0);
    EXPECT_FALSE(p.predict(kLoopPc));
}

TEST(Bimodal, LowPcBitsIgnored) {
    Bimodal p(12);
    for (int i = 0; i < 4; ++i) p.update(0x1000, true);
    EXPECT_EQ(p.counter(0x1000), 3);
    EXPECT_EQ(p.counter(0x1004), 1);  // next instruction, different counter
}

TEST(Bimodal, AlternatingPatternDefeatsBimodal) {
    Bimodal p(12);
    auto r = simulate(p, repeat_pattern(kAltPc, {true, false}, 500));
    EXPECT_GE(r.mispredictions, 900u);
}

TEST(Bimodal, LoopExitMissesOncePerTrip) {
    // 4-iteration inner loop: T T T N.
    Bimodal p(12);
    auto r = simulate(p, repeat_pattern(kLoopPc, {true, true, true, false}, 1000));
    EXPECT_NEAR(static_cast<double>(r.mispredictions) / r.branches, 0.25, 0.01);
}

// ---- Gshare -----------------------------------------------------------------

TEST(Gshare, LearnsAlternatingPattern) {
    Gshare p(12, 8);
    auto r = simulate(p, repeat_pattern(kAltPc, {true, false}, 500));
    EXPECT_LE(r.mispredictions, 20u);
}

TEST(Gshare, LearnsShortLoopExit) {
    Gshare p(12, 8);
    auto r = simulate(p, repeat_pattern(kLoopPc, {true, true, true, false}, 1000));
    EXPECT_LE(r.mispredictions, 30u);
}

TEST(Gshare, AlwaysTakenLoop) {
    Gshare p(12, 8);
    auto r = simulate(p, repeat_pattern(kLoopPc, {true}, 1000));
    // Each of the first 8 histories is new, so up to one miss per warm-up step.
    EXPECT_LE(r.mispredictions, 9u);
}

// ---- MPKI -------------------------------------------------------------------

TEST(Mpki, Arithmetic) {
    EXPECT_NEAR(mpki(500, 1'000'000), 0.5, 1e-12);
    EXPECT_NEAR(mpki(12'345, 2'500'000), 4.938, 1e-12);
    EXPECT_NEAR(mpki(0, 1'000), 0.0, 1e-12);
    // 100M-instruction SimPoint with 1.7M mispredictions.
    EXPECT_NEAR(mpki(1'700'000, 100'000'000), 17.0, 1e-12);
}

TEST(Mpki, ZeroInstructionsRejected) {
    EXPECT_THROW(mpki(1, 0), std::invalid_argument);
}

TEST(Mpki, FromSimulation) {
    // 1000 branches inside 6000 instructions (1 branch per 6 instructions).
    Bimodal p(12);
    auto r = simulate(p, repeat_pattern(kLoopPc, {true, true, true, false}, 250));
    EXPECT_NEAR(mpki(r.mispredictions, 6'000), r.mispredictions / 6.0, 1e-12);
}

// ---- TageLite (extension) ---------------------------------------------------

TEST(TageLite, AlwaysTaken) {
    TageLite p(12, 10, 8, 16);
    auto r = simulate(p, repeat_pattern(kLoopPc, {true}, 1000));
    EXPECT_LE(r.mispredictions, 3u);
}

TEST(TageLite, LearnsAlternatingPattern) {
    TageLite p(12, 10, 8, 16);
    auto r = simulate(p, repeat_pattern(kAltPc, {true, false}, 500));
    EXPECT_LE(r.mispredictions, 30u);
}

TEST(TageLite, LearnsLongerLoopThanBimodal) {
    // 12-iteration loop: bimodal misses every exit, history-based prediction shouldn't.
    std::vector<bool> trip(11, true);
    trip.push_back(false);
    auto trace = repeat_pattern(kLoopPc, trip, 500);
    Bimodal b(12);
    TageLite t(12, 10, 8, 16);
    auto rb = simulate(b, trace);
    auto rt = simulate(t, trace);
    EXPECT_GE(rb.mispredictions, 490u);
    EXPECT_LE(rt.mispredictions, 60u);
}
