#include "int_types.hpp"

#include <cstring>
#include <limits>

// 2.3: convert each char to unsigned char before comparing. With signed char (x86-64) the
// bytes 0x80..0xFF are negative and `s[i] >= 0xC2` is never true.
int count_lead_bytes(const char* s, std::size_t n) {
    int count = 0;
    for (std::size_t i = 0; i < n; ++i) {
        const unsigned char b = static_cast<unsigned char>(s[i]);
        if (b >= 0xC2 && b <= 0xF4) ++count;
    }
    return count;
}

// 3.5: widen each byte to 64 bits before shifting. p[0] alone promotes to int, and
// int << 56 is undefined because 56 >= the width of int. Written out like this, GCC and
// Clang both compile it to one 8-byte load and a bswap (a loop over the bytes is not recognized).
std::uint64_t load_be64(const unsigned char* p) {
    return (std::uint64_t{p[0]} << 56) | (std::uint64_t{p[1]} << 48) | (std::uint64_t{p[2]} << 40) |
           (std::uint64_t{p[3]} << 32) | (std::uint64_t{p[4]} << 24) | (std::uint64_t{p[5]} << 16) |
           (std::uint64_t{p[6]} << 8) | std::uint64_t{p[7]};
}

void store_be64(unsigned char* p, std::uint64_t v) {
    // Each conversion to unsigned char keeps the low 8 bits (modulo 2^8).
    p[0] = static_cast<unsigned char>(v >> 56);
    p[1] = static_cast<unsigned char>(v >> 48);
    p[2] = static_cast<unsigned char>(v >> 40);
    p[3] = static_cast<unsigned char>(v >> 32);
    p[4] = static_cast<unsigned char>(v >> 24);
    p[5] = static_cast<unsigned char>(v >> 16);
    p[6] = static_cast<unsigned char>(v >> 8);
    p[7] = static_cast<unsigned char>(v);
}

// 3.6: C++ division truncates toward zero. When the remainder is nonzero and its sign differs
// from b's, the truncated quotient is one too large, so step it down and move r into b's sign.
std::int64_t floor_div(std::int64_t a, std::int64_t b) {
    std::int64_t q = a / b;
    const std::int64_t r = a % b;
    if (r != 0 && ((r < 0) != (b < 0))) --q;
    return q;
}

std::int64_t floor_mod(std::int64_t a, std::int64_t b) {
    std::int64_t r = a % b;
    if (r != 0 && ((r < 0) != (b < 0))) r += b;
    return r;
}

// 3.7: negate in unsigned arithmetic, which is modulo 2^32 and never overflows.
std::uint32_t magnitude_u32(std::int32_t x) {
    const auto u = static_cast<std::uint32_t>(x);
    return x < 0 ? 0u - u : u;
}

// 3.9: add in unsigned (wraps, defined), convert back (modular since C++20), then overflow
// happened exactly when a and b have the same sign and the result's sign differs from it.
bool checked_add_i32(std::int32_t a, std::int32_t b, std::int32_t* out) {
    const auto r = static_cast<std::int32_t>(static_cast<std::uint32_t>(a) + static_cast<std::uint32_t>(b));
    *out = r;
    return ((a ^ r) & (b ^ r)) < 0;
}

// 3.9: wrapped product from unsigned arithmetic, then a division-based range check per sign case.
bool checked_mul_i64(std::int64_t a, std::int64_t b, std::int64_t* out) {
    constexpr std::int64_t kMax = std::numeric_limits<std::int64_t>::max();
    constexpr std::int64_t kMin = std::numeric_limits<std::int64_t>::min();
    *out = static_cast<std::int64_t>(static_cast<std::uint64_t>(a) * static_cast<std::uint64_t>(b));
    if (a == 0 || b == 0) return false;
    if (a == -1) return b == kMin;  // -kMin does not fit, and kMin / -1 below would trap
    if (b == -1) return a == kMin;
    if (a > 0) return b > 0 ? a > kMax / b : b < kMin / a;
    return b > 0 ? a < kMin / b : a < kMax / b;
}

// 4.6: a negative a is below every unsigned b. Otherwise a fits in uint64_t exactly.
bool safe_less(std::int64_t a, std::uint64_t b) {
    return a < 0 || static_cast<std::uint64_t>(a) < b;
}

// 5.8: one's-complement sum of 16-bit big-endian words, carries folded back in, then inverted.
std::uint16_t ipv4_checksum(const std::uint8_t* data, std::size_t len) {
    std::uint32_t sum = 0;  // 32 bits hold the sum of 32767 words without overflow
    std::size_t i = 0;
    for (; i + 1 < len; i += 2) sum += (std::uint32_t{data[i]} << 8) | data[i + 1];
    if (i < len) sum += std::uint32_t{data[i]} << 8;  // odd length: pad with a zero byte
    while (sum >> 16) sum = (sum & 0xFFFFu) + (sum >> 16);
    return static_cast<std::uint16_t>(~sum);  // ~ on uint32_t; the cast keeps the low 16 bits
}

// 6.3: copy the object representation, then mask the fields.
F32Parts decompose_f32(float x) {
    std::uint32_t bits;
    static_assert(sizeof bits == sizeof x);
    std::memcpy(&bits, &x, sizeof bits);
    return {static_cast<bool>(bits >> 31), (bits >> 23) & 0xFFu, bits & 0x7F'FFFFu};
}

// 6.9: rule out NaN and every value whose truncation does not fit before converting.
// 2^63 and -2^63 are exact doubles, so the bounds are exact.
std::int64_t f64_to_i64_sat(double x) {
    constexpr double kTwo63 = 9'223'372'036'854'775'808.0;
    if (x != x) return 0;
    if (x >= kTwo63) return std::numeric_limits<std::int64_t>::max();
    if (x < -kTwo63) return std::numeric_limits<std::int64_t>::min();
    return static_cast<std::int64_t>(x);  // now in range: [conv.fpint] truncation, defined
}

// 7.6: memcpy into a properly aligned local. GCC and Clang emit a single mov on x86-64.
std::uint32_t load_u32_unaligned(const void* p) {
    std::uint32_t v;
    std::memcpy(&v, p, sizeof v);
    return v;
}
