#include "litmus.h"

#include <gtest/gtest.h>

#include <memory>

#if defined(__SANITIZE_THREAD__)
#define LITMUS_TSAN 1
#elif defined(__has_feature)
#if __has_feature(thread_sanitizer)
#define LITMUS_TSAN 1
#endif
#endif

namespace {

// TSan slows every atomic down by an order of magnitude.
#ifdef LITMUS_TSAN
constexpr long kIters = 20000;
#else
constexpr long kIters = 200000;
#endif

struct VarsDeleter {
    void operator()(litmus_vars* v) const { litmus_vars_destroy(v); }
};

// Run t0 then t1 (or t1 then t0) on this thread, so the result is fixed.
void RunInOrder(const litmus_test& t, bool t0_first, int r[2]) {
    std::unique_ptr<litmus_vars, VarsDeleter> v(litmus_vars_create());
    ASSERT_NE(v, nullptr);
    r[0] = r[1] = -1;
    if (t0_first) {
        t.t0(v.get(), r);
        t.t1(v.get(), r);
    } else {
        t.t1(v.get(), r);
        t.t0(v.get(), r);
    }
}

}  // namespace

// With no concurrency, each test must do what its program says.
TEST(LitmusPrograms, SequentialResults) {
    int r[2];
    RunInOrder(LITMUS_MP, true, r);
    EXPECT_EQ(r[0], 1) << "MP: t1 reads y after t0 wrote it";
    EXPECT_EQ(r[1], 1) << "MP: t1 reads x after t0 wrote it";
    RunInOrder(LITMUS_MP, false, r);
    EXPECT_EQ(r[0], 0);
    EXPECT_EQ(r[1], 0);

    RunInOrder(LITMUS_SB, true, r);
    EXPECT_EQ(r[0], 0) << "SB: t0 reads y before t1 writes it";
    EXPECT_EQ(r[1], 1) << "SB: t1 reads x after t0 wrote it";
    RunInOrder(LITMUS_SB, false, r);
    EXPECT_EQ(r[0], 1);
    EXPECT_EQ(r[1], 0);

    RunInOrder(LITMUS_LB, true, r);
    EXPECT_EQ(r[0], 0) << "LB: t0 reads x before t1 writes it";
    EXPECT_EQ(r[1], 1) << "LB: t1 reads y after t0 wrote it";
    RunInOrder(LITMUS_LB, false, r);
    EXPECT_EQ(r[0], 1);
    EXPECT_EQ(r[1], 0);
}

TEST(LitmusHarness, RejectsBadArguments) {
    long out[4];
    ASSERT_GE(litmus_run(&LITMUS_SB_RELAXED, 10, out), 0) << "litmus_run not implemented or failed";
    EXPECT_EQ(litmus_run(nullptr, 10, out), -1);
    EXPECT_EQ(litmus_run(&LITMUS_SB_RELAXED, 0, out), -1);
    EXPECT_EQ(litmus_run(&LITMUS_SB_RELAXED, 10, nullptr), -1);
}

TEST(LitmusHarness, CountsEveryIteration) {
    long out[4] = {-1, -1, -1, -1};
    const long bad = litmus_run(&LITMUS_SB_RELAXED, kIters, out);
    ASSERT_GE(bad, 0) << "litmus_run not implemented or failed";
    EXPECT_EQ(out[0] + out[1] + out[2] + out[3], kIters);
    EXPECT_EQ(bad, out[0]) << "SB's forbidden outcome is (0,0), bin 0";
}

// A harness that runs the two halves one after the other only ever sees one order.
// Both sequential orders must show up, so the threads really race.
TEST(LitmusHarness, BothThreadsGetToGoFirst) {
    long out[4] = {0, 0, 0, 0};
    ASSERT_GE(litmus_run(&LITMUS_SB, kIters, out), 0) << "litmus_run not implemented or failed";
    EXPECT_GT(out[1], 0) << "never saw t0 run entirely before t1";
    EXPECT_GT(out[2], 0) << "never saw t1 run entirely before t0";
}

// x86-TSO lets a load pass an older store to a different address (the store buffer),
// so relaxed SB shows (0,0) if the halves overlap closely. Arm allows it too.
TEST(LitmusHarness, ProvokesStoreBufferingOnRelaxedSB) {
#ifdef LITMUS_TSAN
    GTEST_SKIP() << "TSan serializes atomics, so the reordering can't show up";
#else
    long out[4] = {0, 0, 0, 0};
    const long bad = litmus_run(&LITMUS_SB_RELAXED, 5 * kIters, out);
    ASSERT_GE(bad, 0) << "litmus_run not implemented or failed";
    EXPECT_GT(bad, 0) << "no (0,0) in " << 5 * kIters
                      << " runs: the two halves don't overlap closely enough (see the README's harness tips)";
#endif
}

class YourOrders : public ::testing::TestWithParam<const litmus_test*> {};

TEST_P(YourOrders, ForbiddenOutcomeNeverAppears) {
    const litmus_test* t = GetParam();
    long out[4] = {0, 0, 0, 0};
    const long bad = litmus_run(t, kIters, out);
    ASSERT_GE(bad, 0) << "litmus_run not implemented or failed";
    EXPECT_EQ(bad, 0) << t->name << ": the memory orders allow (" << t->forbidden_r0 << "," << t->forbidden_r1 << ")";
    EXPECT_EQ(out[0] + out[1] + out[2] + out[3], kIters);
}

INSTANTIATE_TEST_SUITE_P(Tests, YourOrders, ::testing::Values(&LITMUS_MP, &LITMUS_SB, &LITMUS_LB),
                         [](const ::testing::TestParamInfo<const litmus_test*>& info) {
                             return std::string(info.param->name);
                         });
