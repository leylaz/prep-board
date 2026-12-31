#pragma once

#include <atomic>
#include <cstddef>
#include <cstdint>
#include <stdexcept>

inline constexpr std::size_t kCacheLine = 64;

// ---- Test-and-test-and-set spinlock -----------------------------------------

// Spin on a plain load until the lock looks free, and only then try the atomic exchange,
// so waiting cores share the line in S state instead of bouncing it with RMWs.
// Use the weakest memory order that is still correct for every operation, and justify
// each one in the README. Meets the Lockable requirements, so std::lock_guard works.
class Spinlock {
public:
    Spinlock() = default;
    Spinlock(const Spinlock&) = delete;
    Spinlock& operator=(const Spinlock&) = delete;

    void lock();
    bool try_lock();
    void unlock();

private:
    std::atomic<bool> locked_{false};
};

// ---- Single-producer, single-consumer ring buffer ---------------------------

// Lock-free SPSC queue. Exactly one thread calls try_push and exactly one calls try_pop.
//   - Capacity must be a power of two. The ring holds exactly Capacity items.
//   - The producer owns tail_ (it writes, the consumer reads). The consumer owns head_.
//     Each index lives on its own cache line.
//   - Publish with release and observe with acquire. Use relaxed where a thread reads
//     its own index. Justify every memory_order in the README.
//   - IndexAlign is the alignment of each index member. Use it in their alignas. perf-lab 30
//     lowers it to put both indices on one line.
template <typename T, std::size_t Capacity = 1024, std::size_t IndexAlign = kCacheLine*2>
class SpscRing {
    static_assert(Capacity >= 2 && (Capacity & (Capacity - 1)) == 0, "Capacity must be a power of two");

public:
    static constexpr std::size_t capacity() { return Capacity; }

    // Producer only. Returns false if the ring is full.
    bool try_push(const T& value) {
        (void)value;
        throw std::logic_error("not implemented");
    }

    // Consumer only. Returns false if the ring is empty, and leaves out alone.
    bool try_pop(T& out) {
        (void)out;
        throw std::logic_error("not implemented");
    }

    // Either thread. Only a snapshot: it may be stale by the time you use it.
    std::size_t size_approx() const { throw std::logic_error("not implemented"); }

    // For the layout test: the addresses of your head and tail index objects.
    const void* head_address() const { throw std::logic_error("not implemented"); }
    const void* tail_address() const { throw std::logic_error("not implemented"); }

private:
    // TODO: your data members. Suggested: free-running std::atomic<std::size_t> head and
    // tail indices (slot = index & (Capacity - 1), and tail - head is the item count even
    // after the counters wrap), each on its own cache line, plus the slot array.
};
