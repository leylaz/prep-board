// Update 65,536 signals of four different kinds on every tick.
// perf: br_misp_retired.all_branches, branches
#include <memory>

#include "../common/lab.hpp"

static constexpr uint64_t kSignals = 1 << 16;

struct Signal {
  uint64_t w;
  explicit Signal(uint64_t w_) : w(w_) {}
  virtual ~Signal() = default;
  virtual uint64_t eval(uint64_t px) const = 0;
};
struct Momentum final : Signal {
  using Signal::Signal;
  uint64_t eval(uint64_t px) const override { return px + w; }
};
struct Reversion final : Signal {
  using Signal::Signal;
  uint64_t eval(uint64_t px) const override { return px ^ w; }
};
struct Spread final : Signal {
  using Signal::Signal;
  uint64_t eval(uint64_t px) const override { return (px >> 1) + w; }
};
struct Imbalance final : Signal {
  using Signal::Signal;
  uint64_t eval(uint64_t px) const override { return px - w; }
};

static unsigned kind_of(uint64_t i) { return unsigned(i * 0x9E3779B97F4A7C15ull >> 40 ^ i * i >> 7) & 3; }

// slow: one vector of base pointers with the kinds mixed. Each call is an
// indirect branch with an unpredictable target, and it cannot be inlined.
NOINLINE uint64_t mixed_virtual(uint64_t ops) {
  static const auto signals = [] {
    std::vector<std::unique_ptr<Signal>> v;
    for (uint64_t i = 0; i < kSignals; ++i) switch (kind_of(i)) {
        case 0: v.push_back(std::make_unique<Momentum>(i)); break;
        case 1: v.push_back(std::make_unique<Reversion>(i)); break;
        case 2: v.push_back(std::make_unique<Spread>(i)); break;
        default: v.push_back(std::make_unique<Imbalance>(i)); break;
      }
    return v;
  }();
  uint64_t sum = 0;
  for (uint64_t done = 0; done < ops; done += kSignals)
    for (const auto& s : signals) sum += s->eval(done + 1000);
  return sum;
}

// fast: one vector per concrete type. The type is known at compile time in each
// loop (the classes are final), so eval is inlined and there is no branch.
NOINLINE uint64_t grouped_static(uint64_t ops) {
  struct Groups {
    std::vector<Momentum> a;
    std::vector<Reversion> b;
    std::vector<Spread> c;
    std::vector<Imbalance> d;
  };
  static const Groups g = [] {
    Groups x;
    for (uint64_t i = 0; i < kSignals; ++i) switch (kind_of(i)) {
        case 0: x.a.emplace_back(i); break;
        case 1: x.b.emplace_back(i); break;
        case 2: x.c.emplace_back(i); break;
        default: x.d.emplace_back(i); break;
      }
    return x;
  }();
  uint64_t sum = 0;
  auto all = [&](const auto& v, uint64_t px) {
    for (const auto& s : v) sum += s.eval(px);
  };
  for (uint64_t done = 0; done < ops; done += kSignals) {
    all(g.a, done + 1000);
    all(g.b, done + 1000);
    all(g.c, done + 1000);
    all(g.d, done + 1000);
  }
  return sum;
}

int main(int argc, char** argv) {
  return lab::run(argc, argv, "eval", kSignals, {{"slow", mixed_virtual}, {"fast", grouped_static}});
}
