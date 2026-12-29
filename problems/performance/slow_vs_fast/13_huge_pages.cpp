// Random reads over 256 MiB, with 4 KiB pages and with 2 MiB pages.
// perf: dtlb_load_misses.walk_completed, dtlb_load_misses.walk_active
#include <sys/mman.h>

#include "lab.hpp"

static constexpr uint64_t kBytes = 256ull << 20;
static constexpr uint64_t kWords = kBytes / sizeof(uint64_t);

static uint64_t* table(int advice) {
  auto* p = static_cast<uint64_t*>(std::aligned_alloc(2 << 20, kBytes));
  madvise(p, kBytes, advice);
  for (uint64_t i = 0; i < kWords; ++i) p[i] = i * 5;
  return p;
}

// Each index depends on the previous value: a chain of dependent lookups.
// Mixing in i keeps the chain from falling into a short cycle that fits in L2.
static uint64_t walk(const uint64_t* p, uint64_t ops) {
  uint64_t x = 1;
  for (uint64_t i = 0; i < ops; ++i) x = p[((x + i) * 0x9E3779B97F4A7C15ull) >> 39] + 1;
  return x;
}
static_assert(kWords == 1ull << (64 - 39));

// slow: 65,536 pages of 4 KiB. The second-level TLB holds 1536 entries (6 MiB
// of reach), so nearly every read also needs a page walk.
NOINLINE uint64_t small_pages(uint64_t ops) {
  static const uint64_t* p = table(MADV_NOHUGEPAGE);
  return walk(p, ops);
}

// fast: 128 pages of 2 MiB. They all fit in the TLB on bare metal.
NOINLINE uint64_t huge_pages(uint64_t ops) {
  static const uint64_t* p = table(MADV_HUGEPAGE);
  return walk(p, ops);
}

int main(int argc, char** argv) {
  return lab::run(argc, argv, "read", 1, {{"slow", small_pages}, {"fast", huge_pages}});
}
