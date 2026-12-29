#include "hazard_stack.hpp"
#include "stack_test_util.hpp"

#include <memory>
#include <stdexcept>

namespace {

struct TestNode {
    Tracked value;
};

// Two threads at most, and a scan at every fourth retired node.
using SmallDomain = HazardDomain<TestNode, 2, 4>;

constexpr std::size_t kThreads = 8;
constexpr std::size_t kThreshold = 32;
using StressStack = HazardStack<Tracked, kThreads, kThreshold>;

struct Worker {
    StressStack& s;
    StressStack::Handle h;
    std::atomic<std::size_t>& longest_list;

    bool push(std::uint64_t v) {
        s.push(Tracked(v));
        return true;
    }
    bool pop(Tracked& out) {
        const bool ok = s.try_pop(h, out);
        const std::size_t n = h.retired_count();
        std::size_t seen = longest_list.load(std::memory_order_relaxed);
        while (seen < n && !longest_list.compare_exchange_weak(seen, n, std::memory_order_relaxed)) {
        }
        return ok;
    }
};

}  // namespace

// ==== The domain on its own ==================================================

TEST(HazardDomain, ProtectedNodeSurvivesScanUntilTheSlotClears) {
    const long before = Tracked::live();
    SmallDomain d;
    auto owner = d.attach();
    auto reader = d.attach();

    auto* n = new TestNode;
    reader.hazard().store(n);
    owner.retire(n);
    EXPECT_EQ(owner.scan(), 0u);
    ASSERT_EQ(Tracked::live() - before, 1) << "freed a node that a hazard slot holds";
    EXPECT_EQ(owner.retired_count(), 1u);

    reader.hazard().store(nullptr);
    EXPECT_EQ(owner.scan(), 1u);
    EXPECT_EQ(Tracked::live(), before) << "nothing holds the node any more";
    EXPECT_EQ(owner.retired_count(), 0u);
}

TEST(HazardDomain, ScanFreesOnlyTheUnprotectedNodes) {
    const long before = Tracked::live();
    SmallDomain d;
    auto owner = d.attach();
    auto reader = d.attach();

    TestNode* nodes[3];
    for (auto& n : nodes) n = new TestNode;
    reader.hazard().store(nodes[1]);
    for (auto* n : nodes) owner.retire(n);
    EXPECT_EQ(owner.scan(), 2u);
    EXPECT_EQ(owner.retired_count(), 1u);
    ASSERT_EQ(Tracked::live() - before, 1);
    reader.hazard().store(nullptr);
    EXPECT_EQ(owner.scan(), 1u);
    EXPECT_EQ(Tracked::live(), before);
}

TEST(HazardDomain, AThreadsOwnSlotProtectsToo) {
    const long before = Tracked::live();
    SmallDomain d;
    auto h = d.attach();
    auto* n = new TestNode;
    h.hazard().store(n);
    h.retire(n);
    EXPECT_EQ(h.scan(), 0u);
    ASSERT_EQ(Tracked::live() - before, 1);
    h.hazard().store(nullptr);
    EXPECT_EQ(h.scan(), 1u);
    EXPECT_EQ(Tracked::live(), before);
}

TEST(HazardDomain, RetireScansAtTheThreshold) {
    const long before = Tracked::live();
    SmallDomain d;
    auto h = d.attach();
    for (int i = 0; i < 3; ++i) h.retire(new TestNode);
    EXPECT_EQ(h.retired_count(), 3u) << "below the threshold, retire only collects";
    EXPECT_EQ(Tracked::live() - before, 3);
    h.retire(new TestNode);
    EXPECT_EQ(h.retired_count(), 0u);
    EXPECT_EQ(Tracked::live(), before);
}

TEST(HazardDomain, SlotsOnSeparateCacheLines) {
    SmallDomain d;
    auto a = d.attach();
    auto b = d.attach();
    const auto pa = reinterpret_cast<std::uintptr_t>(&a.hazard());
    const auto pb = reinterpret_cast<std::uintptr_t>(&b.hazard());
    EXPECT_NE(pa / kCacheLine, pb / kCacheLine) << "two hazard slots share a cache line";
}

TEST(HazardDomain, AttachIsLimitedAndRecordsAreReused) {
    SmallDomain d;
    auto a = d.attach();
    for (int i = 0; i < 10; ++i) {
        auto b = d.attach();
        EXPECT_EQ(b.hazard().load(), nullptr);
        EXPECT_THROW(d.attach(), std::runtime_error);
        b.hazard().store(nullptr);
    }
}

TEST(HazardDomain, DetachClearsTheSlotAndFreesWhatItCan) {
    const long before = Tracked::live();
    SmallDomain d;
    auto owner = d.attach();
    auto* n = new TestNode;
    {
        auto reader = d.attach();
        reader.hazard().store(n);
        reader.retire(new TestNode);  // nobody holds this one
        owner.retire(n);
        ASSERT_EQ(Tracked::live() - before, 2);
    }
    EXPECT_EQ(Tracked::live() - before, 1) << "detaching must scan";
    EXPECT_EQ(owner.scan(), 1u) << "a detached thread must not hold on to a node";
    EXPECT_EQ(Tracked::live(), before);
}

TEST(HazardDomain, NextThreadInheritsLeftoverNodes) {
    const long before = Tracked::live();
    SmallDomain d;
    auto reader = d.attach();
    auto* n = new TestNode;
    reader.hazard().store(n);
    {
        auto leaver = d.attach();
        leaver.retire(n);
    }
    ASSERT_EQ(Tracked::live() - before, 1) << "detaching freed a node that a slot holds";
    auto heir = d.attach();  // only one record is free, so this is the leaver's
    EXPECT_EQ(heir.retired_count(), 1u);
    reader.hazard().store(nullptr);
    EXPECT_EQ(heir.scan(), 1u);
    EXPECT_EQ(Tracked::live(), before);
}

TEST(HazardDomain, DestructionFreesLeftoverNodes) {
    const long before = Tracked::live();
    {
        SmallDomain d;
        {
            auto holder = d.attach();
            auto* n = new TestNode;
            holder.hazard().store(n);
            {
                auto leaver = d.attach();
                leaver.retire(n);
            }
            ASSERT_EQ(Tracked::live() - before, 1);
        }
        ASSERT_EQ(Tracked::live() - before, 1) << "the node is in the other record's list";
    }
    EXPECT_EQ(Tracked::live(), before);
}

// ==== The stack ==============================================================

TEST(HazardStack, EmptyPopFails) {
    HazardStack<int> s;
    auto h = s.attach();
    int x = 99;
    EXPECT_FALSE(s.try_pop(h, x));
    EXPECT_EQ(x, 99);
    EXPECT_EQ(h.hazard().load(), nullptr);
}

TEST(HazardStack, LastInFirstOut) {
    HazardStack<int> s;
    auto h = s.attach();
    for (int i = 0; i < 100; ++i) s.push(i);
    int x = -1;
    for (int i = 99; i >= 0; --i) {
        ASSERT_TRUE(s.try_pop(h, x));
        ASSERT_EQ(x, i);
        ASSERT_EQ(h.hazard().load(), nullptr) << "try_pop must clear its hazard";
    }
    EXPECT_FALSE(s.try_pop(h, x));
}

TEST(HazardStack, MoveOnlyType) {
    HazardStack<std::unique_ptr<int>> s;
    auto h = s.attach();
    s.push(std::make_unique<int>(7));
    std::unique_ptr<int> out;
    ASSERT_TRUE(s.try_pop(h, out));
    ASSERT_NE(out, nullptr);
    EXPECT_EQ(*out, 7);
}

// A second handle stands in for a thread that stopped in the middle of a pop, with its
// hazard published.
TEST(HazardStack, PoppedNodeSurvivesWhileAnotherThreadHoldsIt) {
    Tracked out;
    const long before = Tracked::live();
    HazardStack<Tracked, 2, 4> s;
    auto popper = s.attach();
    auto stalled = s.attach();
    s.push(Tracked(5));
    stalled.hazard().store(s.top_for_test());
    ASSERT_NE(stalled.hazard().load(), nullptr);

    ASSERT_TRUE(s.try_pop(popper, out));
    EXPECT_EQ(out.value(), 5u);
    ASSERT_EQ(Tracked::live() - before, 1) << "try_pop freed a node that a hazard slot holds";
    popper.scan();
    ASSERT_EQ(Tracked::live() - before, 1) << "scan freed a node that a hazard slot holds";

    stalled.hazard().store(nullptr);
    EXPECT_EQ(popper.scan(), 1u);
    EXPECT_EQ(Tracked::live(), before);
}

TEST(HazardStack, StalledThreadDoesNotStopReclamation) {
    Tracked out;
    const long before = Tracked::live();
    HazardStack<Tracked, 2, 4> s;
    auto popper = s.attach();
    auto stalled = s.attach();
    s.push(Tracked(0));
    stalled.hazard().store(s.top_for_test());
    for (std::uint64_t i = 0; i < 1000; ++i) {
        ASSERT_TRUE(s.try_pop(popper, out));
        s.push(Tracked(i));
        // One node in the stack, plus a retired list that never stays at the threshold.
        ASSERT_LE(Tracked::live() - before, 1 + 3) << "after " << i << " pops";
        ASSERT_LT(popper.retired_count(), 4u);
    }
    stalled.hazard().store(nullptr);
}

TEST(HazardStack, DestructionFreesEverything) {
    Tracked out;
    const long before = Tracked::live();
    {
        HazardStack<Tracked> s;
        auto h = s.attach();
        for (std::uint64_t i = 0; i < 100; ++i) s.push(Tracked(i));
        for (int i = 0; i < 50; ++i) ASSERT_TRUE(s.try_pop(h, out));
    }
    EXPECT_EQ(Tracked::live(), before);
}

TEST(HazardStackThreads, ProducersAndConsumers) {
    const long before = Tracked::live();
    std::atomic<std::size_t> longest{0};
    {
        StressStack s;
        ExactlyOnce run(4 * 50'000);
        run.RunProducersConsumers(4, 4, [&] { return Worker{s, s.attach(), longest}; });
        run.Check();
    }
    EXPECT_LT(longest.load(), kThreshold);
    EXPECT_EQ(Tracked::live(), before) << "nodes leaked";
}

TEST(HazardStackThreads, LiveNodesStayBounded) {
    const long before = Tracked::live();
    Tracked::reset_peak();
    std::atomic<std::size_t> longest{0};
    {
        StressStack s;
        ExactlyOnce run(kThreads * 50'000);
        run.RunPairs(kThreads, [&] { return Worker{s, s.attach(), longest}; });
        run.Check();
    }
    // Per thread: a full retired list, one node in the stack, and a few temporaries.
    EXPECT_LE(Tracked::peak() - before, static_cast<long>(kThreads * (kThreshold + 8)));
    EXPECT_LT(longest.load(), kThreshold) << "a retired list was left at or above the threshold";
    EXPECT_EQ(Tracked::live(), before) << "nodes leaked";
}

TEST(HazardStackThreads, ThreadsComeAndGo) {
    const long before = Tracked::live();
    std::atomic<std::size_t> longest{0};
    {
        StressStack s;
        for (int round = 0; round < 50; ++round) {
            ExactlyOnce run(kThreads * 200);
            run.RunPairs(kThreads, [&] { return Worker{s, s.attach(), longest}; });
            run.Check();
            if (HasFatalFailure()) return;
        }
    }
    EXPECT_EQ(Tracked::live(), before) << "nodes leaked";
}
