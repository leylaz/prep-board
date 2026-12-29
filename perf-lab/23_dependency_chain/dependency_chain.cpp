// Sum of price x size over 2048 trades that fit in L1D (a VWAP numerator).
// perf: uops_issued.any
#include "../common/lab.hpp"

static constexpr uint64_t kN = 2048;
// Whole numbers, so every partial sum is exact and both variants agree. With
// arbitrary doubles the results differ in the last bits: FP addition is not
// associative, which is why the compiler may not do this rewrite on its own.
static double g_px[kN], g_sz[kN];
static const bool g_init = [] {
  for (uint64_t i = 0; i < kN; ++i) g_px[i] = double(100 + i % 50), g_sz[i] = double(1 + i % 9);
  return true;
}();

// slow: each add waits for the previous one. The loop runs at the LATENCY of
// an FP add (4 cycles) although the core can start two per cycle.
NOINLINE uint64_t one_chain(uint64_t ops) {
  double total = 0;
  for (uint64_t done = 0; done < ops; done += kN) {
    double s = 0;
    for (uint64_t i = 0; i < kN; ++i) s += g_px[i] * g_sz[i];
    lab::keep(s);
    total += s;
  }
  return uint64_t(total);
}

// fast: eight independent chains, so the adds overlap and the loop runs at the
// THROUGHPUT of the FP units. (latency 4 x 2 per cycle = 8 chains)
NOINLINE uint64_t eight_chains(uint64_t ops) {
  double total = 0;
  for (uint64_t done = 0; done < ops; done += kN) {
    double s[8] = {};
    for (uint64_t i = 0; i < kN; i += 8)
      for (uint64_t k = 0; k < 8; ++k) s[k] += g_px[i + k] * g_sz[i + k];
    const double r = ((s[0] + s[1]) + (s[2] + s[3])) + ((s[4] + s[5]) + (s[6] + s[7]));
    lab::keep(r);
    total += r;
  }
  return uint64_t(total);
}

int main(int argc, char** argv) {
  if (!g_init) return 1;
  return lab::run(argc, argv, "trade", kN, {{"slow", one_chain}, {"fast", eight_chains}});
}
