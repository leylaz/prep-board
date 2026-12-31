#include "mpmc_queue.hpp"
#include "../33_lockfree_stack_reclamation/stack_test_util.hpp"

#include <memory>

namespace {

struct Worker {
    MpmcQueue<Tracked>& q;
    bool push(std::uint64_t v) { return q.try_push(Tracked(v)); }
    bool pop(Tracked& out) { return q.try_pop(out); }
};

}  // namespace

TEST(MpmcQueue, RejectsBadCapacity) {
    for (std::size_t c : {0, 1, 3, 100}) EXPECT_THROW(MpmcQueue<int>{c}, std::invalid_argument) << c;
}

TEST(MpmcQueue, EmptyPopFails) {
    MpmcQueue<int> q(4);
    int x = 99;
    EXPECT_FALSE(q.try_pop(x));
    EXPECT_EQ(x, 99);
}

TEST(MpmcQueue, FirstInFirstOutAndExactlyCapacity) {
    MpmcQueue<int> q(4);
    int x = -1;
    for (int round = 0; round < 1000; ++round) {
        for (int i = 0; i < 4; ++i) ASSERT_TRUE(q.try_push(round + i));
        ASSERT_FALSE(q.try_push(-1)) << "the queue is full";
        for (int i = 0; i < 4; ++i) {
            ASSERT_TRUE(q.try_pop(x));
            ASSERT_EQ(x, round + i);
        }
        ASSERT_FALSE(q.try_pop(x));
    }
}

TEST(MpmcQueue, MoveOnlyType) {
    MpmcQueue<std::unique_ptr<int>> q(2);
    ASSERT_TRUE(q.try_push(std::make_unique<int>(7)));
    std::unique_ptr<int> out;
    ASSERT_TRUE(q.try_pop(out));
    ASSERT_NE(out, nullptr);
    EXPECT_EQ(*out, 7);
}

TEST(MpmcQueueThreads, EveryValueExactlyOnce) {
    MpmcQueue<Tracked> q(64);
    ExactlyOnce run(4 * 50'000);
    run.RunProducersConsumers(4, 4, [&] { return Worker{q}; });
    run.Check();
}

TEST(MpmcQueueThreads, TinyQueue) {
    MpmcQueue<Tracked> q(2);  // every push and pop meets the same two slots
    ExactlyOnce run(4 * 20'000);
    run.RunProducersConsumers(4, 4, [&] { return Worker{q}; });
    run.Check();
}

TEST(MpmcQueueThreads, EachProducersValuesStayInOrder) {
    constexpr std::uint64_t kEach = 50'000;
    constexpr int kThreads = 3;
    MpmcQueue<std::uint64_t> q(32);  // high 32 bits: producer, low 32 bits: count from 1
    std::atomic<std::uint64_t> popped{0};
    std::vector<std::string> errors(kThreads);
    std::vector<std::thread> threads;
    for (std::uint64_t p = 0; p < kThreads; ++p)
        threads.emplace_back([&, p] {
            for (std::uint64_t i = 1; i <= kEach; ++i)
                while (!q.try_push(p << 32 | i)) std::this_thread::yield();
        });
    for (int c = 0; c < kThreads; ++c)
        threads.emplace_back([&, c] {
            std::uint64_t last[kThreads] = {};
            std::uint64_t v = 0;
            while (popped.load(std::memory_order_relaxed) < kThreads * kEach) {
                if (!q.try_pop(v)) {
                    std::this_thread::yield();
                    continue;
                }
                popped.fetch_add(1, std::memory_order_relaxed);
                const std::uint64_t p = v >> 32, i = v & 0xffffffff;
                if (p >= kThreads || i <= last[p]) errors[c] = "out of order";
                else last[p] = i;
            }
        });
    for (auto& t : threads) t.join();
    for (const auto& e : errors) EXPECT_EQ(e, "");
}
