// Map a hash to a slot of a table whose size is a run-time value.
// perf: arith.divider_active
#include "../common/lab.hpp"

static constexpr uint64_t kSlots = 4096;
uint32_t g_table[kSlots];  // not static: GCC would see it is always 0 and drop the lookup

template <class Slot>
static uint64_t probe(uint64_t ops, Slot slot) {
  uint64_t cap = kSlots;
  lab::opaque(cap);  // the compiler may not know it is a power of two
  uint64_t h = 1, sum = 0;
  for (uint64_t i = 0; i < ops; ++i) {
    h = h * 0x9E3779B97F4A7C15ull + 1;
    sum += g_table[slot(h, cap)] + (h >> 60);
  }
  return sum;
}

// slow: % with a run-time divisor is a 64-bit div, the slowest integer
// instruction there is, and the divider is not pipelined.
NOINLINE uint64_t modulo(uint64_t ops) {
  return probe(ops, [](uint64_t h, uint64_t cap) { return h % cap; });
}

// fast: insist on a power-of-two capacity and mask. One cycle.
NOINLINE uint64_t mask(uint64_t ops) {
  return probe(ops, [](uint64_t h, uint64_t cap) { return h & (cap - 1); });
}

int main(int argc, char** argv) {
  return lab::run(argc, argv, "lookup", 1, {{"slow", modulo}, {"fast", mask}});
}
