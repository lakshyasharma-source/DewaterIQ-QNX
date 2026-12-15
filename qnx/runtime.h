#ifndef DIQ_QNX_RUNTIME_H
#define DIQ_QNX_RUNTIME_H
#ifndef __QNXNTO__
#error "Build this program with QNX qcc; it uses the QNX microkernel IPC API."
#endif

#include <errno.h>
#include <signal.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <time.h>

static volatile sig_atomic_t diq_stopping = 0;
static inline void diq_stop(int signal_number) {
    (void)signal_number;
    diq_stopping = 1;
}
static inline int diq_signals(void) {
    struct sigaction sa = {0};
    sa.sa_handler = diq_stop;
    sigemptyset(&sa.sa_mask);
    return sigaction(SIGINT, &sa, NULL) || sigaction(SIGTERM, &sa, NULL);
}
static inline uint64_t diq_now_ms(void) {
    struct timespec ts;
    if (clock_gettime(CLOCK_MONOTONIC, &ts) == -1) {
        perror("clock_gettime");
        exit(EXIT_FAILURE);
    }
    return (uint64_t)ts.tv_sec * UINT64_C(1000) +
           (uint64_t)ts.tv_nsec / UINT64_C(1000000);
}
static inline int diq_uint(const char *text, uint32_t maximum, uint32_t *out) {
    char *end = NULL;
    errno = 0;
    unsigned long value = strtoul(text, &end, 10);
    if (errno || end == text || *end || text[0] == '-' || value > maximum)
        return -1;
    *out = (uint32_t)value;
    return 0;
}
static inline int diq_sleep_ms(uint32_t ms) {
    struct timespec requested = {
        .tv_sec = (time_t)(ms / 1000U),
        .tv_nsec = (long)(ms % 1000U) * 1000000L
    };
    while (!diq_stopping && nanosleep(&requested, &requested) == -1) {
        if (errno != EINTR) return -1;
    }
    return diq_stopping ? -1 : 0;
}
#endif
