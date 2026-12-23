#ifndef MY_ALLOC_H
#define MY_ALLOC_H

/*
 * malloc, free and realloc over one static 1 MiB arena (C11).
 * Build these on top of heap.h. The static arena is just one more heap.
 */

#include <stddef.h>

#include "heap.h"

#ifdef __cplusplus
extern "C" {
#endif

/* Size of the static arena behind my_malloc. */
#define MY_ARENA_SIZE ((size_t)1 << 20)

/*
 * Same semantics as heap_malloc, heap_free and heap_realloc (see heap.h), against a
 * static, HEAP_ALIGN-aligned arena of MY_ARENA_SIZE bytes inside my_alloc.c.
 * The heap is set up on the first call, so there is no init function.
 * Every returned pointer is 16-byte aligned. When the arena cannot fit a request,
 * the result is NULL (no fallback to the system allocator).
 */
void *my_malloc(size_t size);
void my_free(void *p);
void *my_realloc(void *p, size_t size);

/* The heap behind my_malloc (set up on first use), so tests can call heap_check on it. */
heap *my_heap(void);

/* Throw away every allocation and start over with an empty arena. For tests. */
void my_reset(void);

#ifdef __cplusplus
}
#endif

#endif /* MY_ALLOC_H */
