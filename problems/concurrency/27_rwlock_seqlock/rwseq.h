#ifndef RWSEQ_H
#define RWSEQ_H

/* A writer-preferring reader-writer lock and a seqlock (C11 + pthreads). */

#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

/* ---- Reader-writer lock ---------------------------------------------------------
 * Build it on one pthread_mutex_t and pthread_cond_t variables (no spinning).
 * - Any number of readers may hold the lock together. A writer holds it alone.
 * - Writer preference: once a writer is waiting, new readers wait too, so a steady
 *   stream of readers cannot starve writers.
 * - Unlocking a lock you don't hold is undefined (no need to detect it). */
typedef struct rwlock rwlock;
rwlock *rwlock_create(void); /* NULL on failure */
void rwlock_destroy(rwlock *l); /* NULL is a no-op */
void rwlock_rdlock(rwlock *l);
void rwlock_rdunlock(rwlock *l);
void rwlock_wrlock(rwlock *l);
void rwlock_wrunlock(rwlock *l);

/* ---- Seqlock ---------------------------------------------------------------------
 * Protects SEQLOCK_WORDS 64-bit words. Readers never block writers and never write
 * shared memory. They retry until they read a snapshot no writer touched.
 * - seqlock_write may be called from several threads at once. Serialize writers
 *   inside it (for example by CAS on the sequence number from even to odd).
 * - seqlock_read returns a snapshot that one seqlock_write produced in full.
 * - Under the C11 model a plain read racing with a write is a data race (undefined
 *   behavior, and TSan reports it). Keep the data words atomic, accessed relaxed,
 *   and order them against the sequence number with fences (Boehm, "Can Seqlocks Get
 *   Along with Programming Language Memory Models?", MSPC 2012). */
#define SEQLOCK_WORDS 4
typedef struct seqlock seqlock;
seqlock *seqlock_create(void); /* all words 0, NULL on failure */
void seqlock_destroy(seqlock *s); /* NULL is a no-op */
void seqlock_write(seqlock *s, const uint64_t v[SEQLOCK_WORDS]);
void seqlock_read(seqlock *s, uint64_t out[SEQLOCK_WORDS]);

#ifdef __cplusplus
}
#endif

#endif /* RWSEQ_H */
