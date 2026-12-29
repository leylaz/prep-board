#include "lazy.hpp"

#include <gtest/gtest.h>

#include <atomic>
#include <chrono>
#include <cstdint>
#include <latch>
#include <memory>
#include <stdexcept>
#include <string>
#include <thread>
#include <vector>

using namespace std::chrono_literals;

namespace {

// Gives up after a while, so that a broken get() fails the test instead of blocking it.
template <typename Pred>
bool WaitFor(Pred pred, std::chrono::seconds limit = 10s) {
    const auto deadline = std::chrono::steady_clock::now() + limit;
    while (!pred()) {
        if (std::chrono::steady_clock::now() > deadline) return false;
        std::this_thread::yield();
    }
    return true;
}

// A mutex that counts the threads that have asked for it. If it can't be taken for a long
// time (for example because it was never released), lock() throws.
class WatchedMutex {
public:
    void lock() {
        asked.fetch_add(1);
        if (!WaitFor([&] { return m_.try_lock(); }, 20s)) throw std::runtime_error("the mutex was never released");
    }
    bool try_lock() {
        asked.fetch_add(1);
        return m_.try_lock();
    }
    void unlock() { m_.unlock(); }

    static inline std::atomic<int> asked{0};

private:
    std::mutex m_;
};

// Counts constructions and destructions. The first `throws` constructions fail.
struct Counted {
    Counted() {
        const int n = attempts.fetch_add(1);
        if (n < throws.load()) throw std::runtime_error("constructor failed");
        for (std::uint64_t i = 0; i < kWords; ++i) words[i] = i + 1;
        built.fetch_add(1);
    }
    ~Counted() { destroyed.fetch_add(1); }

    bool Complete() const {
        for (std::uint64_t i = 0; i < kWords; ++i)
            if (words[i] != i + 1) return false;
        return true;
    }

    static void Reset(int fail_first = 0) {
        attempts = built = destroyed = 0;
        throws = fail_first;
        WatchedMutex::asked = 0;
    }

    static constexpr std::uint64_t kWords = 32;
    std::uint64_t words[kWords] = {};  // plain on purpose: only get() may order them

    static inline std::atomic<int> attempts{0}, built{0}, destroyed{0}, throws{0};
};

// What one thread saw.
struct Seen {
    Counted* object = nullptr;
    bool complete = false;
    std::string error;
};

template <typename LazyT>
Seen CallGet(LazyT& lazy) {
    Seen s;
    try {
        Counted& c = lazy.get();
        s.object = &c;
        s.complete = c.Complete();
    } catch (const std::exception& e) {
        s.error = e.what();
    }
    return s;
}

template <typename LazyT>
std::vector<Seen> CallGetFromThreads(LazyT& lazy, int nthreads) {
    std::vector<Seen> seen(nthreads);
    std::latch start{nthreads};
    std::vector<std::thread> threads;
    for (int t = 0; t < nthreads; ++t)
        threads.emplace_back([&, t] {
            start.arrive_and_wait();
            seen[t] = CallGet(lazy);
        });
    for (auto& th : threads) th.join();
    return seen;
}

}  // namespace

TEST(Lazy, CreatesOnFirstGetOnly) {
    Counted::Reset();
    Lazy<Counted> lazy;
    EXPECT_EQ(Counted::attempts.load(), 0) << "nothing may be built before the first get()";
    Counted* first = &lazy.get();
    EXPECT_TRUE(first->Complete());
    for (int i = 0; i < 100; ++i) ASSERT_EQ(&lazy.get(), first);
    EXPECT_EQ(Counted::attempts.load(), 1);
}

TEST(Lazy, OwnsTheObject) {
    Counted::Reset();
    {
        Lazy<Counted> never_used;
        Lazy<Counted> used;
        used.get();
        EXPECT_EQ(Counted::destroyed.load(), 0);
    }
    EXPECT_EQ(Counted::built.load(), 1);
    EXPECT_EQ(Counted::destroyed.load(), 1);
}

TEST(Lazy, FastPathTakesNoLock) {
    Counted::Reset();
    Lazy<Counted, WatchedMutex> lazy;
    lazy.get();
    const int asked = WatchedMutex::asked.load();
    EXPECT_GE(asked, 1) << "the object must be created under the mutex";
    for (int i = 0; i < 1000; ++i) lazy.get();
    EXPECT_EQ(WatchedMutex::asked.load(), asked) << "get() took the lock although the object exists";
}

TEST(Lazy, ThrowingConstructorLetsTheNextGetRetry) {
    Counted::Reset(2);
    {
        Lazy<Counted, WatchedMutex> lazy;
        EXPECT_THROW(lazy.get(), std::runtime_error);
        EXPECT_THROW(lazy.get(), std::runtime_error);
        EXPECT_EQ(Counted::attempts.load(), 2);
        EXPECT_TRUE(lazy.get().Complete());
        EXPECT_TRUE(lazy.get().Complete());
        EXPECT_EQ(Counted::attempts.load(), 3);
    }
    EXPECT_EQ(Counted::built.load(), 1);
    EXPECT_EQ(Counted::destroyed.load(), 1);
}

TEST(LazyThreads, ManyThreadsGetOneObject) {
    for (int round = 0; round < 200; ++round) {
        Counted::Reset();
        {
            Lazy<Counted> lazy;
            const auto seen = CallGetFromThreads(lazy, 8);
            for (const Seen& s : seen) {
                ASSERT_EQ(s.error, "");
                ASSERT_EQ(s.object, seen[0].object);
                ASSERT_TRUE(s.complete) << "a thread saw a half-built object";
            }
            ASSERT_EQ(Counted::built.load(), 1) << "round " << round;
        }
        ASSERT_EQ(Counted::destroyed.load(), 1);
    }
}

// Forces the interesting interleaving: the first thread stays inside the constructor until
// the second one is waiting for the mutex.
TEST(LazyThreads, ThreadThatWaitedForTheMutexDoesNotBuildASecondObject) {
    static std::atomic<bool> in_constructor, second_is_waiting;
    static std::atomic<int> constructions;
    in_constructor = second_is_waiting = false;
    constructions = 0;
    WatchedMutex::asked = 0;
    struct Slow {
        Slow() {
            constructions.fetch_add(1);
            in_constructor = true;
            second_is_waiting = WaitFor([] { return WatchedMutex::asked.load() >= 2; });
        }
    };

    Lazy<Slow, WatchedMutex> lazy;
    Slow* objects[2] = {};
    std::string errors[2];
    const auto call = [&](int i) {
        try {
            objects[i] = &lazy.get();
        } catch (const std::exception& e) {
            errors[i] = e.what();
            in_constructor = true;  // let the second thread go ahead
        }
    };
    std::thread first(call, 0);
    std::thread second([&] {
        WaitFor([&] { return in_constructor.load(); });
        call(1);
    });
    first.join();
    second.join();
    ASSERT_EQ(errors[0], "");
    ASSERT_EQ(errors[1], "");
    EXPECT_TRUE(second_is_waiting.load()) << "the second thread never asked for the mutex";
    EXPECT_EQ(constructions.load(), 1) << "the second thread built its own object";
    EXPECT_EQ(objects[0], objects[1]);
}

// The second thread arrives when the object is already there. The flag is relaxed on
// purpose: it must not order anything, so get() alone has to make the object visible.
// ThreadSanitizer reports a race if it doesn't.
TEST(LazyThreads, LateThreadSeesAFullyBuiltObject) {
    for (int round = 0; round < 20; ++round) {
        Counted::Reset();
        Lazy<Counted> lazy;
        std::atomic<bool> created{false};
        Seen late;
        std::thread second([&] {
            while (!created.load(std::memory_order_relaxed)) std::this_thread::yield();
            late = CallGet(lazy);
        });
        const Seen early = CallGet(lazy);
        created.store(true, std::memory_order_relaxed);
        second.join();
        ASSERT_EQ(early.error, "");
        ASSERT_EQ(late.error, "");
        ASSERT_EQ(late.object, early.object);
        ASSERT_TRUE(late.complete);
        ASSERT_EQ(Counted::attempts.load(), 1);
    }
}

TEST(LazyThreads, FailedConstructionsReachOneThreadEach) {
    for (int round = 0; round < 100; ++round) {
        Counted::Reset(3);
        {
            Lazy<Counted, WatchedMutex> lazy;
            int failed = 0;
            for (const Seen& s : CallGetFromThreads(lazy, 8)) {
                if (!s.error.empty()) {
                    ASSERT_EQ(s.error, "constructor failed");
                    ++failed;
                } else {
                    ASSERT_TRUE(s.complete);
                }
            }
            ASSERT_EQ(failed, 3);
            ASSERT_EQ(Counted::built.load(), 1);
            ASSERT_TRUE(CallGet(lazy).complete);
        }
        ASSERT_EQ(Counted::destroyed.load(), 1);
    }
}
