// One producer, one consumer, lock-free ring. Both variants are correct and
// both keep head and tail on separate lines. (Spoils follow-up 1 of problem 21.)
// perf: mem_load_l3_hit_retired.xsnp_hitm, machine_clears.memory_ordering
#include "../common/lab.hpp"

static constexpr uint64_t kCap = 1024;

// slow: push reads the consumer's index and pop reads the producer's index on
// EVERY call, so the index lines bounce between the cores all the time.
struct NaiveRing {
  alignas(lab::kCacheLine) std::atomic<uint64_t> head{0};  // consumer writes
  alignas(lab::kCacheLine) std::atomic<uint64_t> tail{0};  // producer writes
  alignas(lab::kCacheLine) uint64_t buf[kCap];

  bool push(uint64_t v) {
    const uint64_t t = tail.load(std::memory_order_relaxed);
    if (t - head.load(std::memory_order_acquire) == kCap) return false;
    buf[t & (kCap - 1)] = v;
    tail.store(t + 1, std::memory_order_release);
    return true;
  }
  bool pop(uint64_t& v) {
    const uint64_t h = head.load(std::memory_order_relaxed);
    if (h == tail.load(std::memory_order_acquire)) return false;
    v = buf[h & (kCap - 1)];
    head.store(h + 1, std::memory_order_release);
    return true;
  }
};

// fast: each side keeps a private copy of the other side's index and reloads
// it only when the ring LOOKS full (or empty). A stale copy is safe: it can
// only under-report the space or the items available.
struct CachedRing {
  alignas(lab::kCacheLine) std::atomic<uint64_t> head{0};
  uint64_t tail_cache = 0;  // consumer's private copy, on the consumer's line
  alignas(lab::kCacheLine) std::atomic<uint64_t> tail{0};
  uint64_t head_cache = 0;  // producer's private copy, on the producer's line
  alignas(lab::kCacheLine) uint64_t buf[kCap];

  bool push(uint64_t v) {
    const uint64_t t = tail.load(std::memory_order_relaxed);
    if (t - head_cache == kCap) {
      head_cache = head.load(std::memory_order_acquire);
      if (t - head_cache == kCap) return false;
    }
    buf[t & (kCap - 1)] = v;
    tail.store(t + 1, std::memory_order_release);
    return true;
  }
  bool pop(uint64_t& v) {
    const uint64_t h = head.load(std::memory_order_relaxed);
    if (h == tail_cache) {
      tail_cache = tail.load(std::memory_order_acquire);
      if (h == tail_cache) return false;
    }
    v = buf[h & (kCap - 1)];
    head.store(h + 1, std::memory_order_release);
    return true;
  }
};

template <class Ring>
NOINLINE uint64_t transfer(uint64_t ops) {
  static Ring ring;  // drained at the end of every call, so it can be reused
  uint64_t sum = 0;
  lab::parallel(2, [&](unsigned t) {
    if (t == 0) {
      for (uint64_t i = 0; i < ops; ++i)
        while (!ring.push(i)) {
        }
    } else {
      uint64_t v = 0, s = 0;
      for (uint64_t i = 0; i < ops; ++i) {
        while (!ring.pop(v)) {
        }
        s += v;
      }
      sum = s;
    }
  });
  return sum;
}

int main(int argc, char** argv) {
  return lab::run(argc, argv, "item", 1, {{"slow", transfer<NaiveRing>}, {"fast", transfer<CachedRing>}});
}
