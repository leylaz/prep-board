#pragma once

#include <condition_variable>
#include <cstddef>
#include <functional>
#include <mutex>
#include <stdexcept>

// ---- Part 1: bounded blocking queue -----------------------------------------

// A thread-safe FIFO queue with a fixed capacity. Any number of producers and consumers.
// Built on one std::mutex and two std::condition_variables (not full, not empty).
// Blocked threads sleep. No busy waiting.
//
// Requirements on T: default constructible and movable, possibly move-only. Moving a T
// does not throw.
//
// The caller makes sure that no thread is still using the queue when it is destroyed.
template <typename T>
class BoundedQueue {
public:
    // Throws std::invalid_argument if capacity == 0.
    explicit BoundedQueue(std::size_t capacity) {
        (void)capacity;
        throw std::logic_error("not implemented");
    }

    BoundedQueue(const BoundedQueue&) = delete;
    BoundedQueue& operator=(const BoundedQueue&) = delete;

    // Blocks while the queue is full. Returns true if value was queued. Returns false,
    // without queueing value, once the queue is closed.
    bool push(T value) {
        (void)value;
        throw std::logic_error("not implemented");
    }

    // Blocks while the queue is empty and open. Returns true if an item was moved into
    // out. After close(), keeps returning items until the queue is empty, then returns
    // false. The value of out after a false return is not specified.
    bool pop(T& out) {
        (void)out;
        throw std::logic_error("not implemented");
    }

    // Closes the queue and wakes every thread blocked in push or pop. Items already
    // queued stay queued. Idempotent.
    void close() { throw std::logic_error("not implemented"); }

private:
    // TODO: your data members.
};

// ---- Part 2: thread pool ----------------------------------------------------

// A fixed number of worker threads that run tasks from one
// BoundedQueue<std::function<void()>>.
//
// Not specified or tested: an empty std::function passed to submit, and what the
// constructor does if the system can't start a thread.
class ThreadPool {
public:
    // Starts the workers. Throws std::invalid_argument if workers == 0 or
    // queue_capacity == 0.
    ThreadPool(std::size_t workers, std::size_t queue_capacity) {
        (void)workers;
        (void)queue_capacity;
        throw std::logic_error("not implemented");
    }

    // Calls shutdown().
    ~ThreadPool() {
        // TODO
    }

    // Not copyable or movable.
    ThreadPool(const ThreadPool&) = delete;
    ThreadPool& operator=(const ThreadPool&) = delete;

    // Blocks while the queue is full. Returns true if the task was accepted, and an
    // accepted task runs exactly once. Returns false once shutdown has started, and a
    // rejected task never runs. Any thread may call it, including a running task, and
    // calls may overlap with shutdown(). The caller makes sure that no call overlaps
    // with the destructor.
    //
    // Tasks run without the queue's lock held.
    bool submit(std::function<void()> task) {
        (void)task;
        throw std::logic_error("not implemented");
    }

    // Stops accepting tasks, runs everything already queued, and joins the workers.
    // Calling it again is safe. Only the thread that owns the pool calls it, never a task.
    void shutdown() { throw std::logic_error("not implemented"); }

    // How many tasks have thrown, whatever the type of the exception. A task that throws
    // stops neither its worker nor the process. Any thread may call this at any time. The
    // count is final once shutdown() has returned.
    std::size_t failed_tasks() const { throw std::logic_error("not implemented"); }

private:
    // TODO: your data members.
};
