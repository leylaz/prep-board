#pragma once

#include <condition_variable>
#include <cstddef>
#include <functional>
#include <mutex>
#include <stdexcept>
#include <vector>
#include <utility>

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
    explicit BoundedQueue(std::size_t capacity) : capacity_(capacity) {
        if (!capacity) throw std::invalid_argument("capacity cannot be zero");
        buf_.resize(capacity);
    }

    BoundedQueue(const BoundedQueue&) = delete;
    BoundedQueue& operator=(const BoundedQueue&) = delete;

    bool buf_empty() { return tail_ == head_; }
    bool buf_full()  { return tail_ - head_ == capacity_; }

    // Blocks while the queue is full. Returns true if value was queued. Returns false,
    // without queueing value, once the queue is closed.
    bool push(T value) {
        std::unique_lock<std::mutex> lock(m_);
        not_full_.wait(lock, [&] { return (!buf_full() || closed_); } );

        if (closed_) return false;

        buf_[tail_++ % capacity_] = std::move(value);
        not_empty_.notify_one();

        return true;
    }

    // Blocks while the queue is empty and open. Returns true if an item was moved into
    // out. After close(), keeps returning items until the queue is empty, then returns
    // false. The value of out after a false return is not specified.
    bool pop(T& out) {
        std::unique_lock<std::mutex> lock(m_);
        not_empty_.wait(lock, [&] { return (!buf_empty() || closed_); } );

        if (closed_ && buf_empty()) return false;

        out = std::move(buf_[head_++ % capacity_]);
        not_full_.notify_one();

        return true;
    }

    // Closes the queue and wakes every thread blocked in push or pop. Items already
    // queued stay queued. Idempotent.
    void close() {
        std::unique_lock<std::mutex> lock(m_);
        closed_ = true;
        not_full_.notify_all();
        not_empty_.notify_all();
    }

private:
    // TODO: your data members.
    std::vector<T> buf_;
    std::size_t head_{0};
    std::size_t tail_{0};

    std::mutex m_;
    std::condition_variable not_full_;
    std::condition_variable not_empty_;
    std::size_t capacity_;
    bool closed_ = false;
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
    ThreadPool(std::size_t workers, std::size_t queue_capacity) : tasks_(queue_capacity) {
        if (!workers || !queue_capacity) throw std::invalid_argument("number of workers and capacity cannot be zero");

        workers_.reserve(workers);
        for (std::size_t i = 0; i < workers; i++) {
            workers_.emplace_back([this] {
                std::function<void()> task; // default constructed so its empty
                while (tasks_.pop(task)) {
                    try {
                        task();
                    } catch (...) {
                        failed_tasks_.fetch_add(1);
                    }
                }
            } );
        }
    }

    // Calls shutdown().
    ~ThreadPool() {
        shutdown();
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
        return std::move(tasks_.push(task));
    }

    // Stops accepting tasks, runs everything already queued, and joins the workers.
    // Calling it again is safe. Only the thread that owns the pool calls it, never a task.
    void shutdown() {
        tasks_.close();
        for (auto& t : workers_) {
            if (t.joinable())
                t.join();
        }
    }

    // How many tasks have thrown, whatever the type of the exception. A task that throws
    // stops neither its worker nor the process. Any thread may call this at any time. The
    // count is final once shutdown() has returned.
    std::size_t failed_tasks() const {
        return failed_tasks_.load();
    }

private:
    std::vector<std::thread> workers_;

    BoundedQueue<std::function<void()>> tasks_;

    std::atomic<size_t> failed_tasks_{0};
};
