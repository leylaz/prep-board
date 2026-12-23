#include "hash_table.h"

#include <stdlib.h>

/* TODO: your fields. */
struct hash_table {
    size_t capacity;
};

hash_table *ht_create(size_t initial_capacity) {
    (void)initial_capacity;
    return NULL; /* not implemented */
}

void ht_destroy(hash_table *t) {
    (void)t;
}

int ht_put(hash_table *t, uint64_t key, uint64_t value) {
    (void)t;
    (void)key;
    (void)value;
    return -1; /* not implemented */
}

int ht_get(const hash_table *t, uint64_t key, uint64_t *value) {
    (void)t;
    (void)key;
    (void)value;
    return 0; /* not implemented */
}

int ht_remove(hash_table *t, uint64_t key) {
    (void)t;
    (void)key;
    return 0; /* not implemented */
}

size_t ht_size(const hash_table *t) {
    (void)t;
    return 0; /* not implemented */
}

size_t ht_capacity(const hash_table *t) {
    (void)t;
    return 0; /* not implemented */
}

size_t ht_probe_length(const hash_table *t, uint64_t key) {
    (void)t;
    (void)key;
    return 0; /* not implemented */
}
