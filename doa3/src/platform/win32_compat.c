/*
 * win32_compat.c - POSIX / Linux implementation of the Win32 subset used by DOA3.
 * Only compiled on non-Windows targets.
 */
#ifndef _WIN32

#define _GNU_SOURCE 1
#define DOA3_WIN32_COMPAT_IMPL 1
#include <windows.h>
#include <bcrypt.h>
#include <xinput.h>
#include <commdlg.h>
#include <shellapi.h>
#include <SDL3/SDL.h>

#include <dirent.h>
#include <dlfcn.h>
#include <errno.h>
#include <execinfo.h>
#include <fcntl.h>
#include <fenv.h>
#include <fnmatch.h>
#include <limits.h>
#include <malloc.h>
#include <pthread.h>
#include <sched.h>
#include <signal.h>
#include <ucontext.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>
#include <sys/mman.h>
#include <sys/stat.h>
#include <sys/statvfs.h>
#include <sys/syscall.h>
#include <sys/time.h>
#include <time.h>
#include <unistd.h>

/* ========================================================================
 * Thread-local GetLastError
 * ======================================================================== */
static _Thread_local DWORD tls_last_error = 0;

DWORD GetLastError(void) { return tls_last_error; }
void SetLastError(DWORD dwErrCode) { tls_last_error = dwErrCode; }

static DWORD errno_to_win32(int e) {
    switch (e) {
    case 0:       return ERROR_SUCCESS;
    case ENOENT:  return ERROR_FILE_NOT_FOUND;
    case ENOTDIR: return ERROR_PATH_NOT_FOUND;
    case EACCES:
    case EPERM:   return ERROR_ACCESS_DENIED;
    case EBADF:   return ERROR_INVALID_HANDLE;
    case ENOMEM:  return ERROR_NOT_ENOUGH_MEMORY;
    case EEXIST:  return ERROR_ALREADY_EXISTS;
    case EINVAL:  return ERROR_INVALID_PARAMETER;
    case ENOTEMPTY: return ERROR_DIR_NOT_EMPTY;
    case ETIMEDOUT: return ERROR_TIMEOUT;
    default:      return ERROR_ACCESS_DENIED;
    }
}

/* ========================================================================
 * Path normalization + case-insensitive resolver (for Xbox/Windows paths)
 * ======================================================================== */
void doa3_linux_normalize_path(const char *in, char *out, size_t out_size) {
    if (!out || !out_size) return;
    if (!in) { out[0] = '\0'; return; }
    size_t i = 0;
    for (; in[i] && i + 1 < out_size; ++i) {
        out[i] = (in[i] == '\\') ? '/' : in[i];
    }
    out[i] = '\0';
}

/* Resolve an existing path case-insensitively component-by-component.
 * If the exact path exists, copies it directly (fast path).
 * If create_parent is non-zero, resolves all parent directories and keeps the
 * final leaf component verbatim (or matches an existing case-variant leaf). */
static void resolve_ci_path(const char *win_path, char *out, size_t out_size, int create_parent) {
    char norm[PATH_MAX];
    doa3_linux_normalize_path(win_path, norm, sizeof(norm));
    if (norm[0] == '\0') { out[0] = '\0'; return; }

    struct stat st;
    if (stat(norm, &st) == 0) {
        snprintf(out, out_size, "%s", norm);
        return;
    }

    char cur[PATH_MAX];
    const char *p = norm;
    if (*p == '/') {
        cur[0] = '/'; cur[1] = '\0';
        while (*p == '/') ++p;
    } else {
        cur[0] = '\0';
    }

    while (*p) {
        const char *slash = strchr(p, '/');
        size_t len = slash ? (size_t)(slash - p) : strlen(p);
        char comp[NAME_MAX + 1];
        if (len > NAME_MAX) len = NAME_MAX;
        memcpy(comp, p, len);
        comp[len] = '\0';

        const char *next_p = slash ? slash + 1 : p + len;
        while (*next_p == '/') ++next_p;

        if (strcmp(comp, ".") == 0 || strcmp(comp, "..") == 0) {
            if (cur[0] && cur[strlen(cur) - 1] != '/')
                strncat(cur, "/", sizeof(cur) - strlen(cur) - 1);
            strncat(cur, comp, sizeof(cur) - strlen(cur) - 1);
            p = next_p;
            continue;
        }

        char candidate[PATH_MAX];
        if (cur[0] == '\0')
            snprintf(candidate, sizeof(candidate), "%s", comp);
        else if (strcmp(cur, "/") == 0)
            snprintf(candidate, sizeof(candidate), "/%s", comp);
        else
            snprintf(candidate, sizeof(candidate), "%s/%s", cur, comp);

        if (stat(candidate, &st) == 0) {
            snprintf(cur, sizeof(cur), "%s", candidate);
        } else {
            /* Case-insensitive directory lookup */
            const char *dir_to_open = cur[0] ? cur : ".";
            DIR *d = opendir(dir_to_open);
            int found = 0;
            if (d) {
                struct dirent *de;
                while ((de = readdir(d)) != NULL) {
                    if (strcasecmp(de->d_name, comp) == 0) {
                        if (cur[0] == '\0')
                            snprintf(cur, sizeof(cur), "%s", de->d_name);
                        else if (strcmp(cur, "/") == 0)
                            snprintf(cur, sizeof(cur), "/%s", de->d_name);
                        else {
                            size_t clen = strlen(cur);
                            snprintf(cur + clen, sizeof(cur) - clen, "/%s", de->d_name);
                        }
                        found = 1;
                        break;
                    }
                }
                closedir(d);
            }
            if (!found) {
                snprintf(cur, sizeof(cur), "%s", candidate);
                if (!create_parent && *next_p == '\0') break;
            }
        }
        p = next_p;
    }

    snprintf(out, out_size, "%s", cur);
}

/* ========================================================================
 * CRITICAL_SECTION & SRWLOCK
 * ======================================================================== */
static void ensure_cs_init(LPCRITICAL_SECTION cs) {
    if (!cs->initialized) {
        pthread_mutexattr_t attr;
        pthread_mutexattr_init(&attr);
        pthread_mutexattr_settype(&attr, PTHREAD_MUTEX_RECURSIVE);
        pthread_mutex_init(&cs->mutex, &attr);
        pthread_mutexattr_destroy(&attr);
        cs->initialized = 1;
    }
}

void InitializeCriticalSection(LPCRITICAL_SECTION cs) {
    if (!cs) return;
    cs->initialized = 0;
    ensure_cs_init(cs);
}
void InitializeCriticalSectionAndSpinCount(LPCRITICAL_SECTION cs, DWORD spin) {
    (void)spin;
    InitializeCriticalSection(cs);
}
void DeleteCriticalSection(LPCRITICAL_SECTION cs) {
    if (!cs || !cs->initialized) return;
    pthread_mutex_destroy(&cs->mutex);
    cs->initialized = 0;
}
void EnterCriticalSection(LPCRITICAL_SECTION cs) {
    if (!cs) return;
    ensure_cs_init(cs);
    pthread_mutex_lock(&cs->mutex);
}
BOOL TryEnterCriticalSection(LPCRITICAL_SECTION cs) {
    if (!cs) return FALSE;
    ensure_cs_init(cs);
    return pthread_mutex_trylock(&cs->mutex) == 0 ? TRUE : FALSE;
}
void LeaveCriticalSection(LPCRITICAL_SECTION cs) {
    if (!cs || !cs->initialized) return;
    pthread_mutex_unlock(&cs->mutex);
}

void InitializeSRWLock(PSRWLOCK lock) {
    if (lock) pthread_mutex_init(&lock->mu, NULL);
}
void AcquireSRWLockExclusive(PSRWLOCK lock) {
    if (lock) pthread_mutex_lock(&lock->mu);
}
BOOL TryAcquireSRWLockExclusive(PSRWLOCK lock) {
    return (lock && pthread_mutex_trylock(&lock->mu) == 0) ? TRUE : FALSE;
}
void ReleaseSRWLockExclusive(PSRWLOCK lock) {
    if (lock) pthread_mutex_unlock(&lock->mu);
}
void AcquireSRWLockShared(PSRWLOCK lock) {
    if (lock) pthread_mutex_lock(&lock->mu);
}
void ReleaseSRWLockShared(PSRWLOCK lock) {
    if (lock) pthread_mutex_unlock(&lock->mu);
}

void InitializeConditionVariable(PCONDITION_VARIABLE cv) {
    if (!cv) return;
    pthread_condattr_t ca;
    pthread_condattr_init(&ca);
    pthread_condattr_setclock(&ca, CLOCK_MONOTONIC);
    pthread_cond_init(&cv->cv, &ca);
    pthread_condattr_destroy(&ca);
    cv->initialized = 1;
}
void WakeConditionVariable(PCONDITION_VARIABLE cv) {
    if (cv && cv->initialized) pthread_cond_signal(&cv->cv);
}
void WakeAllConditionVariable(PCONDITION_VARIABLE cv) {
    if (cv && cv->initialized) pthread_cond_broadcast(&cv->cv);
}
static BOOL cond_wait_mu(PCONDITION_VARIABLE cv, pthread_mutex_t *mu, DWORD ms) {
    if (!cv || !mu) return FALSE;
    if (!cv->initialized) InitializeConditionVariable(cv);
    if (ms == INFINITE) {
        return pthread_cond_wait(&cv->cv, mu) == 0 ? TRUE : FALSE;
    }
    struct timespec dl;
    clock_gettime(CLOCK_MONOTONIC, &dl);
    dl.tv_sec  += (time_t)(ms / 1000u);
    dl.tv_nsec += (long)((ms % 1000u) * 1000000u);
    if (dl.tv_nsec >= 1000000000L) { dl.tv_sec += 1; dl.tv_nsec -= 1000000000L; }
    int rc = pthread_cond_timedwait(&cv->cv, mu, &dl);
    if (rc == ETIMEDOUT) { SetLastError(ERROR_TIMEOUT); return FALSE; }
    return rc == 0 ? TRUE : FALSE;
}
BOOL SleepConditionVariableSRW(PCONDITION_VARIABLE cv, PSRWLOCK lock, DWORD ms, ULONG flags) {
    (void)flags;
    return lock ? cond_wait_mu(cv, &lock->mu, ms) : FALSE;
}
BOOL SleepConditionVariableCS(PCONDITION_VARIABLE cv, PCRITICAL_SECTION cs, DWORD ms) {
    if (!cs) return FALSE;
    ensure_cs_init(cs);
    return cond_wait_mu(cv, &cs->mutex, ms);
}

BOOL InitOnceExecuteOnce(PINIT_ONCE once, PINIT_ONCE_FN fn, PVOID param, LPVOID *ctx) {
    if (!once || !fn) return FALSE;
    pthread_mutex_lock(&once->mu);
    if (!once->done) {
        if (fn(once, param, ctx)) once->done = 1;
    }
    int ok = once->done;
    pthread_mutex_unlock(&once->mu);
    return ok ? TRUE : FALSE;
}

/* ========================================================================
 * Time & Sleep
 * ======================================================================== */
BOOL QueryPerformanceCounter(LARGE_INTEGER *lpPerformanceCount) {
    struct timespec ts;
    clock_gettime(CLOCK_MONOTONIC, &ts);
    if (lpPerformanceCount)
        lpPerformanceCount->QuadPart = (LONGLONG)ts.tv_sec * 1000000000LL + (LONGLONG)ts.tv_nsec;
    return TRUE;
}

BOOL QueryPerformanceFrequency(LARGE_INTEGER *lpFrequency) {
    if (lpFrequency) lpFrequency->QuadPart = 1000000000LL;
    return TRUE;
}

ULONGLONG GetTickCount64(void) {
    struct timespec ts;
    clock_gettime(CLOCK_MONOTONIC, &ts);
    return (ULONGLONG)ts.tv_sec * 1000ULL + (ULONGLONG)(ts.tv_nsec / 1000000LL);
}

DWORD GetTickCount(void) {
    return (DWORD)GetTickCount64();
}

void Sleep(DWORD dwMilliseconds) {
    if (dwMilliseconds == 0) {
        sched_yield();
        return;
    }
    struct timespec ts;
    ts.tv_sec  = (time_t)(dwMilliseconds / 1000u);
    ts.tv_nsec = (long)((dwMilliseconds % 1000u) * 1000000u);
    while (nanosleep(&ts, &ts) == -1 && errno == EINTR) {}
}

#define EPOCH_DIFF_100NS 116444736000000000ULL

static void unix_sec_to_filetime(time_t sec, long nsec, LPFILETIME ft) {
    uint64_t t = (uint64_t)sec * 10000000ULL + (uint64_t)(nsec / 100L) + EPOCH_DIFF_100NS;
    ft->dwLowDateTime  = (DWORD)(t & 0xFFFFFFFFULL);
    ft->dwHighDateTime = (DWORD)(t >> 32);
}

void GetSystemTimeAsFileTime(LPFILETIME ft) {
    if (!ft) return;
    struct timespec ts;
    clock_gettime(CLOCK_REALTIME, &ts);
    unix_sec_to_filetime(ts.tv_sec, ts.tv_nsec, ft);
}

static void tm_to_systemtime(const struct tm *tmv, WORD ms, LPSYSTEMTIME st) {
    st->wYear         = (WORD)(tmv->tm_year + 1900);
    st->wMonth        = (WORD)(tmv->tm_mon + 1);
    st->wDayOfWeek    = (WORD)tmv->tm_wday;
    st->wDay          = (WORD)tmv->tm_mday;
    st->wHour         = (WORD)tmv->tm_hour;
    st->wMinute       = (WORD)tmv->tm_min;
    st->wSecond       = (WORD)tmv->tm_sec;
    st->wMilliseconds = ms;
}

void GetLocalTime(LPSYSTEMTIME st) {
    if (!st) return;
    struct timespec ts;
    struct tm tmv;
    clock_gettime(CLOCK_REALTIME, &ts);
    localtime_r(&ts.tv_sec, &tmv);
    tm_to_systemtime(&tmv, (WORD)(ts.tv_nsec / 1000000L), st);
}

void GetSystemTime(LPSYSTEMTIME st) {
    if (!st) return;
    struct timespec ts;
    struct tm tmv;
    clock_gettime(CLOCK_REALTIME, &ts);
    gmtime_r(&ts.tv_sec, &tmv);
    tm_to_systemtime(&tmv, (WORD)(ts.tv_nsec / 1000000L), st);
}

BOOL FileTimeToSystemTime(const FILETIME *ft, LPSYSTEMTIME st) {
    if (!ft || !st) return FALSE;
    uint64_t t = ((uint64_t)ft->dwHighDateTime << 32) | ft->dwLowDateTime;
    if (t < EPOCH_DIFF_100NS) t = EPOCH_DIFF_100NS;
    uint64_t u = t - EPOCH_DIFF_100NS;
    time_t sec = (time_t)(u / 10000000ULL);
    WORD ms = (WORD)((u % 10000000ULL) / 10000ULL);
    struct tm tmv;
    gmtime_r(&sec, &tmv);
    tm_to_systemtime(&tmv, ms, st);
    return TRUE;
}

BOOL SystemTimeToFileTime(const SYSTEMTIME *st, LPFILETIME ft) {
    if (!st || !ft) return FALSE;
    struct tm tmv;
    memset(&tmv, 0, sizeof(tmv));
    tmv.tm_year = (int)st->wYear - 1900;
    tmv.tm_mon  = (int)st->wMonth - 1;
    tmv.tm_mday = (int)st->wDay;
    tmv.tm_hour = (int)st->wHour;
    tmv.tm_min  = (int)st->wMinute;
    tmv.tm_sec  = (int)st->wSecond;
    time_t sec = timegm(&tmv);
    unix_sec_to_filetime(sec, (long)st->wMilliseconds * 1000000L, ft);
    return TRUE;
}

BOOL FileTimeToLocalFileTime(const FILETIME *ft, LPFILETIME local) {
    if (!ft || !local) return FALSE;
    *local = *ft;
    return TRUE;
}

/* ========================================================================
 * Handle table (Files, Events, Semaphores, Mutexes, Threads)
 * ======================================================================== */
enum {
    W32_MAGIC = 0x57333248u, /* 'W32H' */
    W32_FILE = 1,
    W32_EVENT = 2,
    W32_SEMAPHORE = 3,
    W32_MUTEX = 4,
    W32_THREAD = 5,
    W32_TIMER = 6
};

typedef struct W32Handle {
    uint32_t magic;
    int kind;
    int fd;
    pthread_mutex_t mu;
    pthread_cond_t  cv;
    int manual_reset;
    int signaled;
    LONG count;
    LONG max_count;
    pthread_t thread;
    int thread_done;
    int thread_detached;
    DWORD thread_exit;
    LPTHREAD_START_ROUTINE thread_fn;
    LPVOID thread_arg;
    struct timespec timer_deadline;
    int timer_armed;
} W32Handle;

static W32Handle *w32_alloc(int kind) {
    W32Handle *h = (W32Handle *)calloc(1, sizeof(W32Handle));
    if (!h) { SetLastError(ERROR_NOT_ENOUGH_MEMORY); return NULL; }
    h->magic = W32_MAGIC;
    h->kind = kind;
    h->fd = -1;
    if (kind != W32_FILE) {
        pthread_mutex_init(&h->mu, NULL);
        pthread_condattr_t ca;
        pthread_condattr_init(&ca);
        pthread_condattr_setclock(&ca, CLOCK_MONOTONIC);
        pthread_cond_init(&h->cv, &ca);
        pthread_condattr_destroy(&ca);
    }
    return h;
}

static W32Handle *w32_check(HANDLE handle) {
    if (!handle || handle == INVALID_HANDLE_VALUE ||
        handle == (HANDLE)(intptr_t)-2 || (uintptr_t)handle < 0x1000u)
        return NULL;
    W32Handle *h = (W32Handle *)handle;
    if (h->magic != W32_MAGIC) return NULL;
    return h;
}

HANDLE CreateEventA(LPSECURITY_ATTRIBUTES attr, BOOL manual_reset, BOOL initial_state, LPCSTR name) {
    (void)attr; (void)name;
    W32Handle *h = w32_alloc(W32_EVENT);
    if (!h) return NULL;
    h->manual_reset = manual_reset ? 1 : 0;
    h->signaled = initial_state ? 1 : 0;
    return (HANDLE)h;
}

HANDLE OpenEventA(DWORD desired_access, BOOL inherit, LPCSTR name) {
    (void)desired_access; (void)inherit; (void)name;
    SetLastError(ERROR_FILE_NOT_FOUND);
    return NULL;
}

BOOL SetEvent(HANDLE hEvent) {
    W32Handle *h = w32_check(hEvent);
    if (!h || h->kind != W32_EVENT) { SetLastError(ERROR_INVALID_HANDLE); return FALSE; }
    pthread_mutex_lock(&h->mu);
    h->signaled = 1;
    if (h->manual_reset) pthread_cond_broadcast(&h->cv);
    else pthread_cond_signal(&h->cv);
    pthread_mutex_unlock(&h->mu);
    return TRUE;
}

BOOL ResetEvent(HANDLE hEvent) {
    W32Handle *h = w32_check(hEvent);
    if (!h || h->kind != W32_EVENT) { SetLastError(ERROR_INVALID_HANDLE); return FALSE; }
    pthread_mutex_lock(&h->mu);
    h->signaled = 0;
    pthread_mutex_unlock(&h->mu);
    return TRUE;
}

HANDLE CreateSemaphoreA(LPSECURITY_ATTRIBUTES attr, LONG init_count, LONG max_count, LPCSTR name) {
    (void)attr; (void)name;
    W32Handle *h = w32_alloc(W32_SEMAPHORE);
    if (!h) return NULL;
    h->count = init_count;
    h->max_count = max_count > 0 ? max_count : 1;
    return (HANDLE)h;
}

BOOL ReleaseSemaphore(HANDLE hSem, LONG release_count, LPLONG prev_count) {
    W32Handle *h = w32_check(hSem);
    if (!h || h->kind != W32_SEMAPHORE) { SetLastError(ERROR_INVALID_HANDLE); return FALSE; }
    pthread_mutex_lock(&h->mu);
    if (prev_count) *prev_count = h->count;
    if (h->count + release_count > h->max_count) {
        pthread_mutex_unlock(&h->mu);
        SetLastError(ERROR_INVALID_PARAMETER);
        return FALSE;
    }
    h->count += release_count;
    pthread_cond_broadcast(&h->cv);
    pthread_mutex_unlock(&h->mu);
    return TRUE;
}

HANDLE CreateMutexA(LPSECURITY_ATTRIBUTES attr, BOOL initial_owner, LPCSTR name) {
    (void)attr; (void)name;
    W32Handle *h = w32_alloc(W32_MUTEX);
    if (!h) return NULL;
    h->signaled = initial_owner ? 0 : 1;
    return (HANDLE)h;
}

BOOL ReleaseMutex(HANDLE hMutex) {
    W32Handle *h = w32_check(hMutex);
    if (!h || h->kind != W32_MUTEX) { SetLastError(ERROR_INVALID_HANDLE); return FALSE; }
    pthread_mutex_lock(&h->mu);
    h->signaled = 1;
    pthread_cond_signal(&h->cv);
    pthread_mutex_unlock(&h->mu);
    return TRUE;
}

static void *w32_thread_trampoline(void *arg) {
    W32Handle *h = (W32Handle *)arg;
    DWORD ret = h->thread_fn ? h->thread_fn(h->thread_arg) : 0;
    pthread_mutex_lock(&h->mu);
    h->thread_exit = ret;
    h->thread_done = 1;
    pthread_cond_broadcast(&h->cv);
    int detached = h->thread_detached;
    pthread_mutex_unlock(&h->mu);
    if (detached) {
        pthread_cond_destroy(&h->cv);
        pthread_mutex_destroy(&h->mu);
        h->magic = 0;
        free(h);
    }
    return NULL;
}

HANDLE CreateThread(LPSECURITY_ATTRIBUTES attr, SIZE_T stack_size,
                    LPTHREAD_START_ROUTINE start, LPVOID param, DWORD flags, LPDWORD tid) {
    (void)attr; (void)flags;
    W32Handle *h = w32_alloc(W32_THREAD);
    if (!h) return NULL;
    h->thread_fn = start;
    h->thread_arg = param;
    pthread_attr_t pa;
    pthread_attr_init(&pa);
    if (stack_size > 0) {
        size_t min_sz = 1u << 20;
        if (stack_size < min_sz) stack_size = min_sz;
        pthread_attr_setstacksize(&pa, stack_size);
    }
    int rc = pthread_create(&h->thread, &pa, w32_thread_trampoline, h);
    pthread_attr_destroy(&pa);
    if (rc != 0) {
        pthread_cond_destroy(&h->cv);
        pthread_mutex_destroy(&h->mu);
        free(h);
        SetLastError(errno_to_win32(rc));
        return NULL;
    }
    if (tid) *tid = (DWORD)(uintptr_t)h->thread;
    return (HANDLE)h;
}

static void calc_deadline(DWORD ms, struct timespec *out) {
    clock_gettime(CLOCK_MONOTONIC, out);
    out->tv_sec  += (time_t)(ms / 1000u);
    out->tv_nsec += (long)((ms % 1000u) * 1000000u);
    if (out->tv_nsec >= 1000000000L) {
        out->tv_sec += 1;
        out->tv_nsec -= 1000000000L;
    }
}

DWORD WaitForSingleObject(HANDLE hHandle, DWORD dwMilliseconds) {
    W32Handle *h = w32_check(hHandle);
    if (!h) return WAIT_FAILED;
    if (h->kind == W32_FILE) return WAIT_OBJECT_0;
    if (h->kind == W32_TIMER) {
        pthread_mutex_lock(&h->mu);
        int armed = h->timer_armed;
        struct timespec target = h->timer_deadline;
        pthread_mutex_unlock(&h->mu);
        if (!armed) return WAIT_OBJECT_0;
        if (dwMilliseconds == 0) {
            struct timespec now;
            clock_gettime(CLOCK_MONOTONIC, &now);
            if (now.tv_sec > target.tv_sec ||
                (now.tv_sec == target.tv_sec && now.tv_nsec >= target.tv_nsec))
                return WAIT_OBJECT_0;
            return WAIT_TIMEOUT;
        }
        if (dwMilliseconds != INFINITE) {
            struct timespec limit;
            calc_deadline(dwMilliseconds, &limit);
            if (target.tv_sec > limit.tv_sec ||
                (target.tv_sec == limit.tv_sec && target.tv_nsec > limit.tv_nsec)) {
                while (clock_nanosleep(CLOCK_MONOTONIC, TIMER_ABSTIME, &limit, NULL) == EINTR) {}
                return WAIT_TIMEOUT;
            }
        }
        while (clock_nanosleep(CLOCK_MONOTONIC, TIMER_ABSTIME, &target, NULL) == EINTR) {}
        pthread_mutex_lock(&h->mu);
        h->timer_armed = 0;
        pthread_mutex_unlock(&h->mu);
        return WAIT_OBJECT_0;
    }

    struct timespec dl;
    if (dwMilliseconds != INFINITE && dwMilliseconds != 0)
        calc_deadline(dwMilliseconds, &dl);

    pthread_mutex_lock(&h->mu);
    for (;;) {
        int ready = 0;
        if (h->kind == W32_EVENT) {
            if (h->signaled) {
                if (!h->manual_reset) h->signaled = 0;
                ready = 1;
            }
        } else if (h->kind == W32_SEMAPHORE) {
            if (h->count > 0) {
                h->count--;
                ready = 1;
            }
        } else if (h->kind == W32_MUTEX) {
            if (h->signaled) {
                h->signaled = 0;
                ready = 1;
            }
        } else if (h->kind == W32_THREAD) {
            if (h->thread_done) ready = 1;
        }
        if (ready) {
            pthread_mutex_unlock(&h->mu);
            return WAIT_OBJECT_0;
        }
        if (dwMilliseconds == 0) {
            pthread_mutex_unlock(&h->mu);
            return WAIT_TIMEOUT;
        }
        int rc = (dwMilliseconds == INFINITE)
            ? pthread_cond_wait(&h->cv, &h->mu)
            : pthread_cond_timedwait(&h->cv, &h->mu, &dl);
        if (rc == ETIMEDOUT) {
            pthread_mutex_unlock(&h->mu);
            return WAIT_TIMEOUT;
        }
    }
}

DWORD WaitForMultipleObjects(DWORD nCount, const HANDLE *lpHandles, BOOL bWaitAll, DWORD dwMilliseconds) {
    if (!lpHandles || nCount == 0) return WAIT_FAILED;
    ULONGLONG start = (dwMilliseconds == INFINITE || dwMilliseconds == 0) ? 0 : GetTickCount64();
    if (bWaitAll) {
        for (DWORD i = 0; i < nCount; ++i) {
            DWORD rem = dwMilliseconds;
            if (dwMilliseconds != INFINITE && dwMilliseconds != 0) {
                ULONGLONG el = GetTickCount64() - start;
                if (el >= dwMilliseconds) return WAIT_TIMEOUT;
                rem = (DWORD)(dwMilliseconds - el);
            }
            DWORD r = WaitForSingleObject(lpHandles[i], rem);
            if (r != WAIT_OBJECT_0) return r;
        }
        return WAIT_OBJECT_0;
    }
    for (;;) {
        for (DWORD i = 0; i < nCount; ++i) {
            if (WaitForSingleObject(lpHandles[i], 0) == WAIT_OBJECT_0)
                return WAIT_OBJECT_0 + i;
        }
        if (dwMilliseconds == 0) return WAIT_TIMEOUT;
        if (dwMilliseconds != INFINITE && (GetTickCount64() - start) >= dwMilliseconds)
            return WAIT_TIMEOUT;
        Sleep(1);
    }
}

BOOL SetThreadPriority(HANDLE hThread, int nPriority) { (void)hThread; (void)nPriority; return TRUE; }
DWORD GetCurrentThreadId(void) { return (DWORD)syscall(SYS_gettid); }
DWORD GetCurrentProcessId(void) { return (DWORD)getpid(); }
HANDLE GetCurrentThread(void) { return (HANDLE)(intptr_t)-2; }
HANDLE GetCurrentProcess(void) { return (HANDLE)(intptr_t)-1; }
BOOL TerminateProcess(HANDLE hProcess, UINT uExitCode) { (void)hProcess; _exit((int)uExitCode); return TRUE; }
BOOL SwitchToThread(void) { sched_yield(); return TRUE; }
void ExitThread(DWORD dwExitCode) { pthread_exit((void *)(uintptr_t)dwExitCode); }
HMODULE GetModuleHandleA(LPCSTR lpModuleName) { (void)lpModuleName; return (HMODULE)(uintptr_t)1; }
BOOL SetThreadStackGuarantee(PULONG StackSizeInBytes) { (void)StackSizeInBytes; return TRUE; }

DWORD SleepEx(DWORD dwMilliseconds, BOOL bAlertable) { (void)bAlertable; Sleep(dwMilliseconds); return 0; }
DWORD WaitForSingleObjectEx(HANDLE hHandle, DWORD dwMilliseconds, BOOL bAlertable) {
    (void)bAlertable; return WaitForSingleObject(hHandle, dwMilliseconds);
}
DWORD WaitForMultipleObjectsEx(DWORD nCount, const HANDLE *lpHandles, BOOL bWaitAll, DWORD dwMilliseconds, BOOL bAlertable) {
    (void)bAlertable; return WaitForMultipleObjects(nCount, lpHandles, bWaitAll, dwMilliseconds);
}
DWORD MsgWaitForMultipleObjects(DWORD nCount, const HANDLE *lpHandles, BOOL bWaitAll, DWORD dwMilliseconds, DWORD dwWakeMask) {
    (void)dwWakeMask;
    if (nCount == 0) {
        if (dwMilliseconds && dwMilliseconds != INFINITE) Sleep(dwMilliseconds);
        return WAIT_TIMEOUT;
    }
    if (nCount == 1 && lpHandles)
        return WaitForSingleObject(lpHandles[0], dwMilliseconds);
    return WaitForMultipleObjects(nCount, lpHandles, bWaitAll, dwMilliseconds);
}
HANDLE CreateWaitableTimerExW(LPSECURITY_ATTRIBUTES lpTimerAttributes, LPCWSTR lpTimerName, DWORD dwFlags, DWORD dwDesiredAccess) {
    (void)lpTimerAttributes; (void)lpTimerName; (void)dwFlags; (void)dwDesiredAccess;
    W32Handle *h = w32_alloc(W32_TIMER);
    return (HANDLE)h;
}
BOOL SetWaitableTimer(HANDLE hTimer, const LARGE_INTEGER *lpDueTime, LONG lPeriod,
                      PTIMERAPCROUTINE pfnCompletionRoutine, LPVOID lpArgToCompletionRoutine, BOOL fResume) {
    (void)lPeriod; (void)pfnCompletionRoutine; (void)lpArgToCompletionRoutine; (void)fResume;
    W32Handle *h = w32_check(hTimer);
    if (!h || h->kind != W32_TIMER || !lpDueTime) return FALSE;
    struct timespec now;
    clock_gettime(CLOCK_MONOTONIC, &now);
    int64_t rel_ns = 0;
    if (lpDueTime->QuadPart < 0)
        rel_ns = (-lpDueTime->QuadPart) * 100LL;
    int64_t total_ns = (int64_t)now.tv_nsec + (rel_ns % 1000000000LL);
    struct timespec target;
    target.tv_sec  = now.tv_sec + (time_t)(rel_ns / 1000000000LL) + (time_t)(total_ns / 1000000000LL);
    target.tv_nsec = (long)(total_ns % 1000000000LL);
    pthread_mutex_lock(&h->mu);
    h->timer_deadline = target;
    h->timer_armed = 1;
    pthread_mutex_unlock(&h->mu);
    return TRUE;
}
BOOL GetExitCodeThread(HANDLE hThread, LPDWORD lpExitCode) {
    W32Handle *h = w32_check(hThread);
    if (!h || h->kind != W32_THREAD || !lpExitCode) return FALSE;
    pthread_mutex_lock(&h->mu);
    *lpExitCode = h->thread_done ? h->thread_exit : STILL_ACTIVE;
    pthread_mutex_unlock(&h->mu);
    return TRUE;
}
DWORD ResumeThread(HANDLE hThread) { (void)hThread; return 0; }
DWORD SuspendThread(HANDLE hThread) { (void)hThread; return 0; }
BOOL DuplicateHandle(HANDLE sp, HANDLE s, HANDLE tp, LPHANDLE dst, DWORD acc, BOOL inh, DWORD opt) {
    (void)sp; (void)tp; (void)acc; (void)inh; (void)opt;
    if (!dst) return FALSE;
    if (s == (HANDLE)(intptr_t)-2 || s == (HANDLE)(intptr_t)-1) {
        *dst = s;
        return TRUE;
    }
    W32Handle *h = w32_check(s);
    if (!h) return FALSE;
    if (h->kind == W32_FILE) {
        int nfd = dup(h->fd);
        if (nfd < 0) return FALSE;
        W32Handle *nh = w32_alloc(W32_FILE);
        if (!nh) { close(nfd); return FALSE; }
        nh->fd = nfd;
        *dst = (HANDLE)nh;
        return TRUE;
    }
    *dst = s;
    return TRUE;
}
HANDLE CreateTimerQueue(void) { return (HANDLE)(uintptr_t)0x544D5101u; }
BOOL DeleteTimerQueueEx(HANDLE tq, HANDLE ev) { (void)tq; (void)ev; return TRUE; }
BOOL CreateTimerQueueTimer(PHANDLE phNewTimer, HANDLE tq, WAITORTIMERCALLBACK cb,
                           PVOID param, DWORD due, DWORD period, ULONG flags) {
    (void)tq; (void)cb; (void)param; (void)due; (void)period; (void)flags;
    if (phNewTimer) *phNewTimer = (HANDLE)(uintptr_t)0x544D5201u;
    return TRUE;
}
BOOL DeleteTimerQueueTimer(HANDLE tq, HANDLE t, HANDLE ev) { (void)tq; (void)t; (void)ev; return TRUE; }
BOOL TrySubmitThreadpoolCallback(PTP_SIMPLE_CALLBACK pfns, PVOID pv, PVOID pcbe) {
    (void)pcbe;
    if (pfns) pfns(NULL, pv);
    return TRUE;
}
/* ========================================================================
 * Linux SIGSEGV -> Win32 VEH bridge (NV2A MMIO traps & xbox_ram_delta)
 * ======================================================================== */
#define MAX_VEH_HANDLERS 8
static PVECTORED_EXCEPTION_HANDLER s_veh[MAX_VEH_HANDLERS];
static int s_veh_count = 0;
static int s_sigsegv_installed = 0;

static void linux_sigsegv_handler(int sig, siginfo_t *si, void *ucontext_ptr) {
    (void)sig;
    ucontext_t *uc = (ucontext_t *)ucontext_ptr;
    EXCEPTION_RECORD rec;
    CONTEXT ctx;
    EXCEPTION_POINTERS ep;
    memset(&rec, 0, sizeof(rec));
    memset(&ctx, 0, sizeof(ctx));

    rec.ExceptionCode = EXCEPTION_ACCESS_VIOLATION;
    rec.ExceptionAddress = (PVOID)(uintptr_t)uc->uc_mcontext.gregs[REG_RIP];
    rec.NumberParameters = 2;
    /* x86 page fault error bit 1 (0x2) = write access */
    rec.ExceptionInformation[0] = (uc->uc_mcontext.gregs[REG_ERR] & 2) ? 1u : 0u;
    rec.ExceptionInformation[1] = (ULONG_PTR)si->si_addr;

    ctx.ContextFlags = CONTEXT_FULL;
    ctx.Rip    = (DWORD64)uc->uc_mcontext.gregs[REG_RIP];
    ctx.Rsp    = (DWORD64)uc->uc_mcontext.gregs[REG_RSP];
    ctx.Rbp    = (DWORD64)uc->uc_mcontext.gregs[REG_RBP];
    ctx.Rax    = (DWORD64)uc->uc_mcontext.gregs[REG_RAX];
    ctx.Rbx    = (DWORD64)uc->uc_mcontext.gregs[REG_RBX];
    ctx.Rcx    = (DWORD64)uc->uc_mcontext.gregs[REG_RCX];
    ctx.Rdx    = (DWORD64)uc->uc_mcontext.gregs[REG_RDX];
    ctx.Rsi    = (DWORD64)uc->uc_mcontext.gregs[REG_RSI];
    ctx.Rdi    = (DWORD64)uc->uc_mcontext.gregs[REG_RDI];
    ctx.R8     = (DWORD64)uc->uc_mcontext.gregs[REG_R8];
    ctx.R9     = (DWORD64)uc->uc_mcontext.gregs[REG_R9];
    ctx.R10    = (DWORD64)uc->uc_mcontext.gregs[REG_R10];
    ctx.R11    = (DWORD64)uc->uc_mcontext.gregs[REG_R11];
    ctx.R12    = (DWORD64)uc->uc_mcontext.gregs[REG_R12];
    ctx.R13    = (DWORD64)uc->uc_mcontext.gregs[REG_R13];
    ctx.R14    = (DWORD64)uc->uc_mcontext.gregs[REG_R14];
    ctx.R15    = (DWORD64)uc->uc_mcontext.gregs[REG_R15];
    ctx.EFlags = (DWORD)uc->uc_mcontext.gregs[REG_EFL];
    if (uc->uc_mcontext.fpregs) {
        memcpy(&ctx.Xmm0, uc->uc_mcontext.fpregs->_xmm, 16 * sizeof(M128A));
    }

    ep.ExceptionRecord = &rec;
    ep.ContextRecord = &ctx;

    for (int i = 0; i < s_veh_count; ++i) {
        if (s_veh[i] && s_veh[i](&ep) == EXCEPTION_CONTINUE_EXECUTION) {
            uc->uc_mcontext.gregs[REG_RIP] = (greg_t)ctx.Rip;
            uc->uc_mcontext.gregs[REG_RSP] = (greg_t)ctx.Rsp;
            uc->uc_mcontext.gregs[REG_RBP] = (greg_t)ctx.Rbp;
            uc->uc_mcontext.gregs[REG_RAX] = (greg_t)ctx.Rax;
            uc->uc_mcontext.gregs[REG_RBX] = (greg_t)ctx.Rbx;
            uc->uc_mcontext.gregs[REG_RCX] = (greg_t)ctx.Rcx;
            uc->uc_mcontext.gregs[REG_RDX] = (greg_t)ctx.Rdx;
            uc->uc_mcontext.gregs[REG_RSI] = (greg_t)ctx.Rsi;
            uc->uc_mcontext.gregs[REG_RDI] = (greg_t)ctx.Rdi;
            uc->uc_mcontext.gregs[REG_R8]  = (greg_t)ctx.R8;
            uc->uc_mcontext.gregs[REG_R9]  = (greg_t)ctx.R9;
            uc->uc_mcontext.gregs[REG_R10] = (greg_t)ctx.R10;
            uc->uc_mcontext.gregs[REG_R11] = (greg_t)ctx.R11;
            uc->uc_mcontext.gregs[REG_R12] = (greg_t)ctx.R12;
            uc->uc_mcontext.gregs[REG_R13] = (greg_t)ctx.R13;
            uc->uc_mcontext.gregs[REG_R14] = (greg_t)ctx.R14;
            uc->uc_mcontext.gregs[REG_R15] = (greg_t)ctx.R15;
            uc->uc_mcontext.gregs[REG_EFL] = (greg_t)ctx.EFlags;
            if (uc->uc_mcontext.fpregs) {
                memcpy(uc->uc_mcontext.fpregs->_xmm, &ctx.Xmm0, 16 * sizeof(M128A));
            }
            return;
        }
    }

    /* Unhandled fault: print Linux symbol/backtrace, restore default handler and re-raise */
    {
        void *rip = (void *)(uintptr_t)uc->uc_mcontext.gregs[REG_RIP];
        Dl_info di;
        memset(&di, 0, sizeof(di));
        dladdr(rip, &di);
        fprintf(stderr, "[LINUX-SIGSEGV] addr=%p rip=%p (%s + %p in %s)\n",
                si->si_addr, rip,
                di.dli_sname ? di.dli_sname : "?",
                di.dli_fbase ? (void *)((char *)rip - (char *)di.dli_fbase) : NULL,
                di.dli_fname ? di.dli_fname : "?");
        void *bt[24];
        int n = backtrace(bt, 24);
        backtrace_symbols_fd(bt, n, STDERR_FILENO);
        fflush(stderr);
    }
    signal(SIGSEGV, SIG_DFL);
    raise(SIGSEGV);
}

PVOID AddVectoredExceptionHandler(ULONG First, PVECTORED_EXCEPTION_HANDLER Handler) {
    if (!Handler || s_veh_count >= MAX_VEH_HANDLERS) return NULL;
    if (First) {
        memmove(&s_veh[1], &s_veh[0], (size_t)s_veh_count * sizeof(s_veh[0]));
        s_veh[0] = Handler;
    } else {
        s_veh[s_veh_count] = Handler;
    }
    s_veh_count++;
    if (!s_sigsegv_installed) {
        struct sigaction sa;
        memset(&sa, 0, sizeof(sa));
        sa.sa_sigaction = linux_sigsegv_handler;
        sa.sa_flags = SA_SIGINFO | SA_NODEFER;
        sigaction(SIGSEGV, &sa, NULL);
        s_sigsegv_installed = 1;
    }
    return (PVOID)Handler;
}

ULONG RemoveVectoredExceptionHandler(PVOID Handle) {
    for (int i = 0; i < s_veh_count; ++i) {
        if ((PVOID)s_veh[i] == Handle) {
            memmove(&s_veh[i], &s_veh[i + 1], (size_t)(s_veh_count - i - 1) * sizeof(s_veh[0]));
            s_veh_count--;
            return 1;
        }
    }
    return 0;
}

static WCHAR s_cmdline_w[2048] = L"DOA3";
static char  s_cmdline_a[2048] = "DOA3";

void doa3_linux_set_cmdline(int argc, char **argv) {
    char buf[2048];
    size_t pos = 0;
    buf[0] = '\0';
    for (int i = 0; i < argc && pos + 4 < sizeof(buf); ++i) {
        if (i > 0) buf[pos++] = ' ';
        int quote = (strchr(argv[i], ' ') != NULL);
        if (quote) buf[pos++] = '"';
        size_t l = strlen(argv[i]);
        if (pos + l + 2 >= sizeof(buf)) l = sizeof(buf) - pos - 3;
        memcpy(buf + pos, argv[i], l);
        pos += l;
        if (quote) buf[pos++] = '"';
        buf[pos] = '\0';
    }
    snprintf(s_cmdline_a, sizeof(s_cmdline_a), "%s", buf);
    MultiByteToWideChar(CP_UTF8, 0, buf, -1, s_cmdline_w, (int)(sizeof(s_cmdline_w) / sizeof(WCHAR)));
}

LPWSTR GetCommandLineW(void) { return s_cmdline_w; }
LPSTR GetCommandLineA(void)  { return s_cmdline_a; }

/* Counts (out == NULL) or copies a command line's arguments: split at spaces
 * and tabs outside double quotes, the quotes dropped. Returns the count;
 * *chars gets the characters needed, each argument's end included. */
static int split_cmdline(LPCWSTR s, LPWSTR *out, WCHAR *buf, size_t *chars) {
    int n = 0;
    size_t c = 0;
    while (*s) {
        int quoted = 0;
        while (*s == L' ' || *s == L'\t') s++;
        if (!*s) break;
        if (out) out[n] = buf + c;
        for (; *s && (quoted || (*s != L' ' && *s != L'\t')); s++) {
            if (*s == L'"') { quoted = !quoted; continue; }
            if (buf) buf[c] = *s;
            c++;
        }
        if (buf) buf[c] = 0;
        c++;
        n++;
    }
    *chars = c;
    return n;
}

LPWSTR *CommandLineToArgvW(LPCWSTR lpCmdLine, int *pNumArgs) {
    size_t chars = 0;
    int n;
    LPWSTR *argv;
    if (!pNumArgs) return NULL;
    if (!lpCmdLine) lpCmdLine = s_cmdline_w;
    n = split_cmdline(lpCmdLine, NULL, NULL, &chars);
    argv = (LPWSTR *)malloc(sizeof(LPWSTR) * (size_t)(n + 1) + sizeof(WCHAR) * (chars + 1));
    if (!argv) return NULL;
    split_cmdline(lpCmdLine, argv, (WCHAR *)(argv + n + 1), &chars);
    argv[n] = NULL;
    *pNumArgs = n;
    return argv;
}

static void w2a_path(LPCWSTR w, char *out, size_t out_sz);

FILE *doa3_linux_fopen(const char *path, const char *mode) {
    if (!path || !mode) { errno = EINVAL; return NULL; }
    if (strncmp(path, "/proc/", 6) == 0 ||
        strncmp(path, "/sys/", 5) == 0 ||
        strncmp(path, "/dev/", 5) == 0) {
        return fopen(path, mode);
    }
    char resolved[PATH_MAX];
    int creating = (strchr(mode, 'w') != NULL || strchr(mode, 'a') != NULL);
    resolve_ci_path(path, resolved, sizeof(resolved), creating);
    return fopen(resolved, mode);
}

FILE *_wfopen(const wchar_t *path, const wchar_t *mode) {
    char p[PATH_MAX], resolved[PATH_MAX], m[32];
    w2a_path(path, p, sizeof(p));
    w2a_path(mode, m, sizeof(m));
    int creating = (strchr(m, 'w') != NULL || strchr(m, 'a') != NULL);
    resolve_ci_path(p, resolved, sizeof(resolved), creating);
    return fopen(resolved, m);
}

int _wfopen_s(FILE **f, const wchar_t *path, const wchar_t *mode) {
    if (!f) return EINVAL;
    *f = _wfopen(path, mode);
    return *f ? 0 : errno;
}

BOOL SetCurrentDirectoryW(LPCWSTR lpPathName) {
    char p[PATH_MAX];
    w2a_path(lpPathName, p, sizeof(p));
    return SetCurrentDirectoryA(p);
}
DWORD GetFileType(HANDLE hFile) {
    W32Handle *h = w32_check(hFile);
    if (!h || h->kind != W32_FILE) return FILE_TYPE_UNKNOWN;
    struct stat st;
    if (fstat(h->fd, &st) != 0) return FILE_TYPE_UNKNOWN;
    return S_ISREG(st.st_mode) || S_ISDIR(st.st_mode) ? FILE_TYPE_DISK : FILE_TYPE_CHAR;
}
DWORD GetFinalPathNameByHandleA(HANDLE hFile, LPSTR lpszFilePath, DWORD cchFilePath, DWORD dwFlags) {
    (void)dwFlags;
    W32Handle *h = w32_check(hFile);
    if (!h || h->kind != W32_FILE || !lpszFilePath || cchFilePath == 0) return 0;
    char linkp[64], target[PATH_MAX];
    snprintf(linkp, sizeof(linkp), "/proc/self/fd/%d", h->fd);
    ssize_t n = readlink(linkp, target, sizeof(target) - 1);
    if (n <= 0) return 0;
    target[n] = '\0';
    if ((DWORD)n >= cchFilePath) return (DWORD)(n + 1);
    memcpy(lpszFilePath, target, (size_t)n + 1);
    return (DWORD)n;
}
DWORD GetFinalPathNameByHandleW(HANDLE hFile, LPWSTR lpszFilePath, DWORD cchFilePath, DWORD dwFlags) {
    char tmp[PATH_MAX];
    DWORD n = GetFinalPathNameByHandleA(hFile, tmp, sizeof(tmp), dwFlags);
    if (!n || !lpszFilePath || !cchFilePath) return 0;
    int w = MultiByteToWideChar(CP_UTF8, 0, tmp, -1, lpszFilePath, (int)cchFilePath);
    return w > 0 ? (DWORD)(w - 1) : 0;
}

/* ========================================================================
 * Win32 Fibers via System V x86-64 assembly (fiber_switch_x86_64.S)
 * ======================================================================== */
extern void doa3_fiber_switch(void **from_sp, void *to_sp);
extern void doa3_fiber_trampoline(void);

typedef struct W32Fiber {
    void *sp;
    void *stack_mem;
    size_t stack_alloc;
} W32Fiber;

static _Thread_local W32Fiber *tls_cur_fiber = NULL;

LPVOID ConvertThreadToFiber(LPVOID lpParameter) {
    (void)lpParameter;
    if (!tls_cur_fiber) {
        tls_cur_fiber = (W32Fiber *)calloc(1, sizeof(W32Fiber));
    }
    return (LPVOID)tls_cur_fiber;
}

LPVOID GetCurrentFiber(void) {
    return (LPVOID)tls_cur_fiber;
}

LPVOID CreateFiber(SIZE_T dwStackSize, LPFIBER_START_ROUTINE lpStartAddress, LPVOID lpParameter) {
    size_t guard = (size_t)sysconf(_SC_PAGESIZE);
    size_t req = dwStackSize ? (size_t)dwStackSize : (8u << 20);
    req = (req + guard - 1u) & ~(guard - 1u);
    size_t total = req + guard;
    void *mem = mmap(NULL, total, PROT_READ | PROT_WRITE, MAP_PRIVATE | MAP_ANONYMOUS, -1, 0);
    if (mem == MAP_FAILED) { SetLastError(ERROR_NOT_ENOUGH_MEMORY); return NULL; }
    mprotect(mem, guard, PROT_NONE);
    W32Fiber *f = (W32Fiber *)calloc(1, sizeof(W32Fiber));
    if (!f) { munmap(mem, total); return NULL; }
    f->stack_mem = mem;
    f->stack_alloc = total;
    uintptr_t top = ((uintptr_t)mem + total) & ~(uintptr_t)15u;
    /* Frame popped by doa3_fiber_switch: r15, r14, r13 (entry), r12 (param), rbx, rbp, ret (trampoline), pad */
    top -= 64u;
    uint64_t *frame = (uint64_t *)top;
    memset(frame, 0, 64u);
    frame[2] = (uint64_t)(uintptr_t)lpStartAddress;    /* r13 */
    frame[3] = (uint64_t)(uintptr_t)lpParameter;       /* r12 */
    frame[6] = (uint64_t)(uintptr_t)doa3_fiber_trampoline;
    f->sp = (void *)top;
    return (LPVOID)f;
}

void SwitchToFiber(LPVOID lpFiber) {
    W32Fiber *to = (W32Fiber *)lpFiber;
    if (!to) return;
    if (!tls_cur_fiber) ConvertThreadToFiber(NULL);
    W32Fiber *from = tls_cur_fiber;
    if (from == to) return;
    tls_cur_fiber = to;
    doa3_fiber_switch(&from->sp, to->sp);
}

void DeleteFiber(LPVOID lpFiber) {
    W32Fiber *f = (W32Fiber *)lpFiber;
    if (!f) return;
    if (f->stack_mem) munmap(f->stack_mem, f->stack_alloc);
    if (tls_cur_fiber == f) tls_cur_fiber = NULL;
    free(f);
}

BOOL CloseHandle(HANDLE hObject) {
    W32Handle *h = w32_check(hObject);
    if (!h) return FALSE;
    if (h->kind == W32_FILE) {
        if (h->fd >= 0) close(h->fd);
        h->magic = 0;
        free(h);
        return TRUE;
    }
    if (h->kind == W32_THREAD) {
        pthread_mutex_lock(&h->mu);
        if (!h->thread_done) {
            h->thread_detached = 1;
            pthread_detach(h->thread);
            pthread_mutex_unlock(&h->mu);
            return TRUE;
        }
        pthread_mutex_unlock(&h->mu);
        pthread_join(h->thread, NULL);
    }
    pthread_cond_destroy(&h->cv);
    pthread_mutex_destroy(&h->mu);
    h->magic = 0;
    free(h);
    return TRUE;
}

/* ========================================================================
 * VirtualAlloc / VirtualProtect / VirtualFree
 * ======================================================================== */
static int win32_prot_to_posix(DWORD prot) {
    switch (prot & 0xFFu) {
    case PAGE_NOACCESS:          return PROT_NONE;
    case PAGE_READONLY:          return PROT_READ;
    case PAGE_READWRITE:
    case PAGE_WRITECOPY:         return PROT_READ | PROT_WRITE;
    case PAGE_EXECUTE:           return PROT_EXEC;
    case PAGE_EXECUTE_READ:      return PROT_READ | PROT_EXEC;
    case PAGE_EXECUTE_READWRITE: return PROT_READ | PROT_WRITE | PROT_EXEC;
    default:                     return PROT_READ | PROT_WRITE;
    }
}

typedef struct VAllocRec {
    void *addr;
    size_t size;
} VAllocRec;
static pthread_mutex_t g_valloc_mu = PTHREAD_MUTEX_INITIALIZER;
static VAllocRec g_vallocs[1024];
static int g_valloc_count = 0;

LPVOID VirtualAlloc(LPVOID lpAddress, SIZE_T dwSize, DWORD flAllocationType, DWORD flProtect) {
    if (dwSize == 0) { SetLastError(ERROR_INVALID_PARAMETER); return NULL; }
    size_t page = (size_t)sysconf(_SC_PAGESIZE);
    size_t sz = (dwSize + page - 1u) & ~(page - 1u);
    int prot = win32_prot_to_posix(flProtect);

    if ((flAllocationType & MEM_COMMIT) && !(flAllocationType & MEM_RESERVE) && lpAddress) {
        uintptr_t base = (uintptr_t)lpAddress & ~(page - 1u);
        size_t len = (((uintptr_t)lpAddress + dwSize) - base + page - 1u) & ~(page - 1u);
        if (mprotect((void *)base, len, prot) != 0) {
            SetLastError(errno_to_win32(errno));
            return NULL;
        }
        return lpAddress;
    }

    int flags = MAP_PRIVATE | MAP_ANONYMOUS;
    void *p = mmap(lpAddress, sz, (flAllocationType & MEM_COMMIT) ? prot : PROT_NONE, flags, -1, 0);
    if (p == MAP_FAILED) {
        SetLastError(errno_to_win32(errno));
        return NULL;
    }
    if (lpAddress) {
        uintptr_t req_aligned = (uintptr_t)lpAddress & ~(page - 1u);
        if ((uintptr_t)p != req_aligned) {
            /* Win32 VirtualAlloc with MEM_RESERVE at an already-occupied address
             * fails (returning NULL) instead of relocating elsewhere. Returning
             * NULL lets callers fall back to VirtualAlloc(addr, sz, MEM_COMMIT, ...). */
            munmap(p, sz);
            SetLastError(487u /* ERROR_INVALID_ADDRESS */);
            return NULL;
        }
    }
    pthread_mutex_lock(&g_valloc_mu);
    if (g_valloc_count < 1024) {
        g_vallocs[g_valloc_count].addr = p;
        g_vallocs[g_valloc_count].size = sz;
        g_valloc_count++;
    }
    pthread_mutex_unlock(&g_valloc_mu);
    return p;
}

BOOL VirtualFree(LPVOID lpAddress, SIZE_T dwSize, DWORD dwFreeType) {
    if (!lpAddress) return FALSE;
    if (dwFreeType & MEM_DECOMMIT) {
        if (dwSize > 0) madvise(lpAddress, dwSize, MADV_DONTNEED);
        return TRUE;
    }
    size_t sz = dwSize;
    pthread_mutex_lock(&g_valloc_mu);
    for (int i = 0; i < g_valloc_count; ++i) {
        if (g_vallocs[i].addr == lpAddress) {
            sz = g_vallocs[i].size;
            g_vallocs[i] = g_vallocs[--g_valloc_count];
            break;
        }
    }
    pthread_mutex_unlock(&g_valloc_mu);
    if (sz == 0) return TRUE;
    return munmap(lpAddress, sz) == 0 ? TRUE : FALSE;
}

BOOL VirtualProtect(LPVOID lpAddress, SIZE_T dwSize, DWORD flNewProtect, LPDWORD lpflOldProtect) {
    if (!lpAddress || dwSize == 0) return FALSE;
    size_t page = (size_t)sysconf(_SC_PAGESIZE);
    uintptr_t base = (uintptr_t)lpAddress & ~(page - 1u);
    size_t len = (((uintptr_t)lpAddress + dwSize) - base + page - 1u) & ~(page - 1u);
    if (lpflOldProtect) *lpflOldProtect = PAGE_READWRITE;
    if (mprotect((void *)base, len, win32_prot_to_posix(flNewProtect)) != 0) {
        SetLastError(errno_to_win32(errno));
        return FALSE;
    }
    return TRUE;
}

SIZE_T VirtualQuery(LPCVOID lpAddress, PMEMORY_BASIC_INFORMATION lpBuffer, SIZE_T dwLength) {
    if (!lpBuffer || dwLength < sizeof(MEMORY_BASIC_INFORMATION)) return 0;
    memset(lpBuffer, 0, sizeof(*lpBuffer));
    uintptr_t addr = (uintptr_t)lpAddress;
    FILE *f = fopen("/proc/self/maps", "r");
    if (!f) return 0;
    char line[512];
    while (fgets(line, sizeof(line), f)) {
        unsigned long long lo = 0, hi = 0;
        char perms[8] = {0};
        if (sscanf(line, "%llx-%llx %7s", &lo, &hi, perms) == 3) {
            if (addr >= (uintptr_t)lo && addr < (uintptr_t)hi) {
                lpBuffer->BaseAddress = (PVOID)(uintptr_t)lo;
                lpBuffer->AllocationBase = (PVOID)(uintptr_t)lo;
                lpBuffer->RegionSize = (SIZE_T)(hi - lo);
                lpBuffer->State = MEM_COMMIT;
                DWORD prot = PAGE_NOACCESS;
                if (perms[0] == 'r' && perms[1] == 'w' && perms[2] == 'x') prot = PAGE_EXECUTE_READWRITE;
                else if (perms[0] == 'r' && perms[2] == 'x') prot = PAGE_EXECUTE_READ;
                else if (perms[0] == 'r' && perms[1] == 'w') prot = PAGE_READWRITE;
                else if (perms[0] == 'r') prot = PAGE_READONLY;
                lpBuffer->Protect = prot;
                lpBuffer->AllocationProtect = prot;
                fclose(f);
                return sizeof(*lpBuffer);
            }
        }
    }
    fclose(f);
    lpBuffer->BaseAddress = (PVOID)(addr & ~(uintptr_t)0xFFFu);
    lpBuffer->State = MEM_FREE;
    lpBuffer->Protect = PAGE_NOACCESS;
    lpBuffer->RegionSize = 0x10000000u;
    return sizeof(*lpBuffer);
}

static void w2a_path(LPCWSTR w, char *out, size_t out_sz) {
    if (!w) { out[0] = '\0'; return; }
    WideCharToMultiByte(CP_UTF8, 0, w, -1, out, (int)out_sz, NULL, NULL);
}

BOOL SetFileInformationByHandle(HANDLE hFile, FILE_INFO_BY_HANDLE_CLASS cls, LPVOID info, DWORD size) {
    W32Handle *h = w32_check(hFile);
    if (!h || h->kind != W32_FILE || !info) return FALSE;
    if (cls == FileEndOfFileInfo && size >= sizeof(FILE_END_OF_FILE_INFO)) {
        FILE_END_OF_FILE_INFO *e = (FILE_END_OF_FILE_INFO *)info;
        return ftruncate(h->fd, (off_t)e->EndOfFile.QuadPart) == 0 ? TRUE : FALSE;
    }
    if (cls == FileDispositionInfo && size >= sizeof(FILE_DISPOSITION_INFO)) {
        FILE_DISPOSITION_INFO *d = (FILE_DISPOSITION_INFO *)info;
        if (d->DeleteFile) {
            char linkp[64], target[PATH_MAX];
            snprintf(linkp, sizeof(linkp), "/proc/self/fd/%d", h->fd);
            ssize_t n = readlink(linkp, target, sizeof(target) - 1);
            if (n > 0) { target[n] = '\0'; unlink(target); }
        }
        return TRUE;
    }
    return TRUE;
}

BOOL GetFileInformationByHandleEx(HANDLE hFile, FILE_INFO_BY_HANDLE_CLASS cls, LPVOID info, DWORD size) {
    W32Handle *h = w32_check(hFile);
    if (!h || h->kind != W32_FILE || !info) return FALSE;
    if (cls == FileNameInfo && size > sizeof(DWORD)) {
        char linkp[64], target[PATH_MAX];
        snprintf(linkp, sizeof(linkp), "/proc/self/fd/%d", h->fd);
        ssize_t n = readlink(linkp, target, sizeof(target) - 1);
        if (n <= 0) return FALSE;
        target[n] = '\0';
        FILE_NAME_INFO *fni = (FILE_NAME_INFO *)info;
        DWORD max_chars = (size - sizeof(DWORD)) / sizeof(WCHAR);
        int wlen = MultiByteToWideChar(CP_UTF8, 0, target, (int)n, fni->FileName, (int)max_chars);
        fni->FileNameLength = (DWORD)(wlen * (int)sizeof(WCHAR));
        return TRUE;
    }
    return FALSE;
}

static void find_a_to_w(const WIN32_FIND_DATAA *a, LPWIN32_FIND_DATAW w) {
    memset(w, 0, sizeof(*w));
    w->dwFileAttributes = a->dwFileAttributes;
    w->ftCreationTime = a->ftCreationTime;
    w->ftLastAccessTime = a->ftLastAccessTime;
    w->ftLastWriteTime = a->ftLastWriteTime;
    w->nFileSizeHigh = a->nFileSizeHigh;
    w->nFileSizeLow = a->nFileSizeLow;
    MultiByteToWideChar(CP_UTF8, 0, a->cFileName, -1, w->cFileName, MAX_PATH);
}

HANDLE FindFirstFileW(LPCWSTR lpFileName, LPWIN32_FIND_DATAW lpFindFileData) {
    char p[PATH_MAX]; w2a_path(lpFileName, p, sizeof(p));
    WIN32_FIND_DATAA a;
    HANDLE h = FindFirstFileA(p, &a);
    if (h != INVALID_HANDLE_VALUE && lpFindFileData) find_a_to_w(&a, lpFindFileData);
    return h;
}

BOOL FindNextFileW(HANDLE hFindFile, LPWIN32_FIND_DATAW lpFindFileData) {
    WIN32_FIND_DATAA a;
    BOOL ok = FindNextFileA(hFindFile, &a);
    if (ok && lpFindFileData) find_a_to_w(&a, lpFindFileData);
    return ok;
}

DWORD GetFileAttributesW(LPCWSTR lpFileName) {
    char p[PATH_MAX]; w2a_path(lpFileName, p, sizeof(p));
    return GetFileAttributesA(p);
}
BOOL GetFileAttributesExW(LPCWSTR lpFileName, GET_FILEEX_INFO_LEVELS level, LPVOID lpFileInformation) {
    char p[PATH_MAX]; w2a_path(lpFileName, p, sizeof(p));
    return GetFileAttributesExA(p, level, lpFileInformation);
}
BOOL GetDiskFreeSpaceExW(LPCWSTR dir, PULARGE_INTEGER avail, PULARGE_INTEGER total, PULARGE_INTEGER freeb) {
    char p[PATH_MAX]; w2a_path(dir, p, sizeof(p));
    return GetDiskFreeSpaceExA(p, avail, total, freeb);
}
BOOL CreateDirectoryW(LPCWSTR lpPathName, LPSECURITY_ATTRIBUTES attr) {
    char p[PATH_MAX]; w2a_path(lpPathName, p, sizeof(p));
    return CreateDirectoryA(p, attr);
}
BOOL RemoveDirectoryW(LPCWSTR lpPathName) {
    char p[PATH_MAX]; w2a_path(lpPathName, p, sizeof(p));
    return RemoveDirectoryA(p);
}
BOOL SetFileAttributesW(LPCWSTR lpFileName, DWORD attrs) {
    char p[PATH_MAX]; w2a_path(lpFileName, p, sizeof(p));
    return SetFileAttributesA(p, attrs);
}
BOOL DeleteFileW(LPCWSTR lpFileName) {
    char p[PATH_MAX]; w2a_path(lpFileName, p, sizeof(p));
    return DeleteFileA(p);
}
BOOL MoveFileW(LPCWSTR oldp, LPCWSTR newp) { return MoveFileExW(oldp, newp, 0); }
BOOL MoveFileExW(LPCWSTR oldp, LPCWSTR newp, DWORD flags) {
    char p1[PATH_MAX], p2[PATH_MAX];
    w2a_path(oldp, p1, sizeof(p1)); w2a_path(newp, p2, sizeof(p2));
    return MoveFileExA(p1, p2, flags);
}
BOOL CopyFileW(LPCWSTR srcp, LPCWSTR dstp, BOOL fail_if_exists) {
    char p1[PATH_MAX], p2[PATH_MAX];
    w2a_path(srcp, p1, sizeof(p1)); w2a_path(dstp, p2, sizeof(p2));
    return CopyFileA(p1, p2, fail_if_exists);
}
DWORD GetCurrentDirectoryW(DWORD nBufferLength, LPWSTR lpBuffer) {
    char tmp[PATH_MAX];
    DWORD n = GetCurrentDirectoryA(sizeof(tmp), tmp);
    if (!n || !lpBuffer || !nBufferLength) return 0;
    int w = MultiByteToWideChar(CP_UTF8, 0, tmp, -1, lpBuffer, (int)nBufferLength);
    return w > 0 ? (DWORD)(w - 1) : 0;
}
HANDLE CreateFileW(LPCWSTR lpFileName, DWORD access, DWORD share, LPSECURITY_ATTRIBUTES attr,
                   DWORD disp, DWORD flags, HANDLE tmpl) {
    char p[PATH_MAX]; w2a_path(lpFileName, p, sizeof(p));
    return CreateFileA(p, access, share, attr, disp, flags, tmpl);
}

void GlobalMemoryStatus(LPMEMORYSTATUS buf) {
    if (!buf) return;
    long pages = sysconf(_SC_PHYS_PAGES);
    long ps = sysconf(_SC_PAGESIZE);
    buf->dwLength = sizeof(*buf);
    buf->dwTotalPhys = (SIZE_T)pages * (SIZE_T)ps;
}

BOOL GlobalMemoryStatusEx(LPMEMORYSTATUSEX buf) {
    if (!buf) return FALSE;
    long pages = sysconf(_SC_PHYS_PAGES);
    long avail = sysconf(_SC_AVPHYS_PAGES);
    long ps = sysconf(_SC_PAGESIZE);
    buf->dwMemoryLoad = 25;
    buf->ullTotalPhys = (ULONGLONG)pages * (ULONGLONG)ps;
    buf->ullAvailPhys = (ULONGLONG)avail * (ULONGLONG)ps;
    buf->ullTotalPageFile = buf->ullTotalPhys;
    buf->ullAvailPageFile = buf->ullAvailPhys;
    buf->ullTotalVirtual = 1ULL << 47;
    buf->ullAvailVirtual = 1ULL << 46;
    buf->ullAvailExtendedVirtual = 0;
    return TRUE;
}

void GetSystemInfo(LPSYSTEM_INFO info) {
    if (!info) return;
    memset(info, 0, sizeof(*info));
    long ps = sysconf(_SC_PAGESIZE);
    long ncpu = sysconf(_SC_NPROCESSORS_ONLN);
    info->dwPageSize = (DWORD)(ps > 0 ? ps : 4096);
    info->dwAllocationGranularity = 65536u;
    info->dwNumberOfProcessors = (DWORD)(ncpu > 0 ? ncpu : 1);
}

/* ========================================================================
 * File I/O & Directory enumeration
 * ======================================================================== */
static DWORD stat_to_win32_attrs(const struct stat *st) {
    DWORD a = S_ISDIR(st->st_mode) ? FILE_ATTRIBUTE_DIRECTORY : FILE_ATTRIBUTE_ARCHIVE;
    if ((st->st_mode & 0222) == 0) a |= FILE_ATTRIBUTE_READONLY;
    return a;
}

HANDLE CreateFileA(LPCSTR lpFileName, DWORD dwDesiredAccess, DWORD dwShareMode,
                   LPSECURITY_ATTRIBUTES lpSecurityAttributes, DWORD dwCreationDisposition,
                   DWORD dwFlagsAndAttributes, HANDLE hTemplateFile) {
    (void)dwShareMode; (void)lpSecurityAttributes; (void)hTemplateFile;
    if (!lpFileName) { SetLastError(ERROR_INVALID_PARAMETER); return INVALID_HANDLE_VALUE; }

    int want_create = (dwCreationDisposition == CREATE_NEW ||
                       dwCreationDisposition == CREATE_ALWAYS ||
                       dwCreationDisposition == OPEN_ALWAYS);
    char path[PATH_MAX];
    resolve_ci_path(lpFileName, path, sizeof(path), want_create);

    int oflags = 0;
    int rd = (dwDesiredAccess & (GENERIC_READ | FILE_READ_DATA)) != 0;
    int wr = (dwDesiredAccess & (GENERIC_WRITE | FILE_WRITE_DATA | FILE_APPEND_DATA | GENERIC_ALL)) != 0;
    if (rd && wr) oflags = O_RDWR;
    else if (wr)  oflags = O_WRONLY;
    else          oflags = O_RDONLY;

    switch (dwCreationDisposition) {
    case CREATE_NEW:        oflags |= O_CREAT | O_EXCL; break;
    case CREATE_ALWAYS:     oflags |= O_CREAT | O_TRUNC; break;
    case OPEN_EXISTING:     break;
    case OPEN_ALWAYS:       oflags |= O_CREAT; break;
    case TRUNCATE_EXISTING: oflags |= O_TRUNC; break;
    default: break;
    }

    int existed = (access(path, F_OK) == 0);
    int fd = open(path, oflags, 0666);
    if (fd < 0 && (dwFlagsAndAttributes & FILE_FLAG_BACKUP_SEMANTICS)) {
        fd = open(path, O_RDONLY | O_DIRECTORY);
    }
    if (fd < 0) {
        SetLastError(errno_to_win32(errno));
        return INVALID_HANDLE_VALUE;
    }
    if (dwFlagsAndAttributes & FILE_FLAG_DELETE_ON_CLOSE) {
        unlink(path);
    }
    if ((dwCreationDisposition == OPEN_ALWAYS || dwCreationDisposition == CREATE_ALWAYS) && existed)
        SetLastError(ERROR_ALREADY_EXISTS);
    else
        SetLastError(ERROR_SUCCESS);

    W32Handle *h = w32_alloc(W32_FILE);
    if (!h) { close(fd); return INVALID_HANDLE_VALUE; }
    h->fd = fd;
    return (HANDLE)h;
}

BOOL ReadFile(HANDLE hFile, LPVOID lpBuffer, DWORD nNumberOfBytesToRead,
              LPDWORD lpNumberOfBytesRead, LPOVERLAPPED lpOverlapped) {
    W32Handle *h = w32_check(hFile);
    if (!h || h->kind != W32_FILE) { SetLastError(ERROR_INVALID_HANDLE); return FALSE; }
    ssize_t n;
    if (lpOverlapped) {
        off_t off = (off_t)(((uint64_t)lpOverlapped->OffsetHigh << 32) | lpOverlapped->Offset);
        n = pread(h->fd, lpBuffer, nNumberOfBytesToRead, off);
    } else {
        n = read(h->fd, lpBuffer, nNumberOfBytesToRead);
    }
    if (n < 0) { SetLastError(errno_to_win32(errno)); return FALSE; }
    if (lpNumberOfBytesRead) *lpNumberOfBytesRead = (DWORD)n;
    return TRUE;
}

BOOL WriteFile(HANDLE hFile, LPCVOID lpBuffer, DWORD nNumberOfBytesToWrite,
               LPDWORD lpNumberOfBytesWritten, LPOVERLAPPED lpOverlapped) {
    W32Handle *h = w32_check(hFile);
    if (!h || h->kind != W32_FILE) { SetLastError(ERROR_INVALID_HANDLE); return FALSE; }
    ssize_t n;
    if (lpOverlapped) {
        off_t off = (off_t)(((uint64_t)lpOverlapped->OffsetHigh << 32) | lpOverlapped->Offset);
        n = pwrite(h->fd, lpBuffer, nNumberOfBytesToWrite, off);
    } else {
        n = write(h->fd, lpBuffer, nNumberOfBytesToWrite);
    }
    if (n < 0) { SetLastError(errno_to_win32(errno)); return FALSE; }
    if (lpNumberOfBytesWritten) *lpNumberOfBytesWritten = (DWORD)n;
    return TRUE;
}

static int win32_whence(DWORD m) {
    return (m == FILE_CURRENT) ? SEEK_CUR : (m == FILE_END) ? SEEK_END : SEEK_SET;
}

DWORD SetFilePointer(HANDLE hFile, LONG lDistanceToMove, PLONG lpDistanceToMoveHigh, DWORD dwMoveMethod) {
    W32Handle *h = w32_check(hFile);
    if (!h || h->kind != W32_FILE) { SetLastError(ERROR_INVALID_HANDLE); return INVALID_SET_FILE_POINTER; }
    int64_t dist = lpDistanceToMoveHigh
        ? (int64_t)(((uint64_t)(uint32_t)*lpDistanceToMoveHigh << 32) | (uint32_t)lDistanceToMove)
        : (int64_t)lDistanceToMove;
    off_t r = lseek(h->fd, (off_t)dist, win32_whence(dwMoveMethod));
    if (r == (off_t)-1) { SetLastError(errno_to_win32(errno)); return INVALID_SET_FILE_POINTER; }
    if (lpDistanceToMoveHigh) *lpDistanceToMoveHigh = (LONG)((uint64_t)r >> 32);
    SetLastError(ERROR_SUCCESS);
    return (DWORD)((uint64_t)r & 0xFFFFFFFFULL);
}

BOOL SetFilePointerEx(HANDLE hFile, LARGE_INTEGER dist, PLARGE_INTEGER new_pos, DWORD dwMoveMethod) {
    W32Handle *h = w32_check(hFile);
    if (!h || h->kind != W32_FILE) { SetLastError(ERROR_INVALID_HANDLE); return FALSE; }
    off_t r = lseek(h->fd, (off_t)dist.QuadPart, win32_whence(dwMoveMethod));
    if (r == (off_t)-1) { SetLastError(errno_to_win32(errno)); return FALSE; }
    if (new_pos) new_pos->QuadPart = (LONGLONG)r;
    return TRUE;
}

DWORD GetFileSize(HANDLE hFile, LPDWORD lpFileSizeHigh) {
    W32Handle *h = w32_check(hFile);
    if (!h || h->kind != W32_FILE) { SetLastError(ERROR_INVALID_HANDLE); return INVALID_FILE_SIZE; }
    struct stat st;
    if (fstat(h->fd, &st) != 0) { SetLastError(errno_to_win32(errno)); return INVALID_FILE_SIZE; }
    uint64_t sz = (uint64_t)st.st_size;
    if (lpFileSizeHigh) *lpFileSizeHigh = (DWORD)(sz >> 32);
    SetLastError(ERROR_SUCCESS);
    return (DWORD)(sz & 0xFFFFFFFFULL);
}

BOOL GetFileSizeEx(HANDLE hFile, PLARGE_INTEGER lpFileSize) {
    W32Handle *h = w32_check(hFile);
    if (!h || h->kind != W32_FILE || !lpFileSize) { SetLastError(ERROR_INVALID_HANDLE); return FALSE; }
    struct stat st;
    if (fstat(h->fd, &st) != 0) { SetLastError(errno_to_win32(errno)); return FALSE; }
    lpFileSize->QuadPart = (LONGLONG)st.st_size;
    return TRUE;
}

BOOL SetEndOfFile(HANDLE hFile) {
    W32Handle *h = w32_check(hFile);
    if (!h || h->kind != W32_FILE) { SetLastError(ERROR_INVALID_HANDLE); return FALSE; }
    off_t cur = lseek(h->fd, 0, SEEK_CUR);
    if (cur < 0 || ftruncate(h->fd, cur) != 0) { SetLastError(errno_to_win32(errno)); return FALSE; }
    return TRUE;
}

BOOL FlushFileBuffers(HANDLE hFile) {
    W32Handle *h = w32_check(hFile);
    if (!h || h->kind != W32_FILE) { SetLastError(ERROR_INVALID_HANDLE); return FALSE; }
    fsync(h->fd);
    return TRUE;
}

BOOL GetFileInformationByHandle(HANDLE hFile, LPBY_HANDLE_FILE_INFORMATION info) {
    W32Handle *h = w32_check(hFile);
    if (!h || h->kind != W32_FILE || !info) { SetLastError(ERROR_INVALID_HANDLE); return FALSE; }
    struct stat st;
    if (fstat(h->fd, &st) != 0) { SetLastError(errno_to_win32(errno)); return FALSE; }
    memset(info, 0, sizeof(*info));
    info->dwFileAttributes = stat_to_win32_attrs(&st);
    unix_sec_to_filetime(st.st_ctim.tv_sec, st.st_ctim.tv_nsec, &info->ftCreationTime);
    unix_sec_to_filetime(st.st_atim.tv_sec, st.st_atim.tv_nsec, &info->ftLastAccessTime);
    unix_sec_to_filetime(st.st_mtim.tv_sec, st.st_mtim.tv_nsec, &info->ftLastWriteTime);
    uint64_t sz = (uint64_t)st.st_size;
    info->nFileSizeLow = (DWORD)(sz & 0xFFFFFFFFULL);
    info->nFileSizeHigh = (DWORD)(sz >> 32);
    info->nNumberOfLinks = (DWORD)st.st_nlink;
    info->nFileIndexLow = (DWORD)((uint64_t)st.st_ino & 0xFFFFFFFFULL);
    info->nFileIndexHigh = (DWORD)((uint64_t)st.st_ino >> 32);
    return TRUE;
}

BOOL GetFileTime(HANDLE hFile, LPFILETIME ctime, LPFILETIME atime, LPFILETIME mtime) {
    BY_HANDLE_FILE_INFORMATION info;
    if (!GetFileInformationByHandle(hFile, &info)) return FALSE;
    if (ctime) *ctime = info.ftCreationTime;
    if (atime) *atime = info.ftLastAccessTime;
    if (mtime) *mtime = info.ftLastWriteTime;
    return TRUE;
}

BOOL SetFileTime(HANDLE hFile, const FILETIME *ctime, const FILETIME *atime, const FILETIME *mtime) {
    (void)hFile; (void)ctime; (void)atime; (void)mtime;
    return TRUE;
}

DWORD GetFileAttributesA(LPCSTR lpFileName) {
    if (!lpFileName) { SetLastError(ERROR_INVALID_PARAMETER); return INVALID_FILE_ATTRIBUTES; }
    char path[PATH_MAX];
    resolve_ci_path(lpFileName, path, sizeof(path), 0);
    struct stat st;
    if (stat(path, &st) != 0) { SetLastError(errno_to_win32(errno)); return INVALID_FILE_ATTRIBUTES; }
    return stat_to_win32_attrs(&st);
}

BOOL GetFileAttributesExA(LPCSTR lpFileName, GET_FILEEX_INFO_LEVELS level, LPVOID lpFileInformation) {
    (void)level;
    if (!lpFileName || !lpFileInformation) { SetLastError(ERROR_INVALID_PARAMETER); return FALSE; }
    char path[PATH_MAX];
    resolve_ci_path(lpFileName, path, sizeof(path), 0);
    struct stat st;
    if (stat(path, &st) != 0) { SetLastError(errno_to_win32(errno)); return FALSE; }
    LPWIN32_FILE_ATTRIBUTE_DATA d = (LPWIN32_FILE_ATTRIBUTE_DATA)lpFileInformation;
    d->dwFileAttributes = stat_to_win32_attrs(&st);
    unix_sec_to_filetime(st.st_ctim.tv_sec, st.st_ctim.tv_nsec, &d->ftCreationTime);
    unix_sec_to_filetime(st.st_atim.tv_sec, st.st_atim.tv_nsec, &d->ftLastAccessTime);
    unix_sec_to_filetime(st.st_mtim.tv_sec, st.st_mtim.tv_nsec, &d->ftLastWriteTime);
    uint64_t sz = (uint64_t)st.st_size;
    d->nFileSizeLow = (DWORD)(sz & 0xFFFFFFFFULL);
    d->nFileSizeHigh = (DWORD)(sz >> 32);
    return TRUE;
}

BOOL SetFileAttributesA(LPCSTR lpFileName, DWORD attrs) { (void)lpFileName; (void)attrs; return TRUE; }

BOOL CreateDirectoryA(LPCSTR lpPathName, LPSECURITY_ATTRIBUTES attr) {
    (void)attr;
    if (!lpPathName) { SetLastError(ERROR_INVALID_PARAMETER); return FALSE; }
    char path[PATH_MAX];
    resolve_ci_path(lpPathName, path, sizeof(path), 1);
    if (mkdir(path, 0755) != 0) { SetLastError(errno_to_win32(errno)); return FALSE; }
    return TRUE;
}

BOOL RemoveDirectoryA(LPCSTR lpPathName) {
    if (!lpPathName) return FALSE;
    char path[PATH_MAX];
    resolve_ci_path(lpPathName, path, sizeof(path), 0);
    if (rmdir(path) != 0) { SetLastError(errno_to_win32(errno)); return FALSE; }
    return TRUE;
}

BOOL DeleteFileA(LPCSTR lpFileName) {
    if (!lpFileName) return FALSE;
    char path[PATH_MAX];
    resolve_ci_path(lpFileName, path, sizeof(path), 0);
    if (unlink(path) != 0) { SetLastError(errno_to_win32(errno)); return FALSE; }
    return TRUE;
}

BOOL MoveFileA(LPCSTR oldp, LPCSTR newp) { return MoveFileExA(oldp, newp, 0); }

BOOL MoveFileExA(LPCSTR oldp, LPCSTR newp, DWORD flags) {
    (void)flags;
    if (!oldp || !newp) return FALSE;
    char p1[PATH_MAX], p2[PATH_MAX];
    resolve_ci_path(oldp, p1, sizeof(p1), 0);
    resolve_ci_path(newp, p2, sizeof(p2), 1);
    if (rename(p1, p2) != 0) { SetLastError(errno_to_win32(errno)); return FALSE; }
    return TRUE;
}

BOOL CopyFileA(LPCSTR srcp, LPCSTR dstp, BOOL fail_if_exists) {
    if (!srcp || !dstp) return FALSE;
    char p1[PATH_MAX], p2[PATH_MAX];
    resolve_ci_path(srcp, p1, sizeof(p1), 0);
    resolve_ci_path(dstp, p2, sizeof(p2), 1);
    if (fail_if_exists && access(p2, F_OK) == 0) { SetLastError(ERROR_FILE_EXISTS); return FALSE; }
    FILE *in = fopen(p1, "rb");
    if (!in) { SetLastError(errno_to_win32(errno)); return FALSE; }
    FILE *out = fopen(p2, "wb");
    if (!out) { fclose(in); SetLastError(errno_to_win32(errno)); return FALSE; }
    char buf[65536];
    size_t n;
    while ((n = fread(buf, 1, sizeof(buf), in)) > 0) {
        if (fwrite(buf, 1, n, out) != n) { fclose(in); fclose(out); return FALSE; }
    }
    fclose(in);
    fclose(out);
    return TRUE;
}

typedef struct W32Find {
    DIR *dir;
    char dir_path[PATH_MAX];
    char pattern[NAME_MAX + 1];
} W32Find;

static BOOL fill_find_data(W32Find *f, LPWIN32_FIND_DATAA out) {
    struct dirent *de;
    while ((de = readdir(f->dir)) != NULL) {
        /* Windows "*.*" matches files without dots too */
        int match = (strcmp(f->pattern, "*") == 0 || strcmp(f->pattern, "*.*") == 0)
            ? 1
            : (fnmatch(f->pattern, de->d_name, FNM_CASEFOLD) == 0);
        if (!match) continue;
        memset(out, 0, sizeof(*out));
        snprintf(out->cFileName, sizeof(out->cFileName), "%s", de->d_name);
        char full[PATH_MAX];
        snprintf(full, sizeof(full), "%s/%s", f->dir_path, de->d_name);
        struct stat st;
        if (stat(full, &st) == 0) {
            out->dwFileAttributes = stat_to_win32_attrs(&st);
            unix_sec_to_filetime(st.st_ctim.tv_sec, st.st_ctim.tv_nsec, &out->ftCreationTime);
            unix_sec_to_filetime(st.st_atim.tv_sec, st.st_atim.tv_nsec, &out->ftLastAccessTime);
            unix_sec_to_filetime(st.st_mtim.tv_sec, st.st_mtim.tv_nsec, &out->ftLastWriteTime);
            uint64_t sz = (uint64_t)st.st_size;
            out->nFileSizeLow = (DWORD)(sz & 0xFFFFFFFFULL);
            out->nFileSizeHigh = (DWORD)(sz >> 32);
        }
        return TRUE;
    }
    SetLastError(ERROR_NO_MORE_FILES);
    return FALSE;
}

HANDLE FindFirstFileA(LPCSTR lpFileName, LPWIN32_FIND_DATAA lpFindFileData) {
    if (!lpFileName || !lpFindFileData) { SetLastError(ERROR_INVALID_PARAMETER); return INVALID_HANDLE_VALUE; }
    char norm[PATH_MAX];
    doa3_linux_normalize_path(lpFileName, norm, sizeof(norm));
    char *slash = strrchr(norm, '/');
    char raw_dir[PATH_MAX], pat[NAME_MAX + 1];
    if (slash) {
        size_t dlen = (size_t)(slash - norm);
        if (dlen == 0) { raw_dir[0] = '/'; raw_dir[1] = '\0'; }
        else { memcpy(raw_dir, norm, dlen); raw_dir[dlen] = '\0'; }
        snprintf(pat, sizeof(pat), "%s", slash + 1);
    } else {
        snprintf(raw_dir, sizeof(raw_dir), ".");
        snprintf(pat, sizeof(pat), "%s", norm);
    }
    char dir_resolved[PATH_MAX];
    resolve_ci_path(raw_dir, dir_resolved, sizeof(dir_resolved), 0);
    DIR *d = opendir(dir_resolved);
    if (!d) { SetLastError(errno_to_win32(errno)); return INVALID_HANDLE_VALUE; }
    W32Find *f = (W32Find *)calloc(1, sizeof(W32Find));
    f->dir = d;
    snprintf(f->dir_path, sizeof(f->dir_path), "%s", dir_resolved);
    snprintf(f->pattern, sizeof(f->pattern), "%s", pat[0] ? pat : "*");
    if (!fill_find_data(f, lpFindFileData)) {
        closedir(d);
        free(f);
        SetLastError(ERROR_FILE_NOT_FOUND);
        return INVALID_HANDLE_VALUE;
    }
    return (HANDLE)f;
}

BOOL FindNextFileA(HANDLE hFindFile, LPWIN32_FIND_DATAA lpFindFileData) {
    if (!hFindFile || hFindFile == INVALID_HANDLE_VALUE || !lpFindFileData) return FALSE;
    return fill_find_data((W32Find *)hFindFile, lpFindFileData);
}

BOOL FindClose(HANDLE hFindFile) {
    if (!hFindFile || hFindFile == INVALID_HANDLE_VALUE) return FALSE;
    W32Find *f = (W32Find *)hFindFile;
    if (f->dir) closedir(f->dir);
    free(f);
    return TRUE;
}

DWORD GetFullPathNameA(LPCSTR lpFileName, DWORD nBufferLength, LPSTR lpBuffer, LPSTR *lpFilePart) {
    if (!lpFileName || !lpBuffer || nBufferLength == 0) return 0;
    char norm[PATH_MAX];
    resolve_ci_path(lpFileName, norm, sizeof(norm), 1);
    char abs_path[PATH_MAX];
    if (norm[0] == '/') {
        snprintf(abs_path, sizeof(abs_path), "%s", norm);
    } else {
        char cwd[PATH_MAX];
        if (!getcwd(cwd, sizeof(cwd))) cwd[0] = '\0';
        snprintf(abs_path, sizeof(abs_path), "%s/%s", cwd, norm);
    }
    size_t n = strlen(abs_path);
    if (n >= nBufferLength) return (DWORD)(n + 1);
    memcpy(lpBuffer, abs_path, n + 1);
    if (lpFilePart) {
        char *sl = strrchr(lpBuffer, '/');
        *lpFilePart = sl ? (sl + 1) : lpBuffer;
    }
    return (DWORD)n;
}

DWORD GetModuleFileNameA(HMODULE hModule, LPSTR lpFilename, DWORD nSize) {
    (void)hModule;
    if (!lpFilename || nSize == 0) return 0;
    ssize_t n = readlink("/proc/self/exe", lpFilename, nSize - 1);
    if (n < 0) { lpFilename[0] = '\0'; return 0; }
    lpFilename[n] = '\0';
    return (DWORD)n;
}

DWORD GetModuleFileNameW(HMODULE hModule, LPWSTR lpFilename, DWORD nSize) {
    char tmp[PATH_MAX];
    DWORD n = GetModuleFileNameA(hModule, tmp, sizeof(tmp));
    if (!n || !lpFilename || !nSize) return 0;
    return (DWORD)MultiByteToWideChar(CP_UTF8, 0, tmp, -1, lpFilename, (int)nSize) - 1u;
}

DWORD GetCurrentDirectoryA(DWORD nBufferLength, LPSTR lpBuffer) {
    if (!lpBuffer || !nBufferLength) return 0;
    if (!getcwd(lpBuffer, nBufferLength)) return 0;
    return (DWORD)strlen(lpBuffer);
}

BOOL SetCurrentDirectoryA(LPCSTR lpPathName) {
    if (!lpPathName) return FALSE;
    char p[PATH_MAX];
    resolve_ci_path(lpPathName, p, sizeof(p), 0);
    return chdir(p) == 0 ? TRUE : FALSE;
}

DWORD GetTempPathA(DWORD nBufferLength, LPSTR lpBuffer) {
    const char *t = getenv("TMPDIR");
    if (!t || !t[0]) t = "/tmp/";
    size_t n = strlen(t);
    int need_slash = (n > 0 && t[n - 1] != '/');
    if (n + (size_t)need_slash + 1 > nBufferLength) return (DWORD)(n + (size_t)need_slash + 1);
    snprintf(lpBuffer, nBufferLength, "%s%s", t, need_slash ? "/" : "");
    return (DWORD)strlen(lpBuffer);
}

BOOL GetDiskFreeSpaceExA(LPCSTR dir, PULARGE_INTEGER avail, PULARGE_INTEGER total, PULARGE_INTEGER freeb) {
    char p[PATH_MAX];
    if (dir && dir[0]) resolve_ci_path(dir, p, sizeof(p), 0);
    else snprintf(p, sizeof(p), ".");
    struct statvfs sv;
    if (statvfs(p, &sv) != 0) return FALSE;
    uint64_t bsz = (uint64_t)sv.f_frsize;
    if (avail) avail->QuadPart = (ULONGLONG)sv.f_bavail * bsz;
    if (total) total->QuadPart = (ULONGLONG)sv.f_blocks * bsz;
    if (freeb) freeb->QuadPart = (ULONGLONG)sv.f_bfree * bsz;
    return TRUE;
}

DWORD GetEnvironmentVariableA(LPCSTR lpName, LPSTR lpBuffer, DWORD nSize) {
    if (!lpName) return 0;
    const char *v = getenv(lpName);
    if (!v) { SetLastError(ERROR_FILE_NOT_FOUND); return 0; }
    size_t n = strlen(v);
    if (!lpBuffer || nSize <= n) return (DWORD)(n + 1);
    memcpy(lpBuffer, v, n + 1);
    return (DWORD)n;
}

BOOL SetEnvironmentVariableA(LPCSTR lpName, LPCSTR lpValue) {
    if (!lpName) return FALSE;
    if (!lpValue) return unsetenv(lpName) == 0 ? TRUE : FALSE;
    return setenv(lpName, lpValue, 1) == 0 ? TRUE : FALSE;
}

/* ========================================================================
 * INI file helpers (GetPrivateProfileStringA / IntA / WritePrivateProfileStringA)
 * ======================================================================== */
static void ini_trim(char *s) {
    char *p = s;
    while (*p == ' ' || *p == '\t') ++p;
    if (p != s) memmove(s, p, strlen(p) + 1);
    size_t n = strlen(s);
    while (n > 0 && (s[n - 1] == '\r' || s[n - 1] == '\n' || s[n - 1] == ' ' || s[n - 1] == '\t'))
        s[--n] = '\0';
}

DWORD GetPrivateProfileStringA(LPCSTR app, LPCSTR key, LPCSTR def,
                               LPSTR out, DWORD size, LPCSTR filename) {
    if (!out || size == 0) return 0;
    const char *fallback = def ? def : "";
    snprintf(out, size, "%s", fallback);
    if (!app || !key || !filename) return (DWORD)strlen(out);

    char path[PATH_MAX];
    resolve_ci_path(filename, path, sizeof(path), 0);
    FILE *f = fopen(path, "r");
    if (!f) return (DWORD)strlen(out);

    char line[2048];
    int in_sec = 0;
    while (fgets(line, sizeof(line), f)) {
        ini_trim(line);
        if (line[0] == '\0' || line[0] == ';' || line[0] == '#') continue;
        if (line[0] == '[') {
            char *end = strchr(line, ']');
            if (end) {
                *end = '\0';
                in_sec = (strcasecmp(line + 1, app) == 0);
            }
            continue;
        }
        if (!in_sec) continue;
        char *eq = strchr(line, '=');
        if (!eq) continue;
        *eq = '\0';
        char *k = line, *v = eq + 1;
        ini_trim(k);
        ini_trim(v);
        if (strcasecmp(k, key) == 0) {
            snprintf(out, size, "%s", v);
            fclose(f);
            return (DWORD)strlen(out);
        }
    }
    fclose(f);
    return (DWORD)strlen(out);
}

UINT GetPrivateProfileIntA(LPCSTR app, LPCSTR key, INT def, LPCSTR filename) {
    char buf[64];
    char def_s[32];
    snprintf(def_s, sizeof(def_s), "%d", def);
    GetPrivateProfileStringA(app, key, def_s, buf, sizeof(buf), filename);
    return (UINT)strtol(buf, NULL, 0);
}

BOOL WritePrivateProfileStringA(LPCSTR app, LPCSTR key, LPCSTR val, LPCSTR filename) {
    if (!app || !filename) return FALSE;
    char path[PATH_MAX];
    resolve_ci_path(filename, path, sizeof(path), 1);

    /* Read existing lines */
    char **lines = NULL;
    size_t nlines = 0, cap = 0;
    FILE *f = fopen(path, "r");
    if (f) {
        char buf[2048];
        while (fgets(buf, sizeof(buf), f)) {
            size_t l = strlen(buf);
            while (l > 0 && (buf[l - 1] == '\r' || buf[l - 1] == '\n')) buf[--l] = '\0';
            if (nlines == cap) {
                cap = cap ? cap * 2 : 64;
                lines = (char **)realloc(lines, cap * sizeof(char *));
            }
            lines[nlines++] = strdup(buf);
        }
        fclose(f);
    }

    int sec_idx = -1, sec_end = (int)nlines, key_idx = -1;
    int in_sec = 0;
    for (size_t i = 0; i < nlines; ++i) {
        char tmp[2048];
        snprintf(tmp, sizeof(tmp), "%s", lines[i]);
        ini_trim(tmp);
        if (tmp[0] == '[') {
            char *end = strchr(tmp, ']');
            if (end) {
                *end = '\0';
                if (in_sec) { sec_end = (int)i; in_sec = 0; }
                if (strcasecmp(tmp + 1, app) == 0) { sec_idx = (int)i; in_sec = 1; }
            }
            continue;
        }
        if (in_sec && key) {
            char *eq = strchr(tmp, '=');
            if (eq) {
                *eq = '\0';
                ini_trim(tmp);
                if (strcasecmp(tmp, key) == 0) key_idx = (int)i;
            }
        }
    }

    FILE *out = fopen(path, "w");
    if (!out) {
        for (size_t i = 0; i < nlines; ++i) free(lines[i]);
        free(lines);
        return FALSE;
    }

    if (key_idx >= 0) {
        for (size_t i = 0; i < nlines; ++i) {
            if ((int)i == key_idx) {
                if (val) fprintf(out, "%s=%s\n", key, val);
            } else {
                fprintf(out, "%s\n", lines[i]);
            }
        }
    } else if (sec_idx >= 0) {
        for (int i = 0; i < sec_end; ++i) fprintf(out, "%s\n", lines[i]);
        if (key && val) fprintf(out, "%s=%s\n", key, val);
        for (size_t i = (size_t)sec_end; i < nlines; ++i) fprintf(out, "%s\n", lines[i]);
    } else {
        for (size_t i = 0; i < nlines; ++i) fprintf(out, "%s\n", lines[i]);
        if (key && val) fprintf(out, "[%s]\n%s=%s\n", app, key, val);
    }

    fclose(out);
    for (size_t i = 0; i < nlines; ++i) free(lines[i]);
    free(lines);
    return TRUE;
}

/* ========================================================================
 * UTF-8 / UTF-16 & Debug Output
 * ======================================================================== */
int MultiByteToWideChar(UINT cp, DWORD flags, LPCSTR src, int cb, LPWSTR dst, int cch) {
    (void)cp; (void)flags;
    if (!src) return 0;
    size_t slen = (cb < 0) ? strlen(src) + 1 : (size_t)cb;
    if (!dst || cch == 0) return (int)slen;
    int out_n = 0;
    for (size_t i = 0; i < slen && out_n < cch; ++i) {
        dst[out_n++] = (WCHAR)(unsigned char)src[i];
    }
    return out_n;
}

int WideCharToMultiByte(UINT cp, DWORD flags, LPCWSTR src, int cch, LPSTR dst, int cb, LPCSTR def, LPBOOL used) {
    (void)cp; (void)flags; (void)def;
    if (used) *used = FALSE;
    if (!src) return 0;
    size_t slen = (cch < 0) ? wcslen(src) + 1 : (size_t)cch;
    if (!dst || cb == 0) return (int)slen;
    int out_n = 0;
    for (size_t i = 0; i < slen && out_n < cb; ++i) {
        dst[out_n++] = (src[i] < 128) ? (char)src[i] : '?';
    }
    return out_n;
}

void OutputDebugStringA(LPCSTR s) { if (s) fputs(s, stderr); }
BOOL IsDebuggerPresent(void) { return FALSE; }

/* ========================================================================
 * BCrypt SHA-256 + CSPRNG (for d3d8_shader_cache.c & kernel_crypto.c)
 * ======================================================================== */
typedef struct Sha256Ctx {
    uint32_t h[8];
    uint64_t len;
    uint8_t  buf[64];
    size_t   buf_len;
} Sha256Ctx;

static const uint32_t K256[64] = {
    0x428a2f98u,0x71374491u,0xb5c0fbcfu,0xe9b5dba5u,0x3956c25bu,0x59f111f1u,0x923f82a4u,0xab1c5ed5u,
    0xd807aa98u,0x12835b01u,0x243185beu,0x550c7dc3u,0x72be5d74u,0x80deb1feu,0x9bdc06a7u,0xc19bf174u,
    0xe49b69c1u,0xefbe4786u,0x0fc19dc6u,0x240ca1ccu,0x2de92c6fu,0x4a7484aau,0x5cb0a9dcu,0x76f988dau,
    0x983e5152u,0xa831c66du,0xb00327c8u,0xbf597fc7u,0xc6e00bf3u,0xd5a79147u,0x06ca6351u,0x14292967u,
    0x27b70a85u,0x2e1b2138u,0x4d2c6dfcu,0x53380d13u,0x650a7354u,0x766a0abbu,0x81c2c92eu,0x92722c85u,
    0xa2bfe8a1u,0xa81a664bu,0xc24b8b70u,0xc76c51a3u,0xd192e819u,0xd6990624u,0xf40e3585u,0x106aa070u,
    0x19a4c116u,0x1e376c08u,0x2748774cu,0x34b0bcb5u,0x391c0cb3u,0x4ed8aa4au,0x5b9cca4fu,0x682e6ff3u,
    0x748f82eeu,0x78a5636fu,0x84c87814u,0x8cc70208u,0x90befffa,0xa4506cebu,0xbef9a3f7u,0xc67178f2u
};

static inline uint32_t ror32(uint32_t x, unsigned n) { return (x >> n) | (x << (32u - n)); }

static void sha256_block(Sha256Ctx *c, const uint8_t b[64]) {
    uint32_t w[64];
    for (int i = 0; i < 16; ++i)
        w[i] = ((uint32_t)b[i*4] << 24) | ((uint32_t)b[i*4+1] << 16) | ((uint32_t)b[i*4+2] << 8) | b[i*4+3];
    for (int i = 16; i < 64; ++i) {
        uint32_t s0 = ror32(w[i-15], 7) ^ ror32(w[i-15], 18) ^ (w[i-15] >> 3);
        uint32_t s1 = ror32(w[i-2], 17) ^ ror32(w[i-2], 19) ^ (w[i-2] >> 10);
        w[i] = w[i-16] + s0 + w[i-7] + s1;
    }
    uint32_t a=c->h[0], b0=c->h[1], cc=c->h[2], d=c->h[3], e=c->h[4], f=c->h[5], g=c->h[6], hh=c->h[7];
    for (int i = 0; i < 64; ++i) {
        uint32_t S1 = ror32(e, 6) ^ ror32(e, 11) ^ ror32(e, 25);
        uint32_t ch = (e & f) ^ ((~e) & g);
        uint32_t t1 = hh + S1 + ch + K256[i] + w[i];
        uint32_t S0 = ror32(a, 2) ^ ror32(a, 13) ^ ror32(a, 22);
        uint32_t maj = (a & b0) ^ (a & cc) ^ (b0 & cc);
        uint32_t t2 = S0 + maj;
        hh = g; g = f; f = e; e = d + t1;
        d = cc; cc = b0; b0 = a; a = t1 + t2;
    }
    c->h[0]+=a; c->h[1]+=b0; c->h[2]+=cc; c->h[3]+=d;
    c->h[4]+=e; c->h[5]+=f; c->h[6]+=g; c->h[7]+=hh;
}

NTSTATUS BCryptOpenAlgorithmProvider(BCRYPT_ALG_HANDLE *phAlgorithm, LPCWSTR pszAlgId,
                                     LPCWSTR pszImplementation, ULONG dwFlags) {
    (void)pszAlgId; (void)pszImplementation; (void)dwFlags;
    if (phAlgorithm) *phAlgorithm = (BCRYPT_ALG_HANDLE)(uintptr_t)0x53484132u;
    return 0;
}

NTSTATUS BCryptCloseAlgorithmProvider(BCRYPT_ALG_HANDLE hAlgorithm, ULONG dwFlags) {
    (void)hAlgorithm; (void)dwFlags; return 0;
}

NTSTATUS BCryptCreateHash(BCRYPT_ALG_HANDLE hAlgorithm, BCRYPT_HASH_HANDLE *phHash,
                          PUCHAR pbHashObject, ULONG cbHashObject,
                          PUCHAR pbSecret, ULONG cbSecret, ULONG dwFlags) {
    (void)hAlgorithm; (void)pbHashObject; (void)cbHashObject; (void)pbSecret; (void)cbSecret; (void)dwFlags;
    Sha256Ctx *c = (Sha256Ctx *)calloc(1, sizeof(Sha256Ctx));
    if (!c) return -1;
    c->h[0]=0x6a09e667u; c->h[1]=0xbb67ae85u; c->h[2]=0x3c6ef372u; c->h[3]=0xa54ff53au;
    c->h[4]=0x510e527fu; c->h[5]=0x9b05688cu; c->h[6]=0x1f83d9abu; c->h[7]=0x5be0cd19u;
    *phHash = (BCRYPT_HASH_HANDLE)c;
    return 0;
}

NTSTATUS BCryptHashData(BCRYPT_HASH_HANDLE hHash, PUCHAR pbInput, ULONG cbInput, ULONG dwFlags) {
    (void)dwFlags;
    Sha256Ctx *c = (Sha256Ctx *)hHash;
    if (!c || (!pbInput && cbInput)) return -1;
    c->len += cbInput;
    size_t off = 0;
    while (off < cbInput) {
        size_t take = 64 - c->buf_len;
        if (take > cbInput - off) take = cbInput - off;
        memcpy(c->buf + c->buf_len, pbInput + off, take);
        c->buf_len += take;
        off += take;
        if (c->buf_len == 64) { sha256_block(c, c->buf); c->buf_len = 0; }
    }
    return 0;
}

NTSTATUS BCryptFinishHash(BCRYPT_HASH_HANDLE hHash, PUCHAR pbOutput, ULONG cbOutput, ULONG dwFlags) {
    (void)dwFlags;
    Sha256Ctx *c = (Sha256Ctx *)hHash;
    if (!c || !pbOutput || cbOutput < 32) return -1;
    uint64_t bits = c->len * 8ULL;
    c->buf[c->buf_len++] = 0x80u;
    if (c->buf_len > 56) {
        memset(c->buf + c->buf_len, 0, 64 - c->buf_len);
        sha256_block(c, c->buf);
        c->buf_len = 0;
    }
    memset(c->buf + c->buf_len, 0, 56 - c->buf_len);
    for (int i = 0; i < 8; ++i) c->buf[56 + i] = (uint8_t)(bits >> (56 - i * 8));
    sha256_block(c, c->buf);
    for (int i = 0; i < 8; ++i) {
        pbOutput[i*4+0] = (uint8_t)(c->h[i] >> 24);
        pbOutput[i*4+1] = (uint8_t)(c->h[i] >> 16);
        pbOutput[i*4+2] = (uint8_t)(c->h[i] >> 8);
        pbOutput[i*4+3] = (uint8_t)(c->h[i]);
    }
    return 0;
}

NTSTATUS BCryptDestroyHash(BCRYPT_HASH_HANDLE hHash) {
    free(hHash);
    return 0;
}

NTSTATUS BCryptGenRandom(BCRYPT_ALG_HANDLE hAlgorithm, PUCHAR pbBuffer, ULONG cbBuffer, ULONG dwFlags) {
    (void)hAlgorithm; (void)dwFlags;
    int fd = open("/dev/urandom", O_RDONLY);
    if (fd < 0) return -1;
    ULONG done = 0;
    while (done < cbBuffer) {
        ssize_t r = read(fd, pbBuffer + done, cbBuffer - done);
        if (r <= 0) break;
        done += (ULONG)r;
    }
    close(fd);
    return done == cbBuffer ? 0 : -1;
}

/* ========================================================================
 * SDL3-backed Window / Keyboard / Mouse Win32 shims
 * ======================================================================== */
static SDL_Window *g_doa3_sdl_window = NULL;

void doa3_linux_set_sdl_window(void *win) { g_doa3_sdl_window = (SDL_Window *)win; }
void *doa3_linux_get_sdl_window(void) { return (void *)g_doa3_sdl_window; }

static SDL_Scancode vk_to_sdl_scancode(int vk) {
    if (vk >= 'A' && vk <= 'Z') return (SDL_Scancode)(SDL_SCANCODE_A + (vk - 'A'));
    if (vk >= '1' && vk <= '9') return (SDL_Scancode)(SDL_SCANCODE_1 + (vk - '1'));
    if (vk == '0') return SDL_SCANCODE_0;
    switch (vk) {
    case VK_BACK:     return SDL_SCANCODE_BACKSPACE;
    case VK_TAB:      return SDL_SCANCODE_TAB;
    case VK_RETURN:   return SDL_SCANCODE_RETURN;
    case VK_SHIFT:
    case VK_LSHIFT:   return SDL_SCANCODE_LSHIFT;
    case VK_RSHIFT:   return SDL_SCANCODE_RSHIFT;
    case VK_CONTROL:
    case VK_LCONTROL: return SDL_SCANCODE_LCTRL;
    case VK_RCONTROL: return SDL_SCANCODE_RCTRL;
    case VK_MENU:
    case VK_LMENU:    return SDL_SCANCODE_LALT;
    case VK_RMENU:    return SDL_SCANCODE_RALT;
    case VK_PAUSE:    return SDL_SCANCODE_PAUSE;
    case VK_CAPITAL:  return SDL_SCANCODE_CAPSLOCK;
    case VK_ESCAPE:   return SDL_SCANCODE_ESCAPE;
    case VK_SPACE:    return SDL_SCANCODE_SPACE;
    case VK_PRIOR:    return SDL_SCANCODE_PAGEUP;
    case VK_NEXT:     return SDL_SCANCODE_PAGEDOWN;
    case VK_END:      return SDL_SCANCODE_END;
    case VK_HOME:     return SDL_SCANCODE_HOME;
    case VK_LEFT:     return SDL_SCANCODE_LEFT;
    case VK_UP:       return SDL_SCANCODE_UP;
    case VK_RIGHT:    return SDL_SCANCODE_RIGHT;
    case VK_DOWN:     return SDL_SCANCODE_DOWN;
    case VK_INSERT:   return SDL_SCANCODE_INSERT;
    case VK_DELETE:   return SDL_SCANCODE_DELETE;
    case VK_NUMPAD0:  return SDL_SCANCODE_KP_0;
    case VK_NUMPAD1:  return SDL_SCANCODE_KP_1;
    case VK_NUMPAD2:  return SDL_SCANCODE_KP_2;
    case VK_NUMPAD3:  return SDL_SCANCODE_KP_3;
    case VK_NUMPAD4:  return SDL_SCANCODE_KP_4;
    case VK_NUMPAD5:  return SDL_SCANCODE_KP_5;
    case VK_NUMPAD6:  return SDL_SCANCODE_KP_6;
    case VK_NUMPAD7:  return SDL_SCANCODE_KP_7;
    case VK_NUMPAD8:  return SDL_SCANCODE_KP_8;
    case VK_NUMPAD9:  return SDL_SCANCODE_KP_9;
    case VK_F1:       return SDL_SCANCODE_F1;
    case VK_F2:       return SDL_SCANCODE_F2;
    case VK_F3:       return SDL_SCANCODE_F3;
    case VK_F4:       return SDL_SCANCODE_F4;
    case VK_F5:       return SDL_SCANCODE_F5;
    case VK_F6:       return SDL_SCANCODE_F6;
    case VK_F7:       return SDL_SCANCODE_F7;
    case VK_F8:       return SDL_SCANCODE_F8;
    case VK_F9:       return SDL_SCANCODE_F9;
    case VK_F10:      return SDL_SCANCODE_F10;
    case VK_F11:      return SDL_SCANCODE_F11;
    case VK_F12:      return SDL_SCANCODE_F12;
    case VK_OEM_1:      return SDL_SCANCODE_SEMICOLON;
    case VK_OEM_PLUS:   return SDL_SCANCODE_EQUALS;
    case VK_OEM_COMMA:  return SDL_SCANCODE_COMMA;
    case VK_OEM_MINUS:  return SDL_SCANCODE_MINUS;
    case VK_OEM_PERIOD: return SDL_SCANCODE_PERIOD;
    case VK_OEM_2:      return SDL_SCANCODE_SLASH;
    case VK_OEM_3:      return SDL_SCANCODE_GRAVE;
    case VK_OEM_4:      return SDL_SCANCODE_LEFTBRACKET;
    case VK_OEM_5:      return SDL_SCANCODE_BACKSLASH;
    case VK_OEM_6:      return SDL_SCANCODE_RIGHTBRACKET;
    case VK_OEM_7:      return SDL_SCANCODE_APOSTROPHE;
    default:            return SDL_SCANCODE_UNKNOWN;
    }
}

SHORT GetAsyncKeyState(int vKey) {
    if (vKey == VK_LBUTTON || vKey == VK_RBUTTON || vKey == VK_MBUTTON) {
        SDL_MouseButtonFlags mb = SDL_GetMouseState(NULL, NULL);
        if (vKey == VK_LBUTTON) return (mb & SDL_BUTTON_LMASK) ? (SHORT)0x8000 : 0;
        if (vKey == VK_RBUTTON) return (mb & SDL_BUTTON_RMASK) ? (SHORT)0x8000 : 0;
        return (mb & SDL_BUTTON_MMASK) ? (SHORT)0x8000 : 0;
    }
    int nkeys = 0;
    const bool *ks = SDL_GetKeyboardState(&nkeys);
    if (!ks) return 0;
    if (vKey == VK_SHIFT)
        return (ks[SDL_SCANCODE_LSHIFT] || ks[SDL_SCANCODE_RSHIFT]) ? (SHORT)0x8000 : 0;
    if (vKey == VK_CONTROL)
        return (ks[SDL_SCANCODE_LCTRL] || ks[SDL_SCANCODE_RCTRL]) ? (SHORT)0x8000 : 0;
    if (vKey == VK_MENU)
        return (ks[SDL_SCANCODE_LALT] || ks[SDL_SCANCODE_RALT]) ? (SHORT)0x8000 : 0;
    SDL_Scancode sc = vk_to_sdl_scancode(vKey);
    if (sc != SDL_SCANCODE_UNKNOWN && (int)sc < nkeys && ks[sc])
        return (SHORT)0x8000;
    return 0;
}

SHORT GetKeyState(int nVirtKey) { return GetAsyncKeyState(nVirtKey); }

BOOL GetClientRect(HWND hWnd, LPRECT lpRect) {
    if (!lpRect) return FALSE;
    SDL_Window *w = hWnd ? (SDL_Window *)hWnd : g_doa3_sdl_window;
    int width = 1280, height = 720;
    if (w) SDL_GetWindowSizeInPixels(w, &width, &height);
    lpRect->left = 0; lpRect->top = 0;
    lpRect->right = width; lpRect->bottom = height;
    return TRUE;
}

BOOL GetWindowRect(HWND hWnd, LPRECT lpRect) { return GetClientRect(hWnd, lpRect); }
HWND GetForegroundWindow(void) { return (HWND)g_doa3_sdl_window; }
HWND GetActiveWindow(void) { return (HWND)g_doa3_sdl_window; }
BOOL IsWindow(HWND hWnd) { return hWnd != NULL ? TRUE : FALSE; }
BOOL IsIconic(HWND hWnd) {
    SDL_Window *w = hWnd ? (SDL_Window *)hWnd : g_doa3_sdl_window;
    return (w && (SDL_GetWindowFlags(w) & SDL_WINDOW_MINIMIZED)) ? TRUE : FALSE;
}
BOOL SetWindowTextA(HWND hWnd, LPCSTR s) {
    SDL_Window *w = hWnd ? (SDL_Window *)hWnd : g_doa3_sdl_window;
    if (w && s) SDL_SetWindowTitle(w, s);
    return TRUE;
}
int MessageBoxA(HWND hWnd, LPCSTR text, LPCSTR caption, UINT type) {
    SDL_Window *w = hWnd ? (SDL_Window *)hWnd : g_doa3_sdl_window;
    Uint32 fl = (type & MB_ICONERROR) ? SDL_MESSAGEBOX_ERROR
              : (type & MB_ICONWARNING) ? SDL_MESSAGEBOX_WARNING
              : SDL_MESSAGEBOX_INFORMATION;
    SDL_ShowSimpleMessageBox(fl, caption ? caption : "DEAD OR ALIVE 3", text ? text : "", w);
    return 1;
}
int MessageBoxW(HWND hWnd, LPCWSTR text, LPCWSTR caption, UINT type) {
    char t[1024] = "", c[256] = "DEAD OR ALIVE 3";
    if (text) WideCharToMultiByte(CP_UTF8, 0, text, -1, t, (int)sizeof(t), NULL, NULL);
    if (caption) WideCharToMultiByte(CP_UTF8, 0, caption, -1, c, (int)sizeof(c), NULL, NULL);
    return MessageBoxA(hWnd, t, c, type);
}
BOOL ShowWindow(HWND hWnd, int nCmdShow) {
    SDL_Window *w = hWnd ? (SDL_Window *)hWnd : g_doa3_sdl_window;
    if (!w) return FALSE;
    if (nCmdShow == SW_HIDE) SDL_HideWindow(w);
    else SDL_ShowWindow(w);
    return TRUE;
}
BOOL PostMessageA(HWND hWnd, UINT Msg, WPARAM wParam, LPARAM lParam) {
    (void)hWnd; (void)wParam; (void)lParam;
    if (Msg == WM_CLOSE || Msg == WM_QUIT) {
        SDL_Event ev;
        memset(&ev, 0, sizeof(ev));
        ev.type = SDL_EVENT_QUIT;
        SDL_PushEvent(&ev);
    }
    return TRUE;
}
extern void doa3_pump_messages(void);
BOOL PeekMessageA(LPMSG lpMsg, HWND hWnd, UINT wMsgFilterMin, UINT wMsgFilterMax, UINT wRemoveMsg) {
    (void)lpMsg; (void)hWnd; (void)wMsgFilterMin; (void)wMsgFilterMax; (void)wRemoveMsg;
    doa3_pump_messages();
    return FALSE;
}
BOOL PeekMessageW(LPMSG lpMsg, HWND hWnd, UINT wMsgFilterMin, UINT wMsgFilterMax, UINT wRemoveMsg) {
    return PeekMessageA(lpMsg, hWnd, wMsgFilterMin, wMsgFilterMax, wRemoveMsg);
}
BOOL TranslateMessage(const MSG *lpMsg) { (void)lpMsg; return FALSE; }
LRESULT DispatchMessageA(const MSG *lpMsg) { (void)lpMsg; return 0; }
LRESULT DispatchMessageW(const MSG *lpMsg) { (void)lpMsg; return 0; }
HWND WindowFromPoint(POINT pt) { (void)pt; return (HWND)g_doa3_sdl_window; }
HCURSOR LoadCursorA(HINSTANCE hInst, LPCSTR name) { (void)hInst; (void)name; return (HCURSOR)(uintptr_t)1; }
HCURSOR SetCursor(HCURSOR hCursor) { return hCursor; }
HINSTANCE ShellExecuteA(HWND hwnd, LPCSTR op, LPCSTR file, LPCSTR params, LPCSTR dir, INT show) {
    (void)hwnd; (void)op; (void)params; (void)dir; (void)show;
    if (file && file[0]) SDL_OpenURL(file);
    return (HINSTANCE)(intptr_t)33;
}

typedef struct SdlFileDlgState {
    volatile int done;
    char path[PATH_MAX];
} SdlFileDlgState;

static void SDLCALL sdl_file_dlg_cb(void *userdata, const char *const *filelist, int filter) {
    (void)filter;
    SdlFileDlgState *st = (SdlFileDlgState *)userdata;
    if (filelist && filelist[0]) {
        snprintf(st->path, sizeof(st->path), "%s", filelist[0]);
    }
    st->done = 1;
}

BOOL GetOpenFileNameW(LPOPENFILENAMEW lpofn) {
    if (!lpofn || !lpofn->lpstrFile || lpofn->nMaxFile == 0) return FALSE;
    SDL_Window *w = lpofn->hwndOwner ? (SDL_Window *)lpofn->hwndOwner : g_doa3_sdl_window;
    SdlFileDlgState st;
    memset(&st, 0, sizeof(st));
    static const SDL_DialogFileFilter filters[] = {
        { "Xbox Disc / Archive", "iso;xiso;bin;img;afs" },
        { "All Files", "*" }
    };
    SDL_ShowOpenFileDialog(sdl_file_dlg_cb, &st, w, filters, 2, NULL, false);
    while (!st.done) {
        SDL_PumpEvents();
        Sleep(16);
    }
    if (!st.path[0]) return FALSE;
    MultiByteToWideChar(CP_UTF8, 0, st.path, -1, lpofn->lpstrFile, (int)lpofn->nMaxFile);
    return TRUE;
}
int ShowCursor(BOOL bShow) {
    if (bShow) SDL_ShowCursor(); else SDL_HideCursor();
    return bShow ? 0 : -1;
}
BOOL GetCursorPos(LPPOINT pt) {
    if (!pt) return FALSE;
    float x = 0.0f, y = 0.0f;
    SDL_GetMouseState(&x, &y);
    pt->x = (LONG)x; pt->y = (LONG)y;
    return TRUE;
}
BOOL ScreenToClient(HWND hWnd, LPPOINT pt) { (void)hWnd; (void)pt; return TRUE; }
BOOL OpenClipboard(HWND hWnd) { (void)hWnd; return TRUE; }
BOOL CloseClipboard(void) { return TRUE; }
BOOL EmptyClipboard(void) { return TRUE; }
HANDLE GetClipboardData(UINT uFormat) { (void)uFormat; return NULL; }
HANDLE SetClipboardData(UINT uFormat, HANDLE hMem) { (void)uFormat; (void)hMem; return NULL; }

UINT MapVirtualKeyA(UINT uCode, UINT uMapType) {
    (void)uMapType;
    SDL_Scancode sc = vk_to_sdl_scancode((int)uCode);
    return (UINT)sc;
}

int GetKeyNameTextA(LONG lParam, LPSTR lpString, int cchSize) {
    if (!lpString || cchSize <= 0) return 0;
    SDL_Scancode sc = (SDL_Scancode)((lParam >> 16) & 0xFF);
    const char *name = SDL_GetScancodeName(sc);
    if (!name || !name[0]) return 0;
    int n = snprintf(lpString, (size_t)cchSize, "%s", name);
    return n > 0 ? n : 0;
}

/* ========================================================================
 * Native SDL3 Gamepad -> XInput backend (supports Steam Deck, Xbox,
 * DualShock 4, DualSense, Switch Pro, Fightsticks seamlessly on Linux)
 * ======================================================================== */
static SDL_Gamepad   *s_sdl_pads[XUSER_MAX_COUNT];
static SDL_JoystickID s_sdl_pad_ids[XUSER_MAX_COUNT];
static DWORD          s_sdl_pad_pkt[XUSER_MAX_COUNT];
static XINPUT_GAMEPAD s_sdl_pad_prev[XUSER_MAX_COUNT];

static void sdl_pads_refresh(void) {
    if (!SDL_WasInit(SDL_INIT_GAMEPAD)) return;
    SDL_UpdateGamepads();
    /* Close disconnected slots */
    for (int i = 0; i < XUSER_MAX_COUNT; ++i) {
        if (s_sdl_pads[i] && !SDL_GamepadConnected(s_sdl_pads[i])) {
            SDL_CloseGamepad(s_sdl_pads[i]);
            s_sdl_pads[i] = NULL;
            s_sdl_pad_ids[i] = 0;
        }
    }
    int count = 0;
    SDL_JoystickID *ids = SDL_GetGamepads(&count);
    if (!ids) return;
    for (int j = 0; j < count; ++j) {
        int already = 0;
        for (int i = 0; i < XUSER_MAX_COUNT; ++i) {
            if (s_sdl_pads[i] && s_sdl_pad_ids[i] == ids[j]) { already = 1; break; }
        }
        if (already) continue;
        for (int i = 0; i < XUSER_MAX_COUNT; ++i) {
            if (!s_sdl_pads[i]) {
                SDL_Gamepad *gp = SDL_OpenGamepad(ids[j]);
                if (gp) {
                    s_sdl_pads[i] = gp;
                    s_sdl_pad_ids[i] = ids[j];
                    s_sdl_pad_pkt[i]++;
                }
                break;
            }
        }
    }
    SDL_free(ids);
}

DWORD XInputGetState(DWORD idx, XINPUT_STATE *pState) {
    if (!pState || idx >= XUSER_MAX_COUNT) return ERROR_DEVICE_NOT_CONNECTED;
    sdl_pads_refresh();
    SDL_Gamepad *gp = s_sdl_pads[idx];
    if (!gp) return ERROR_DEVICE_NOT_CONNECTED;

    XINPUT_GAMEPAD g;
    memset(&g, 0, sizeof(g));
    if (SDL_GetGamepadButton(gp, SDL_GAMEPAD_BUTTON_DPAD_UP))        g.wButtons |= XINPUT_GAMEPAD_DPAD_UP;
    if (SDL_GetGamepadButton(gp, SDL_GAMEPAD_BUTTON_DPAD_DOWN))      g.wButtons |= XINPUT_GAMEPAD_DPAD_DOWN;
    if (SDL_GetGamepadButton(gp, SDL_GAMEPAD_BUTTON_DPAD_LEFT))      g.wButtons |= XINPUT_GAMEPAD_DPAD_LEFT;
    if (SDL_GetGamepadButton(gp, SDL_GAMEPAD_BUTTON_DPAD_RIGHT))     g.wButtons |= XINPUT_GAMEPAD_DPAD_RIGHT;
    if (SDL_GetGamepadButton(gp, SDL_GAMEPAD_BUTTON_START))          g.wButtons |= XINPUT_GAMEPAD_START;
    if (SDL_GetGamepadButton(gp, SDL_GAMEPAD_BUTTON_BACK))           g.wButtons |= XINPUT_GAMEPAD_BACK;
    if (SDL_GetGamepadButton(gp, SDL_GAMEPAD_BUTTON_LEFT_STICK))     g.wButtons |= XINPUT_GAMEPAD_LEFT_THUMB;
    if (SDL_GetGamepadButton(gp, SDL_GAMEPAD_BUTTON_RIGHT_STICK))    g.wButtons |= XINPUT_GAMEPAD_RIGHT_THUMB;
    if (SDL_GetGamepadButton(gp, SDL_GAMEPAD_BUTTON_LEFT_SHOULDER))  g.wButtons |= XINPUT_GAMEPAD_LEFT_SHOULDER;
    if (SDL_GetGamepadButton(gp, SDL_GAMEPAD_BUTTON_RIGHT_SHOULDER)) g.wButtons |= XINPUT_GAMEPAD_RIGHT_SHOULDER;
    if (SDL_GetGamepadButton(gp, SDL_GAMEPAD_BUTTON_SOUTH))          g.wButtons |= XINPUT_GAMEPAD_A;
    if (SDL_GetGamepadButton(gp, SDL_GAMEPAD_BUTTON_EAST))           g.wButtons |= XINPUT_GAMEPAD_B;
    if (SDL_GetGamepadButton(gp, SDL_GAMEPAD_BUTTON_WEST))           g.wButtons |= XINPUT_GAMEPAD_X;
    if (SDL_GetGamepadButton(gp, SDL_GAMEPAD_BUTTON_NORTH))          g.wButtons |= XINPUT_GAMEPAD_Y;

    int lt = SDL_GetGamepadAxis(gp, SDL_GAMEPAD_AXIS_LEFT_TRIGGER);
    int rt = SDL_GetGamepadAxis(gp, SDL_GAMEPAD_AXIS_RIGHT_TRIGGER);
    g.bLeftTrigger  = (BYTE)(lt > 0 ? (lt * 255) / 32767 : 0);
    g.bRightTrigger = (BYTE)(rt > 0 ? (rt * 255) / 32767 : 0);

    /* SDL Y-axis is +down; XInput Y-axis is +up. */
    int lx = SDL_GetGamepadAxis(gp, SDL_GAMEPAD_AXIS_LEFTX);
    int ly = SDL_GetGamepadAxis(gp, SDL_GAMEPAD_AXIS_LEFTY);
    int rx = SDL_GetGamepadAxis(gp, SDL_GAMEPAD_AXIS_RIGHTX);
    int ry = SDL_GetGamepadAxis(gp, SDL_GAMEPAD_AXIS_RIGHTY);
    g.sThumbLX = (SHORT)lx;
    g.sThumbLY = (SHORT)(ly == -32768 ? 32767 : -ly);
    g.sThumbRX = (SHORT)rx;
    g.sThumbRY = (SHORT)(ry == -32768 ? 32767 : -ry);

    if (memcmp(&g, &s_sdl_pad_prev[idx], sizeof(g)) != 0) {
        s_sdl_pad_prev[idx] = g;
        s_sdl_pad_pkt[idx]++;
    }
    pState->dwPacketNumber = s_sdl_pad_pkt[idx];
    pState->Gamepad = g;
    return ERROR_SUCCESS;
}

DWORD XInputSetState(DWORD idx, XINPUT_VIBRATION *pVibration) {
    if (!pVibration || idx >= XUSER_MAX_COUNT) return ERROR_DEVICE_NOT_CONNECTED;
    SDL_Gamepad *gp = s_sdl_pads[idx];
    if (!gp) return ERROR_DEVICE_NOT_CONNECTED;
    SDL_RumbleGamepad(gp, pVibration->wLeftMotorSpeed, pVibration->wRightMotorSpeed, 5000);
    return ERROR_SUCCESS;
}

DWORD XInputGetCapabilities(DWORD idx, DWORD dwFlags, XINPUT_CAPABILITIES *pCap) {
    (void)dwFlags;
    if (!pCap || idx >= XUSER_MAX_COUNT) return ERROR_DEVICE_NOT_CONNECTED;
    sdl_pads_refresh();
    if (!s_sdl_pads[idx]) return ERROR_DEVICE_NOT_CONNECTED;
    memset(pCap, 0, sizeof(*pCap));
    pCap->Type = XINPUT_DEVTYPE_GAMEPAD;
    pCap->SubType = XINPUT_DEVSUBTYPE_GAMEPAD;
    pCap->Flags = XINPUT_CAPS_FFB_SUPPORTED;
    return ERROR_SUCCESS;
}

/* ========================================================================
 * MSVC wide printf format translator (%s -> %ls, %S/%hs -> %s) & misc CRT/Win32
 * ======================================================================== */
int doa3_msvc_vswprintf(wchar_t *buf, size_t count, const wchar_t *fmt, va_list ap) {
    if (!buf || !count || !fmt) return -1;
    wchar_t fixed[1024];
    size_t o = 0;
    const wchar_t *p = fmt;
    while (*p && o + 4 < sizeof(fixed) / sizeof(fixed[0])) {
        if (*p != L'%') {
            fixed[o++] = *p++;
            continue;
        }
        fixed[o++] = *p++;
        if (*p == L'%') { fixed[o++] = *p++; continue; }
        /* Copy flags, width, precision */
        while (*p && wcschr(L"-+ #0*0123456789.", *p)) {
            if (o + 4 >= sizeof(fixed) / sizeof(fixed[0])) break;
            fixed[o++] = *p++;
        }
        /* Length modifier */
        wchar_t len1 = 0, len2 = 0;
        if (*p == L'h' || *p == L'l' || *p == L'z' || *p == L't' || *p == L'j') {
            len1 = *p++;
            if ((*p == L'h' || *p == L'l') && *p == len1) len2 = *p++;
        } else if (*p == L'I' && p[1] == L'6' && p[2] == L'4') {
            len1 = L'l'; len2 = L'l'; p += 3;
        }
        wchar_t spec = *p ? *p++ : 0;
        if (spec == L's') {
            if (len1 == L'h') {
                fixed[o++] = L's'; /* %hs = narrow char* in both MSVC & glibc */
            } else {
                fixed[o++] = L'l';
                fixed[o++] = L's'; /* MSVC %s / %ls = wchar_t* -> glibc %ls */
            }
        } else if (spec == L'S') {
            fixed[o++] = L's';     /* MSVC %S = narrow char* -> glibc %s */
        } else if (spec == L'c') {
            if (len1 == L'h') {
                fixed[o++] = L'c';
            } else {
                fixed[o++] = L'l';
                fixed[o++] = L'c';
            }
        } else if (spec == L'C') {
            fixed[o++] = L'c';
        } else {
            if (len1) fixed[o++] = len1;
            if (len2) fixed[o++] = len2;
            if (spec) fixed[o++] = spec;
        }
    }
    fixed[o] = 0;
    return vswprintf(buf, count, fixed, ap);
}

void __debugbreak(void) {
    __builtin_trap();
}

unsigned int _clearfp(void) {
    feclearexcept(FE_ALL_EXCEPT);
    return 0;
}

int _putenv(const char *envstring) {
    if (!envstring) return -1;
    const char *eq = strchr(envstring, '=');
    if (!eq || eq == envstring) return -1;
    size_t nlen = (size_t)(eq - envstring);
    char name[256];
    if (nlen >= sizeof(name)) return -1;
    memcpy(name, envstring, nlen);
    name[nlen] = '\0';
    if (eq[1] == '\0')
        return unsetenv(name);
    return setenv(name, eq + 1, 1);
}

SIZE_T HeapSize(HANDLE hHeap, DWORD dwFlags, LPCVOID lpMem) {
    (void)hHeap; (void)dwFlags;
    if (!lpMem) return (SIZE_T)-1;
    return (SIZE_T)malloc_usable_size((void *)lpMem);
}

int GetThreadPriority(HANDLE hThread) {
    (void)hThread;
    return THREAD_PRIORITY_NORMAL;
}

DWORD QueueUserAPC(PAPCFUNC pfnAPC, HANDLE hThread, ULONG_PTR dwData) {
    (void)pfnAPC; (void)hThread; (void)dwData;
    return 1;
}

void RtlUnwind(PVOID TargetFrame, PVOID TargetIp, PEXCEPTION_RECORD ExceptionRecord, PVOID ReturnValue) {
    (void)TargetFrame; (void)TargetIp; (void)ExceptionRecord; (void)ReturnValue;
}

void RaiseException(DWORD dwExceptionCode, DWORD dwExceptionFlags, DWORD nNumberOfArguments, const ULONG_PTR *lpArguments) {
    (void)dwExceptionFlags; (void)nNumberOfArguments; (void)lpArguments;
    fprintf(stderr, "[win32_compat] RaiseException(0x%08X)\n", (unsigned)dwExceptionCode);
}

DWORD GetEnvironmentVariableW(LPCWSTR lpName, LPWSTR lpBuffer, DWORD nSize) {
    if (!lpName) return 0;
    char name_u8[256];
    size_t i = 0;
    while (lpName[i] && i + 1 < sizeof(name_u8)) {
        name_u8[i] = (char)(lpName[i] & 0xFF);
        ++i;
    }
    name_u8[i] = '\0';
    const char *val = getenv(name_u8);
    if (!val) {
        SetLastError(ERROR_ENVVAR_NOT_FOUND);
        return 0;
    }
    size_t len = strlen(val);
    if (!lpBuffer || nSize == 0) return (DWORD)(len + 1);
    if (len + 1 > (size_t)nSize) return (DWORD)(len + 1);
    for (size_t j = 0; j <= len; ++j)
        lpBuffer[j] = (WCHAR)(unsigned char)val[j];
    return (DWORD)len;
}

DWORD GetWindowThreadProcessId(HWND hWnd, LPDWORD lpdwProcessId) {
    (void)hWnd;
    if (lpdwProcessId) *lpdwProcessId = GetCurrentProcessId();
    return GetCurrentThreadId();
}

BOOL SystemTimeToTzSpecificLocalTime(const TIME_ZONE_INFORMATION *lpTimeZoneInformation,
                                     const SYSTEMTIME *lpUniversalTime,
                                     LPSYSTEMTIME lpLocalTime) {
    (void)lpTimeZoneInformation;
    if (!lpUniversalTime || !lpLocalTime) return FALSE;
    struct tm u;
    memset(&u, 0, sizeof(u));
    u.tm_year = (int)lpUniversalTime->wYear - 1900;
    u.tm_mon  = (int)lpUniversalTime->wMonth - 1;
    u.tm_mday = (int)lpUniversalTime->wDay;
    u.tm_hour = (int)lpUniversalTime->wHour;
    u.tm_min  = (int)lpUniversalTime->wMinute;
    u.tm_sec  = (int)lpUniversalTime->wSecond;
    time_t t = timegm(&u);
    struct tm loc;
    if (!localtime_r(&t, &loc)) return FALSE;
    tm_to_systemtime(&loc, lpUniversalTime->wMilliseconds, lpLocalTime);
    return TRUE;
}

#endif /* !_WIN32 */
