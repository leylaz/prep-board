// Four feed handlers, each bumping ITS OWN message counter. No data is shared.
// perf: mem_load_l3_hit_retired.xsnp_hitm, machine_clears.memory_ordering
#include "lab.hpp"

// slow: 8-byte counters side by side, so all four live in one 64-byte line.
// Every store needs the line in Modified state and takes it from another core.
struct Packed {
  std::atomic<uint64_t> msgs{0};
};

// fast: one line per writer.
struct alignas(lab::kCacheLine) Padded {
  std::atomic<uint64_t> msgs{0};
};
static_assert(sizeof(Padded) == lab::kCacheLine);

template <class Counter>
NOINLINE uint64_t count(uint64_t ops) {
  alignas(lab::kCacheLine) Counter c[lab::kThreads];
  lab::parallel(lab::kThreads, [&](unsigned t) {
    // Single writer, so a relaxed load + store is enough: no lock prefix.
    for (uint64_t i = 0; i < ops / lab::kThreads; ++i)
      c[t].msgs.store(c[t].msgs.load(std::memory_order_relaxed) + 1, std::memory_order_relaxed);
  });
  uint64_t sum = 0;
  for (auto& x : c) sum += x.msgs.load();
  return sum;
}

int main(int argc, char** argv) {
  return lab::run(argc, argv, "increment", lab::kThreads,
                  {{"slow", count<Packed>}, {"fast", count<Padded>}});
}
