#ifndef LITMUS_H
#define LITMUS_H

/* Memory-ordering litmus tests and a stress harness (C11 atomics + pthreads). */

#ifdef __cplusplus
extern "C" {
#endif

/* Two shared atomic ints, x and y, each on its own cache line. Defined in
 * litmus_vars.h (provided, C only). Both start at 0 in every iteration. */
typedef struct litmus_vars litmus_vars;

/* One thread's half of a litmus test. It reads and writes v, and stores what it
 * read into r. Thread 0 writes r[0], thread 1 writes r[1] (in MP, thread 1 writes both). */
typedef void (*litmus_fn)(litmus_vars *v, int r[2]);

typedef struct {
    const char *name;
    litmus_fn t0, t1;
    int forbidden_r0, forbidden_r1; /* the outcome the memory orders must rule out */
} litmus_test;

/*
 * Your three tests, in litmus.c. Pick the weakest memory orders that rule out the
 * forbidden outcome under the C11 model (not just on x86), and be ready to say
 * which hardware instructions each one compiles to on x86-64 and on AArch64.
 *
 * MP (message passing)        t0: x = 1; y = 1          t1: r0 = y; r1 = x
 *                             forbidden: r0 == 1 && r1 == 0
 * SB (store buffering)        t0: x = 1; r0 = y         t1: y = 1; r1 = x
 *                             forbidden: r0 == 0 && r1 == 0
 * LB (load buffering)         t0: r0 = x; y = 1         t1: r1 = y; x = 1
 *                             forbidden: r0 == 1 && r1 == 1
 */
extern const litmus_test LITMUS_MP, LITMUS_SB, LITMUS_LB;

/* The same three programs with every access memory_order_relaxed (provided, in
 * litmus_relaxed.c). Run them to see which forbidden outcomes this machine produces. */
extern const litmus_test LITMUS_MP_RELAXED, LITMUS_SB_RELAXED, LITMUS_LB_RELAXED;

/* Provided helpers. */
litmus_vars *litmus_vars_create(void);
void litmus_vars_reset(litmus_vars *v); /* x = y = 0, relaxed */
void litmus_vars_destroy(litmus_vars *v);

/*
 * Stress harness, in litmus.c. Run t->t0 and t->t1 on two threads, `iterations`
 * times, resetting the variables before each iteration, and try hard to make the
 * two halves overlap in time. outcomes[r0 * 2 + r1] counts each (r0, r1) result
 * (reads return 0 or 1, so there are 4 bins). Return the number of forbidden
 * outcomes, or -1 on bad arguments or thread creation failure.
 */
long litmus_run(const litmus_test *t, long iterations, long outcomes[4]);

#ifdef __cplusplus
}
#endif

#endif /* LITMUS_H */
