#include "tagged_stack.hpp"
#include "stack_test_util.hpp"

#include <limits>
#include <memory>
#include <set>
#include <utility>

namespace {

struct Worker {
    TaggedStack<Tracked>& s;
    bool push(std::uint64_t v) { return s.try_push(Tracked(v)); }
    bool pop(Tracked& out) { return s.try_pop(out); }
};

// After a stress run: no node may be lost, and none may be on a list twice.
void ExpectPoolIntact(TaggedStack<Tracked>& s, std::uint32_t capacity) {
    Tracked out;
    ASSERT_FALSE(s.try_pop(out)) << "every value was popped, so the stack should be empty";
    for (std::uint32_t i = 0; i < capacity; ++i) ASSERT_TRUE(s.try_push(Tracked(i))) << "node " << i << " was lost";
    EXPECT_FALSE(s.try_push(Tracked(0))) << "the pool has grown";
    for (std::uint32_t i = capacity; i-- > 0;) {
        ASSERT_TRUE(s.try_pop(out));
        ASSERT_EQ(out.value(), i);
    }
    EXPECT_FALSE(s.try_pop(out));
}

}  // namespace

TEST(TaggedStack, RejectsBadCapacity) {
    EXPECT_THROW(TaggedStack<int>(0), std::invalid_argument);
    EXPECT_THROW(TaggedStack<int>(std::numeric_limits<std::uint32_t>::max()), std::invalid_argument);
}

TEST(TaggedStack, EmptyPopFails) {
    TaggedStack<int> s(4);
    int x = 99;
    EXPECT_FALSE(s.try_pop(x));
    EXPECT_EQ(x, 99);
}

TEST(TaggedStack, LastInFirstOut) {
    TaggedStack<int> s(100);
    for (int i = 0; i < 100; ++i) ASSERT_TRUE(s.try_push(i));
    int x = -1;
    for (int i = 99; i >= 0; --i) {
        ASSERT_TRUE(s.try_pop(x));
        ASSERT_EQ(x, i);
    }
    EXPECT_FALSE(s.try_pop(x));
}

TEST(TaggedStack, MoveOnlyType) {
    TaggedStack<std::unique_ptr<int>> s(2);
    ASSERT_TRUE(s.try_push(std::make_unique<int>(7)));
    std::unique_ptr<int> out;
    ASSERT_TRUE(s.try_pop(out));
    ASSERT_NE(out, nullptr);
    EXPECT_EQ(*out, 7);
}

TEST(TaggedStack, HoldsExactlyCapacityAndRecyclesNodes) {
    TaggedStack<int> s(3);
    int x = -1;
    for (int round = 0; round < 1000; ++round) {
        for (int i = 0; i < 3; ++i) ASSERT_TRUE(s.try_push(round + i)) << "round " << round;
        ASSERT_FALSE(s.try_push(-1)) << "every node is in use";
        for (int i = 2; i >= 0; --i) {
            ASSERT_TRUE(s.try_pop(x));
            ASSERT_EQ(x, round + i);
        }
        ASSERT_FALSE(s.try_pop(x));
    }
}

TEST(TaggedStack, AReplacedHeadNeverComesBack) {
    TaggedStack<int> s(2);
    std::set<std::pair<std::uint32_t, std::uint32_t>> heads;
    std::set<std::uint32_t> indices;
    const auto note = [&] {
        const auto h = s.head();
        indices.insert(h.index);
        return heads.insert({h.index, h.tag}).second;
    };
    ASSERT_TRUE(s.try_push(0));
    ASSERT_TRUE(note());
    int x = -1;
    for (int i = 0; i < 1000; ++i) {
        ASSERT_TRUE(s.try_push(i));
        ASSERT_TRUE(note()) << "same index and tag as an earlier head, after push " << i;
        ASSERT_TRUE(s.try_pop(x));
        ASSERT_TRUE(note()) << "same index and tag as an earlier head, after pop " << i;
    }
    EXPECT_LE(indices.size(), 2u) << "head().index must be the index of a pool node";
}

TEST(TaggedStackThreads, ProducersAndConsumersOverASmallPool) {
    constexpr std::uint32_t kCapacity = 16;
    TaggedStack<Tracked> s(kCapacity);
    ExactlyOnce run(4 * 50'000);
    run.RunProducersConsumers(4, 4, [&] { return Worker{s}; });
    run.Check();
    if (!HasFatalFailure()) ExpectPoolIntact(s, kCapacity);
}

TEST(TaggedStackThreads, PushPopPairsOverATinyPool) {
    constexpr std::uint32_t kCapacity = 8;  // one node per thread, so nodes are recycled constantly
    TaggedStack<Tracked> s(kCapacity);
    ExactlyOnce run(8 * 50'000);
    run.RunPairs(8, [&] { return Worker{s}; });
    run.Check();
    if (!HasFatalFailure()) ExpectPoolIntact(s, kCapacity);
}
