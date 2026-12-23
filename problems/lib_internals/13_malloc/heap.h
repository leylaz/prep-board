#ifndef HEAP_H
#define HEAP_H

/* A general-purpose allocator over a caller-provided arena (C11). */

#include <stddef.h>

#ifdef __cplusplus
extern "C" {
#endif

/* Every pointer returned by heap_malloc, heap_calloc and heap_realloc is aligned to this. */
#define HEAP_ALIGN 16

/* Smallest arena heap_init accepts. */
#define HEAP_MIN_ARENA 4096

typedef struct heap heap; /* opaque: define it in heap.c and keep it inside the arena */

/*
 * Set up an empty heap in mem[0, size). All heap metadata, including struct heap
 * itself, must live inside that range. No system malloc, sbrk or mmap.
 * Returns NULL if mem is NULL, mem is not HEAP_ALIGN-aligned, or size < HEAP_MIN_ARENA.
 */
heap *heap_init(void *mem, size_t size);

/*
 * Standard C semantics, against heap h:
 * - heap_malloc(h, 0) returns NULL or a unique pointer that can be passed to heap_free.
 * - heap_malloc returns NULL when no free block fits, including for sizes near SIZE_MAX.
 * - heap_free(h, NULL) is a no-op.
 * - heap_calloc returns zeroed memory, and NULL if n * size overflows size_t.
 * - heap_realloc(h, NULL, n) acts as heap_malloc(h, n). heap_realloc(h, p, 0) frees p
 *   and returns NULL. On failure it returns NULL and p is left untouched.
 *   When the block right after p is free and the two together are big enough,
 *   heap_realloc must grow p in place and return p itself.
 * Freed neighbours must be coalesced, so that freeing every block restores the
 * initial heap_largest_free value.
 */
void *heap_malloc(heap *h, size_t size);
void heap_free(heap *h, void *p);
void *heap_calloc(heap *h, size_t n, size_t size);
void *heap_realloc(heap *h, void *p, size_t size);

/*
 * Like C11 aligned_alloc: align is a power of two (any value >= 1). Returns NULL for
 * align == 0 or not a power of two. The result can be passed to heap_free and heap_realloc.
 */
void *heap_aligned_alloc(heap *h, size_t align, size_t size);

/* Bytes the caller may use at p (>= the size requested). Like malloc_usable_size. */
size_t heap_usable_size(heap *h, void *p);

/* The largest n for which heap_malloc(h, n) would succeed right now. */
size_t heap_largest_free(heap *h);

/*
 * Heap consistency checker (as in CS:APP's mm_check). Walk every block and return 0
 * if the heap is consistent, or -1 at the first problem. Check at least:
 * - every block lies inside the arena, and block sizes are multiples of HEAP_ALIGN,
 * - header and footer agree (if you use footers),
 * - no two free blocks are adjacent (coalescing worked),
 * - every free block is on the free list exactly once, and the list holds nothing else.
 */
int heap_check(heap *h);

#ifdef __cplusplus
}
#endif

#endif /* HEAP_H */
