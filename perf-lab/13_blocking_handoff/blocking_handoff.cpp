// A market-data thread wakes a strategy thread and waits for its answer.
// One op is a round trip: two handoffs.
// perf: mem_load_l3_hit_retired.xsnp_hitm
#include <condition_variable>
#include <mutex>

#include "../common/lab.hpp"

// slow: the waiting thread sleeps in the kernel. Every handoff pays for a futex
// wake, the scheduler, and a core that may have gone into an idle state.
NOINLINE uint64_t condvar(uint64_t ops) {
  std::mutex m;
  std::condition_variable cv;
  uint64_t turn = 0;  // even: thread 0 may move, odd: thread 1
  lab::parallel(2, [&](unsigned t) {
    for (uint64_t i = 0; i < ops; ++i) {
      std::unique_lock l(m);
      cv.wait(l, [&] { return (turn & 1) == t; });
      ++turn;
      l.unlock();
      cv.notify_one();
    }
  });
  return turn;
}

// fast: both threads own a core and poll. The handoff is one cache line moving
// between two L1Ds. The price is a core at 100% even when nothing happens.
NOINLINE uint64_t busy_poll(uint64_t ops) {
  alignas(lab::kCacheLine) std::atomic<uint64_t> turn{0};
  lab::parallel(2, [&](unsigned t) {
    for (uint64_t i = 0; i < ops; ++i) {
      while (turn.load(std::memory_order_acquire) != 2 * i + t) {
      }
      turn.store(2 * i + t + 1, std::memory_order_release);
    }
  });
  return turn.load();
}

int main(int argc, char** argv) {
  return lab::run(argc, argv, "round trip", 1, {{"slow", condvar}, {"fast", busy_poll}});
}
