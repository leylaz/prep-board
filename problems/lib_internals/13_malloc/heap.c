#include "heap.h"

#include <stdint.h>
#include <string.h>

/* TODO: define struct heap and your block layout (header, optional footer, free-list links). */
struct heap {
    size_t size;
};

heap *heap_init(void *mem, size_t size) {
    (void)mem;
    (void)size;
    return NULL; /* not implemented */
}

void *heap_malloc(heap *h, size_t size) {
    (void)h;
    (void)size;
    return NULL; /* not implemented */
}

void heap_free(heap *h, void *p) {
    (void)h;
    (void)p;
}

void *heap_calloc(heap *h, size_t n, size_t size) {
    (void)h;
    (void)n;
    (void)size;
    return NULL; /* not implemented */
}

void *heap_realloc(heap *h, void *p, size_t size) {
    (void)h;
    (void)p;
    (void)size;
    return NULL; /* not implemented */
}

void *heap_aligned_alloc(heap *h, size_t align, size_t size) {
    (void)h;
    (void)align;
    (void)size;
    return NULL; /* not implemented */
}

size_t heap_usable_size(heap *h, void *p) {
    (void)h;
    (void)p;
    return 0; /* not implemented */
}

size_t heap_largest_free(heap *h) {
    (void)h;
    return 0; /* not implemented */
}

int heap_check(heap *h) {
    (void)h;
    return -1; /* not implemented */
}
