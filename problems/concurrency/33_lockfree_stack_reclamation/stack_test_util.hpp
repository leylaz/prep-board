#pragma once

// Shared by the three test files. Nothing to implement here.

#include <gtest/gtest.h>

#include <atomic>
#include <chrono>
#include <cstddef>
#include <cstdint>
#include <exception>
#include <latch>
#include <mutex>
#include <string>
#include <thread>
#include <utility>
#include <vector>

// A value that counts how many of its kind are alive, and that carries a check word, so a
// stale or half-written value shows. The counters are relaxed on purpose: they must not
// order anything for the code under test.
class Tracked {
public:
    Tracked() : Tracked(0) {}
    explicit Tracked(std::uint64_t v) : value_(v), check_(~v) { Born(); }
    Tracked(const Tracked& o) : value_(o.value_), check_(o.check_) { Born(); }
    Tracked& operator=(const Tracked&) = default;
    ~Tracked() { live_.fetch_sub(1, std::memory_order_relaxed); }

    std::uint64_t value() const { return value_; }
    bool intact() const { return check_ == ~value_; }

    static long live() { return live_.load(std::memory_order_relaxed); }
    static long peak() { return peak_.load(std::memory_order_relaxed); }
    static void reset_peak() { peak_.store(live(), std::memory_order_relaxed); }

private:
    static void Born() {
        const long now = live_.fetch_add(1, std::memory_order_relaxed) + 1;
        long p = peak_.load(std::memory_order_relaxed);
        while (p < now && !peak_.compare_exchange_weak(p, now, std::memory_order_relaxed)) {
        }
    }

    static inline std::atomic<long> live_{0};
    static inline std::atomic<long> peak_{0};
    std::uint64_t value_;
    std::uint64_t check_;
};

// Runs threads that push and pop, and checks that every value comes out exactly once. An
// exception, a wrong value or the deadline stops every thread, so a stub or a broken stack
// fails the test. (A push or pop that never returns still runs into the CTest timeout.)
//
// make_worker() is called in each thread. What it returns has push(std::uint64_t) -> bool
// and pop(Tracked&) -> bool, and is destroyed before the thread ends.
class ExactlyOnce {
public:
    explicit ExactlyOnce(std::size_t total) : seen_(total) {}

    // Separate producers and consumers. Consumers stop when the producers have finished and
    // the stack is empty.
    template <typename MakeWorker>
    void RunProducersConsumers(unsigned producers, unsigned consumers, MakeWorker make_worker) {
        const std::size_t per_producer = seen_.size() / producers;
        ASSERT_EQ(per_producer * producers, seen_.size());
        std::atomic<unsigned> finished{0};
        Run(producers + consumers, [&](unsigned t) {
            if (t < producers) {
                Guarded([&] {
                    auto w = make_worker();
                    for (std::size_t i = 0; i < per_producer; ++i)
                        if (!Push(w, t * per_producer + i)) return;
                });
                finished.fetch_add(1);
                return;
            }
            Guarded([&] {
                auto w = make_worker();
                Tracked out;
                while (!Stopped()) {
                    const bool last_chance = finished.load() == producers;
                    if (w.pop(out)) {
                        Record(out);
                    } else if (last_chance) {
                        return;
                    } else {
                        std::this_thread::yield();
                    }
                }
            });
        });
    }

    // Every thread pushes one value and then pops one, over and over. The stack stays short,
    // so the same few nodes come and go all the time.
    template <typename MakeWorker>
    void RunPairs(unsigned nthreads, MakeWorker make_worker) {
        const std::size_t per_thread = seen_.size() / nthreads;
        ASSERT_EQ(per_thread * nthreads, seen_.size());
        Run(nthreads, [&](unsigned t) {
            Guarded([&] {
                auto w = make_worker();
                Tracked out;
                for (std::size_t i = 0; i < per_thread; ++i) {
                    if (!Push(w, t * per_thread + i)) return;
                    // At least one value is in the stack: this thread's, or one left by
                    // whoever popped it.
                    if (!w.pop(out)) return Fail("pop found the stack empty although a value was in it");
                    Record(out);
                    if (Stopped()) return;
                }
            });
        });
    }

    void Check() {
        ASSERT_EQ(error_, "");
        std::size_t lost = 0;
        for (auto& s : seen_) lost += s.load() == 0;
        EXPECT_EQ(lost, 0u) << "values were pushed but never popped";
    }

private:
    template <typename Body>
    void Run(unsigned nthreads, Body body) {
        deadline_ = std::chrono::steady_clock::now() + std::chrono::seconds(60);
        std::latch start{nthreads};
        std::vector<std::thread> threads;
        for (unsigned t = 0; t < nthreads; ++t)
            threads.emplace_back([&, t] {
                start.arrive_and_wait();
                body(t);
            });
        for (auto& th : threads) th.join();
    }

    template <typename Body>
    void Guarded(Body body) {
        try {
            body();
        } catch (const std::exception& e) {
            Fail(std::string("a thread threw: ") + e.what());
        }
    }

    template <typename Worker>
    bool Push(Worker& w, std::uint64_t v) {
        while (!w.push(v)) {
            if (Stopped()) return false;
            std::this_thread::yield();
        }
        return !Stopped();
    }

    void Record(const Tracked& t) {
        if (!t.intact() || t.value() >= seen_.size())
            Fail("popped a value that was never pushed (stale or torn)");
        else if (seen_[t.value()].fetch_add(1, std::memory_order_relaxed) != 0)
            Fail("value " + std::to_string(t.value()) + " was popped twice");
    }

    void Fail(const std::string& what) {
        std::lock_guard<std::mutex> g(m_);
        if (error_.empty()) error_ = what;
        stop_.store(true, std::memory_order_relaxed);
    }

    bool Stopped() {
        if (stop_.load(std::memory_order_relaxed)) return true;
        if (std::chrono::steady_clock::now() < deadline_) return false;
        Fail("no progress before the deadline");
        return true;
    }

    std::vector<std::atomic<unsigned>> seen_;
    std::atomic<bool> stop_{false};
    std::chrono::steady_clock::time_point deadline_;
    std::mutex m_;
    std::string error_;
};
