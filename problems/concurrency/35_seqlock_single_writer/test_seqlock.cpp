#include "seqlock.hpp"

#include <gtest/gtest.h>

#include <array>
#include <atomic>
#include <cstdint>
#include <cstring>
#include <latch>
#include <string>
#include <thread>
#include <vector>

namespace {

// A top-of-book quote. Every field follows from version, so a torn copy shows.
struct Quote {
    std::uint64_t version = 0;
    std::uint64_t bid_px = 0, ask_px = 0;
    std::uint32_t bid_qty = 0, ask_qty = 0;
    std::uint64_t more[8] = {};

    static Quote Make(std::uint64_t v) {
        Quote q;
        q.version = v;
        q.bid_px = v * 3;
        q.ask_px = v * 3 + 1;
        q.bid_qty = static_cast<std::uint32_t>(v);
        q.ask_qty = static_cast<std::uint32_t>(~v);
        for (std::uint64_t i = 0; i < 8; ++i) q.more[i] = v ^ (i + 1);
        return q;
    }
    bool Intact() const {
        const Quote q = Make(version);
        bool ok = bid_px == q.bid_px && ask_px == q.ask_px && bid_qty == q.bid_qty && ask_qty == q.ask_qty;
        for (int i = 0; i < 8; ++i) ok = ok && more[i] == q.more[i];
        return ok;
    }
};

}  // namespace

TEST(Seqlock, StartsWithTheInitialValue) {
    const Seqlock<Quote> s(Quote::Make(7));
    EXPECT_EQ(s.load().version, 7u);
    EXPECT_TRUE(s.load().Intact());
    EXPECT_EQ(s.sequence(), 0u);
}

TEST(Seqlock, EachStoreAddsTwoToTheSequence) {
    Seqlock<Quote> s(Quote::Make(0));
    for (std::uint64_t i = 1; i <= 100; ++i) {
        s.store(Quote::Make(i));
        ASSERT_EQ(s.sequence(), 2 * i);
        ASSERT_EQ(s.load().version, i);
    }
}

TEST(Seqlock, TryLoadSucceedsWhenNobodyWrites) {
    Seqlock<Quote> s;
    s.store(Quote::Make(5));
    Quote q;
    ASSERT_TRUE(s.try_load(q));
    EXPECT_EQ(q.version, 5u);
    EXPECT_EQ(s.sequence(), 2u) << "a reader must not change the sequence number";
}

// Sizes that are not a multiple of 8. The asan preset catches a copy that runs past the end.
TEST(Seqlock, OddSizes) {
    const auto check = [](auto value) {
        std::memset(value.data(), 0x5a, value.size());
        value.back() = 1;
        Seqlock<decltype(value)> s;
        s.store(value);
        EXPECT_EQ(s.load(), value) << "size " << sizeof(value);
    };
    check(std::array<unsigned char, 1>{});
    check(std::array<unsigned char, 7>{});
    check(std::array<unsigned char, 9>{});
    check(std::array<unsigned char, 100>{});
}

TEST(SeqlockThreads, ReadersNeverSeeATornOrOlderValue) {
    constexpr int kReaders = 4;
    constexpr std::uint64_t kStores = 300'000;
    Seqlock<Quote> s(Quote::Make(0));
    std::vector<std::string> errors(kReaders);
    std::latch start{kReaders + 1};
    std::vector<std::thread> readers;
    for (int r = 0; r < kReaders; ++r)
        readers.emplace_back([&, r] {
            start.arrive_and_wait();
            std::uint64_t last = 0;
            while (last != kStores) {
                const Quote q = s.load();
                if (!q.Intact()) {
                    errors[r] = "torn value";
                    return;
                }
                if (q.version < last) {
                    errors[r] = "went back to an older value";
                    return;
                }
                last = q.version;
            }
        });
    start.arrive_and_wait();
    for (std::uint64_t i = 1; i <= kStores; ++i) s.store(Quote::Make(i));
    for (auto& t : readers) t.join();
    for (const auto& e : errors) EXPECT_EQ(e, "");
}
