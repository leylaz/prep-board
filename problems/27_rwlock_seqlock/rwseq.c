#include "rwseq.h"

#include <pthread.h>
#include <stdatomic.h>
#include <stdlib.h>

/* ---- Reader-writer lock ---- */

/* TODO: your fields. */
struct rwlock {
    pthread_mutex_t m;
};

rwlock *rwlock_create(void) {
    return NULL; /* not implemented */
}

void rwlock_destroy(rwlock *l) {
    (void)l;
}

void rwlock_rdlock(rwlock *l) {
    (void)l;
}

void rwlock_rdunlock(rwlock *l) {
    (void)l;
}

void rwlock_wrlock(rwlock *l) {
    (void)l;
}

void rwlock_wrunlock(rwlock *l) {
    (void)l;
}

/* ---- Seqlock ---- */

/* TODO: your fields. */
struct seqlock {
    atomic_uint_fast64_t seq;
};

seqlock *seqlock_create(void) {
    return NULL; /* not implemented */
}

void seqlock_destroy(seqlock *s) {
    (void)s;
}

void seqlock_write(seqlock *s, const uint64_t v[SEQLOCK_WORDS]) {
    (void)s;
    (void)v;
}

void seqlock_read(seqlock *s, uint64_t out[SEQLOCK_WORDS]) {
    (void)s;
    (void)out;
}
