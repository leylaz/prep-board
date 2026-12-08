#pragma once

#include <concepts>
#include <cstddef>
#include <cstdint>
#include <type_traits>

// Write-the-code tasks from README.md. Each comment names its question.
// No __builtin_* and no <bit>, <utility> or <stdckdint.h> unless the question allows it.

// ---- Part 2 -----------------------------------------------------------------

// 2.3: number of UTF-8 lead bytes of multi-byte sequences (0xC2..0xF4) in s[0..n).
// Must give the same answer whether plain char is signed (x86-64) or unsigned (AArch64).
int count_lead_bytes(const char* s, std::size_t n);

// ---- Part 3 -----------------------------------------------------------------

// 3.5: read and write a big-endian 64-bit value (network byte order) at p.
std::uint64_t load_be64(const unsigned char* p);
void store_be64(unsigned char* p, std::uint64_t v);

// 3.6: division rounding toward negative infinity, and the matching modulo
// (the result has the sign of b). Precondition: b != 0, and not (a == INT64_MIN && b == -1).
std::int64_t floor_div(std::int64_t a, std::int64_t b);
std::int64_t floor_mod(std::int64_t a, std::int64_t b);

// 3.7: |x| as an unsigned value. Correct for INT32_MIN.
std::uint32_t magnitude_u32(std::int32_t x);

// 3.9: like __builtin_add_overflow / __builtin_mul_overflow: store the result wrapped modulo
// 2^N in *out and return true if the mathematical result does not fit.
// No builtins, no wider type (no int64_t in the 32-bit one, no __int128 in the 64-bit one).
bool checked_add_i32(std::int32_t a, std::int32_t b, std::int32_t* out);
bool checked_mul_i64(std::int64_t a, std::int64_t b, std::int64_t* out);

// ---- Part 4 -----------------------------------------------------------------

// 4.6: a < b as mathematical integers, without std::cmp_less and without a wider type.
bool safe_less(std::int64_t a, std::uint64_t b);

// ---- Part 5 -----------------------------------------------------------------

// 5.8: RFC 1071 Internet checksum over len bytes (IPv4 header, or any length, odd included).
std::uint16_t ipv4_checksum(const std::uint8_t* data, std::size_t len);

// ---- Part 6 -----------------------------------------------------------------

struct F32Parts {
    bool sign;
    std::uint32_t biased_exponent;  // 8 bits
    std::uint32_t fraction;         // 23 bits, without the implicit leading 1
};

// 6.3: split a binary32 into its fields.
F32Parts decompose_f32(float x);

// 6.9: convert like Rust's `as`: truncate toward zero, NaN -> 0, saturate out-of-range values
// to INT64_MIN / INT64_MAX. No undefined behavior for any input.
std::int64_t f64_to_i64_sat(double x);

// ---- Part 7 -----------------------------------------------------------------

// 7.2: reorder the members (keep every member, its name and its type, no #pragma pack or
// attributes) so that sizeof(Order) == 24.
// Largest alignment first: 8 + 8 + 4 + 2 + 1 + 1 = 24 bytes, no padding at all.
struct Order {
    std::uint64_t order_id;
    std::int64_t ts_ns;
    std::uint32_t price_ticks;
    std::uint16_t qty_lots;
    char side;  // 'B' or 'S'
    bool is_ioc;
};

// 7.6: read a uint32_t from a possibly misaligned address without undefined behavior.
std::uint32_t load_u32_unaligned(const void* p);

// ---- Part 8 -----------------------------------------------------------------

// 8.6: |x| in the unsigned type of the same width, for every integer type except bool.
// magnitude(std::int8_t{-128}) == 128, magnitude(INT64_MIN) == 2^63, magnitude(7u) == 7u.
template <std::integral T>
    requires(!std::is_same_v<T, bool>)
std::make_unsigned_t<T> magnitude(T x) {
    using U = std::make_unsigned_t<T>;
    const U u = static_cast<U>(x);  // modulo 2^N: well-defined for every value
    if constexpr (std::is_signed_v<T>) {
        // U(0) - u promotes to int for 8- and 16-bit U, so cast the result back to U.
        return x < 0 ? static_cast<U>(U{0} - u) : u;
    } else {
        return u;
    }
}
