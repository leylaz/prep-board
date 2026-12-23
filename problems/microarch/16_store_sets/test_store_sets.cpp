#include "store_sets.hpp"

#include <gtest/gtest.h>

#include <cstdint>
#include <optional>
#include <stdexcept>
#include <vector>

namespace {

constexpr std::uint64_t kLoad1 = 0x40'1000;
constexpr std::uint64_t kLoad2 = 0x40'1010;
constexpr std::uint64_t kStore1 = 0x40'2000;
constexpr std::uint64_t kStore2 = 0x40'2010;

}  // namespace

// ---- Predictor tables -------------------------------------------------------

TEST(StoreSets, FreshTablesAreEmpty) {
    StoreSetPredictor p;
    EXPECT_EQ(p.ssid(kLoad1), std::nullopt);
    EXPECT_EQ(p.ssid(kStore1), std::nullopt);
    EXPECT_EQ(p.lfst(0), std::nullopt);
    EXPECT_EQ(p.dispatch_load(kLoad1), std::nullopt);
    EXPECT_EQ(p.dispatch_store(kStore1, 1), std::nullopt) << "a store with no set has nothing to follow";
    EXPECT_EQ(p.lfst(0), std::nullopt) << "a store with no set must not touch the LFST";
}

TEST(StoreSets, FirstViolationCreatesSet) {
    StoreSetPredictor p;
    p.violation(kLoad1, kStore1);
    ASSERT_EQ(p.ssid(kLoad1), std::optional<std::uint32_t>{0}) << "SSIDs are allocated from 0";
    EXPECT_EQ(p.ssid(kStore1), p.ssid(kLoad1));

    // Now the load waits for the store's next instance.
    EXPECT_EQ(p.dispatch_store(kStore1, 100), std::nullopt);
    EXPECT_EQ(p.lfst(0), std::optional<std::uint64_t>{100});
    EXPECT_EQ(p.dispatch_load(kLoad1), std::optional<std::uint64_t>{100});
}

TEST(StoreSets, SecondLoadJoinsStoreSet) {
    StoreSetPredictor p;
    p.violation(kLoad1, kStore1);
    p.violation(kLoad2, kStore1);  // only the store has a set: the load joins it
    EXPECT_EQ(p.ssid(kLoad2), p.ssid(kStore1));
    EXPECT_EQ(p.ssid(kLoad1), p.ssid(kStore1));
    p.dispatch_store(kStore1, 7);
    EXPECT_EQ(p.dispatch_load(kLoad1), std::optional<std::uint64_t>{7});
    EXPECT_EQ(p.dispatch_load(kLoad2), std::optional<std::uint64_t>{7});
}

TEST(StoreSets, SecondStoreJoinsLoadSetAndStoresStayOrdered) {
    StoreSetPredictor p;
    p.violation(kLoad1, kStore1);
    p.violation(kLoad1, kStore2);  // only the load has a set: the store joins it
    EXPECT_EQ(p.ssid(kStore2), p.ssid(kLoad1));
    EXPECT_EQ(p.dispatch_store(kStore1, 10), std::nullopt);
    EXPECT_EQ(p.dispatch_store(kStore2, 11), std::optional<std::uint64_t>{10}) << "stores in one set issue in order";
    EXPECT_EQ(p.dispatch_load(kLoad1), std::optional<std::uint64_t>{11}) << "the load waits for the last fetched store";
}

TEST(StoreSets, MergingTwoSetsSmallerSsidWins) {
    StoreSetPredictor p;
    p.violation(kLoad1, kStore1);  // set 0
    p.violation(kLoad2, kStore2);  // set 1
    ASSERT_EQ(p.ssid(kLoad1), std::optional<std::uint32_t>{0});
    ASSERT_EQ(p.ssid(kLoad2), std::optional<std::uint32_t>{1});

    p.violation(kLoad1, kStore2);  // load in 0, store in 1: the store moves to 0
    EXPECT_EQ(p.ssid(kStore2), std::optional<std::uint32_t>{0});
    EXPECT_EQ(p.ssid(kLoad1), std::optional<std::uint32_t>{0});
    EXPECT_EQ(p.ssid(kLoad2), std::optional<std::uint32_t>{1}) << "only the losing instruction's entry changes";

    p.violation(kLoad2, kStore1);  // load in 1, store in 0: the load moves to 0
    EXPECT_EQ(p.ssid(kLoad2), std::optional<std::uint32_t>{0});
    EXPECT_EQ(p.ssid(kStore1), std::optional<std::uint32_t>{0});
}

TEST(StoreSets, SameSetViolationChangesNothing) {
    StoreSetPredictor p;
    p.violation(kLoad1, kStore1);
    p.violation(kLoad1, kStore1);
    EXPECT_EQ(p.ssid(kLoad1), std::optional<std::uint32_t>{0});
    p.violation(kLoad2, kStore2);
    EXPECT_EQ(p.ssid(kLoad2), std::optional<std::uint32_t>{1}) << "a repeat must not consume an SSID";
}

TEST(StoreSets, LfstClearedWhenItsStoreIssues) {
    StoreSetPredictor p;
    p.violation(kLoad1, kStore1);
    p.dispatch_store(kStore1, 5);
    p.dispatch_store(kStore1, 9);  // a second instance, now the last fetched
    EXPECT_EQ(p.lfst(0), std::optional<std::uint64_t>{9});
    p.store_issued(kStore1, 5);
    EXPECT_EQ(p.lfst(0), std::optional<std::uint64_t>{9}) << "an older instance issuing must not clear the entry";
    p.store_issued(kStore1, 9);
    EXPECT_EQ(p.lfst(0), std::nullopt);
    EXPECT_EQ(p.dispatch_load(kLoad1), std::nullopt) << "nothing in flight to wait for";
    EXPECT_EQ(p.ssid(kLoad1), std::optional<std::uint32_t>{0}) << "issuing clears the LFST, not the SSIT";
}

TEST(StoreSets, SsitIsIndexedByPc) {
    StoreSetPredictor p;
    p.violation(kLoad1, kStore1);
    const std::uint64_t alias = kLoad1 + 4 * StoreSetPredictor::kSsitEntries;
    EXPECT_EQ(p.ssid(alias), p.ssid(kLoad1)) << "PCs 16 KiB apart share an SSIT entry";
    EXPECT_EQ(p.ssid(kLoad1 + 4), std::nullopt);
}

TEST(StoreSets, ClearSsit) {
    StoreSetPredictor p;
    p.violation(kLoad1, kStore1);
    p.clear_ssit();
    EXPECT_EQ(p.ssid(kLoad1), std::nullopt);
    EXPECT_EQ(p.ssid(kStore1), std::nullopt);
}

TEST(StoreSets, SsidCounterWraps) {
    StoreSetPredictor p;
    for (std::uint64_t i = 0; i < StoreSetPredictor::kLfstEntries + 1; ++i)
        p.violation(0x50'0000 + 8 * i, 0x60'0004 + 8 * i);  // loads and stores on distinct SSIT entries
    EXPECT_EQ(p.ssid(0x50'0000 + 8 * StoreSetPredictor::kLfstEntries), std::optional<std::uint32_t>{0});
}

// ---- Trace-driven model -----------------------------------------------------

TEST(StoreSetSim, IndependentOpsNeverWait) {
    std::vector<MemOp> ops;
    std::uint64_t seq = 0;
    for (int i = 0; i < 100; ++i) {
        ops.push_back({kStore1, true, 0x1000 + 64u * i, seq++});
        ops.push_back({kLoad1, false, 0x9000 + 64u * i, seq++});
    }
    const StoreSetStats s = simulate_store_sets(ops);
    EXPECT_EQ(s.loads, 100u);
    EXPECT_EQ(s.violations, 0u);
    EXPECT_EQ(s.false_dependences, 0u);
    EXPECT_EQ(s.correct_no_waits, 100u);
}

TEST(StoreSetSim, LearnsAfterFirstViolation) {
    // Each iteration: store to x, then load x two instructions later. With a 10-cycle
    // store delay, the first load runs ahead. After that it waits.
    std::vector<MemOp> ops;
    for (std::uint64_t i = 0; i < 100; ++i) {
        const std::uint64_t base = 20 * i, x = 0x2000 + 64 * i;
        ops.push_back({kStore1, true, x, base});
        ops.push_back({kLoad1, false, x, base + 2});
    }
    const StoreSetStats s = simulate_store_sets(ops, 10);
    EXPECT_EQ(s.loads, 100u);
    EXPECT_EQ(s.violations, 1u);
    EXPECT_EQ(s.correct_waits, 99u);
    EXPECT_EQ(s.correct(), 99u);
}

TEST(StoreSetSim, CountsFalseDependences) {
    std::vector<MemOp> ops;
    std::uint64_t base = 0;
    // One iteration that aliases trains the pair.
    ops.push_back({kStore1, true, 0x3000, base});
    ops.push_back({kLoad1, false, 0x3000, base + 2});
    // Then 50 iterations where the same pair never aliases.
    for (std::uint64_t i = 1; i <= 50; ++i) {
        base = 20 * i;
        ops.push_back({kStore1, true, 0x3000 + 64 * i, base});
        ops.push_back({kLoad1, false, 0x8000 + 64 * i, base + 2});
    }
    const StoreSetStats s = simulate_store_sets(ops, 10);
    EXPECT_EQ(s.violations, 1u);
    EXPECT_EQ(s.false_dependences, 50u);
}

TEST(StoreSetSim, NoWaitOnceStoreHasIssued) {
    // Trained pair, but the load comes 15 instructions after the store: the store has
    // issued and cleared the LFST, so the load must not wait and is not a violation.
    std::vector<MemOp> ops;
    ops.push_back({kStore1, true, 0x4000, 0});
    ops.push_back({kLoad1, false, 0x4000, 2});
    for (std::uint64_t i = 1; i <= 20; ++i) {
        const std::uint64_t base = 40 * i;
        ops.push_back({kStore1, true, 0x4000, base});
        ops.push_back({kLoad1, false, 0x4000, base + 15});
    }
    const StoreSetStats s = simulate_store_sets(ops, 10);
    EXPECT_EQ(s.violations, 1u);
    EXPECT_EQ(s.false_dependences, 0u);
    EXPECT_EQ(s.correct_waits, 0u);
    EXPECT_EQ(s.correct_no_waits, 20u);
}

TEST(StoreSetSim, ProducerIsYoungestOlderStore) {
    // Two stores to x, then a load of x. The producer is the second store, so a trained
    // load must wait for it, even though the first store also aliases.
    std::vector<MemOp> ops;
    for (std::uint64_t i = 0; i < 30; ++i) {
        const std::uint64_t base = 30 * i, x = 0x5000 + 64 * i;
        ops.push_back({kStore1, true, x, base});
        ops.push_back({kStore2, true, x, base + 1});
        ops.push_back({kLoad1, false, x, base + 3});
    }
    const StoreSetStats s = simulate_store_sets(ops, 10);
    EXPECT_EQ(s.violations, 1u) << "only the first iteration should run ahead";
    EXPECT_EQ(s.correct_waits, 29u);
}

TEST(StoreSetSim, RejectsUnorderedSeq) {
    std::vector<MemOp> ops = {{kStore1, true, 0x10, 5}, {kLoad1, false, 0x10, 5}};
    EXPECT_THROW(simulate_store_sets(ops), std::invalid_argument);
}
