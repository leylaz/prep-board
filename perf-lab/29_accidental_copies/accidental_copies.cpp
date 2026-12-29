// Walk 1000 open orders and add up the quantity.
// perf: branches, mem_load_retired.l1_miss
#include <string>

#include "../common/lab.hpp"

static constexpr uint64_t kOrders = 1000;
struct Order {
  std::string client_order_id;  // 20 characters: too long for the SSO buffer
  uint64_t qty;
};
static const std::vector<Order>& orders() {
  static const std::vector<Order> v = [] {
    std::vector<Order> o;
    for (uint64_t i = 0; i < kOrders; ++i)
      o.push_back({"CLIENT-2026-" + std::to_string(10'000'000 + i), 100 + i});
    return o;
  }();
  return v;
}

// slow: `auto` deduces Order, not const Order&. Every iteration copies a string:
// malloc, memcpy, free. -Wall catches this one (-Wrange-loop-construct). It does
// not catch a function that takes its argument by value.
#pragma GCC diagnostic push
#pragma GCC diagnostic ignored "-Wrange-loop-construct"
NOINLINE uint64_t by_value(uint64_t ops) {
  uint64_t sum = 0;
  for (uint64_t done = 0; done < ops; done += kOrders)
    for (const auto o : orders()) {
      lab::keep(o);
      sum += o.qty;
    }
  return sum;
}
#pragma GCC diagnostic pop

// fast: one ampersand.
NOINLINE uint64_t by_reference(uint64_t ops) {
  uint64_t sum = 0;
  for (uint64_t done = 0; done < ops; done += kOrders)
    for (const auto& o : orders()) {
      lab::keep(o);
      sum += o.qty;
    }
  return sum;
}

int main(int argc, char** argv) {
  return lab::run(argc, argv, "order", kOrders, {{"slow", by_value}, {"fast", by_reference}});
}
