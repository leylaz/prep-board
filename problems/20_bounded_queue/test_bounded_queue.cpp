#include "bounded_queue.hpp"

#include <gtest/gtest.h>

#include <atomic>
#include <chrono>
#include <cstdint>
#include <memory>
#include <stdexcept>
#include <string>
#include <thread>
#include <vector>

using namespace std::chrono_literals;

// ---- Single-threaded semantics ----------------------------------------------

TEST(BoundedQueue, RejectsZeroCapacity) {
    EXPECT_THROW(BoundedQueue<int>(0), std::invalid_argument);
}

TEST(BoundedQueue, TryPopOnEmptyReturnsFalse) {
    BoundedQueue<int> q(4);
    int x = 42;
    EXPECT_FALSE(q.try_pop(x));
    EXPECT_EQ(x, 42) << "a failed try_pop must not touch the output";
    EXPECT_EQ(q.size(), 0u);
}

TEST(BoundedQueue, TryPushOnFullReturnsFalse) {
    BoundedQueue<int> q(3);
    EXPECT_EQ(q.capacity(), 3u);
    EXPECT_TRUE(q.try_push(1));
    EXPECT_TRUE(q.try_push(2));
    EXPECT_TRUE(q.try_push(3));
    EXPECT_FALSE(q.try_push(4));
    EXPECT_EQ(q.size(), 3u);
}

TEST(BoundedQueue, FifoAcrossWrapAround) {
    BoundedQueue<int> q(3);
    int next_in = 0, next_out = 0, x = -1;
    for (int round = 0; round < 10; ++round) {
        while (q.try_push(next_in)) ++next_in;
        ASSERT_TRUE(q.try_pop(x));
        EXPECT_EQ(x, next_out++);
        ASSERT_TRUE(q.try_pop(x));
        EXPECT_EQ(x, next_out++);
    }
}

TEST(BoundedQueue, MoveOnlyType) {
    BoundedQueue<std::unique_ptr<int>> q(2);
    EXPECT_TRUE(q.push(std::make_unique<int>(7)));
    std::unique_ptr<int> out;
    EXPECT_TRUE(q.pop(out));
    ASSERT_NE(out, nullptr);
    EXPECT_EQ(*out, 7);
}

TEST(BoundedQueue, CloseDrainsThenFails) {
    BoundedQueue<std::string> q(4);
    q.push("a");
    q.push("b");
    q.close();
    q.close();  // idempotent
    EXPECT_TRUE(q.closed());
    EXPECT_FALSE(q.push("c"));
    EXPECT_FALSE(q.try_push("c"));
    std::string s;
    EXPECT_TRUE(q.pop(s));
    EXPECT_EQ(s, "a");
    EXPECT_TRUE(q.try_pop(s));
    EXPECT_EQ(s, "b");
    EXPECT_FALSE(q.pop(s)) << "closed and empty: pop must return false, not block";
    EXPECT_FALSE(q.try_pop(s));
}

// ---- Threads ----------------------------------------------------------------

TEST(BoundedQueue, FifoOneProducerOneConsumer) {
    BoundedQueue<std::uint64_t> q(16);  // small, so both sides block often
    constexpr std::uint64_t kItems = 200'000;
    std::thread producer([&] {
        for (std::uint64_t i = 0; i < kItems; ++i) EXPECT_TRUE(q.push(i));
        q.close();
    });
    std::uint64_t count = 0, x = 0, first_bad = kItems;
    while (q.pop(x)) {  // keep draining on a mismatch, so the producer can finish
        if (x != count && first_bad == kItems) first_bad = count;
        ++count;
    }
    producer.join();
    EXPECT_EQ(first_bad, kItems) << "out of order at item " << first_bad;
    EXPECT_EQ(count, kItems);
}

TEST(BoundedQueue, FourProducersFourConsumersLoseAndDuplicateNothing) {
    BoundedQueue<std::uint64_t> q(64);
    constexpr unsigned kProducers = 4, kConsumers = 4;
    constexpr std::uint64_t kPerProducer = 100'000;
    // Item = producer * kPerProducer + i, so every value is unique.
    std::vector<std::vector<std::uint64_t>> got(kConsumers);
    std::vector<std::thread> threads;
    std::atomic<unsigned> producers_left{kProducers};
    for (unsigned p = 0; p < kProducers; ++p)
        threads.emplace_back([&, p] {
            for (std::uint64_t i = 0; i < kPerProducer; ++i) q.push(p * kPerProducer + i);
            if (producers_left.fetch_sub(1) == 1) q.close();
        });
    for (unsigned c = 0; c < kConsumers; ++c)
        threads.emplace_back([&, c] {
            std::uint64_t x;
            while (q.pop(x)) got[c].push_back(x);
        });
    for (auto& t : threads) t.join();

    std::vector<std::uint8_t> seen(kProducers * kPerProducer, 0);
    std::size_t total = 0;
    for (const auto& v : got) {
        // Within one consumer, items from one producer must stay in that producer's order.
        std::vector<std::int64_t> last(kProducers, -1);
        for (std::uint64_t x : v) {
            ASSERT_LT(x, seen.size());
            ASSERT_EQ(seen[x]++, 0) << "duplicate " << x;
            const auto p = x / kPerProducer;
            const auto i = static_cast<std::int64_t>(x % kPerProducer);
            ASSERT_GT(i, last[p]) << "per-producer order broken";
            last[p] = i;
        }
        total += v.size();
    }
    EXPECT_EQ(total, seen.size()) << "items lost";
}

TEST(BoundedQueue, CloseWakesBlockedConsumers) {
    BoundedQueue<int> q(4);
    constexpr int kWaiters = 3;
    std::atomic<int> returned{0};
    std::vector<std::thread> waiters;
    for (int i = 0; i < kWaiters; ++i)
        waiters.emplace_back([&] {
            int x;
            EXPECT_FALSE(q.pop(x));
            returned.fetch_add(1);
        });
    std::this_thread::sleep_for(50ms);
    EXPECT_EQ(returned.load(), 0) << "pop on an empty queue must block";
    q.close();
    for (auto& t : waiters) t.join();
    EXPECT_EQ(returned.load(), kWaiters);
}

TEST(BoundedQueue, CloseWakesBlockedProducer) {
    BoundedQueue<int> q(1);
    q.push(1);
    std::atomic<bool> done{false};
    std::thread t([&] {
        EXPECT_FALSE(q.push(2));
        done = true;
    });
    std::this_thread::sleep_for(50ms);
    EXPECT_FALSE(done.load()) << "push on a full queue must block";
    q.close();
    t.join();
    EXPECT_TRUE(done.load());
}

TEST(BoundedQueue, PushBlocksUntilSpace) {
    BoundedQueue<int> q(1);
    q.push(1);
    std::atomic<bool> pushed{false};
    std::thread t([&] {
        q.push(2);
        pushed = true;
    });
    std::this_thread::sleep_for(50ms);
    EXPECT_FALSE(pushed.load());
    int x;
    EXPECT_TRUE(q.pop(x));
    t.join();
    EXPECT_TRUE(pushed.load());
    EXPECT_TRUE(q.pop(x));
    EXPECT_EQ(x, 2);
}

// ---- False-sharing benchmark (correctness only, timing is in bench_main) -----

TEST(FalseSharing, CountsEveryIncrement) {
    for (bool padded : {false, true}) {
        const auto r = run_false_sharing(padded, 8, 20'000);
        EXPECT_EQ(r.total, 8u * 20'000u) << (padded ? "padded" : "packed");
        EXPECT_GT(r.seconds, 0.0);
    }
}
