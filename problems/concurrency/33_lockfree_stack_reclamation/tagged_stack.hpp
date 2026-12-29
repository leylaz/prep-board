#pragma once

#include <atomic>
#include <cstdint>
#include <stdexcept>

// ---- Part 2: tagged head over a fixed node pool -----------------------------

// A lock-free stack whose nodes come from a pool allocated once, in the constructor. Nodes
// are named by a 32-bit index into the pool instead of a pointer. The head packs an index
// and a 32-bit tag into one 64-bit atomic. A popped node goes to a free list, and a later
// push takes it from there, so nodes are recycled for as long as the stack lives.
//
// Any number of threads may call try_push and try_pop, so all of them share the free list
// as well as the stack. No locks, and no allocation after the constructor.
//
// Requirements on T: default constructible and movable, and moving a T does not throw.
template <typename T>
class TaggedStack {
    static_assert(std::atomic<std::uint64_t>::is_always_lock_free);

public:
    // The unpacked head, for the tests.
    struct Head {
        std::uint32_t index;
        std::uint32_t tag;
        friend bool operator==(const Head&, const Head&) = default;
    };

    // Allocates a pool of capacity nodes, all free. Throws std::invalid_argument if
    // capacity == 0 or capacity == UINT32_MAX (one index value has to mean "no node").
    explicit TaggedStack(std::uint32_t capacity) {
        (void)capacity;
        throw std::logic_error("not implemented");
    }

    // The caller makes sure that no thread is still using the stack.
    ~TaggedStack() {
        // TODO
    }

    TaggedStack(const TaggedStack&) = delete;
    TaggedStack& operator=(const TaggedStack&) = delete;

    // Returns false, without pushing value, if every node is in use.
    bool try_push(T value) {
        (void)value;
        throw std::logic_error("not implemented");
    }

    // Moves the most recently pushed value into out and returns true. Returns false if the
    // stack is empty, and leaves out alone.
    bool try_pop(T& out) {
        (void)out;
        throw std::logic_error("not implemented");
    }

    // The current head of the stack (not of the free list). Until the tag wraps, a head
    // that has been replaced never comes back with the same index and the same tag.
    Head head() const { throw std::logic_error("not implemented"); }

private:
    // TODO: your node type, packing helpers and data members.
};
