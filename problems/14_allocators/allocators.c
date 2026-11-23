#include "allocators.h"

#include <stdatomic.h>
#include <stdint.h>
#include <stdlib.h>

/* ---- 1. aligned_malloc ---- */

void *aligned_malloc(size_t size, size_t align) {
    (void)size;
    (void)align;
    return NULL; /* not implemented */
}

void aligned_free(void *p) {
    (void)p;
}

/* ---- 2. Fixed-size pool ---- */

/* TODO: your fields. */
struct pool {
    size_t obj_size;
};

pool *pool_create(void *mem, size_t mem_size, size_t obj_size) {
    (void)mem;
    (void)mem_size;
    (void)obj_size;
    return NULL; /* not implemented */
}

void *pool_alloc(pool *p) {
    (void)p;
    return NULL; /* not implemented */
}

void pool_free(pool *p, void *obj) {
    (void)p;
    (void)obj;
}

size_t pool_capacity(const pool *p) {
    (void)p;
    return 0; /* not implemented */
}

size_t pool_available(const pool *p) {
    (void)p;
    return 0; /* not implemented */
}

/* ---- 3. Bump allocator ---- */

/* TODO: your fields. */
struct arena {
    size_t size;
};

arena *arena_create(void *mem, size_t mem_size) {
    (void)mem;
    (void)mem_size;
    return NULL; /* not implemented */
}

void *arena_alloc(arena *a, size_t size, size_t align) {
    (void)a;
    (void)size;
    (void)align;
    return NULL; /* not implemented */
}

size_t arena_mark(const arena *a) {
    (void)a;
    return 0; /* not implemented */
}

void arena_reset_to(arena *a, size_t mark) {
    (void)a;
    (void)mark;
}

size_t arena_used(const arena *a) {
    (void)a;
    return 0; /* not implemented */
}

/* ---- 4. Lock-free pool ---- */

/* TODO: your fields. Pad the head to its own cache line. */
struct lfpool {
    _Atomic uint64_t head; /* index + tag */
};

lfpool *lfpool_create(void *mem, size_t mem_size, size_t obj_size) {
    (void)mem;
    (void)mem_size;
    (void)obj_size;
    return NULL; /* not implemented */
}

void *lfpool_alloc(lfpool *p) {
    (void)p;
    return NULL; /* not implemented */
}

void lfpool_free(lfpool *p, void *obj) {
    (void)p;
    (void)obj;
}

size_t lfpool_capacity(const lfpool *p) {
    (void)p;
    return 0; /* not implemented */
}
