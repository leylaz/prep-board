#include "int_types_asm.h"

#include <gtest/gtest.h>

#include <cmath>
#include <cstdint>
#include <limits>
#include <random>
#include <vector>

// Thunks from test_dirty_args.S: same functions, but the test controls all 64 bits of each
// argument register, so garbage above an 8- or 32-bit argument reaches your code.
extern "C" {
std::int64_t dirty_widen_i8(std::uint64_t raw);
std::uint64_t dirty_widen_u8(std::uint64_t raw);
std::uint64_t dirty_widen_u32(std::uint64_t raw);
bool dirty_less_i32(std::uint64_t a, std::uint64_t b);
bool dirty_less_u32(std::uint64_t a, std::uint64_t b);
std::int32_t dirty_sat_add_i32(std::uint64_t a, std::uint64_t b);
bool dirty_checked_add_i32(std::uint64_t a, std::uint64_t b, std::int32_t* out);
}

namespace {

constexpr std::int32_t I32_MIN = std::numeric_limits<std::int32_t>::min();
constexpr std::int32_t I32_MAX = std::numeric_limits<std::int32_t>::max();
constexpr std::uint32_t U32_MAX = std::numeric_limits<std::uint32_t>::max();
constexpr std::int64_t I64_MIN = std::numeric_limits<std::int64_t>::min();
constexpr std::int64_t I64_MAX = std::numeric_limits<std::int64_t>::max();
constexpr std::uint64_t U64_MAX = std::numeric_limits<std::uint64_t>::max();
__extension__ typedef unsigned __int128 u128;  // __extension__: no -Wpedantic warning
constexpr std::uint64_t GARBAGE = 0xDEAD'BEEF'0000'0000;  // upper 32 bits set

std::uint64_t dirty32(std::uint32_t v) { return GARBAGE | v; }

const std::vector<std::int32_t> kI32 = {0, 1, -1, 2, -2, 100, -100, I32_MAX, I32_MIN, I32_MAX - 1, I32_MIN + 1,
                                        1'000'000'000, -1'000'000'000, 1'073'741'824, -1'073'741'824};

}  // namespace

// ---- 9.2 ---------------------------------------------------------------------

TEST(Asm, WidenI8) {
    EXPECT_EQ(asm_widen_i8(0), 0);
    EXPECT_EQ(asm_widen_i8(1), 1);
    EXPECT_EQ(asm_widen_i8(-1), -1);
    EXPECT_EQ(asm_widen_i8(127), 127);
    EXPECT_EQ(asm_widen_i8(-128), -128);
    EXPECT_EQ(dirty_widen_i8(0x1234'5678'9ABC'DE80), -128);
    EXPECT_EQ(dirty_widen_i8(0xFFFF'FFFF'FFFF'FF7F), 127);
}

TEST(Asm, WidenU8) {
    EXPECT_EQ(asm_widen_u8(0), 0u);
    EXPECT_EQ(asm_widen_u8(255), 255u);
    EXPECT_EQ(asm_widen_u8(128), 128u);
    EXPECT_EQ(dirty_widen_u8(0xFFFF'FFFF'FFFF'FF80), 128u);
    EXPECT_EQ(dirty_widen_u8(0x1234'5678'9ABC'DE00), 0u);
}

TEST(Asm, WidenU32) {
    EXPECT_EQ(asm_widen_u32(U32_MAX), 4'294'967'295u);
    EXPECT_EQ(asm_widen_u32(0x8000'0000u), 0x8000'0000u);
    EXPECT_EQ(dirty_widen_u32(dirty32(0x8000'0000u)), 0x8000'0000u);
    EXPECT_EQ(dirty_widen_u32(dirty32(0)), 0u);
}

// ---- 9.3 ---------------------------------------------------------------------

TEST(Asm, LessI32) {
    for (std::int32_t a : kI32)
        for (std::int32_t b : kI32) {
            ASSERT_EQ(asm_less_i32(a, b), a < b) << a << " " << b;
            ASSERT_EQ(dirty_less_i32(dirty32(static_cast<std::uint32_t>(a)), static_cast<std::uint32_t>(b)), a < b)
                << a << " " << b;
        }
}

TEST(Asm, LessU32) {
    for (std::int32_t ai : kI32)
        for (std::int32_t bi : kI32) {
            const auto a = static_cast<std::uint32_t>(ai), b = static_cast<std::uint32_t>(bi);
            ASSERT_EQ(asm_less_u32(a, b), a < b) << a << " " << b;
            ASSERT_EQ(dirty_less_u32(dirty32(a), b), a < b) << a << " " << b;
        }
    EXPECT_FALSE(asm_less_u32(static_cast<std::uint32_t>(-1), 0));  // -1 < 0u is false in C++ too
}

// ---- 9.4 ---------------------------------------------------------------------

TEST(Asm, CheckedAddI32) {
    for (std::int32_t a : kI32)
        for (std::int32_t b : kI32) {
            std::int32_t got = 0, want = 0;
            const bool w = __builtin_add_overflow(a, b, &want);
            ASSERT_EQ(asm_checked_add_i32(a, b, &got), w) << a << " + " << b;
            ASSERT_EQ(got, want) << a << " + " << b;
            got = 0;
            ASSERT_EQ(dirty_checked_add_i32(dirty32(static_cast<std::uint32_t>(a)), dirty32(static_cast<std::uint32_t>(b)), &got), w);
            ASSERT_EQ(got, want);
        }
}

TEST(Asm, CheckedAddU64) {
    std::uint64_t r = 0;
    EXPECT_FALSE(asm_checked_add_u64(1, 2, &r));
    EXPECT_EQ(r, 3u);
    EXPECT_TRUE(asm_checked_add_u64(U64_MAX, 1, &r));
    EXPECT_EQ(r, 0u);
    EXPECT_TRUE(asm_checked_add_u64(U64_MAX, U64_MAX, &r));
    EXPECT_EQ(r, U64_MAX - 1);
    // 0x7FFF... + 1 sets OF but not CF: unsigned add must not report it.
    EXPECT_FALSE(asm_checked_add_u64(0x7FFF'FFFF'FFFF'FFFF, 1, &r));
    EXPECT_EQ(r, 0x8000'0000'0000'0000u);
    EXPECT_FALSE(asm_checked_add_u64(0, 0, &r));
}

// ---- 9.5 ---------------------------------------------------------------------

TEST(Asm, SarI64) {
    EXPECT_EQ(asm_sar_i64(-16, 2), -4);
    EXPECT_EQ(asm_sar_i64(-1, 63), -1);
    EXPECT_EQ(asm_sar_i64(I64_MIN, 63), -1);
    EXPECT_EQ(asm_sar_i64(I64_MAX, 62), 1);
    EXPECT_EQ(asm_sar_i64(-7, 1), -4);  // floor, not truncation
    EXPECT_EQ(asm_sar_i64(1'733'659'200'123'456'789, 0), 1'733'659'200'123'456'789);
    EXPECT_EQ(asm_sar_i64(-256, 64 + 4), -16);  // count is masked to 6 bits by the hardware
}

TEST(Asm, RotlU64) {
    EXPECT_EQ(asm_rotl_u64(0x8000'0000'0000'0001u, 1), 3u);
    EXPECT_EQ(asm_rotl_u64(0x0123'4567'89AB'CDEFu, 0), 0x0123'4567'89AB'CDEFu);
    EXPECT_EQ(asm_rotl_u64(0x0123'4567'89AB'CDEFu, 32), 0x89AB'CDEF'0123'4567u);
    EXPECT_EQ(asm_rotl_u64(0x0123'4567'89AB'CDEFu, 4), 0x1234'5678'9ABC'DEF0u);
    EXPECT_EQ(asm_rotl_u64(1, 63), 0x8000'0000'0000'0000u);
    EXPECT_EQ(asm_rotl_u64(1, 64), 1u);
}

// ---- 9.6 ---------------------------------------------------------------------

TEST(Asm, DivmodI64) {
    std::int64_t rem = 0;
    EXPECT_EQ(asm_divmod_i64(7, 2, &rem), 3);
    EXPECT_EQ(rem, 1);
    EXPECT_EQ(asm_divmod_i64(-7, 2, &rem), -3);
    EXPECT_EQ(rem, -1);
    EXPECT_EQ(asm_divmod_i64(7, -2, &rem), -3);
    EXPECT_EQ(rem, 1);
    EXPECT_EQ(asm_divmod_i64(I64_MIN, 1, &rem), I64_MIN);
    EXPECT_EQ(rem, 0);
    EXPECT_EQ(asm_divmod_i64(I64_MIN, I64_MAX, &rem), -1);
    EXPECT_EQ(rem, -1);
    EXPECT_EQ(asm_divmod_i64(1'733'659'200'123'456'789, 1'000'000'000, &rem), 1'733'659'200);
    EXPECT_EQ(rem, 123'456'789);
    EXPECT_EQ(asm_divmod_i64(-1, I64_MIN, &rem), 0);
    EXPECT_EQ(rem, -1);
}

TEST(AsmDeathTest, DivmodI64MinByMinusOneTraps) {
    // idiv raises #DE when the quotient does not fit, and Linux delivers it as SIGFPE.
    // Under ASan the sanitizer catches SIGFPE and exits with an error instead, so accept any death.
    std::int64_t rem = 0;
    EXPECT_DEATH(asm_divmod_i64(I64_MIN, -1, &rem), "");
}

TEST(Asm, DivmodU64) {
    std::uint64_t rem = 0;
    EXPECT_EQ(asm_divmod_u64(U64_MAX, 10, &rem), 1'844'674'407'370'955'161u);
    EXPECT_EQ(rem, 5u);
    EXPECT_EQ(asm_divmod_u64(0x8000'0000'0000'0000u, 3, &rem), 3'074'457'345'618'258'602u);
    EXPECT_EQ(rem, 2u);
    EXPECT_EQ(asm_divmod_u64(5, U64_MAX, &rem), 0u);
    EXPECT_EQ(rem, 5u);
    EXPECT_EQ(asm_divmod_u64(U64_MAX, 1, &rem), U64_MAX);
    EXPECT_EQ(rem, 0u);
}

// ---- 9.7 ---------------------------------------------------------------------

TEST(Asm, MulhiU64) {
    EXPECT_EQ(asm_mulhi_u64(U64_MAX, U64_MAX), U64_MAX - 1);
    EXPECT_EQ(asm_mulhi_u64(1ull << 32, 1ull << 32), 1u);
    EXPECT_EQ(asm_mulhi_u64(U64_MAX, 2), 1u);
    EXPECT_EQ(asm_mulhi_u64(0, U64_MAX), 0u);
    std::mt19937_64 rng(3);
    for (int i = 0; i < 1000; ++i) {
        const std::uint64_t a = rng(), b = rng();
        ASSERT_EQ(asm_mulhi_u64(a, b), static_cast<std::uint64_t>((static_cast<u128>(a) * b) >> 64));
    }
}

// ---- 9.8 ---------------------------------------------------------------------

TEST(Asm, SatAddI32) {
    for (std::int32_t a : kI32)
        for (std::int32_t b : kI32) {
            const std::int64_t exact = std::int64_t{a} + b;
            const std::int32_t want = exact > I32_MAX ? I32_MAX : exact < I32_MIN ? I32_MIN : static_cast<std::int32_t>(exact);
            ASSERT_EQ(asm_sat_add_i32(a, b), want) << a << " + " << b;
            ASSERT_EQ(dirty_sat_add_i32(dirty32(static_cast<std::uint32_t>(a)), dirty32(static_cast<std::uint32_t>(b))), want);
        }
}

TEST(Asm, AbsU64) {
    EXPECT_EQ(asm_abs_u64(0), 0u);
    EXPECT_EQ(asm_abs_u64(-1), 1u);
    EXPECT_EQ(asm_abs_u64(5), 5u);
    EXPECT_EQ(asm_abs_u64(-5), 5u);
    EXPECT_EQ(asm_abs_u64(I64_MAX), static_cast<std::uint64_t>(I64_MAX));
    EXPECT_EQ(asm_abs_u64(I64_MIN), 0x8000'0000'0000'0000u);
    EXPECT_EQ(asm_abs_u64(I64_MIN + 1), static_cast<std::uint64_t>(I64_MAX));
}

// ---- 9.9 ---------------------------------------------------------------------

TEST(Asm, F64ToI64Trunc) {
    EXPECT_EQ(asm_f64_to_i64_trunc(2.9), 2);
    EXPECT_EQ(asm_f64_to_i64_trunc(-2.9), -2);
    EXPECT_EQ(asm_f64_to_i64_trunc(-0.0), 0);
    EXPECT_EQ(asm_f64_to_i64_trunc(-9'223'372'036'854'775'808.0), I64_MIN);
    // Out of range and NaN give the "integer indefinite" value 0x8000000000000000.
    EXPECT_EQ(asm_f64_to_i64_trunc(1e19), I64_MIN);
    EXPECT_EQ(asm_f64_to_i64_trunc(-1e19), I64_MIN);
    EXPECT_EQ(asm_f64_to_i64_trunc(std::nan("")), I64_MIN);
    EXPECT_EQ(asm_f64_to_i64_trunc(std::numeric_limits<double>::infinity()), I64_MIN);
}

TEST(Asm, I64ToF64) {
    EXPECT_EQ(asm_i64_to_f64(0), 0.0);
    EXPECT_EQ(asm_i64_to_f64(-1), -1.0);
    EXPECT_EQ(asm_i64_to_f64(I64_MIN), -9'223'372'036'854'775'808.0);
    EXPECT_EQ(asm_i64_to_f64(9'007'199'254'740'993), 9'007'199'254'740'992.0);  // 2^53 + 1 rounds to even
    EXPECT_EQ(asm_i64_to_f64(1'733'659'200'123'456'789), 1'733'659'200'123'456'768.0);
}

TEST(Asm, F64Compare) {
    const double nan = std::nan("");
    EXPECT_TRUE(asm_f64_unordered(nan, 1.0));
    EXPECT_TRUE(asm_f64_unordered(1.0, nan));
    EXPECT_TRUE(asm_f64_unordered(nan, nan));
    EXPECT_FALSE(asm_f64_unordered(1.0, 2.0));
    EXPECT_FALSE(asm_f64_unordered(std::numeric_limits<double>::infinity(), 0.0));
    EXPECT_TRUE(asm_f64_equal(1.0, 1.0));
    EXPECT_TRUE(asm_f64_equal(0.0, -0.0));
    EXPECT_FALSE(asm_f64_equal(1.0, 2.0));
    EXPECT_FALSE(asm_f64_equal(nan, nan));
    EXPECT_FALSE(asm_f64_equal(nan, 1.0));
    EXPECT_TRUE(asm_f64_equal(std::numeric_limits<double>::infinity(), std::numeric_limits<double>::infinity()));
}

// ---- 9.10 --------------------------------------------------------------------

TEST(Asm, WinSum5) {
    EXPECT_EQ(asm_win_sum5(1, 2, 3, 4, 5), 15);
    EXPECT_EQ(asm_win_sum5(0, 0, 0, 0, 1'733'659'200'123'456'789), 1'733'659'200'123'456'789);
    EXPECT_EQ(asm_win_sum5(-1, -2, -3, -4, -5), -15);
    EXPECT_EQ(asm_win_sum5(10, 0, 0, 0, 0), 10);
    EXPECT_EQ(asm_win_sum5(0, 0, 0, 1'000'000'007, 0), 1'000'000'007);
}
