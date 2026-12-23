#ifndef LITMUS_VARS_H
#define LITMUS_VARS_H

/* Provided: the shared variables. C only (included by the .c files, not the tests). */

#include <stdatomic.h>

#include "litmus.h"

struct litmus_vars {
    _Alignas(128) atomic_int x;
    _Alignas(128) atomic_int y;
};

#endif /* LITMUS_VARS_H */
