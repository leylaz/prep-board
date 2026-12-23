/* Driver for the timing run (not a test).
 *   cmake --build --preset release --target matmul_bench_main
 *   ./build/release/problems/performance/26_matmul/matmul_bench_main [matmul_n] [transpose_n]
 * Defaults: a 1024 x 1024 multiply (24 MiB of matrices, three times the 8 MiB L3 of an
 * i7-8565U) and a 4096 x 4096 transpose (two 128 MiB matrices).
 */
#include "matmul.h"

#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <time.h>

static double now_s(void) {
    struct timespec t;
    clock_gettime(CLOCK_MONOTONIC, &t);
    return (double)t.tv_sec + (double)t.tv_nsec * 1e-9;
}

static int same(size_t n, const double *X, const double *Y) {
    for (size_t i = 0; i < n * n; ++i)
        if (fabs(X[i] - Y[i]) > 1e-9 * (fabs(X[i]) + 1)) return 0;
    return 1;
}

int main(int argc, char **argv) {
    const size_t n = argc > 1 ? strtoul(argv[1], NULL, 10) : 1024;
    const size_t tn = argc > 2 ? strtoul(argv[2], NULL, 10) : 4096;
    const size_t tiles[] = {4, 8, 16, 32, 48, 64, 128, 256};
    const double flops = 2.0 * (double)n * (double)n * (double)n;

    double *A = malloc(n * n * sizeof *A), *B = malloc(n * n * sizeof *B);
    double *C = malloc(n * n * sizeof *C), *R = malloc(n * n * sizeof *R);
    if (!A || !B || !C || !R) return 1;
    for (size_t i = 0; i < n * n; ++i) A[i] = (double)(i % 7) - 3, B[i] = (double)(i % 5) * 0.5;

    printf("matmul, n = %zu (GFLOP/s)\n", n);
    double t = now_s();
    matmul_ikj(n, A, B, R);
    printf("  %-14s %8.2f\n", "ikj", flops / (now_s() - t) * 1e-9);
    t = now_s();
    matmul_ijk(n, A, B, C);
    printf("  %-14s %8.2f%s\n", "ijk", flops / (now_s() - t) * 1e-9, same(n, C, R) ? "" : "   WRONG");
    for (size_t i = 0; i < sizeof tiles / sizeof tiles[0]; ++i) {
        t = now_s();
        matmul_blocked(n, tiles[i], A, B, C);
        const double g = flops / (now_s() - t) * 1e-9;
        printf("  blocked %-6zu %8.2f%s\n", tiles[i], g, same(n, C, R) ? "" : "   WRONG");
        fflush(stdout);
    }
    free(A), free(B), free(C), free(R);

    double *M = malloc(tn * tn * sizeof *M), *T = malloc(tn * tn * sizeof *T);
    if (!M || !T) return 1;
    for (size_t i = 0; i < tn * tn; ++i) M[i] = (double)i, T[i] = 0;
    const double bytes = 2.0 * (double)tn * (double)tn * sizeof(double); /* read M + write T */

    printf("\ntranspose, n = %zu (GB/s of read + write)\n", tn);
    t = now_s();
    transpose_naive(tn, M, T);
    printf("  %-14s %8.2f%s\n", "naive", bytes / (now_s() - t) * 1e-9, T[1] == (double)tn ? "" : "   WRONG");
    for (size_t i = 0; i < sizeof tiles / sizeof tiles[0]; ++i) {
        T[1] = 0;
        t = now_s();
        transpose_blocked(tn, tiles[i], M, T);
        const double g = bytes / (now_s() - t) * 1e-9;
        printf("  blocked %-6zu %8.2f%s\n", tiles[i], g, T[1] == (double)tn ? "" : "   WRONG");
        fflush(stdout);
    }
    free(M), free(T);
    return 0;
}
