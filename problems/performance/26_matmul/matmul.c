#include "matmul.h"

void matmul_ijk(size_t n, const double *A, const double *B, double *C) {
    (void)n;
    (void)A;
    (void)B;
    (void)C; /* not implemented */
}

void matmul_ikj(size_t n, const double *A, const double *B, double *C) {
    (void)n;
    (void)A;
    (void)B;
    (void)C; /* not implemented */
}

void matmul_blocked(size_t n, size_t tile, const double *A, const double *B, double *C) {
    (void)n;
    (void)tile;
    (void)A;
    (void)B;
    (void)C; /* not implemented */
}

void transpose_naive(size_t n, const double *M, double *T) {
    (void)n;
    (void)M;
    (void)T; /* not implemented */
}

void transpose_blocked(size_t n, size_t tile, const double *M, double *T) {
    (void)n;
    (void)tile;
    (void)M;
    (void)T; /* not implemented */
}
