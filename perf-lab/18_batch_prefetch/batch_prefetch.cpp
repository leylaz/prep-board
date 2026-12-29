// A packet carries 16 order executions. Each one looks up an order in a table
// far larger than the L3 cache: index entry first, then the order itself.
// perf: mem_load_retired.l3_miss, cycle_activity.stalls_l3_miss
#include "../common/lab.hpp"

static constexpr uint64_t kOrders = 1 << 21;  // x 64 B = 128 MiB
static constexpr int kBatch = 16;

struct alignas(64) Order {
  uint64_t qty;
  uint64_t is_buy;
};
struct Table {
  std::vector<uint32_t> index;  // order id -> slot
  std::vector<Order> orders;
};
static const Table& table() {
  static const Table t = [] {
    Table x{std::vector<uint32_t>(kOrders), std::vector<Order>(kOrders)};
    lab::Rng rng(9);
    for (uint32_t i = 0; i < kOrders; ++i) x.index[i] = i, x.orders[i] = {rng() % 1000, rng() & 1};
    for (uint64_t i = kOrders; i > 1; --i) std::swap(x.index[i - 1], x.index[rng() % i]);
    return x;
  }();
  return t;
}

struct Position {
  uint64_t bought = 0, sold = 0;
};
// The branch depends on data that just missed the cache. Until the miss
// returns the core runs down a guessed path, and half the guesses are wrong.
static inline void execute(Position& p, const Order& o) {
  if (o.is_buy) {
    p.bought += o.qty;
    lab::keep(p.bought);
  } else {
    p.sold += o.qty * 3;
    lab::keep(p.sold);
  }
}

// slow: one order at a time, so the misses are taken mostly one after another.
NOINLINE uint64_t one_by_one(uint64_t ops) {
  const Table& t = table();
  lab::Rng rng(21);
  Position p;
  uint64_t ids[kBatch];
  for (uint64_t i = 0; i < ops; i += kBatch) {
    for (auto& id : ids) id = rng() & (kOrders - 1);
    for (uint64_t id : ids) execute(p, t.orders[t.index[id]]);
  }
  return p.bought + p.sold;
}

// fast: the ids are known up front, so start all the misses first. They
// overlap in the line fill buffers (10 on this core) while nothing waits.
NOINLINE uint64_t prefetched(uint64_t ops) {
  const Table& t = table();
  lab::Rng rng(21);
  Position p;
  uint64_t ids[kBatch];
  for (uint64_t i = 0; i < ops; i += kBatch) {
    for (auto& id : ids) id = rng() & (kOrders - 1);
    for (uint64_t id : ids) __builtin_prefetch(&t.index[id]);
    for (uint64_t id : ids) __builtin_prefetch(&t.orders[t.index[id]]);
    for (uint64_t id : ids) execute(p, t.orders[t.index[id]]);
  }
  return p.bought + p.sold;
}

int main(int argc, char** argv) {
  return lab::run(argc, argv, "execution", kBatch, {{"slow", one_by_one}, {"fast", prefetched}});
}
