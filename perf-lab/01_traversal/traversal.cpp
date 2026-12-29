// 01 Sequential vs. random array traversal (caches and TLB).
//
//   traversal MODE SIZE [--thp] [--seconds S] [--reps N]
//
// MODE
//   seq   every 8 B element in address order (8 loads per 64 B line)
//   line  one load per 64 B line, lines in address order
//   page  one load per 4 KiB page, pages in address order, the line within
//         the page rotates so the loads spread over all cache sets
//   rand  one load per step at a random element (xorshift64), independent
//         loads, so the core can overlap many misses
// SIZE is the array size in bytes, rounded down to a power of two (16K, 4M...).
//
// compare: rand 256M | rand 256M --thp
// perf: dtlb_load_misses.walk_completed, dtlb_load_misses.walk_active

#include "../common/bench.hpp"

using namespace bench;

static const char* kUsage =
    "usage: traversal seq|line|page|rand SIZE [--thp] [--seconds S] [--reps N]\n";

__attribute__((noinline)) static uint64_t sum_seq(const uint64_t* a, uint64_t n) {
  uint64_t s = 0;
  for (uint64_t i = 0; i < n; ++i) s += a[i];
  return s;
}

__attribute__((noinline)) static uint64_t sum_line(const uint64_t* a, uint64_t n) {
  uint64_t s = 0;
  for (uint64_t i = 0; i < n; i += 8) s += a[i];  // 8 x 8 B = 64 B
  return s;
}

__attribute__((noinline)) static uint64_t sum_page(const uint64_t* a, uint64_t n) {
  uint64_t s = 0;
  const uint64_t pages = n / 512;  // 512 x 8 B = 4 KiB
  for (uint64_t p = 0; p < pages; ++p) s += a[p * 512 + (p % 64) * 8];
  return s;
}

__attribute__((noinline)) static uint64_t sum_rand(const uint64_t* a, uint64_t n,
                                                   uint64_t seed) {
  uint64_t s = 0, x = seed | 1;
  const uint64_t mask = n - 1;
  for (uint64_t i = 0; i < n; ++i) s += a[xorshift64(x) & mask];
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
  uint64_t bytes = floor_pow2(parse_size(pos[1]));
  if (bytes < 4096) die("SIZE must be at least 4K");
  uint64_t n = bytes / 8;

  auto* a = static_cast<uint64_t*>(alloc_buffer(bytes, o.thp));
  for (uint64_t i = 0; i < n; ++i) a[i] = splitmix64(i);

  Result r;
  uint64_t ops;
  if (mode == "seq") {
    ops = n;
    r = run(o, [&](uint64_t) { return sum_seq(a, n); });
  } else if (mode == "line") {
    ops = n / 8;
    r = run(o, [&](uint64_t) { return sum_line(a, n); });
  } else if (mode == "page") {
    ops = n / 512;
    r = run(o, [&](uint64_t) { return sum_page(a, n); });
  } else if (mode == "rand") {
    ops = n;
    r = run(o, [&](uint64_t rep) { return sum_rand(a, n, splitmix64(rep)); });
  } else {
    std::fputs(kUsage, stderr);
    return 2;
  }
  std::string cfg = std::string(mode) + " " + fmt_size(bytes) + (o.thp ? " thp" : "");
  int rc = report("traversal", cfg, ops, r, "load");
  std::free(a);
  return rc;
}
