#include "mem.h"

#include <stdint.h>

void *my_memcpy(void *dst, const void *src, size_t n) {
    (void)src;
    (void)n;
    return dst; /* not implemented */
}

void *my_memmove(void *dst, const void *src, size_t n) {
    (void)src;
    (void)n;
    return dst; /* not implemented */
}

void *my_memset(void *dst, int c, size_t n) {
    (void)c;
    (void)n;
    return dst; /* not implemented */
}

void *byte_memcpy(void *dst, const void *src, size_t n) {
    (void)src;
    (void)n;
    return dst; /* not implemented */
}
