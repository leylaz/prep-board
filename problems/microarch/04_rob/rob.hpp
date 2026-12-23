#pragma once

#include <cstddef>
#include <cstdint>
#include <optional>
#include <vector>

// Fixed-size reorder buffer stored as a circular buffer.
// Entries are identified by their slot index in [0, capacity).
// The head is the oldest entry, and allocation happens at the tail.
class ReorderBuffer {
public:
    // Precondition: capacity >= 1.
    explicit ReorderBuffer(std::size_t capacity);

    // Allocates the next slot at the tail for an instruction with the given tag
    // (e.g. a sequence number). Returns the slot index, or std::nullopt if full.
    std::optional<std::size_t> allocate(std::uint64_t tag);

    // Marks the entry in slot index as complete (executed). Order doesn't matter.
    // Precondition: index holds a live entry.
    void complete(std::size_t index);

    // Retires up to `width` entries this cycle, in order from the head, stopping
    // at the first entry that isn't complete. Returns the retired tags, oldest first.
    std::vector<std::uint64_t> retire(std::size_t width);

    // Mispredict recovery: removes every entry younger than slot index.
    // The entry at index itself stays. Precondition: index holds a live entry.
    void flush_younger_than(std::size_t index);

    std::size_t size() const;
    std::size_t capacity() const;
    bool empty() const;
    bool full() const;

    // Slot index of the oldest live entry (meaningful only when not empty).
    std::size_t head() const;

private:
    // TODO: your data members.
};
