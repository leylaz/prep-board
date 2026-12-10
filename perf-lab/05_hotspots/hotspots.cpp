// 05 A pipeline of functions with very different costs, for perf record,
// perf report, perf annotate and flame graphs.
//
//   hotspots SIZE [--seconds S] [--reps N]
//
// SIZE is the number of 16 B records. Each repetition runs:
//
//   run_pipeline
//   |- generate_records   xorshift fill                       cheap
//   |- checksum_fnv       byte-wise FNV-1a over each key      a serial imul chain
//   |- sort_keys          copy keys, std::sort                n log n, mispredicts
//   |- score_records      -> modmix(rounds = 2)               32-bit div chain
//   '- validate_records   -> modmix(rounds = 1)               32-bit div chain
//
// modmix is reached from two callers, so a flat profile and a call-graph
// profile disagree on where its time "belongs".

#include "../common/bench.hpp"

#include <algorithm>
#include <vector>

using namespace bench;

static const char* kUsage = "usage: hotspots SIZE [--seconds S] [--reps N]\n";

struct Record {
  uint64_t key;
  uint64_t payload;
};

__attribute__((noinline)) static void generate_records(Record* r, uint64_t n,
                                                       uint64_t seed) {
  uint64_t x = seed | 1;
  for (uint64_t i = 0; i < n; ++i) {
    r[i].key = xorshift64(x);
    r[i].payload = i;
  }
}

// FNV-1a, one byte at a time: each step is xor then imul (3-cycle latency),
// and each step depends on the previous one.
__attribute__((noinline)) static uint64_t checksum_fnv(const Record* r, uint64_t n) {
  uint64_t h = 0xcbf29ce484222325ull;
  for (uint64_t i = 0; i < n; ++i) {
    uint64_t k = r[i].key;
    for (int b = 0; b < 8; ++b) {
      h ^= (k >> (8 * b)) & 0xff;
      h *= 0x100000001b3ull;
    }
  }
  return h;
}

__attribute__((noinline)) static uint64_t sort_keys(const Record* r, uint64_t* keys,
                                                    uint64_t n) {
  for (uint64_t i = 0; i < n; ++i) keys[i] = r[i].key;
  std::sort(keys, keys + n);
  return keys[n / 2];
}

// A chain of 32-bit divisions (div r32: about 26 cycles latency on Skylake).
// The divisor is a runtime value so the compiler cannot replace the
// division with a multiply.
__attribute__((noinline)) static uint64_t modmix(const Record* r, uint64_t n,
                                                 uint32_t divisor, int rounds) {
  uint32_t x = 1;
  for (uint64_t i = 0; i < n; ++i) {
    for (int k = 0; k < rounds; ++k) x = (x * 31u + uint32_t(r[i].key >> (8 * k))) % divisor;
  }
  return x;
}

__attribute__((noinline)) static uint64_t score_records(const Record* r, uint64_t n,
                                                        uint32_t divisor) {
  return modmix(r, n, divisor, 2);
}

__attribute__((noinline)) static uint64_t validate_records(const Record* r, uint64_t n,
                                                           uint32_t divisor) {
  return modmix(r, n, divisor, 1);
}

__attribute__((noinline)) static uint64_t run_pipeline(Record* recs, uint64_t* keys,
                                                       uint64_t n, uint64_t seed,
                                                       uint32_t divisor) {
  generate_records(recs, n, seed);
  uint64_t h = checksum_fnv(recs, n);
  h += sort_keys(recs, keys, n);
  h += score_records(recs, n, divisor);
  h += validate_records(recs, n, divisor);
  return h;
}

int main(int argc, char** argv) {
  Options o;
  const char* pos[1];
  if (parse_args(argc, argv, o, pos, 1, kUsage) != 1) {
    std::fputs(kUsage, stderr);
    return 2;
  }
  uint64_t n = parse_size(pos[0]);
  if (n < 2) die("SIZE must be at least 2");

  std::vector<Record> recs(n);
  std::vector<uint64_t> keys(n);
  uint32_t divisor = 1000003;  // escape() hides the value from the optimizer
  escape(divisor);

  Result r = run(o, [&](uint64_t rep) {
    return run_pipeline(recs.data(), keys.data(), n, splitmix64(rep), divisor);
  });
  return report("hotspots", std::to_string(n) + " records", n, r, "record");
}
