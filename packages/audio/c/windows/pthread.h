#ifndef BLOODYTUBE_WIN_PTHREAD_H
#define BLOODYTUBE_WIN_PTHREAD_H
/* Win32 synchronization and threads used by the audio engine. */
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>
#include <process.h>
#include <errno.h>
#include <stdint.h>
#include <stdlib.h>
#include <time.h>

typedef SRWLOCK pthread_mutex_t;
typedef SRWLOCK pthread_rwlock_t;
typedef CONDITION_VARIABLE pthread_cond_t;
typedef HANDLE pthread_t;
#define PTHREAD_MUTEX_INITIALIZER SRWLOCK_INIT
#define CLOCK_REALTIME 0
#define CLOCK_MONOTONIC 1
static inline int clock_gettime(int kind, struct timespec *ts) {
    if (kind == CLOCK_MONOTONIC) {
        LARGE_INTEGER n, f;
        QueryPerformanceCounter(&n); QueryPerformanceFrequency(&f);
        ts->tv_sec = (time_t)(n.QuadPart / f.QuadPart);
        ts->tv_nsec = (long)((n.QuadPart % f.QuadPart) * 1000000000LL / f.QuadPart);
    } else {
        FILETIME ft; ULARGE_INTEGER t;
        GetSystemTimePreciseAsFileTime(&ft);
        t.LowPart = ft.dwLowDateTime; t.HighPart = ft.dwHighDateTime;
        uint64_t ticks = t.QuadPart - 116444736000000000ULL;
        ts->tv_sec = (time_t)(ticks / 10000000ULL);
        ts->tv_nsec = (long)((ticks % 10000000ULL) * 100);
    }
    return 0;
}
static inline int pthread_mutex_init(pthread_mutex_t *m, void *a) { (void)a; InitializeSRWLock(m); return 0; }
static inline int pthread_mutex_destroy(pthread_mutex_t *m) { (void)m; return 0; }
static inline int pthread_mutex_lock(pthread_mutex_t *m) { AcquireSRWLockExclusive(m); return 0; }
static inline int pthread_mutex_unlock(pthread_mutex_t *m) { ReleaseSRWLockExclusive(m); return 0; }
/* The engine's read sections are short. Use exclusive locks for both modes so
   the single unlock operation always releases the correct Win32 lock mode. */
static inline int pthread_rwlock_init(pthread_rwlock_t *m, void *a) { return pthread_mutex_init(m,a); }
static inline int pthread_rwlock_destroy(pthread_rwlock_t *m) { return pthread_mutex_destroy(m); }
static inline int pthread_rwlock_rdlock(pthread_rwlock_t *m) { return pthread_mutex_lock(m); }
static inline int pthread_rwlock_wrlock(pthread_rwlock_t *m) { return pthread_mutex_lock(m); }
static inline int pthread_rwlock_unlock(pthread_rwlock_t *m) { return pthread_mutex_unlock(m); }
static inline int pthread_cond_init(pthread_cond_t *c, void *a) { (void)a; InitializeConditionVariable(c); return 0; }
static inline int pthread_cond_destroy(pthread_cond_t *c) { (void)c; return 0; }
static inline int pthread_cond_signal(pthread_cond_t *c) { WakeConditionVariable(c); return 0; }
static inline int pthread_cond_broadcast(pthread_cond_t *c) { WakeAllConditionVariable(c); return 0; }
static inline int pthread_cond_wait(pthread_cond_t *c, pthread_mutex_t *m) {
    return SleepConditionVariableSRW(c,m,INFINITE,0) ? 0 : (int)GetLastError();
}
static inline int pthread_cond_timedwait(pthread_cond_t *c, pthread_mutex_t *m, const struct timespec *at) {
    struct timespec now; clock_gettime(CLOCK_REALTIME,&now);
    int64_t ms = ((int64_t)at->tv_sec-now.tv_sec)*1000 + ((int64_t)at->tv_nsec-now.tv_nsec+999999)/1000000;
    DWORD wait = ms <= 0 ? 0 : ms >= (int64_t)INFINITE ? INFINITE-1 : (DWORD)ms;
    if (SleepConditionVariableSRW(c,m,wait,0)) return 0;
    return GetLastError() == ERROR_TIMEOUT ? ETIMEDOUT : (int)GetLastError();
}
typedef struct { void *(*fn)(void *); void *arg; } BymWinThread;
static unsigned __stdcall bym_win_thread(void *arg) {
    BymWinThread job = *(BymWinThread *)arg; free(arg); job.fn(job.arg); return 0;
}
static inline int pthread_create(pthread_t *t, void *attr, void *(*fn)(void *), void *arg) {
    (void)attr; BymWinThread *job = (BymWinThread *)malloc(sizeof(*job));
    if (!job) return ENOMEM;
    job->fn=fn; job->arg=arg;
    uintptr_t h=_beginthreadex(NULL,0,bym_win_thread,job,0,NULL);
    if (!h) { free(job); return EAGAIN; }
    *t=(HANDLE)h; return 0;
}
static inline int pthread_detach(pthread_t t) { return CloseHandle(t) ? 0 : EINVAL; }
static inline int pthread_join(pthread_t t, void **out) {
    if (out) *out=NULL;
    DWORD result=WaitForSingleObject(t,INFINITE); CloseHandle(t); return result==WAIT_OBJECT_0 ? 0 : EINVAL;
}
#endif
