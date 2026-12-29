// Four threads read the same immutable risk limits for every order.
// perf: mem_inst_retired.lock_loads, mem_load_l3_hit_retired.xsnp_hitm
#include <memory>

#include "../common/lab.hpp"

struct RiskLimits {
  uint64_t max_qty = 10'000;
  uint64_t max_notional = 5'000'000;
};

// slow: passing shared_ptr by value is an atomic increment and an atomic
// decrement of one control block that all four threads fight over. The data is
// read-only, but the reference count is a shared WRITE.
NOINLINE bool check_by_value(std::shared_ptr<const RiskLimits> l, uint64_t qty) {
  return qty <= l->max_qty;
}

// fast: the callee does not take ownership, so do not hand it any.
NOINLINE bool check_by_ref(const RiskLimits& l, uint64_t qty) { return qty <= l.max_qty; }

template <bool ByValue>
NOINLINE uint64_t check_orders(uint64_t ops) {
  const auto limits = std::make_shared<const RiskLimits>();
  std::atomic<uint64_t> passed{0};
  lab::parallel(lab::kThreads, [&](unsigned) {
    uint64_t ok = 0;
    for (uint64_t i = 0; i < ops / lab::kThreads; ++i) {
      const uint64_t qty = i & 16383;
      if constexpr (ByValue) ok += check_by_value(limits, qty);
      else ok += check_by_ref(*limits, qty);
    }
    passed += ok;
  });
  return passed;
}

int main(int argc, char** argv) {
  return lab::run(argc, argv, "check", lab::kThreads,
                  {{"slow", check_orders<true>}, {"fast", check_orders<false>}});
}
