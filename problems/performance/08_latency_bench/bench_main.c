/* Driver for the timing run (not a test). Prints ns/load for 4 KiB .. 512 MiB.
 * Build the release preset for meaningful numbers:
 *   cmake --build --preset release --target latency_bench_main
 *   ./build/release/problems/performance/08_latency_bench/latency_bench_main
 */
#include "latency_bench.h"

#include <stdio.h>

int main(void) {
    const size_t min_bytes = (size_t)4 << 10;   /* 4 KiB */
    const size_t max_bytes = (size_t)512 << 20; /* 512 MiB */
    const size_t loads = (size_t)20 * 1000 * 1000;

    printf("%14s %12s\n", "working_set", "ns_per_load");
    for (size_t bytes = min_bytes; bytes <= max_bytes; bytes *= 2) {
        const double ns = chase_ns_per_load(bytes, loads, 0x9E3779B97F4A7C15ull);
        if (ns < 0) {
            fprintf(stderr, "chase_ns_per_load(%zu) failed or is not implemented\n", bytes);
            return 1;
        }
        if (bytes < ((size_t)1 << 20))
            printf("%11zu KiB %12.2f\n", bytes >> 10, ns);
        else
            printf("%11zu MiB %12.2f\n", bytes >> 20, ns);
        fflush(stdout);
    }
    return 0;
}
