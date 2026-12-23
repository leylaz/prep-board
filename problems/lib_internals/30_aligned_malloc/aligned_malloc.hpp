#pragma once

#include <cstddef>

// Aligned allocation built only on std::malloc and std::free. No std::aligned_alloc,
// posix_memalign, memalign, _aligned_malloc, aligned operator new, or any other
// platform aligned-allocation API.

// Returns a pointer to at least `size` bytes, aligned to `alignment`.
// `alignment` is a power of 2 (any value >= 1, including values below sizeof(void*)
// and alignof(std::max_align_t)). Returns nullptr on failure, including when the
// size passed to malloc would overflow std::size_t.
// size == 0 returns a non-null pointer that must still be passed to aligned_free.
void* aligned_malloc(std::size_t size, std::size_t alignment);

// Frees a pointer previously returned by aligned_malloc. It receives only the aligned
// pointer, not the pointer malloc returned. aligned_free(nullptr) is a no-op.
void aligned_free(void* p);
