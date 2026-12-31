#include "broadcast_ring.hpp"

#include <gtest/gtest.h>

#include <cstdint>
#include <latch>
#include <memory>
#include <string>
#include <thread>
#include <vector>

namespace {

struct Msg {
    std::uint64_t number = 0;
    std::uint64_t words[5] = {};
    std::uint32_t tail = 0;

    static Msg Make(std::uint64_t n) {
        Msg m;
        m.number = n;
        for (std::uint64_t i = 0; i < 5; ++i) m.words[i] = n * 7 + i;
        m.tail = static_cast<std::uint32_t>(~n);
        return m;
    }
    bool Intact() const {
        const Msg m = Make(number);
        bool ok = tail == m.tail;
        for (int i = 0; i < 5; ++i) ok = ok && words[i] == m.words[i];
        return ok;
    }
};

}  // namespace

TEST(BroadcastRing, EmptyAtFirst) {
    BroadcastRing<int, 8> ring;
    BroadcastRing<int, 8>::Reader r(ring);
    int x = 99;
    EXPECT_EQ(r.poll(x), Poll::kEmpty);
    EXPECT_EQ(x, 99);
}

TEST(BroadcastRing, EveryReaderGetsEveryMessage) {
    BroadcastRing<int, 8> ring;
    BroadcastRing<int, 8>::Reader a(ring), b(ring);
    int x = -1;
    for (int i = 0; i < 100; i += 4) {
        for (int k = 0; k < 4; ++k) ring.publish(i + k);
        for (auto* r : {&a, &b}) {
            for (int k = 0; k < 4; ++k) {
                ASSERT_EQ(r->poll(x), Poll::kItem);
                ASSERT_EQ(x, i + k);
            }
            ASSERT_EQ(r->poll(x), Poll::kEmpty);
            ASSERT_EQ(r->skipped(), 0u);
        }
    }
}

TEST(BroadcastRing, AFullRingLosesNothing) {
    BroadcastRing<int, 8> ring;
    BroadcastRing<int, 8>::Reader r(ring);
    for (int i = 0; i < 8; ++i) ring.publish(i);
    int x = -1;
    for (int i = 0; i < 8; ++i) {
        ASSERT_EQ(r.poll(x), Poll::kItem);
        ASSERT_EQ(x, i);
    }
    EXPECT_EQ(r.poll(x), Poll::kEmpty);
}

TEST(BroadcastRing, ALateReaderStartsWithTheNextMessage) {
    BroadcastRing<int, 8> ring;
    for (int i = 0; i < 20; ++i) ring.publish(i);
    BroadcastRing<int, 8>::Reader r(ring);
    int x = -1;
    EXPECT_EQ(r.poll(x), Poll::kEmpty);
    ring.publish(20);
    ASSERT_EQ(r.poll(x), Poll::kItem);
    EXPECT_EQ(x, 20);
}

TEST(BroadcastRing, ALappedReaderJumpsToTheOldestMessageLeft) {
    for (int published : {9, 13, 16, 17, 1000}) {
        BroadcastRing<int, 8> ring;
        BroadcastRing<int, 8>::Reader r(ring);
        for (int i = 0; i < published; ++i) ring.publish(i);
        int x = -1;
        ASSERT_EQ(r.poll(x), Poll::kLapped);
        ASSERT_EQ(x, -1);
        ASSERT_EQ(r.skipped(), static_cast<std::uint64_t>(published - 8));
        for (int i = published - 8; i < published; ++i) {
            ASSERT_EQ(r.poll(x), Poll::kItem);
            ASSERT_EQ(x, i);
        }
        ASSERT_EQ(r.poll(x), Poll::kEmpty);
    }
}

// Small ring, so that readers do get lapped. Whatever happens, received + skipped must add up.
TEST(BroadcastRingThreads, NothingTornNothingUnaccountedFor) {
    constexpr std::uint64_t kMessages = 400'000;
    constexpr int kReaders = 3;
    using Ring = BroadcastRing<Msg, 64>;
    auto ring = std::make_unique<Ring>();
    std::vector<std::string> errors(kReaders);
    std::latch attached{kReaders + 1};
    std::vector<std::thread> readers;
    for (int t = 0; t < kReaders; ++t)
        readers.emplace_back([&, t] {
            Ring::Reader r(*ring);
            attached.arrive_and_wait();
            std::uint64_t received = 0;
            while (received + r.skipped() < kMessages) {
                const std::uint64_t skipped = r.skipped();
                Msg m;
                switch (r.poll(m)) {
                    case Poll::kEmpty:
                        std::this_thread::yield();
                        break;
                    case Poll::kLapped:
                        if (r.skipped() == skipped) errors[t] = "lapped, but nothing skipped";
                        break;
                    case Poll::kItem:
                        if (!m.Intact()) errors[t] = "torn message";
                        else if (m.number != received + skipped) errors[t] = "wrong message";
                        ++received;
                        break;
                }
                if (!errors[t].empty()) return;
            }
            if (received + r.skipped() != kMessages) errors[t] = "skipped too many";
        });
    attached.arrive_and_wait();
    for (std::uint64_t i = 0; i < kMessages; ++i) ring->publish(Msg::Make(i));
    for (auto& th : readers) th.join();
    for (const auto& e : errors) EXPECT_EQ(e, "");
}
