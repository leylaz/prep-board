#ifndef MATMUL_H
#define MATMUL_H

/* Cache-blocked matrix multiply and transpose (C11). */

#include <stddef.h>

#ifdef __cplusplus
extern "C" {
#endif

/*
 * All matrices are n x n doubles in row-major order: element (i, j) is at [i * n + j].
 * The multiplies compute C = A * B, overwriting C. A, B and C don't overlap.
 *
 * matmul_ijk:     the textbook triple loop, i then j then k (strides through B by columns).
 * matmul_ikj:     loops reordered to i, k, j so the inner loop walks B and C by rows.
 * matmul_blocked: tiles of tile x tile, with the ikj order inside each tile. Works for
 *                 any tile >= 1, including tiles that don't divide n.
 */
void matmul_ijk(size_t n, const double *A, const double *B, double *C);
void matmul_ikj(size_t n, const double *A, const double *B, double *C);
void matmul_blocked(size_t n, size_t tile, const double *A, const double *B, double *C);

/*
 * T = transpose of M (T[j * n + i] = M[i * n + j]). M and T don't overlap.
 * transpose_blocked works on tile x tile blocks, for any tile >= 1.
 */
void transpose_naive(size_t n, const double *M, double *T);
void transpose_blocked(size_t n, size_t tile, const double *M, double *T);

#ifdef __cplusplus
}
#endif

#endif /* MATMUL_H */
