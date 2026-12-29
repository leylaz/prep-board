// 06 False sharing between two threads, and the padded fix.
//
//   false_sharing GAP [--cpus A,B] [--seconds S] [--reps N]
//
// Two threads each increment their own counter with an atomic fetch_add
// (lock add). The counters are GAP bytes apart:
//   shared  = 8     same 64 B line: every store has to steal the line back
//   64              neighbouring lines in one 128 B pair (the L2 spatial
//                   prefetcher fetches lines in pairs on Intel)
//   padded  = 128   separate line pairs: no sharing at all
// Threads are pinned to two different physical cores by default.
//
// compare: shared | padded
// perf: mem_load_l3_hit_retired.xsnp_hitm, mem_inst_retired.lock_loads

#include "../common/bench.hpp"

#include <pthread.h>
#include <sched.h>

#include <atomic>
#include <fstream>
#include <thread>

using namespace bench;

static const char* kUsage =
    "usage: false_sharing shared|padded|GAP [--cpus A,B] [--seconds S] [--reps N]\n";

static constexpr uint64_t kItersPerRep = 8'000'000;

// fetch_add compiles to `lock add`: the core must own the line (M state)
// for every increment, and the store buffer drains first. A plain
// load + store increment would hide most of the false sharing: the load
// forwards from the core's own store buffer, and buffered stores commit in
// bursts whenever the line comes back.
__attribute__((noinline)) static void bump(std::atomic<uint64_t>* c, uint64_t iters) {
  for (uint64_t i = 0; i < iters; ++i) c->fetch_add(1, std::memory_order_relaxed);
}

static int read_int(const std::string& path) {
  std::ifstream f(path);
  int v = -1;
  f >> v;
  return v;
}

// First CPU whose (package, core) differs from CPU 0, so the two threads
// do not share one core's L1D through SMT.
static int other_core_cpu() {
  const std::string base = "/sys/devices/system/cpu/cpu";
  int core0 = read_int(base + "0/topology/core_id");
  int pkg0 = read_int(base + "0/topology/physical_package_id");
  int ncpu = int(std::thread::hardware_concurrency());
  for (int c = 1; c < ncpu; ++c) {
    int core = read_int(base + std::to_string(c) + "/topology/core_id");
    int pkg = read_int(base + std::to_string(c) + "/topology/physical_package_id");
    if (core < 0) break;
    if (core != core0 || pkg != pkg0) return c;
  }
  return ncpu > 1 ? 1 : 0;
}

// Pins the calling thread.
static void pin_self(int cpu) {
  cpu_set_t set;
  CPU_ZERO(&set);
  CPU_SET(cpu, &set);
  if (pthread_setaffinity_np(pthread_self(), sizeof set, &set) != 0)
    std::fprintf(stderr, "warning: could not pin a thread to CPU %d\n", cpu);
}

// Each thread pins itself, then waits until both are pinned, so neither
// runs alone at the start.
static void worker(std::atomic<uint64_t>* c, int cpu, std::atomic<int>* ready) {
  pin_self(cpu);
  ready->fetch_add(1);
  while (ready->load() < 2) {
  }
  bump(c, kItersPerRep);
}

int main(int argc, char** argv) {
  Options o;
  const char* pos[1];
  if (parse_args(argc, argv, o, pos, 1, kUsage) != 1) {
    std::fputs(kUsage, stderr);
    return 2;
  }
  std::string_view g(pos[0]);
  uint64_t gap = g == "shared" ? 8 : g == "padded" ? 128 : parse_size(g);
  if (gap < 8 || gap % 8 != 0 || gap > 4096) die("GAP must be a multiple of 8 in [8, 4096]");
  if (o.cpu_a < 0) {
    o.cpu_a = 0;
    o.cpu_b = other_core_cpu();
  }

  // One 4 KiB-aligned page holds both counters.
  auto* page = static_cast<unsigned char*>(std::aligned_alloc(4096, 8192));
  if (!page) die("out of memory");
  auto* a = new (page) std::atomic<uint64_t>(0);
  auto* b = new (page + gap) std::atomic<uint64_t>(0);

  Result r = run(o, [&](uint64_t) {
    std::atomic<int> ready{0};
    std::thread ta(worker, a, o.cpu_a, &ready);
    std::thread tb(worker, b, o.cpu_b, &ready);
    ta.join();
    tb.join();
    return a->load(std::memory_order_relaxed) + b->load(std::memory_order_relaxed);
  });
  std::string cfg = "gap=" + std::to_string(gap) + " B" +
                    (gap < 64 ? " (same line)" : gap < 128 ? " (same 128 B pair)" : " (padded)") +
                    " cpus=" + std::to_string(o.cpu_a) + "," + std::to_string(o.cpu_b);
  int rc = report("false_sharing", cfg, kItersPerRep, r, "incr");
  std::free(page);
  return rc;
}
