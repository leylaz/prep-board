/* Provided: the all-relaxed versions and the variable helpers. You don't need to edit this file. */
#include "litmus_vars.h"

#include <stdlib.h>

litmus_vars *litmus_vars_create(void) {
    litmus_vars *v = aligned_alloc(_Alignof(litmus_vars), sizeof(litmus_vars));
    if (v) {
        atomic_init(&v->x, 0);
        atomic_init(&v->y, 0);
    }
    return v;
}

void litmus_vars_reset(litmus_vars *v) {
    atomic_store_explicit(&v->x, 0, memory_order_relaxed);
    atomic_store_explicit(&v->y, 0, memory_order_relaxed);
}

void litmus_vars_destroy(litmus_vars *v) { free(v); }

static void mp_t0(litmus_vars *v, int r[2]) {
    (void)r;
    atomic_store_explicit(&v->x, 1, memory_order_relaxed);
    atomic_store_explicit(&v->y, 1, memory_order_relaxed);
}

static void mp_t1(litmus_vars *v, int r[2]) {
    r[0] = atomic_load_explicit(&v->y, memory_order_relaxed);
    r[1] = atomic_load_explicit(&v->x, memory_order_relaxed);
}

static void sb_t0(litmus_vars *v, int r[2]) {
    atomic_store_explicit(&v->x, 1, memory_order_relaxed);
    r[0] = atomic_load_explicit(&v->y, memory_order_relaxed);
}

static void sb_t1(litmus_vars *v, int r[2]) {
    atomic_store_explicit(&v->y, 1, memory_order_relaxed);
    r[1] = atomic_load_explicit(&v->x, memory_order_relaxed);
}

static void lb_t0(litmus_vars *v, int r[2]) {
    r[0] = atomic_load_explicit(&v->x, memory_order_relaxed);
    atomic_store_explicit(&v->y, 1, memory_order_relaxed);
}

static void lb_t1(litmus_vars *v, int r[2]) {
    r[1] = atomic_load_explicit(&v->y, memory_order_relaxed);
    atomic_store_explicit(&v->x, 1, memory_order_relaxed);
}

const litmus_test LITMUS_MP_RELAXED = {"MP (relaxed)", mp_t0, mp_t1, 1, 0};
const litmus_test LITMUS_SB_RELAXED = {"SB (relaxed)", sb_t0, sb_t1, 0, 0};
const litmus_test LITMUS_LB_RELAXED = {"LB (relaxed)", lb_t0, lb_t1, 1, 1};
