// Four threads format an order and add it to a shared total under a mutex.
// perf: mem_inst_retired.lock_loads
#include <mutex>

#include "../common/lab.hpp"

struct Journal {
  std::mutex m;
  uint64_t bytes = 0;
  uint64_t orders = 0;
};

static int format_order(char (&buf)[128], uint64_t id) {
  return std::snprintf(buf, sizeof buf, "order=%llu px=%llu.%02llu qty=%llu",
                       (unsigned long long)id, (unsigned long long)(100 + id % 50),
                       (unsigned long long)(id % 100), (unsigned long long)(100 * (1 + id % 9)));
}

// slow: the formatting happens inside the critical section, so only one of the
// four threads formats at a time and the rest go to sleep in futex_wait.
NOINLINE uint64_t work_inside(uint64_t ops) {
  Journal j;
  lab::parallel(lab::kThreads, [&](unsigned) {
    for (uint64_t i = 0; i < ops / lab::kThreads; ++i) {
      std::lock_guard g(j.m);
      char buf[128];
      j.bytes += uint64_t(format_order(buf, i));
      lab::keep(buf);
      ++j.orders;
    }
  });
  return j.bytes + j.orders;
}

// fast: do the private work first and hold the lock only for the shared update.
NOINLINE uint64_t work_outside(uint64_t ops) {
  Journal j;
  lab::parallel(lab::kThreads, [&](unsigned) {
    for (uint64_t i = 0; i < ops / lab::kThreads; ++i) {
      char buf[128];
      const uint64_t len = uint64_t(format_order(buf, i));
      lab::keep(buf);
      std::lock_guard g(j.m);
      j.bytes += len;
      ++j.orders;
    }
  });
  return j.bytes + j.orders;
}

// best: hand over a batch. 64 orders per lock acquisition instead of 1.
NOINLINE uint64_t batched(uint64_t ops) {
  Journal j;
  lab::parallel(lab::kThreads, [&](unsigned) {
    uint64_t bytes = 0, orders = 0;
    auto flush = [&] {
      std::lock_guard g(j.m);
      j.bytes += bytes;
      j.orders += orders;
      bytes = orders = 0;
    };
    for (uint64_t i = 0; i < ops / lab::kThreads; ++i) {
      char buf[128];
      bytes += uint64_t(format_order(buf, i));
      lab::keep(buf);
      if (++orders == 64) flush();
    }
    flush();
  });
  return j.bytes + j.orders;
}

int main(int argc, char** argv) {
  return lab::run(argc, argv, "order", lab::kThreads,
                  {{"slow", work_inside}, {"fast", work_outside}, {"best", batched}});
}
