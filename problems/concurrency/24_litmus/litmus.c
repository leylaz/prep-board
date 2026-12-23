#include "litmus_vars.h"

#include <pthread.h>
#include <sched.h>
#include <stdlib.h>

/* ---- The tests: fill in each body with atomic_load_explicit / atomic_store_explicit
 * (and atomic_thread_fence if you want), choosing the memory orders. ---- */

/* MP t0: x = 1; y = 1 */
static void mp_t0(litmus_vars *v, int r[2]) {
    (void)v;
    (void)r;
}

/* MP t1: r[0] = y; r[1] = x */
static void mp_t1(litmus_vars *v, int r[2]) {
    (void)v;
    (void)r;
}

/* SB t0: x = 1; r[0] = y */
static void sb_t0(litmus_vars *v, int r[2]) {
    (void)v;
    (void)r;
}

/* SB t1: y = 1; r[1] = x */
static void sb_t1(litmus_vars *v, int r[2]) {
    (void)v;
    (void)r;
}

/* LB t0: r[0] = x; y = 1 */
static void lb_t0(litmus_vars *v, int r[2]) {
    (void)v;
    (void)r;
}

/* LB t1: r[1] = y; x = 1 */
static void lb_t1(litmus_vars *v, int r[2]) {
    (void)v;
    (void)r;
}

const litmus_test LITMUS_MP = {"MP", mp_t0, mp_t1, 1, 0};
const litmus_test LITMUS_SB = {"SB", sb_t0, sb_t1, 0, 0};
const litmus_test LITMUS_LB = {"LB", lb_t0, lb_t1, 1, 1};

/* ---- The harness ---- */

long litmus_run(const litmus_test *t, long iterations, long outcomes[4]) {
    (void)t;
    (void)iterations;
    (void)outcomes;
    return -1; /* not implemented */
}
