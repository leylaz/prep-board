#include "slab_allocator.hpp"

#include <gtest/gtest.h>

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <memory>
#include <stdexcept>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>

static_assert(!std::is_copy_constructible_v<SlabAllocator>);
static_assert(!std::is_copy_assignable_v<SlabAllocator>);

namespace {

constexpr std::size_t kPayloads[] = {1, 8, 9, 16, 24, 100};
constexpr std::size_t kAlignments[] = {1, 8, 16, 64};

std::uintptr_t Addr(const void* p) { return reinterpret_cast<std::uintptr_t>(p); }

unsigned char Pattern(std::size_t i) { return static_cast<unsigned char>(i % 251 + 1); }

// Slot i gets Pattern(i) in every payload byte.
void Fill(const std::vector<void*>& slots, std::size_t payload) {
    for (std::size_t i = 0; i < slots.size(); ++i) std::memset(slots[i], Pattern(i), payload);
}

void ExpectFilled(const std::vector<void*>& slots, std::size_t payload) {
    for (std::size_t i = 0; i < slots.size(); ++i) {
        const auto* b = static_cast<const unsigned char*>(slots[i]);
        EXPECT_TRUE(std::all_of(b, b + payload, [i](unsigned char c) { return c == Pattern(i); }))
            << "slot " << i;
    }
}

std::vector<void*> AllocateN(SlabAllocator& a, std::size_t n) {
    std::vector<void*> slots(n);
    for (void*& p : slots) p = a.allocate();
    return slots;
}

// Non-null, aligned, and at least `payload` bytes apart (so also distinct).
void ExpectValidSlots(const std::vector<void*>& slots, std::size_t payload, std::size_t alignment) {
    std::vector<std::uintptr_t> addrs;
    for (void* p : slots) {
        ASSERT_NE(p, nullptr);
        ASSERT_EQ(Addr(p) % alignment, 0u);
        addrs.push_back(Addr(p));
    }
    std::sort(addrs.begin(), addrs.end());
    for (std::size_t i = 1; i < addrs.size(); ++i) ASSERT_GE(addrs[i] - addrs[i - 1], payload);
}

}  // namespace

// ---- 1. Core ---------------------------------------------------------------------

TEST(SlabCore, RejectsZeroPayload) {
    EXPECT_THROW(SlabAllocator(0, 8), std::invalid_argument);
}

TEST(SlabCore, RejectsAlignmentThatIsNotPowerOfTwo) {
    for (std::size_t alignment : {0, 3, 24, 48})
        EXPECT_THROW(SlabAllocator(64, alignment), std::invalid_argument) << alignment;
}

TEST(SlabCore, RejectsSlotLargerThanSlab) {
    EXPECT_THROW(SlabAllocator(8192, 8, 4096), std::invalid_argument);
    EXPECT_THROW(SlabAllocator(SIZE_MAX, 64), std::invalid_argument);
}

TEST(SlabCore, SlotsAreAlignedDisjointAndWritable) {
    for (std::size_t payload : kPayloads) {
        for (std::size_t alignment : kAlignments) {
            SCOPED_TRACE(testing::Message() << "payload " << payload << ", alignment " << alignment);
            SlabAllocator a(payload, alignment);
            const auto slots = AllocateN(a, 100);
            ASSERT_NO_FATAL_FAILURE(ExpectValidSlots(slots, payload, alignment));
            Fill(slots, payload);
            ExpectFilled(slots, payload);
            for (void* p : slots) EXPECT_TRUE(a.deallocate(p));
        }
    }
}

TEST(SlabCore, MostRecentlyFreedSlotIsReusedFirst) {
    for (std::size_t payload : kPayloads) {
        SCOPED_TRACE(testing::Message() << "payload " << payload);
        SlabAllocator a(payload, 8);
        const auto slots = AllocateN(a, 4);
        for (int i : {1, 3, 0}) ASSERT_TRUE(a.deallocate(slots[i]));
        for (int i : {0, 3, 1}) EXPECT_EQ(a.allocate(), slots[i]);
    }
}

// ---- 2. Growth -------------------------------------------------------------------

TEST(SlabGrowth, FillsAndReusesManySlabs) {
    constexpr std::size_t kPayload = 64, kAlignment = 16, kSlabBytes = 4096;
    constexpr std::size_t kSlots = 1000;  // 64,000 payload bytes, so at least 16 slabs
    SlabAllocator a(kPayload, kAlignment, kSlabBytes);

    for (int round = 1; round <= 2; ++round) {
        SCOPED_TRACE(testing::Message() << "round " << round);
        const auto slots = AllocateN(a, kSlots);
        ASSERT_NO_FATAL_FAILURE(ExpectValidSlots(slots, kPayload, kAlignment));
        Fill(slots, kPayload);
        ExpectFilled(slots, kPayload);
        for (void* p : slots) ASSERT_TRUE(a.deallocate(p));
    }
}

// ---- 3. Lifetime -----------------------------------------------------------------

namespace {

struct Tracked {
    Tracked(int& ctor_count, int& dtor_count, std::unique_ptr<int> v, std::string s)
        : dtors(dtor_count), value(std::move(v)), name(std::move(s)) {
        ++ctor_count;
    }
    ~Tracked() { ++dtors; }

    int& dtors;
    std::unique_ptr<int> value;
    std::string name;
};

struct ThrowsInConstructor {
    ThrowsInConstructor() { throw std::runtime_error("constructor failed"); }
};

}  // namespace

// The int& and unique_ptr arguments only compile if create forwards them.
TEST(SlabLifetime, CreateForwardsArgumentsAndDestroyRunsDestructorOnce) {
    int ctors = 0, dtors = 0;
    {
        SlabAllocator a(sizeof(Tracked), alignof(Tracked));
        Tracked* t = a.create<Tracked>(ctors, dtors, std::make_unique<int>(42), "ROB entry 0");
        ASSERT_NE(t, nullptr);
        EXPECT_EQ(ctors, 1);
        EXPECT_EQ(dtors, 0);
        EXPECT_EQ(*t->value, 42);
        EXPECT_EQ(t->name, "ROB entry 0");

        a.destroy(t);
        EXPECT_EQ(dtors, 1);
        EXPECT_EQ(a.allocate(), static_cast<void*>(t));  // destroy freed the slot
    }
    EXPECT_EQ(ctors, 1);
    EXPECT_EQ(dtors, 1);
}

TEST(SlabLifetime, ThrowingConstructorReturnsSlot) {
    SlabAllocator a(64, 16);
    void* p = a.allocate();
    ASSERT_TRUE(a.deallocate(p));

    // create takes p, the most recently freed slot, and must give it back.
    EXPECT_THROW(a.create<ThrowsInConstructor>(), std::runtime_error);
    EXPECT_FALSE(a.deallocate(p));
    EXPECT_EQ(a.allocate(), p);
    EXPECT_NE(a.allocate(), p);
}

// ---- 4. Checks -------------------------------------------------------------------

namespace {

// `live` holds the allocated slots, filled by Fill. Their contents must be intact, and
// new slots must not overlap them or each other.
void ExpectStillWorks(SlabAllocator& a, std::vector<void*> live, std::size_t payload,
                      std::size_t alignment) {
    ExpectFilled(live, payload);
    for (void* p : AllocateN(a, 100)) live.push_back(p);
    ASSERT_NO_FATAL_FAILURE(ExpectValidSlots(live, payload, alignment));
    Fill(live, payload);
    ExpectFilled(live, payload);
    for (void* p : live) EXPECT_TRUE(a.deallocate(p));
}

}  // namespace

TEST(SlabChecks, NullIsNoOp) {
    SlabAllocator a(64, 16);
    const auto live = AllocateN(a, 2);
    Fill(live, 64);
    EXPECT_TRUE(a.deallocate(nullptr));
    ExpectStillWorks(a, live, 64, 16);
}

TEST(SlabChecks, RejectsBackToBackDoubleFree) {
    SlabAllocator a(64, 16);
    const auto live = AllocateN(a, 2);
    Fill(live, 64);
    void* p = a.allocate();
    EXPECT_TRUE(a.deallocate(p));
    EXPECT_FALSE(a.deallocate(p));
    ExpectStillWorks(a, live, 64, 16);
}

TEST(SlabChecks, RejectsDoubleFreeWithOtherFreesInBetween) {
    SlabAllocator a(64, 16);
    const auto live = AllocateN(a, 2);
    Fill(live, 64);
    const auto freed = AllocateN(a, 3);
    for (void* p : freed) EXPECT_TRUE(a.deallocate(p));
    for (void* p : freed) EXPECT_FALSE(a.deallocate(p));
    ExpectStillWorks(a, live, 64, 16);
}

TEST(SlabChecks, RejectsPointerIntoMiddleOfSlot) {
    SlabAllocator a(64, 16);
    const auto live = AllocateN(a, 3);
    Fill(live, 64);
    for (std::size_t offset : {1, 8, 16, 32, 63})
        EXPECT_FALSE(a.deallocate(static_cast<std::byte*>(live[1]) + offset)) << offset;
    ExpectStillWorks(a, live, 64, 16);
}

TEST(SlabChecks, RejectsPointerNotFromAllocator) {
    SlabAllocator a(64, 16);
    const auto live = AllocateN(a, 2);
    Fill(live, 64);

    alignas(16) std::byte on_stack[64];
    EXPECT_FALSE(a.deallocate(on_stack));

    const auto on_heap = std::make_unique<std::byte[]>(64);
    EXPECT_FALSE(a.deallocate(on_heap.get()));

    SlabAllocator other(64, 16);
    void* p = other.allocate();
    EXPECT_FALSE(a.deallocate(p));
    EXPECT_TRUE(other.deallocate(p));

    ExpectStillWorks(a, live, 64, 16);
}

// A fresh slab hands out slots in increasing address order, so the slot after the last
// one is one stride further on.
TEST(SlabChecks, RejectsNextSlotThatWasNeverHandedOut) {
    SlabAllocator a(64, 16);
    const auto live = AllocateN(a, 2);
    Fill(live, 64);
    ASSERT_GT(Addr(live[1]), Addr(live[0]));
    const std::size_t stride = Addr(live[1]) - Addr(live[0]);
    EXPECT_FALSE(a.deallocate(static_cast<std::byte*>(live[1]) + stride));
    ExpectStillWorks(a, live, 64, 16);
}
