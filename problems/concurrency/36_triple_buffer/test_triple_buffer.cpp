#include "triple_buffer.hpp"

#include <gtest/gtest.h>

#include <atomic>
#include <cstdint>
#include <set>
#include <string>
#include <thread>
#include <vector>

namespace {

struct Block {
    std::uint64_t version = 0;
    std::uint64_t words[16] = {};  // plain on purpose: only the swap may order them

    void Fill(std::uint64_t v) {
        version = v;
        for (auto& w : words) w = v;
    }
    bool Intact() const {
        for (auto w : words)
            if (w != version) return false;
        return true;
    }
};

}  // namespace

TEST(TripleBuffer, NothingNewAtFirst) {
    TripleBuffer<int> b;
    EXPECT_FALSE(b.update());
    EXPECT_EQ(b.read_buffer(), 0);
}

TEST(TripleBuffer, EachValueIsNewOnce) {
    TripleBuffer<int> b;
    for (int i = 1; i <= 100; ++i) {
        b.write_buffer() = i;
        ASSERT_FALSE(b.update()) << "not published yet";
        b.publish();
        ASSERT_TRUE(b.update());
        ASSERT_EQ(b.read_buffer(), i);
        ASSERT_FALSE(b.update()) << "the same value was reported as new twice";
        ASSERT_EQ(b.read_buffer(), i);
    }
}

TEST(TripleBuffer, ReaderSkipsToTheNewest) {
    TripleBuffer<int> b;
    for (int i = 1; i <= 10; ++i) {
        b.write_buffer() = i;
        b.publish();
    }
    ASSERT_TRUE(b.update());
    EXPECT_EQ(b.read_buffer(), 10);
}

TEST(TripleBuffer, WriterNeverTouchesTheReadersBuffer) {
    TripleBuffer<std::vector<int>> b;
    b.write_buffer().assign(100, 1);
    b.publish();
    ASSERT_TRUE(b.update());
    const std::vector<int>& held = b.read_buffer();
    for (int i = 2; i < 50; ++i) {
        ASSERT_NE(&b.write_buffer(), &held);
        b.write_buffer().assign(100, i);
        b.publish();
        ASSERT_EQ(held, std::vector<int>(100, 1));
    }
}

TEST(TripleBuffer, BuffersAreOnSeparateCacheLines) {
    TripleBuffer<char> b;
    std::set<std::uintptr_t> lines{reinterpret_cast<std::uintptr_t>(&b.read_buffer()) / 64};
    lines.insert(reinterpret_cast<std::uintptr_t>(&b.write_buffer()) / 64);
    b.publish();
    lines.insert(reinterpret_cast<std::uintptr_t>(&b.write_buffer()) / 64);
    EXPECT_EQ(lines.size(), 3u);
}

TEST(TripleBufferThreads, ReaderSeesWholeValuesInOrder) {
    constexpr std::uint64_t kValues = 500'000;
    TripleBuffer<Block> b;
    std::string error;
    std::thread reader([&] {
        std::uint64_t last = 0;
        while (last != kValues) {
            if (!b.update()) {
                std::this_thread::yield();
                continue;
            }
            const Block& r = b.read_buffer();
            if (!r.Intact()) {
                error = "torn value";
                return;
            }
            if (r.version <= last) {
                error = "update() returned true without a newer value";
                return;
            }
            last = r.version;
        }
    });
    for (std::uint64_t i = 1; i <= kValues; ++i) {
        b.write_buffer().Fill(i);
        b.publish();
    }
    reader.join();
    EXPECT_EQ(error, "");
}
