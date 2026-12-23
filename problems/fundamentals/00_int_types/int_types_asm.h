#pragma once

#include <cstdint>

// Part 9: write these in int_types_asm.S (x86-64, GAS, .intel_syntax noprefix).
// All use the System V AMD64 ABI except asm_win_sum5, which uses the Microsoft x64 ABI.
// Each comment names its question in README.md.

extern "C" {

std::int64_t asm_widen_i8(std::int8_t x);    // 9.2
std::uint64_t asm_widen_u8(std::uint8_t x);  // 9.2
std::uint64_t asm_widen_u32(std::uint32_t x);  // 9.2

bool asm_less_i32(std::int32_t a, std::int32_t b);    // 9.3
bool asm_less_u32(std::uint32_t a, std::uint32_t b);  // 9.3

// 9.4: *out = a + b (wrapped), return true on overflow.
bool asm_checked_add_i32(std::int32_t a, std::int32_t b, std::int32_t* out);
bool asm_checked_add_u64(std::uint64_t a, std::uint64_t b, std::uint64_t* out);

// 9.5: x >> n arithmetic, and rotate left. n is taken modulo 64.
std::int64_t asm_sar_i64(std::int64_t x, unsigned n);
std::uint64_t asm_rotl_u64(std::uint64_t x, unsigned n);

// 9.6: quotient (truncated toward zero) returned, remainder stored to *rem. b != 0.
std::int64_t asm_divmod_i64(std::int64_t a, std::int64_t b, std::int64_t* rem);
std::uint64_t asm_divmod_u64(std::uint64_t a, std::uint64_t b, std::uint64_t* rem);

// 9.7: high 64 bits of the 128-bit product.
std::uint64_t asm_mulhi_u64(std::uint64_t a, std::uint64_t b);

// 9.8: branchless.
std::int32_t asm_sat_add_i32(std::int32_t a, std::int32_t b);
std::uint64_t asm_abs_u64(std::int64_t x);  // |x| as unsigned, correct for INT64_MIN

// 9.9
std::int64_t asm_f64_to_i64_trunc(double x);  // cvttsd2si semantics, including out of range
double asm_i64_to_f64(std::int64_t x);
bool asm_f64_unordered(double a, double b);   // true if either is NaN
bool asm_f64_equal(double a, double b);       // IEEE ==: false if either is NaN, -0.0 == 0.0

// 9.10: Microsoft x64 calling convention.
__attribute__((ms_abi)) std::int64_t asm_win_sum5(std::int64_t a, std::int64_t b, std::int64_t c,
                                                  std::int64_t d, std::int64_t e);

}  // extern "C"
