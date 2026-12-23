#include "latency_bench.h"

#include <gtest/gtest.h>

#include <cstddef>
#include <vector>

namespace {

// True if following next[] from 0 visits every index exactly once and returns to 0 after n steps.
::testing::AssertionResult IsSingleCycle(const std::vector<std::size_t>& next) {
    const std::size_t n = next.size();
    std::vector<bool> seen(n, false);
    std::size_t cur = 0;
    for (std::size_t step = 0; step < n; ++step) {
        if (next[cur] >= n) return ::testing::AssertionFailure() << "next[" << cur << "] out of range";
        if (seen[cur]) return ::testing::AssertionFailure() << "index " << cur << " revisited at step " << step;
        seen[cur] = true;
        cur = next[cur];
    }
    if (cur != 0) return ::testing::AssertionFailure() << "did not return to 0 after n steps";
    return ::testing::AssertionSuccess();
}

}  // namespace

class SattoloSizes : public ::testing::TestWithParam<std::size_t> {};

TEST_P(SattoloSizes, SingleCycleVisitsEveryElement) {
    const std::size_t n = GetParam();
    std::vector<std::size_t> next(n, n);  // poison with an out-of-range value
    ASSERT_EQ(sattolo_cycle(next.data(), n, 42), 0) << "sattolo_cycle not implemented or failed";
    EXPECT_TRUE(IsSingleCycle(next));
}

// 2 MiB / 64 B = 32768 lines, 512 MiB / 64 B = 8M lines.
INSTANTIATE_TEST_SUITE_P(Sizes, SattoloSizes,
                         ::testing::Values(1, 2, 3, 64, 1000, 32'768, std::size_t{8} << 20));

TEST(Sattolo, NoFixedPointsForNAboveOne) {
    std::vector<std::size_t> next(4096);
    ASSERT_EQ(sattolo_cycle(next.data(), next.size(), 7), 0) << "sattolo_cycle not implemented or failed";
    for (std::size_t i = 0; i < next.size(); ++i) ASSERT_NE(next[i], i);
}

TEST(Sattolo, Deterministic) {
    std::vector<std::size_t> a(1000), b(1000);
    ASSERT_EQ(sattolo_cycle(a.data(), a.size(), 123), 0) << "sattolo_cycle not implemented or failed";
    ASSERT_EQ(sattolo_cycle(b.data(), b.size(), 123), 0);
    EXPECT_EQ(a, b);
}

TEST(Sattolo, DifferentSeedsDiffer) {
    std::vector<std::size_t> a(1000), b(1000);
    ASSERT_EQ(sattolo_cycle(a.data(), a.size(), 1), 0) << "sattolo_cycle not implemented or failed";
    ASSERT_EQ(sattolo_cycle(b.data(), b.size(), 2), 0);
    EXPECT_NE(a, b);
}

TEST(Sattolo, RejectsBadArguments) {
    std::size_t one = 0;
    ASSERT_EQ(sattolo_cycle(&one, 1, 1), 0) << "sattolo_cycle not implemented or failed";
    EXPECT_EQ(sattolo_cycle(nullptr, 10, 1), -1);
    EXPECT_EQ(sattolo_cycle(&one, 0, 1), -1);
}
