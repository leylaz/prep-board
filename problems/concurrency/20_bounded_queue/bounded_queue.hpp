#pragma once

#include <condition_variable>
#include <cstddef>
#include <cstdint>
#include <mutex>
#include <stdexcept>

// A thread-safe FIFO queue with a fixed capacity, built on std::mutex and
// std::condition_variable. Any number of producers and consumers.
//
// Semantics (what the tests check):
//   - push blocks while the queue is full. pop blocks while it is empty.
//   - try_push and try_pop never block. They return false when full or empty.
//   - close() wakes every blocked thread. After close():
//       push and try_push return false and drop nothing already queued,
//       pop and try_pop keep returning items until the queue is empty, then return false.
//   - close() is idempotent.
//   - The constructor throws std::invalid_argument if capacity == 0.
template <typename T>
class BoundedQueue {
public:
    explicit BoundedQueue(std::size_t capacity) {
        (void)capacity;
        throw std::logic_error("not implemented");
    }

    BoundedQueue(const BoundedQueue&) = delete;
    BoundedQueue& operator=(const BoundedQueue&) = delete;

    // Returns false only if the queue is closed.
    bool push(T value) {
        (void)value;
        throw std::logic_error("not implemented");
    }

    // Returns false only if the queue is closed and empty.
    bool pop(T& out) {
        (void)out;
        throw std::logic_error("not implemented");
    }

    bool try_push(T value) {
        (void)value;
        throw std::logic_error("not implemented");
    }

    bool try_pop(T& out) {
        (void)out;
        throw std::logic_error("not implemented");
    }

    void close() { throw std::logic_error("not implemented"); }

    bool closed() const { throw std::logic_error("not implemented"); }
    std::size_t size() const { throw std::logic_error("not implemented"); }
    std::size_t capacity() const { throw std::logic_error("not implemented"); }

private:
    // TODO: your data members (a ring buffer of T, head and count, a mutex,
    // and condition variables for "not full" and "not empty").
};

// ---- False-sharing benchmark ------------------------------------------------

struct FalseSharingResult {
    double seconds = 0.0;      // wall time for all threads, from start signal to last join
    std::uint64_t total = 0;   // sum of every thread's final counter (must be threads × iterations)
};

// Start `threads` threads. Thread i increments its own counter `iterations` times.
//   padded == false: the counters are packed in one array of std::uint64_t, so up to 8
//                    share a 64 B line.
//   padded == true:  each counter is in its own alignas(64) struct.
// Each increment must really reach memory: use a relaxed std::atomic fetch_add, or a
// volatile store, so the compiler cannot keep the counter in a register.
// Implemented in false_sharing.cpp.
FalseSharingResult run_false_sharing(bool padded, unsigned threads, std::uint64_t iterations);
