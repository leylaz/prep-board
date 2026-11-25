#include "rwseq.h"

#include <gtest/gtest.h>

#include <atomic>
#include <chrono>
#include <memory>
#include <thread>
#include <vector>

using namespace std::chrono_literals;

namespace {

struct RwDeleter {
    void operator()(rwlock* l) const { rwlock_destroy(l); }
};
struct SeqDeleter {
    void operator()(seqlock* s) const { seqlock_destroy(s); }
};

}  // namespace

// ---- Reader-writer lock -------------------------------------------------------------

TEST(RwLock, CreateAndDestroy) {
    std::unique_ptr<rwlock, RwDeleter> l(rwlock_create());
    ASSERT_NE(l, nullptr) << "rwlock_create not implemented or failed";
    rwlock_destroy(nullptr);
}

// Readers and writers check who else is inside, and writers update a plain value
// that readers read twice: a reader inside during a write sees it change.
TEST(RwLock, ExclusionUnderLoad) {
    std::unique_ptr<rwlock, RwDeleter> l(rwlock_create());
    ASSERT_NE(l, nullptr) << "rwlock_create not implemented or failed";
    std::atomic<int> readers{0}, writers{0}, errors{0};
    long shared = 0;

    std::vector<std::thread> ts;
    for (int t = 0; t < 6; ++t) {
        ts.emplace_back([&, t] {
            for (int i = 0; i < 20000; ++i) {
                if (t < 2 && i % 4 == 0) {
                    rwlock_wrlock(l.get());
                    if (writers.fetch_add(1) != 0 || readers.load() != 0) errors.fetch_add(1);
                    shared = shared + 1;
                    writers.fetch_sub(1);
                    rwlock_wrunlock(l.get());
                } else {
                    rwlock_rdlock(l.get());
                    readers.fetch_add(1);
                    if (writers.load() != 0) errors.fetch_add(1);
                    const long a = shared;
                    const long b = shared;
                    if (a != b) errors.fetch_add(1);
                    readers.fetch_sub(1);
                    rwlock_rdunlock(l.get());
                }
            }
        });
    }
    for (auto& th : ts) th.join();
    EXPECT_EQ(errors.load(), 0);
    EXPECT_EQ(shared, 2 * 5000);
}

// Readers that hold the lock for 20 ms must overlap, or it's just a mutex.
TEST(RwLock, ReadersShare) {
    std::unique_ptr<rwlock, RwDeleter> l(rwlock_create());
    ASSERT_NE(l, nullptr) << "rwlock_create not implemented or failed";
    std::atomic<int> inside{0}, max_inside{0};
    std::vector<std::thread> ts;
    for (int t = 0; t < 4; ++t) {
        ts.emplace_back([&] {
            rwlock_rdlock(l.get());
            const int now = inside.fetch_add(1) + 1;
            int m = max_inside.load();
            while (now > m && !max_inside.compare_exchange_weak(m, now)) {
            }
            std::this_thread::sleep_for(20ms);
            inside.fetch_sub(1);
            rwlock_rdunlock(l.get());
        });
    }
    for (auto& th : ts) th.join();
    EXPECT_GE(max_inside.load(), 2);
}

// Four readers keep the lock read-held at all times, with overlapping holds.
// A writer must still get in soon after it starts waiting.
TEST(RwLock, WriterNotStarved) {
    std::unique_ptr<rwlock, RwDeleter> l(rwlock_create());
    ASSERT_NE(l, nullptr) << "rwlock_create not implemented or failed";
    std::atomic<bool> stop{false};
    std::vector<std::thread> readers;
    for (int t = 0; t < 4; ++t) {
        readers.emplace_back([&, t] {
            // Stop after 2 s regardless, so a reader-preferring lock fails instead of hanging.
            const auto give_up = std::chrono::steady_clock::now() + 2s;
            std::this_thread::sleep_for(std::chrono::microseconds(500 * t));  // stagger the holds
            while (!stop.load() && std::chrono::steady_clock::now() < give_up) {
                rwlock_rdlock(l.get());
                std::this_thread::sleep_for(2ms);
                rwlock_rdunlock(l.get());
            }
        });
    }
    std::this_thread::sleep_for(20ms);
    const auto start = std::chrono::steady_clock::now();
    rwlock_wrlock(l.get());
    const auto waited = std::chrono::steady_clock::now() - start;
    rwlock_wrunlock(l.get());
    stop.store(true);
    for (auto& th : readers) th.join();
    EXPECT_LT(waited, 500ms) << "the writer waited behind a stream of new readers";
}

// ---- Seqlock -----------------------------------------------------------------------

TEST(Seqlock, StartsAtZeroAndRoundTrips) {
    std::unique_ptr<seqlock, SeqDeleter> s(seqlock_create());
    ASSERT_NE(s, nullptr) << "seqlock_create not implemented or failed";
    uint64_t out[SEQLOCK_WORDS] = {9, 9, 9, 9};
    seqlock_read(s.get(), out);
    for (uint64_t w : out) EXPECT_EQ(w, 0u);
    const uint64_t in[SEQLOCK_WORDS] = {1, 2, 3, UINT64_MAX};
    seqlock_write(s.get(), in);
    seqlock_read(s.get(), out);
    for (int i = 0; i < SEQLOCK_WORDS; ++i) EXPECT_EQ(out[i], in[i]);
    seqlock_destroy(nullptr);
}

// One writer stores {k, ~k, k * 3, k + 7}. Readers must never see a mix of two
// writes, and k must never go backwards for a given reader.
TEST(Seqlock, ReadersSeeWholeSnapshotsInOrder) {
    std::unique_ptr<seqlock, SeqDeleter> s(seqlock_create());
    ASSERT_NE(s, nullptr) << "seqlock_create not implemented or failed";
    std::atomic<bool> done{false};
    std::atomic<int> torn{0}, backwards{0}, reads{0};

    std::vector<std::thread> readers;
    for (int t = 0; t < 4; ++t) {
        readers.emplace_back([&] {
            uint64_t last = 0;
            while (!done.load(std::memory_order_relaxed)) {
                uint64_t v[SEQLOCK_WORDS];
                seqlock_read(s.get(), v);
                const uint64_t k = v[0];
                if (v[1] != ~k && k != 0) torn.fetch_add(1);
                if (k != 0 && (v[2] != k * 3 || v[3] != k + 7)) torn.fetch_add(1);
                if (k < last) backwards.fetch_add(1);
                last = k;
                reads.fetch_add(1, std::memory_order_relaxed);
            }
        });
    }
    for (uint64_t k = 1; k <= 200000; ++k) {
        const uint64_t v[SEQLOCK_WORDS] = {k, ~k, k * 3, k + 7};
        seqlock_write(s.get(), v);
    }
    done.store(true);
    for (auto& th : readers) th.join();
    EXPECT_EQ(torn.load(), 0);
    EXPECT_EQ(backwards.load(), 0);
    EXPECT_GT(reads.load(), 0);
}

// Two writers race. Every snapshot must still come from one write in full.
TEST(Seqlock, ConcurrentWritersAreSerialized) {
    std::unique_ptr<seqlock, SeqDeleter> s(seqlock_create());
    ASSERT_NE(s, nullptr) << "seqlock_create not implemented or failed";
    std::atomic<bool> done{false};
    std::atomic<int> torn{0};

    std::thread reader([&] {
        while (!done.load(std::memory_order_relaxed)) {
            uint64_t v[SEQLOCK_WORDS];
            seqlock_read(s.get(), v);
            if (v[1] != v[0] || v[2] != v[0] || v[3] != v[0]) torn.fetch_add(1);
        }
    });
    std::vector<std::thread> writers;
    for (uint64_t w = 1; w <= 2; ++w) {
        writers.emplace_back([&, w] {
            for (uint64_t k = 0; k < 100000; ++k) {
                const uint64_t x = (w << 32) | k;
                const uint64_t v[SEQLOCK_WORDS] = {x, x, x, x};
                seqlock_write(s.get(), v);
            }
        });
    }
    for (auto& th : writers) th.join();
    done.store(true);
    reader.join();
    EXPECT_EQ(torn.load(), 0);
    uint64_t v[SEQLOCK_WORDS];
    seqlock_read(s.get(), v);
    EXPECT_EQ(v[0] & 0xFFFFFFFFu, 99999u) << "the last write of one of the writers must survive";
}
