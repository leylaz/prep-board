#include "tma.hpp"

#include <gtest/gtest.h>

#include <cstdint>
#include <random>
#include <stdexcept>

namespace {

constexpr unsigned kWidth = 6;

TmaCounters Make(std::uint64_t cycles, std::uint64_t fetch_bubbles, std::uint64_t issued, std::uint64_t retired,
                 std::uint64_t recovery) {
    TmaCounters c;
    c.pipeline_width = kWidth;
    c.slots = kWidth * cycles;
    c.fetch_bubbles = fetch_bubbles;
    c.uops_issued = issued;
    c.uops_retired = retired;
    c.recovery_cycles = recovery;
    return c;
}

double Sum(const TmaLevel1& r) { return r.frontend_bound + r.bad_speculation + r.retiring + r.backend_bound; }

}  // namespace

TEST(Tma, AllRetiring) {
    // Every slot of every cycle retires a uop: IPC of 6 uops per cycle, nothing wasted.
    const auto r = tma_level1(Make(1'000'000, 0, 6'000'000, 6'000'000, 0));
    EXPECT_DOUBLE_EQ(r.retiring, 1.0);
    EXPECT_DOUBLE_EQ(r.frontend_bound, 0.0);
    EXPECT_DOUBLE_EQ(r.bad_speculation, 0.0);
    EXPECT_DOUBLE_EQ(r.backend_bound, 0.0);
}

TEST(Tma, AllBackendBound) {
    // Nothing issues and the front end is not to blame: the back end is full.
    const auto r = tma_level1(Make(1'000'000, 0, 0, 0, 0));
    EXPECT_DOUBLE_EQ(r.backend_bound, 1.0);
}

TEST(Tma, HandComputedExample) {
    // 2,500,000 cycles on a 6-wide machine: slots = 15,000,000.
    //   Frontend Bound  = 1,872,000 / 15,000,000                              = 0.1248
    //   Bad Speculation = (9,450,000 − 8,910,000 + 6 × 41,000) / 15,000,000
    //                   = (540,000 + 246,000) / 15,000,000                    = 0.0524
    //   Retiring        = 8,910,000 / 15,000,000                              = 0.594
    //   Backend Bound   = 1 − 0.1248 − 0.0524 − 0.594                         = 0.2288
    const auto r = tma_level1(Make(2'500'000, 1'872'000, 9'450'000, 8'910'000, 41'000));
    EXPECT_NEAR(r.frontend_bound, 0.1248, 1e-12);
    EXPECT_NEAR(r.bad_speculation, 0.0524, 1e-12);
    EXPECT_NEAR(r.retiring, 0.594, 1e-12);
    EXPECT_NEAR(r.backend_bound, 0.2288, 1e-12);
}

TEST(Tma, SecondHandComputedExample) {
    // 1,000,000 cycles: slots = 6,000,000.
    //   FE  = 900,000 / 6,000,000                              = 0.15
    //   BS  = (4,500,000 − 3,900,000 + 6 × 50,000) / 6,000,000 = 0.15
    //   RET = 3,900,000 / 6,000,000                            = 0.65
    //   BE  = 1 − 0.15 − 0.15 − 0.65                           = 0.05
    const auto r = tma_level1(Make(1'000'000, 900'000, 4'500'000, 3'900'000, 50'000));
    EXPECT_NEAR(r.frontend_bound, 0.15, 1e-12);
    EXPECT_NEAR(r.bad_speculation, 0.15, 1e-12);
    EXPECT_NEAR(r.retiring, 0.65, 1e-12);
    EXPECT_NEAR(r.backend_bound, 0.05, 1e-12);
}

TEST(Tma, CategoriesSumToOne) {
    std::mt19937_64 rng(2014);
    int valid = 0;
    for (int i = 0; i < 10000; ++i) {
        const std::uint64_t cycles = 1 + rng() % 10'000'000;
        const std::uint64_t slots = kWidth * cycles;
        const std::uint64_t issued = rng() % (slots + 1);
        const std::uint64_t retired = issued ? rng() % (issued + 1) : 0;
        const std::uint64_t recovery = rng() % (cycles / 10 + 1);
        const std::uint64_t used = issued + kWidth * recovery;
        if (used > slots) continue;
        const std::uint64_t fetch = rng() % (slots - used + 1);
        const auto r = tma_level1(Make(cycles, fetch, issued, retired, recovery));
        ++valid;
        ASSERT_NEAR(Sum(r), 1.0, 1e-9) << "case " << i;
        for (double x : {r.frontend_bound, r.bad_speculation, r.retiring, r.backend_bound}) {
            ASSERT_GE(x, -1e-12) << "case " << i;
            ASSERT_LE(x, 1.0 + 1e-12) << "case " << i;
        }
    }
    EXPECT_GT(valid, 5000);
}

TEST(Tma, RejectsInvariantViolations) {
    const TmaCounters ok = Make(1'000'000, 900'000, 4'500'000, 3'900'000, 50'000);
    ASSERT_NO_THROW(tma_level1(ok));

    auto bad = ok;
    bad.uops_retired = bad.uops_issued + 1;  // retired more than issued
    EXPECT_THROW(tma_level1(bad), std::invalid_argument);

    bad = ok;
    bad.pipeline_width = 0;
    EXPECT_THROW(tma_level1(bad), std::invalid_argument);

    bad = ok;
    bad.slots = 0;
    EXPECT_THROW(tma_level1(bad), std::invalid_argument);

    bad = ok;
    bad.slots += 1;  // not a whole number of cycles
    EXPECT_THROW(tma_level1(bad), std::invalid_argument);

    bad = ok;
    bad.uops_issued = bad.slots + 6;
    bad.uops_retired = 0;
    EXPECT_THROW(tma_level1(bad), std::invalid_argument);

    bad = ok;
    bad.fetch_bubbles = bad.slots + 1;
    EXPECT_THROW(tma_level1(bad), std::invalid_argument);

    bad = ok;
    bad.recovery_cycles = 1'000'001;  // more than the 1,000,000 cycles
    EXPECT_THROW(tma_level1(bad), std::invalid_argument);

    bad = ok;
    bad.fetch_bubbles = 1'300'000;  // FE 0.2167 + BS 0.15 + RET 0.65 > 1
    EXPECT_THROW(tma_level1(bad), std::invalid_argument);
}
