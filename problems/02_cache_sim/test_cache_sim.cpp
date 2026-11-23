#include "cache_sim.hpp"

#include <gtest/gtest.h>

#include <cstdint>
#include <random>
#include <stdexcept>
#include <vector>

namespace {

// Apple M-series P-core style L1D: 128 KiB, 8-way, 64 B lines -> 256 sets, 16 KiB set stride.
const CacheConfig kAppleL1D{128 * 1024, 8, 64, Replacement::LRU};
// Intel Golden Cove style L1D: 48 KiB, 12-way, 64 B lines -> 64 sets, 4 KiB set stride.
const CacheConfig kGoldenCoveL1D{48 * 1024, 12, 64, Replacement::LRU};
// Arm Cortex-A53 style L1D: 32 KiB, 4-way, 64 B lines -> 128 sets, 8 KiB set stride.
const CacheConfig kA53L1DPlru{32 * 1024, 4, 64, Replacement::TreePLRU};
const CacheConfig kA53L1DLru{32 * 1024, 4, 64, Replacement::LRU};

constexpr std::uint64_t kAppleSetStride = 256 * 64;
constexpr std::uint64_t kGcSetStride = 64 * 64;
constexpr std::uint64_t kA53SetStride = 128 * 64;

double coverage(const CacheStats& s) {
    const double denom = static_cast<double>(s.useful_prefetches + s.misses);
    return denom == 0 ? 0.0 : static_cast<double>(s.useful_prefetches) / denom;
}

}  // namespace

// ---- Geometry ---------------------------------------------------------------

TEST(CacheGeometry, NumSets) {
    EXPECT_EQ(Cache(kAppleL1D).num_sets(), 256u);
    EXPECT_EQ(Cache(kGoldenCoveL1D).num_sets(), 64u);
    EXPECT_EQ(Cache(kA53L1DPlru).num_sets(), 128u);
}

TEST(CacheGeometry, DecomposeAppleL1D) {
    // 6 offset bits, 8 index bits, tag = addr >> 14.
    Cache c(kAppleL1D);
    EXPECT_EQ(c.decompose(0x12345678), (AddressParts{0x48D1, 0x59, 0x38}));
    EXPECT_EQ(c.decompose(0x0), (AddressParts{0, 0, 0}));
    EXPECT_EQ(c.decompose(0x3FFF), (AddressParts{0, 0xFF, 0x3F}));
    EXPECT_EQ(c.decompose(0x4000), (AddressParts{1, 0, 0}));
}

TEST(CacheGeometry, DecomposeGoldenCoveL1D) {
    // 6 offset bits, 6 index bits, tag = addr >> 12.
    Cache c(kGoldenCoveL1D);
    EXPECT_EQ(c.decompose(0x12345678), (AddressParts{0x12345, 0x19, 0x38}));
    EXPECT_EQ(c.decompose(0x7FFF'FFFF'F000ull), (AddressParts{0x7'FFFF'FFFFull, 0, 0}));
}

TEST(CacheGeometry, RejectsImpossibleConfigs) {
    EXPECT_THROW(Cache({48 * 1024, 12, 64, Replacement::TreePLRU}), std::invalid_argument);
    EXPECT_THROW(Cache({32 * 1024, 4, 48, Replacement::LRU}), std::invalid_argument);
    EXPECT_THROW(Cache({100'000, 4, 64, Replacement::LRU}), std::invalid_argument);
}

// ---- Hand-checkable sequences -----------------------------------------------

TEST(CacheAccess, HandCheckedSequenceAppleL1D) {
    Cache c(kAppleL1D);
    EXPECT_FALSE(c.access(0x00, AccessType::Read));   // miss, set 0
    EXPECT_TRUE(c.access(0x08, AccessType::Read));    // same line
    EXPECT_TRUE(c.access(0x3C, AccessType::Write));   // same line, now dirty
    EXPECT_FALSE(c.access(0x40, AccessType::Read));   // miss, set 1
    for (std::uint64_t k = 1; k <= 7; ++k)            // fill the other 7 ways of set 0
        EXPECT_FALSE(c.access(k * kAppleSetStride, AccessType::Read));
    EXPECT_EQ(c.stats().writebacks, 0u);
    EXPECT_FALSE(c.access(8 * kAppleSetStride, AccessType::Read));  // evicts dirty line 0

    const CacheStats& s = c.stats();
    EXPECT_EQ(s.accesses, 12u);
    EXPECT_EQ(s.hits, 2u);
    EXPECT_EQ(s.misses, 10u);
    EXPECT_EQ(s.writebacks, 1u);
    EXPECT_FALSE(c.contains(0x00));
    EXPECT_TRUE(c.contains(0x40));
    EXPECT_TRUE(c.contains(1 * kAppleSetStride));
    EXPECT_TRUE(c.contains(8 * kAppleSetStride));
}

TEST(CacheAccess, WriteAllocate) {
    Cache c(kAppleL1D);
    EXPECT_FALSE(c.access(0x1000, AccessType::Write));
    EXPECT_TRUE(c.contains(0x1000));
    EXPECT_TRUE(c.access(0x1010, AccessType::Read));
    EXPECT_EQ(c.stats().misses, 1u);
    EXPECT_EQ(c.stats().hits, 1u);
}

TEST(CacheAccess, LruEvictionOrderGoldenCove) {
    Cache c(kGoldenCoveL1D);
    const std::uint64_t base = 5 * 64;  // set 5
    for (std::uint64_t k = 0; k < 12; ++k) c.access(base + k * kGcSetStride, AccessType::Read);
    c.access(base, AccessType::Read);                        // line 0 becomes MRU
    c.access(base + 12 * kGcSetStride, AccessType::Read);   // evicts line 1
    EXPECT_TRUE(c.contains(base));
    EXPECT_FALSE(c.contains(base + 1 * kGcSetStride));
    EXPECT_TRUE(c.contains(base + 2 * kGcSetStride));
    EXPECT_EQ(c.stats().misses, 13u);
    EXPECT_EQ(c.stats().hits, 1u);
    // Other sets are untouched.
    EXPECT_FALSE(c.contains(4 * 64));
}

TEST(CacheAccess, DirtyEvictionsWriteBack) {
    Cache c(kGoldenCoveL1D);
    // 13 writes to set 0: the 13th evicts dirty line 0.
    for (std::uint64_t k = 0; k < 13; ++k) c.access(k * kGcSetStride, AccessType::Write);
    EXPECT_EQ(c.stats().writebacks, 1u);
    // 12 new reads evict the 12 remaining dirty lines.
    for (std::uint64_t k = 13; k < 25; ++k) c.access(k * kGcSetStride, AccessType::Read);
    EXPECT_EQ(c.stats().writebacks, 13u);
    // 12 more reads evict clean lines: no further writebacks.
    for (std::uint64_t k = 25; k < 37; ++k) c.access(k * kGcSetStride, AccessType::Read);
    EXPECT_EQ(c.stats().writebacks, 13u);
    EXPECT_EQ(c.stats().misses, 37u);
}

TEST(CacheAccess, RepeatedWritesToOneLineWriteBackOnce) {
    Cache c(kA53L1DLru);
    for (int i = 0; i < 10; ++i) c.access(0x80, AccessType::Write);
    for (std::uint64_t k = 1; k <= 4; ++k) c.access(0x80 + k * kA53SetStride, AccessType::Read);
    EXPECT_FALSE(c.contains(0x80));
    EXPECT_EQ(c.stats().writebacks, 1u);
}

// ---- Replacement: tree-PLRU vs LRU on a 4-way set -----------------------------

TEST(Replacement, FillsInvalidWaysInOrder) {
    Cache c(kA53L1DPlru);
    for (std::uint32_t k = 0; k < 4; ++k) {
        EXPECT_EQ(c.victim_way(0), k);
        c.access(k * kA53SetStride, AccessType::Read);
    }
}

TEST(Replacement, TreePlruVictimDiffersFromLru) {
    const std::uint64_t A = 0 * kA53SetStride, B = 1 * kA53SetStride, C = 2 * kA53SetStride,
                        D = 3 * kA53SetStride, E = 4 * kA53SetStride;

    Cache plru(kA53L1DPlru);
    for (std::uint64_t a : {A, B, C, D}) plru.access(a, AccessType::Read);  // ways 0..3
    EXPECT_EQ(plru.victim_way(0), 0u);
    plru.access(A, AccessType::Read);
    EXPECT_EQ(plru.victim_way(0), 2u);  // true LRU would pick way 1 (B)
    plru.access(E, AccessType::Read);
    EXPECT_FALSE(plru.contains(C));
    EXPECT_TRUE(plru.contains(B));
    EXPECT_EQ(plru.victim_way(0), 1u);

    Cache lru(kA53L1DLru);
    for (std::uint64_t a : {A, B, C, D, A, E}) lru.access(a, AccessType::Read);
    EXPECT_FALSE(lru.contains(B));
    EXPECT_TRUE(lru.contains(C));
}

// ---- Stride prefetcher (standalone) -------------------------------------------

TEST(StridePrefetcher, ConstantStrideIssuesDegreeAhead) {
    StridePrefetcher pf(PrefetcherConfig{64, 4, 2, 3});
    const std::uint64_t pc = 0x400100, base = 0x1000'0000, stride = 256;
    int first_issue = -1;
    for (int i = 0; i < 16; ++i) {
        const std::uint64_t a = base + i * stride;
        auto out = pf.observe(pc, a);
        if (first_issue < 0 && !out.empty()) first_issue = i;
        if (first_issue >= 0) {
            ASSERT_EQ(out, (std::vector<std::uint64_t>{a + stride, a + 2 * stride, a + 3 * stride,
                                                       a + 4 * stride}))
                << "access " << i;
        }
    }
    ASSERT_GE(first_issue, 0) << "never issued";
    EXPECT_LE(first_issue, 5);
}

TEST(StridePrefetcher, RandomAddressesStayQuiet) {
    StridePrefetcher pf(PrefetcherConfig{});
    std::mt19937_64 rng(7);
    std::size_t issued = 0;
    for (int i = 0; i < 10'000; ++i) issued += pf.observe(0x400200, (rng() % (1ull << 30)) & ~63ull).size();
    EXPECT_LE(issued, 8u);
}

TEST(StridePrefetcher, PcsTrainIndependently) {
    StridePrefetcher pf(PrefetcherConfig{64, 2, 2, 3});
    const std::uint64_t pc_a = 0x400300, pc_b = 0x400340;
    std::uint64_t a = 0x2000'0000, b = 0x3000'0000;
    const std::int64_t sa = 64, sb = -128;  // descending loop on PC B
    std::vector<std::uint64_t> last_a, last_b;
    for (int i = 0; i < 12; ++i) {
        last_a = pf.observe(pc_a, a);
        last_b = pf.observe(pc_b, b);
        if (i < 11) { a += sa; b += sb; }
    }
    EXPECT_EQ(last_a, (std::vector<std::uint64_t>{a + sa, a + 2 * sa}));
    EXPECT_EQ(last_b, (std::vector<std::uint64_t>{b + sb, b + 2 * sb}));
}

// ---- Cache + prefetcher -------------------------------------------------------

class PrefetchStream : public ::testing::TestWithParam<std::uint64_t> {};

TEST_P(PrefetchStream, StridedStreamReachesHighCoverage) {
    const std::uint64_t stride = GetParam();
    Cache c(kAppleL1D, PrefetcherConfig{});
    for (std::uint64_t i = 0; i < 16'384; ++i) c.access(0x1000'0000 + i * stride, AccessType::Read, 0x400800);
    const CacheStats& s = c.stats();
    EXPECT_GE(coverage(s), 0.9) << "useful " << s.useful_prefetches << " misses " << s.misses;
    EXPECT_GE(s.prefetches_issued, s.useful_prefetches);
    EXPECT_EQ(s.hits + s.misses, s.accesses);
}

INSTANTIATE_TEST_SUITE_P(Strides, PrefetchStream, ::testing::Values(64, 128, 256));

TEST(Prefetch, InterleavedPcsBothCovered) {
    Cache c(kAppleL1D, PrefetcherConfig{});
    for (std::uint64_t i = 0; i < 8'192; ++i) {
        c.access(0x1000'0000 + i * 64, AccessType::Read, 0x400900);
        c.access(0x4000'0000 + i * 512, AccessType::Read, 0x400940);
    }
    EXPECT_GE(coverage(c.stats()), 0.9);
}

TEST(Prefetch, RandomStreamStaysQuiet) {
    Cache c(kAppleL1D, PrefetcherConfig{});
    std::mt19937_64 rng(99);
    for (int i = 0; i < 20'000; ++i) c.access(rng() % (1ull << 30), AccessType::Read, 0x400A00);
    EXPECT_LE(c.stats().prefetches_issued, 200u);  // <= 1% of accesses
}

TEST(Prefetch, NoPrefetcherMeansNoPrefetches) {
    Cache c(kAppleL1D);
    for (std::uint64_t i = 0; i < 1'024; ++i) c.access(i * 64, AccessType::Read, 0x400B00);
    EXPECT_EQ(c.stats().prefetches_issued, 0u);
    EXPECT_EQ(c.stats().useful_prefetches, 0u);
    EXPECT_EQ(c.stats().misses, 1'024u);
}
