#pragma once

#include <atomic>
#include <stdexcept>

// ---- Part 1: lock-free stack that leaks -------------------------------------

// A Treiber stack: a singly linked list whose head is one atomic pointer. push and try_pop
// change the head with compare_exchange. Any number of threads may call both.
//
// A popped node is deliberately not freed when it is popped. Every node, popped or not,
// stays allocated until the stack is destroyed, and the destructor frees them all.
//
// Requirements on T: movable, and moving a T does not throw.
//
// Give your node a plain member of type T that lives exactly as long as the node. The tests
// count live T objects to find out how many nodes are allocated.
template <typename T>
class LeakyStack {
public:
    LeakyStack() = default;

    // Frees every node ever pushed. The caller makes sure that no thread is still using the
    // stack.
    ~LeakyStack() {
        // TODO
    }

    LeakyStack(const LeakyStack&) = delete;
    LeakyStack& operator=(const LeakyStack&) = delete;

    void push(T value) {
        (void)value;
        throw std::logic_error("not implemented");
    }

    // Moves the most recently pushed value into out and returns true. Returns false if the
    // stack is empty, and leaves out alone.
    bool try_pop(T& out) {
        (void)out;
        throw std::logic_error("not implemented");
    }

private:
    // TODO: your node type and data members.
};
