// 02 Linked-list pointer chasing vs. array traversal.
//
//   pointer_chase MODE SIZE [--thp] [--seconds S] [--reps N]
//
// All three modes touch the same 64 B nodes, one load per node:
//   array     sum nodes[i].value in address order: independent loads
//   list-seq  follow p = p->next where next is the following node:
//             dependent loads, but the addresses are sequential
//   list-rand follow p = p->next around a random cycle (Sattolo):
//             dependent loads at unpredictable addresses
// SIZE is the total bytes of nodes (number of nodes = SIZE / 64).
//
// compare: list-rand 64M | array 64M
// perf: mem_load_retired.l3_miss, cycle_activity.stalls_l3_miss

#include "../common/bench.hpp"

#include <utility>

using namespace bench;

static const char* kUsage =
    "usage: pointer_chase array|list-seq|list-rand SIZE [--thp] [--seconds S] [--reps N]\n";

struct alignas(64) Node {
  Node* next;
  uint64_t value;
  uint64_t pad[6];
};
static_assert(sizeof(Node) == 64);

__attribute__((noinline)) static uint64_t sum_array(const Node* nodes, uint64_t n) {
  uint64_t s = 0;
  for (uint64_t i = 0; i < n; ++i) s += nodes[i].value;
  return s;
}

// Returns the final node address so the chain cannot be skipped.
__attribute__((noinline)) static uint64_t chase(const Node* p, uint64_t steps) {
  for (uint64_t i = 0; i < steps; ++i) p = p->next;
  return reinterpret_cast<uintptr_t>(p);
}

// Sattolo's algorithm: a uniformly random permutation with exactly one
// cycle, so the chase visits every node before repeating.
static void link_random_cycle(Node* nodes, uint64_t n) {
  uint64_t* order = new uint64_t[n];
  for (uint64_t i = 0; i < n; ++i) order[i] = i;
  uint64_t x = 0x2545F4914F6CDD1Dull;
  for (uint64_t i = n - 1; i > 0; --i) {
    uint64_t j = xorshift64(x) % i;  // j in [0, i), never i itself
    std::swap(order[i], order[j]);
  }
  for (uint64_t i = 0; i < n; ++i) nodes[order[i]].next = &nodes[order[(i + 1) % n]];
  delete[] order;
}

int main(int argc, char** argv) {
  Options o;
  const char* pos[2];
  if (parse_args(argc, argv, o, pos, 2, kUsage) != 2) {
    std::fputs(kUsage, stderr);
    return 2;
  }
  std::string_view mode(pos[0]);
  uint64_t bytes = parse_size(pos[1]) / 64 * 64;
  if (bytes < 128) die("SIZE must be at least 128");
  uint64_t n = bytes / 64;

  auto* nodes = static_cast<Node*>(alloc_buffer(bytes, o.thp));
  for (uint64_t i = 0; i < n; ++i) {
    nodes[i].next = &nodes[(i + 1) % n];
    nodes[i].value = splitmix64(i);
  }

  Result r;
  if (mode == "array") {
    r = run(o, [&](uint64_t) { return sum_array(nodes, n); });
  } else if (mode == "list-seq") {
    r = run(o, [&](uint64_t) { return chase(nodes, n); });
  } else if (mode == "list-rand") {
    link_random_cycle(nodes, n);
    r = run(o, [&](uint64_t) { return chase(nodes, n); });
  } else {
    std::fputs(kUsage, stderr);
    return 2;
  }
  std::string cfg = std::string(mode) + " " + fmt_size(bytes) + " (" +
                    std::to_string(n) + " nodes)" + (o.thp ? " thp" : "");
  int rc = report("pointer_chase", cfg, n, r, "node");
  std::free(nodes);
  return rc;
}
