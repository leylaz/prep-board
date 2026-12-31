#pragma once

#include <atomic>
#include <cstdint>
#include <stdexcept>

#include "atomic128.hpp"

// Put this in a node, as a base class, so that DwcasStack can link it.
struct StackNode {
    std::atomic<StackNode*> next{nullptr};
};

// A lock-free free list: objects are pushed when they are free and popped when someone needs
// one. The head is a full 64-bit pointer plus a 64-bit tag, changed together with one 16-byte
// CAS (double-width CAS). The tag goes up on every change, which prevents ABA.
//
// The stack doesn't own the nodes and allocates nothing. Any number of threads may push and
// pop. The caller keeps the memory of every node that was ever pushed valid until no thread
// uses the stack any more, because a slow pop may still read next from a node that is gone.
//
// Requirements on Node: derives from StackNode.
template <typename Node>
class DwcasStack {
public:
    DwcasStack() = default;
    DwcasStack(const DwcasStack&) = delete;
    DwcasStack& operator=(const DwcasStack&) = delete;

    // The caller gives node up until it comes back from pop().
    void push(Node* node) {
        (void)node;
        throw std::logic_error("not implemented");
    }

    // Returns nullptr if the stack is empty.
    Node* pop() { throw std::logic_error("not implemented"); }

    // The tag of the current head. Every successful push or pop changes it by 1.
    std::uint64_t tag() { throw std::logic_error("not implemented"); }

private:
    // TODO: your data members.
};
