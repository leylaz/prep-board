// Sum the notional (price x quantity) of a million orders.
// perf: l1d.replacement, mem_load_retired.l3_miss
#include "../common/lab.hpp"

static constexpr uint64_t kOrders = 1 << 20;

// slow: array of structs. The scan needs 8 of every 64 bytes it pulls in.
struct Order {
  uint64_t id, client_id, recv_ts, sent_ts;
  uint32_t price, qty;
  uint32_t symbol, flags;
  char tag[16];
};
static_assert(sizeof(Order) == 64);

// fast: struct of arrays. Every byte of every line is used, the prefetcher
// sees two plain streams, and the loop can be vectorized.
struct Orders {
  std::vector<uint32_t> price, qty;
};

static uint32_t price_of(uint64_t i) { return uint32_t(10'000 + i * 7 % 500); }
static uint32_t qty_of(uint64_t i) { return uint32_t(100 + i * 13 % 900); }

NOINLINE uint64_t aos(uint64_t ops) {
  static const std::vector<Order> orders = [] {
    std::vector<Order> v(kOrders);
    for (uint64_t i = 0; i < kOrders; ++i) v[i].price = price_of(i), v[i].qty = qty_of(i);
    return v;
  }();
  uint64_t sum = 0;
  for (uint64_t done = 0; done < ops; done += kOrders)
    for (const Order& o : orders) sum += uint64_t(o.price) * o.qty;
  return sum;
}

NOINLINE uint64_t soa(uint64_t ops) {
  static const Orders orders = [] {
    Orders o{std::vector<uint32_t>(kOrders), std::vector<uint32_t>(kOrders)};
    for (uint64_t i = 0; i < kOrders; ++i) o.price[i] = price_of(i), o.qty[i] = qty_of(i);
    return o;
  }();
  uint64_t sum = 0;
  for (uint64_t done = 0; done < ops; done += kOrders)
    for (uint64_t i = 0; i < kOrders; ++i) sum += uint64_t(orders.price[i]) * orders.qty[i];
  return sum;
}

int main(int argc, char** argv) {
  return lab::run(argc, argv, "order", kOrders, {{"slow", aos}, {"fast", soa}});
}
