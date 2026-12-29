// Exponential moving averages of symbols that have gone quiet (input is 0).
// perf: fp_assist.any
#include <xmmintrin.h>

#include "../common/lab.hpp"

static constexpr int kEmas = 16;

static uint64_t decay(uint64_t ops) {
  double ema[kEmas];
  for (double& e : ema) e = 1e-300;  // hours after the last trade
  double keep_frac = 0.9, input = 0.0;
  asm volatile("" : "+x"(keep_frac), "+x"(input));
  for (uint64_t i = 0; i < ops; i += kEmas)
    for (double& e : ema) e = e * keep_frac + input;
  double s = 0;
  for (double e : ema) s += e;
  return ops + uint64_t(s);
}

// slow: the average decays toward 0 but never gets there. It gets stuck at a
// denormal (below 2.2e-308), and each multiply that touches one needs a
// microcode assist of well over 100 cycles.
NOINLINE uint64_t gradual_underflow(uint64_t ops) { return decay(ops); }

// fast: flush-to-zero and denormals-are-zero, set once per THREAD at startup.
NOINLINE uint64_t flush_to_zero(uint64_t ops) {
  const unsigned old = _mm_getcsr();
  _mm_setcsr(old | 0x8040);  // FTZ (bit 15) | DAZ (bit 6)
  const uint64_t r = decay(ops);
  _mm_setcsr(old);
  return r;
}

int main(int argc, char** argv) {
  return lab::run(argc, argv, "update", uint64_t(kEmas) * 8192,
                  {{"slow", gradual_underflow}, {"fast", flush_to_zero}});
}
