#pragma once

#include <atomic>
#include <mutex>
#include <stdexcept>

// Creates a T the first time someone asks for it, with double-checked locking: one atomic
// pointer and one mutex. Once the object exists, get() takes no lock.
//
// Who destroys the object: the Lazy owns it. ~Lazy() destroys it, or does nothing if it was
// never created. References from get() are dangling after that. The caller makes sure that no
// thread is still in get(), or still using the object, when the Lazy is destroyed.
//
// If T's constructor throws: get() lets the exception through to the thread that ran the
// constructor. Nothing is stored and the mutex is released, so the next get() (from any
// thread, including one that was already waiting) tries again.
//
// Requirements on T: default constructible. Its constructor doesn't call get() on the same
// Lazy. Mutex is a parameter so that the tests can watch it. It has lock() and unlock().
template <typename T, typename Mutex = std::mutex>
class Lazy {
public:
    Lazy() = default;

    ~Lazy() {
        // TODO
    }

    Lazy(const Lazy&) = delete;
    Lazy& operator=(const Lazy&) = delete;

    // Returns the one object, and creates it if needed. Any number of threads may call this
    // at the same time. All of them get the same, fully constructed object.
    T& get() { throw std::logic_error("not implemented"); }

private:
    // TODO: your data members.
};
