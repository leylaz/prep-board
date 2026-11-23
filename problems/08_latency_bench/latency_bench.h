#ifndef LATENCY_BENCH_H
#define LATENCY_BENCH_H

/* Memory-latency microbenchmark (C11). */

#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

/*
 * Fill next[0..n) with a random cyclic permutation (Sattolo's algorithm):
 * starting at any index and following next[] visits all n indices exactly once
 * before returning to the start. Use your own seeded PRNG (not rand()), so the
 * same seed gives the same permutation.
 * Returns 0 on success, -1 on invalid arguments (next == NULL or n == 0).
 */
int sattolo_cycle(size_t *next, size_t n, uint64_t seed);

/*
 * Pointer-chase a random cycle covering working_set_bytes of memory for `loads`
 * dependent loads, and return the average nanoseconds per load.
 * Each element should occupy its own cache line so that every load touches a new line.
 * Returns a negative value on failure (e.g. allocation failure).
 */
double chase_ns_per_load(size_t working_set_bytes, size_t loads, uint64_t seed);

#ifdef __cplusplus
}
#endif

#endif /* LATENCY_BENCH_H */
