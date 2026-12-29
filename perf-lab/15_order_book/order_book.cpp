// The bid side of an order book: add or remove quantity at a price, then read
// the best bid. Updates cluster near the top of the book, as they do in reality.
// perf: mem_load_retired.l1_miss, mem_load_retired.l2_miss
#include <map>

#include "../common/lab.hpp"

struct Update {
  int32_t price;
  int32_t delta;  // positive: add, negative: remove (level dies at 0)
};
static constexpr int kLevels = 1000;
static constexpr int kTop = 20'000;
static constexpr uint64_t kUpdates = 1 << 16;

// Pairs of (add, remove) in shuffled order would go negative, so each update is
// followed later by its inverse. After all updates the book is back at the start.
static const std::vector<Update>& updates() {
  static const std::vector<Update> u = [] {
    std::vector<Update> v;
    lab::Rng rng(7);
    std::vector<Update> open;
    while (v.size() + open.size() < kUpdates) {
      if (open.size() < 32 || (rng() & 1)) {
        // Depth is geometric: half the updates hit the top 4 ticks.
        const int depth = 4 * __builtin_ctzll(rng() | (1ull << 40)) + int(rng() & 3);
        // Odd prices start out empty, so half the adds create a level.
        Update a{kTop - depth, int32_t(100 * (1 + rng() % 9))};
        v.push_back(a);
        open.push_back({a.price, -a.delta});
      } else {
        const std::size_t k = rng() % open.size();
        v.push_back(open[k]);
        open[k] = open.back();
        open.pop_back();
      }
    }
    v.insert(v.end(), open.begin(), open.end());
    return v;
  }();
  return u;
}

// slow: std::map. A node per level, O(log n) dependent pointer chases down the
// tree with an unpredictable branch at each one, and malloc/free per level.
struct MapBook {
  std::map<int32_t, int64_t> levels;
  void apply(Update u) {
    auto [it, fresh] = levels.try_emplace(u.price, 0);
    it->second += u.delta;
    if (it->second == 0) levels.erase(it);
  }
  int32_t best() const { return levels.rbegin()->first; }
};

// fast: a sorted vector with the BEST PRICE AT THE BACK. A linear scan from the
// back finds hot levels in a few adjacent elements, and insert or erase near
// the back moves only a few elements. O(n) worst case, but the common case
// stays inside one or two cache lines.
struct VectorBook {
  struct Level {
    int32_t price;
    int64_t qty;
  };
  std::vector<Level> levels;
  void apply(Update u) {
    auto it = levels.end();
    while (it != levels.begin() && (it - 1)->price > u.price) --it;
    if (it != levels.begin() && (it - 1)->price == u.price) {
      --it;
      it->qty += u.delta;
      if (it->qty == 0) levels.erase(it);
    } else {
      levels.insert(it, {u.price, u.delta});
    }
  }
  int32_t best() const { return levels.back().price; }
};

template <class Book>
NOINLINE uint64_t replay(uint64_t ops) {
  static Book book = [] {
    Book b;
    std::vector<int32_t> px;
    for (int i = 0; i < kLevels; ++i) px.push_back(kTop - 2 * i);
    lab::Rng rng(3);  // random arrival order scatters the map nodes in the heap
    for (std::size_t i = px.size(); i > 1; --i) std::swap(px[i - 1], px[rng() % i]);
    for (int32_t p : px) b.apply({p, 500});
    return b;
  }();
  const auto& u = updates();
  uint64_t sum = 0;
  for (uint64_t i = 0; i < ops; ++i) {
    book.apply(u[i & (kUpdates - 1)]);
    sum += uint64_t(book.best());
  }
  return sum;
}

int main(int argc, char** argv) {
  return lab::run(argc, argv, "update", kUpdates,
                  {{"slow", replay<MapBook>}, {"fast", replay<VectorBook>}});
}
