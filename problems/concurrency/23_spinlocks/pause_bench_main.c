/* Timing run for cpu_relax() (not a test): the TTAS lock with backoff, with and without pause.
 * Build the release preset for meaningful numbers:
 *   cmake --build --preset release --target pause_bench_main
 *   ./build/release/problems/concurrency/23_spinlocks/pause_bench_main [total_ops] [cs_work]
 */
#include "locks.h"

#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>

enum { TRIALS = 5 };

static int by_value(const void *a, const void *b) {
    const double x = *(const double *)a, y = *(const double *)b;
    return (x > y) - (x < y);
}

/* Median of TRIALS runs. Negative if a run failed. */
static double median_ops_per_us(unsigned nthreads, unsigned ops_per_thread, unsigned cs_work) {
    double r[TRIALS];
    for (int i = 0; i < TRIALS; ++i) {
        r[i] = lock_bench_ops_per_us(LOCK_TTAS_BACKOFF, nthreads, ops_per_thread, cs_work);
        if (r[i] < 0) return -1.0;
    }
    qsort(r, TRIALS, sizeof r[0], by_value);
    return r[TRIALS / 2];
}

int main(int argc, char **argv) {
    const unsigned thread_counts[] = {1, 2, 4, 8, 16};
    const unsigned total_ops = argc > 1 ? (unsigned)strtoul(argv[1], NULL, 10) : 400000;
    const unsigned cs_work = argc > 2 ? (unsigned)strtoul(argv[2], NULL, 10) : 1;

    printf("ttas_backoff, online CPUs: %ld, total acquisitions per point: %u, shared increments per critical section: %u\n\n",
           sysconf(_SC_NPROCESSORS_ONLN), total_ops, cs_work);
    printf("%8s %12s %12s   (acquisitions per us, median of %d)\n", "threads", "no pause", "pause", TRIALS);

    for (size_t t = 0; t < sizeof thread_counts / sizeof thread_counts[0]; ++t) {
        double r[2];
        for (int pause = 0; pause < 2; ++pause) {
            lock_set_pause(pause);
            if (lock_pause_enabled() != pause) {
                printf("lock_set_pause is not implemented\n");
                return 1;
            }
            r[pause] = median_ops_per_us(thread_counts[t], total_ops / thread_counts[t], cs_work);
            if (r[pause] < 0) {
                printf("lock_bench_ops_per_us failed or is not implemented\n");
                return 1;
            }
        }
        printf("%8u %12.2f %12.2f\n", thread_counts[t], r[0], r[1]);
        fflush(stdout);
    }
    return 0;
}
