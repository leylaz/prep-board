# 31 Slab allocator

## Problem

Implement `SlabAllocator` in C++20: an allocator for slots of one fixed size. It gets memory in slabs of `slab_bytes` bytes, hands out slots from them, and adds another slab when it runs out. It also constructs and destroys typed objects in its slots, and rejects invalid frees.

The interface is in `slab_allocator.hpp`. The private part of the class is yours to design.

## Contract

- `SlabAllocator(payload_size, alignment, slab_bytes = 64 * 1024)`
  - Every slot holds `payload_size` usable bytes, aligned to `alignment`.
  - Throws `std::invalid_argument` if `payload_size` is 0, `alignment` is not a power of 2, or one slot can't fit in a slab.
- `~SlabAllocator()` releases all memory. It does not run the destructors of objects that are still alive.
- `void* allocate()`
  - Returns a free slot. The most recently freed slot is reused first.
  - A fresh slab hands out its slots in increasing address order.
- `bool deallocate(void* p)`
  - Frees the slot and returns true.
  - Returns false and changes nothing if `p` is not a currently allocated slot.
  - `nullptr` is a no-op that returns true.
- `T* create<T>(args...)`
  - Constructs a `T` in a slot, forwarding the arguments.
  - If the constructor throws, the slot is returned and the exception propagates.
  - Requires `sizeof(T) <= payload_size` and `alignof(T) <= alignment`.
- `void destroy<T>(T* p)` destroys an object made by `create<T>` on the same allocator and frees its slot.
- The class is non-copyable and not thread-safe.

What `allocate` does when the system is out of memory is not specified or tested.

## Run

```
ctest --preset debug -L 31_slab_allocator
ctest --preset debug -R "31_slab_allocator.SlabCore"      # stage 1
ctest --preset debug -R "31_slab_allocator.SlabGrowth"    # stage 2
ctest --preset debug -R "31_slab_allocator.SlabLifetime"  # stage 3
ctest --preset debug -R "31_slab_allocator.SlabChecks"    # stage 4
cmake --preset asan && cmake --build --preset asan && ctest --preset asan -L 31_slab_allocator
```
