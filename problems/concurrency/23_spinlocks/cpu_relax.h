#ifndef CPU_RELAX_H
#define CPU_RELAX_H

/* Tells the core that this is a spin-wait loop. Call it once per iteration.
 *
 * TODO: x86-64 `pause`, and the AArch64 equivalent. Any other architecture: do nothing.
 *
 * Always inlined, so that a debug build doesn't add a call to every iteration, and so that
 * the test can look for the instruction in the function that calls it. */
static inline __attribute__((always_inline)) void cpu_relax(void) {
    /* not implemented */
}

#endif /* CPU_RELAX_H */
