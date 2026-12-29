// Harness for the slow vs. fast examples.
//
// Every example is one binary with two or more variants that do the SAME work
// and return the SAME checksum. A variant is a function that performs `ops`
// operations and returns a value that depends on all of them, so the compiler
// cannot delete the work.
//
//   bin/01_false_sharing slow            run one variant for about 1 second
//   bin/01_false_sharing slow --ops N    run exactly N operations
//   bin/01_false_sharing check           run all variants, compare checksums
//
// Static setup (building tables, page faults) happens in an untimed
// calibration run. Under ../../../perf-lab/roi.sh or ./compare.py, perf counts
// only the timed run (same PERF_CTL_FIFO protocol as perf-lab).
#pragma once

#include <fcntl.h>
#include <pthread.h>
#include <sched.h>
#include <sys/resource.h>
#include <unistd.h>

#include <algorithm>
#include <atomic>
#include <cerrno>
#include <chrono>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string_view>
#include <thread>
#include <vector>

#define NOINLINE __attribute__((noinline))

namespace lab {

// Size of a coherence unit on x86. std::hardware_destructive_interference_size
// is the portable spelling, but GCC warns when it leaks into an ABI.
inline constexpr std::size_t kCacheLine = 64;

// Forces the compiler to materialize v. Emits no instructions.
template <class T>
inline __attribute__((always_inline)) void keep(const T& v) {
  asm volatile("" : : "r,m"(v) : "memory");
}

// Makes the compiler forget what it knows about v (no constant folding).
template <class T>
inline __attribute__((always_inline)) void opaque(T& v) {
  asm volatile("" : "+r"(v) : : "memory");
}

// xorshift64: cheap, deterministic, good enough for picking indices.
struct Rng {
  uint64_t s;
  explicit Rng(uint64_t seed) : s(seed * 0x9E3779B97F4A7C15ull | 1) {}
  uint64_t operator()() {
    s ^= s << 13;
    s ^= s >> 7;
    s ^= s << 17;
    return s;
  }
};

// ---- threads ---------------------------------------------------------------

// Thread i goes to CPU 0, 2, 4, ... first (one per core when siblings are
// numbered 0/1, 2/3, ...), then to the odd CPUs.
inline void pin(unsigned i) {
  const unsigned n = std::max(1u, std::thread::hardware_concurrency());
  const unsigned half = (n + 1) / 2;
  const unsigned k = i % n;
  cpu_set_t set;
  CPU_ZERO(&set);
  CPU_SET(k < half ? 2 * k : 2 * (k - half) + 1, &set);
  pthread_setaffinity_np(pthread_self(), sizeof set, &set);  // best effort
}

inline constexpr unsigned kThreads = 4;

// Runs body(thread_index) on n pinned threads that start together.
template <class F>
void parallel(unsigned n, F body) {
  std::atomic<unsigned> ready{0};
  std::vector<std::thread> ts;
  for (unsigned i = 0; i < n; ++i)
    ts.emplace_back([&, i] {
      pin(i);
      ready.fetch_add(1);
      while (ready.load() != n) {
      }
      body(i);
    });
  for (auto& t : ts) t.join();
}

// ---- perf region of interest -------------------------------------------------

class Roi {
 public:
  Roi() {
    const char* c = std::getenv("PERF_CTL_FIFO");
    const char* a = std::getenv("PERF_ACK_FIFO");
    if (!c || !a) return;
    ctl_ = open(c, O_WRONLY | O_CLOEXEC);
    ack_ = open(a, O_RDONLY | O_CLOEXEC);
    if (ctl_ < 0 || ack_ < 0) {
      std::fprintf(stderr, "cannot open the perf control FIFOs\n");
      std::exit(2);
    }
  }
  void send(const char* cmd) {
    if (ctl_ < 0) return;
    char buf[8];
    if (write(ctl_, cmd, std::strlen(cmd)) < 0) std::exit(2);
    while (read(ack_, buf, sizeof buf) < 0 && errno == EINTR) {
    }
  }

 private:
  int ctl_ = -1, ack_ = -1;
};

// ---- driver ------------------------------------------------------------------

struct Variant {
  const char* name;
  uint64_t (*fn)(uint64_t ops);
};

inline double secs(timeval t) { return double(t.tv_sec) + double(t.tv_usec) * 1e-6; }

// `op` names one operation. ops is always rounded up to a multiple of `batch`
// (for kernels that work in whole passes over a data set).
inline int run(int argc, char** argv, const char* op, uint64_t batch,
               std::vector<Variant> variants) {
  auto round_up = [&](uint64_t n) { return (std::max<uint64_t>(n, 1) + batch - 1) / batch * batch; };
  auto now = [] { return std::chrono::steady_clock::now(); };
  auto since = [&](auto t0) { return std::chrono::duration<double>(now() - t0).count(); };

  const std::string_view mode = argc > 1 ? argv[1] : "";
  double seconds = 1.0;
  uint64_t ops = 0;
  for (int i = 2; i + 1 < argc; i += 2) {
    const std::string_view a = argv[i];
    if (a == "--seconds") seconds = std::atof(argv[i + 1]);
    else if (a == "--ops") ops = round_up(std::strtoull(argv[i + 1], nullptr, 10));
  }
  pin(0);

  if (mode == "check") {
    const uint64_t n = round_up(20000);
    const uint64_t want = variants[0].fn(n);
    bool ok = true;
    for (const Variant& v : variants) ok &= v.fn(n) == want;
    std::printf("%-28s %s\n", argv[0], ok ? "ok" : "CHECKSUMS DIFFER");
    return ok ? 0 : 1;
  }

  for (const Variant& v : variants) {
    if (mode != v.name) continue;
    // Calibration: also does the static setup and warms caches and predictors.
    uint64_t n = batch;
    v.fn(n);
    for (;;) {
      const auto t0 = now();
      keep(v.fn(n));
      const double dt = since(t0);
      if (dt > 0.05) {
        if (!ops) ops = round_up(uint64_t(double(n) * seconds / dt));
        break;
      }
      n = round_up(n * 2);
    }
    Roi roi;
    rusage a{}, b{};
    roi.send("enable\n");
    getrusage(RUSAGE_SELF, &a);
    const auto t0 = now();
    const uint64_t sum = v.fn(ops);
    const double dt = since(t0);
    getrusage(RUSAGE_SELF, &b);
    roi.send("disable\n");
    const double user = secs(b.ru_utime) - secs(a.ru_utime);
    const double sys = secs(b.ru_stime) - secs(a.ru_stime);
    // One "key value" pair per line. compare.py parses this.
    std::printf("variant   %s\n", v.name);
    std::printf("op        %s\n", op);
    std::printf("ops       %llu\n", (unsigned long long)ops);
    std::printf("ns_per_op %.3f\n", dt * 1e9 / double(ops));
    std::printf("kernel    %.1f\n", 100.0 * sys / std::max(user + sys, 1e-9));
    std::printf("faults    %ld\n", b.ru_minflt - a.ru_minflt);
    std::printf("switches  %ld\n", b.ru_nvcsw - a.ru_nvcsw);
    std::printf("checksum  %016llx\n", (unsigned long long)sum);
    return 0;
  }

  std::fprintf(stderr, "usage: %s VARIANT [--seconds S] [--ops N]\nvariants: check", argv[0]);
  for (const Variant& v : variants) std::fprintf(stderr, " %s", v.name);
  std::fprintf(stderr, "\n");
  return 2;
}

}  // namespace lab
