#include "store_queue_search.hpp"

#include <gtest/gtest.h>

#include <vector>

namespace {

ForwardResult R(ForwardKind k, std::size_t idx) { return {k, idx}; }
const ForwardResult kNoMatch{ForwardKind::NoMatch, std::nullopt};

}  // namespace

TEST(StoreQueue, EmptyQueue) {
    EXPECT_EQ(search_store_queue({}, LoadOp{10, 0x1000, 8}), kNoMatch);
}

TEST(StoreQueue, ExactMatchForwards) {
    std::vector<StoreEntry> sq{{5, 0x1000, 8, true}};
    EXPECT_EQ(search_store_queue(sq, {10, 0x1000, 8}), R(ForwardKind::FullForward, 0));
}

TEST(StoreQueue, LoadContainedInWiderStoreForwards) {
    // 16-byte NEON store (STR q0), 4-byte load from its middle.
    std::vector<StoreEntry> sq{{5, 0x2000, 16, true}};
    EXPECT_EQ(search_store_queue(sq, {10, 0x2008, 4}), R(ForwardKind::FullForward, 0));
    EXPECT_EQ(search_store_queue(sq, {10, 0x200C, 4}), R(ForwardKind::FullForward, 0));  // last 4 bytes
}

TEST(StoreQueue, PartialOverlapStalls) {
    std::vector<StoreEntry> narrow{{5, 0x3000, 4, true}};
    EXPECT_EQ(search_store_queue(narrow, {10, 0x3000, 8}), R(ForwardKind::PartialOverlap, 0));

    std::vector<StoreEntry> shifted{{5, 0x3004, 8, true}};
    EXPECT_EQ(search_store_queue(shifted, {10, 0x3000, 8}), R(ForwardKind::PartialOverlap, 0));

    std::vector<StoreEntry> one_byte{{5, 0x3007, 1, true}};
    EXPECT_EQ(search_store_queue(one_byte, {10, 0x3000, 8}), R(ForwardKind::PartialOverlap, 0));
}

TEST(StoreQueue, AdjacentButDisjointIsNoMatch) {
    std::vector<StoreEntry> sq{{5, 0x7000, 8, true}, {6, 0x7010, 8, true}};
    EXPECT_EQ(search_store_queue(sq, {10, 0x7008, 8}), kNoMatch);
}

TEST(StoreQueue, YoungestOlderStoreWins) {
    // Deliberately not in age order.
    std::vector<StoreEntry> sq{
        {7, 0x4000, 4, true},   // index 0: youngest older match
        {3, 0x4000, 8, true},   // index 1: older match
        {1, 0x4000, 8, true},   // index 2: oldest match
    };
    EXPECT_EQ(search_store_queue(sq, {9, 0x4000, 4}), R(ForwardKind::FullForward, 0));
}

TEST(StoreQueue, YoungestOlderPartialBeatsOlderFullCover) {
    // The older 16-byte store covers the load, but a younger 2-byte store
    // overwrote part of it, so the bytes must be merged.
    std::vector<StoreEntry> sq{{2, 0x5000, 16, true}, {6, 0x5002, 2, true}};
    EXPECT_EQ(search_store_queue(sq, {8, 0x5000, 8}), R(ForwardKind::PartialOverlap, 1));
}

TEST(StoreQueue, YoungerStoresIgnored) {
    std::vector<StoreEntry> only_younger{{12, 0x6000, 8, true}};
    EXPECT_EQ(search_store_queue(only_younger, {10, 0x6000, 8}), kNoMatch);

    std::vector<StoreEntry> mixed{{12, 0x6000, 8, true}, {4, 0x6000, 8, true}, {11, 0x6000, 4, true}};
    EXPECT_EQ(search_store_queue(mixed, {10, 0x6000, 8}), R(ForwardKind::FullForward, 1));
}

TEST(StoreQueue, NonOverlappingYoungerOlderStoreDoesNotHide) {
    // Store at age 8 is older and younger than the match but touches other bytes.
    std::vector<StoreEntry> sq{{3, 0x8000, 8, true}, {8, 0x8040, 8, true}};
    EXPECT_EQ(search_store_queue(sq, {9, 0x8000, 8}), R(ForwardKind::FullForward, 0));
}

TEST(StoreQueue, DataNotReady) {
    std::vector<StoreEntry> sq{{5, 0x9000, 8, false}};
    EXPECT_EQ(search_store_queue(sq, {10, 0x9000, 8}), R(ForwardKind::DataNotReady, 0));
    // Partial overlap is still reported as partial even when the data is missing.
    EXPECT_EQ(search_store_queue(sq, {10, 0x9004, 8}), R(ForwardKind::PartialOverlap, 0));
}

TEST(StoreQueue, HighAddressesDoNotOverflow) {
    std::vector<StoreEntry> sq{{5, 0xFFFF'FFFF'FFFF'FFF8ull, 8, true}};
    EXPECT_EQ(search_store_queue(sq, {10, 0xFFFF'FFFF'FFFF'FFFCull, 4}), R(ForwardKind::FullForward, 0));
    EXPECT_EQ(search_store_queue(sq, {10, 0x0, 8}), kNoMatch);
}
