// Append records to a 64 MiB arena, one write per 4 KiB page.
// perf: dtlb_store_misses.walk_completed
#include <sys/mman.h>

#include "../common/lab.hpp"

static constexpr uint64_t kPage = 4096;
static constexpr uint64_t kPages = 16384;

static char* map(int extra_flags) {
  void* p = mmap(nullptr, kPages * kPage, PROT_READ | PROT_WRITE,
                 MAP_PRIVATE | MAP_ANONYMOUS | extra_flags, -1, 0);
  if (p == MAP_FAILED) std::exit(2);
  madvise(p, kPages * kPage, MADV_NOHUGEPAGE);
  return static_cast<char*>(p);
}

static uint64_t touch(char* p, uint64_t seed) {
  for (uint64_t i = 0; i < kPages; ++i) p[i * kPage] = char(seed + i);
  lab::keep(*p);
  return uint64_t(uint8_t(p[(kPages - 1) * kPage]));
}

// slow: fresh memory. The first write to each page traps into the kernel, which
// finds a page, zeroes it and maps it. This is what a growing vector or a new
// buffer does to you in the middle of the trading day.
NOINLINE uint64_t first_touch(uint64_t ops) {
  uint64_t sum = 0;
  for (uint64_t i = 0; i < ops; i += kPages) {
    char* p = map(0);
    sum += touch(p, i / kPages);
    munmap(p, kPages * kPage);
  }
  return sum;
}

// fast: the arena is mapped AND populated at startup, then reused. Production
// code adds mlockall(MCL_CURRENT | MCL_FUTURE) so it can never be paged out.
NOINLINE uint64_t prefaulted(uint64_t ops) {
  static char* p = map(MAP_POPULATE);
  uint64_t sum = 0;
  for (uint64_t i = 0; i < ops; i += kPages) sum += touch(p, i / kPages);
  return sum;
}

int main(int argc, char** argv) {
  return lab::run(argc, argv, "page", kPages, {{"slow", first_touch}, {"fast", prefaulted}});
}
