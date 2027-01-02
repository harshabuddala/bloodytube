#ifndef BLOODYTUBE_WINDOWS_PTHREAD_H
#define BLOODYTUBE_WINDOWS_PTHREAD_H

#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>

#include <errno.h>
#include <process.h>
#include <stdint.h>
#include <stdlib.h>
#include <time.h>

#define PTHREAD_MUTEX_INITIALIZER SRWLOCK_INIT
#define PTHREAD_COND_INITIALIZER CONDITION_VARIABLE_INIT
#define CLOCK_REALTIME 0
#define CLOCK_MONOTONIC 1
#define BYM_NS_PER_S 1000000000LL
#define BYM_NS_PER_MS 1000000LL
#define BYM_NS_PER_TICK 100LL
#define BYM_TICKS_TO_1970 116444736000000000LL

typedef HANDLE pthread_t;
typedef SRWLOCK pthread_mutex_t;
typedef CONDITION_VARIABLE pthread_cond_t;

typedef struct {
    SRWLOCK lock;
    int written;
} pthread_rwlock_t;

typedef struct {
    void *(*run)(void *);
    void *arg;
} BymThreadStart;

static inline struct timespec bym_timespec(int64_t ns) {
    return (struct timespec){ .tv_sec = ns / BYM_NS_PER_S, .tv_nsec = (long)(ns % BYM_NS_PER_S) };
}

static inline int64_t bym_realtime_ns(void) {
    FILETIME now;
    GetSystemTimePreciseAsFileTime(&now);
    int64_t ticks = (int64_t)(((uint64_t)now.dwHighDateTime << 32) | now.dwLowDateTime);
    return (ticks - BYM_TICKS_TO_1970) * BYM_NS_PER_TICK;
}

static inline int64_t bym_monotonic_ns(void) {
    LARGE_INTEGER count;
    LARGE_INTEGER rate;
    QueryPerformanceCounter(&count);
    QueryPerformanceFrequency(&rate);
    int64_t whole = count.QuadPart / rate.QuadPart;
    int64_t rest = count.QuadPart % rate.QuadPart;
    return whole * BYM_NS_PER_S + rest * BYM_NS_PER_S / rate.QuadPart;
}

static inline int clock_gettime(int clock, struct timespec *out) {
    *out = bym_timespec(clock == CLOCK_MONOTONIC ? bym_monotonic_ns() : bym_realtime_ns());
    return 0;
}

static inline int sched_yield(void) {
    SwitchToThread();
    return 0;
}

static inline unsigned __stdcall bym_thread_main(void *opaque) {
    BymThreadStart start = *(BymThreadStart *)opaque;
    free(opaque);
    start.run(start.arg);
    return 0;
}

static inline int pthread_create(pthread_t *thread, const void *attributes, void *(*run)(void *), void *arg) {
    (void)attributes;
    BymThreadStart *start = (BymThreadStart *)malloc(sizeof(*start));
    if (!start) return ENOMEM;
    *start = (BymThreadStart){ run, arg };
    *thread = (HANDLE)_beginthreadex(NULL, 0, bym_thread_main, start, 0, NULL);
    if (*thread) return 0;
    free(start);
    return EAGAIN;
}

static inline int pthread_detach(pthread_t thread) {
    return CloseHandle(thread) ? 0 : EINVAL;
}

static inline int pthread_join(pthread_t thread, void **result) {
    if (result) *result = NULL;
    if (WaitForSingleObject(thread, INFINITE) != WAIT_OBJECT_0) return EINVAL;
    return pthread_detach(thread);
}

static inline int pthread_mutex_init(pthread_mutex_t *mutex, const void *attributes) {
    (void)attributes;
    InitializeSRWLock(mutex);
    return 0;
}

static inline int pthread_mutex_destroy(pthread_mutex_t *mutex) {
    (void)mutex;
    return 0;
}

static inline int pthread_mutex_lock(pthread_mutex_t *mutex) {
    AcquireSRWLockExclusive(mutex);
    return 0;
}

static inline int pthread_mutex_unlock(pthread_mutex_t *mutex) {
    ReleaseSRWLockExclusive(mutex);
    return 0;
}

static inline int pthread_cond_init(pthread_cond_t *cond, const void *attributes) {
    (void)attributes;
    InitializeConditionVariable(cond);
    return 0;
}

static inline int pthread_cond_destroy(pthread_cond_t *cond) {
    (void)cond;
    return 0;
}

static inline int pthread_cond_signal(pthread_cond_t *cond) {
    WakeConditionVariable(cond);
    return 0;
}

static inline int pthread_cond_broadcast(pthread_cond_t *cond) {
    WakeAllConditionVariable(cond);
    return 0;
}

static inline int pthread_cond_wait(pthread_cond_t *cond, pthread_mutex_t *mutex) {
    return SleepConditionVariableSRW(cond, mutex, INFINITE, 0) ? 0 : EINVAL;
}

static inline DWORD bym_ms_until(const struct timespec *at) {
    int64_t left = at->tv_sec * BYM_NS_PER_S + at->tv_nsec - bym_realtime_ns();
    return left <= 0 ? 0 : (DWORD)((left + BYM_NS_PER_MS - 1) / BYM_NS_PER_MS);
}

static inline int pthread_cond_timedwait(pthread_cond_t *cond, pthread_mutex_t *mutex, const struct timespec *at) {
    if (SleepConditionVariableSRW(cond, mutex, bym_ms_until(at), 0)) return 0;
    return GetLastError() == ERROR_TIMEOUT ? ETIMEDOUT : EINVAL;
}

static inline int pthread_rwlock_init(pthread_rwlock_t *rw, const void *attributes) {
    (void)attributes;
    InitializeSRWLock(&rw->lock);
    rw->written = 0;
    return 0;
}

static inline int pthread_rwlock_destroy(pthread_rwlock_t *rw) {
    (void)rw;
    return 0;
}

static inline int pthread_rwlock_rdlock(pthread_rwlock_t *rw) {
    AcquireSRWLockShared(&rw->lock);
    return 0;
}

static inline int pthread_rwlock_wrlock(pthread_rwlock_t *rw) {
    AcquireSRWLockExclusive(&rw->lock);
    rw->written = 1;
    return 0;
}

static inline int pthread_rwlock_unlock(pthread_rwlock_t *rw) {
    if (!rw->written) {
        ReleaseSRWLockShared(&rw->lock);
        return 0;
    }
    rw->written = 0;
    ReleaseSRWLockExclusive(&rw->lock);
    return 0;
}

#endif
