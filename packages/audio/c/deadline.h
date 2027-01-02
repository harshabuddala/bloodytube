#ifndef BLOODYTUBE_DEADLINE_H
#define BLOODYTUBE_DEADLINE_H

#include <stdint.h>
#include <time.h>
#ifdef _WIN32
#include "windows/pthread.h"
#endif

static inline struct timespec bym_deadline(int64_t ms) {
    struct timespec at;
    clock_gettime(CLOCK_REALTIME, &at);
    int64_t ns = at.tv_nsec + ms * 1000000;
    at.tv_sec += (time_t)(ns / 1000000000);
    at.tv_nsec = (long)(ns % 1000000000);
    return at;
}

#endif
