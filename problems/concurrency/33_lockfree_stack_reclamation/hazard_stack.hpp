#pragma once

#include <atomic>
#include <cstddef>
#include <stdexcept>

inline constexpr std::size_t kCacheLine = 64;

// ---- Part 3: hazard pointers ------------------------------------------------

// Safe memory reclamation for nodes allocated with new. The domain owns MaxThreads records.
// A record has one hazard slot, on its own cache line, and one list of retired nodes.
//
// A thread attaches to the domain before it uses it, and gets a Handle that owns one record.
// Only the thread that owns the handle uses it. Every thread's scan reads every slot.
//
// What happens to retired nodes that can't be freed yet:
//   - Thread exit: the Handle destructor clears the hazard slot, scans once, and gives the
//     record back. Nodes that another slot still holds stay in the record's list. The next
//     thread that gets the record inherits them.
//   - Domain destruction: every node left in any list is freed. The caller makes sure that
//     every handle is gone by then.
//
// Use atomic operations with memory orders, not std::atomic_thread_fence: ThreadSanitizer
// does not model fences.
template <typename Node, std::size_t MaxThreads = 16, std::size_t ScanThreshold = 2 * MaxThreads>
class HazardDomain {
    static_assert(MaxThreads > 0);
    static_assert(ScanThreshold > MaxThreads, "see the README question about the threshold");

public:
    class Handle {
    public:
        // Thread exit, as described above.
        ~Handle() {
            // TODO
        }

        // Not copyable or movable. attach() still returns one by value (guaranteed elision).
        Handle(const Handle&) = delete;
        Handle& operator=(const Handle&) = delete;

        // This thread's hazard slot. nullptr means that it protects nothing. The caller
        // picks the memory order of every access.
        std::atomic<Node*>& hazard() { throw std::logic_error("not implemented"); }

        // Takes ownership of a node that no new reader can reach. Calls scan() when the
        // retired list has grown to ScanThreshold nodes.
        void retire(Node* node) {
            (void)node;
            throw std::logic_error("not implemented");
        }

        // Deletes the nodes in this record's retired list that no hazard slot holds,
        // including this thread's own slot. Keeps the others. Returns how many it deleted.
        std::size_t scan() { throw std::logic_error("not implemented"); }

        // The length of this record's retired list.
        std::size_t retired_count() const { throw std::logic_error("not implemented"); }

    private:
        friend class HazardDomain;
        // TODO: your constructor and data members.
    };

    HazardDomain() = default;

    // Domain destruction, as described above.
    ~HazardDomain() {
        // TODO
    }

    HazardDomain(const HazardDomain&) = delete;
    HazardDomain& operator=(const HazardDomain&) = delete;

    // Claims a free record. Throws std::runtime_error if all MaxThreads are taken. Any
    // number of threads may attach and detach at the same time.
    Handle attach() { throw std::logic_error("not implemented"); }

private:
    // TODO: your record type and data members.
};

// The stack from Part 1, with popped nodes retired to a HazardDomain instead of leaked.
//
// Requirements on T: movable, and moving a T does not throw.
template <typename T, std::size_t MaxThreads = 16, std::size_t ScanThreshold = 2 * MaxThreads>
class HazardStack {
public:
    // As in Part 1, value lives exactly as long as the node, because the tests count live T
    // objects.
    struct Node {
        T value;
        // TODO: the rest of your node.
    };

    using Domain = HazardDomain<Node, MaxThreads, ScanThreshold>;
    using Handle = typename Domain::Handle;

    HazardStack() = default;

    // Frees every node, still in the stack or retired. The caller makes sure that every
    // handle is gone and that no thread is still using the stack.
    ~HazardStack() {
        // TODO
    }

    HazardStack(const HazardStack&) = delete;
    HazardStack& operator=(const HazardStack&) = delete;

    // Every thread that pops needs its own handle. Throws like HazardDomain::attach.
    Handle attach() { throw std::logic_error("not implemented"); }

    void push(T value) {
        (void)value;
        throw std::logic_error("not implemented");
    }

    // Moves the most recently pushed value into out, retires the node through h, and returns
    // true. Returns false if the stack is empty, and leaves out alone. Either way the hazard
    // slot of h is nullptr when it returns.
    bool try_pop(Handle& h, T& out) {
        (void)h;
        (void)out;
        throw std::logic_error("not implemented");
    }

    // For the tests: the top node, or nullptr. Called only while no other thread runs.
    Node* top_for_test() const { throw std::logic_error("not implemented"); }

private:
    // TODO: your data members.
};
