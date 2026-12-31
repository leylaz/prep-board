#pragma once

#include <atomic>
#include <cstddef>
#include <cstdint>
#include <stdexcept>
#include <type_traits>

// One writer thread publishes a struct, and any number of reader threads copy it (seqlock).
//
// The sequence number is even when the value is stable and odd while the writer is inside
// store(). A reader copies the value and keeps the copy only if the sequence number was even
// before and is unchanged after. Readers never write shared memory, so they can't delay the
// writer, and the writer never waits.
//
// - Exactly one thread calls store(). There is no CAS and no lock on the write side.
// - A reader copies while the writer may be writing, so a plain memcpy to or from the shared
//   copy is a data race. Keep the shared copy in 64-bit atomics.
// - Use atomic operations only, not std::atomic_thread_fence (ThreadSanitizer ignores fences).
//
// Requirements on T: trivially copyable and default constructible. sizeof(T) need not be a
// multiple of 8.
template <typename T>
class Seqlock {
    static_assert(std::is_trivially_copyable_v<T> && std::is_default_constructible_v<T>);

public:
    // The value starts as initial, with sequence number 0.
    explicit Seqlock(const T& initial = T{}) {
        (void)initial;
        throw std::logic_error("not implemented");
    }

    Seqlock(const Seqlock&) = delete;
    Seqlock& operator=(const Seqlock&) = delete;

    // Writer thread only. Never waits.
    void store(const T& value) {
        (void)value;
        throw std::logic_error("not implemented");
    }

    // Any thread. One attempt: returns false, and leaves out alone, if the writer got in the way.
    bool try_load(T& out) const {
        (void)out;
        throw std::logic_error("not implemented");
    }

    // Any thread. Retries until it has a value that one store() wrote in full.
    T load() const { throw std::logic_error("not implemented"); }

    // The current sequence number. Each store() adds 2.
    std::uint64_t sequence() const { throw std::logic_error("not implemented"); }

private:
    // TODO: your data members.
};
