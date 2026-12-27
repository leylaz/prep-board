#pragma once

#include <cstddef>
#include <stdexcept>
#include <cstdint>
#include <sys/mman.h>
#include <bit>
#include <algorithm>
#include <cassert>
#include <new>
#include <utility>
#include <unordered_map>
#include <vector>

// Hands out fixed-size slots from slabs of `slab_bytes` bytes. Not thread-safe.
class SlabAllocator {
public:
    // Every slot holds `payload_size` usable bytes, aligned to `alignment`.
    // Throws std::invalid_argument if payload_size is 0, alignment is not a power of 2,
    // or one slot can't fit in a slab.
    SlabAllocator(std::size_t payload_size, std::size_t alignment,
                  std::size_t slab_bytes = 64 * 1024);

    // Releases all memory. Does not run the destructors of objects that are still alive.
    ~SlabAllocator();

    SlabAllocator(const SlabAllocator&) = delete;
    SlabAllocator& operator=(const SlabAllocator&) = delete;

    // Returns a free slot. The most recently freed slot is reused first. A fresh slab
    // hands out its slots in increasing address order.
    void* allocate();

    // Frees the slot and returns true. Returns false and changes nothing if p is not a
    // currently allocated slot. nullptr is a no-op that returns true.
    bool deallocate(void* p);

    // Constructs a T in a slot, forwarding args. If the constructor throws, the slot is
    // returned and the exception propagates.
    // Requires sizeof(T) <= payload_size and alignof(T) <= alignment.
    template <typename T, typename... Args>
    T* create(Args&&... args) {
        assert(sizeof(T)  <= payload_size_ && "unsupported type");
        assert(alignof(T) <= alignment_ && "unsupported alignment");

        void* p_slot_raw = allocate();
        try {
            return new (p_slot_raw) T(std::forward<Args>(args)...);
        } catch (...) {
            deallocate(p_slot_raw);
            throw;
        }
    }

    // Destroys an object made by create<T> on this allocator and frees its slot.
    template <typename T>
    void destroy(T* p) {
        p->~T();
        deallocate(p);
    }

private:

    struct SlabRange { std::byte* p_first_slot; std::byte* p_slots_end; };

    std::unordered_map<uintptr_t, std::vector<SlabRange>> addr_range_map;

    struct Slot { struct Slot* p_next; };
    struct Slab { struct Slab* p_next; };

    /* free list */
    Slot* p_free_list_head = nullptr;
    Slab* p_slab_list_head = nullptr;

    /* slab maintainance */
    std::byte* p_slab_start = nullptr;
    std::byte* p_slab_end   = nullptr;

    std::size_t slab_size_;
    std::size_t payload_size_;
    std::size_t alignment_;
    std::size_t free_bit_pos;
    std::size_t addr_range_map_shift;

    /* the stride is the distance from the start of one slot to the next. the slot must have enough space to fit the larger of the the next pointer and payload, as well as the free bit. additionally, the slab allocator has a requirement for slot alignment, and p_next must be aligned to 8B as required by the ABI. if slot 0 meets the alignment requirements, then every slot after meets them too. */
    std::size_t stride_;
};
