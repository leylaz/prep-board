// A publisher writes a quote, then publishes its sequence number.
// perf: mem_inst_retired.lock_loads
#include "../common/lab.hpp"

struct Quote {
  uint64_t bid, ask;
};
alignas(lab::kCacheLine) static Quote g_ring[256];
alignas(lab::kCacheLine) static std::atomic<uint64_t> g_seq;

// slow: the default order is seq_cst, which on x86 compiles to xchg (an
// implicit lock): the store buffer must drain before the next load executes.
// fast: release is a plain mov. x86 already keeps stores in order (TSO), and
// release is all a publish needs.
template <std::memory_order Order>
NOINLINE uint64_t publish(uint64_t ops) {
  std::memset(g_ring, 0, sizeof g_ring);
  uint64_t px = 0;
  for (uint64_t i = 0; i < ops; ++i) {
    px += g_ring[(i + 128) & 255].bid & 1;  // a little other work with loads
    g_ring[i & 255] = {i, i + 1};
    g_seq.store(i, Order);
  }
  return px + g_seq.load();
}

int main(int argc, char** argv) {
  return lab::run(argc, argv, "publish", 256,
                  {{"slow", publish<std::memory_order_seq_cst>},
                   {"fast", publish<std::memory_order_release>}});
}
