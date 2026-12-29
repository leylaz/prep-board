// Build a 64-bit key from two 32-bit halves and use it right away.
// perf: ld_blocks.store_forward
#include "../common/lab.hpp"

// slow: write two 4-byte halves to memory, then load all 8 bytes. The load
// needs data from two stores that are still in the store buffer. The core can
// forward from ONE store that covers the whole load, so the load is blocked
// until both stores have committed to L1D.
NOINLINE uint64_t two_stores_one_load(uint64_t ops) {
  union Key {
    uint32_t half[2];
    uint64_t whole;
  } k;
  uint64_t x = 1;
  for (uint64_t i = 0; i < ops; ++i) {
    k.half[0] = uint32_t(x);
    k.half[1] = uint32_t(i);
    // Stands for a function boundary: the halves really are stored to memory.
    asm volatile("" : "+m"(k));
    x = k.whole * 0x9E3779B97F4A7C15ull >> 7;
  }
  return x;
}

// fast: put the key together in a register. Nothing goes through memory.
NOINLINE uint64_t shift_and_or(uint64_t ops) {
  uint64_t x = 1;
  for (uint64_t i = 0; i < ops; ++i) {
    uint64_t whole = uint64_t(uint32_t(x)) | uint64_t(uint32_t(i)) << 32;
    lab::opaque(whole);
    x = whole * 0x9E3779B97F4A7C15ull >> 7;
  }
  return x;
}

int main(int argc, char** argv) {
  return lab::run(argc, argv, "key", 1, {{"slow", two_stores_one_load}, {"fast", shift_and_or}});
}
