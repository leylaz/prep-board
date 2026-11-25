#include "mem.h"

#include <gtest/gtest.h>

#include <cstdint>
#include <cstring>
#include <vector>

namespace {

constexpr std::size_t kGuard = 32;
constexpr unsigned char kPoison = 0xEE;

// A buffer with guard bytes on both sides, aligned to 64 so offsets are exact.
struct Buf {
    explicit Buf(std::size_t n) : raw(n + 2 * kGuard + 64, kPoison) {
        const auto a = reinterpret_cast<std::uintptr_t>(raw.data() + kGuard);
        base = raw.data() + kGuard + (64 - a % 64) % 64;
    }
    std::vector<unsigned char> raw;
    unsigned char* base;
};

void Pattern(unsigned char* p, std::size_t n, unsigned seed) {
    for (std::size_t i = 0; i < n; ++i) p[i] = static_cast<unsigned char>((i * 131 + seed * 7 + 1) & 0xFF);
}

}  // namespace

// Every (dst offset, src offset, length) combination up to 2 words past the
// alignment boundary, checked against memmove and the guard bytes around dst.
TEST(MyMemcpy, AllAlignmentsAndLengths) {
    for (std::size_t doff = 0; doff < 16; ++doff) {
        for (std::size_t soff = 0; soff < 16; ++soff) {
            for (std::size_t n : {0, 1, 2, 3, 7, 8, 9, 15, 16, 17, 31, 32, 33, 63, 64, 65, 255, 256, 1000}) {
                Buf s(1100), d(1100);
                Pattern(s.base + soff, n, static_cast<unsigned>(doff + soff + n));
                std::vector<unsigned char> expect(d.raw);
                std::memcpy(expect.data() + (d.base - d.raw.data()) + doff, s.base + soff, n);
                void* r = my_memcpy(d.base + doff, s.base + soff, n);
                ASSERT_EQ(r, d.base + doff);
                ASSERT_EQ(d.raw, expect) << "doff " << doff << " soff " << soff << " n " << n;
            }
        }
    }
}

TEST(MyMemcpy, LargeCopy) {
    const std::size_t n = (1 << 20) + 13;
    Buf s(n), d(n);
    Pattern(s.base + 3, n, 42);
    my_memcpy(d.base + 5, s.base + 3, n);
    EXPECT_EQ(std::memcmp(d.base + 5, s.base + 3, n), 0);
    EXPECT_EQ(d.base[4], kPoison);
    EXPECT_EQ(d.base[5 + n], kPoison);
}

// Overlap in both directions at every shift up to 2 words, plus src == dst.
TEST(MyMemmove, OverlapBothDirections) {
    for (std::size_t n : {1, 7, 8, 9, 16, 31, 64, 100, 513}) {
        for (long shift = -20; shift <= 20; ++shift) {
            for (std::size_t base_off = 0; base_off < 8; ++base_off) {
                Buf b(700);
                unsigned char* src = b.base + 30 + base_off;
                Pattern(src, n, static_cast<unsigned>(n + base_off));
                std::vector<unsigned char> expect(b.raw);
                const std::size_t so = src - b.raw.data();
                std::memmove(expect.data() + so + shift, expect.data() + so, n);
                void* r = my_memmove(src + shift, src, n);
                ASSERT_EQ(r, src + shift);
                ASSERT_EQ(b.raw, expect) << "n " << n << " shift " << shift << " base_off " << base_off;
            }
        }
    }
}

TEST(MyMemmove, NonOverlappingAndZero) {
    Buf s(300), d(300);
    Pattern(s.base + 1, 257, 3);
    my_memmove(d.base + 2, s.base + 1, 257);
    EXPECT_EQ(std::memcmp(d.base + 2, s.base + 1, 257), 0);
    std::vector<unsigned char> before(d.raw);
    my_memmove(d.base, s.base, 0);
    EXPECT_EQ(d.raw, before);
}

TEST(MyMemset, AllAlignmentsAndLengths) {
    for (std::size_t off = 0; off < 16; ++off) {
        for (std::size_t n : {0, 1, 7, 8, 9, 15, 16, 17, 63, 64, 65, 1000}) {
            Buf d(1100);
            std::vector<unsigned char> expect(d.raw);
            std::memset(expect.data() + (d.base - d.raw.data()) + off, 0x1A5, n);  // only the low byte counts
            void* r = my_memset(d.base + off, 0x1A5, n);
            ASSERT_EQ(r, d.base + off);
            ASSERT_EQ(d.raw, expect) << "off " << off << " n " << n;
        }
    }
}

TEST(ByteMemcpy, Copies) {
    Buf s(100), d(100);
    Pattern(s.base, 77, 9);
    byte_memcpy(d.base + 1, s.base, 77);
    EXPECT_EQ(std::memcmp(d.base + 1, s.base, 77), 0);
    EXPECT_EQ(d.base[78], kPoison);
}
