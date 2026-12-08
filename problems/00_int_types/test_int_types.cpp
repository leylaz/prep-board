#include "int_types.hpp"

#include <gtest/gtest.h>

#include <bit>
#include <cmath>
#include <cstdint>
#include <cstring>
#include <limits>
#include <random>
#include <type_traits>
#include <utility>
#include <vector>

// The tests use builtins, <bit> and <utility> as references. Your solutions must not.

namespace {

constexpr std::int32_t I32_MIN = std::numeric_limits<std::int32_t>::min();
constexpr std::int32_t I32_MAX = std::numeric_limits<std::int32_t>::max();
constexpr std::int64_t I64_MIN = std::numeric_limits<std::int64_t>::min();
constexpr std::int64_t I64_MAX = std::numeric_limits<std::int64_t>::max();
constexpr std::uint64_t U64_MAX = std::numeric_limits<std::uint64_t>::max();

// Edge values plus random ones, for the overflow checks.
std::vector<std::int64_t> edge_i64() {
    std::vector<std::int64_t> v = {0, 1, -1, 2, -2, 3, -3, 7, -7,
                                   I64_MAX, I64_MIN, I64_MAX - 1, I64_MIN + 1,
                                   3'037'000'499, 3'037'000'500, -3'037'000'499, -3'037'000'500,  // around sqrt(2^63)
                                   4'294'967'296, -4'294'967'296, 2'147'483'648, -2'147'483'648,
                                   I64_MIN / 2, I64_MAX / 2, I64_MIN / 3, I64_MAX / 3};
    std::mt19937_64 rng(42);
    for (int i = 0; i < 200; ++i) {
        const auto r = static_cast<std::int64_t>(rng());
        v.push_back(r);
        v.push_back(r >> (rng() % 64));  // spread magnitudes
    }
    return v;
}

}  // namespace

// ---- 2.3 ---------------------------------------------------------------------

TEST(Part2, CountLeadBytesAscii) {
    EXPECT_EQ(count_lead_bytes("", 0), 0);
    EXPECT_EQ(count_lead_bytes("GET /index.html HTTP/1.1", 24), 0);
}

TEST(Part2, CountLeadBytesUtf8) {
    const char* s = "h\xC3\xA9llo \xE6\x97\xA5\xE6\x9C\xAC";  // "héllo 日本"
    EXPECT_EQ(count_lead_bytes(s, std::strlen(s)), 3);
    const char* emoji = "\xF0\x9F\x98\x80!";  // U+1F600 then '!'
    EXPECT_EQ(count_lead_bytes(emoji, 5), 1);
    // Continuation bytes (0x80..0xBF) and invalid bytes (0xC0, 0xC1, 0xF5..0xFF) are not leads.
    const char bad[] = {'\x80', '\xBF', '\xC0', '\xC1', '\xF5', '\xFF', '\xC2', '\xF4'};
    EXPECT_EQ(count_lead_bytes(bad, sizeof bad), 2);
}

// ---- 3.5 ---------------------------------------------------------------------

TEST(Part3, LoadBe64) {
    // 2024-12-08 12:00:00 UTC in ns since the epoch, big-endian on the wire.
    const unsigned char wire[8] = {0x18, 0x0F, 0x31, 0xDB, 0x69, 0x96, 0x80, 0x00};
    EXPECT_EQ(load_be64(wire), 1'733'659'200'000'000'000u);
    const unsigned char ones[8] = {0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF};
    EXPECT_EQ(load_be64(ones), U64_MAX);
    const unsigned char high[8] = {0x80, 0, 0, 0, 0, 0, 0, 0x01};
    EXPECT_EQ(load_be64(high), 0x8000'0000'0000'0001u);
}

TEST(Part3, StoreBe64RoundTrip) {
    unsigned char buf[9] = {};
    store_be64(buf + 1, 0x0102'0304'0506'0708u);  // misaligned destination on purpose
    const unsigned char want[8] = {1, 2, 3, 4, 5, 6, 7, 8};
    EXPECT_EQ(std::memcmp(buf + 1, want, 8), 0);
    EXPECT_EQ(buf[0], 0);
    std::mt19937_64 rng(7);
    for (int i = 0; i < 1000; ++i) {
        const std::uint64_t v = rng();
        store_be64(buf, v);
        ASSERT_EQ(load_be64(buf), v);
        ASSERT_EQ(buf[0], static_cast<unsigned char>(v >> 56));
    }
}

// ---- 3.6 ---------------------------------------------------------------------

TEST(Part3, FloorDivMod) {
    EXPECT_EQ(floor_div(7, 2), 3);
    EXPECT_EQ(floor_div(-7, 2), -4);
    EXPECT_EQ(floor_div(7, -2), -4);
    EXPECT_EQ(floor_div(-7, -2), 3);
    EXPECT_EQ(floor_div(-8, 2), -4);
    EXPECT_EQ(floor_mod(7, 2), 1);
    EXPECT_EQ(floor_mod(-7, 2), 1);
    EXPECT_EQ(floor_mod(7, -2), -1);
    EXPECT_EQ(floor_mod(-7, -2), -1);
    EXPECT_EQ(floor_mod(-8, 2), 0);
    // A trade 1.5 ms before the session start, bucketed into 1 ms bars: bar -2, 0.5 ms in.
    EXPECT_EQ(floor_div(-1'500'000, 1'000'000), -2);
    EXPECT_EQ(floor_mod(-1'500'000, 1'000'000), 500'000);
    EXPECT_EQ(floor_div(I64_MIN, 1), I64_MIN);
    EXPECT_EQ(floor_div(I64_MIN, 2), I64_MIN / 2);
    EXPECT_EQ(floor_div(I64_MAX, -1), -I64_MAX);
    EXPECT_EQ(floor_div(I64_MIN + 1, I64_MAX), -1);
    EXPECT_EQ(floor_mod(-1, I64_MAX), I64_MAX - 1);
}

TEST(Part3, FloorDivModIdentity) {
    for (std::int64_t a : edge_i64())
        for (std::int64_t b : {1L, -1L, 2L, -2L, 3L, -3L, 1'000'000L, -1'000'000L, I64_MAX, I64_MIN}) {
            if (a == I64_MIN && b == -1) continue;
            const std::int64_t q = floor_div(a, b), r = floor_mod(a, b);
            // a == q*b + r, computed modulo 2^64 so the check itself cannot overflow.
            ASSERT_EQ(static_cast<std::uint64_t>(q) * static_cast<std::uint64_t>(b) + static_cast<std::uint64_t>(r),
                      static_cast<std::uint64_t>(a)) << a << " " << b;
            ASSERT_TRUE(r == 0 || (r < 0) == (b < 0)) << a << " " << b;
            ASSERT_TRUE(b > 0 ? (r >= 0 && r < b) : (r <= 0 && r > b)) << a << " " << b;
        }
}

// ---- 3.7 ---------------------------------------------------------------------

TEST(Part3, MagnitudeU32) {
    EXPECT_EQ(magnitude_u32(0), 0u);
    EXPECT_EQ(magnitude_u32(-1), 1u);
    EXPECT_EQ(magnitude_u32(5), 5u);
    EXPECT_EQ(magnitude_u32(I32_MAX), 2'147'483'647u);
    EXPECT_EQ(magnitude_u32(I32_MIN), 2'147'483'648u);
    EXPECT_EQ(magnitude_u32(I32_MIN + 1), 2'147'483'647u);
}

// ---- 3.9 ---------------------------------------------------------------------

TEST(Part3, CheckedAddI32Edges) {
    std::int32_t r = 0;
    EXPECT_FALSE(checked_add_i32(1, 2, &r));
    EXPECT_EQ(r, 3);
    EXPECT_TRUE(checked_add_i32(I32_MAX, 1, &r));
    EXPECT_EQ(r, I32_MIN);
    EXPECT_TRUE(checked_add_i32(I32_MIN, -1, &r));
    EXPECT_EQ(r, I32_MAX);
    EXPECT_FALSE(checked_add_i32(I32_MAX, I32_MIN, &r));
    EXPECT_EQ(r, -1);
    EXPECT_TRUE(checked_add_i32(I32_MIN, I32_MIN, &r));
    EXPECT_EQ(r, 0);
    EXPECT_FALSE(checked_add_i32(I32_MAX, 0, &r));
    EXPECT_EQ(r, I32_MAX);
}

TEST(Part3, CheckedAddI32MatchesBuiltin) {
    std::vector<std::int32_t> v;
    for (std::int64_t x : edge_i64()) v.push_back(static_cast<std::int32_t>(x));
    for (std::int32_t a : v)
        for (std::int32_t b : v) {
            std::int32_t got = 0, want = 0;
            const bool o = checked_add_i32(a, b, &got);
            const bool w = __builtin_add_overflow(a, b, &want);
            ASSERT_EQ(o, w) << a << " + " << b;
            ASSERT_EQ(got, want) << a << " + " << b;
        }
}

TEST(Part3, CheckedMulI64Edges) {
    std::int64_t r = 0;
    EXPECT_FALSE(checked_mul_i64(3'037'000'499, 3'037'000'499, &r));
    EXPECT_EQ(r, 9'223'372'030'926'249'001);
    EXPECT_TRUE(checked_mul_i64(3'037'000'500, 3'037'000'500, &r));
    EXPECT_EQ(r, -9'223'372'036'709'301'616);
    EXPECT_TRUE(checked_mul_i64(I64_MIN, -1, &r));
    EXPECT_EQ(r, I64_MIN);
    EXPECT_TRUE(checked_mul_i64(-1, I64_MIN, &r));
    EXPECT_FALSE(checked_mul_i64(I64_MIN, 1, &r));
    EXPECT_EQ(r, I64_MIN);
    EXPECT_FALSE(checked_mul_i64(I64_MIN / 2, 2, &r));
    EXPECT_EQ(r, I64_MIN);
    EXPECT_TRUE(checked_mul_i64(I64_MIN / 2, -2, &r));
    EXPECT_FALSE(checked_mul_i64(0, I64_MIN, &r));
    EXPECT_EQ(r, 0);
    // 90 days in ns fits easily, 300 years does not.
    EXPECT_FALSE(checked_mul_i64(86'400'000'000'000, 90, &r));
    EXPECT_TRUE(checked_mul_i64(86'400'000'000'000, 365 * 300, &r));
}

TEST(Part3, CheckedMulI64MatchesBuiltin) {
    const auto v = edge_i64();
    for (std::int64_t a : v)
        for (std::int64_t b : v) {
            std::int64_t got = 0, want = 0;
            const bool o = checked_mul_i64(a, b, &got);
            const bool w = __builtin_mul_overflow(a, b, &want);
            ASSERT_EQ(o, w) << a << " * " << b;
            ASSERT_EQ(got, want) << a << " * " << b;
        }
}

// ---- 4.6 ---------------------------------------------------------------------

TEST(Part4, SafeLess) {
    EXPECT_TRUE(safe_less(-1, 0));
    EXPECT_TRUE(safe_less(-1, U64_MAX));
    EXPECT_TRUE(safe_less(I64_MIN, 0));
    EXPECT_FALSE(safe_less(0, 0));
    EXPECT_TRUE(safe_less(I64_MAX, static_cast<std::uint64_t>(I64_MAX) + 1));
    EXPECT_FALSE(safe_less(I64_MAX, static_cast<std::uint64_t>(I64_MAX)));
    EXPECT_FALSE(safe_less(5, 4));
    for (std::int64_t a : edge_i64())
        for (std::int64_t bi : edge_i64()) {
            const auto b = static_cast<std::uint64_t>(bi);
            ASSERT_EQ(safe_less(a, b), std::cmp_less(a, b)) << a << " " << b;
        }
}

// ---- 5.8 ---------------------------------------------------------------------

TEST(Part5, Ipv4ChecksumKnownHeader) {
    // 20-byte IPv4 header, 192.168.0.1 -> 192.168.0.199, UDP, TTL 64, DF set.
    std::uint8_t hdr[20] = {0x45, 0x00, 0x00, 0x73, 0x00, 0x00, 0x40, 0x00, 0x40, 0x11,
                            0x00, 0x00, 0xC0, 0xA8, 0x00, 0x01, 0xC0, 0xA8, 0x00, 0xC7};
    EXPECT_EQ(ipv4_checksum(hdr, sizeof hdr), 0xB861);
    hdr[10] = 0xB8;
    hdr[11] = 0x61;
    EXPECT_EQ(ipv4_checksum(hdr, sizeof hdr), 0);  // a valid header sums to 0xFFFF
}

TEST(Part5, Ipv4ChecksumCarriesAndOddLength) {
    const std::uint8_t ones[6] = {0xFF, 0xFF, 0xFF, 0xFF, 0x00, 0x01};
    // 0xFFFF + 0xFFFF + 0x0001 = 0x1FFFF, fold: 0xFFFF + 0x1 = 0x10000, fold: 0x0000 + 0x1 = 0x0001, ~ = 0xFFFE
    EXPECT_EQ(ipv4_checksum(ones, 6), 0xFFFE);
    const std::uint8_t odd[3] = {0x12, 0x34, 0x56};  // last byte is padded with a zero byte: 0x5600
    EXPECT_EQ(ipv4_checksum(odd, 3), static_cast<std::uint16_t>(~(0x1234 + 0x5600)));
    EXPECT_EQ(ipv4_checksum(nullptr, 0), 0xFFFF);
    // 64 KiB of 0xFF: many carries out of the 16-bit sum.
    std::vector<std::uint8_t> big(65'534, 0xFF);
    EXPECT_EQ(ipv4_checksum(big.data(), big.size()), 0);
}

// ---- 6.3 ---------------------------------------------------------------------

TEST(Part6, DecomposeF32) {
    auto p = decompose_f32(1.0f);
    EXPECT_EQ(p.sign, false);
    EXPECT_EQ(p.biased_exponent, 127u);
    EXPECT_EQ(p.fraction, 0u);
    p = decompose_f32(-0.15625f);  // -1.25 * 2^-3
    EXPECT_EQ(p.sign, true);
    EXPECT_EQ(p.biased_exponent, 124u);
    EXPECT_EQ(p.fraction, 0x200000u);
    p = decompose_f32(-0.0f);
    EXPECT_EQ(p.sign, true);
    EXPECT_EQ(p.biased_exponent, 0u);
    EXPECT_EQ(p.fraction, 0u);
    p = decompose_f32(std::numeric_limits<float>::denorm_min());
    EXPECT_EQ(p.biased_exponent, 0u);
    EXPECT_EQ(p.fraction, 1u);
    p = decompose_f32(std::numeric_limits<float>::infinity());
    EXPECT_EQ(p.biased_exponent, 255u);
    EXPECT_EQ(p.fraction, 0u);
    p = decompose_f32(std::numeric_limits<float>::quiet_NaN());
    EXPECT_EQ(p.biased_exponent, 255u);
    EXPECT_NE(p.fraction, 0u);
    p = decompose_f32(3.14159265f);
    EXPECT_EQ(p.biased_exponent, 128u);
    EXPECT_EQ(p.fraction, 0x490FDBu);
}

// ---- 6.9 ---------------------------------------------------------------------

TEST(Part6, F64ToI64Saturating) {
    EXPECT_EQ(f64_to_i64_sat(0.0), 0);
    EXPECT_EQ(f64_to_i64_sat(-0.0), 0);
    EXPECT_EQ(f64_to_i64_sat(2.9), 2);
    EXPECT_EQ(f64_to_i64_sat(-2.9), -2);
    EXPECT_EQ(f64_to_i64_sat(std::nan("")), 0);
    EXPECT_EQ(f64_to_i64_sat(std::numeric_limits<double>::infinity()), I64_MAX);
    EXPECT_EQ(f64_to_i64_sat(-std::numeric_limits<double>::infinity()), I64_MIN);
    EXPECT_EQ(f64_to_i64_sat(1e19), I64_MAX);
    EXPECT_EQ(f64_to_i64_sat(-1e19), I64_MIN);
    EXPECT_EQ(f64_to_i64_sat(9'223'372'036'854'775'808.0), I64_MAX);   // 2^63: just out of range
    EXPECT_EQ(f64_to_i64_sat(-9'223'372'036'854'775'808.0), I64_MIN);  // -2^63: in range
    EXPECT_EQ(f64_to_i64_sat(9'223'372'036'854'774'784.0), 9'223'372'036'854'774'784);  // largest double < 2^63
    EXPECT_EQ(f64_to_i64_sat(1'733'659'200.123456789e9), 1'733'659'200'123'456'768);
}

// ---- 7.2 ---------------------------------------------------------------------

TEST(Part7, OrderLayout) {
    EXPECT_EQ(sizeof(Order), 24u);
    EXPECT_EQ(alignof(Order), 8u);
    static_assert(std::is_aggregate_v<Order>);
    Order o{};
    o.side = 'B';
    o.order_id = 9'876'543'210;
    o.qty_lots = 500;
    o.price_ticks = 4'512'250;
    o.is_ioc = true;
    o.ts_ns = 1'733'659'200'123'456'789;
    static_assert(std::is_same_v<decltype(o.side), char>);
    static_assert(std::is_same_v<decltype(o.order_id), std::uint64_t>);
    static_assert(std::is_same_v<decltype(o.qty_lots), std::uint16_t>);
    static_assert(std::is_same_v<decltype(o.price_ticks), std::uint32_t>);
    static_assert(std::is_same_v<decltype(o.is_ioc), bool>);
    static_assert(std::is_same_v<decltype(o.ts_ns), std::int64_t>);
    EXPECT_EQ(o.price_ticks, 4'512'250u);
}

// ---- 7.6 ---------------------------------------------------------------------

TEST(Part7, LoadU32Unaligned) {
    alignas(8) const unsigned char buf[12] = {0, 0x78, 0x56, 0x34, 0x12, 0xEF, 0xBE, 0xAD, 0xDE, 0, 0, 0};
    EXPECT_EQ(load_u32_unaligned(buf + 1), 0x1234'5678u);  // little-endian host
    EXPECT_EQ(load_u32_unaligned(buf + 5), 0xDEAD'BEEFu);
    EXPECT_EQ(load_u32_unaligned(buf + 3), 0xBEEF'1234u);
}

// ---- 8.6 ---------------------------------------------------------------------

TEST(Part8, MagnitudeTemplate) {
    static_assert(std::is_same_v<decltype(magnitude(std::int8_t{0})), std::uint8_t>);
    static_assert(std::is_same_v<decltype(magnitude(0L)), unsigned long>);
    static_assert(std::is_same_v<decltype(magnitude('a')), unsigned char>);
    EXPECT_EQ(magnitude(std::int8_t{-128}), 128u);
    EXPECT_EQ(magnitude(std::int8_t{127}), 127u);
    EXPECT_EQ(magnitude(std::int16_t{-32768}), 32768u);
    EXPECT_EQ(magnitude(I32_MIN), 2'147'483'648u);
    EXPECT_EQ(magnitude(I64_MIN), 9'223'372'036'854'775'808u);
    EXPECT_EQ(magnitude(-1LL), 1ull);
    EXPECT_EQ(magnitude(7u), 7u);
    EXPECT_EQ(magnitude(U64_MAX), U64_MAX);
    EXPECT_EQ(magnitude(static_cast<signed char>(-5)), 5u);
}
