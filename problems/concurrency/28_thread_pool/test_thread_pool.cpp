#include "thread_pool.h"

#include <gtest/gtest.h>

#include <atomic>
#include <chrono>
#include <condition_variable>
#include <mutex>
#include <thread>

using namespace std::chrono_literals;

namespace {

void Increment(void* arg) { static_cast<std::atomic<int>*>(arg)->fetch_add(1); }

// A task that blocks until the test opens the gate.
struct Gate {
    std::mutex m;
    std::condition_variable cv;
    bool open = false;
    std::atomic<int> entered{0};
    void Open() {
        std::lock_guard<std::mutex> g(m);
        open = true;
        cv.notify_all();
    }
    static void Wait(void* arg) {
        auto* gate = static_cast<Gate*>(arg);
        gate->entered.fetch_add(1);
        std::unique_lock<std::mutex> g(gate->m);
        gate->cv.wait(g, [&] { return gate->open; });
    }
    void WaitEntered(int n) {
        while (entered.load() < n) std::this_thread::sleep_for(1ms);
    }
};

}  // namespace

TEST(ThreadPool, RejectsBadArguments) {
    thread_pool* ok = tp_create(2, 8);
    ASSERT_NE(ok, nullptr) << "tp_create not implemented or failed";
    EXPECT_EQ(tp_submit(ok, nullptr, nullptr), -1);
    EXPECT_EQ(tp_destroy(ok, 1), 0u);
    EXPECT_EQ(tp_create(0, 8), nullptr);
    EXPECT_EQ(tp_create(2, 0), nullptr);
    EXPECT_EQ(tp_destroy(nullptr, 1), 0u);
}

TEST(ThreadPool, RunsEveryTask) {
    thread_pool* p = tp_create(4, 64);
    ASSERT_NE(p, nullptr) << "tp_create not implemented or failed";
    std::atomic<int> count{0};
    for (int i = 0; i < 20000; ++i) ASSERT_EQ(tp_submit(p, Increment, &count), 0);
    tp_wait_idle(p);
    EXPECT_EQ(count.load(), 20000);
    for (int i = 0; i < 100; ++i) ASSERT_EQ(tp_submit(p, Increment, &count), 0);
    tp_wait_idle(p);  // reusable after going idle
    EXPECT_EQ(count.load(), 20100);
    EXPECT_EQ(tp_destroy(p, 1), 0u);
}

TEST(ThreadPool, RunsInParallel) {
    thread_pool* p = tp_create(4, 8);
    ASSERT_NE(p, nullptr) << "tp_create not implemented or failed";
    auto sleeper = [](void*) { std::this_thread::sleep_for(100ms); };
    const auto start = std::chrono::steady_clock::now();
    for (int i = 0; i < 4; ++i) ASSERT_EQ(tp_submit(p, sleeper, nullptr), 0);
    tp_wait_idle(p);
    EXPECT_LT(std::chrono::steady_clock::now() - start, 300ms) << "4 workers ran 4 sleeps one at a time";
    tp_destroy(p, 1);
}

TEST(ThreadPool, SubmitBlocksWhenFull) {
    thread_pool* p = tp_create(1, 2);
    ASSERT_NE(p, nullptr) << "tp_create not implemented or failed";
    Gate gate;
    std::atomic<int> count{0};
    ASSERT_EQ(tp_submit(p, Gate::Wait, &gate), 0);
    gate.WaitEntered(1);  // the only worker is now busy
    ASSERT_EQ(tp_submit(p, Increment, &count), 0);
    ASSERT_EQ(tp_submit(p, Increment, &count), 0);  // queue is full now

    std::atomic<bool> third_returned{false};
    std::thread t([&] {
        tp_submit(p, Increment, &count);
        third_returned.store(true);
    });
    std::this_thread::sleep_for(50ms);
    EXPECT_FALSE(third_returned.load()) << "tp_submit must block while the queue is full";
    gate.Open();
    t.join();
    tp_wait_idle(p);
    EXPECT_EQ(count.load(), 3);
    tp_destroy(p, 1);
}

// Each task submits two children until depth 9: 1023 tasks in total. wait_idle
// must not return while a parent is still running and about to submit.
struct TreeCtx {
    thread_pool* pool;
    std::atomic<int> count{0};
};
struct TreeArg {
    TreeCtx* ctx;
    int depth;
};

static void TreeTask(void* a) {
    auto* arg = static_cast<TreeArg*>(a);
    arg->ctx->count.fetch_add(1);
    if (arg->depth < 9) {
        std::this_thread::sleep_for(std::chrono::microseconds(50));
        for (int c = 0; c < 2; ++c) tp_submit(arg->ctx->pool, TreeTask, new TreeArg{arg->ctx, arg->depth + 1});
    }
    delete arg;
}

TEST(ThreadPool, WaitIdleCoversTasksSubmittedByTasks) {
    TreeCtx ctx;
    ctx.pool = tp_create(4, 2048);
    ASSERT_NE(ctx.pool, nullptr) << "tp_create not implemented or failed";
    ASSERT_EQ(tp_submit(ctx.pool, TreeTask, new TreeArg{&ctx, 0}), 0);
    tp_wait_idle(ctx.pool);
    EXPECT_EQ(ctx.count.load(), 1023);
    tp_destroy(ctx.pool, 1);
}

TEST(ThreadPool, DestroyDrains) {
    thread_pool* p = tp_create(1, 256);
    ASSERT_NE(p, nullptr) << "tp_create not implemented or failed";
    std::atomic<int> count{0};
    for (int i = 0; i < 200; ++i) ASSERT_EQ(tp_submit(p, Increment, &count), 0);
    EXPECT_EQ(tp_destroy(p, 1), 0u);
    EXPECT_EQ(count.load(), 200);
}

TEST(ThreadPool, DestroyWithoutDrainDropsQueuedTasks) {
    thread_pool* p = tp_create(1, 16);
    ASSERT_NE(p, nullptr) << "tp_create not implemented or failed";
    Gate gate;
    std::atomic<int> count{0};
    ASSERT_EQ(tp_submit(p, Gate::Wait, &gate), 0);
    gate.WaitEntered(1);
    for (int i = 0; i < 10; ++i) ASSERT_EQ(tp_submit(p, Increment, &count), 0);

    std::atomic<size_t> dropped{999};
    std::thread destroyer([&] { dropped.store(tp_destroy(p, 0)); });
    std::this_thread::sleep_for(50ms);
    EXPECT_EQ(tp_submit(p, Increment, &count), -1) << "tp_submit must fail once tp_destroy has started";
    EXPECT_EQ(dropped.load(), 999u) << "tp_destroy must wait for the running task";
    gate.Open();
    destroyer.join();
    EXPECT_EQ(dropped.load(), 10u);
    EXPECT_EQ(count.load(), 0) << "queued tasks ran after tp_destroy(p, 0)";
}

TEST(ThreadPool, CreateDestroyCycles) {
    for (int i = 0; i < 200; ++i) {
        thread_pool* p = tp_create(1 + i % 4, 1 + i % 5);
        ASSERT_NE(p, nullptr) << "tp_create not implemented or failed";
        std::atomic<int> count{0};
        if (i % 2) {
            ASSERT_EQ(tp_submit(p, Increment, &count), 0);
        }
        tp_destroy(p, i % 3 != 0);
    }
}
