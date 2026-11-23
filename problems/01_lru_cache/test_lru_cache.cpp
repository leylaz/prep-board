#include "lru_cache.hpp"

#include <gtest/gtest.h>

#include <algorithm>
#include <cstdint>
#include <list>
#include <random>
#include <utility>

TEST(LRUCache, MissOnEmpty) {
    LRUCache c(2);
    EXPECT_EQ(c.get(1), std::nullopt);
    EXPECT_EQ(c.size(), 0u);
    EXPECT_EQ(c.capacity(), 2u);
}

TEST(LRUCache, BasicHitsAndMisses) {
    LRUCache c(2);
    c.put(1, 10);
    c.put(2, 20);
    EXPECT_EQ(c.get(1), 10);
    EXPECT_EQ(c.get(2), 20);
    EXPECT_EQ(c.get(3), std::nullopt);
    EXPECT_EQ(c.size(), 2u);
}

TEST(LRUCache, EvictsLeastRecentlyUsed) {
    LRUCache c(3);
    c.put(1, 1);
    c.put(2, 2);
    c.put(3, 3);
    c.put(4, 4);  // evicts 1
    EXPECT_EQ(c.get(1), std::nullopt);
    EXPECT_EQ(c.get(2), 2);
    EXPECT_EQ(c.get(3), 3);
    EXPECT_EQ(c.get(4), 4);
    EXPECT_EQ(c.size(), 3u);
}

TEST(LRUCache, GetRefreshesRecency) {
    LRUCache c(2);
    c.put(1, 1);
    c.put(2, 2);
    EXPECT_EQ(c.get(1), 1);  // order (MRU first): 1, 2
    c.put(3, 3);             // evicts 2
    EXPECT_EQ(c.get(2), std::nullopt);
    EXPECT_EQ(c.get(1), 1);
    EXPECT_EQ(c.get(3), 3);
}

TEST(LRUCache, UpdateExistingKeyRefreshesRecencyAndValue) {
    LRUCache c(2);
    c.put(1, 1);
    c.put(2, 2);
    c.put(1, 100);  // update, 1 becomes MRU, no eviction
    EXPECT_EQ(c.size(), 2u);
    c.put(3, 3);    // evicts 2
    EXPECT_EQ(c.get(2), std::nullopt);
    EXPECT_EQ(c.get(1), 100);
    EXPECT_EQ(c.get(3), 3);
}

TEST(LRUCache, MissDoesNotChangeRecency) {
    LRUCache c(2);
    c.put(1, 1);
    c.put(2, 2);
    EXPECT_EQ(c.get(42), std::nullopt);
    c.put(3, 3);  // still evicts 1
    EXPECT_EQ(c.get(1), std::nullopt);
    EXPECT_EQ(c.get(2), 2);
}

TEST(LRUCache, CapacityOne) {
    LRUCache c(1);
    c.put(1, 1);
    EXPECT_EQ(c.get(1), 1);
    c.put(2, 2);
    EXPECT_EQ(c.get(1), std::nullopt);
    EXPECT_EQ(c.get(2), 2);
    c.put(2, 22);
    EXPECT_EQ(c.get(2), 22);
    EXPECT_EQ(c.size(), 1u);
}

TEST(LRUCache, NegativeAndExtremeKeys) {
    LRUCache c(3);
    c.put(-1, 7);
    c.put(INT32_MIN, 8);
    c.put(INT32_MAX, 9);
    EXPECT_EQ(c.get(-1), 7);
    EXPECT_EQ(c.get(INT32_MIN), 8);
    EXPECT_EQ(c.get(INT32_MAX), 9);
}

namespace {

// Slow O(capacity) reference: front of the list is most recently used.
class ReferenceLRU {
public:
    explicit ReferenceLRU(std::size_t cap) : cap_(cap) {}

    std::optional<int> get(int key) {
        auto it = find(key);
        if (it == items_.end()) return std::nullopt;
        items_.splice(items_.begin(), items_, it);
        return items_.front().second;
    }

    void put(int key, int value) {
        auto it = find(key);
        if (it != items_.end()) {
            it->second = value;
            items_.splice(items_.begin(), items_, it);
            return;
        }
        if (items_.size() == cap_) items_.pop_back();
        items_.emplace_front(key, value);
    }

    std::size_t size() const { return items_.size(); }

private:
    std::list<std::pair<int, int>>::iterator find(int key) {
        return std::find_if(items_.begin(), items_.end(),
                            [key](const auto& kv) { return kv.first == key; });
    }

    std::size_t cap_;
    std::list<std::pair<int, int>> items_;
};

}  // namespace

class LRUCacheRandomized : public ::testing::TestWithParam<std::size_t> {};

TEST_P(LRUCacheRandomized, MatchesReference) {
    const std::size_t cap = GetParam();
    LRUCache c(cap);
    ReferenceLRU ref(cap);

    std::mt19937 rng(12345);
    // Key range ~2x capacity gives a healthy mix of hits and evictions.
    std::uniform_int_distribution<int> key_dist(0, static_cast<int>(2 * cap));
    std::uniform_int_distribution<int> val_dist(-1'000'000, 1'000'000);
    std::bernoulli_distribution do_put(0.5);

    for (int i = 0; i < 100'000; ++i) {
        const int key = key_dist(rng);
        if (do_put(rng)) {
            const int value = val_dist(rng);
            c.put(key, value);
            ref.put(key, value);
        } else {
            ASSERT_EQ(c.get(key), ref.get(key)) << "op " << i << " key " << key;
        }
        ASSERT_EQ(c.size(), ref.size()) << "op " << i;
    }
}

INSTANTIATE_TEST_SUITE_P(Capacities, LRUCacheRandomized, ::testing::Values(1, 2, 7, 64, 512));
