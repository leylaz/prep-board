// Four threads bump one global counter (sequence numbers, message totals).
// perf: mem_inst_retired.lock_loads, mem_load_l3_hit_retired.xsnp_hitm
#include "../common/lab.hpp"

// slow: a compare-exchange loop. When another thread gets in between the load
// and the CAS, the CAS fails and the whole round trip for the line was wasted.
NOINLINE uint64_t cas_loop(uint64_t ops) {
  alignas(lab::kCacheLine) std::atomic<uint64_t> n{0};
  lab::parallel(lab::kThreads, [&](unsigned) {
    for (uint64_t i = 0; i < ops / lab::kThreads; ++i) {
      uint64_t cur = n.load(std::memory_order_relaxed);
      while (!n.compare_exchange_weak(cur, cur + 1, std::memory_order_relaxed)) {
      }
    }
  });
  return n.load();
}

// fast: lock xadd / lock add. It cannot fail: one line transfer, one increment.
NOINLINE uint64_t fetch_add(uint64_t ops) {
  alignas(lab::kCacheLine) std::atomic<uint64_t> n{0};
  lab::parallel(lab::kThreads, [&](unsigned) {
    for (uint64_t i = 0; i < ops / lab::kThreads; ++i) n.fetch_add(1, std::memory_order_relaxed);
  });
  return n.load();
}

// best: do not share. One padded counter per thread, summed by the reader.
// Works for statistics. Does not work when every caller needs a unique number.
NOINLINE uint64_t sharded(uint64_t ops) {
  struct alignas(lab::kCacheLine) Shard {
    std::atomic<uint64_t> n{0};
  } shard[lab::kThreads];
  lab::parallel(lab::kThreads, [&](unsigned t) {
    for (uint64_t i = 0; i < ops / lab::kThreads; ++i)
      shard[t].n.store(shard[t].n.load(std::memory_order_relaxed) + 1, std::memory_order_relaxed);
  });
  uint64_t sum = 0;
  for (auto& s : shard) sum += s.n.load();
  return sum;
}

int main(int argc, char** argv) {
  return lab::run(argc, argv, "increment", lab::kThreads,
                  {{"slow", cas_loop}, {"fast", fetch_add}, {"best", sharded}});
}
