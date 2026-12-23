#include "atomics.hpp"

#include <gtest/gtest.h>

#include <atomic>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <random>
#include <thread>
#include <vector>

// ---- Atomics: they must do what their names say -----------------------------

TEST(Atomics, LoadsAndStores) {
    std::atomic<std::uint64_t> x{5};
    EXPECT_EQ(load_relaxed(x), 5u);
    EXPECT_EQ(load_acquire(x), 5u);
    store_release(x, 7);
    EXPECT_EQ(x.load(), 7u);
    store_seq_cst(x, 9);
    EXPECT_EQ(x.load(), 9u);
    fence_seq_cst();
}

TEST(Atomics, FetchAddReturnsOldValue) {
    std::atomic<std::uint64_t> x{40};
    EXPECT_EQ(fetch_add_seq_cst(x, 2), 40u);
    EXPECT_EQ(x.load(), 42u);
}

TEST(Atomics, FetchAddFromFourThreads) {
    std::atomic<std::uint64_t> x{0};
    std::vector<std::thread> ts;
    for (int t = 0; t < 4; ++t)
        ts.emplace_back([&] {
            for (int i = 0; i < 100'000; ++i) fetch_add_seq_cst(x, 1);
        });
    for (auto& t : ts) t.join();
    EXPECT_EQ(x.load(), 400'000u);
}

TEST(Atomics, CompareExchangeStrong) {
    std::atomic<std::uint64_t> x{10};
    std::uint64_t expected = 10;
    EXPECT_TRUE(cas_strong_seq_cst(x, expected, 11));
    EXPECT_EQ(x.load(), 11u);
    expected = 10;
    EXPECT_FALSE(cas_strong_seq_cst(x, expected, 12));
    EXPECT_EQ(expected, 11u) << "a failed CAS must report the current value";
    EXPECT_EQ(x.load(), 11u);
}

// ---- NEON against scalar ----------------------------------------------------

class SumLengths : public ::testing::TestWithParam<std::size_t> {};

TEST_P(SumLengths, NeonMatchesScalar) {
    const std::size_t n = GetParam();
    std::mt19937 rng(static_cast<unsigned>(n) + 1);
    std::uniform_real_distribution<float> dist(-1.0f, 1.0f);
    std::vector<float> a(n);
    double exact = 0.0, abs_sum = 0.0;
    for (auto& v : a) {
        v = dist(rng);
        exact += v;
        abs_sum += std::fabs(v);
    }
    const float s = sum_f32_scalar(a.data(), n);
    const float v = sum_f32_neon(a.data(), n);
    // Reassociation error is bounded by about n·eps·sum|a_i|. Allow 4x that, plus a floor.
    const double tol = 4.0 * static_cast<double>(n) * 1.2e-7 * abs_sum + 1e-6;
    EXPECT_NEAR(s, exact, tol) << "scalar sum is wrong";
    EXPECT_NEAR(v, s, tol) << "NEON and scalar sums differ (have_neon = " << have_neon() << ")";
}

INSTANTIATE_TEST_SUITE_P(Lengths, SumLengths, ::testing::Values(0, 1, 3, 16, 1001));

TEST(Sum, EmptyIsZero) {
    EXPECT_EQ(sum_f32_scalar(nullptr, 0), 0.0f);
    EXPECT_EQ(sum_f32_neon(nullptr, 0), 0.0f);
}

TEST(Sum, UnalignedStart) {
    // Start one float past a 16 B boundary: NEON loads (vld1q_f32) must not assume alignment.
    alignas(16) float buf[1 + 64];
    for (int i = 0; i < 65; ++i) buf[i] = static_cast<float>(i);
    const float expected = 64.0f * 65.0f / 2.0f;  // 1 + 2 + ... + 64
    EXPECT_EQ(sum_f32_scalar(buf + 1, 64), expected);
    EXPECT_EQ(sum_f32_neon(buf + 1, 64), expected) << "small integers are exact in float, in any order";
}
