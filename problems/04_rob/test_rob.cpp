#include "rob.hpp"

#include <gtest/gtest.h>

#include <cstdint>
#include <optional>
#include <vector>

using Tags = std::vector<std::uint64_t>;

namespace {
constexpr std::size_t kRetireWidth = 8;  // Golden Cove style: 8 retires per cycle
}

TEST(ROB, StartsEmpty) {
    ReorderBuffer rob(512);
    EXPECT_TRUE(rob.empty());
    EXPECT_FALSE(rob.full());
    EXPECT_EQ(rob.size(), 0u);
    EXPECT_EQ(rob.capacity(), 512u);
    EXPECT_TRUE(rob.retire(kRetireWidth).empty());
}

TEST(ROB, AllocatesSequentialSlots) {
    ReorderBuffer rob(8);
    for (std::size_t i = 0; i < 8; ++i) EXPECT_EQ(rob.allocate(100 + i), i);
    EXPECT_EQ(rob.head(), 0u);
}

TEST(ROB, AllocateFailsWhenFull) {
    ReorderBuffer rob(320);  // Zen 4 ROB size
    for (std::uint64_t i = 0; i < 320; ++i) ASSERT_TRUE(rob.allocate(i).has_value());
    EXPECT_TRUE(rob.full());
    EXPECT_EQ(rob.allocate(999), std::nullopt);
    EXPECT_EQ(rob.size(), 320u);
}

TEST(ROB, RetiresInOrderOnlyCompletedPrefix) {
    ReorderBuffer rob(8);
    for (std::uint64_t t = 0; t < 5; ++t) rob.allocate(t);
    rob.complete(1);
    rob.complete(2);
    EXPECT_TRUE(rob.retire(kRetireWidth).empty());  // head (slot 0) not complete
    rob.complete(0);
    rob.complete(4);
    EXPECT_EQ(rob.retire(kRetireWidth), (Tags{0, 1, 2}));  // stops at slot 3
    EXPECT_EQ(rob.head(), 3u);
    rob.complete(3);
    EXPECT_EQ(rob.retire(kRetireWidth), (Tags{3, 4}));
    EXPECT_TRUE(rob.empty());
}

TEST(ROB, RetireWidthLimitsPerCycle) {
    ReorderBuffer rob(512);
    for (std::uint64_t t = 0; t < 20; ++t) rob.complete(*rob.allocate(t));
    EXPECT_EQ(rob.retire(kRetireWidth).size(), 8u);
    EXPECT_EQ(rob.retire(kRetireWidth).size(), 8u);
    EXPECT_EQ(rob.retire(kRetireWidth), (Tags{16, 17, 18, 19}));
    EXPECT_TRUE(rob.empty());
}

TEST(ROB, WrapsAround) {
    ReorderBuffer rob(512);  // Golden Cove ROB size
    std::uint64_t next = 0;
    for (int i = 0; i < 512; ++i) rob.allocate(next++);
    for (std::size_t s = 0; s < 300; ++s) rob.complete(s);
    std::uint64_t expect = 0;
    while (true) {
        auto r = rob.retire(kRetireWidth);
        if (r.empty()) break;
        for (auto t : r) ASSERT_EQ(t, expect++);
    }
    EXPECT_EQ(expect, 300u);
    EXPECT_EQ(rob.head(), 300u);
    // 300 new entries wrap into slots 0..299.
    for (std::size_t i = 0; i < 300; ++i) ASSERT_EQ(rob.allocate(next++), i);
    EXPECT_TRUE(rob.full());
    // Complete everything (slots 300..511 then 0..299) and drain in tag order.
    for (std::size_t s = 0; s < 512; ++s) rob.complete(s);
    while (!rob.empty()) {
        auto r = rob.retire(kRetireWidth);
        ASSERT_FALSE(r.empty());
        for (auto t : r) ASSERT_EQ(t, expect++);
    }
    EXPECT_EQ(expect, 812u);
}

TEST(ROB, FlushYoungerWithoutWrap) {
    ReorderBuffer rob(8);
    for (std::uint64_t t = 0; t < 6; ++t) rob.allocate(t);
    rob.flush_younger_than(2);  // branch in slot 2 mispredicted
    EXPECT_EQ(rob.size(), 3u);
    EXPECT_EQ(rob.allocate(50), 3u);  // tail resumes right after the branch
    for (std::size_t s : {0u, 1u, 2u, 3u}) rob.complete(s);
    EXPECT_EQ(rob.retire(kRetireWidth), (Tags{0, 1, 2, 50}));
}

TEST(ROB, FlushOfYoungestIsNoOp) {
    ReorderBuffer rob(8);
    for (std::uint64_t t = 0; t < 4; ++t) rob.allocate(t);
    rob.flush_younger_than(3);
    EXPECT_EQ(rob.size(), 4u);
}

TEST(ROB, FlushAcrossWrapPoint) {
    ReorderBuffer rob(8);
    for (std::uint64_t t = 0; t < 6; ++t) rob.allocate(t);  // slots 0..5
    for (std::size_t s = 0; s < 5; ++s) rob.complete(s);
    EXPECT_EQ(rob.retire(kRetireWidth), (Tags{0, 1, 2, 3, 4}));
    EXPECT_EQ(rob.head(), 5u);
    // Tags 6..11 go to slots 6, 7, 0, 1, 2, 3.
    const std::vector<std::size_t> expected_slots{6, 7, 0, 1, 2, 3};
    for (std::size_t i = 0; i < 6; ++i) ASSERT_EQ(rob.allocate(6 + i), expected_slots[i]);
    EXPECT_EQ(rob.size(), 7u);

    rob.flush_younger_than(7);  // keeps slots 5, 6, 7; drops 0..3 past the wrap
    EXPECT_EQ(rob.size(), 3u);
    EXPECT_EQ(rob.allocate(100), 0u);
    EXPECT_EQ(rob.size(), 4u);

    for (std::size_t s : {5u, 6u, 7u, 0u}) rob.complete(s);
    EXPECT_EQ(rob.retire(kRetireWidth), (Tags{5, 6, 7, 100}));
    EXPECT_TRUE(rob.empty());
}

TEST(ROB, FlushFromBeforeWrapDropsWrappedEntries) {
    ReorderBuffer rob(4);
    for (std::uint64_t t = 0; t < 3; ++t) rob.allocate(t);
    rob.complete(0);
    rob.complete(1);
    rob.retire(kRetireWidth);       // head = 2
    rob.allocate(3);                // slot 3
    rob.allocate(4);                // slot 0
    rob.allocate(5);                // slot 1
    EXPECT_TRUE(rob.full());
    rob.flush_younger_than(2);      // only slot 2 survives
    EXPECT_EQ(rob.size(), 1u);
    EXPECT_EQ(rob.allocate(9), 3u);
}

TEST(ROB, CapacityOne) {
    ReorderBuffer rob(1);
    EXPECT_EQ(rob.allocate(1), 0u);
    EXPECT_TRUE(rob.full());
    EXPECT_EQ(rob.allocate(2), std::nullopt);
    rob.complete(0);
    EXPECT_EQ(rob.retire(kRetireWidth), (Tags{1}));
    EXPECT_EQ(rob.allocate(3), 0u);
}
