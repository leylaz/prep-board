#include "allocators.h"

#include <gtest/gtest.h>

#include <algorithm>
#include <atomic>
#include <cstdint>
#include <cstdlib>
#include <cstring>
#include <iterator>
#include <set>
#include <thread>
#include <vector>

namespace {

bool Aligned(const void* p, std::size_t a) { return reinterpret_cast<std::uintptr_t>(p) % a == 0; }
std::uintptr_t Addr(const void* p) { return reinterpret_cast<std::uintptr_t>(p); }

std::size_t MinCapacity(std::size_t mem_size, std::size_t obj_size) {
    const std::size_t slot = (std::max<std::size_t>(obj_size, 8) + 15) / 16 * 16;
    return (mem_size - 128) / slot;
}

// Heap buffer with 64 spare bytes, so aligned() can return a 64-byte-aligned start.
struct Buffer {
    explicit Buffer(std::size_t n) : bytes(n + 64) {}
    unsigned char* aligned() { return bytes.data() + (64 - Addr(bytes.data()) % 64) % 64; }
    std::vector<unsigned char> bytes;
};

}  // namespace

// ---- 1. aligned_malloc -------------------------------------------------------------

TEST(AlignedMalloc, AlignsAndIsWritable) {
    std::vector<void*> ps;
    for (std::size_t align : {1, 2, 4, 8, 16, 32, 64, 128, 4096, 1 << 16, 1 << 21}) {
        for (std::size_t size : {1, 63, 64, 1000}) {
            void* p = aligned_malloc(size, align);
            ASSERT_NE(p, nullptr) << "aligned_malloc not implemented or failed, align " << align;
            EXPECT_TRUE(Aligned(p, align)) << "align " << align;
            std::memset(p, 0x5A, size);  // ASan catches writes past what malloc gave you
            ps.push_back(p);
        }
    }
    for (void* p : ps) aligned_free(p);  // ASan catches a free of the wrong pointer
}

TEST(AlignedMalloc, RejectsBadArguments) {
    void* ok = aligned_malloc(16, 64);
    ASSERT_NE(ok, nullptr) << "aligned_malloc not implemented or failed";
    aligned_free(ok);
    EXPECT_EQ(aligned_malloc(16, 0), nullptr);
    EXPECT_EQ(aligned_malloc(16, 3), nullptr);
    EXPECT_EQ(aligned_malloc(16, 48), nullptr);
    EXPECT_EQ(aligned_malloc(SIZE_MAX, 64), nullptr);       // size + padding overflows
    EXPECT_EQ(aligned_malloc(SIZE_MAX - 8, 4096), nullptr); // same, with a big alignment
    aligned_free(nullptr);
}

// ---- 2. Fixed-size pool ------------------------------------------------------------

class PoolSizes : public ::testing::TestWithParam<std::size_t> {};

TEST_P(PoolSizes, AllocatesEveryObjectExactlyOnce) {
    const std::size_t obj = GetParam();
    Buffer buf(64 << 10);
    pool* p = pool_create(buf.aligned(), 64 << 10, obj);
    ASSERT_NE(p, nullptr) << "pool_create not implemented or failed";
    const std::size_t cap = pool_capacity(p);
    EXPECT_GE(cap, MinCapacity(64 << 10, obj));
    EXPECT_EQ(pool_available(p), cap);

    for (int round = 0; round < 3; ++round) {
        std::set<std::uintptr_t> seen;
        std::vector<void*> objs;
        while (void* o = pool_alloc(p)) {
            ASSERT_TRUE(Aligned(o, 16));
            ASSERT_GE(Addr(o), Addr(buf.aligned()));
            ASSERT_LE(Addr(o) + obj, Addr(buf.aligned()) + (64 << 10));
            ASSERT_TRUE(seen.insert(Addr(o)).second) << "object handed out twice";
            std::memset(o, 0xC3, obj);  // users may overwrite the whole object, free-list link included
            objs.push_back(o);
        }
        ASSERT_EQ(objs.size(), cap) << "round " << round;
        EXPECT_EQ(pool_available(p), 0u);
        // Objects must not overlap: each slot is at least obj bytes apart.
        for (auto it = seen.begin(); std::next(it) != seen.end(); ++it) ASSERT_GE(*std::next(it) - *it, obj);
        // Free in a scrambled order.
        for (std::size_t i = 0; i < objs.size(); i += 2) pool_free(p, objs[i]);
        for (std::size_t i = 1; i < objs.size(); i += 2) pool_free(p, objs[i]);
        EXPECT_EQ(pool_available(p), cap);
    }
    pool_free(p, nullptr);
    EXPECT_EQ(pool_available(p), cap);
}

INSTANTIATE_TEST_SUITE_P(ObjectSizes, PoolSizes, ::testing::Values(1, 8, 16, 24, 64, 100, 4096));

TEST(Pool, RejectsBadArguments) {
    Buffer buf(4096);
    EXPECT_EQ(pool_create(nullptr, 4096, 64), nullptr);
    EXPECT_EQ(pool_create(buf.aligned(), 4096, 0), nullptr);
    EXPECT_EQ(pool_create(buf.aligned(), 16, 64), nullptr);       // no room for even one object
    EXPECT_EQ(pool_create(buf.aligned(), 4096, 8192), nullptr);
    EXPECT_NE(pool_create(buf.aligned(), 4096, 64), nullptr) << "pool_create not implemented or failed";
}

TEST(Pool, FreedObjectIsReused) {
    Buffer buf(4096);
    pool* p = pool_create(buf.aligned(), 4096, 32);
    ASSERT_NE(p, nullptr) << "pool_create not implemented or failed";
    std::vector<void*> objs;
    while (void* o = pool_alloc(p)) objs.push_back(o);
    ASSERT_FALSE(objs.empty());
    pool_free(p, objs[3 % objs.size()]);
    EXPECT_EQ(pool_alloc(p), objs[3 % objs.size()]);
    EXPECT_EQ(pool_alloc(p), nullptr);
}

// ---- 3. Bump allocator -------------------------------------------------------------

TEST(Arena, AlignsAbsoluteAddresses) {
    Buffer buf(8192);
    arena* a = arena_create(buf.aligned() + 1, 8000);  // deliberately misaligned start
    ASSERT_NE(a, nullptr) << "arena_create not implemented or failed";
    void* prev_end = nullptr;
    for (std::size_t align : {1, 8, 2, 64, 16, 256, 4}) {
        auto* q = static_cast<unsigned char*>(arena_alloc(a, 10, align));
        ASSERT_NE(q, nullptr) << "align " << align;
        EXPECT_TRUE(Aligned(q, align)) << "align " << align;
        if (prev_end) {
            EXPECT_GE(Addr(q), Addr(prev_end)) << "allocations must not overlap";
        }
        std::memset(q, 0x11, 10);
        prev_end = q + 10;
    }
    EXPECT_EQ(arena_alloc(a, 8, 0), nullptr);
    EXPECT_EQ(arena_alloc(a, 8, 24), nullptr);
}

TEST(Arena, FillsExactlyAndFailsCleanly) {
    Buffer buf(4096);
    arena* a = arena_create(buf.aligned(), 4096);
    ASSERT_NE(a, nullptr) << "arena_create not implemented or failed";
    std::size_t total = 0;
    while (arena_alloc(a, 16, 16)) total += 16;
    EXPECT_GE(total, 4096u - 128u) << "control block should take at most 128 B";
    EXPECT_EQ(arena_alloc(a, 16, 16), nullptr);
    EXPECT_EQ(arena_alloc(a, SIZE_MAX, 1), nullptr);
    EXPECT_EQ(arena_alloc(a, SIZE_MAX - 4, 64), nullptr);
}

TEST(Arena, ZeroSizeIsValid) {
    Buffer buf(4096);
    arena* a = arena_create(buf.aligned(), 4096);
    ASSERT_NE(a, nullptr) << "arena_create not implemented or failed";
    void* z = arena_alloc(a, 0, 64);
    ASSERT_NE(z, nullptr);
    EXPECT_TRUE(Aligned(z, 64));
}

TEST(Arena, MarkAndReset) {
    Buffer buf(1 << 16);
    arena* a = arena_create(buf.aligned(), 1 << 16);
    ASSERT_NE(a, nullptr) << "arena_create not implemented or failed";
    ASSERT_NE(arena_alloc(a, 100, 8), nullptr);
    const std::size_t used_before = arena_used(a);
    EXPECT_GE(used_before, 100u);
    const std::size_t m = arena_mark(a);
    void* first = arena_alloc(a, 500, 16);
    ASSERT_NE(first, nullptr);
    ASSERT_NE(arena_alloc(a, 3000, 64), nullptr);
    EXPECT_GT(arena_used(a), used_before + 3500);

    arena_reset_to(a, m);
    EXPECT_EQ(arena_used(a), used_before);
    EXPECT_EQ(arena_alloc(a, 500, 16), first) << "reset must hand the same space out again";

    const std::size_t later = arena_mark(a);
    arena_reset_to(a, m);
    arena_reset_to(a, later);  // newer than the current position: ignored
    EXPECT_EQ(arena_used(a), used_before);
}

// ---- 4. Lock-free pool -------------------------------------------------------------

TEST(LfPool, SingleThreadedContract) {
    Buffer buf(16 << 10);
    lfpool* p = lfpool_create(buf.aligned(), 16 << 10, 48);
    ASSERT_NE(p, nullptr) << "lfpool_create not implemented or failed";
    const std::size_t cap = lfpool_capacity(p);
    EXPECT_GE(cap, MinCapacity(16 << 10, 48));
    std::set<std::uintptr_t> seen;
    std::vector<void*> objs;
    while (void* o = lfpool_alloc(p)) {
        ASSERT_TRUE(Aligned(o, 16));
        ASSERT_TRUE(seen.insert(Addr(o)).second);
        objs.push_back(o);
    }
    EXPECT_EQ(objs.size(), cap);
    for (void* o : objs) lfpool_free(p, o);
    lfpool_free(p, nullptr);
    std::size_t again = 0;
    while (lfpool_alloc(p)) ++again;
    EXPECT_EQ(again, cap);
}

// Threads pop and push as fast as they can. Each object carries an owner word that
// the holder sets and checks: if two threads ever hold the same object (the classic
// ABA corruption of a Treiber stack), the owner word changes under one of them.
TEST(LfPool, ConcurrentAllocFreeNeverSharesAnObject) {
    constexpr std::size_t kMem = 8 << 10;  // small pool, so objects are recycled constantly
    Buffer buf(kMem);
    lfpool* p = lfpool_create(buf.aligned(), kMem, 64);
    ASSERT_NE(p, nullptr) << "lfpool_create not implemented or failed";
    const std::size_t cap = lfpool_capacity(p);
    const unsigned nthreads = std::max(4u, std::thread::hardware_concurrency());

    std::atomic<int> errors{0};
    std::vector<std::thread> threads;
    for (unsigned t = 0; t < nthreads; ++t) {
        threads.emplace_back([&, t] {
            std::vector<void*> held;
            std::uint64_t rng = 0x9E3779B97F4A7C15ull * (t + 1);
            for (int i = 0; i < 100000; ++i) {
                rng ^= rng << 13, rng ^= rng >> 7, rng ^= rng << 17;
                if ((rng & 1) && held.size() < 8) {
                    if (void* o = lfpool_alloc(p)) {
                        // Word 1 (byte offset 8): the link may live in word 0, leave it alone.
                        auto* owner = reinterpret_cast<std::atomic<std::uint32_t>*>(static_cast<char*>(o) + 8);
                        owner->store(t + 1, std::memory_order_relaxed);
                        held.push_back(o);
                    }
                } else if (!held.empty()) {
                    void* o = held.back();
                    held.pop_back();
                    auto* owner = reinterpret_cast<std::atomic<std::uint32_t>*>(static_cast<char*>(o) + 8);
                    if (owner->load(std::memory_order_relaxed) != t + 1) errors.fetch_add(1);
                    lfpool_free(p, o);
                }
            }
            for (void* o : held) lfpool_free(p, o);
        });
    }
    for (auto& th : threads) th.join();
    EXPECT_EQ(errors.load(), 0) << "an object was held by two threads at once";

    std::size_t count = 0;
    while (lfpool_alloc(p)) ++count;
    EXPECT_EQ(count, cap) << "objects were lost or duplicated on the free list";
}
