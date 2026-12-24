#pragma once

#include <cstddef>
#include <stdexcept>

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
    T* create(Args&&... /*args*/) {
        throw std::logic_error("not implemented");
    }

    // Destroys an object made by create<T> on this allocator and frees its slot.
    template <typename T>
    void destroy(T* /*p*/) {
        throw std::logic_error("not implemented");
    }
};
