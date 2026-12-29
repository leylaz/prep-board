// Find the instrument for each incoming message, 8192 listed symbols.
// perf: mem_load_retired.l1_miss, mem_load_retired.l2_miss
#include <string>
#include <unordered_map>

#include "../common/lab.hpp"

static constexpr uint32_t kSymbols = 8192;
static constexpr uint32_t kMessages = 1 << 16;

struct Instrument {
  uint64_t volume = 0;
};
struct Message {
  char symbol[8];   // space padded ticker, as on the wire
  uint32_t locate;  // small dense integer the exchange assigns to the symbol
  uint32_t qty;
};

static void ticker(uint32_t i, char (&out)[8]) {
  std::memset(out, ' ', 8);
  for (int k = 0; k < 4; ++k, i /= 26) out[k] = char('A' + i % 26);
}

static const std::vector<Message>& messages() {
  static const std::vector<Message> m = [] {
    std::vector<Message> v(kMessages);
    lab::Rng rng(5);
    for (Message& x : v) {
      x.locate = uint32_t(rng() % kSymbols);
      x.qty = uint32_t(1 + rng() % 1000);
      ticker(x.locate, x.symbol);
    }
    return v;
  }();
  return m;
}

// slow: build a std::string, hash its bytes, walk a bucket, chase a node,
// compare strings.
NOINLINE uint64_t string_map(uint64_t ops) {
  static std::unordered_map<std::string, Instrument> map = [] {
    std::unordered_map<std::string, Instrument> m;
    char t[8];
    for (uint32_t i = 0; i < kSymbols; ++i) ticker(i, t), m.emplace(std::string(t, 8), Instrument{});
    return m;
  }();
  const auto& msgs = messages();
  uint64_t sum = 0;
  for (uint64_t i = 0; i < ops; ++i) {
    const Message& m = msgs[i & (kMessages - 1)];
    map.find(std::string(m.symbol, 8))->second.volume += m.qty;
    sum += m.qty;
  }
  return sum;
}

// fast: the ticker is 8 bytes, so treat it as one 64-bit integer key.
// Still a node-based map with a bucket and a node to load.
NOINLINE uint64_t integer_map(uint64_t ops) {
  static std::unordered_map<uint64_t, Instrument> map = [] {
    std::unordered_map<uint64_t, Instrument> m;
    char t[8];
    uint64_t key;
    for (uint32_t i = 0; i < kSymbols; ++i) {
      ticker(i, t);
      std::memcpy(&key, t, 8);
      m.emplace(key, Instrument{});
    }
    return m;
  }();
  const auto& msgs = messages();
  uint64_t sum = 0;
  for (uint64_t i = 0; i < ops; ++i) {
    const Message& m = msgs[i & (kMessages - 1)];
    uint64_t key;
    std::memcpy(&key, m.symbol, 8);
    map.find(key)->second.volume += m.qty;
    sum += m.qty;
  }
  return sum;
}

// best: resolve the name once at startup, then index an array by the dense id.
NOINLINE uint64_t dense_id(uint64_t ops) {
  static std::vector<Instrument> table(kSymbols);
  const auto& msgs = messages();
  uint64_t sum = 0;
  for (uint64_t i = 0; i < ops; ++i) {
    const Message& m = msgs[i & (kMessages - 1)];
    table[m.locate].volume += m.qty;
    sum += m.qty;
  }
  return sum;
}

int main(int argc, char** argv) {
  return lab::run(argc, argv, "message", kMessages,
                  {{"slow", string_map}, {"fast", integer_map}, {"best", dense_id}});
}
