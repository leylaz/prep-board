#include "branch_predictor.hpp"

#include <gtest/gtest.h>

#include <cstdint>
#include <sstream>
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

// ---- Day 1 configurations: 2^14-entry bimodal, gshare with 16 bits of history -----

TEST(Day1Config, BimodalCounterSaturates) {
    Bimodal p(14);
    EXPECT_EQ(p.counter(kLoopPc), 1);
    for (int i = 0; i < 5; ++i) p.update(kLoopPc, true);
    EXPECT_EQ(p.counter(kLoopPc), 3) << "must stop at 3, not wrap to 0";
    for (int i = 0; i < 5; ++i) p.update(kLoopPc, false);
    EXPECT_EQ(p.counter(kLoopPc), 0) << "must stop at 0, not wrap to 3";
}

TEST(Day1Config, BimodalIndexUses14PcBits) {
    // Two PCs 2^16 bytes apart share the low 14 index bits (after dropping 2), so they alias.
    // Two PCs 2^15 bytes apart differ in index bit 13, so they don't.
    Bimodal p(14);
    for (int i = 0; i < 3; ++i) p.update(0x10000, true);
    EXPECT_EQ(p.counter(0x10000 + (1u << 16)), 3);
    EXPECT_EQ(p.counter(0x10000 + (1u << 15)), 1);
}

TEST(Day1Config, AlwaysTaken) {
    auto trace = repeat_pattern(kLoopPc, {true}, 1000);
    Bimodal b(14);
    Gshare g(16, 16);
    EXPECT_EQ(simulate(b, trace).mispredictions, 1u);
    // Each history 0, 1, 0b11, ..., 0xFFFF is seen for the first time once: 17 cold counters.
    EXPECT_LE(simulate(g, trace).mispredictions, 17u);
}

TEST(Day1Config, AlternatingGshareLearnsBimodalDoesNot) {
    auto trace = repeat_pattern(kAltPc, {true, false}, 500);
    Bimodal b(14);
    Gshare g(16, 16);
    EXPECT_EQ(simulate(b, trace).mispredictions, 1000u) << "a counter starting at 1 misses every T/N alternation";
    EXPECT_LE(simulate(g, trace).mispredictions, 30u);
}

TEST(Day1Config, LoopTripCount8) {
    // for (i = 0; i < 8; ++i): the backward branch is taken 7 times, then falls through.
    std::vector<bool> trip(7, true);
    trip.push_back(false);
    auto trace = repeat_pattern(kLoopPc, trip, 1000);
    Bimodal b(14);
    Gshare g(16, 16);
    const auto rb = simulate(b, trace);
    const auto rg = simulate(g, trace);
    // One miss on the first taken, then one per loop exit.
    EXPECT_EQ(rb.mispredictions, 1001u);
    // 16 bits of history hold two full trips, so each of the 8 positions gets its own counter.
    EXPECT_LE(rg.mispredictions, 30u);
}

// ---- Trace runner -----------------------------------------------------------

TEST(TraceRunner, ParsesFormats) {
    std::istringstream in(
        "# pc outcome\n"
        "0x400a10 1\n"
        "\n"
        "400a14 T\n"
        "  0x400A18\t0\n"
        "   # indented comment\n"
        "0X400a1c N\n");
    const auto t = read_trace(in);
    ASSERT_EQ(t.size(), 4u);
    EXPECT_EQ(t[0].pc, 0x400a10u);
    EXPECT_TRUE(t[0].taken);
    EXPECT_EQ(t[1].pc, 0x400a14u);
    EXPECT_TRUE(t[1].taken);
    EXPECT_EQ(t[2].pc, 0x400a18u);
    EXPECT_FALSE(t[2].taken);
    EXPECT_EQ(t[3].pc, 0x400a1cu);
    EXPECT_FALSE(t[3].taken);
}

TEST(TraceRunner, RejectsMalformedLines) {
    for (const char* bad : {"0x400a10\n", "0x400a10 2\n", "zz 1\n", "0x400a10 1 extra\n", "0x400a10 taken\n"}) {
        std::istringstream in(std::string("0x1000 1\n") + bad);
        EXPECT_THROW(read_trace(in), std::invalid_argument) << "line: " << bad;
    }
}

TEST(TraceRunner, ReportsAccuracyAndMpki) {
    std::vector<bool> trip(7, true);
    trip.push_back(false);
    auto trace = repeat_pattern(kLoopPc, trip, 1000);  // 8000 branches
    // Loop body of 4 instructions plus the branch: 5 instructions per branch.
    const std::uint64_t instructions = 40'000;
    Bimodal p(14);
    const TraceReport r = run_trace(p, trace, instructions);
    EXPECT_EQ(r.branches, 8000u);
    EXPECT_EQ(r.mispredictions, 1001u);
    EXPECT_NEAR(r.accuracy, 6999.0 / 8000.0, 1e-12);
    EXPECT_NEAR(r.mpki, 1001.0 * 1000.0 / 40'000.0, 1e-12);
}

TEST(TraceRunner, RejectsZeroInstructionsAndEmptyTrace) {
    Bimodal p(14);
    EXPECT_THROW(run_trace(p, repeat_pattern(kLoopPc, {true}, 10), 0), std::invalid_argument);
    EXPECT_THROW(run_trace(p, {}, 1000), std::invalid_argument);
}
