// Add each trade's quantity to the bid or the ask volume at its price level.
// perf: branches
#include "lab.hpp"

static constexpr uint64_t kTrades = 1 << 16;
struct Trade {
  uint32_t level, qty, is_ask;
};
static const std::vector<Trade>& trades() {
  static const std::vector<Trade> t = [] {
    std::vector<Trade> v(kTrades);
    lab::Rng rng(13);
    for (Trade& x : v) x = {uint32_t(rng() & 63), uint32_t(rng() % 100), uint32_t(rng() >> 20 & 1)};
    return v;
  }();
  return t;
}

static uint64_t digest(const uint64_t* bid, const uint64_t* ask) {
  uint64_t h = 0;
  for (int i = 0; i < 64; ++i) h = h * 31 + bid[i] * 7 + ask[i];
  return h;
}

// slow: the side of the next trade is a coin flip, so the branch mispredicts
// half the time and each miss throws away about 16 cycles of work.
NOINLINE uint64_t branchy(uint64_t ops) {
  uint64_t bid[64] = {}, ask[64] = {};
  const Trade* t = trades().data();
  for (uint64_t i = 0; i < ops; ++i) {
    const Trade& x = t[i & (kTrades - 1)];
    if (x.is_ask) ask[x.level] += x.qty;
    else bid[x.level] += x.qty;
  }
  return digest(bid, ask);
}

// fast: turn the condition into an array index. A data dependency instead of a
// control dependency: nothing to predict.
NOINLINE uint64_t indexed(uint64_t ops) {
  uint64_t side[2][64] = {};
  const Trade* t = trades().data();
  for (uint64_t i = 0; i < ops; ++i) {
    const Trade& x = t[i & (kTrades - 1)];
    side[x.is_ask][x.level] += x.qty;
  }
  return digest(side[0], side[1]);
}

int main(int argc, char** argv) {
  return lab::run(argc, argv, "trade", kTrades, {{"slow", branchy}, {"fast", indexed}});
}
