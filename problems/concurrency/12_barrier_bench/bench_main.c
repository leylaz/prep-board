/* Driver for the timing run (not a test). Prints ns per episode for every barrier
 * at 32, 64 and 128 threads, plus the tree at several fan-ins.
 * Build the release preset for meaningful numbers:
 *   cmake --build --preset release --target barrier_bench_main
 *   ./build/release/problems/concurrency/12_barrier_bench/barrier_bench_main [episodes]
 */
#include "barriers.h"

#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>

int main(int argc, char **argv) {
    const unsigned thread_counts[] = {32, 64, 128};
    const unsigned fan_ins[] = {2, 4, 8};
    const unsigned episodes = argc > 1 ? (unsigned)strtoul(argv[1], NULL, 10) : 2000;
    const unsigned warmup = episodes / 10;

    printf("online CPUs: %ld, episodes per point: %u\n\n", sysconf(_SC_NPROCESSORS_ONLN), episodes);
    printf("%-16s %8s %8s %8s   (ns per episode)\n", "barrier", "T=32", "T=64", "T=128");

    for (int k = 0; k < BARRIER_KIND_COUNT; ++k) {
        const int is_tree = (k == BARRIER_TREE);
        const size_t nfan = is_tree ? sizeof fan_ins / sizeof fan_ins[0] : 1;
        for (size_t f = 0; f < nfan; ++f) {
            const unsigned fan = is_tree ? fan_ins[f] : 2;
            char label[32];
            if (is_tree)
                snprintf(label, sizeof label, "%s(k=%u)", barrier_name((barrier_kind)k), fan);
            else
                snprintf(label, sizeof label, "%s", barrier_name((barrier_kind)k) ? barrier_name((barrier_kind)k) : "?");
            printf("%-16s", label);
            for (size_t t = 0; t < sizeof thread_counts / sizeof thread_counts[0]; ++t) {
                const double ns = barrier_bench_ns((barrier_kind)k, thread_counts[t], fan, warmup, episodes);
                if (ns < 0) {
                    printf("\nbarrier_bench_ns(%d, %u) failed or is not implemented\n", k, thread_counts[t]);
                    return 1;
                }
                printf(" %8.0f", ns);
                fflush(stdout);
            }
            printf("\n");
        }
    }
    return 0;
}
