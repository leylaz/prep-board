/* Driver for the timing run (not a test). Prints lock throughput at 1 to 32 threads.
 * Build the release preset for meaningful numbers:
 *   cmake --build --preset release --target locks_bench_main
 *   ./build/release/problems/concurrency/23_spinlocks/locks_bench_main [total_ops] [cs_work]
 */
#include "locks.h"

#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>

int main(int argc, char **argv) {
    const unsigned thread_counts[] = {1, 2, 4, 8, 16, 32};
    const unsigned total_ops = argc > 1 ? (unsigned)strtoul(argv[1], NULL, 10) : 400000;
    const unsigned cs_work = argc > 2 ? (unsigned)strtoul(argv[2], NULL, 10) : 1;

    printf("online CPUs: %ld, total acquisitions per point: %u, shared increments per critical section: %u\n\n",
           sysconf(_SC_NPROCESSORS_ONLN), total_ops, cs_work);
    printf("%-14s", "lock");
    for (size_t t = 0; t < sizeof thread_counts / sizeof thread_counts[0]; ++t) printf(" %7s%-2u", "T=", thread_counts[t]);
    printf("  (acquisitions per us)\n");

    for (int k = 0; k < LOCK_KIND_COUNT; ++k) {
        const char *name = lock_name((lock_kind)k);
        printf("%-14s", name ? name : "?");
        for (size_t t = 0; t < sizeof thread_counts / sizeof thread_counts[0]; ++t) {
            const unsigned n = thread_counts[t];
            const double r = lock_bench_ops_per_us((lock_kind)k, n, total_ops / n, cs_work);
            if (r < 0) {
                printf("\nlock_bench_ops_per_us(%d, %u) failed or is not implemented\n", k, n);
                return 1;
            }
            printf(" %9.2f", r);
            fflush(stdout);
        }
        printf("\n");
    }
    return 0;
}
