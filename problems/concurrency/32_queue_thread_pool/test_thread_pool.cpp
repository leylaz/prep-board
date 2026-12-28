#include "thread_pool.hpp"

#include <gtest/gtest.h>

#include <atomic>
#include <chrono>
#include <cstddef>
#include <cstdint>
#include <latch>
#include <memory>
#include <stdexcept>
#include <string>
#include <thread>
#include <type_traits>
#include <vector>

using namespace std::chrono_literals;

namespace {

// Give threads that are about to call push, pop or submit time to block there. No latch can
// signal "asleep inside the call". The pause only makes a bug more likely to show: a correct
// implementation passes whatever the timing.
void LetThreadsBlock() { std::this_thread::sleep_for(50ms); }

}  // namespace

// ==== Part 1: BoundedQueue ===================================================

TEST(BoundedQueue, RejectsZeroCapacity) {
    EXPECT_THROW(BoundedQueue<int>(0), std::invalid_argument);
}

TEST(BoundedQueue, FifoAcrossWraparound) {
    BoundedQueue<int> q(3);
    int next_in = 0, next_out = 0, x = -1;
    EXPECT_TRUE(q.push(next_in++));
    for (int round = 0; round < 10; ++round) {
        EXPECT_TRUE(q.push(next_in++));
        EXPECT_TRUE(q.push(next_in++));  // full
        for (int i = 0; i < 2; ++i) {
            ASSERT_TRUE(q.pop(x));
            ASSERT_EQ(x, next_out++);
        }
    }
    ASSERT_TRUE(q.pop(x));
    EXPECT_EQ(x, next_out);
}

TEST(BoundedQueue, MoveOnlyType) {
    BoundedQueue<std::unique_ptr<int>> q(2);
    EXPECT_TRUE(q.push(std::make_unique<int>(7)));
    EXPECT_TRUE(q.push(std::make_unique<int>(8)));
    std::unique_ptr<int> out;
    ASSERT_TRUE(q.pop(out));
    ASSERT_NE(out, nullptr);
    EXPECT_EQ(*out, 7);
    ASSERT_TRUE(q.pop(out));
    ASSERT_NE(out, nullptr);
    EXPECT_EQ(*out, 8);
}

TEST(BoundedQueue, PushBlocksWhenFull) {
    BoundedQueue<int> q(2);
    EXPECT_TRUE(q.push(1));
    EXPECT_TRUE(q.push(2));

    std::latch started{1};
    std::atomic<bool> space_made{false};
    bool accepted = false, returned_early = false;  // read after join
    std::thread producer([&] {
        started.count_down();
        accepted = q.push(3);
        returned_early = !space_made.load();
    });
    started.wait();
    LetThreadsBlock();
    space_made.store(true);
    int x = -1;
    EXPECT_TRUE(q.pop(x));
    EXPECT_EQ(x, 1);
    producer.join();
    EXPECT_FALSE(returned_early) << "push returned while the queue was still full";
    EXPECT_TRUE(accepted);

    q.close();  // so that a lost item fails the test instead of blocking it
    EXPECT_TRUE(q.pop(x));
    EXPECT_EQ(x, 2);
    EXPECT_TRUE(q.pop(x));
    EXPECT_EQ(x, 3);
}

TEST(BoundedQueue, PopBlocksWhenEmpty) {
    BoundedQueue<int> q(2);
    std::latch started{1};
    std::atomic<bool> item_sent{false};
    bool got_item = false, returned_early = false;  // read after join
    int x = -1;
    std::thread consumer([&] {
        started.count_down();
        got_item = q.pop(x);
        returned_early = !item_sent.load();
    });
    started.wait();
    LetThreadsBlock();
    item_sent.store(true);
    EXPECT_TRUE(q.push(5));
    consumer.join();
    EXPECT_FALSE(returned_early) << "pop returned while the queue was still empty";
    EXPECT_TRUE(got_item);
    EXPECT_EQ(x, 5);
}

TEST(BoundedQueue, CloseWakesBlockedProducers) {
    constexpr int kProducers = 4;
    BoundedQueue<int> q(1);
    EXPECT_TRUE(q.push(1));

    std::latch started{kProducers};
    std::atomic<int> rejected{0};
    std::vector<std::thread> producers;
    for (int i = 0; i < kProducers; ++i)
        producers.emplace_back([&] {
            started.count_down();
            if (!q.push(99)) rejected.fetch_add(1);
        });
    started.wait();
    LetThreadsBlock();
    q.close();
    for (auto& t : producers) t.join();
    EXPECT_EQ(rejected.load(), kProducers);

    int x = -1;
    EXPECT_TRUE(q.pop(x)) << "close must keep what was already queued";
    EXPECT_EQ(x, 1);
    EXPECT_FALSE(q.pop(x)) << "a rejected push must not queue its value";
}

TEST(BoundedQueue, CloseWakesBlockedConsumers) {
    constexpr int kConsumers = 4;
    BoundedQueue<int> q(4);
    std::latch started{kConsumers};
    std::atomic<int> returned_false{0};
    std::vector<std::thread> consumers;
    for (int i = 0; i < kConsumers; ++i)
        consumers.emplace_back([&] {
            int x = -1;
            started.count_down();
            if (!q.pop(x)) returned_false.fetch_add(1);
        });
    started.wait();
    LetThreadsBlock();
    q.close();
    for (auto& t : consumers) t.join();
    EXPECT_EQ(returned_false.load(), kConsumers);
}

TEST(BoundedQueue, CloseThenDrain) {
    BoundedQueue<std::string> q(4);
    EXPECT_TRUE(q.push("a"));
    EXPECT_TRUE(q.push("b"));
    EXPECT_TRUE(q.push("c"));
    q.close();
    q.close();  // idempotent
    EXPECT_FALSE(q.push("d")) << "there is space, but the queue is closed";

    std::string s;
    for (const char* expected : {"a", "b", "c"}) {
        ASSERT_TRUE(q.pop(s));
        EXPECT_EQ(s, expected);
    }
    EXPECT_FALSE(q.pop(s)) << "closed and empty: pop must return false, not block";
    EXPECT_FALSE(q.pop(s));
    EXPECT_FALSE(q.push("e")) << "draining must not reopen the queue";
}

TEST(BoundedQueue, FourProducersFourConsumersLoseAndDuplicateNothing) {
    constexpr std::uint64_t kProducers = 4, kConsumers = 4, kPerProducer = 50'000;
    BoundedQueue<std::uint64_t> q(16);  // small, so both sides block often

    // Item = producer * kPerProducer + i, so every value is unique.
    std::vector<std::vector<std::uint64_t>> got(kConsumers);
    std::atomic<std::uint64_t> rejected{0};
    std::vector<std::thread> producers, consumers;
    for (std::uint64_t p = 0; p < kProducers; ++p)
        producers.emplace_back([&, p] {
            for (std::uint64_t i = 0; i < kPerProducer; ++i)
                if (!q.push(p * kPerProducer + i)) rejected.fetch_add(1);
        });
    for (std::uint64_t c = 0; c < kConsumers; ++c)
        consumers.emplace_back([&, c] {
            std::uint64_t x = 0;
            while (q.pop(x)) got[c].push_back(x);
        });
    for (auto& t : producers) t.join();
    q.close();
    for (auto& t : consumers) t.join();
    EXPECT_EQ(rejected.load(), 0u) << "push failed on an open queue";

    std::vector<int> seen(kProducers * kPerProducer, 0);
    std::size_t total = 0;
    for (const auto& items : got) {
        // Within one consumer, items from one producer must stay in that producer's order.
        std::vector<std::int64_t> last(kProducers, -1);
        for (std::uint64_t x : items) {
            ASSERT_LT(x, seen.size());
            ASSERT_EQ(seen[x]++, 0) << "duplicate " << x;
            const auto i = static_cast<std::int64_t>(x % kPerProducer);
            ASSERT_GT(i, last[x / kPerProducer]) << "per-producer order broken";
            last[x / kPerProducer] = i;
        }
        total += items.size();
    }
    EXPECT_EQ(total, seen.size()) << "items lost";
}

// ==== Part 2: ThreadPool =====================================================

static_assert(!std::is_copy_constructible_v<ThreadPool> && !std::is_copy_assignable_v<ThreadPool>);
static_assert(!std::is_move_constructible_v<ThreadPool> && !std::is_move_assignable_v<ThreadPool>);

TEST(ThreadPool, RejectsZeroWorkersOrZeroCapacity) {
    EXPECT_THROW(ThreadPool(0, 8), std::invalid_argument);
    EXPECT_THROW(ThreadPool(2, 0), std::invalid_argument);
}

TEST(ThreadPool, EveryTaskRunsExactlyOnceWithManySubmitters) {
    constexpr std::size_t kSubmitters = 8, kPerSubmitter = 5'000;
    std::vector<std::atomic<int>> runs(kSubmitters * kPerSubmitter);
    std::atomic<int> rejected{0};
    ThreadPool pool(4, 16);
    std::vector<std::thread> submitters;
    for (std::size_t s = 0; s < kSubmitters; ++s)
        submitters.emplace_back([&, s] {
            for (std::size_t i = 0; i < kPerSubmitter; ++i)
                if (!pool.submit([&runs, id = s * kPerSubmitter + i] { runs[id].fetch_add(1); }))
                    rejected.fetch_add(1);
        });
    for (auto& t : submitters) t.join();
    pool.shutdown();
    EXPECT_EQ(rejected.load(), 0) << "submit failed before shutdown";
    for (std::size_t id = 0; id < runs.size(); ++id) ASSERT_EQ(runs[id].load(), 1) << "task " << id;
    EXPECT_EQ(pool.failed_tasks(), 0u);
}

TEST(ThreadPool, TasksRunInParallel) {
    constexpr int kWorkers = 4;
    // Every task waits until all 4 have started, so this finishes only if they overlap.
    std::latch all_running{kWorkers};
    std::atomic<int> finished{0};
    ThreadPool pool(kWorkers, 8);
    for (int i = 0; i < kWorkers; ++i)
        EXPECT_TRUE(pool.submit([&] {
            all_running.arrive_and_wait();
            finished.fetch_add(1);
        }));
    pool.shutdown();
    EXPECT_EQ(finished.load(), kWorkers);
}

TEST(ThreadPool, RunsTasksWithoutHoldingTheLock) {
    std::latch second_submitted{1};
    std::atomic<bool> nested_accepted{false}, nested_ran{false}, second_ran{false};
    ThreadPool pool(1, 2);
    // The only worker submits from inside a task, then stays busy until the main thread has
    // submitted too. The queue has space for both, so neither call may block.
    EXPECT_TRUE(pool.submit([&] {
        nested_accepted.store(pool.submit([&] { nested_ran.store(true); }));
        second_submitted.wait();
    }));
    EXPECT_TRUE(pool.submit([&] { second_ran.store(true); }));
    second_submitted.count_down();
    pool.shutdown();
    // Shutdown may start before the nested submit, which is then rejected.
    EXPECT_EQ(nested_accepted.load(), nested_ran.load());
    EXPECT_TRUE(second_ran.load());
}

TEST(ThreadPool, ShutdownRunsQueuedWork) {
    constexpr int kQueued = 8;
    std::latch worker_busy{1}, shutdown_started{1};
    std::atomic<int> accepted{0}, ran{0};
    ThreadPool pool(1, kQueued);
    // Hold the only worker until shutdown has started, so the queue is full at that point.
    EXPECT_TRUE(pool.submit([&] {
        worker_busy.count_down();
        shutdown_started.wait();
    }));
    worker_busy.wait();
    for (int i = 0; i < kQueued; ++i)
        if (pool.submit([&] { ran.fetch_add(1); })) accepted.fetch_add(1);
    EXPECT_EQ(accepted.load(), kQueued);

    // submit returns false only once shutdown has started.
    std::thread probe([&] {
        while (pool.submit([&] { ran.fetch_add(1); })) accepted.fetch_add(1);
        shutdown_started.count_down();
    });
    pool.shutdown();
    EXPECT_EQ(ran.load(), accepted.load()) << "shutdown returned before the queued tasks ran";
    probe.join();
}

TEST(ThreadPool, ShutdownReleasesBlockedSubmitters) {
    constexpr int kSubmitters = 4;
    std::latch worker_busy{1}, about_to_submit{kSubmitters}, all_returned{kSubmitters};
    std::atomic<bool> queued_ran{false};
    std::vector<std::atomic<int>> runs(kSubmitters);
    std::vector<int> accepted(kSubmitters, -1);  // each thread writes its own, read after join
    ThreadPool pool(1, 1);
    // The only worker stays busy until every submitter has returned, so no space can appear
    // in the queue. Only shutdown can release the submitters.
    EXPECT_TRUE(pool.submit([&] {
        worker_busy.count_down();
        all_returned.wait();
    }));
    worker_busy.wait();
    EXPECT_TRUE(pool.submit([&] { queued_ran.store(true); }));  // full now

    std::vector<std::thread> submitters;
    for (int s = 0; s < kSubmitters; ++s)
        submitters.emplace_back([&, s] {
            about_to_submit.count_down();
            accepted[s] = pool.submit([&runs, s] { runs[s].fetch_add(1); }) ? 1 : 0;
            all_returned.count_down();
        });
    about_to_submit.wait();
    LetThreadsBlock();
    pool.shutdown();
    for (auto& t : submitters) t.join();
    EXPECT_TRUE(queued_ran.load());
    for (int s = 0; s < kSubmitters; ++s)
        EXPECT_EQ(runs[s].load(), accepted[s]) << "submitter " << s << ": return value doesn't match whether the task ran";
}

TEST(ThreadPool, SubmitRacingWithShutdownReportsWhatRan) {
    constexpr int kRounds = 200;
    constexpr std::size_t kSubmitters = 4;
    for (int round = 0; round < kRounds; ++round) {
        // Submitter s numbers its tasks 1, 2, 3, ... and stops at the first rejection.
        std::vector<std::atomic<std::uint64_t>> ran(kSubmitters), ran_sum(kSubmitters);
        std::vector<std::uint64_t> accepted(kSubmitters, 0);
        std::latch all_submitting{kSubmitters};
        ThreadPool pool(2, 2);
        std::vector<std::thread> submitters;
        for (std::size_t s = 0; s < kSubmitters; ++s)
            submitters.emplace_back([&, s] {
                all_submitting.count_down();
                for (std::uint64_t id = 1;; ++id) {
                    const bool ok = pool.submit([&ran, &ran_sum, s, id] {
                        ran[s].fetch_add(1);
                        ran_sum[s].fetch_add(id);
                    });
                    if (!ok) break;
                    accepted[s] = id;
                }
            });
        all_submitting.wait();
        pool.shutdown();
        for (auto& t : submitters) t.join();
        for (std::size_t s = 0; s < kSubmitters; ++s) {
            ASSERT_EQ(ran[s].load(), accepted[s]) << "round " << round << ", submitter " << s;
            ASSERT_EQ(ran_sum[s].load(), accepted[s] * (accepted[s] + 1) / 2)
                << "round " << round << ", submitter " << s << ": the tasks that ran are not the accepted ones";
        }
    }
}

TEST(ThreadPool, SubmitAfterShutdownReturnsFalse) {
    std::atomic<int> ran{0};
    ThreadPool pool(2, 4);
    EXPECT_TRUE(pool.submit([&] { ran.fetch_add(1); }));
    pool.shutdown();
    EXPECT_EQ(ran.load(), 1);
    EXPECT_FALSE(pool.submit([&] { ran.fetch_add(1); }));
    EXPECT_EQ(ran.load(), 1);
}

TEST(ThreadPool, ThrowingTaskIsCountedAndLaterTasksRun) {
    std::atomic<int> ran{0};
    ThreadPool pool(1, 16);  // one worker, so it has to survive for the later tasks to run
    EXPECT_EQ(pool.failed_tasks(), 0u);
    EXPECT_TRUE(pool.submit([] { throw std::runtime_error("task failed"); }));
    EXPECT_TRUE(pool.submit([] { throw 42; }));  // not a std::exception
    for (int i = 0; i < 10; ++i) EXPECT_TRUE(pool.submit([&] { ran.fetch_add(1); }));
    pool.shutdown();
    EXPECT_EQ(ran.load(), 10);
    EXPECT_EQ(pool.failed_tasks(), 2u);
}

TEST(ThreadPool, CountsFailuresFromManyWorkers) {
    constexpr int kTasks = 4'000;
    std::atomic<int> ran{0};
    ThreadPool pool(4, 16);
    for (int i = 0; i < kTasks; ++i)
        EXPECT_TRUE(pool.submit([&ran, i] {
            if (i % 2) throw std::runtime_error("task failed");
            ran.fetch_add(1);
        }));
    pool.shutdown();
    EXPECT_EQ(ran.load(), kTasks / 2);
    EXPECT_EQ(pool.failed_tasks(), static_cast<std::size_t>(kTasks / 2));
}

TEST(ThreadPool, ShutdownTwice) {
    std::atomic<int> ran{0};
    ThreadPool pool(3, 4);
    for (int i = 0; i < 10; ++i) EXPECT_TRUE(pool.submit([&] { ran.fetch_add(1); }));
    pool.shutdown();
    pool.shutdown();
    EXPECT_EQ(ran.load(), 10);
    EXPECT_FALSE(pool.submit([&] { ran.fetch_add(1); }));
}

TEST(ThreadPool, DestructorShutsDown) {
    constexpr int kTasks = 100;
    std::atomic<int> ran{0};
    {
        ThreadPool pool(2, kTasks);
        for (int i = 0; i < kTasks; ++i) EXPECT_TRUE(pool.submit([&] { ran.fetch_add(1); }));
    }
    EXPECT_EQ(ran.load(), kTasks) << "the destructor must run the queued tasks";
}

TEST(ThreadPool, CreateDestroyCycles) {
    for (int i = 0; i < 200; ++i) {
        const int tasks = i % 7;  // some pools never get a task
        std::atomic<int> ran{0};
        {
            ThreadPool pool(1 + i % 4, 1 + i % 5);
            for (int t = 0; t < tasks; ++t) EXPECT_TRUE(pool.submit([&] { ran.fetch_add(1); }));
            if (i % 2) pool.shutdown();
        }
        ASSERT_EQ(ran.load(), tasks) << "cycle " << i;
    }
}
