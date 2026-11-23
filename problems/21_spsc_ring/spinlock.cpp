#include "spsc.hpp"

#include <stdexcept>

void Spinlock::lock() {
    throw std::logic_error("not implemented");
}

bool Spinlock::try_lock() {
    throw std::logic_error("not implemented");
}

void Spinlock::unlock() {
    throw std::logic_error("not implemented");
}
