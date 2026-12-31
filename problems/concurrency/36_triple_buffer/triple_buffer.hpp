#pragma once

#include <atomic>
#include <cstddef>
#include <cstdint>
#include <stdexcept>

// One writer thread hands the latest value to one reader thread, and neither ever waits or
// retries (triple buffering).
//
// There are three buffers. The writer owns one, the reader owns one, and the third is in the
// middle. publish() swaps the writer's buffer with the middle one. update() swaps the
// reader's buffer with the middle one, if there is something new in it. Which buffer is in
// the middle, and whether it is new, fit in one atomic byte.
//
// The buffers hold plain T, and T may be any type (a std::vector for example), because no
// buffer ever belongs to two threads.
//
// Requirements on T: default constructible.
template <typename T>
class TripleBuffer {
public:
    // All three buffers hold T{}, and nothing is new.
    TripleBuffer() { throw std::logic_error("not implemented"); }

    TripleBuffer(const TripleBuffer&) = delete;
    TripleBuffer& operator=(const TripleBuffer&) = delete;

    // Writer thread only. The buffer to fill. It holds old data, not the last published value.
    T& write_buffer() { throw std::logic_error("not implemented"); }

    // Writer thread only. Publishes the write buffer. References from write_buffer() must not
    // be used after this. A value the reader has not picked up yet is replaced.
    void publish() { throw std::logic_error("not implemented"); }

    // Reader thread only. Moves to the newest published value and returns true, or returns
    // false and changes nothing if there is no new one since the last update().
    bool update() { throw std::logic_error("not implemented"); }

    // Reader thread only. Stays valid and unchanged until the next update().
    const T& read_buffer() const { throw std::logic_error("not implemented"); }

private:
    // TODO: your data members. Keep the buffers on separate cache lines.
};
