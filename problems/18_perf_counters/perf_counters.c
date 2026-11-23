#include "perf_counters.h"

#include <errno.h>
#include <stdlib.h>

/*
 * TODO: you will need
 *   #include <linux/perf_event.h>
 *   #include <sys/ioctl.h>
 *   #include <sys/syscall.h>
 *   #include <unistd.h>
 * glibc has no perf_event_open wrapper, so call syscall(SYS_perf_event_open, ...).
 */

int counters_open(counter_group *g) {
    for (int i = 0; i < COUNTER_COUNT; ++i) g->fd[i] = -1;
    return -ENOSYS; /* not implemented */
}

int counters_start(counter_group *g) {
    (void)g;
    return -ENOSYS; /* not implemented */
}

int counters_stop(counter_group *g, counter_values *out) {
    (void)g;
    (void)out;
    return -ENOSYS; /* not implemented */
}

void counters_close(counter_group *g) {
    (void)g;
}

double counters_ipc(const counter_values *v) {
    (void)v;
    return -1.0; /* not implemented */
}

double counters_mpki(uint64_t events, uint64_t instructions) {
    (void)events;
    (void)instructions;
    return -1.0; /* not implemented */
}

chase_node *chase_build(size_t bytes, uint64_t seed) {
    (void)bytes;
    (void)seed;
    return NULL; /* not implemented */
}

void chase_destroy(chase_node *head) {
    (void)head;
}

chase_node *chase_run(chase_node *start, size_t steps) {
    (void)steps;
    return start; /* not implemented */
}

uint64_t stream_sum(const uint64_t *a, size_t n) {
    (void)a;
    (void)n;
    return 0; /* not implemented */
}
