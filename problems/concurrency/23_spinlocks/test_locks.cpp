#include "cpu_relax.h"
#include "locks.h"

#include <gtest/gtest.h>

#include <atomic>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <memory>
#include <string>
#include <thread>
#include <vector>

namespace {

struct Shape {
    lock_kind kind;
    unsigned threads;
};

const char* const kNames[] = {"Tas", "TtasBackoff", "Ticket", "Mcs", "Pthread"};

std::string ShapeName(const ::testing::TestParamInfo<Shape>& info) {
    return std::string(kNames[info.param.kind]) + "_T" + std::to_string(info.param.threads);
}

std::string KindName(const ::testing::TestParamInfo<lock_kind>& info) { return kNames[info.param]; }

struct LockDeleter {
    void operator()(spinlock* l) const { lock_destroy(l); }
};
using LockPtr = std::unique_ptr<spinlock, LockDeleter>;

// Fewer acquisitions at high thread counts: 32 threads on an 8-CPU machine hand the
// lock to descheduled waiters, and FIFO locks pay for every one of those.
int OpsFor(unsigned threads) { return threads <= 8 ? 20000 : 2000; }

}  // namespace

class LockStress : public ::testing::TestWithParam<Shape> {};

// A plain (non-atomic) counter only adds up if critical sections never overlap.
// The occupancy counter catches overlap directly, and TSan flags the data race.
TEST_P(LockStress, MutualExclusion) {
    const auto [kind, n] = GetParam();
    LockPtr l(lock_create(kind));
    ASSERT_NE(l, nullptr) << "lock_create not implemented or failed";
    const int ops = OpsFor(n);

    long counter = 0;
    std::atomic<int> inside{0};
    std::atomic<int> overlaps{0};

    std::vector<std::thread> threads;
    for (unsigned t = 0; t < n; ++t) {
        threads.emplace_back([&] {
            lock_node node;
            for (int i = 0; i < ops; ++i) {
                lock_acquire(l.get(), &node);
                if (inside.fetch_add(1, std::memory_order_relaxed) != 0) overlaps.fetch_add(1);
                counter = counter + 1;
                inside.fetch_sub(1, std::memory_order_relaxed);
                lock_release(l.get(), &node);
            }
        });
    }
    for (auto& th : threads) th.join();
    EXPECT_EQ(overlaps.load(), 0);
    EXPECT_EQ(counter, static_cast<long>(ops) * n);
}

// MCS: a thread may use a different node for every acquisition, and a node may be
// reused as soon as lock_release returns.
TEST_P(LockStress, FreshNodeEachAcquisition) {
    const auto [kind, n] = GetParam();
    LockPtr l(lock_create(kind));
    ASSERT_NE(l, nullptr) << "lock_create not implemented or failed";
    const int ops = OpsFor(n) / 4;
    long counter = 0;

    std::vector<std::thread> threads;
    for (unsigned t = 0; t < n; ++t) {
        threads.emplace_back([&] {
            for (int i = 0; i < ops; ++i) {
                auto node = std::make_unique<lock_node>();
                lock_acquire(l.get(), node.get());
                counter = counter + 1;
                lock_release(l.get(), node.get());
            }
        });
    }
    for (auto& th : threads) th.join();
    EXPECT_EQ(counter, static_cast<long>(ops) * n);
}

static std::vector<Shape> AllShapes() {
    std::vector<Shape> v;
    for (int k = 0; k < LOCK_KIND_COUNT; ++k)
        for (unsigned n : {1u, 2u, 3u, 4u, 8u, 16u, 32u}) v.push_back({static_cast<lock_kind>(k), n});
    return v;
}

INSTANTIATE_TEST_SUITE_P(Shapes, LockStress, ::testing::ValuesIn(AllShapes()), ShapeName);

TEST(LockApi, Names) {
    ASSERT_NE(lock_name(LOCK_TAS), nullptr) << "lock_name not implemented";
    EXPECT_STREQ(lock_name(LOCK_TAS), "tas");
    EXPECT_STREQ(lock_name(LOCK_TTAS_BACKOFF), "ttas_backoff");
    EXPECT_STREQ(lock_name(LOCK_TICKET), "ticket");
    EXPECT_STREQ(lock_name(LOCK_MCS), "mcs");
    EXPECT_STREQ(lock_name(LOCK_PTHREAD), "pthread");
    EXPECT_EQ(lock_name(LOCK_KIND_COUNT), nullptr);
}

TEST(LockApi, RejectsBadKind) {
    LockPtr ok(lock_create(LOCK_TAS));
    ASSERT_NE(ok, nullptr) << "lock_create not implemented or failed";
    EXPECT_EQ(lock_create(LOCK_KIND_COUNT), nullptr);
    lock_destroy(nullptr);  // must be a no-op
}

TEST(LockApi, ReacquireAfterRelease) {
    for (int k = 0; k < LOCK_KIND_COUNT; ++k) {
        LockPtr l(lock_create(static_cast<lock_kind>(k)));
        ASSERT_NE(l, nullptr) << "kind " << k;
        lock_node node;
        for (int i = 0; i < 1000; ++i) {
            lock_acquire(l.get(), &node);
            lock_release(l.get(), &node);
        }
    }
}

class LockBench : public ::testing::TestWithParam<lock_kind> {};

TEST_P(LockBench, ReturnsPositiveThroughput) {
    const double r = lock_bench_ops_per_us(GetParam(), 4, 2000, 1);
    EXPECT_GT(r, 0.0) << "lock_bench_ops_per_us not implemented or failed";
}

INSTANTIATE_TEST_SUITE_P(Kinds, LockBench,
                         ::testing::Values(LOCK_TAS, LOCK_TTAS_BACKOFF, LOCK_TICKET, LOCK_MCS, LOCK_PTHREAD), KindName);

TEST(LockBenchArgs, RejectsBadArguments) {
    ASSERT_GT(lock_bench_ops_per_us(LOCK_TAS, 2, 100, 1), 0.0) << "lock_bench_ops_per_us not implemented or failed";
    EXPECT_LT(lock_bench_ops_per_us(LOCK_TAS, 0, 100, 1), 0.0);
    EXPECT_LT(lock_bench_ops_per_us(LOCK_TAS, 2, 0, 1), 0.0);
    EXPECT_LT(lock_bench_ops_per_us(LOCK_KIND_COUNT, 2, 100, 1), 0.0);
}

// ---- cpu_relax and the pause switch ---------------------------------------------------

#if defined(__linux__) && (defined(__x86_64__) || defined(__aarch64__))
// A function in a section of its own, so that the linker's __start_ and __stop_ symbols give
// the exact range of its machine code.
extern "C" {
__attribute__((noinline, used, section("relax_probe"))) void cpu_relax_probe(void) { cpu_relax(); }
extern const unsigned char __start_relax_probe[];
extern const unsigned char __stop_relax_probe[];
}

static bool ProbeContains(const void* code, std::size_t size) {
    for (const unsigned char* p = __start_relax_probe; p + size <= __stop_relax_probe; ++p)
        if (std::memcmp(p, code, size) == 0) return true;
    return false;
}

TEST(CpuRelax, EmitsASpinWaitInstruction) {
    cpu_relax_probe();  // must be harmless to execute
#if defined(__x86_64__)
    const unsigned char pause[] = {0xF3, 0x90};
    EXPECT_TRUE(ProbeContains(pause, sizeof pause)) << "no pause instruction in cpu_relax()";
#else
    const std::uint32_t accepted[] = {0xD503203F, 0xD5033FDF};  // the two usual choices
    EXPECT_TRUE(ProbeContains(&accepted[0], 4) || ProbeContains(&accepted[1], 4))
        << "no spin-wait instruction in cpu_relax()";
#endif
}
#endif

// Leaves the switch on, whatever the test does.
class LockPause : public ::testing::Test {
protected:
    void TearDown() override { lock_set_pause(1); }
};

TEST_F(LockPause, OnByDefaultAndSwitchable) {
    ASSERT_EQ(lock_pause_enabled(), 1) << "lock_pause_enabled not implemented, or pause is off by default";
    lock_set_pause(0);
    EXPECT_EQ(lock_pause_enabled(), 0);
    lock_set_pause(7);
    EXPECT_EQ(lock_pause_enabled(), 1);
}

TEST_F(LockPause, LocksStillWorkWithoutPause) {
    lock_set_pause(0);
    ASSERT_EQ(lock_pause_enabled(), 0) << "lock_set_pause not implemented";
    for (int k = 0; k < LOCK_KIND_COUNT; ++k)
        EXPECT_GT(lock_bench_ops_per_us(static_cast<lock_kind>(k), 4, 2000, 1), 0.0) << kNames[k];
}
