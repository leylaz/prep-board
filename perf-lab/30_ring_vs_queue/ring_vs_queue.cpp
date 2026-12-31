// One producer sends integers to one consumer through a 1024-slot container:
// the mutex queue of problem 32, or the lock-free ring of problem 21 with its
// indices on one cache line or on separate lines. (Uses the real solutions.)
// perf: mem_load_l3_hit_retired.xsnp_hitm, machine_clears.memory_ordering, mem_inst_retired.lock_loads
#include "../common/lab.hpp"

#include "../../problems/concurrency/21_spsc_ring/spsc.hpp"
#include "../../problems/concurrency/32_queue_thread_pool/thread_pool.hpp"

#include <stdexcept>

static constexpr std::size_t kCap = 1024;

// The same ring twice. Only the alignment of the index members differs.
using SharedRing = SpscRing<uint64_t, kCap, alignof(std::atomic<std::size_t>)>;
using PaddedRing = SpscRing<uint64_t, kCap>;

// Both rings start on a 128-byte boundary, so the slots are placed the same way
// in both. The alignment also pads the end of the object, so no other variable
// can land on the line that holds SharedRing's indices.
template <class Ring>
struct alignas(2 * lab::kCacheLine) Aligned {
  Ring ring;
};
template <class Ring>
static Aligned<Ring> storage;  // drained at the end of every call, so it can be reused

// queue: push and pop take the mutex, and sleep when the queue is full or empty.
NOINLINE uint64_t transfer_queue(uint64_t ops) {
  static BoundedQueue<uint64_t> queue(kCap);
  uint64_t sum = 0;
  lab::parallel(2, [&](unsigned t) {
    if (t == 0) {
      for (uint64_t i = 0; i < ops; ++i) queue.push(i);
    } else {
      uint64_t v = 0, s = 0;
      for (uint64_t i = 0; i < ops; ++i) {
        queue.pop(v);
        s += v;
      }
      sum = s;
    }
  });
  return sum;
}

// ring-shared and ring-padded: retry in a plain spin loop when full or empty.
template <class Ring>
NOINLINE uint64_t transfer_ring(uint64_t ops) {
  uint64_t sum = 0;
  lab::parallel(2, [&](unsigned t) {
    Ring& ring = storage<Ring>.ring;
    if (t == 0) {
      for (uint64_t i = 0; i < ops; ++i)
        while (!ring.try_push(i)) {
        }
    } else {
      uint64_t v = 0, s = 0;
      for (uint64_t i = 0; i < ops; ++i) {
        while (!ring.try_pop(v)) {
        }
        s += v;
      }
      sum = s;
    }
  });
  return sum;
}

static uintptr_t line(const void* p) { return reinterpret_cast<uintptr_t>(p) / lab::kCacheLine; }

// Checks the objects that are measured, not copies of them.
static bool layout_ok() {
  const SharedRing& s = storage<SharedRing>.ring;
  const PaddedRing& p = storage<PaddedRing>.ring;
  if (line(s.head_address()) != line(s.tail_address())) {
    std::fprintf(stderr, "ring-shared: head and tail are on different cache lines\n");
    return false;
  }
  // The slots fill whole lines at the start of the object. If the indices are on
  // the first line after them and the object ends there, that line holds all four
  // index members (head, tail and both cached copies) and no slot.
  const auto base = reinterpret_cast<uintptr_t>(&s);
  constexpr std::size_t kSlotBytes = kCap * sizeof(uint64_t);
  if (base % lab::kCacheLine != 0 || line(s.head_address()) != (base + kSlotBytes) / lab::kCacheLine ||
      sizeof(SharedRing) > kSlotBytes + lab::kCacheLine) {
    std::fprintf(stderr, "ring-shared: the indices do not have one cache line to themselves\n");
    return false;
  }
  if (line(p.head_address()) == line(p.tail_address())) {
    std::fprintf(stderr, "ring-padded: head and tail share a cache line\n");
    return false;
  }
  return true;
}

// The stubs of problems 21 and 32 throw std::logic_error("not implemented").
static bool solved() {
  try {
    SpscRing<uint64_t, 2> ring;
    BoundedQueue<uint64_t> queue(2);
    uint64_t v = 0;
    return ring.head_address() != ring.tail_address() && ring.try_push(1) && ring.try_pop(v) &&
           queue.push(1) && queue.pop(v);
  } catch (const std::logic_error&) {
    return false;
  }
}

int main(int argc, char** argv) {
  const bool ready = solved();
  if (!ready && argc > 1) {
    const bool check = std::string_view(argv[1]) == "check";
    std::fprintf(check ? stdout : stderr, "%-28s %s\n", argv[0],
                 "skipped: solve SpscRing (problem 21) and BoundedQueue (problem 32) first");
    return check ? 0 : 2;  // so that `make check` passes with the stubs
  }
  if (ready && !layout_ok()) return 1;
  return lab::run(argc, argv, "item", 1,
                  {{"queue", transfer_queue},
                   {"ring-shared", transfer_ring<SharedRing>},
                   {"ring-padded", transfer_ring<PaddedRing>}});
}
