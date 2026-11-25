#ifndef HASH_TABLE_H
#define HASH_TABLE_H

/* Open-addressing hash table with linear probing and tombstones (C11). */

#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

/*
 * Maps uint64_t keys to uint64_t values. Every key value is legal, 0 and UINT64_MAX
 * included, so empty and deleted slots can't be marked with a reserved key. Keep a
 * separate state per slot (a control byte array, or bits).
 *
 * - Capacity (slot count) is always a power of two, so the probe index is
 *   hash & (capacity - 1). Use a hash that mixes the high bits into the low ones
 *   (for example the splitmix64 finalizer), or sequential keys cluster.
 * - Linear probing: on a collision try slot + 1, + 2, ... with wraparound.
 * - ht_remove leaves a tombstone, so later probes keep going past it.
 * - Keep (live entries + tombstones) / capacity <= 0.75 after every operation.
 *   When an insert would break that, rehash. Grow (double) if live entries alone
 *   are above half the capacity, otherwise rehash at the same capacity to clear
 *   the tombstones. Without that, insert/remove churn fills the table with
 *   tombstones and every miss walks the whole table.
 */
typedef struct hash_table hash_table;

/* initial_capacity is rounded up to a power of two, minimum 8. NULL on failure. */
hash_table *ht_create(size_t initial_capacity);
void ht_destroy(hash_table *t); /* NULL is a no-op */

/* Returns 1 if the key was inserted, 0 if an existing value was replaced, and
 * -1 if growing failed (the table is then unchanged). */
int ht_put(hash_table *t, uint64_t key, uint64_t value);

/* Returns 1 and writes *value if the key is present, 0 otherwise. value may be NULL. */
int ht_get(const hash_table *t, uint64_t key, uint64_t *value);

/* Returns 1 if the key was present and is now removed, 0 otherwise. */
int ht_remove(hash_table *t, uint64_t key);

size_t ht_size(const hash_table *t);     /* live entries */
size_t ht_capacity(const hash_table *t); /* slots */

/* Number of slots ht_get(t, key, NULL) inspects, for the tests and for measuring
 * probe lengths. A hit counts the slot that matched, a miss counts the empty slot
 * that ended the search. */
size_t ht_probe_length(const hash_table *t, uint64_t key);

#ifdef __cplusplus
}
#endif

#endif /* HASH_TABLE_H */
