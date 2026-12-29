// 03 A data-dependent branch on sorted vs. unsorted data.
//
//   branch MODE SIZE [--seconds S] [--reps N]
//
//   unsorted    bytes uniform in [0, 255], branch `if (v >= 128)` is a coin flip
//   sorted      the same bytes sorted: the branch flips once per pass
//   branchless  unsorted bytes, the condition turned into a mask (no branch)
// SIZE is the number of 1-byte elements.
//
// compare: unsorted 64K | branchless 64K
// perf: branches

#include "../common/bench.hpp"

#include <algorithm>
#include <vector>

using namespace bench;

static const char* kUsage =
    "usage: branch unsorted|sorted|branchless SIZE [--seconds S] [--reps N]\n";

// The empty asm volatile in the taken path has a side effect as far as GCC
// knows, so GCC cannot if-convert the branch into a cmov or vectorize the
// loop. Without it, -O2 often removes the branch you came to measure.
__attribute__((noinline)) static uint64_t sum_if(const uint8_t* d, uint64_t n) {
  uint64_t s = 0;
  for (uint64_t i = 0; i < n; ++i) {
    uint64_t v = d[i];
    if (v >= 128) {
      s += v;
      asm volatile("");
    }
  }
  return s;
}

__attribute__((noinline)) static uint64_t sum_mask(const uint8_t* d, uint64_t n) {
  uint64_t s = 0;
  for (uint64_t i = 0; i < n; ++i) {
    uint64_t v = d[i];
    s += v & (0 - uint64_t(v >= 128));  // all ones when v >= 128
  }
  return s;
}

int main(int argc, char** argv) {
  Options o;
  const char* pos[2];
  if (parse_args(argc, argv, o, pos, 2, kUsage) != 2) {
    std::fputs(kUsage, stderr);
    return 2;
  }
  std::string_view mode(pos[0]);
  uint64_t n = parse_size(pos[1]);
  if (n == 0) die("SIZE must be > 0");

  std::vector<uint8_t> d(n);
  uint64_t x = 0x9E3779B97F4A7C15ull;
  for (auto& v : d) v = uint8_t(xorshift64(x) >> 56);

  Result r;
  if (mode == "unsorted") {
    r = run(o, [&](uint64_t) { return sum_if(d.data(), n); });
  } else if (mode == "sorted") {
    std::sort(d.begin(), d.end());
    r = run(o, [&](uint64_t) { return sum_if(d.data(), n); });
  } else if (mode == "branchless") {
    r = run(o, [&](uint64_t) { return sum_mask(d.data(), n); });
  } else {
    std::fputs(kUsage, stderr);
    return 2;
  }
  return report("branch", std::string(mode) + " " + fmt_size(n), n, r, "element");
}
