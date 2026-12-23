#include "scheduler_select.hpp"

#include <gtest/gtest.h>

#include <bit>
#include <cstdint>
#include <random>
#include <vector>

using Idx = std::vector<unsigned>;

TEST(SchedulerSelect, NoneReady) {
    EXPECT_TRUE(select_oldest(0, 4).empty());
    EXPECT_EQ(ready_count(0), 0u);
}

TEST(SchedulerSelect, ZeroWidth) {
    EXPECT_TRUE(select_oldest(~0ull, 0).empty());
}

TEST(SchedulerSelect, PicksOldestFirst) {
    // Entries 1, 4, 5, 9, 40 ready. Pick 2 (e.g. two ALU ports on this scheduler).
    const std::uint64_t ready = (1ull << 1) | (1ull << 4) | (1ull << 5) | (1ull << 9) | (1ull << 40);
    EXPECT_EQ(select_oldest(ready, 2), (Idx{1, 4}));
    EXPECT_EQ(select_oldest(ready, 4), (Idx{1, 4, 5, 9}));
    EXPECT_EQ(ready_count(ready), 5u);
}

TEST(SchedulerSelect, NLargerThanReadyCount) {
    const std::uint64_t ready = (1ull << 3) | (1ull << 17) | (1ull << 62);
    EXPECT_EQ(select_oldest(ready, 6), (Idx{3, 17, 62}));
}

TEST(SchedulerSelect, AllReady) {
    EXPECT_EQ(select_oldest(~0ull, 6), (Idx{0, 1, 2, 3, 4, 5}));
    EXPECT_EQ(ready_count(~0ull), 64u);
    EXPECT_EQ(select_oldest(~0ull, 64).size(), 64u);
    EXPECT_EQ(select_oldest(~0ull, 64).back(), 63u);
}

TEST(SchedulerSelect, Bit63) {
    EXPECT_EQ(select_oldest(1ull << 63, 1), (Idx{63}));
    EXPECT_EQ(select_oldest((1ull << 63) | 1ull, 2), (Idx{0, 63}));
    EXPECT_EQ(ready_count(1ull << 63), 1u);
}

TEST(SchedulerSelect, RandomAgainstLinearScan) {
    std::mt19937_64 rng(2024);
    for (int iter = 0; iter < 10'000; ++iter) {
        const std::uint64_t ready = rng() & rng();  // ~25% density
        const unsigned n = static_cast<unsigned>(rng() % 9);
        Idx expect;
        for (unsigned i = 0; i < 64 && expect.size() < n; ++i)
            if (ready >> i & 1) expect.push_back(i);
        ASSERT_EQ(select_oldest(ready, n), expect) << std::hex << ready << " n=" << std::dec << n;
        ASSERT_EQ(ready_count(ready), static_cast<unsigned>(std::popcount(ready)));
    }
}
