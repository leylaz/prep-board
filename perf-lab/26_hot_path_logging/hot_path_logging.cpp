// Log every fill from the trading thread.
// perf: branches, mem_load_l3_hit_retired.xsnp_hitm
#include "../common/lab.hpp"

struct Fill {
  uint64_t ts, order_id;
  double price;
  uint32_t qty, symbol;
};
static_assert(sizeof(Fill) == 32);
static Fill fill(uint64_t i) { return {i * 1000, i, 100.25 + double(i & 63), uint32_t(i & 1023), 7}; }

// slow: format text on the hot path. Turning a double into decimal digits is
// several hundred instructions, and every so often stdio's buffer is full and
// the trading thread itself makes the write() call.
NOINLINE uint64_t printf_inline(uint64_t ops) {
  static FILE* f = std::fopen("/dev/null", "w");
  uint64_t sum = 0;
  for (uint64_t i = 0; i < ops; ++i) {
    const Fill x = fill(i);
    std::fprintf(f, "%llu FILL order=%llu px=%.2f qty=%u sym=%u\n", (unsigned long long)x.ts,
                 (unsigned long long)x.order_id, x.price, x.qty, x.symbol);
    sum += x.qty;
  }
  return sum;
}

// fast: copy the 32 raw bytes into a ring. A background thread on another core
// writes them out in blocks, and an offline tool turns them into text later.
NOINLINE uint64_t deferred_binary(uint64_t ops) {
  static constexpr uint64_t kCap = 1 << 14;
  alignas(64) static Fill ring[kCap];
  alignas(64) std::atomic<uint64_t> head{0};
  alignas(64) std::atomic<uint64_t> tail{0};
  uint64_t sum = 0;
  lab::parallel(2, [&](unsigned t) {
    if (t == 0) {  // trading thread
      uint64_t head_cache = 0, s = 0;
      for (uint64_t i = 0; i < ops; ++i) {
        while (i - head_cache == kCap) head_cache = head.load(std::memory_order_acquire);
        ring[i & (kCap - 1)] = fill(i);
        tail.store(i + 1, std::memory_order_release);
        s += uint32_t(i & 1023);
      }
      sum = s;
    } else {  // logging thread
      const int fd = open("/dev/null", O_WRONLY);
      for (uint64_t h = 0; h < ops;) {
        const uint64_t end = std::min(tail.load(std::memory_order_acquire), (h / kCap + 1) * kCap);
        if (end - h < 256 && end != ops && end % kCap != 0) continue;  // wait for a block
        if (end == h) continue;
        if (write(fd, &ring[h & (kCap - 1)], (end - h) * sizeof(Fill)) < 0) std::exit(2);
        h = end;
        head.store(h, std::memory_order_release);
      }
      close(fd);
    }
  });
  return sum;
}

int main(int argc, char** argv) {
  return lab::run(argc, argv, "fill", 1, {{"slow", printf_inline}, {"fast", deferred_binary}});
}
