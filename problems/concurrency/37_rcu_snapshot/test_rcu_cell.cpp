#include "rcu_cell.hpp"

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

namespace {

// A config that counts how many are alive. words is plain on purpose, so ThreadSanitizer
// reports a delete that a reader may still race with.
struct Config {
    explicit Config(std::uint64_t v) : version(v), words(16, v) { live.fetch_add(1); }
    ~Config() { live.fetch_sub(1); }
    bool Intact() const {
        for (auto w : words)
            if (w != version) return false;
        return true;
    }
    std::uint64_t version;
    std::vector<std::uint64_t> words;
    static inline std::atomic<int> live{0};
};

auto Make(std::uint64_t v) { return std::make_unique<const Config>(v); }

bool WaitFor(const std::atomic<bool>& flag, std::chrono::seconds limit = 10s) {
    const auto deadline = std::chrono::steady_clock::now() + limit;
    while (!flag.load()) {
        if (std::chrono::steady_clock::now() > deadline) return false;
        std::this_thread::yield();
    }
    return true;
}

constexpr auto kVersion = [](const Config& c) { return c.version; };

}  // namespace

TEST(RcuCell, ReadsTheCurrentObject) {
    {
        RcuCell<Config> cell(Make(1));
        auto r = cell.attach();
        EXPECT_EQ(r.read(kVersion), 1u);
        cell.update(Make(2));
        EXPECT_EQ(r.read(kVersion), 2u);
        EXPECT_EQ(Config::live.load(), 1) << "update() must delete the old object";
    }
    EXPECT_EQ(Config::live.load(), 0);
}

TEST(RcuCell, SlotsAreLimitedAndReused) {
    RcuCell<Config, 2> cell(Make(1));
    auto a = cell.attach();
    for (int i = 0; i < 100; ++i) {
        auto b = cell.attach();
        ASSERT_THROW((void)cell.attach(), std::runtime_error);
        ASSERT_EQ(b.read(kVersion), 1u);
    }
}

TEST(RcuCell, ACallbackThatThrowsEndsTheRead) {
    RcuCell<Config> cell(Make(1));
    auto r = cell.attach();
    EXPECT_THROW(r.read([](const Config&) -> int { throw std::out_of_range("callback"); }), std::out_of_range);
    cell.update(Make(2));  // hangs if the slot still looks busy
    EXPECT_EQ(r.read(kVersion), 2u);
}

// A reader holds the old object. update() must wait for it, but not for a reader that
// arrived after the swap.
TEST(RcuCellThreads, GracePeriodWaitsForOldReadersOnly) {
    {
        RcuCell<Config> cell(Make(1));
        std::atomic<bool> old_inside{false}, release_old{false}, new_inside{false}, release_new{false}, updated{false};
        std::atomic<bool> old_ok{false};
        std::thread old_reader([&] {
            auto r = cell.attach();
            r.read([&](const Config& c) {
                old_inside = true;
                WaitFor(release_old, 30s);
                old_ok = c.version == 1 && c.Intact();
                return 0;
            });
        });
        ASSERT_TRUE(WaitFor(old_inside));
        std::thread writer([&] {
            cell.update(Make(2));
            updated = true;
        });
        std::thread new_reader([&] {
            auto r = cell.attach();
            const auto deadline = std::chrono::steady_clock::now() + 10s;
            while (r.read(kVersion) != 2 && std::chrono::steady_clock::now() < deadline) std::this_thread::yield();
            // The new epoch starts a moment after the swap, so give the writer time to get there.
            std::this_thread::sleep_for(50ms);
            r.read([&](const Config& c) {
                new_inside = c.version == 2;
                WaitFor(release_new, 30s);
                return 0;
            });
        });
        EXPECT_TRUE(WaitFor(new_inside)) << "a new reader never saw the new object while an old reader was active";
        EXPECT_FALSE(updated.load()) << "update() returned while a reader still had the old object";
        EXPECT_EQ(Config::live.load(), 2);
        release_old = true;
        EXPECT_TRUE(WaitFor(updated)) << "update() waits for a reader that arrived after the swap";
        EXPECT_EQ(Config::live.load(), 1);
        release_new = true;
        old_reader.join();
        writer.join();
        new_reader.join();
        EXPECT_TRUE(old_ok.load()) << "the old object changed under its reader";
    }
    EXPECT_EQ(Config::live.load(), 0);
}

TEST(RcuCellThreads, ReadersNeverSeeADeletedObject) {
    constexpr int kReaders = 4;
    constexpr std::uint64_t kUpdates = 5'000;
    {
        RcuCell<Config> cell(Make(0));
        std::vector<std::string> errors(kReaders);
        std::vector<std::thread> readers;
        for (int t = 0; t < kReaders; ++t)
            readers.emplace_back([&, t] {
                auto r = cell.attach();
                std::uint64_t last = 0;
                while (last != kUpdates && errors[t].empty()) {
                    r.read([&](const Config& c) {
                        if (!c.Intact()) errors[t] = "broken object";
                        if (c.version < last) errors[t] = "went back to an older object";
                        last = c.version;
                        return 0;
                    });
                }
            });
        for (std::uint64_t i = 1; i <= kUpdates; ++i) {
            cell.update(Make(i));
            ASSERT_EQ(Config::live.load(), 1) << "old objects pile up";
        }
        for (auto& t : readers) t.join();
        for (const auto& e : errors) EXPECT_EQ(e, "");
    }
    EXPECT_EQ(Config::live.load(), 0);
}
