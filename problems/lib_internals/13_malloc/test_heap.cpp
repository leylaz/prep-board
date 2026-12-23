#include "heap.h"
#include "my_alloc.h"

#include <gtest/gtest.h>

#include <algorithm>
#include <cstdint>
#include <cstdlib>
#include <cstring>
#include <random>
#include <vector>

namespace {

// A 64-byte-aligned buffer for the heap to live in.
struct Arena {
    explicit Arena(std::size_t n) : size(n), mem(static_cast<unsigned char*>(std::aligned_alloc(64, n))) {}
    ~Arena() { std::free(mem); }
    Arena(const Arena&) = delete;
    Arena& operator=(const Arena&) = delete;
    bool contains(const void* p, std::size_t n) const {
        auto a = reinterpret_cast<std::uintptr_t>(p), lo = reinterpret_cast<std::uintptr_t>(mem);
        return a >= lo && a + n <= lo + size;
    }
    std::size_t size;
    unsigned char* mem;
};

bool Aligned(const void* p, std::size_t a) { return reinterpret_cast<std::uintptr_t>(p) % a == 0; }

void Fill(void* p, std::size_t n, std::uint32_t seed) {
    auto* b = static_cast<unsigned char*>(p);
    for (std::size_t i = 0; i < n; ++i) b[i] = static_cast<unsigned char>(seed * 131u + i * 7u);
}

bool Holds(const void* p, std::size_t n, std::uint32_t seed) {
    auto* b = static_cast<const unsigned char*>(p);
    for (std::size_t i = 0; i < n; ++i)
        if (b[i] != static_cast<unsigned char>(seed * 131u + i * 7u)) return false;
    return true;
}

constexpr std::size_t kArena = 1 << 20;  // 1 MiB

class Heap : public ::testing::Test {
protected:
    Heap() : arena(kArena), h(heap_init(arena.mem, arena.size)) {}
    void SetUp() override {
        ASSERT_NE(h, nullptr) << "heap_init not implemented or failed";
        initial_largest = heap_largest_free(h);
        ASSERT_GE(initial_largest, kArena * 3 / 4) << "too much fixed overhead in a fresh heap";
        ASSERT_EQ(heap_check(h), 0) << "fresh heap fails heap_check";
    }
    Arena arena;
    heap* h;
    std::size_t initial_largest = 0;
};

}  // namespace

TEST(HeapInit, RejectsBadArguments) {
    Arena a(8192);
    EXPECT_EQ(heap_init(nullptr, 8192), nullptr);
    EXPECT_EQ(heap_init(a.mem, HEAP_MIN_ARENA - 1), nullptr);
    EXPECT_EQ(heap_init(a.mem + 8, 4096), nullptr);  // not 16-aligned
    EXPECT_NE(heap_init(a.mem, HEAP_MIN_ARENA), nullptr) << "heap_init not implemented or failed";
}

TEST(HeapInit, MetadataStaysInsideArena) {
    Arena a(HEAP_MIN_ARENA);
    heap* h = heap_init(a.mem, a.size);
    ASSERT_NE(h, nullptr) << "heap_init not implemented or failed";
    EXPECT_TRUE(a.contains(h, 1));
    void* p = heap_malloc(h, heap_largest_free(h));
    ASSERT_NE(p, nullptr) << "heap_malloc(heap_largest_free) must succeed";
    EXPECT_TRUE(a.contains(p, heap_usable_size(h, p)));
}

TEST_F(Heap, ReturnsAlignedDisjointBlocks) {
    struct Block { void* p; std::size_t n; };
    std::vector<Block> blocks;
    for (std::size_t n : {1, 7, 8, 15, 16, 17, 24, 31, 32, 100, 1000, 4096, 12345}) {
        void* p = heap_malloc(h, n);
        ASSERT_NE(p, nullptr) << "size " << n;
        EXPECT_TRUE(Aligned(p, HEAP_ALIGN)) << "size " << n;
        EXPECT_TRUE(arena.contains(p, n)) << "size " << n;
        EXPECT_GE(heap_usable_size(h, p), n);
        Fill(p, n, static_cast<std::uint32_t>(blocks.size()));
        blocks.push_back({p, n});
    }
    for (std::size_t i = 0; i < blocks.size(); ++i)
        EXPECT_TRUE(Holds(blocks[i].p, blocks[i].n, static_cast<std::uint32_t>(i))) << "block " << i << " was overwritten";
    EXPECT_EQ(heap_check(h), 0);
}

TEST_F(Heap, ZeroSizeAndNullFree) {
    void* p = heap_malloc(h, 0);
    heap_free(h, p);       // NULL or a unique pointer, both must be freeable
    heap_free(h, nullptr); // no-op
    EXPECT_EQ(heap_check(h), 0);
    EXPECT_EQ(heap_largest_free(h), initial_largest);
}

TEST_F(Heap, HugeRequestsFailCleanly) {
    EXPECT_EQ(heap_malloc(h, SIZE_MAX), nullptr);
    EXPECT_EQ(heap_malloc(h, SIZE_MAX - 15), nullptr);  // overflows when rounded up
    EXPECT_EQ(heap_malloc(h, kArena), nullptr);
    EXPECT_EQ(heap_malloc(h, initial_largest + 1), nullptr);
    EXPECT_EQ(heap_check(h), 0);
    EXPECT_NE(heap_malloc(h, 64), nullptr) << "heap unusable after failed requests";
}

TEST_F(Heap, LargestFreeIsExact) {
    void* p = heap_malloc(h, initial_largest);
    ASSERT_NE(p, nullptr) << "heap_malloc(heap_largest_free) must succeed";
    EXPECT_EQ(heap_largest_free(h), 0u);
    heap_free(h, p);
    EXPECT_EQ(heap_largest_free(h), initial_largest);
}

TEST_F(Heap, SmallBlockOverhead) {
    // A 64 KiB heap must hold at least 1300 16-byte blocks: about 48 B per block, all-in.
    Arena small(64 << 10);
    heap* s = heap_init(small.mem, small.size);
    ASSERT_NE(s, nullptr);
    int count = 0;
    while (heap_malloc(s, 16) != nullptr) ++count;
    EXPECT_GE(count, 1300);
    EXPECT_EQ(heap_check(s), 0);
}

TEST_F(Heap, CoalescesInEveryOrder) {
    // Fill the heap with 64-byte blocks, then free them in three different orders.
    // Each order must merge back into one block as big as the fresh heap's.
    for (int order = 0; order < 3; ++order) {
        std::vector<void*> blocks;
        while (void* p = heap_malloc(h, 64)) blocks.push_back(p);
        ASSERT_GT(blocks.size(), 1000u);
        EXPECT_EQ(heap_check(h), 0);
        if (order == 0) {  // forward
            for (void* p : blocks) heap_free(h, p);
        } else if (order == 1) {  // backward
            for (auto it = blocks.rbegin(); it != blocks.rend(); ++it) heap_free(h, *it);
        } else {  // even indices, then odd: each odd free merges with both neighbours
            for (std::size_t i = 0; i < blocks.size(); i += 2) heap_free(h, blocks[i]);
            EXPECT_EQ(heap_check(h), 0);
            EXPECT_LT(heap_largest_free(h), 1024u) << "even frees should leave only small holes";
            for (std::size_t i = 1; i < blocks.size(); i += 2) heap_free(h, blocks[i]);
        }
        EXPECT_EQ(heap_check(h), 0) << "order " << order;
        EXPECT_EQ(heap_largest_free(h), initial_largest) << "order " << order;
    }
}

TEST_F(Heap, CallocZeroesReusedMemory) {
    void* dirty = heap_malloc(h, 4096);
    ASSERT_NE(dirty, nullptr);
    std::memset(dirty, 0xAB, 4096);
    heap_free(h, dirty);
    auto* p = static_cast<unsigned char*>(heap_calloc(h, 64, 64));
    ASSERT_NE(p, nullptr) << "heap_calloc not implemented or failed";
    for (int i = 0; i < 4096; ++i) ASSERT_EQ(p[i], 0) << "byte " << i;
}

TEST_F(Heap, CallocOverflow) {
    EXPECT_EQ(heap_calloc(h, SIZE_MAX / 2 + 1, 2), nullptr);
    EXPECT_EQ(heap_calloc(h, std::size_t{1} << 33, std::size_t{1} << 33), nullptr);
    EXPECT_EQ(heap_check(h), 0);
}

TEST_F(Heap, ReallocSemantics) {
    void* p = heap_realloc(h, nullptr, 100);
    ASSERT_NE(p, nullptr) << "heap_realloc(NULL, n) must act as malloc";
    Fill(p, 100, 1);

    void* bigger = heap_realloc(h, p, 5000);
    ASSERT_NE(bigger, nullptr);
    EXPECT_TRUE(Holds(bigger, 100, 1)) << "grow must keep the old contents";

    void* smaller = heap_realloc(h, bigger, 40);
    ASSERT_NE(smaller, nullptr);
    EXPECT_TRUE(Holds(smaller, 40, 1)) << "shrink must keep the prefix";

    EXPECT_EQ(heap_realloc(h, smaller, SIZE_MAX), nullptr);
    EXPECT_TRUE(Holds(smaller, 40, 1)) << "failed realloc must leave the block untouched";

    EXPECT_EQ(heap_realloc(h, smaller, 0), nullptr);
    EXPECT_EQ(heap_check(h), 0);
    EXPECT_EQ(heap_largest_free(h), initial_largest) << "realloc(p, 0) must free p";
}

TEST_F(Heap, ReallocGrowsInPlace) {
    void* a = heap_malloc(h, 256);
    void* b = heap_malloc(h, 256);
    void* c = heap_malloc(h, 256);  // keeps b's space from merging with the rest of the heap
    ASSERT_TRUE(a && b && c);
    Fill(a, 256, 9);
    heap_free(h, b);
    EXPECT_EQ(heap_realloc(h, a, 400), a) << "the free block after a has room, so a must grow in place";
    EXPECT_TRUE(Holds(a, 256, 9));
    EXPECT_EQ(heap_check(h), 0);
}

TEST_F(Heap, AlignedAlloc) {
    std::vector<void*> ps;
    for (std::size_t align : {1, 2, 8, 16, 32, 64, 128, 4096, 65536}) {
        void* p = heap_aligned_alloc(h, align, 200);
        ASSERT_NE(p, nullptr) << "align " << align;
        EXPECT_TRUE(Aligned(p, align)) << "align " << align;
        EXPECT_GE(heap_usable_size(h, p), 200u);
        Fill(p, 200, static_cast<std::uint32_t>(align));
        ps.push_back(p);
        EXPECT_EQ(heap_check(h), 0) << "align " << align;
    }
    EXPECT_EQ(heap_aligned_alloc(h, 0, 16), nullptr);
    EXPECT_EQ(heap_aligned_alloc(h, 48, 16), nullptr);
    for (void* p : ps) heap_free(h, p);
    EXPECT_EQ(heap_check(h), 0);
    EXPECT_EQ(heap_largest_free(h), initial_largest) << "padding before aligned blocks must be reclaimed";
}

TEST_F(Heap, IndependentHeaps) {
    Arena other(64 << 10);
    heap* h2 = heap_init(other.mem, other.size);
    ASSERT_NE(h2, nullptr);
    void* p = heap_malloc(h, 1000);
    void* q = heap_malloc(h2, 1000);
    ASSERT_TRUE(p && q);
    EXPECT_TRUE(arena.contains(p, 1000));
    EXPECT_TRUE(other.contains(q, 1000));
    heap_free(h2, q);
    EXPECT_EQ(heap_check(h), 0);
    EXPECT_EQ(heap_check(h2), 0);
}

// Random malloc, free, realloc and aligned_alloc against a shadow copy of every block.
TEST_F(Heap, RandomStress) {
    struct Live { void* p; std::size_t n; std::uint32_t seed; };
    std::vector<Live> live;
    std::mt19937_64 rng(2026);
    std::uint32_t next_seed = 0;
    auto size = [&] {  // mostly small, sometimes large, like a real program
        const auto r = rng() % 100;
        return r < 70 ? 1 + rng() % 128 : r < 95 ? 1 + rng() % 4096 : 1 + rng() % 65536;
    };

    for (int op = 0; op < 50000; ++op) {
        const auto r = rng() % 100;
        if (r < 45 || live.empty()) {
            const std::size_t n = size();
            void* p = (r % 10 == 0) ? heap_aligned_alloc(h, std::size_t{1} << (rng() % 10), n) : heap_malloc(h, n);
            if (!p) continue;  // full is fine, corruption is not
            Fill(p, n, next_seed);
            live.push_back({p, n, next_seed++});
        } else if (r < 85) {
            const std::size_t i = rng() % live.size();
            ASSERT_TRUE(Holds(live[i].p, live[i].n, live[i].seed)) << "op " << op;
            heap_free(h, live[i].p);
            live[i] = live.back();
            live.pop_back();
        } else {
            const std::size_t i = rng() % live.size();
            const std::size_t n = size();
            void* q = heap_realloc(h, live[i].p, n);
            if (!q) {
                ASSERT_TRUE(Holds(live[i].p, live[i].n, live[i].seed)) << "op " << op;
                continue;
            }
            ASSERT_TRUE(Holds(q, std::min(n, live[i].n), live[i].seed)) << "op " << op;
            Fill(q, n, next_seed);
            live[i] = {q, n, next_seed++};
        }
        if (op % 500 == 0) {
            ASSERT_EQ(heap_check(h), 0) << "op " << op;
        }
    }
    for (const auto& b : live) {
        ASSERT_TRUE(Holds(b.p, b.n, b.seed));
        heap_free(h, b.p);
    }
    EXPECT_EQ(heap_check(h), 0);
    EXPECT_EQ(heap_largest_free(h), initial_largest);
}

// ---- Placement: first fit, splitting, reuse ---------------------------------

TEST_F(Heap, ReusesFreedBlock) {
    void* p = heap_malloc(h, 100);
    void* guard = heap_malloc(h, 100);  // keeps p's block from merging into the rest of the heap
    ASSERT_TRUE(p && guard);
    heap_free(h, p);
    EXPECT_EQ(heap_malloc(h, 100), p) << "a freed block of the same size must be reused, not skipped";
    EXPECT_EQ(heap_check(h), 0);
}

TEST_F(Heap, FirstFitNotBestFit) {
    // Layout: [big 2048] [g1] [small 256] [g2] [rest of heap]
    auto* big = static_cast<unsigned char*>(heap_malloc(h, 2048));
    void* g1 = heap_malloc(h, 16);
    void* small = heap_malloc(h, 256);
    void* g2 = heap_malloc(h, 16);
    ASSERT_TRUE(big && g1 && small && g2);
    heap_free(h, small);  // freed first
    heap_free(h, big);    // freed last, and at the lowest address
    // Both holes fit 200 B. Best fit takes the 256 B hole. First fit finds the 2048 B hole
    // first, whether the free list is kept in address order or in LIFO order.
    auto* p = static_cast<unsigned char*>(heap_malloc(h, 200));
    ASSERT_NE(p, nullptr);
    EXPECT_TRUE(p >= big && p < big + 2048) << "first fit must take the first hole that fits";
    EXPECT_EQ(heap_check(h), 0);
}

TEST_F(Heap, SplitsLargeFreeBlock) {
    auto* big = static_cast<unsigned char*>(heap_malloc(h, 4096));
    void* guard = heap_malloc(h, 16);
    ASSERT_TRUE(big && guard);
    heap_free(h, big);
    auto* a = static_cast<unsigned char*>(heap_malloc(h, 256));
    auto* b = static_cast<unsigned char*>(heap_malloc(h, 2048));
    ASSERT_TRUE(a && b);
    EXPECT_TRUE(a >= big && a < big + 4096) << "the 4 KiB hole is the first fit";
    EXPECT_TRUE(b >= big && b < big + 4096) << "the hole must be split and its remainder reused";
    EXPECT_EQ(heap_check(h), 0);
}

// ---- my_malloc over the static 1 MiB arena -----------------------------------

namespace {

class MyAlloc : public ::testing::Test {
protected:
    void SetUp() override {
        my_reset();
        ASSERT_NE(my_heap(), nullptr) << "my_heap not implemented";
        initial_largest = heap_largest_free(my_heap());
        ASSERT_GE(initial_largest, MY_ARENA_SIZE * 3 / 4);
    }
    std::size_t initial_largest = 0;
};

}  // namespace

TEST_F(MyAlloc, Aligned16) {
    for (std::size_t n : {1, 3, 16, 17, 33, 100, 1000, 65536}) {
        void* p = my_malloc(n);
        ASSERT_NE(p, nullptr) << "size " << n;
        EXPECT_TRUE(Aligned(p, 16)) << "size " << n;
    }
    EXPECT_EQ(heap_check(my_heap()), 0);
}

TEST_F(MyAlloc, ReusesFreedBlock) {
    void* p = my_malloc(64);
    void* guard = my_malloc(64);
    ASSERT_TRUE(p && guard);
    my_free(p);
    EXPECT_EQ(my_malloc(64), p);
}

TEST_F(MyAlloc, CoalescesAdjacentFreeBlocks) {
    void* a = my_malloc(1000);
    void* b = my_malloc(1000);
    void* c = my_malloc(1000);
    void* guard = my_malloc(16);
    ASSERT_TRUE(a && b && c && guard);
    my_free(a);
    my_free(c);
    my_free(b);  // merges with both neighbours
    EXPECT_EQ(heap_check(my_heap()), 0);
    // The three blocks and their headers now form one hole, so 2900 B fits where a was.
    EXPECT_EQ(my_malloc(2900), a);
}

TEST_F(MyAlloc, OutOfMemoryReturnsNull) {
    EXPECT_EQ(my_malloc(MY_ARENA_SIZE), nullptr);
    EXPECT_EQ(my_malloc(initial_largest + 1), nullptr);
    std::vector<void*> blocks;
    while (void* p = my_malloc(4096)) blocks.push_back(p);
    EXPECT_GE(blocks.size(), 200u) << "a 1 MiB arena should fit well over 200 4 KiB blocks";
    EXPECT_EQ(my_malloc(4096), nullptr);
    for (void* p : blocks) my_free(p);
    EXPECT_EQ(heap_check(my_heap()), 0);
    EXPECT_EQ(heap_largest_free(my_heap()), initial_largest);
}

TEST_F(MyAlloc, ReallocGrowAndShrinkKeepData) {
    void* p = my_malloc(64);
    ASSERT_NE(p, nullptr);
    Fill(p, 64, 3);
    void* blocker = my_malloc(16);  // forces the grow to move the block
    ASSERT_NE(blocker, nullptr);
    void* q = my_realloc(p, 10000);
    ASSERT_NE(q, nullptr);
    EXPECT_TRUE(Aligned(q, 16));
    EXPECT_TRUE(Holds(q, 64, 3)) << "grow must keep the data";
    Fill(q, 10000, 4);
    void* r = my_realloc(q, 100);
    ASSERT_NE(r, nullptr);
    EXPECT_TRUE(Holds(r, 100, 4)) << "shrink must keep the prefix";
    EXPECT_EQ(my_realloc(r, MY_ARENA_SIZE), nullptr);
    EXPECT_TRUE(Holds(r, 100, 4)) << "a failed realloc must leave the block alone";
    EXPECT_EQ(heap_check(my_heap()), 0);
}

TEST_F(MyAlloc, RandomStressKeepsInvariants) {
    struct Live { void* p; std::size_t n; std::uint32_t seed; };
    std::vector<Live> live;
    std::mt19937_64 rng(10);
    std::uint32_t next_seed = 0;
    for (int op = 0; op < 20000; ++op) {
        const auto r = rng() % 100;
        if (r < 50 || live.empty()) {
            const std::size_t n = 1 + rng() % 2048;
            void* p = my_malloc(n);
            if (!p) continue;
            ASSERT_TRUE(Aligned(p, 16));
            Fill(p, n, next_seed);
            live.push_back({p, n, next_seed++});
        } else if (r < 85) {
            const std::size_t i = rng() % live.size();
            ASSERT_TRUE(Holds(live[i].p, live[i].n, live[i].seed)) << "op " << op;
            my_free(live[i].p);
            live[i] = live.back();
            live.pop_back();
        } else {
            const std::size_t i = rng() % live.size();
            const std::size_t n = 1 + rng() % 4096;
            void* q = my_realloc(live[i].p, n);
            if (!q) continue;
            ASSERT_TRUE(Holds(q, std::min(n, live[i].n), live[i].seed)) << "op " << op;
            Fill(q, n, next_seed);
            live[i] = {q, n, next_seed++};
        }
        if (op % 250 == 0) {
            ASSERT_EQ(heap_check(my_heap()), 0) << "op " << op;
        }
    }
    for (const auto& b : live) my_free(b.p);
    EXPECT_EQ(heap_check(my_heap()), 0);
    EXPECT_EQ(heap_largest_free(my_heap()), initial_largest);
}
