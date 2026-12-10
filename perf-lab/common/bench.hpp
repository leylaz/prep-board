// Shared helpers for the perf-lab microbenchmarks.
//
// - Size parsing ("32K", "4M", "1G", binary units).
// - Guards that keep -O2 from deleting or hoisting the measured loops.
// - A calibrated repeat loop that runs the kernel for about --seconds.
// - Region of interest: when run under ./roi.sh, counting is enabled only
//   around the measured loop (perf stat/record --control), so setup work
//   (allocation, page faults, shuffles) does not pollute the counts.
#pragma once

#include <fcntl.h>
#include <sys/mman.h>
#include <time.h>
#include <unistd.h>

#include <cerrno>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>
#include <string_view>

namespace bench {

// ---------------------------------------------------------------------------
// Optimization guards
// ---------------------------------------------------------------------------

// Pretends to read `v`, so the computation that produced it must happen.
// Emits no instructions.
template <class T>
inline __attribute__((always_inline)) void do_not_optimize(const T& v) {
  asm volatile("" : : "r,m"(v) : "memory");
}

// Pretends `v` may have changed, so the compiler cannot constant-fold or
// hoist work that depends on it. Emits no instructions. Scalars only.
template <class T>
inline __attribute__((always_inline)) void escape(T& v) {
  asm volatile("" : "+r"(v) : : "memory");
}

// Pretends all memory may have been read and written. Placed between
// repetitions so the compiler cannot reuse the result of a previous call
// to a "pure" kernel.
inline __attribute__((always_inline)) void clobber_memory() {
  asm volatile("" : : : "memory");
}

// ---------------------------------------------------------------------------
// Small utilities
// ---------------------------------------------------------------------------

[[noreturn]] inline void die(const char* msg) {
  std::fprintf(stderr, "error: %s\n", msg);
  std::exit(2);
}

inline double now_sec() {
  timespec ts;
  clock_gettime(CLOCK_MONOTONIC, &ts);
  return double(ts.tv_sec) + double(ts.tv_nsec) * 1e-9;
}

// xorshift64: 3 shifts and 3 xors, no multiply, so it adds few uops.
inline uint64_t xorshift64(uint64_t& s) {
  s ^= s << 13;
  s ^= s >> 7;
  s ^= s << 17;
  return s;
}

// splitmix64: good seeds for xorshift from small integers.
inline uint64_t splitmix64(uint64_t x) {
  x += 0x9E3779B97F4A7C15ull;
  x = (x ^ (x >> 30)) * 0xBF58476D1CE4E5B9ull;
  x = (x ^ (x >> 27)) * 0x94D049BB133111EBull;
  return x ^ (x >> 31);
}

// "64" -> 64, "32K" -> 32768, "4M", "1G" (binary units, optional "iB"/"B").
inline uint64_t parse_size(std::string_view s) {
  if (s.empty()) die("empty size");
  char* end = nullptr;
  std::string str(s);
  unsigned long long v = std::strtoull(str.c_str(), &end, 10);
  if (end == str.c_str()) die("size must start with a number");
  std::string_view suf(end);
  uint64_t mul = 1;
  if (!suf.empty()) {
    switch (suf[0]) {
      case 'k': case 'K': mul = 1ull << 10; break;
      case 'm': case 'M': mul = 1ull << 20; break;
      case 'g': case 'G': mul = 1ull << 30; break;
      default: die("size suffix must be K, M or G");
    }
    suf.remove_prefix(1);
    if (suf == "iB" || suf == "B" || suf == "ib" || suf == "b") suf = {};
    if (!suf.empty()) die("bad size suffix");
  }
  return uint64_t(v) * mul;
}

inline std::string fmt_size(uint64_t b) {
  char buf[32];
  if (b >= (1ull << 30) && b % (1ull << 30) == 0)
    std::snprintf(buf, sizeof buf, "%lluG", (unsigned long long)(b >> 30));
  else if (b >= (1ull << 20) && b % (1ull << 20) == 0)
    std::snprintf(buf, sizeof buf, "%lluM", (unsigned long long)(b >> 20));
  else if (b >= (1ull << 10) && b % (1ull << 10) == 0)
    std::snprintf(buf, sizeof buf, "%lluK", (unsigned long long)(b >> 10));
  else
    std::snprintf(buf, sizeof buf, "%llu", (unsigned long long)b);
  return buf;
}

inline uint64_t floor_pow2(uint64_t x) {
  return x == 0 ? 0 : (1ull << (63 - __builtin_clzll(x)));
}

// ---------------------------------------------------------------------------
// Options shared by every benchmark
// ---------------------------------------------------------------------------

struct Options {
  double seconds = 2.0;  // target duration of the measured loop
  uint64_t reps = 0;     // 0 = calibrate from --seconds
  bool thp = false;      // back big buffers with 2 MiB transparent huge pages
  int cpu_a = -1, cpu_b = -1;  // false_sharing only
};

// Parses the trailing --flags. Positional arguments are left to the caller:
// returns the number of positional arguments seen and stores them in pos[].
inline int parse_args(int argc, char** argv, Options& o, const char** pos,
                      int max_pos, const char* usage) {
  int npos = 0;
  for (int i = 1; i < argc; ++i) {
    std::string_view a(argv[i]);
    auto need = [&](void) -> const char* {
      if (i + 1 >= argc) die("missing value after a --flag");
      return argv[++i];
    };
    if (a == "-h" || a == "--help") {
      std::fputs(usage, stdout);
      std::exit(0);
    } else if (a == "--seconds") {
      o.seconds = std::atof(need());
      if (!(o.seconds > 0)) die("--seconds must be > 0");
    } else if (a == "--reps") {
      o.reps = std::strtoull(need(), nullptr, 10);
    } else if (a == "--thp") {
      o.thp = true;
    } else if (a == "--cpus") {
      if (std::sscanf(need(), "%d,%d", &o.cpu_a, &o.cpu_b) != 2)
        die("--cpus wants A,B");
    } else if (a.size() > 1 && a[0] == '-' && !(a[1] >= '0' && a[1] <= '9')) {
      std::fputs(usage, stderr);
      die("unknown flag");
    } else {
      if (npos >= max_pos) {
        std::fputs(usage, stderr);
        die("too many arguments");
      }
      pos[npos++] = argv[i];
    }
  }
  return npos;
}

// ---------------------------------------------------------------------------
// Memory
// ---------------------------------------------------------------------------

// 2 MiB-aligned buffer. With thp=true the kernel may back it with 2 MiB pages
// (WSL2 ships with THP in "madvise" mode, so this is what turns them on).
// With thp=false we ask for 4 KiB pages explicitly. The buffer is written
// once so every page is faulted in before measuring.
inline void* alloc_buffer(uint64_t bytes, bool thp) {
  const uint64_t align = 2ull << 20;
  uint64_t rounded = (bytes + align - 1) / align * align;
  void* p = std::aligned_alloc(align, rounded);
  if (!p) die("out of memory");
  madvise(p, rounded, thp ? MADV_HUGEPAGE : MADV_NOHUGEPAGE);
  std::memset(p, 0, rounded);
  return p;
}

// ---------------------------------------------------------------------------
// Region of interest (perf --control)
// ---------------------------------------------------------------------------

// ./roi.sh starts perf with events disabled (-D -1) and passes the control
// and ack FIFOs in these environment variables. Without them these are no-ops.
class Roi {
 public:
  Roi() {
    const char* ctl = std::getenv("PERF_CTL_FIFO");
    const char* ack = std::getenv("PERF_ACK_FIFO");
    if (!ctl || !ack) return;
    ctl_ = open(ctl, O_WRONLY | O_CLOEXEC);
    ack_ = open(ack, O_RDONLY | O_CLOEXEC);
    if (ctl_ < 0 || ack_ < 0) die("cannot open the perf control FIFOs");
  }
  ~Roi() {
    if (ctl_ >= 0) close(ctl_);
    if (ack_ >= 0) close(ack_);
  }
  bool active() const { return ctl_ >= 0; }
  void enable() { send("enable\n"); }
  void disable() { send("disable\n"); }

 private:
  void send(const char* cmd) {
    if (ctl_ < 0) return;
    if (write(ctl_, cmd, std::strlen(cmd)) < 0) die("write to perf control FIFO");
    char buf[8];
    ssize_t n;
    do n = read(ack_, buf, sizeof buf);  // perf answers "ack\n"
    while (n < 0 && errno == EINTR);
  }
  int ctl_ = -1, ack_ = -1;
};

// ---------------------------------------------------------------------------
// Measured loop
// ---------------------------------------------------------------------------

struct Result {
  uint64_t reps;
  double seconds;
  uint64_t checksum;
};

// Calls kernel(rep) repeatedly. kernel returns a value that depends on all of
// its work. The values are folded into a checksum that is printed, and
// clobber_memory() between calls stops the compiler from reusing a previous
// call's result. reps is calibrated so the measured loop runs about
// o.seconds, unless --reps was given.
template <class F>
Result run(const Options& o, F&& kernel) {
  uint64_t reps = o.reps;
  uint64_t sum = 0;
  if (reps == 0) {
    // Calibrate (not counted under roi.sh). Also warms caches and TLBs.
    uint64_t n = 1;
    for (;;) {
      double t0 = now_sec();
      for (uint64_t r = 0; r < n; ++r) {
        sum += kernel(r);
        clobber_memory();
      }
      double dt = now_sec() - t0;
      if (dt >= 0.05 || n >= (1ull << 40)) {
        double per = dt / double(n);
        reps = per > 0 ? uint64_t(o.seconds / per + 0.5) : n;
        if (reps == 0) reps = 1;
        break;
      }
      n *= 2;
    }
  }
  Roi roi;
  roi.enable();
  double t0 = now_sec();
  for (uint64_t r = 0; r < reps; ++r) {
    sum += kernel(r);
    clobber_memory();
  }
  double dt = now_sec() - t0;
  roi.disable();
  do_not_optimize(sum);
  return {reps, dt, sum};
}

// Prints the result. ops is the number of "operations" (loads, elements,
// increments...) per repetition. Returns the process exit code: 3 if the
// loop ran impossibly fast, which means the compiler removed it.
inline int report(const char* name, const std::string& config,
                  uint64_t ops_per_rep, const Result& r, const char* op_name) {
  double ops = double(ops_per_rep) * double(r.reps);
  double ns_per_op = r.seconds * 1e9 / ops;
  std::printf("%s %s\n", name, config.c_str());
  std::printf("  reps          %llu\n", (unsigned long long)r.reps);
  std::printf("  %-13s %.4g\n", op_name, ops);
  std::printf("  time          %.3f s\n", r.seconds);
  std::printf("  ns/%-10s %.3f\n", op_name, ns_per_op);
  std::printf("  checksum      %016llx\n", (unsigned long long)r.checksum);
  // No x86 core finishes 20 of these operations per ns (that would be
  // about 5 per cycle at 4 GHz for scalar work). Assume the loop was deleted.
  if (ns_per_op < 0.05) {
    std::fprintf(stderr,
                 "%s: %.4f ns/%s is faster than the hardware can go: the "
                 "compiler probably optimized the loop away\n",
                 name, ns_per_op, op_name);
    return 3;
  }
  return 0;
}

}  // namespace bench
