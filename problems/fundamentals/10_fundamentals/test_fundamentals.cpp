#include "fundamentals.hpp"

#include <gtest/gtest.h>

#include <bit>
#include <cstdint>
#include <random>

// The tests use <bit> as a reference. Your solution must not.

TEST(Popcount, Basics) {
    EXPECT_EQ(popcount64(0), 0u);
    EXPECT_EQ(popcount64(1), 1u);
    EXPECT_EQ(popcount64(0xFF), 8u);
    EXPECT_EQ(popcount64(0x8000'0000'0000'0000ull), 1u);
    EXPECT_EQ(popcount64(~0ull), 64u);
    EXPECT_EQ(popcount64(0xAAAA'AAAA'AAAA'AAAAull), 32u);
}

TEST(Popcount, RandomAgainstStd) {
    std::mt19937_64 rng(1);
    for (int i = 0; i < 100'000; ++i) {
        const std::uint64_t x = rng();
        ASSERT_EQ(popcount64(x), static_cast<unsigned>(std::popcount(x))) << std::hex << x;
    }
}

TEST(LowestSetBit, Isolate) {
    EXPECT_EQ(isolate_lowest_set_bit(0b1011000), 0b0001000u);
    EXPECT_EQ(isolate_lowest_set_bit(0), 0u);
    EXPECT_EQ(isolate_lowest_set_bit(1), 1u);
    EXPECT_EQ(isolate_lowest_set_bit(0x8000'0000'0000'0000ull), 0x8000'0000'0000'0000ull);
    EXPECT_EQ(isolate_lowest_set_bit(~0ull), 1u);
}

TEST(LowestSetBit, Clear) {
    EXPECT_EQ(clear_lowest_set_bit(0b1011000), 0b1010000u);
    EXPECT_EQ(clear_lowest_set_bit(0), 0u);
    EXPECT_EQ(clear_lowest_set_bit(1), 0u);
    EXPECT_EQ(clear_lowest_set_bit(0x8000'0000'0000'0000ull), 0u);
    EXPECT_EQ(clear_lowest_set_bit(~0ull), ~1ull);
}

TEST(Pow2, IsPow2) {
    EXPECT_FALSE(is_pow2(0));
    EXPECT_TRUE(is_pow2(1));
    EXPECT_TRUE(is_pow2(64));
    EXPECT_TRUE(is_pow2(16 * 1024));
    EXPECT_FALSE(is_pow2(48 * 1024));  // Golden Cove L1D size is not a power of two
    EXPECT_TRUE(is_pow2(1ull << 63));
    EXPECT_FALSE(is_pow2((1ull << 63) + 1));
    EXPECT_FALSE(is_pow2(~0ull));
}

TEST(Pow2, NextPow2) {
    EXPECT_EQ(next_pow2(0), 1u);
    EXPECT_EQ(next_pow2(1), 1u);
    EXPECT_EQ(next_pow2(2), 2u);
    EXPECT_EQ(next_pow2(3), 4u);
    EXPECT_EQ(next_pow2(5), 8u);
    EXPECT_EQ(next_pow2(4096), 4096u);
    EXPECT_EQ(next_pow2(4097), 8192u);
    EXPECT_EQ(next_pow2(48 * 1024), 64u * 1024);
    EXPECT_EQ(next_pow2((1ull << 62) + 1), 1ull << 63);
    EXPECT_EQ(next_pow2(1ull << 63), 1ull << 63);
}

TEST(Pow2, NextPow2RandomAgainstStd) {
    std::mt19937_64 rng(3);
    for (int i = 0; i < 100'000; ++i) {
        const std::uint64_t x = rng() >> (1 + rng() % 63);  // keep x <= 2^63
        ASSERT_EQ(next_pow2(x), std::bit_ceil(x)) << x;
    }
}

TEST(ReverseBits, Examples) {
    EXPECT_EQ(reverse_bits(0), 0u);
    EXPECT_EQ(reverse_bits(1), 0x8000'0000u);
    EXPECT_EQ(reverse_bits(0x0000'000Fu), 0xF000'0000u);
    EXPECT_EQ(reverse_bits(43261596u), 964176192u);
    EXPECT_EQ(reverse_bits(4294967293u), 3221225471u);
    EXPECT_EQ(reverse_bits(0xFFFF'FFFFu), 0xFFFF'FFFFu);
}

TEST(ReverseBits, RandomBitByBit) {
    std::mt19937 rng(5);
    for (int i = 0; i < 10'000; ++i) {
        const std::uint32_t x = rng();
        const std::uint32_t r = reverse_bits(x);
        for (int b = 0; b < 32; ++b) ASSERT_EQ((x >> b) & 1u, (r >> (31 - b)) & 1u) << x;
        ASSERT_EQ(reverse_bits(r), x);
    }
}

TEST(Align, Up) {
    EXPECT_EQ(align_up(0x1001, 4096), 0x2000u);               // 4 KiB page
    EXPECT_EQ(align_up(0x1000, 4096), 0x1000u);
    EXPECT_EQ(align_up(0, 4096), 0u);
    EXPECT_EQ(align_up(0x7F01, 0x4000), 0x8000u);             // 16 KiB Apple page
    EXPECT_EQ(align_up(0x200001, 0x200000), 0x400000u);       // 2 MiB huge page
    EXPECT_EQ(align_up(0x1041, 64), 0x1080u);                 // 64 B x86 line
    EXPECT_EQ(align_up(0x1041, 128), 0x1080u);                // 128 B Apple line
    EXPECT_EQ(align_up(0x10C1, 128), 0x1100u);
    EXPECT_EQ(align_up(13, 1), 13u);
}

TEST(Align, Down) {
    EXPECT_EQ(align_down(0x1FFF, 4096), 0x1000u);
    EXPECT_EQ(align_down(0x1000, 4096), 0x1000u);
    EXPECT_EQ(align_down(0x7FFF, 0x4000), 0x4000u);
    EXPECT_EQ(align_down(0x3FFFFF, 0x200000), 0x200000u);
    EXPECT_EQ(align_down(0x10FF, 128), 0x1080u);
    EXPECT_EQ(align_down(0xFFFF'FFFF'FFFF'FFFFull, 64), 0xFFFF'FFFF'FFFF'FFC0ull);
    EXPECT_EQ(align_down(13, 1), 13u);
}
