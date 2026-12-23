#include "perf_counters.h"

#include <gtest/gtest.h>

#include <cerrno>
#include <cstdint>
#include <cstring>
#include <fstream>
#include <string>
#include <unordered_set>
#include <vector>

namespace {

std::string Paranoid() {
    std::ifstream f("/proc/sys/kernel/perf_event_paranoid");
    std::string s;
    if (!(f >> s)) return "unknown";
    return s;
}

// Open the group, or skip the test if the machine does not allow counting.
// A stub that returns -ENOSYS must fail, not skip.
#define OPEN_OR_SKIP(g)                                                                              \
    do {                                                                                             \
        const int rc_ = counters_open(&(g));                                                         \
        if (rc_ == -EACCES || rc_ == -EPERM)                                                         \
            GTEST_SKIP() << "perf_event_open blocked (" << std::strerror(-rc_)                       \
                         << "), perf_event_paranoid = " << Paranoid()                                \
                         << ". Try: sudo sysctl kernel.perf_event_paranoid=2";                       \
        if (rc_ == -ENOENT || rc_ == -EOPNOTSUPP || rc_ == -ENODEV)                                  \
            GTEST_SKIP() << "no usable PMU here (" << std::strerror(-rc_) << "), e.g. a VM or WSL2"; \
        ASSERT_EQ(rc_, 0) << "counters_open: " << std::strerror(-rc_);                               \
    } while (0)

}  // namespace

// ---- Arithmetic (no counters needed) ----------------------------------------

TEST(Arithmetic, IpcAndMpki) {
    counter_values v{};
    v.cycles = 4'000'000;
    v.instructions = 9'000'000;
    EXPECT_NEAR(counters_ipc(&v), 2.25, 1e-12);
    EXPECT_NEAR(counters_mpki(13'500, 9'000'000), 1.5, 1e-12);
    v.cycles = 0;
    EXPECT_EQ(counters_ipc(&v), 0.0);
    EXPECT_EQ(counters_mpki(5, 0), 0.0);
}

// ---- Microbenchmarks (no counters needed) -----------------------------------

TEST(Microbench, ChaseIsOneCycleOverEveryLine) {
    const std::size_t bytes = 1 << 20;  // 16384 nodes
    chase_node* head = chase_build(bytes, 42);
    ASSERT_NE(head, nullptr) << "chase_build not implemented or failed";
    EXPECT_EQ(reinterpret_cast<std::uintptr_t>(head) % 64, 0u) << "nodes must be cache-line aligned";
    std::unordered_set<const chase_node*> seen;
    const chase_node* cur = head;
    for (std::size_t i = 0; i < bytes / 64; ++i) {
        ASSERT_TRUE(seen.insert(cur).second) << "node revisited after " << i << " steps";
        cur = cur->next;
    }
    EXPECT_EQ(cur, head) << "must return to the start after exactly bytes / 64 steps";
    EXPECT_EQ(chase_run(head, bytes / 64), head);
    EXPECT_EQ(chase_run(head, 1), head->next);
    chase_destroy(head);
}

TEST(Microbench, ChaseRejectsTinyBuffers) {
    EXPECT_EQ(chase_build(0, 1), nullptr);
    EXPECT_EQ(chase_build(63, 1), nullptr);
}

TEST(Microbench, StreamSum) {
    std::vector<std::uint64_t> a(100'003);
    for (std::size_t i = 0; i < a.size(); ++i) a[i] = 3 * i + 1;
    const std::uint64_t n = a.size();
    EXPECT_EQ(stream_sum(a.data(), a.size()), 3 * (n * (n - 1) / 2) + n);
    EXPECT_EQ(stream_sum(a.data(), 0), 0u);
}

// ---- Counters ---------------------------------------------------------------

TEST(Counters, OpenStartStopClose) {
    counter_group g;
    OPEN_OR_SKIP(g);
    for (int fd : g.fd) EXPECT_GE(fd, 0);
    ASSERT_EQ(counters_start(&g), 0);
    volatile std::uint64_t x = 0;
    for (int i = 0; i < 100'000; ++i) x = x + i;
    counter_values v{};
    ASSERT_EQ(counters_stop(&g, &v), 0);
    EXPECT_GT(v.instructions, 100'000u) << "the loop alone retires several instructions per iteration";
    EXPECT_GT(v.cycles, 0u);
    EXPECT_GT(v.time_enabled, 0u);
    EXPECT_LE(v.time_running, v.time_enabled);
    counters_close(&g);
    for (int fd : g.fd) EXPECT_EQ(fd, -1);
    counters_close(&g);  // twice is fine
}

TEST(Counters, StartResets) {
    counter_group g;
    OPEN_OR_SKIP(g);
    counter_values big{}, small{};
    ASSERT_EQ(counters_start(&g), 0);
    volatile std::uint64_t x = 0;
    for (int i = 0; i < 1'000'000; ++i) x = x + i;
    ASSERT_EQ(counters_stop(&g, &big), 0);
    ASSERT_EQ(counters_start(&g), 0);
    ASSERT_EQ(counters_stop(&g, &small), 0);
    EXPECT_LT(small.instructions, big.instructions / 100) << "counters_start must reset the counts";
    counters_close(&g);
}

TEST(Counters, PointerChaseHasLowerIpcThanStreaming) {
    counter_group g;
    OPEN_OR_SKIP(g);
    const std::size_t bytes = std::size_t{64} << 20;  // 64 MiB
    chase_node* list = chase_build(bytes, 7);
    ASSERT_NE(list, nullptr);
    std::vector<std::uint64_t> array(bytes / sizeof(std::uint64_t), 1);
    // Warm up: touch every page of both so page faults are not measured.
    (void)chase_run(list, bytes / 64);
    (void)stream_sum(array.data(), array.size());

    counter_values chase{}, stream{};
    ASSERT_EQ(counters_start(&g), 0);
    volatile chase_node* end = chase_run(list, 2'000'000);
    ASSERT_EQ(counters_stop(&g, &chase), 0);
    ASSERT_EQ(counters_start(&g), 0);
    volatile std::uint64_t sum = stream_sum(array.data(), array.size());
    ASSERT_EQ(counters_stop(&g, &stream), 0);
    (void)end;
    EXPECT_EQ(sum, array.size());

    const double ipc_chase = counters_ipc(&chase), ipc_stream = counters_ipc(&stream);
    RecordProperty("ipc_chase", std::to_string(ipc_chase));
    RecordProperty("ipc_stream", std::to_string(ipc_stream));
    EXPECT_LT(ipc_chase, ipc_stream);
    EXPECT_LT(ipc_chase, 0.5) << "each step waits for a DRAM access";
    EXPECT_GT(counters_mpki(chase.l1d_read_misses, chase.instructions),
              counters_mpki(stream.l1d_read_misses, stream.instructions));
    chase_destroy(list);
    counters_close(&g);
}
