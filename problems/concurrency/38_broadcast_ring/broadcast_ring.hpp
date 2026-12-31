#pragma once

#include <atomic>
#include <cstddef>
#include <cstdint>
#include <stdexcept>
#include <type_traits>

enum class Poll {
    kItem,    // out holds the next message
    kEmpty,   // the reader has everything that was published
    kLapped,  // the writer overwrote messages this reader had not read yet
};

// One writer thread publishes a stream of messages, and every reader gets all of them, as
// long as it keeps up (SPMC broadcast ring). The writer never waits: a reader that is more
// than Capacity messages behind loses the oldest ones, and is told so.
//
// Messages are numbered 0, 1, 2, ... Message n goes into slot n % Capacity. Each slot has its
// own sequence number, which tells a reader which message is in the slot and whether it is
// complete. That makes each slot a small seqlock. Each reader has a private cursor, so
// readers write nothing shared.
//
// - Exactly one thread calls publish().
// - Keep the payload in 64-bit atomics, and use no std::atomic_thread_fence, as in problem 35.
//
// Requirements on T: trivially copyable and default constructible.
template <typename T, std::size_t Capacity = 1024>
class BroadcastRing {
    static_assert(std::is_trivially_copyable_v<T> && std::is_default_constructible_v<T>);
    static_assert(Capacity >= 2 && (Capacity & (Capacity - 1)) == 0, "Capacity must be a power of two");

public:
    // One per reading thread. The ring must outlive it.
    class Reader {
    public:
        // Starts at the next message to be published, not at older ones.
        explicit Reader(const BroadcastRing& ring) {
            (void)ring;
            throw std::logic_error("not implemented");
        }

        // Never waits. out changes only when the result is kItem.
        // kLapped moves the cursor forward by at least 1, to the oldest message that is still
        // in the ring, and adds the number of messages it jumped over to skipped().
        Poll poll(T& out) {
            (void)out;
            throw std::logic_error("not implemented");
        }

        // How many messages this reader has lost so far.
        std::uint64_t skipped() const { throw std::logic_error("not implemented"); }

    private:
        // TODO: your data members.
    };

    BroadcastRing() { throw std::logic_error("not implemented"); }

    BroadcastRing(const BroadcastRing&) = delete;
    BroadcastRing& operator=(const BroadcastRing&) = delete;

    // Writer thread only. Never waits.
    void publish(const T& value) {
        (void)value;
        throw std::logic_error("not implemented");
    }

private:
    // TODO: your slot type and data members.
};
