#pragma once

#include <atomic>
#include <cstddef>
#include <cstdint>
#include <stdexcept>

// A bounded queue for many producers and many consumers, without locks (MPMC queue, after
// Dmitry Vyukov's design with one sequence number per slot).
//
// Two free-running counters say where the next push and the next pop go, on separate cache
// lines. A thread claims a position with a CAS on the counter. The slot's sequence number
// says whether the slot is ready for that position:
//   sequence == pos      free, a push at pos may take it
//   sequence == pos + 1  full, a pop at pos may take it
// The CAS only claims the slot. The store of the sequence number hands the value over.
//
// - try_push and try_pop never block. They may loop if another thread wins the CAS.
// - Slots hold plain T.
//
// Requirements on T: default constructible and movable, and moving a T does not throw.
template <typename T>
class MpmcQueue {
public:
    // Throws std::invalid_argument unless capacity is a power of two and at least 2.
    explicit MpmcQueue(std::size_t capacity) {
        (void)capacity;
        throw std::logic_error("not implemented");
    }

    MpmcQueue(const MpmcQueue&) = delete;
    MpmcQueue& operator=(const MpmcQueue&) = delete;

    // Returns false if the queue is full.
    bool try_push(T value) {
        (void)value;
        throw std::logic_error("not implemented");
    }

    // Returns false, and leaves out alone, if the queue is empty.
    bool try_pop(T& out) {
        (void)out;
        throw std::logic_error("not implemented");
    }

private:
    // TODO: your slot type and data members.
};
