#ifndef MEM_H
#define MEM_H

/* memcpy, memmove and memset from scratch (C11). */

#include <stddef.h>

#ifdef __cplusplus
extern "C" {
#endif

/*
 * Same contracts as the C library functions:
 * - my_memcpy: dst and src must not overlap. Returns dst.
 * - my_memmove: dst and src may overlap in either direction. Returns dst.
 * - my_memset: fills n bytes with (unsigned char)c. Returns dst.
 * n == 0 is valid and touches nothing.
 *
 * Copy 8 bytes at a time once the destination is aligned, with byte loops only for
 * the unaligned head and the tail. Don't call the library functions, and don't
 * break strict aliasing: read and write the 8-byte words through a may_alias type
 * or __builtin_memcpy of a fixed 8 bytes.
 */
void *my_memcpy(void *dst, const void *src, size_t n);
void *my_memmove(void *dst, const void *src, size_t n);
void *my_memset(void *dst, int c, size_t n);

/* The plain byte loop, for comparison in the timing driver. */
void *byte_memcpy(void *dst, const void *src, size_t n);

#ifdef __cplusplus
}
#endif

#endif /* MEM_H */
