#include "spsc.hpp"

#include <gtest/gtest.h>

#include <cstdint>
#include <memory>
#include <mutex>
#include <thread>
#include <vector>

// ---- Spinlock ---------------------------------------------------------------

TEST(Spinlock, TryLock) {
    Spinlock s;
    EXPECT_TRUE(s.try_lock());
    EXPECT_FALSE(s.try_lock()) << "already held";
    s.unlock();
    EXPECT_TRUE(s.try_lock());
    s.unlock();
}

TEST(Spinlock, ProtectsSharedCounterAcrossEightThreads) {
    Spinlock s;
    std::uint64_t counter = 0;  // deliberately not atomic: only the lock protects it
    constexpr unsigned kThreads = 8;
    constexpr std::uint64_t kPerThread = 200'000;
    std::vector<std::thread> threads;
    for (unsigned t = 0; t < kThreads; ++t)
        threads.emplace_back([&] {
            for (std::uint64_t i = 0; i < kPerThread; ++i) {
                std::lock_guard<Spinlock> g(s);
                ++counter;
            }
        });
    for (auto& t : threads) t.join();
    EXPECT_EQ(counter, kThreads * kPerThread);
}

TEST(Spinlock, PublishesDataWrittenUnderTheLock) {
    // Writer fills a buffer under the lock. The reader, once it sees the flag under the
    // lock, must see every byte (acquire on lock, release on unlock).
    Spinlock s;
    std::vector<int> data(1000, 0);
    bool ready = false;
    std::thread writer([&] {
        std::lock_guard<Spinlock> g(s);
        for (int i = 0; i < 1000; ++i) data[i] = i;
        ready = true;
    });
    for (;;) {
        std::lock_guard<Spinlock> g(s);
        if (ready) {
            for (int i = 0; i < 1000; ++i) ASSERT_EQ(data[i], i);
            break;
        }
    }
    writer.join();
}

// ---- SPSC ring: single thread -----------------------------------------------

TEST(SpscRing, DefaultCapacityIs1024) {
    EXPECT_EQ((SpscRing<int>::capacity()), 1024u);
}

TEST(SpscRing, EmptyPopFails) {
    auto r = std::make_unique<SpscRing<int, 8>>();
    int x = 99;
    EXPECT_FALSE(r->try_pop(x));
    EXPECT_EQ(x, 99);
    EXPECT_EQ(r->size_approx(), 0u);
}

TEST(SpscRing, HoldsExactlyCapacityItems) {
    auto r = std::make_unique<SpscRing<int, 8>>();
    for (int i = 0; i < 8; ++i) ASSERT_TRUE(r->try_push(i)) << "item " << i;
    EXPECT_FALSE(r->try_push(8)) << "full at Capacity items";
    EXPECT_EQ(r->size_approx(), 8u);
    int x;
    for (int i = 0; i < 8; ++i) {
        ASSERT_TRUE(r->try_pop(x));
        EXPECT_EQ(x, i);
    }
    EXPECT_FALSE(r->try_pop(x));
}

TEST(SpscRing, WrapsAroundManyTimes) {
    auto r = std::make_unique<SpscRing<std::uint64_t, 4>>();
    std::uint64_t in = 0, out = 0, x;
    for (int round = 0; round < 1000; ++round) {
        while (r->try_push(in)) ++in;
        ASSERT_TRUE(r->try_pop(x));
        ASSERT_EQ(x, out++);
        ASSERT_TRUE(r->try_pop(x));
        ASSERT_EQ(x, out++);
    }
    EXPECT_EQ(r->size_approx(), 4u - 2u);
}

TEST(SpscRing, IndicesOnSeparateCacheLines) {
    auto r = std::make_unique<SpscRing<int>>();
    const auto h = reinterpret_cast<std::uintptr_t>(r->head_address());
    const auto t = reinterpret_cast<std::uintptr_t>(r->tail_address());
    EXPECT_NE(h / kCacheLine, t / kCacheLine) << "head and tail share a cache line";
    const auto lo = reinterpret_cast<std::uintptr_t>(r.get());
    EXPECT_TRUE(h >= lo && h < lo + sizeof(*r));
    EXPECT_TRUE(t >= lo && t < lo + sizeof(*r));
}

// ---- SPSC ring: two threads -------------------------------------------------

TEST(SpscRing, TenMillionItemsInOrder) {
    auto r = std::make_unique<SpscRing<std::uint64_t>>();
    constexpr std::uint64_t kItems = 10'000'000;
    std::thread producer([&] {
        for (std::uint64_t i = 0; i < kItems; ++i)
            while (!r->try_push(i)) std::this_thread::yield();
    });
    std::uint64_t expected = 0, x;
    bool in_order = true;
    while (expected < kItems) {
        if (!r->try_pop(x)) {
            std::this_thread::yield();
            continue;
        }
        if (x != expected) {
            in_order = false;
            break;
        }
        ++expected;
    }
    if (!in_order) {
        // Drain so the producer can finish, then report.
        while (expected < kItems && r->try_pop(x)) ++expected;
    }
    producer.join();
    EXPECT_TRUE(in_order) << "item " << expected << " arrived as " << x;
    EXPECT_EQ(expected, kItems);
}

TEST(SpscRing, PayloadIsPublishedWithTheIndex) {
    // Each item carries a value derived from its sequence number. If the consumer sees
    // the new tail before the slot write, it reads a stale or half-written payload.
    struct Item {
        std::uint64_t seq;
        std::uint64_t check;
    };
    auto r = std::make_unique<SpscRing<Item, 64>>();
    constexpr std::uint64_t kItems = 1'000'000;
    std::thread producer([&] {
        for (std::uint64_t i = 0; i < kItems; ++i)
            while (!r->try_push({i, ~i * 0x9E3779B97F4A7C15ull})) std::this_thread::yield();
    });
    Item it{};
    std::uint64_t bad = kItems;  // first item with a wrong payload
    for (std::uint64_t i = 0; i < kItems; ++i) {
        while (!r->try_pop(it)) std::this_thread::yield();
        if (bad == kItems && (it.seq != i || it.check != ~i * 0x9E3779B97F4A7C15ull)) bad = i;
    }
    producer.join();
    EXPECT_EQ(bad, kItems) << "item " << bad << " had a stale or torn payload";
}
