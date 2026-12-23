#pragma once

#include <cstdint>

// Bit-manipulation warm-ups. No compiler builtins (__builtin_*) and no <bit>.

// Number of set bits.
unsigned popcount64(std::uint64_t x);

// x with only its lowest set bit kept (0 if x == 0). Example: 0b1011000 -> 0b0001000.
std::uint64_t isolate_lowest_set_bit(std::uint64_t x);

// x with its lowest set bit cleared. Example: 0b1011000 -> 0b1010000.
std::uint64_t clear_lowest_set_bit(std::uint64_t x);

// True if x is a power of two (0 is not).
bool is_pow2(std::uint64_t x);

// Smallest power of two >= x. next_pow2(0) == 1.
// Precondition: x <= 2^63.
std::uint64_t next_pow2(std::uint64_t x);

// Bit i of the input becomes bit 31 - i of the output.
std::uint32_t reverse_bits(std::uint32_t x);

// Round addr up/down to a multiple of alignment. Precondition: is_pow2(alignment).
std::uint64_t align_up(std::uint64_t addr, std::uint64_t alignment);
std::uint64_t align_down(std::uint64_t addr, std::uint64_t alignment);
