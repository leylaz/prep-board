// Pull price (tag 44) and quantity (tag 38) out of a FIX new-order message.
// perf: branches, mem_load_retired.l1_miss
#include <cmath>
#include <sstream>
#include <string>
#include <string_view>

#include "../common/lab.hpp"

static constexpr uint64_t kMsgs = 1024;
static const std::vector<std::string>& messages() {
  static const std::vector<std::string> v = [] {
    std::vector<std::string> m;
    for (uint64_t i = 0; i < kMsgs; ++i) {
      char b[160];
      std::snprintf(b, sizeof b,
                    "8=FIX.4.4\00135=D\00149=CLIENT12\00156=EXCH\00111=ORD%06u\00155=AAPL\00154=1\001"
                    "38=%u\00140=2\00144=%u.%02u\00159=0\001",
                    unsigned(i), unsigned(100 * (1 + i % 50)), unsigned(180 + i % 40), unsigned(i * 7 % 100));
      m.push_back(b);
    }
    return m;
  }();
  return v;
}

// slow: a stream, a std::string per field, two more per tag and value, and a
// locale-aware floating-point parse for a price that is really an integer
// number of cents.
NOINLINE uint64_t parse_streams(const std::string& msg) {
  std::istringstream in(msg);
  std::string field;
  uint64_t cents = 0, qty = 0;
  while (std::getline(in, field, '\001')) {
    const auto eq = field.find('=');
    const std::string tag = field.substr(0, eq);
    const std::string value = field.substr(eq + 1);
    if (tag == "44") cents = uint64_t(std::llround(std::stod(value) * 100));
    else if (tag == "38") qty = std::stoul(value);
  }
  return cents * qty;
}

// fast: one pass over the bytes in place. No allocation, no copy, no floating
// point. Assumes a well-formed message with two decimals in the price, which
// the session layer has already checked.
NOINLINE uint64_t parse_in_place(std::string_view msg) {
  const char* p = msg.data();
  const char* const end = p + msg.size();
  uint64_t cents = 0, qty = 0;
  while (p < end) {
    unsigned tag = 0;
    for (; *p != '='; ++p) tag = tag * 10 + unsigned(*p - '0');
    ++p;
    if (tag == 44 || tag == 38) {
      uint64_t v = 0;
      for (; *p != '\001'; ++p)
        if (*p != '.') v = v * 10 + uint64_t(*p - '0');
      (tag == 44 ? cents : qty) = v;
    } else {
      while (*p != '\001') ++p;
    }
    ++p;
  }
  return cents * qty;
}

template <auto Parse>
NOINLINE uint64_t parse_all(uint64_t ops) {
  const auto& m = messages();
  uint64_t sum = 0;
  for (uint64_t i = 0; i < ops; ++i) sum += Parse(m[i & (kMsgs - 1)]);
  return sum;
}

int main(int argc, char** argv) {
  return lab::run(argc, argv, "message", kMsgs,
                  {{"slow", parse_all<parse_streams>}, {"fast", parse_all<parse_in_place>}});
}
