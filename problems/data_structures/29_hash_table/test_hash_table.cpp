#include "hash_table.h"

#include <gtest/gtest.h>

#include <algorithm>
#include <cstdint>
#include <memory>
#include <random>
#include <unordered_map>
#include <vector>

namespace {

struct Deleter {
    void operator()(hash_table* t) const { ht_destroy(t); }
};
using Table = std::unique_ptr<hash_table, Deleter>;

bool IsPow2(std::size_t x) { return x && !(x & (x - 1)); }

}  // namespace

TEST(HashTable, CreateRoundsCapacity) {
    for (std::size_t want : {0, 1, 7, 8, 9, 100, 1024}) {
        Table t(ht_create(want));
        ASSERT_NE(t, nullptr) << "ht_create not implemented or failed";
        EXPECT_TRUE(IsPow2(ht_capacity(t.get()))) << want;
        EXPECT_GE(ht_capacity(t.get()), std::max<std::size_t>(want, 8));
        EXPECT_EQ(ht_size(t.get()), 0u);
    }
    ht_destroy(nullptr);
}

TEST(HashTable, PutGetRemoveBasics) {
    Table t(ht_create(8));
    ASSERT_NE(t, nullptr) << "ht_create not implemented or failed";
    uint64_t v = 0;
    EXPECT_EQ(ht_get(t.get(), 5, &v), 0);
    EXPECT_EQ(ht_put(t.get(), 5, 50), 1);
    EXPECT_EQ(ht_put(t.get(), 5, 55), 0) << "second put of a key replaces its value";
    EXPECT_EQ(ht_size(t.get()), 1u);
    EXPECT_EQ(ht_get(t.get(), 5, &v), 1);
    EXPECT_EQ(v, 55u);
    EXPECT_EQ(ht_get(t.get(), 5, nullptr), 1);
    EXPECT_EQ(ht_remove(t.get(), 5), 1);
    EXPECT_EQ(ht_remove(t.get(), 5), 0);
    EXPECT_EQ(ht_get(t.get(), 5, &v), 0);
    EXPECT_EQ(ht_size(t.get()), 0u);
}

TEST(HashTable, EveryKeyValueIsLegal) {
    Table t(ht_create(8));
    ASSERT_NE(t, nullptr) << "ht_create not implemented or failed";
    const uint64_t keys[] = {0, 1, UINT64_MAX, UINT64_MAX - 1, 1ull << 63};
    for (uint64_t k : keys) EXPECT_EQ(ht_put(t.get(), k, ~k), 1) << k;
    for (uint64_t k : keys) {
        uint64_t v = 0;
        ASSERT_EQ(ht_get(t.get(), k, &v), 1) << k;
        EXPECT_EQ(v, ~k);
    }
    EXPECT_EQ(ht_remove(t.get(), 0), 1);
    EXPECT_EQ(ht_get(t.get(), 0, nullptr), 0);
    EXPECT_EQ(ht_get(t.get(), UINT64_MAX, nullptr), 1);
}

// A key placed after a collision chain must stay reachable when an earlier key in
// the chain is removed: that's what tombstones are for.
TEST(HashTable, RemoveKeepsLaterProbesWorking) {
    Table t(ht_create(1024));
    ASSERT_NE(t, nullptr) << "ht_create not implemented or failed";
    for (uint64_t k = 0; k < 600; ++k) ASSERT_EQ(ht_put(t.get(), k, k * 2), 1);
    for (uint64_t k = 0; k < 600; k += 2) ASSERT_EQ(ht_remove(t.get(), k), 1);
    for (uint64_t k = 1; k < 600; k += 2) {
        uint64_t v = 0;
        ASSERT_EQ(ht_get(t.get(), k, &v), 1) << "lost key " << k;
        EXPECT_EQ(v, k * 2);
    }
    EXPECT_EQ(ht_size(t.get()), 300u);
}

TEST(HashTable, GrowsAndKeepsLoadFactor) {
    Table t(ht_create(8));
    ASSERT_NE(t, nullptr) << "ht_create not implemented or failed";
    for (uint64_t k = 0; k < 100000; ++k) {
        ASSERT_EQ(ht_put(t.get(), k * 0x9E3779B97F4A7C15ull, k), 1);
        ASSERT_LE(ht_size(t.get()) * 4, ht_capacity(t.get()) * 3) << "load factor above 0.75";
        ASSERT_TRUE(IsPow2(ht_capacity(t.get())));
    }
    for (uint64_t k = 0; k < 100000; ++k) {
        uint64_t v = 0;
        ASSERT_EQ(ht_get(t.get(), k * 0x9E3779B97F4A7C15ull, &v), 1);
        ASSERT_EQ(v, k);
    }
}

// Keys k << 20 have 20 zero low bits. A hash that only masks the low bits of the key
// (the identity) sends them all to a handful of slots, and linear probing turns that
// into one huge cluster.
TEST(HashTable, StridedKeysDoNotCluster) {
    Table t(ht_create(8));
    ASSERT_NE(t, nullptr) << "ht_create not implemented or failed";
    const int n = 50000;
    for (uint64_t k = 0; k < static_cast<uint64_t>(n); ++k) ASSERT_EQ(ht_put(t.get(), k << 20, k), 1);
    std::size_t total = 0;
    for (uint64_t k = 0; k < static_cast<uint64_t>(n); ++k) total += ht_probe_length(t.get(), k << 20);
    // Knuth: a successful search at load factor a averages (1 + 1/(1-a)) / 2 probes,
    // 2.5 at a = 0.75. Allow some slack for an imperfect hash.
    EXPECT_LT(static_cast<double>(total) / n, 4.0) << "keys k << 20 pile up: the hash doesn't mix the high bits";
}

// Steady-state churn: 1000 to 1100 live keys, a million inserts and removes. Tombstones
// must be cleaned up, so the table neither grows without bound nor slows to a crawl.
TEST(HashTable, ChurnDoesNotAccumulateTombstones) {
    Table t(ht_create(8));
    ASSERT_NE(t, nullptr) << "ht_create not implemented or failed";
    std::vector<uint64_t> live;
    std::mt19937_64 rng(7);
    for (int i = 0; i < 1000000; ++i) {
        const bool insert = live.size() < 1000 || (live.size() < 1100 && (rng() & 1));
        if (insert) {
            const uint64_t k = rng();
            if (ht_put(t.get(), k, i) == 1) live.push_back(k);
        } else {
            const std::size_t j = rng() % live.size();
            ASSERT_EQ(ht_remove(t.get(), live[j]), 1);
            live[j] = live.back();
            live.pop_back();
        }
    }
    EXPECT_EQ(ht_size(t.get()), live.size());
    EXPECT_LE(ht_capacity(t.get()), 4096u) << "capacity kept growing under churn";
    // A miss must end at an empty slot quickly, not walk a table full of tombstones.
    std::size_t total = 0;
    for (int i = 0; i < 10000; ++i) total += ht_probe_length(t.get(), rng());
    EXPECT_LT(static_cast<double>(total) / 10000, 16.0) << "misses walk long tombstone runs";
}

TEST(HashTable, RandomOpsMatchUnorderedMap) {
    Table t(ht_create(8));
    ASSERT_NE(t, nullptr) << "ht_create not implemented or failed";
    std::unordered_map<uint64_t, uint64_t> ref;
    std::mt19937_64 rng(2026);
    for (int i = 0; i < 300000; ++i) {
        const uint64_t k = rng() % 5000;  // small key space: lots of hits, updates and removes
        const auto op = rng() % 3;
        if (op == 0) {
            const int r = ht_put(t.get(), k, i);
            ASSERT_EQ(r, ref.count(k) ? 0 : 1);
            ref[k] = i;
        } else if (op == 1) {
            ASSERT_EQ(ht_remove(t.get(), k), static_cast<int>(ref.erase(k)));
        } else {
            uint64_t v = 0;
            const auto it = ref.find(k);
            ASSERT_EQ(ht_get(t.get(), k, &v), it != ref.end() ? 1 : 0);
            if (it != ref.end()) {
                ASSERT_EQ(v, it->second);
            }
        }
        ASSERT_EQ(ht_size(t.get()), ref.size());
    }
}
