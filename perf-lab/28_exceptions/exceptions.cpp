// Validate orders when 1 in 10 is rejected.
// perf: branches, mem_load_retired.l1_miss
#include <stdexcept>

#include "../common/lab.hpp"

enum class Reject : uint8_t { kNone, kTooLarge };
static uint64_t qty_of(uint64_t i) { return i % 10 == 3 ? 50'000 : 100 + i % 10; }

// slow: an expected outcome reported as an exception. The throw allocates, then
// the unwinder searches the tables of every frame on the way up, twice.
NOINLINE uint64_t validate_or_throw(uint64_t qty) {
  if (qty > 10'000) throw std::invalid_argument("too large");
  return qty;
}
NOINLINE uint64_t with_exceptions(uint64_t ops) {
  uint64_t sum = 0, rejected = 0;
  for (uint64_t i = 0; i < ops; ++i) {
    try {
      sum += validate_or_throw(qty_of(i));
    } catch (const std::invalid_argument&) {
      ++rejected;
    }
  }
  return sum + rejected;
}

// fast: a return value (std::expected in C++23). Costs one predictable branch.
// Exceptions stay the right tool for failures that end the session: the
// no-throw path is free, and that is the path that matters then.
NOINLINE Reject validate(uint64_t qty) { return qty > 10'000 ? Reject::kTooLarge : Reject::kNone; }
NOINLINE uint64_t with_error_codes(uint64_t ops) {
  uint64_t sum = 0, rejected = 0;
  for (uint64_t i = 0; i < ops; ++i) {
    const uint64_t q = qty_of(i);
    if (validate(q) == Reject::kNone) sum += q;
    else ++rejected;
  }
  return sum + rejected;
}

int main(int argc, char** argv) {
  return lab::run(argc, argv, "order", 10, {{"slow", with_exceptions}, {"fast", with_error_codes}});
}
