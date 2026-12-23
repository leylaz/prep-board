#include "barriers.h"

#include <gtest/gtest.h>

#include <atomic>
#include <chrono>
#include <memory>
#include <string>
#include <thread>
#include <vector>

namespace {

struct Shape {
    barrier_kind kind;
    unsigned threads;
    unsigned fan_in;
};

std::string ShapeName(const ::testing::TestParamInfo<Shape>& info) {
    static const char* const names[] = {"Pthread", "Sense", "Tree", "Dissemination"};
    std::string s = std::string(names[info.param.kind]) + "_T" + std::to_string(info.param.threads);
    if (info.param.kind == BARRIER_TREE) s += "_Fan" + std::to_string(info.param.fan_in);
    return s;
}

// Fewer episodes at high thread counts: an 8-CPU machine running 128 threads
// has to yield through every episode.
int EpisodesFor(unsigned threads) { return threads <= 8 ? 2000 : threads <= 32 ? 400 : 150; }

template <class Fn>
void RunThreads(unsigned n, Fn fn) {
    std::vector<std::thread> threads;
    threads.reserve(n);
    for (unsigned t = 0; t < n; ++t) threads.emplace_back(fn, t);
    for (auto& th : threads) th.join();
}

struct BarrierDeleter {
    void operator()(barrier* b) const { barrier_destroy(b); }
};
using BarrierPtr = std::unique_ptr<barrier, BarrierDeleter>;

}  // namespace

class BarrierStress : public ::testing::TestWithParam<Shape> {};

// Each episode, every thread writes its own plain-int slot, waits, reads all slots and
// expects the current episode, then waits again so nobody overwrites a slot that is
// still being read. A barrier that releases early, or lacks release/acquire ordering,
// shows up as a stale read here (and as a data race under TSan).
TEST_P(BarrierStress, NoThreadPassesEarly) {
    const auto [kind, n, fan_in] = GetParam();
    BarrierPtr b(barrier_create(kind, n, fan_in));
    ASSERT_NE(b, nullptr) << "barrier_create not implemented or failed";
    const int episodes = EpisodesFor(n);

    std::vector<int> slots(n, -1);
    std::atomic<int> arrivals{0};
    std::atomic<int> errors{0};

    RunThreads(n, [&](unsigned tid) {
        for (int e = 0; e < episodes; ++e) {
            slots[tid] = e;
            arrivals.fetch_add(1, std::memory_order_relaxed);
            barrier_wait(b.get(), tid);

            if (arrivals.load(std::memory_order_relaxed) < (e + 1) * static_cast<int>(n))
                errors.fetch_add(1, std::memory_order_relaxed);
            for (unsigned j = 0; j < n; ++j)
                if (slots[j] != e) errors.fetch_add(1, std::memory_order_relaxed);

            barrier_wait(b.get(), tid);
        }
    });
    EXPECT_EQ(errors.load(), 0);
}

// One barrier per episode, nothing in between: a thread that leaves episode k
// immediately arrives at episode k+1 while slower threads are still leaving k.
// The count for k+1 must not mix with k.
TEST_P(BarrierStress, BackToBackEpisodes) {
    const auto [kind, n, fan_in] = GetParam();
    BarrierPtr b(barrier_create(kind, n, fan_in));
    ASSERT_NE(b, nullptr) << "barrier_create not implemented or failed";
    const int episodes = EpisodesFor(n);

    std::atomic<int> arrivals{0};
    std::atomic<int> errors{0};

    RunThreads(n, [&](unsigned tid) {
        for (int e = 0; e < episodes; ++e) {
            arrivals.fetch_add(1, std::memory_order_relaxed);
            barrier_wait(b.get(), tid);
            const int seen = arrivals.load(std::memory_order_relaxed);
            // Everyone has arrived at e, and nobody can be past arrival at e+1.
            if (seen < (e + 1) * static_cast<int>(n) || seen > (e + 2) * static_cast<int>(n))
                errors.fetch_add(1, std::memory_order_relaxed);
        }
    });
    EXPECT_EQ(errors.load(), 0);
}

// The highest tid sleeps before arriving. Nobody may leave before it sets its flag.
TEST_P(BarrierStress, WaitsForLateArriver) {
    const auto [kind, n, fan_in] = GetParam();
    BarrierPtr b(barrier_create(kind, n, fan_in));
    ASSERT_NE(b, nullptr) << "barrier_create not implemented or failed";

    std::atomic<bool> late_arrived{false};
    std::atomic<int> errors{0};

    RunThreads(n, [&](unsigned tid) {
        for (int e = 0; e < 3; ++e) {
            if (tid == n - 1) {
                std::this_thread::sleep_for(std::chrono::milliseconds(20));
                late_arrived.store(true, std::memory_order_relaxed);
            }
            barrier_wait(b.get(), tid);
            if (!late_arrived.load(std::memory_order_relaxed)) errors.fetch_add(1, std::memory_order_relaxed);
            barrier_wait(b.get(), tid);
            if (tid == n - 1) late_arrived.store(false, std::memory_order_relaxed);
            barrier_wait(b.get(), tid);
        }
    });
    EXPECT_EQ(errors.load(), 0);
}

static std::vector<Shape> AllShapes() {
    std::vector<Shape> v;
    const unsigned counts[] = {1, 2, 3, 7, 8, 32, 64, 128};
    for (barrier_kind k : {BARRIER_PTHREAD, BARRIER_SENSE, BARRIER_DISSEMINATION})
        for (unsigned n : counts) v.push_back({k, n, 2});
    // Tree: fan-ins that do and don't divide the thread count.
    for (unsigned n : counts)
        for (unsigned f : {2u, 3u, 4u, 8u}) v.push_back({BARRIER_TREE, n, f});
    return v;
}

INSTANTIATE_TEST_SUITE_P(Shapes, BarrierStress, ::testing::ValuesIn(AllShapes()), ShapeName);

TEST(BarrierApi, Names) {
    ASSERT_NE(barrier_name(BARRIER_PTHREAD), nullptr) << "barrier_name not implemented";
    EXPECT_STREQ(barrier_name(BARRIER_PTHREAD), "pthread");
    EXPECT_STREQ(barrier_name(BARRIER_SENSE), "sense");
    EXPECT_STREQ(barrier_name(BARRIER_TREE), "tree");
    EXPECT_STREQ(barrier_name(BARRIER_DISSEMINATION), "dissemination");
    EXPECT_EQ(barrier_name(BARRIER_KIND_COUNT), nullptr);
}

TEST(BarrierApi, RejectsBadArguments) {
    BarrierPtr ok(barrier_create(BARRIER_SENSE, 4, 2));
    ASSERT_NE(ok, nullptr) << "barrier_create not implemented or failed";
    EXPECT_EQ(barrier_create(BARRIER_SENSE, 0, 2), nullptr);
    EXPECT_EQ(barrier_create(BARRIER_SENSE, BARRIER_MAX_THREADS + 1, 2), nullptr);
    EXPECT_EQ(barrier_create(BARRIER_TREE, 8, 1), nullptr);
    EXPECT_EQ(barrier_create(BARRIER_TREE, 8, 0), nullptr);
    EXPECT_EQ(barrier_create(BARRIER_KIND_COUNT, 8, 2), nullptr);
    barrier_destroy(nullptr);  // must be a no-op
}

TEST(BarrierApi, MaxThreads) {
    for (int k = 0; k < BARRIER_KIND_COUNT; ++k) {
        BarrierPtr b(barrier_create(static_cast<barrier_kind>(k), BARRIER_MAX_THREADS, 4));
        EXPECT_NE(b, nullptr) << "kind " << k;
    }
}

class BarrierBench : public ::testing::TestWithParam<barrier_kind> {};

TEST_P(BarrierBench, ReturnsPositiveTime) {
    const double ns = barrier_bench_ns(GetParam(), 4, 2, 10, 100);
    EXPECT_GT(ns, 0.0) << "barrier_bench_ns not implemented or failed";
    EXPECT_LT(ns, 1e9) << "100 episodes of a 4-thread barrier should not take a second each";
}

TEST(BarrierBenchArgs, RejectsBadArguments) {
    ASSERT_GT(barrier_bench_ns(BARRIER_SENSE, 2, 2, 0, 10), 0.0) << "barrier_bench_ns not implemented or failed";
    EXPECT_LT(barrier_bench_ns(BARRIER_SENSE, 0, 2, 0, 10), 0.0);
    EXPECT_LT(barrier_bench_ns(BARRIER_SENSE, 4, 2, 0, 0), 0.0);
    EXPECT_LT(barrier_bench_ns(BARRIER_KIND_COUNT, 4, 2, 0, 10), 0.0);
}

static std::string KindName(const ::testing::TestParamInfo<barrier_kind>& info) {
    static const char* const names[] = {"Pthread", "Sense", "Tree", "Dissemination"};
    return names[info.param];
}

INSTANTIATE_TEST_SUITE_P(Kinds, BarrierBench,
                         ::testing::Values(BARRIER_PTHREAD, BARRIER_SENSE, BARRIER_TREE, BARRIER_DISSEMINATION),
                         KindName);
