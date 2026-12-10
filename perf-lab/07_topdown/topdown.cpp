// 07 A compute-bound kernel and a memory-bound kernel, for top-down (TMA)
// Level 1 breakdowns.
//
//   topdown MODE SIZE [--thp] [--seconds S] [--reps N]
//
//   compute  8 independent integer chains over an array that fits in L1D:
//            about 10 single-cycle ALU uops per element, no long latencies
//   memory   STREAM triad a[i] = b[i] + 3.0 * c[i] over three arrays:
//            bandwidth-bound once the arrays are far bigger than the LLC
// SIZE is the total bytes of array data (compute: one array, memory: three).

#include "../common/bench.hpp"

using namespace bench;

static const char* kUsage =
    "usage: topdown compute|memory SIZE [--thp] [--seconds S] [--reps N]\n";

// The empty asm with "+r" operands forces the accumulators to live in
// registers each iteration, which stops GCC from vectorizing the loop
// (vectorizing would turn this into a different, much shorter loop).
// It adds no instructions.
__attribute__((noinline)) static uint64_t compute_kernel(const uint64_t* a, uint64_t n) {
  uint64_t s0 = 1, s1 = 2, s2 = 3, s3 = 4, s4 = 5, s5 = 6, s6 = 7, s7 = 8;
  for (uint64_t i = 0; i < n; ++i) {
    uint64_t v = a[i];
    s0 += v;
    s1 ^= v;
    s2 += v >> 3;
    s3 ^= v << 7;
    s4 -= v;
    s5 += v ^ 0x5555;
    s6 |= v;
    s7 += v & 0xff;
    asm volatile("" : "+r"(s0), "+r"(s1), "+r"(s2), "+r"(s3), "+r"(s4), "+r"(s5),
                 "+r"(s6), "+r"(s7));
  }
  return s0 ^ s1 ^ s2 ^ s3 ^ s4 ^ s5 ^ s6 ^ s7;
}

__attribute__((noinline)) static uint64_t triad(double* a, const double* b,
                                                const double* c, uint64_t n) {
  for (uint64_t i = 0; i < n; ++i) a[i] = b[i] + 3.0 * c[i];
  uint64_t bits;
  std::memcpy(&bits, &a[n / 2], sizeof bits);
  return bits;
}

int main(int argc, char** argv) {
  Options o;
  const char* pos[2];
  if (parse_args(argc, argv, o, pos, 2, kUsage) != 2) {
    std::fputs(kUsage, stderr);
    return 2;
  }
  std::string_view mode(pos[0]);
  uint64_t bytes = parse_size(pos[1]);

  Result r;
  uint64_t ops;
  if (mode == "compute") {
    uint64_t n = bytes / 8;
    if (n == 0) die("SIZE must be at least 8");
    auto* a = static_cast<uint64_t*>(alloc_buffer(n * 8, o.thp));
    for (uint64_t i = 0; i < n; ++i) a[i] = splitmix64(i);
    ops = n;
    r = run(o, [&](uint64_t) { return compute_kernel(a, n); });
    std::free(a);
  } else if (mode == "memory") {
    uint64_t n = bytes / 3 / 8;
    if (n == 0) die("SIZE must be at least 24");
    auto* a = static_cast<double*>(alloc_buffer(n * 8, o.thp));
    auto* b = static_cast<double*>(alloc_buffer(n * 8, o.thp));
    auto* c = static_cast<double*>(alloc_buffer(n * 8, o.thp));
    for (uint64_t i = 0; i < n; ++i) {
      b[i] = double(i);
      c[i] = double(n - i);
    }
    ops = n;
    r = run(o, [&](uint64_t) { return triad(a, b, c, n); });
    std::free(a);
    std::free(b);
    std::free(c);
  } else {
    std::fputs(kUsage, stderr);
    return 2;
  }
  std::string cfg = std::string(mode) + " " + fmt_size(bytes) + (o.thp ? " thp" : "");
  return report("topdown", cfg, ops, r, "element");
}
