#include "barrier.hpp"

#include <gtest/gtest.h>

#include <atomic>
#include <string>
#include <thread>
#include <vector>

namespace {

// Each episode has two phases, separated by barriers:
//   1. Each thread writes its own slot (plain, non-atomic int).
//   2. After the barrier, each thread reads every slot and expects the current episode.
// A second barrier keeps anyone from overwriting a slot while others still read it.
// If the barrier lets a thread through early, or lacks acquire/release ordering,
// reads see stale values (and TSan reports a data race).
template <class Barrier>
int run_stress(Barrier& barrier, unsigned num_threads, int episodes) {
    std::vector<int> slots(num_threads, -1);
    std::atomic<int> arrivals{0};
    std::atomic<int> errors{0};

    auto worker = [&](unsigned tid) {
        for (int e = 0; e < episodes; ++e) {
            slots[tid] = e;
            arrivals.fetch_add(1, std::memory_order_relaxed);
            barrier.arrive_and_wait(tid);

            if (arrivals.load(std::memory_order_relaxed) < (e + 1) * static_cast<int>(num_threads))
                errors.fetch_add(1, std::memory_order_relaxed);
            for (unsigned j = 0; j < num_threads; ++j)
                if (slots[j] != e) errors.fetch_add(1, std::memory_order_relaxed);

            barrier.arrive_and_wait(tid);
        }
    };

    std::vector<std::thread> threads;
    for (unsigned t = 0; t < num_threads; ++t) threads.emplace_back(worker, t);
    for (auto& th : threads) th.join();
    return errors.load();
}

constexpr int kEpisodes = 1000;

}  // namespace

static_assert(kCacheLine >= 64, "padding must cover at least one 64-byte line");

class CentralBarrierStress : public ::testing::TestWithParam<unsigned> {};

TEST_P(CentralBarrierStress, NoThreadPassesEarly) {
    const unsigned n = GetParam();
    CentralBarrier b(n);  // constructed before any thread starts
    EXPECT_EQ(run_stress(b, n, kEpisodes), 0);
}

INSTANTIATE_TEST_SUITE_P(Threads, CentralBarrierStress, ::testing::Values(1, 2, 4, 7, 8));

struct TreeParams {
    unsigned threads;
    unsigned fan_in;
};

class TreeBarrierStress : public ::testing::TestWithParam<TreeParams> {};

TEST_P(TreeBarrierStress, NoThreadPassesEarly) {
    const auto [n, fan_in] = GetParam();
    TreeBarrier b(n, fan_in);
    EXPECT_EQ(run_stress(b, n, kEpisodes), 0);
}

INSTANTIATE_TEST_SUITE_P(
    Shapes, TreeBarrierStress,
    ::testing::Values(TreeParams{1, 4}, TreeParams{2, 2}, TreeParams{4, 4}, TreeParams{7, 2},
                      TreeParams{8, 2}, TreeParams{8, 4}, TreeParams{5, 3}),
    [](const ::testing::TestParamInfo<TreeParams>& info) {
        return "T" + std::to_string(info.param.threads) + "_Fan" + std::to_string(info.param.fan_in);
    });
