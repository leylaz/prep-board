#ifndef ALLOCATORS_H
#define ALLOCATORS_H

/* Allocator questions that come up next to "implement malloc" (C11). */

#include <stddef.h>

#ifdef __cplusplus
extern "C" {
#endif

/* ---- 1. aligned_malloc on top of malloc ---------------------------------------
 * Return size bytes aligned to align (a power of two, any value >= 1), using only
 * malloc and free underneath. aligned_free(p) must release exactly what aligned_malloc
 * got from malloc. Returns NULL for align == 0 or not a power of two, or when
 * size + bookkeeping overflows size_t. aligned_free(NULL) is a no-op. */
void *aligned_malloc(size_t size, size_t align);
void aligned_free(void *p);

/* ---- 2. Fixed-size pool --------------------------------------------------------
 * Objects of one size carved from mem[0, mem_size). O(1) alloc and free through an
 * intrusive free list kept inside the free objects themselves. The struct pool
 * control block lives at the start of mem. Every object is aligned to 16 bytes.
 * pool_create returns NULL if mem is NULL, obj_size is 0, or not even one object fits.
 * Capacity must be at least (mem_size - 128) / round_up(max(obj_size, 8), 16).
 * pool_alloc returns NULL when the pool is empty. pool_free(p, NULL) is a no-op. */
typedef struct pool pool;
pool *pool_create(void *mem, size_t mem_size, size_t obj_size);
void *pool_alloc(pool *p);
void pool_free(pool *p, void *obj);
size_t pool_capacity(const pool *p);  /* total objects */
size_t pool_available(const pool *p); /* objects currently free */

/* ---- 3. Bump (arena) allocator with marks --------------------------------------
 * Allocation moves a pointer forward. There is no per-object free. arena_mark records
 * the current position and arena_reset_to frees everything allocated after that mark
 * in O(1). The struct arena control block lives at the start of mem.
 * arena_alloc returns NULL if the request (with alignment padding) doesn't fit, or if
 * align is 0 or not a power of two. arena_alloc(a, 0, align) returns a valid,
 * aligned, non-NULL pointer. arena_reset_to with a mark newer than the current
 * position is ignored. */
typedef struct arena arena;
arena *arena_create(void *mem, size_t mem_size);
void *arena_alloc(arena *a, size_t size, size_t align);
size_t arena_mark(const arena *a);
void arena_reset_to(arena *a, size_t mark);
size_t arena_used(const arena *a); /* bytes handed out so far, including alignment padding */

/* ---- 4. Lock-free fixed-size pool (Treiber stack) -------------------------------
 * Same contract as pool, but pool_alloc and pool_free may be called concurrently from
 * any number of threads without locks. The free list is a Treiber stack, and the head
 * must be protected against ABA. Hint: store a 32-bit object index plus a 32-bit
 * version tag in one 64-bit atomic, so a plain 64-bit CAS is enough.
 * Every access to an object's "next" link must be atomic (relaxed is enough), because
 * a popper may read the link of an object another thread has just taken. */
typedef struct lfpool lfpool;
lfpool *lfpool_create(void *mem, size_t mem_size, size_t obj_size);
void *lfpool_alloc(lfpool *p);
void lfpool_free(lfpool *p, void *obj);
size_t lfpool_capacity(const lfpool *p);

#ifdef __cplusplus
}
#endif

#endif /* ALLOCATORS_H */
