#pragma once

#include <atomic>
#include <cstddef>
#include <cstdint>
#include <stdexcept>
#include <array>
#include <span>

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
template <typename T, std::size_t Capacity = 1024>
class SpscRing {
    static_assert(Capacity >= 2 && (Capacity & (Capacity - 1)) == 0, "Capacity must be a power of two");

public:
    static constexpr std::size_t capacity() { return Capacity; }

    size_t try_push_n(std::span<const T> items) {
        size_t tail = tail_.load(std::memory_order_relaxed);
        size_t free_slots = Capacity - (tail - cached_head);

        if (free_slots < items.size()) {
            cached_head = head_.load(std::memory_order_acquire);
            free_slots = Capacity - (tail - cached_head);
        }
        size_t push_cnt = free_slots < items.size() ? free_slots : items.size();

        for (size_t i = 0; i < push_cnt; i++) {
            buf_[tail++ & (Capacity-1)] = items[i];
        }
        tail_.store(tail, std::memory_order_release);

        return push_cnt;
    }

    // Producer only. Returns false if the ring is full.
    bool try_push(const T& value) {
        // relaxed: only the producer writes tail_, so it always reads its own latest value
        size_t tail = tail_.load(std::memory_order_relaxed);

        // cached_head can only lag the real head_, so the ring can look too full, never too empty
        if (tail - cached_head == Capacity) {
            // acquire: keeps the slot write below this load, so we never overwrite a slot
            // the consumer is still reading. Pairs with the release store of head_ in try_pop
            cached_head = head_.load(std::memory_order_acquire);
            if (tail - cached_head == Capacity)
                return false;   // really full
        }

        buf_[tail++ & (Capacity-1)] = value;

        // release: keeps the slot write above this store, so the consumer can't see the new
        // tail before the data is there. Pairs with the acquire load of tail_ in try_pop
        tail_.store(tail, std::memory_order_release);

        return true;
    }

    bool try_pop(T& out) {
        // relaxed: only the consumer writes head_, so it always reads its own latest value
        size_t head = head_.load(std::memory_order_relaxed);

        // cached_tail can only lag the real tail_, so the ring can look too empty, never too full
        if (head == cached_tail) {
            // acquire: keeps the slot read below this load, so we never read a slot before
            // the producer's data is in it. Pairs with the release store of tail_ in try_push
            cached_tail = tail_.load(std::memory_order_acquire);
            if (head == cached_tail)
                return false;   // really empty
        }

        out = buf_[head++ & (Capacity-1)];

        // release: keeps the slot read above this store, so the producer can't reuse the slot
        // while we're still copying it out. Pairs with the acquire load of head_ in try_push
        head_.store(head, std::memory_order_release);

        return true;
    }

    // Either thread. Only a snapshot: it may be stale by the time you use it.
    std::size_t size_approx() const {
        size_t head = head_.load(std::memory_order_acquire); // wrap around for a third thread: tail cannot be loaded before head
        size_t tail = tail_.load(std::memory_order_relaxed);
        return tail - head;
    }

    // For the layout test: the addresses of your head and tail index objects.
    const void* head_address() const { return &head_; }
    const void* tail_address() const { return &tail_; }

private:
    // TODO: your data members. Suggested: free-running std::atomic<std::size_t> head and
    // tail indices (slot = index & (Capacity - 1), and tail - head is the item count even
    // after the counters wrap), each on its own cache line, plus the slot array.

    std::array<T, Capacity> buf_;

    alignas(kCacheLine*2) std::atomic<std::size_t> head_{0};
    std::size_t cached_head = 0;

    alignas(kCacheLine*2) std::atomic<std::size_t> tail_{0};
    std::size_t cached_tail = 0;
};
