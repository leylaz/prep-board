#include "my_alloc.h"

/* TODO: a static, HEAP_ALIGN-aligned arena of MY_ARENA_SIZE bytes and the heap that lives in it. */

void *my_malloc(size_t size) {
    (void)size;
    return NULL; /* not implemented */
}

void my_free(void *p) {
    (void)p;
}

void *my_realloc(void *p, size_t size) {
    (void)p;
    (void)size;
    return NULL; /* not implemented */
}

heap *my_heap(void) {
    return NULL; /* not implemented */
}

void my_reset(void) {
}
