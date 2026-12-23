#include "aligned_malloc.hpp"

#include <gtest/gtest.h>

#include <atomic>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <memory>
#include <random>
#include <vector>

// Run these under the asan preset too: ASan reports a write past the block malloc
// returned, a free of the wrong pointer, and (through LeakSanitizer at exit) a block
// aligned_free never released.

namespace {

constexpr std::size_t kAlignments[] = {1, 2, 4, 8, 16, 32, 64, 128, 4096, 2097152};  // up to a 2 MiB huge page
constexpr std::size_t kSizes[] = {0, 1, 7, 64, 1000, 1 << 20};

std::uintptr_t Addr(const void* p) { return reinterpret_cast<std::uintptr_t>(p); }

// Every byte of [p, p + n) equals v.
bool AllBytesAre(const void* p, std::size_t n, unsigned char v) {
    const auto* b = static_cast<const unsigned char*>(p);
    for (std::size_t i = 0; i < n; ++i)
        if (b[i] != v) return false;
    return true;
}

}  // namespace

// ---- 1. Alignment ----------------------------------------------------------------

TEST(AlignedMalloc, ReturnsAlignedPointers) {
    for (std::size_t alignment : kAlignments) {
        for (std::size_t size : {std::size_t{1}, std::size_t{64}}) {
            void* p = aligned_malloc(size, alignment);
            ASSERT_NE(p, nullptr) << "alignment " << alignment << ", size " << size;
            EXPECT_EQ(Addr(p) % alignment, 0u) << "alignment " << alignment << ", size " << size;
            aligned_free(p);
        }
    }
}

// ---- 2. The whole block is usable -------------------------------------------------

// All 60 blocks are live at once, each filled with its own byte, so a block that
// overlaps another block (or the bookkeeping of another block) shows up as a wrong byte.
TEST(AlignedMalloc, FullSizeIsWritableAndReadable) {
    struct Block {
        void* p;
        std::size_t size;
        std::size_t alignment;
        unsigned char pattern;
    };
    std::vector<Block> blocks;
    unsigned char pattern = 0x11;
    for (std::size_t alignment : kAlignments) {
        for (std::size_t size : kSizes) {
            void* p = aligned_malloc(size, alignment);
            ASSERT_NE(p, nullptr) << "alignment " << alignment << ", size " << size;
            ASSERT_EQ(Addr(p) % alignment, 0u) << "alignment " << alignment << ", size " << size;
            std::memset(p, pattern, size);
            blocks.push_back({p, size, alignment, pattern});
            pattern = static_cast<unsigned char>(pattern + 0x25);
        }
    }
    for (const Block& b : blocks)
        EXPECT_TRUE(AllBytesAre(b.p, b.size, b.pattern))
            << "alignment " << b.alignment << ", size " << b.size;
    for (const Block& b : blocks) aligned_free(b.p);
}

// ---- 3. Stress: many allocate/free cycles ----------------------------------------

// 100,000 operations on up to 512 live blocks. Sizes are mostly small (as in a real
// heap), with a tail up to 64 KiB. Alignments run from 1 to 4096, with a few 64 KiB
// and 2 MiB requests. Every block is filled on allocation and checked before its free.
TEST(AlignedMalloc, StressMixedSizesAndAlignments) {
    struct Live {
        void* p = nullptr;
        std::size_t size = 0;
        unsigned char pattern = 0;
    };
    std::vector<Live> slots(512);
    std::mt19937_64 rng(30);

    auto pick_size = [&]() -> std::size_t {
        const unsigned r = rng() % 100;
        if (r < 90) return rng() % 257;    // 0..256 B
        if (r < 99) return rng() % 4097;   // up to 4 KiB
        return rng() % 65537;              // up to 64 KiB
    };
    auto pick_alignment = [&]() -> std::size_t {
        const unsigned r = rng() % 1000;
        if (r == 0) return 2097152;        // 2 MiB
        if (r < 10) return 65536;          // 64 KiB
        return std::size_t{1} << (rng() % 13);  // 1..4096
    };

    for (int op = 0; op < 100'000; ++op) {
        Live& s = slots[rng() % slots.size()];
        if (s.p != nullptr) {
            ASSERT_TRUE(AllBytesAre(s.p, s.size, s.pattern)) << "op " << op << ", size " << s.size;
            aligned_free(s.p);
            s = Live{};
        } else {
            const std::size_t size = pick_size();
            const std::size_t alignment = pick_alignment();
            void* p = aligned_malloc(size, alignment);
            ASSERT_NE(p, nullptr) << "op " << op << ", alignment " << alignment << ", size " << size;
            ASSERT_EQ(Addr(p) % alignment, 0u) << "op " << op << ", alignment " << alignment;
            const auto pattern = static_cast<unsigned char>(op);
            std::memset(p, pattern, size);
            s = Live{p, size, pattern};
        }
    }
    for (Live& s : slots) {
        if (s.p == nullptr) continue;
        EXPECT_TRUE(AllBytesAre(s.p, s.size, s.pattern));
        aligned_free(s.p);
    }
}

// ---- 4. aligned_free(nullptr) --------------------------------------------------------

TEST(AlignedMalloc, FreeNullIsNoOp) {
    EXPECT_NO_THROW(aligned_free(nullptr));
}

// ---- 5. Over-aligned struct array -----------------------------------------------------

namespace {

// Per-thread counters. Each member gets its own 64-byte line so that one thread's
// writes to `hits` never invalidate the line another thread reads `misses` from.
struct PaddedCounters {
    alignas(64) std::atomic<std::uint64_t> hits{0};
    alignas(64) std::atomic<std::uint64_t> misses{0};
};
static_assert(alignof(PaddedCounters) == 64);
static_assert(sizeof(PaddedCounters) == 128);

}  // namespace

TEST(AlignedMalloc, OverAlignedStructArray) {
    constexpr std::size_t kThreads = 96;  // one entry per core of a 96-core AMD EPYC 9654 (Genoa)
    void* raw = aligned_malloc(kThreads * sizeof(PaddedCounters), alignof(PaddedCounters));
    ASSERT_NE(raw, nullptr);
    auto* counters = static_cast<PaddedCounters*>(raw);
    std::uninitialized_value_construct_n(counters, kThreads);

    for (std::size_t i = 0; i < kThreads; ++i) {
        const PaddedCounters& c = counters[i];
        EXPECT_EQ(Addr(&c) % 64, 0u) << "element " << i;
        EXPECT_NE(Addr(&c.hits) / 64, Addr(&c.misses) / 64) << "element " << i;
        counters[i].hits.fetch_add(i, std::memory_order_relaxed);
        counters[i].misses.fetch_add(2 * i, std::memory_order_relaxed);
    }
    for (std::size_t i = 0; i < kThreads; ++i) {
        EXPECT_EQ(counters[i].hits.load(std::memory_order_relaxed), i);
        EXPECT_EQ(counters[i].misses.load(std::memory_order_relaxed), 2 * i);
    }

    std::destroy_n(counters, kThreads);
    aligned_free(raw);
}

// ---- 6. Overflow in the size passed to malloc -------------------------------------

// Each size makes size + alignment wrap past SIZE_MAX. A version that doesn't check
// would pass a tiny wrapped size to malloc and return a block far smaller than `size`.
TEST(AlignedMalloc, OverflowingSizeReturnsNull) {
    const std::size_t kMax = SIZE_MAX;
    void* ok = aligned_malloc(64, 64);
    ASSERT_NE(ok, nullptr);
    aligned_free(ok);

    for (std::size_t alignment : kAlignments) {
        for (std::size_t size : {kMax, kMax - alignment + 1, kMax - alignment / 2}) {
            void* p = aligned_malloc(size, alignment);
            EXPECT_EQ(p, nullptr) << "alignment " << alignment << ", size " << size;
            if (p != nullptr) aligned_free(p);
        }
    }
}
