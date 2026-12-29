// 04 Row-major vs. column-major traversal of a row-major matrix.
//
//   matrix MODE N [--thp] [--seconds S] [--reps N]
//
//   row  for i, for j: sum += m[i][j]   (unit stride, 8 B)
//   col  for j, for i: sum += m[i][j]   (stride N x 8 B)
// N is the matrix dimension (N x N int64 elements, 8 x N x N bytes).
// The elements are integers on purpose: a double sum is one serial addsd
// chain (4 cycles per add on Skylake), which would hide the memory effect.
//
// compare: col 2048 | row 2048
// perf: l1d.replacement, dtlb_load_misses.walk_completed

#include "../common/bench.hpp"

using namespace bench;

static const char* kUsage = "usage: matrix row|col N [--thp] [--seconds S] [--reps N]\n";

__attribute__((noinline)) static uint64_t sum_row(const uint64_t* m, uint64_t n) {
  uint64_t s = 0;
  for (uint64_t i = 0; i < n; ++i)
    for (uint64_t j = 0; j < n; ++j) s += m[i * n + j];
  return s;
}

__attribute__((noinline)) static uint64_t sum_col(const uint64_t* m, uint64_t n) {
  uint64_t s = 0;
  for (uint64_t j = 0; j < n; ++j)
    for (uint64_t i = 0; i < n; ++i) s += m[i * n + j];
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
  if (n < 2) die("N must be at least 2");
  uint64_t bytes = n * n * 8;

  auto* m = static_cast<uint64_t*>(alloc_buffer(bytes, o.thp));
  for (uint64_t i = 0; i < n * n; ++i) m[i] = splitmix64(i);

  Result r;
  if (mode == "row") {
    r = run(o, [&](uint64_t) { return sum_row(m, n); });
  } else if (mode == "col") {
    r = run(o, [&](uint64_t) { return sum_col(m, n); });
  } else {
    std::fputs(kUsage, stderr);
    return 2;
  }
  std::string cfg = std::string(mode) + " N=" + std::to_string(n) + " (" +
                    fmt_size(bytes) + ")" + (o.thp ? " thp" : "");
  int rc = report("matrix", cfg, n * n, r, "element");
  std::free(m);
  return rc;
}
