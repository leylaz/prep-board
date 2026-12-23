/* Driver (not a test). Runs every litmus test and prints the (r0, r1) histogram.
 *   cmake --build --preset release --target litmus_main
 *   ./build/release/problems/concurrency/24_litmus/litmus_main [iterations]
 */
#include "litmus.h"

#include <stdio.h>
#include <stdlib.h>

int main(int argc, char **argv) {
    const long iterations = argc > 1 ? strtol(argv[1], NULL, 10) : 2000000;
    const litmus_test *tests[] = {&LITMUS_MP, &LITMUS_SB, &LITMUS_LB,
                                  &LITMUS_MP_RELAXED, &LITMUS_SB_RELAXED, &LITMUS_LB_RELAXED};

    printf("%ld iterations per test\n\n", iterations);
    printf("%-14s %10s %10s %10s %10s %12s\n", "test", "(0,0)", "(0,1)", "(1,0)", "(1,1)", "forbidden");
    for (size_t i = 0; i < sizeof tests / sizeof tests[0]; ++i) {
        long outcomes[4] = {0, 0, 0, 0};
        const long bad = litmus_run(tests[i], iterations, outcomes);
        if (bad < 0) {
            printf("litmus_run(%s) failed or is not implemented\n", tests[i]->name);
            return 1;
        }
        printf("%-14s %10ld %10ld %10ld %10ld %12ld\n", tests[i]->name, outcomes[0], outcomes[1], outcomes[2],
               outcomes[3], bad);
    }
    return 0;
}
