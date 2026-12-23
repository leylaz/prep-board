#include "banked_l1d.hpp"

#include <gtest/gtest.h>

#include <cstdint>
#include <random>
#include <stdexcept>
#include <vector>

namespace {

BankConfig Cfg(BankHash h, bool merge = true) {
    BankConfig c;
    c.hash = h;
    c.same_line_merges = merge;
    return c;
}

std::vector<std::uint64_t> Strided(std::uint64_t base, std::uint64_t stride, std::size_t n) {
    std::vector<std::uint64_t> v;
    for (std::size_t i = 0; i < n; ++i) v.push_back(base + i * stride);
    return v;
}

}  // namespace

// ---- Geometry and hashes ----------------------------------------------------

TEST(Geometry, SixtyFourSets) {
    EXPECT_EQ(L1dGeometry::kSets, 64u);
    EXPECT_EQ(set_of(0x0), 0u);
    EXPECT_EQ(set_of(0x3F), 0u);
    EXPECT_EQ(set_of(0x40), 1u);
    EXPECT_EQ(set_of(0xFC0), 63u);
    EXPECT_EQ(set_of(0x1000), 0u) << "4 KiB apart maps to the same set";
}

TEST(Geometry, PlainBankIsLineBits) {
    for (std::uint64_t line = 0; line < 64; ++line)
        EXPECT_EQ(bank_of(line * 64, BankHash::kPlain), line % 8);
    EXPECT_EQ(bank_of(0x7, BankHash::kPlain), 0u) << "the offset inside a line doesn't matter";
    EXPECT_EQ(bank_of(0x200, BankHash::kPlain), 0u);
}

TEST(Geometry, XorBankFoldsHigherBits) {
    EXPECT_EQ(bank_of(0x0, BankHash::kXor), 0u);
    EXPECT_EQ(bank_of(0x40, BankHash::kXor), 1u);
    EXPECT_EQ(bank_of(0x200, BankHash::kXor), 1u);   // addr[11:9] = 1
    EXPECT_EQ(bank_of(0x1000, BankHash::kXor), 1u);  // addr[14:12] = 1
    EXPECT_EQ(bank_of(0x240, BankHash::kXor), 0u);   // 1 ^ 1
    EXPECT_EQ(bank_of(0x8000, BankHash::kXor), 0u) << "addr[15] is not part of the hash";
}

// ---- Arbitration ------------------------------------------------------------

TEST(Arbitrate, DifferentBanksAllComplete) {
    const auto g = arbitrate({0x000, 0x040, 0x080}, Cfg(BankHash::kPlain));
    EXPECT_EQ(g, (std::vector<bool>{true, true, true}));
}

TEST(Arbitrate, SameBankDifferentLineConflicts) {
    // 0x000 and 0x200 are 8 lines apart: both bank 0 under the plain hash.
    EXPECT_EQ(arbitrate({0x000, 0x200}, Cfg(BankHash::kPlain)), (std::vector<bool>{true, false}));
    EXPECT_EQ(arbitrate({0x000, 0x200, 0x400}, Cfg(BankHash::kPlain)), (std::vector<bool>{true, false, false}));
    // The XOR hash separates them, but 0x000 and 0x240 collide under it.
    EXPECT_EQ(arbitrate({0x000, 0x200}, Cfg(BankHash::kXor)), (std::vector<bool>{true, true}));
    EXPECT_EQ(arbitrate({0x000, 0x240}, Cfg(BankHash::kXor)), (std::vector<bool>{true, false}));
}

TEST(Arbitrate, OldestWins) {
    EXPECT_EQ(arbitrate({0x040, 0x000, 0x200}, Cfg(BankHash::kPlain)), (std::vector<bool>{true, true, false}));
}

TEST(Arbitrate, SameLineMergesWhenEnabled) {
    const std::vector<std::uint64_t> same_line = {0x1000, 0x1008, 0x1038};
    EXPECT_EQ(arbitrate(same_line, Cfg(BankHash::kPlain, true)), (std::vector<bool>{true, true, true}));
    EXPECT_EQ(arbitrate(same_line, Cfg(BankHash::kPlain, false)), (std::vector<bool>{true, false, false}));
}

TEST(Arbitrate, MergeNeedsSameLineNotJustSameBank) {
    // Load 1 is refused (bank 0, other line). Load 2 shares load 0's line and merges.
    EXPECT_EQ(arbitrate({0x000, 0x200, 0x010}, Cfg(BankHash::kPlain, true)), (std::vector<bool>{true, false, true}));
}

TEST(Arbitrate, RejectsTooManyLoads) {
    EXPECT_THROW(arbitrate({0x0, 0x40, 0x80, 0xC0}, Cfg(BankHash::kPlain)), std::invalid_argument);
}

// ---- Streams ----------------------------------------------------------------

TEST(Simulate, EmptyStream) {
    const BankStats s = simulate_banks({}, Cfg(BankHash::kPlain));
    EXPECT_EQ(s.loads, 0u);
    EXPECT_EQ(s.cycles, 0u);
    EXPECT_EQ(s.loads_per_cycle(), 0.0);
}

TEST(Simulate, SequentialLinesRunAtFullWidth) {
    const BankStats s = simulate_banks(Strided(0, 64, 3000), Cfg(BankHash::kPlain));
    EXPECT_EQ(s.loads, 3000u);
    EXPECT_EQ(s.cycles, 1000u);
    EXPECT_EQ(s.conflicts, 0u);
    EXPECT_DOUBLE_EQ(s.loads_per_cycle(), 3.0);
}

TEST(Simulate, SameLineStreamDependsOnMergePolicy) {
    // 8-byte loads walking through memory: 8 loads per line.
    const auto stream = Strided(0, 8, 2400);
    const BankStats merge = simulate_banks(stream, Cfg(BankHash::kPlain, true));
    const BankStats no_merge = simulate_banks(stream, Cfg(BankHash::kPlain, false));
    EXPECT_GT(merge.loads_per_cycle(), 2.5);
    EXPECT_LT(no_merge.loads_per_cycle(), 1.5);
    EXPECT_GT(no_merge.conflict_rate(), 0.5);
}

TEST(Simulate, Stride512UnderBothHashes) {
    // 512 B = 8 lines, so every load hits bank 0 under the plain hash.
    const auto stream = Strided(0x10'0000, 512, 3000);
    const BankStats plain = simulate_banks(stream, Cfg(BankHash::kPlain));
    const BankStats xr = simulate_banks(stream, Cfg(BankHash::kXor));
    EXPECT_EQ(plain.cycles, 3000u) << "one load per cycle";
    EXPECT_DOUBLE_EQ(plain.loads_per_cycle(), 1.0);
    EXPECT_GT(plain.conflict_rate(), 0.99);
    EXPECT_GT(xr.loads_per_cycle(), 2.8) << "the XOR hash spreads a 512 B stride across banks";
    EXPECT_LT(xr.conflict_rate(), 0.1);
}

TEST(Simulate, RandomStream) {
    // 8-byte-aligned loads anywhere in 1 MiB. With 3 loads on 8 banks, P(no conflict) is
    // 8·7·6 / 8³ ≈ 0.66 per fresh group, so neither hash runs at full width, and the two
    // hashes should be close because random addresses are already spread.
    std::mt19937_64 rng(48);
    std::vector<std::uint64_t> stream;
    for (int i = 0; i < 30000; ++i) stream.push_back((rng() % (1u << 20)) & ~std::uint64_t{7});
    const BankStats plain = simulate_banks(stream, Cfg(BankHash::kPlain));
    const BankStats xr = simulate_banks(stream, Cfg(BankHash::kXor));
    EXPECT_EQ(plain.loads, 30000u);
    for (const BankStats* s : {&plain, &xr}) {
        EXPECT_GT(s->loads_per_cycle(), 2.0);
        EXPECT_LT(s->loads_per_cycle(), 2.8);
        EXPECT_GT(s->conflict_rate(), 0.05);
        EXPECT_LT(s->conflict_rate(), 0.35);
    }
    EXPECT_NEAR(plain.loads_per_cycle(), xr.loads_per_cycle(), 0.1);
}

TEST(Simulate, OneLoadPort) {
    BankConfig c = Cfg(BankHash::kPlain);
    c.load_ports = 1;
    const BankStats s = simulate_banks(Strided(0, 64, 500), c);
    EXPECT_EQ(s.cycles, 500u);
    EXPECT_EQ(s.conflicts, 0u);
}
