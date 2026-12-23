#pragma once

#include <atomic>
#include <cstddef>
#include <new>

// Cache-line size used for padding per-thread and per-node data.
#if defined(__cpp_lib_hardware_interference_size)
#  if defined(__GNUC__) && !defined(__clang__)
#    pragma GCC diagnostic push
#    pragma GCC diagnostic ignored "-Winterference-size"
#  endif
inline constexpr std::size_t kCacheLine = std::hardware_destructive_interference_size;
#  if defined(__GNUC__) && !defined(__clang__)
#    pragma GCC diagnostic pop
#  endif
#else
inline constexpr std::size_t kCacheLine = 128;  // Apple M-series line size, safe upper bound
#endif

// Every thread calls arrive_and_wait(tid) once per episode, with a distinct
// tid in [0, num_threads). No thread returns from episode k until all
// num_threads threads have arrived at episode k. Barriers are reusable.
// Use std::atomic with explicit memory orders, and pad per-thread data to kCacheLine.

// Centralized sense-reversing barrier: one shared counter and one shared sense flag.
class CentralBarrier {
public:
    explicit CentralBarrier(unsigned num_threads);
    void arrive_and_wait(unsigned tid);

private:
    // TODO: your data members.
};

// Combining-tree barrier: threads arrive in groups of `fan_in` at tree nodes.
// The last arriver at each node moves up, and the root releases everyone.
class TreeBarrier {
public:
    TreeBarrier(unsigned num_threads, unsigned fan_in = 4);
    void arrive_and_wait(unsigned tid);

private:
    // TODO: your data members.
};
