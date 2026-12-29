#include "leaky_stack.hpp"
#include "stack_test_util.hpp"

#include <memory>

namespace {

struct Worker {
    LeakyStack<Tracked>& s;
    bool push(std::uint64_t v) {
        s.push(Tracked(v));
        return true;
    }
    bool pop(Tracked& out) { return s.try_pop(out); }
};

}  // namespace

TEST(LeakyStack, EmptyPopFails) {
    LeakyStack<int> s;
    int x = 99;
    EXPECT_FALSE(s.try_pop(x));
    EXPECT_EQ(x, 99);
    s.push(1);
    EXPECT_TRUE(s.try_pop(x));
    EXPECT_FALSE(s.try_pop(x)) << "empty again";
    EXPECT_EQ(x, 1);
}

TEST(LeakyStack, LastInFirstOut) {
    LeakyStack<int> s;
    for (int i = 0; i < 100; ++i) s.push(i);
    int x = -1;
    for (int i = 99; i >= 50; --i) {
        ASSERT_TRUE(s.try_pop(x));
        ASSERT_EQ(x, i);
    }
    s.push(1000);
    ASSERT_TRUE(s.try_pop(x));
    EXPECT_EQ(x, 1000);
    for (int i = 49; i >= 0; --i) {
        ASSERT_TRUE(s.try_pop(x));
        ASSERT_EQ(x, i);
    }
    EXPECT_FALSE(s.try_pop(x));
}

TEST(LeakyStack, MoveOnlyType) {
    LeakyStack<std::unique_ptr<int>> s;
    s.push(std::make_unique<int>(7));
    std::unique_ptr<int> out;
    ASSERT_TRUE(s.try_pop(out));
    ASSERT_NE(out, nullptr);
    EXPECT_EQ(*out, 7);
}

TEST(LeakyStack, NodesLiveUntilTheDestructor) {
    Tracked out;
    const long before = Tracked::live();
    {
        LeakyStack<Tracked> s;
        for (std::uint64_t i = 0; i < 100; ++i) s.push(Tracked(i));
        for (int i = 0; i < 60; ++i) ASSERT_TRUE(s.try_pop(out));
        EXPECT_EQ(Tracked::live() - before, 100) << "popped nodes must stay allocated";
    }
    EXPECT_EQ(Tracked::live(), before) << "the destructor must free popped and unpopped nodes";
}

TEST(LeakyStackThreads, ProducersAndConsumers) {
    const long before = Tracked::live();
    {
        LeakyStack<Tracked> s;
        ExactlyOnce run(4 * 50'000);
        run.RunProducersConsumers(4, 4, [&] { return Worker{s}; });
        run.Check();
    }
    EXPECT_EQ(Tracked::live(), before);
}

TEST(LeakyStackThreads, PushPopPairs) {
    const long before = Tracked::live();
    {
        LeakyStack<Tracked> s;
        ExactlyOnce run(8 * 25'000);
        run.RunPairs(8, [&] { return Worker{s}; });
        run.Check();
    }
    EXPECT_EQ(Tracked::live(), before);
}
