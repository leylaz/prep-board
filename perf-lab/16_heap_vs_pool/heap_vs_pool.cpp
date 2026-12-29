// Create and destroy orders with a few thousand in flight, in random order.
// perf: mem_load_retired.l1_miss
#include <memory>
#include <new>

#include "../common/lab.hpp"

struct Order {
  uint64_t id, price, qty;
  char rest[168];
  explicit Order(uint64_t i) : id(i), price(i * 3), qty(i & 1023) {}
};
static_assert(sizeof(Order) == 192);
static constexpr uint64_t kInFlight = 4096;

// slow: general-purpose malloc and free. Splits, coalesces, walks bins, and
// now and then takes a much longer path (brk, mmap, arena locks).
struct Heap {
  Order* make(uint64_t id) { return new Order(id); }
  void drop(Order* o) { delete o; }
};

// fast: all memory reserved at startup. Allocation is a pop from an intrusive
// LIFO free list, so it is a handful of instructions every time and usually
// returns the slot that was freed last (still in L1D).
struct Pool {
  union Slot {
    Slot* next;
    alignas(Order) unsigned char bytes[sizeof(Order)];
  };
  std::unique_ptr<Slot[]> slots{new Slot[kInFlight + 1]};
  Slot* free = nullptr;
  Pool() {
    for (uint64_t i = 0; i <= kInFlight; ++i) slots[i].next = free, free = &slots[i];
  }
  Order* make(uint64_t id) {
    Slot* s = free;
    free = s->next;
    return new (s->bytes) Order(id);
  }
  void drop(Order* o) {
    o->~Order();
    Slot* s = reinterpret_cast<Slot*>(o);
    s->next = free;
    free = s;
  }
};

template <class Alloc>
NOINLINE uint64_t churn(uint64_t ops) {
  static Alloc alloc;
  // Still live at exit on purpose. LeakSanitizer reports them for the heap variant.
  static std::vector<Order*> live = [] {
    std::vector<Order*> v;
    for (uint64_t i = 0; i < kInFlight; ++i) v.push_back(alloc.make(0));
    return v;
  }();
  lab::Rng rng(11);
  uint64_t sum = 0;
  for (uint64_t i = 0; i < ops; ++i) {
    Order*& slot = live[rng() & (kInFlight - 1)];
    alloc.drop(slot);
    slot = alloc.make(i);
    sum += slot->price;
  }
  return sum;
}

int main(int argc, char** argv) {
  return lab::run(argc, argv, "order", 1, {{"slow", churn<Heap>}, {"fast", churn<Pool>}});
}
