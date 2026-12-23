/* Driver for the timing run (not a test). Prints GB/s of byte_memcpy, my_memcpy and the
 * library memcpy from 64 B to 64 MiB.
 *   cmake --build --preset release --target mem_bench_main
 *   ./build/release/problems/lib_internals/25_memcpy/mem_bench_main
 */
#include "mem.h"

#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

typedef void *(*copy_fn)(void *, const void *, size_t);

static double now_ns(void) {
    struct timespec t;
    clock_gettime(CLOCK_MONOTONIC, &t);
    return (double)t.tv_sec * 1e9 + (double)t.tv_nsec;
}

/* Best of 5 runs, each copying about 256 MiB in total. */
static double gbps(copy_fn f, unsigned char *dst, const unsigned char *src, size_t n) {
    const size_t reps = n >= ((size_t)256 << 20) ? 1 : ((size_t)256 << 20) / n;
    double best = 1e300;
    for (int run = 0; run < 5; ++run) {
        const double t0 = now_ns();
        for (size_t r = 0; r < reps; ++r) {
            f(dst, src, n);
            __asm__ __volatile__("" : : "r"(dst) : "memory"); /* keep every copy */
        }
        const double t = now_ns() - t0;
        if (t < best) best = t;
    }
    return (double)n * (double)reps / best; /* bytes per ns = GB/s */
}

int main(void) {
    const size_t max = (size_t)64 << 20;
    unsigned char *src = aligned_alloc(4096, max + 4096);
    unsigned char *dst = aligned_alloc(4096, max + 4096);
    if (!src || !dst) return 1;
    for (size_t i = 0; i < max + 4096; ++i) src[i] = (unsigned char)i, dst[i] = 0;

    printf("%12s %12s %12s %12s %16s   (GB/s, dst 1 byte off alignment in the last column)\n", "bytes", "byte loop",
           "my_memcpy", "libc memcpy", "my_memcpy dst+1");
    for (size_t n = 64; n <= max; n *= 4) {
        const double b = gbps(byte_memcpy, dst, src, n);
        const double m = gbps(my_memcpy, dst, src, n);
        const double l = gbps(memcpy, dst, src, n);
        const double u = gbps(my_memcpy, dst + 1, src, n);
        if (memcmp(dst + 1, src, n) != 0) {
            printf("my_memcpy produced wrong bytes at n = %zu (not implemented?)\n", n);
            return 1;
        }
        printf("%12zu %12.2f %12.2f %12.2f %16.2f\n", n, b, m, l, u);
        fflush(stdout);
    }
    free(src);
    free(dst);
    return 0;
}
