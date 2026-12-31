#pragma once

#include <atomic>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <stdexcept>
#include <utility>

// Many threads read an object in place, and one writer replaces it with a new copy (RCU:
// read, copy, update). The writer swaps one atomic pointer, waits until every reader that
// might still use the old copy is done (the grace period), and deletes the old copy.
//
// How the writer knows (epochs): there is a global epoch counter, and one slot per reader on
// its own cache line. read() writes the current epoch into its slot, loads the pointer, runs
// the callback and clears the slot. After the swap the writer moves the epoch on and waits
// for each slot until it is clear or shows the new epoch.
//
// - Exactly one thread calls update(), and not from inside a read() callback.
// - read() takes no lock and never retries.
// - The caller makes sure that every Reader is gone before the RcuCell is destroyed.
template <typename T, std::size_t MaxReaders = 16>
class RcuCell {
public:
    // One per reading thread. Holds a slot from attach() until it is destroyed.
    class Reader {
    public:
        Reader(Reader&&) = delete;
        ~Reader() {
            // TODO: give the slot back.
        }

        // Calls f(const T&) with the current object and returns what f returns. The object
        // stays alive until f is done, also if f throws. Don't nest read() calls on one
        // Reader, and don't keep the reference after f.
        template <typename F>
        auto read(F&& f) -> decltype(f(std::declval<const T&>())) {
            (void)f;
            throw std::logic_error("not implemented");
        }

    private:
        friend class RcuCell;
        Reader() = default;  // change this as you need
        // TODO: your data members.
    };

    explicit RcuCell(std::unique_ptr<const T> initial) {
        (void)initial;
        throw std::logic_error("not implemented");
    }

    // Deletes the current object.
    ~RcuCell() {
        // TODO
    }

    RcuCell(const RcuCell&) = delete;
    RcuCell& operator=(const RcuCell&) = delete;

    // Any thread. Takes a free slot. Throws std::runtime_error if all MaxReaders are taken.
    [[nodiscard]] Reader attach() { throw std::logic_error("not implemented"); }

    // Writer thread only. Makes next the current object, waits for the grace period and
    // deletes the old object before it returns. Readers that arrive after the swap get next,
    // and update() does not wait for them.
    void update(std::unique_ptr<const T> next) {
        (void)next;
        throw std::logic_error("not implemented");
    }

private:
    // TODO: your data members.
};
