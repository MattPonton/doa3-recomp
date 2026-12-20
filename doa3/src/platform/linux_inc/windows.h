#ifndef DOA3_LINUX_WINDOWS_H
#define DOA3_LINUX_WINDOWS_H

#ifndef _GNU_SOURCE
#define _GNU_SOURCE 1
#endif

/* Pull in DXVK-Native's Win32/COM base definitions (BOOL, DWORD, HANDLE, HWND,
 * HRESULT, GUID, RECT, POINT, LARGE_INTEGER, IUnknown, FAILED, ZeroMemory, ...)
 * so Direct3D 11 / DXGI headers never clash with our POSIX Win32 layer. */
#include_next <windows.h>

#include <stddef.h>
#include <stdint.h>
#include <stdbool.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>
#include <stdarg.h>
#include <ctype.h>
#include <wchar.h>
#include <wctype.h>
#include <time.h>
#include <errno.h>
#include <unistd.h>
#include <fcntl.h>
#include <pthread.h>
#include <sys/types.h>
#include <sys/stat.h>

#ifdef __cplusplus
extern "C" {
#endif

/* ── Calling conventions & compiler annotations ───────────────────────── */
#ifndef __cdecl
#define __cdecl
#endif
#ifndef __fastcall
#define __fastcall
#endif
#ifndef CALLBACK
#define CALLBACK
#endif
#ifndef PASCAL      /* UnRAR's dll.hpp (rar_extract.cpp) */
#define PASCAL
#endif
#ifndef APIENTRY
#define APIENTRY
#endif
#ifndef __forceinline
#define __forceinline inline __attribute__((always_inline))
#endif
#ifndef __inline
#define __inline inline
#endif
#ifndef __declspec
#define __declspec_thread       _Thread_local
#define __declspec_noinline     __attribute__((noinline))
#define __declspec_noreturn     __attribute__((noreturn))
#define __declspec_dllexport
#define __declspec_dllimport
#define __declspec_align(n)     __attribute__((aligned(n)))
#define __declspec(x)           __declspec_##x
#endif
#ifndef UNREFERENCED_PARAMETER
#define UNREFERENCED_PARAMETER(P) ((void)(P))
#endif
#ifndef MAX_PATH
#define MAX_PATH 260
#endif

/* ── MSVC CRT string / file compatibility ─────────────────────────────── */
#ifndef _stricmp
#define _stricmp strcasecmp
#endif
#ifndef _strnicmp
#define _strnicmp strncasecmp
#endif
#ifndef _strdup
#define _strdup strdup
#endif
#ifndef _snprintf
#define _snprintf snprintf
#endif
#ifndef _vsnprintf
#define _vsnprintf vsnprintf
#endif
#ifndef _TRUNCATE
#define _TRUNCATE ((size_t)-1)
#endif
#ifndef _snprintf_s
static inline int _snprintf_s(char *buf, size_t size, size_t count, const char *fmt, ...) {
    (void)count;
    va_list ap;
    va_start(ap, fmt);
    int r = vsnprintf(buf, size, fmt, ap);
    va_end(ap);
    return r;
}
#endif
#ifndef _vsnprintf_s
static inline int _vsnprintf_s(char *buf, size_t size, size_t count, const char *fmt, va_list ap) {
    (void)count;
    return vsnprintf(buf, size, fmt, ap);
}
#endif
#ifndef sprintf_s
#define sprintf_s snprintf
#endif
#ifndef strcpy_s
static inline int strcpy_s(char *dst, size_t size, const char *src) {
    if (!dst || !size) return EINVAL;
    if (!src) { dst[0] = '\0'; return EINVAL; }
    size_t n = strlen(src);
    if (n >= size) n = size - 1;
    memcpy(dst, src, n);
    dst[n] = '\0';
    return 0;
}
#endif
#ifndef strncpy_s
static inline int strncpy_s(char *dst, size_t size, const char *src, size_t count) {
    if (!dst || !size) return EINVAL;
    if (!src) { dst[0] = '\0'; return EINVAL; }
    size_t maxc = (count == _TRUNCATE || count >= size) ? (size - 1) : count;
    size_t n = strnlen(src, maxc);
    memcpy(dst, src, n);
    dst[n] = '\0';
    return 0;
}
static inline int strcat_s(char *dst, size_t size, const char *src) {
    if (!dst || !size) return EINVAL;
    if (!src) return EINVAL;
    size_t cur = strnlen(dst, size);
    if (cur >= size) return EINVAL;
    return strcpy_s(dst + cur, size - cur, src);
}
#endif
FILE *doa3_linux_fopen(const char *path, const char *mode);
#ifndef fopen_s
static inline int fopen_s(FILE **f, const char *path, const char *mode) {
    if (!f) return EINVAL;
    *f = doa3_linux_fopen(path, mode);
    return *f ? 0 : errno;
}
#endif
#ifndef DOA3_WIN32_COMPAT_IMPL
#define fopen doa3_linux_fopen
#endif
static inline int _wcsicmp(const wchar_t *a, const wchar_t *b) {
    while (*a && *b) {
        wint_t ca = towlower((wint_t)*a++);
        wint_t cb = towlower((wint_t)*b++);
        if (ca != cb) return (int)ca - (int)cb;
    }
    return (int)towlower((wint_t)*a) - (int)towlower((wint_t)*b);
}
static inline int _wcsnicmp(const wchar_t *a, const wchar_t *b, size_t n) {
    while (n-- && *a && *b) {
        wint_t ca = towlower((wint_t)*a++);
        wint_t cb = towlower((wint_t)*b++);
        if (ca != cb) return (int)ca - (int)cb;
    }
    if ((ssize_t)n < 0) return 0;
    return (int)towlower((wint_t)*a) - (int)towlower((wint_t)*b);
}
int doa3_msvc_vswprintf(wchar_t *buf, size_t count, const wchar_t *fmt, va_list ap);
static inline int _snwprintf(wchar_t *buf, size_t count, const wchar_t *fmt, ...) {
    va_list ap;
    va_start(ap, fmt);
    int r = doa3_msvc_vswprintf(buf, count, fmt, ap);
    va_end(ap);
    return r;
}
#ifndef swprintf_s
#define swprintf_s _snwprintf
#endif
static inline int wcscpy_s(wchar_t *dst, size_t size, const wchar_t *src) {
    if (!dst || !size) return EINVAL;
    if (!src) { dst[0] = 0; return EINVAL; }
    size_t n = wcslen(src);
    if (n >= size) n = size - 1;
    wmemcpy(dst, src, n);
    dst[n] = 0;
    return 0;
}
static inline int wcsncpy_s(wchar_t *dst, size_t size, const wchar_t *src, size_t count) {
    if (!dst || !size) return EINVAL;
    if (!src) { dst[0] = 0; return EINVAL; }
    size_t maxc = (count == _TRUNCATE || count >= size) ? (size - 1) : count;
    size_t n = wcsnlen(src, maxc);
    wmemcpy(dst, src, n);
    dst[n] = 0;
    return 0;
}
static inline int wcscat_s(wchar_t *dst, size_t size, const wchar_t *src) {
    if (!dst || !size || !src) return EINVAL;
    size_t cur = wcsnlen(dst, size);
    if (cur >= size) return EINVAL;
    return wcscpy_s(dst + cur, size - cur, src);
}
#ifndef wsprintfA
#define wsprintfA sprintf
#endif
#ifndef _alloca
#define _alloca(n) __builtin_alloca(n)
#endif
static inline void YieldProcessor(void) { __asm__ __volatile__("pause" ::: "memory"); }
void __debugbreak(void);
unsigned int _clearfp(void);
int _putenv(const char *envstring);
static inline void *_aligned_malloc(size_t size, size_t alignment) {
    void *p = NULL;
    if (alignment < sizeof(void *)) alignment = sizeof(void *);
    if (posix_memalign(&p, alignment, size ? size : 1) != 0) return NULL;
    return p;
}
static inline void _aligned_free(void *p) { free(p); }
#ifndef _fseeki64
#define _fseeki64 fseeko
#endif
#ifndef _ftelli64
#define _ftelli64 ftello
#endif
#ifndef __int64
typedef int64_t __int64;
#endif
static inline int _snwprintf_s(wchar_t *buf, size_t size, size_t count, const wchar_t *fmt, ...) {
    (void)count;
    va_list ap;
    va_start(ap, fmt);
    int r = doa3_msvc_vswprintf(buf, size, fmt, ap);
    va_end(ap);
    return r;
}
int _wfopen_s(FILE **f, const wchar_t *path, const wchar_t *mode);
FILE *_wfopen(const wchar_t *path, const wchar_t *mode);

/* ── Additional Win32 primitive types ─────────────────────────────────── */
typedef char CCHAR;
typedef char *PSTR, *PCHAR;
typedef const char *PCCH;
typedef WCHAR *PWCHAR;
typedef unsigned char *PBYTE, *LPBYTE;
typedef uint16_t *PWORD, *LPWORD, *PUSHORT;
typedef uint32_t *PDWORD, *PUINT, *PULONG;
typedef int32_t *PLONG, *PINT;
typedef uint64_t *PULONGLONG, *PDWORD64, DWORD64;
typedef int64_t *PLONGLONG;
typedef int64_t LONG64;
typedef uint64_t ULONG64;
typedef int32_t *PBOOL, *LPBOOL;
typedef float *PFLOAT;
typedef uint8_t BOOLEAN, *PBOOLEAN;
typedef uint32_t ULONG32, ACCESS_MASK, *PACCESS_MASK;
typedef HANDLE *PHANDLE;
typedef uintptr_t DWORD_PTR, *PDWORD_PTR;
typedef size_t *PSIZE_T;
typedef intptr_t SSIZE_T;
typedef intptr_t LRESULT;
typedef uintptr_t WPARAM;
typedef intptr_t LPARAM;
typedef uint16_t ATOM;
typedef HANDLE HICON, HCURSOR, HBRUSH, HFONT, HBITMAP, HMENU, HRGN, HDROP;
typedef unsigned short LANGID;
typedef uint32_t LCID;
typedef int32_t NTSTATUS;
typedef LARGE_INTEGER *PLARGE_INTEGER;
#ifndef RtlCopyMemory
#define RtlCopyMemory(d, s, l) memcpy((d), (s), (l))
#endif
#ifndef RtlMoveMemory
#define RtlMoveMemory(d, s, l) memmove((d), (s), (l))
#endif
#ifndef RtlFillMemory
#define RtlFillMemory(d, l, f) memset((d), (f), (l))
#endif
#ifndef CopyMemory
#define CopyMemory RtlCopyMemory
#endif
#ifndef MoveMemory
#define MoveMemory RtlMoveMemory
#endif
#ifndef FillMemory
#define FillMemory RtlFillMemory
#endif
#ifndef SecureZeroMemory
#define SecureZeroMemory(p, n) memset((p), 0, (n))
#endif
typedef union _ULARGE_INTEGER {
    struct { DWORD LowPart; DWORD HighPart; };
    struct { DWORD LowPart; DWORD HighPart; } u;
    ULONGLONG QuadPart;
} ULARGE_INTEGER, *PULARGE_INTEGER;

typedef struct _FILETIME {
    DWORD dwLowDateTime;
    DWORD dwHighDateTime;
} FILETIME, *PFILETIME, *LPFILETIME;

typedef struct _SYSTEMTIME {
    WORD wYear;
    WORD wMonth;
    WORD wDayOfWeek;
    WORD wDay;
    WORD wHour;
    WORD wMinute;
    WORD wSecond;
    WORD wMilliseconds;
} SYSTEMTIME, *PSYSTEMTIME, *LPSYSTEMTIME;

typedef struct _MEMORYSTATUSEX {
    DWORD dwLength;
    DWORD dwMemoryLoad;
    ULONGLONG ullTotalPhys;
    ULONGLONG ullAvailPhys;
    ULONGLONG ullTotalPageFile;
    ULONGLONG ullAvailPageFile;
    ULONGLONG ullTotalVirtual;
    ULONGLONG ullAvailVirtual;
    ULONGLONG ullAvailExtendedVirtual;
} MEMORYSTATUSEX, *LPMEMORYSTATUSEX;

typedef struct _SYSTEM_INFO {
    DWORD dwOemId;
    DWORD dwPageSize;
    LPVOID lpMinimumApplicationAddress;
    LPVOID lpMaximumApplicationAddress;
    DWORD_PTR dwActiveProcessorMask;
    DWORD dwNumberOfProcessors;
    DWORD dwProcessorType;
    DWORD dwAllocationGranularity;
    WORD wProcessorLevel;
    WORD wProcessorRevision;
} SYSTEM_INFO, *LPSYSTEM_INFO;

typedef struct _OVERLAPPED {
    ULONG_PTR Internal;
    ULONG_PTR InternalHigh;
    DWORD Offset;
    DWORD OffsetHigh;
    HANDLE hEvent;
} OVERLAPPED, *LPOVERLAPPED;

typedef SECURITY_ATTRIBUTES *LPSECURITY_ATTRIBUTES;
typedef MEMORYSTATUS *LPMEMORYSTATUS;

typedef DWORD (*LPTHREAD_START_ROUTINE)(LPVOID lpThreadParameter);
typedef void (*LPFIBER_START_ROUTINE)(LPVOID lpFiberParameter);

/* ── Synchronization: CRITICAL_SECTION & SRWLOCK ──────────────────────── */
typedef struct _CRITICAL_SECTION {
    pthread_mutex_t mutex;
    int initialized;
} CRITICAL_SECTION, *PCRITICAL_SECTION, *LPCRITICAL_SECTION, RTL_CRITICAL_SECTION, *PRTL_CRITICAL_SECTION;

typedef struct _SRWLOCK {
    pthread_mutex_t mu;
} SRWLOCK, *PSRWLOCK;
#define SRWLOCK_INIT { PTHREAD_MUTEX_INITIALIZER }

typedef struct _CONDITION_VARIABLE {
    pthread_cond_t cv;
    int initialized;
} CONDITION_VARIABLE, *PCONDITION_VARIABLE;
#define CONDITION_VARIABLE_INIT { PTHREAD_COND_INITIALIZER, 1 }

void InitializeCriticalSection(LPCRITICAL_SECTION cs);
void InitializeCriticalSectionAndSpinCount(LPCRITICAL_SECTION cs, DWORD spin);
void DeleteCriticalSection(LPCRITICAL_SECTION cs);
void EnterCriticalSection(LPCRITICAL_SECTION cs);
BOOL TryEnterCriticalSection(LPCRITICAL_SECTION cs);
void LeaveCriticalSection(LPCRITICAL_SECTION cs);

void InitializeSRWLock(PSRWLOCK lock);
void AcquireSRWLockExclusive(PSRWLOCK lock);
BOOL TryAcquireSRWLockExclusive(PSRWLOCK lock);
void ReleaseSRWLockExclusive(PSRWLOCK lock);
void AcquireSRWLockShared(PSRWLOCK lock);
void ReleaseSRWLockShared(PSRWLOCK lock);
void InitializeConditionVariable(PCONDITION_VARIABLE cv);
void WakeConditionVariable(PCONDITION_VARIABLE cv);
void WakeAllConditionVariable(PCONDITION_VARIABLE cv);
BOOL SleepConditionVariableSRW(PCONDITION_VARIABLE cv, PSRWLOCK lock, DWORD ms, ULONG flags);
BOOL SleepConditionVariableCS(PCONDITION_VARIABLE cv, PCRITICAL_SECTION cs, DWORD ms);

typedef struct _INIT_ONCE {
    pthread_mutex_t mu;
    int done;
} INIT_ONCE, *PINIT_ONCE, *LPINIT_ONCE;
#define INIT_ONCE_STATIC_INIT { PTHREAD_MUTEX_INITIALIZER, 0 }
typedef BOOL (*PINIT_ONCE_FN)(PINIT_ONCE InitOnce, PVOID Parameter, PVOID *Context);
BOOL InitOnceExecuteOnce(PINIT_ONCE InitOnce, PINIT_ONCE_FN InitFn, PVOID Parameter, LPVOID *Context);

/* ── Atomics / Interlocked (type-generic so both LONG/int32 and long work safely on LP64) ─ */
#define InterlockedIncrement(v)        __atomic_add_fetch((v), 1, __ATOMIC_SEQ_CST)
#define InterlockedDecrement(v)        __atomic_sub_fetch((v), 1, __ATOMIC_SEQ_CST)
#define InterlockedExchange(t, val)    __atomic_exchange_n((t), (val), __ATOMIC_SEQ_CST)
#define InterlockedExchangeAdd(t, val) __atomic_fetch_add((t), (val), __ATOMIC_SEQ_CST)
static inline LONG InterlockedCompareExchange(volatile LONG *dst, LONG exch, LONG cmp) {
    LONG expected = cmp;
    __atomic_compare_exchange_n(dst, &expected, exch, false, __ATOMIC_SEQ_CST, __ATOMIC_SEQ_CST);
    return expected;
}
static inline LONGLONG InterlockedIncrement64(volatile LONGLONG *v) { return __atomic_add_fetch(v, 1, __ATOMIC_SEQ_CST); }
static inline LONGLONG InterlockedExchange64(volatile LONGLONG *t, LONGLONG val) { return __atomic_exchange_n(t, val, __ATOMIC_SEQ_CST); }
static inline LONGLONG InterlockedExchangeAdd64(volatile LONGLONG *t, LONGLONG val) { return __atomic_fetch_add(t, val, __ATOMIC_SEQ_CST); }
static inline LONGLONG InterlockedCompareExchange64(volatile LONGLONG *dst, LONGLONG exch, LONGLONG cmp) {
    LONGLONG expected = cmp;
    __atomic_compare_exchange_n(dst, &expected, exch, false, __ATOMIC_SEQ_CST, __ATOMIC_SEQ_CST);
    return expected;
}
static inline PVOID InterlockedExchangePointer(volatile PVOID *t, PVOID val) { return __atomic_exchange_n(t, val, __ATOMIC_SEQ_CST); }
static inline PVOID InterlockedCompareExchangePointer(volatile PVOID *dst, PVOID exch, PVOID cmp) {
    PVOID expected = cmp;
    __atomic_compare_exchange_n(dst, &expected, exch, false, __ATOMIC_SEQ_CST, __ATOMIC_SEQ_CST);
    return expected;
}
static inline void MemoryBarrier(void) { __atomic_thread_fence(__ATOMIC_SEQ_CST); }

/* ── Time & Sleep ─────────────────────────────────────────────────────── */
BOOL QueryPerformanceCounter(LARGE_INTEGER *lpPerformanceCount);
BOOL QueryPerformanceFrequency(LARGE_INTEGER *lpFrequency);
DWORD GetTickCount(void);
ULONGLONG GetTickCount64(void);
void Sleep(DWORD dwMilliseconds);
void GetSystemTimeAsFileTime(LPFILETIME lpSystemTimeAsFileTime);
void GetLocalTime(LPSYSTEMTIME lpSystemTime);
void GetSystemTime(LPSYSTEMTIME lpSystemTime);
BOOL FileTimeToSystemTime(const FILETIME *ft, LPSYSTEMTIME st);
BOOL SystemTimeToFileTime(const SYSTEMTIME *st, LPFILETIME ft);
BOOL FileTimeToLocalFileTime(const FILETIME *ft, LPFILETIME local);
static inline LONG CompareFileTime(const FILETIME *a, const FILETIME *b) {
    uint64_t ua = ((uint64_t)a->dwHighDateTime << 32) | a->dwLowDateTime;
    uint64_t ub = ((uint64_t)b->dwHighDateTime << 32) | b->dwLowDateTime;
    return (ua < ub) ? -1 : (ua > ub) ? 1 : 0;
}
static inline BOOL IsBadReadPtr(const void *lp, UINT_PTR ucb) { (void)ucb; return lp == NULL ? TRUE : FALSE; }

/* ── Error codes & GetLastError ───────────────────────────────────────── */
#define ERROR_SUCCESS                   0u
#define NO_ERROR                        0u
#define ERROR_FILE_NOT_FOUND            2u
#define ERROR_PATH_NOT_FOUND            3u
#define ERROR_ACCESS_DENIED             5u
#define ERROR_INVALID_HANDLE            6u
#define ERROR_NOT_ENOUGH_MEMORY         8u
#define ERROR_INVALID_DATA              13u
#define ERROR_NO_MORE_FILES             18u
#define ERROR_WRITE_FAULT               29u
#define ERROR_WRITE_PROTECT             19u
#define ERROR_NOT_READY                 21u
#define ERROR_CRC                       23u
#define ERROR_SECTOR_NOT_FOUND          27u
#define ERROR_SHARING_VIOLATION         32u
#define ERROR_LOCK_VIOLATION            33u
#define ERROR_HANDLE_EOF                38u
#define ERROR_HANDLE_DISK_FULL          39u
#define ERROR_DEV_NOT_EXIST             55u
#define ERROR_FILE_EXISTS               80u
#define ERROR_INVALID_PARAMETER         87u
#define ERROR_BUFFER_OVERFLOW           111u
#define ERROR_DISK_FULL                 112u
#define ERROR_INSUFFICIENT_BUFFER       122u
#define ERROR_PRIVILEGE_NOT_HELD        1314u
#define ERROR_DIR_NOT_EMPTY             145u
#define ERROR_ALREADY_EXISTS            183u
#define ERROR_MORE_DATA                 234u
#define ERROR_IO_PENDING                997u
#define ERROR_DEVICE_NOT_CONNECTED      1167u
#define ERROR_TIMEOUT                   1460u
#define ERROR_NO_SYSTEM_RESOURCES       1450u
#define ERROR_CALL_NOT_IMPLEMENTED      120u
#define ERROR_GEN_FAILURE               31u
#define ERROR_NOT_SUPPORTED             50u
#define ERROR_CANCELLED                 1223u
#define ERROR_COMMITMENT_LIMIT          1455u
#define ERROR_MR_MID_NOT_FOUND          317u

#define EXCEPTION_ACCESS_VIOLATION      0xC0000005u
#define STATUS_GUARD_PAGE_VIOLATION     0x80000001u
#define EXCEPTION_CONTINUE_SEARCH       0L
#define EXCEPTION_CONTINUE_EXECUTION    (-1L)
#define FILE_MAP_ALL_ACCESS             0x000F001Fu
#define GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS       0x00000004u
#define GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT 0x00000002u

DWORD GetLastError(void);
void SetLastError(DWORD dwErrCode);

/* ── Memory management ────────────────────────────────────────────────── */
#define MEM_COMMIT                      0x00001000u
#define MEM_RESERVE                     0x00002000u
#define MEM_DECOMMIT                    0x00004000u
#define MEM_RELEASE                     0x00008000u
#define MEM_FREE                        0x00010000u
#define MEM_RESET                       0x00080000u

#define PAGE_NOACCESS                   0x01u
#define PAGE_READONLY                   0x02u
#define PAGE_READWRITE                  0x04u
#define PAGE_WRITECOPY                  0x08u
#define PAGE_EXECUTE                    0x10u
#define PAGE_EXECUTE_READ               0x20u
#define PAGE_EXECUTE_READWRITE          0x40u
#define PAGE_GUARD                      0x100u
#define PAGE_NOCACHE                    0x200u
#define PAGE_WRITECOMBINE               0x400u

LPVOID VirtualAlloc(LPVOID lpAddress, SIZE_T dwSize, DWORD flAllocationType, DWORD flProtect);
BOOL VirtualFree(LPVOID lpAddress, SIZE_T dwSize, DWORD dwFreeType);
BOOL VirtualProtect(LPVOID lpAddress, SIZE_T dwSize, DWORD flNewProtect, LPDWORD lpflOldProtect);

typedef struct _MEMORY_BASIC_INFORMATION {
    PVOID  BaseAddress;
    PVOID  AllocationBase;
    DWORD  AllocationProtect;
    SIZE_T RegionSize;
    DWORD  State;
    DWORD  Protect;
    DWORD  Type;
} MEMORY_BASIC_INFORMATION, *PMEMORY_BASIC_INFORMATION;

SIZE_T VirtualQuery(LPCVOID lpAddress, PMEMORY_BASIC_INFORMATION lpBuffer, SIZE_T dwLength);

#define HEAP_ZERO_MEMORY 0x00000008u
static inline HANDLE GetProcessHeap(void) { return (HANDLE)(uintptr_t)1; }
static inline LPVOID HeapAlloc(HANDLE h, DWORD flags, SIZE_T bytes) {
    (void)h;
    return (flags & HEAP_ZERO_MEMORY) ? calloc(1, bytes ? bytes : 1) : malloc(bytes ? bytes : 1);
}
static inline LPVOID HeapReAlloc(HANDLE h, DWORD flags, LPVOID mem, SIZE_T bytes) {
    (void)h; (void)flags;
    return realloc(mem, bytes ? bytes : 1);
}
static inline BOOL HeapFree(HANDLE h, DWORD flags, LPVOID mem) {
    (void)h; (void)flags; free(mem); return TRUE;
}

typedef struct _EXCEPTION_RECORD {
    DWORD ExceptionCode;
    DWORD ExceptionFlags;
    struct _EXCEPTION_RECORD *ExceptionRecord;
    PVOID ExceptionAddress;
    DWORD NumberParameters;
    ULONG_PTR ExceptionInformation[15];
} EXCEPTION_RECORD, *PEXCEPTION_RECORD;

typedef struct _M128A {
    ULONGLONG Low;
    LONGLONG High;
} M128A, *PM128A;

#define CONTEXT_CONTROL 0x00100001u
#define CONTEXT_INTEGER 0x00100002u
#define CONTEXT_FULL    0x0010000Bu

typedef struct _CONTEXT {
    DWORD ContextFlags;
    DWORD EFlags;
    DWORD64 Rip, Rsp, Rbp, Rax, Rbx, Rcx, Rdx, Rsi, Rdi;
    DWORD64 R8, R9, R10, R11, R12, R13, R14, R15;
    M128A Xmm0, Xmm1, Xmm2, Xmm3, Xmm4, Xmm5, Xmm6, Xmm7;
    M128A Xmm8, Xmm9, Xmm10, Xmm11, Xmm12, Xmm13, Xmm14, Xmm15;
} CONTEXT, *PCONTEXT;

typedef struct _EXCEPTION_POINTERS {
    PEXCEPTION_RECORD ExceptionRecord;
    PCONTEXT ContextRecord;
} EXCEPTION_POINTERS, *PEXCEPTION_POINTERS;

typedef LONG (*PVECTORED_EXCEPTION_HANDLER)(PEXCEPTION_POINTERS ExceptionInfo);
typedef PVECTORED_EXCEPTION_HANDLER LPTOP_LEVEL_EXCEPTION_FILTER;
PVOID AddVectoredExceptionHandler(ULONG First, PVECTORED_EXCEPTION_HANDLER Handler);
ULONG RemoveVectoredExceptionHandler(PVOID Handle);
static inline LPTOP_LEVEL_EXCEPTION_FILTER SetUnhandledExceptionFilter(LPTOP_LEVEL_EXCEPTION_FILTER f) { (void)f; return NULL; }
static inline void ExitProcess(UINT uExitCode) { exit((int)uExitCode); }
static inline BOOL GetThreadContext(HANDLE hThread, PCONTEXT lpContext) { (void)hThread; (void)lpContext; return FALSE; }
static inline BOOL ReadProcessMemory(HANDLE hProc, LPCVOID base, LPVOID buf, SIZE_T sz, SIZE_T *rd) {
    (void)hProc; (void)base; (void)buf; (void)sz; if (rd) *rd = 0; return FALSE;
}
static inline int _putenv_s(const char *name, const char *val) {
    if (!name) return EINVAL;
    return (!val || !val[0]) ? unsetenv(name) : setenv(name, val, 1);
}
BOOL SetCurrentDirectoryW(LPCWSTR lpPathName);
LPWSTR GetCommandLineW(void);
LPSTR GetCommandLineA(void);
/* Frees what CommandLineToArgvW (shellapi.h) returns: one malloc block. */
static inline void *LocalFree(void *mem) { free(mem); return NULL; }
#define STD_INPUT_HANDLE  ((DWORD)-10)
#define STD_OUTPUT_HANDLE ((DWORD)-11)
#define STD_ERROR_HANDLE  ((DWORD)-12)
static inline HANDLE GetStdHandle(DWORD nStdHandle) { (void)nStdHandle; return (HANDLE)(uintptr_t)2; }
static inline BOOL GetConsoleMode(HANDLE h, LPDWORD mode) {
    (void)h;
    if (mode) *mode = 0;
    return isatty(STDERR_FILENO) ? TRUE : FALSE;
}
void doa3_linux_set_cmdline(int argc, char **argv);
void doa3_linux_set_sdl_window(void *win);
void *doa3_linux_get_sdl_window(void);

static inline WORD RtlCaptureStackBackTrace(DWORD skip, DWORD capture, PVOID *bt, PDWORD hash) {
    (void)skip; (void)capture; (void)bt; (void)hash; return 0;
}
#define CaptureStackBackTrace RtlCaptureStackBackTrace
typedef struct _NT_TIB { PVOID ExceptionList; PVOID StackBase; PVOID StackLimit; } NT_TIB;
static inline PVOID NtCurrentTeb(void) { static NT_TIB s_tib; return &s_tib; }
static inline LPVOID MapViewOfFileEx(HANDLE h, DWORD acc, DWORD hi, DWORD lo, SIZE_T bytes, LPVOID base) {
    (void)h; (void)acc; (void)hi; (void)lo; (void)bytes; (void)base; return NULL;
}
static inline HMODULE GetModuleHandleW(LPCWSTR lpModuleName) { (void)lpModuleName; return (HMODULE)(uintptr_t)1; }
static inline BOOL GetModuleHandleExA(DWORD fl, LPCSTR name, HMODULE *out) {
    (void)fl; (void)name; if (out) *out = NULL; return FALSE;
}

void GlobalMemoryStatus(LPMEMORYSTATUS lpBuffer);
BOOL GlobalMemoryStatusEx(LPMEMORYSTATUSEX lpBuffer);
void GetSystemInfo(LPSYSTEM_INFO lpSystemInfo);

/* ── Threads, Events, Semaphores, Waits ───────────────────────────────── */
#ifndef INFINITE
#define INFINITE                        0xFFFFFFFFu
#endif
#define CREATE_SUSPENDED                0x00000004u
#define THREAD_PRIORITY_IDLE            (-15)
#define THREAD_PRIORITY_LOWEST          (-2)
#define THREAD_PRIORITY_BELOW_NORMAL    (-1)
#define THREAD_PRIORITY_NORMAL          0
#define THREAD_PRIORITY_ABOVE_NORMAL    1
#define THREAD_PRIORITY_HIGHEST         2
#define THREAD_PRIORITY_TIME_CRITICAL   15
#define STILL_ACTIVE                    259u
#define WAIT_IO_COMPLETION              0x000000C0u
#define WAIT_ABANDONED_0                WAIT_ABANDONED
#define WT_EXECUTEONLYONCE              0x00000008u
#define QS_ALLINPUT                     0x04FFu
#define TIMER_MODIFY_STATE              0x0002u
#define CREATE_WAITABLE_TIMER_MANUAL_RESET     0x00000001u
#define CREATE_WAITABLE_TIMER_HIGH_RESOLUTION  0x00000002u

typedef void (*PTIMERAPCROUTINE)(LPVOID lpArgToCompletionRoutine, DWORD dwTimerLowValue, DWORD dwTimerHighValue);
HANDLE CreateWaitableTimerExW(LPSECURITY_ATTRIBUTES lpTimerAttributes, LPCWSTR lpTimerName, DWORD dwFlags, DWORD dwDesiredAccess);
BOOL SetWaitableTimer(HANDLE hTimer, const LARGE_INTEGER *lpDueTime, LONG lPeriod,
                      PTIMERAPCROUTINE pfnCompletionRoutine, LPVOID lpArgToCompletionRoutine, BOOL fResume);
DWORD MsgWaitForMultipleObjects(DWORD nCount, const HANDLE *lpHandles, BOOL bWaitAll, DWORD dwMilliseconds, DWORD dwWakeMask);

typedef PVOID PTP_CALLBACK_INSTANCE;
typedef void (*PTP_SIMPLE_CALLBACK)(PTP_CALLBACK_INSTANCE Instance, PVOID Context);
typedef void (*WAITORTIMERCALLBACK)(PVOID lpParameter, BOOLEAN TimerOrWaitFired);
HANDLE CreateTimerQueue(void);
BOOL DeleteTimerQueueEx(HANDLE TimerQueue, HANDLE CompletionEvent);
BOOL CreateTimerQueueTimer(PHANDLE phNewTimer, HANDLE TimerQueue, WAITORTIMERCALLBACK Callback,
                           PVOID Parameter, DWORD DueTime, DWORD Period, ULONG Flags);
BOOL DeleteTimerQueueTimer(HANDLE TimerQueue, HANDLE Timer, HANDLE CompletionEvent);
BOOL TrySubmitThreadpoolCallback(PTP_SIMPLE_CALLBACK pfns, PVOID pv, PVOID pcbe);
DWORD SleepEx(DWORD dwMilliseconds, BOOL bAlertable);
DWORD WaitForSingleObjectEx(HANDLE hHandle, DWORD dwMilliseconds, BOOL bAlertable);
DWORD WaitForMultipleObjectsEx(DWORD nCount, const HANDLE *lpHandles, BOOL bWaitAll, DWORD dwMilliseconds, BOOL bAlertable);
BOOL GetExitCodeThread(HANDLE hThread, LPDWORD lpExitCode);
DWORD ResumeThread(HANDLE hThread);
DWORD SuspendThread(HANDLE hThread);
BOOL DuplicateHandle(HANDLE hSourceProcess, HANDLE hSource, HANDLE hTargetProcess,
                     LPHANDLE lpTarget, DWORD dwDesiredAccess, BOOL bInherit, DWORD dwOptions);

HANDLE CreateEventA(LPSECURITY_ATTRIBUTES attr, BOOL manual_reset, BOOL initial_state, LPCSTR name);
static inline HANDLE CreateEventW(LPSECURITY_ATTRIBUTES attr, BOOL manual_reset, BOOL initial_state, LPCWSTR name) {
    (void)name; return CreateEventA(attr, manual_reset, initial_state, NULL);
}
HANDLE OpenEventA(DWORD desired_access, BOOL inherit, LPCSTR name);
BOOL SetEvent(HANDLE hEvent);
BOOL ResetEvent(HANDLE hEvent);
HANDLE CreateSemaphoreA(LPSECURITY_ATTRIBUTES attr, LONG init_count, LONG max_count, LPCSTR name);
static inline HANDLE CreateSemaphoreW(LPSECURITY_ATTRIBUTES attr, LONG init_count, LONG max_count, LPCWSTR name) {
    (void)name; return CreateSemaphoreA(attr, init_count, max_count, NULL);
}
BOOL ReleaseSemaphore(HANDLE hSem, LONG release_count, LPLONG prev_count);
HANDLE CreateMutexA(LPSECURITY_ATTRIBUTES attr, BOOL initial_owner, LPCSTR name);
BOOL ReleaseMutex(HANDLE hMutex);
HANDLE CreateThread(LPSECURITY_ATTRIBUTES attr, SIZE_T stack_size, LPTHREAD_START_ROUTINE start, LPVOID param, DWORD flags, LPDWORD tid);
DWORD WaitForSingleObject(HANDLE hHandle, DWORD dwMilliseconds);
DWORD WaitForMultipleObjects(DWORD nCount, const HANDLE *lpHandles, BOOL bWaitAll, DWORD dwMilliseconds);
BOOL SetThreadPriority(HANDLE hThread, int nPriority);
DWORD GetCurrentThreadId(void);
DWORD GetCurrentProcessId(void);
HANDLE GetCurrentThread(void);
HANDLE GetCurrentProcess(void);
BOOL TerminateProcess(HANDLE hProcess, UINT uExitCode);
BOOL CloseHandle(HANDLE hObject);
BOOL SwitchToThread(void);
void ExitThread(DWORD dwExitCode);

/* ── Win32 Fibers (backed by fiber_switch_x86_64.S + mmap stack on Linux) ─ */
LPVOID ConvertThreadToFiber(LPVOID lpParameter);
LPVOID CreateFiber(SIZE_T dwStackSize, LPFIBER_START_ROUTINE lpStartAddress, LPVOID lpParameter);
void SwitchToFiber(LPVOID lpFiber);
void DeleteFiber(LPVOID lpFiber);
LPVOID GetCurrentFiber(void);
BOOL SetThreadStackGuarantee(PULONG StackSizeInBytes);
HMODULE GetModuleHandleA(LPCSTR lpModuleName);

/* ── Files, Directories, FindFirstFile, INI ───────────────────────────── */
#define INVALID_FILE_ATTRIBUTES         ((DWORD)-1)
#define INVALID_SET_FILE_POINTER        ((DWORD)-1)
#define INVALID_FILE_SIZE               ((DWORD)-1)

#define GENERIC_READ                    0x80000000u
#define GENERIC_WRITE                   0x40000000u
#define GENERIC_EXECUTE                 0x20000000u
#define GENERIC_ALL                     0x10000000u

#define FILE_SHARE_READ                 0x00000001u
#define FILE_SHARE_WRITE                0x00000002u
#define FILE_SHARE_DELETE               0x00000004u

#define CREATE_NEW                      1u
#define CREATE_ALWAYS                   2u
#define OPEN_EXISTING                   3u
#define OPEN_ALWAYS                     4u
#define TRUNCATE_EXISTING               5u

#define FILE_ATTRIBUTE_READONLY         0x00000001u
#define FILE_ATTRIBUTE_HIDDEN           0x00000002u
#define FILE_ATTRIBUTE_SYSTEM           0x00000004u
#define FILE_ATTRIBUTE_DIRECTORY        0x00000010u
#define FILE_ATTRIBUTE_ARCHIVE          0x00000020u
#define FILE_ATTRIBUTE_NORMAL           0x00000080u
#define FILE_ATTRIBUTE_TEMPORARY        0x00000100u
#define FILE_ATTRIBUTE_REPARSE_POINT    0x00000400u

#define FILE_FLAG_WRITE_THROUGH         0x80000000u
#define FILE_FLAG_OVERLAPPED            0x40000000u
#define FILE_FLAG_NO_BUFFERING          0x20000000u
#define FILE_FLAG_RANDOM_ACCESS         0x10000000u
#define FILE_FLAG_SEQUENTIAL_SCAN       0x08000000u
#define FILE_FLAG_DELETE_ON_CLOSE       0x04000000u
#define FILE_FLAG_BACKUP_SEMANTICS      0x02000000u

#define FILE_BEGIN                      0u
#define FILE_CURRENT                    1u
#define FILE_END                        2u

#define MOVEFILE_REPLACE_EXISTING       0x00000001u
#define MOVEFILE_COPY_ALLOWED           0x00000002u

#define DELETE                          0x00010000u
#define READ_CONTROL                    0x00020000u
#define SYNCHRONIZE                     0x00100000u
#define FILE_READ_DATA                  0x00000001u
#define FILE_WRITE_DATA                 0x00000002u
#define FILE_APPEND_DATA                0x00000004u
#define FILE_READ_ATTRIBUTES            0x00000080u
#define FILE_WRITE_ATTRIBUTES           0x00000100u

typedef struct _WIN32_FIND_DATAA {
    DWORD dwFileAttributes;
    FILETIME ftCreationTime;
    FILETIME ftLastAccessTime;
    FILETIME ftLastWriteTime;
    DWORD nFileSizeHigh;
    DWORD nFileSizeLow;
    DWORD dwReserved0;
    DWORD dwReserved1;
    char cFileName[MAX_PATH];
    char cAlternateFileName[14];
} WIN32_FIND_DATAA, *PWIN32_FIND_DATAA, *LPWIN32_FIND_DATAA;

typedef struct _WIN32_FIND_DATAW {
    DWORD dwFileAttributes;
    FILETIME ftCreationTime;
    FILETIME ftLastAccessTime;
    FILETIME ftLastWriteTime;
    DWORD nFileSizeHigh;
    DWORD nFileSizeLow;
    DWORD dwReserved0;
    DWORD dwReserved1;
    WCHAR cFileName[MAX_PATH];
    WCHAR cAlternateFileName[14];
} WIN32_FIND_DATAW, *PWIN32_FIND_DATAW, *LPWIN32_FIND_DATAW;

typedef enum _FILE_INFO_BY_HANDLE_CLASS {
    FileBasicInfo = 0,
    FileStandardInfo = 1,
    FileNameInfo = 2,
    FileRenameInfo = 3,
    FileDispositionInfo = 4,
    FileAllocationInfo = 5,
    FileEndOfFileInfo = 6
} FILE_INFO_BY_HANDLE_CLASS;

typedef struct _FILE_DISPOSITION_INFO {
    BOOLEAN DeleteFile;
} FILE_DISPOSITION_INFO, *PFILE_DISPOSITION_INFO;

typedef struct _FILE_NAME_INFO {
    DWORD FileNameLength;
    WCHAR FileName[1];
} FILE_NAME_INFO, *PFILE_NAME_INFO;

typedef struct _FILE_BASIC_INFO {
    LARGE_INTEGER CreationTime;
    LARGE_INTEGER LastAccessTime;
    LARGE_INTEGER LastWriteTime;
    LARGE_INTEGER ChangeTime;
    DWORD FileAttributes;
} FILE_BASIC_INFO, *PFILE_BASIC_INFO;

typedef struct _FILE_END_OF_FILE_INFO {
    LARGE_INTEGER EndOfFile;
} FILE_END_OF_FILE_INFO, *PFILE_END_OF_FILE_INFO;

#define FILE_TYPE_UNKNOWN               0x0000u
#define FILE_TYPE_DISK                  0x0001u
#define FILE_TYPE_CHAR                  0x0002u
#define FILE_TYPE_PIPE                  0x0003u
#define FILE_NAME_NORMALIZED            0x0u

DWORD GetFileType(HANDLE hFile);
DWORD GetFinalPathNameByHandleA(HANDLE hFile, LPSTR lpszFilePath, DWORD cchFilePath, DWORD dwFlags);
DWORD GetFinalPathNameByHandleW(HANDLE hFile, LPWSTR lpszFilePath, DWORD cchFilePath, DWORD dwFlags);
BOOL SetFileInformationByHandle(HANDLE hFile, FILE_INFO_BY_HANDLE_CLASS cls, LPVOID info, DWORD size);
BOOL GetFileInformationByHandleEx(HANDLE hFile, FILE_INFO_BY_HANDLE_CLASS cls, LPVOID info, DWORD size);
HANDLE FindFirstFileW(LPCWSTR lpFileName, LPWIN32_FIND_DATAW lpFindFileData);
BOOL FindNextFileW(HANDLE hFindFile, LPWIN32_FIND_DATAW lpFindFileData);
DWORD GetFileAttributesW(LPCWSTR lpFileName);
BOOL CreateDirectoryW(LPCWSTR lpPathName, LPSECURITY_ATTRIBUTES attr);
BOOL RemoveDirectoryW(LPCWSTR lpPathName);
BOOL SetFileAttributesW(LPCWSTR lpFileName, DWORD attrs);
BOOL DeleteFileW(LPCWSTR lpFileName);
BOOL MoveFileW(LPCWSTR oldp, LPCWSTR newp);
BOOL MoveFileExW(LPCWSTR oldp, LPCWSTR newp, DWORD flags);
BOOL CopyFileW(LPCWSTR srcp, LPCWSTR dstp, BOOL fail_if_exists);
DWORD GetCurrentDirectoryW(DWORD nBufferLength, LPWSTR lpBuffer);
HANDLE CreateFileW(LPCWSTR lpFileName, DWORD access, DWORD share, LPSECURITY_ATTRIBUTES attr,
                   DWORD disp, DWORD flags, HANDLE tmpl);

typedef struct _WIN32_FILE_ATTRIBUTE_DATA {
    DWORD dwFileAttributes;
    FILETIME ftCreationTime;
    FILETIME ftLastAccessTime;
    FILETIME ftLastWriteTime;
    DWORD nFileSizeHigh;
    DWORD nFileSizeLow;
} WIN32_FILE_ATTRIBUTE_DATA, *LPWIN32_FILE_ATTRIBUTE_DATA;

typedef struct _BY_HANDLE_FILE_INFORMATION {
    DWORD dwFileAttributes;
    FILETIME ftCreationTime;
    FILETIME ftLastAccessTime;
    FILETIME ftLastWriteTime;
    DWORD dwVolumeSerialNumber;
    DWORD nFileSizeHigh;
    DWORD nFileSizeLow;
    DWORD nNumberOfLinks;
    DWORD nFileIndexHigh;
    DWORD nFileIndexLow;
} BY_HANDLE_FILE_INFORMATION, *LPBY_HANDLE_FILE_INFORMATION;

typedef enum _GET_FILEEX_INFO_LEVELS {
    GetFileExInfoStandard
} GET_FILEEX_INFO_LEVELS;

HANDLE CreateFileA(LPCSTR lpFileName, DWORD dwDesiredAccess, DWORD dwShareMode,
                   LPSECURITY_ATTRIBUTES lpSecurityAttributes, DWORD dwCreationDisposition,
                   DWORD dwFlagsAndAttributes, HANDLE hTemplateFile);
BOOL ReadFile(HANDLE hFile, LPVOID lpBuffer, DWORD nNumberOfBytesToRead,
              LPDWORD lpNumberOfBytesRead, LPOVERLAPPED lpOverlapped);
BOOL WriteFile(HANDLE hFile, LPCVOID lpBuffer, DWORD nNumberOfBytesToWrite,
               LPDWORD lpNumberOfBytesWritten, LPOVERLAPPED lpOverlapped);
DWORD SetFilePointer(HANDLE hFile, LONG lDistanceToMove, PLONG lpDistanceToMoveHigh, DWORD dwMoveMethod);
BOOL SetFilePointerEx(HANDLE hFile, LARGE_INTEGER liDistanceToMove, PLARGE_INTEGER lpNewFilePointer, DWORD dwMoveMethod);
DWORD GetFileSize(HANDLE hFile, LPDWORD lpFileSizeHigh);
BOOL GetFileSizeEx(HANDLE hFile, PLARGE_INTEGER lpFileSize);
BOOL SetEndOfFile(HANDLE hFile);
BOOL FlushFileBuffers(HANDLE hFile);
BOOL GetFileInformationByHandle(HANDLE hFile, LPBY_HANDLE_FILE_INFORMATION lpFileInformation);
BOOL GetFileTime(HANDLE hFile, LPFILETIME ctime, LPFILETIME atime, LPFILETIME mtime);
BOOL SetFileTime(HANDLE hFile, const FILETIME *ctime, const FILETIME *atime, const FILETIME *mtime);
DWORD GetFileAttributesA(LPCSTR lpFileName);
BOOL GetFileAttributesExA(LPCSTR lpFileName, GET_FILEEX_INFO_LEVELS fInfoLevelId, LPVOID lpFileInformation);
BOOL GetFileAttributesExW(LPCWSTR lpFileName, GET_FILEEX_INFO_LEVELS fInfoLevelId, LPVOID lpFileInformation);
BOOL GetDiskFreeSpaceExW(LPCWSTR dir, PULARGE_INTEGER avail, PULARGE_INTEGER total, PULARGE_INTEGER freeb);
BOOL SetFileAttributesA(LPCSTR lpFileName, DWORD dwFileAttributes);
BOOL CreateDirectoryA(LPCSTR lpPathName, LPSECURITY_ATTRIBUTES lpSecurityAttributes);
BOOL RemoveDirectoryA(LPCSTR lpPathName);
BOOL DeleteFileA(LPCSTR lpFileName);
BOOL MoveFileA(LPCSTR lpExistingFileName, LPCSTR lpNewFileName);
BOOL MoveFileExA(LPCSTR lpExistingFileName, LPCSTR lpNewFileName, DWORD dwFlags);
BOOL CopyFileA(LPCSTR lpExistingFileName, LPCSTR lpNewFileName, BOOL bFailIfExists);
HANDLE FindFirstFileA(LPCSTR lpFileName, LPWIN32_FIND_DATAA lpFindFileData);
BOOL FindNextFileA(HANDLE hFindFile, LPWIN32_FIND_DATAA lpFindFileData);
BOOL FindClose(HANDLE hFindFile);
DWORD GetFullPathNameA(LPCSTR lpFileName, DWORD nBufferLength, LPSTR lpBuffer, LPSTR *lpFilePart);
static inline DWORD GetShortPathNameW(LPCWSTR lpszLongPath, LPWSTR lpszShortPath, DWORD cchBuffer) {
    if (!lpszLongPath || !lpszShortPath || !cchBuffer) return 0;
    size_t n = wcslen(lpszLongPath);
    if (n >= cchBuffer) return (DWORD)(n + 1);
    wmemcpy(lpszShortPath, lpszLongPath, n + 1);
    return (DWORD)n;
}
DWORD GetModuleFileNameA(HMODULE hModule, LPSTR lpFilename, DWORD nSize);
DWORD GetModuleFileNameW(HMODULE hModule, LPWSTR lpFilename, DWORD nSize);
DWORD GetCurrentDirectoryA(DWORD nBufferLength, LPSTR lpBuffer);
BOOL SetCurrentDirectoryA(LPCSTR lpPathName);
DWORD GetTempPathA(DWORD nBufferLength, LPSTR lpBuffer);
BOOL GetDiskFreeSpaceExA(LPCSTR lpDirectoryName, PULARGE_INTEGER lpFreeBytesAvailableToCaller,
                         PULARGE_INTEGER lpTotalNumberOfBytes, PULARGE_INTEGER lpTotalNumberOfFreeBytes);
DWORD GetEnvironmentVariableA(LPCSTR lpName, LPSTR lpBuffer, DWORD nSize);
BOOL SetEnvironmentVariableA(LPCSTR lpName, LPCSTR lpValue);

typedef struct _STARTUPINFOW { DWORD cb; } STARTUPINFOW, *LPSTARTUPINFOW;
typedef struct _PROCESS_INFORMATION { HANDLE hProcess; HANDLE hThread; DWORD dwProcessId; DWORD dwThreadId; } PROCESS_INFORMATION, *LPPROCESS_INFORMATION;

/* INI profile helpers */
DWORD GetPrivateProfileStringA(LPCSTR lpAppName, LPCSTR lpKeyName, LPCSTR lpDefault,
                               LPSTR lpReturnedString, DWORD nSize, LPCSTR lpFileName);
UINT GetPrivateProfileIntA(LPCSTR lpAppName, LPCSTR lpKeyName, INT nDefault, LPCSTR lpFileName);
BOOL WritePrivateProfileStringA(LPCSTR lpAppName, LPCSTR lpKeyName, LPCSTR lpString, LPCSTR lpFileName);

/* ── UTF-8 / UTF-16 conversion & debug output ─────────────────────────── */
#define CP_ACP  0u
#define CP_UTF8 65001u
#define WC_NO_BEST_FIT_CHARS 0x00000400u
#define MAPVK_VK_TO_VSC 0u
UINT MapVirtualKeyA(UINT uCode, UINT uMapType);
int GetKeyNameTextA(LONG lParam, LPSTR lpString, int cchSize);
int MultiByteToWideChar(UINT CodePage, DWORD dwFlags, LPCSTR lpMultiByteStr, int cbMultiByte,
                        LPWSTR lpWideCharStr, int cchWideChar);
int WideCharToMultiByte(UINT CodePage, DWORD dwFlags, LPCWSTR lpWideCharStr, int cchWideChar,
                        LPSTR lpMultiByteStr, int cbMultiByte, LPCSTR lpDefaultChar, LPBOOL lpUsedDefaultChar);
void OutputDebugStringA(LPCSTR lpOutputString);
BOOL IsDebuggerPresent(void);

/* ── Minimal Window / Input / Key Code shims (backed by SDL3 on Linux) ── */
#define LOWORD(l) ((WORD)(((DWORD_PTR)(l)) & 0xffff))
#define HIWORD(l) ((WORD)((((DWORD_PTR)(l)) >> 16) & 0xffff))
#define MAKELONG(a, b) ((LONG)(((WORD)(((DWORD_PTR)(a)) & 0xffff)) | ((DWORD)((WORD)(((DWORD_PTR)(b)) & 0xffff))) << 16))
#define MAKEINTRESOURCEA(i) ((LPCSTR)(uintptr_t)(WORD)(i))
#define MB_OK 0u
#define MB_ICONERROR 0x10u
#define MB_ICONWARNING 0x30u
#define MB_ICONINFORMATION 0x40u
#define SW_SHOW 5
#define SW_SHOWNORMAL 1
#define SW_HIDE 0
#define SW_MAXIMIZE 3
#define SW_RESTORE 9
#define PM_NOREMOVE 0x0000u
#define PM_REMOVE   0x0001u
#define HTCLIENT    1
#define IDC_ARROW   ((LPCSTR)(uintptr_t)32512)
#define MAKELPARAM(l, h) ((LPARAM)(DWORD)MAKELONG(l, h))
#define GWL_STYLE (-16)
#define GWL_EXSTYLE (-20)
#define WS_OVERLAPPEDWINDOW 0x00CF0000u
#define WS_POPUP 0x80000000u
#define WS_VISIBLE 0x10000000u
#define WM_QUIT 0x0012u
#define WM_CLOSE 0x0010u
#define WM_DESTROY 0x0002u
#define WM_SIZE 0x0005u
#define WM_SETCURSOR 0x0020u
#define WM_COPYDATA 0x004Au
#define WM_KEYDOWN 0x0100u
#define WM_KEYUP 0x0101u
#define WM_SYSKEYDOWN 0x0104u
#define WM_SYSKEYUP 0x0105u
#define WM_CHAR 0x0102u
#define WM_MOUSEMOVE 0x0200u
#define WM_LBUTTONDOWN 0x0201u
#define WM_LBUTTONUP 0x0202u
#define WM_LBUTTONDBLCLK 0x0203u
#define WM_RBUTTONDOWN 0x0204u
#define WM_RBUTTONUP 0x0205u
#define WM_RBUTTONDBLCLK 0x0206u
#define WM_MBUTTONDOWN 0x0207u
#define WM_MBUTTONUP 0x0208u
#define WM_MBUTTONDBLCLK 0x0209u
#define WM_MOUSEWHEEL 0x020Au
#define WM_MOUSEHWHEEL 0x020Eu
#define WM_DROPFILES 0x0233u
#define WM_SETFOCUS 0x0007u
#define WM_KILLFOCUS 0x0008u
#define WM_ACTIVATEAPP 0x001Cu
#define WM_APP 0x8000u

typedef struct tagCOPYDATASTRUCT {
    ULONG_PTR dwData;
    DWORD cbData;
    PVOID lpData;
} COPYDATASTRUCT, *PCOPYDATASTRUCT;

#define VK_LBUTTON  0x01
#define VK_RBUTTON  0x02
#define VK_MBUTTON  0x04
#define VK_BACK     0x08
#define VK_TAB      0x09
#define VK_RETURN   0x0D
#define VK_SHIFT    0x10
#define VK_CONTROL  0x11
#define VK_MENU     0x12
#define VK_PAUSE    0x13
#define VK_CAPITAL  0x14
#define VK_ESCAPE   0x1B
#define VK_SPACE    0x20
#define VK_PRIOR    0x21
#define VK_NEXT     0x22
#define VK_END      0x23
#define VK_HOME     0x24
#define VK_LEFT     0x25
#define VK_UP       0x26
#define VK_RIGHT    0x27
#define VK_DOWN     0x28
#define VK_SNAPSHOT 0x2C
#define VK_INSERT   0x2D
#define VK_DELETE   0x2E
#define VK_LWIN     0x5B
#define VK_RWIN     0x5C
#define VK_NUMPAD0  0x60
#define VK_NUMPAD1  0x61
#define VK_NUMPAD2  0x62
#define VK_NUMPAD3  0x63
#define VK_NUMPAD4  0x64
#define VK_NUMPAD5  0x65
#define VK_NUMPAD6  0x66
#define VK_NUMPAD7  0x67
#define VK_NUMPAD8  0x68
#define VK_NUMPAD9  0x69
#define VK_MULTIPLY 0x6A
#define VK_ADD      0x6B
#define VK_SUBTRACT 0x6D
#define VK_DECIMAL  0x6E
#define VK_DIVIDE   0x6F
#define VK_F1       0x70
#define VK_F2       0x71
#define VK_F3       0x72
#define VK_F4       0x73
#define VK_F5       0x74
#define VK_F6       0x75
#define VK_F7       0x76
#define VK_F8       0x77
#define VK_F9       0x78
#define VK_F10      0x79
#define VK_F11      0x7A
#define VK_F12      0x7B
#define VK_LSHIFT   0xA0
#define VK_RSHIFT   0xA1
#define VK_LCONTROL 0xA2
#define VK_RCONTROL 0xA3
#define VK_LMENU    0xA4
#define VK_RMENU    0xA5
#define VK_OEM_1      0xBA
#define VK_OEM_PLUS   0xBB
#define VK_OEM_COMMA  0xBC
#define VK_OEM_MINUS  0xBD
#define VK_OEM_PERIOD 0xBE
#define VK_OEM_2      0xBF
#define VK_OEM_3      0xC0
#define VK_OEM_4      0xDB
#define VK_OEM_5      0xDC
#define VK_OEM_6      0xDD
#define VK_OEM_7      0xDE

typedef struct tagMSG {
    HWND hwnd;
    UINT message;
    WPARAM wParam;
    LPARAM lParam;
    DWORD time;
    POINT pt;
} MSG, *LPMSG;

SHORT GetAsyncKeyState(int vKey);
SHORT GetKeyState(int nVirtKey);
BOOL GetClientRect(HWND hWnd, LPRECT lpRect);
BOOL GetWindowRect(HWND hWnd, LPRECT lpRect);
HWND GetForegroundWindow(void);
HWND GetActiveWindow(void);
BOOL IsWindow(HWND hWnd);
BOOL IsIconic(HWND hWnd);
BOOL SetWindowTextA(HWND hWnd, LPCSTR lpString);
int MessageBoxA(HWND hWnd, LPCSTR lpText, LPCSTR lpCaption, UINT uType);
int MessageBoxW(HWND hWnd, LPCWSTR lpText, LPCWSTR lpCaption, UINT uType);
BOOL ShowWindow(HWND hWnd, int nCmdShow);
BOOL PostMessageA(HWND hWnd, UINT Msg, WPARAM wParam, LPARAM lParam);
BOOL PeekMessageA(LPMSG lpMsg, HWND hWnd, UINT wMsgFilterMin, UINT wMsgFilterMax, UINT wRemoveMsg);
BOOL PeekMessageW(LPMSG lpMsg, HWND hWnd, UINT wMsgFilterMin, UINT wMsgFilterMax, UINT wRemoveMsg);
BOOL TranslateMessage(const MSG *lpMsg);
LRESULT DispatchMessageA(const MSG *lpMsg);
LRESULT DispatchMessageW(const MSG *lpMsg);
HWND WindowFromPoint(POINT pt);
HCURSOR LoadCursorA(HINSTANCE hInst, LPCSTR name);
#define LoadCursor LoadCursorA
HCURSOR SetCursor(HCURSOR hCursor);
int ShowCursor(BOOL bShow);
BOOL GetCursorPos(LPPOINT lpPoint);
BOOL ScreenToClient(HWND hWnd, LPPOINT lpPoint);
BOOL OpenClipboard(HWND hWnd);
BOOL CloseClipboard(void);
BOOL EmptyClipboard(void);
HANDLE GetClipboardData(UINT uFormat);
HANDLE SetClipboardData(UINT uFormat, HANDLE hMem);
#define CF_TEXT 1u
#define CF_UNICODETEXT 13u

#define COINIT_APARTMENTTHREADED 0x2u
#define COINIT_DISABLE_OLE1DDE   0x4u
static inline HRESULT CoInitializeEx(LPVOID pvReserved, DWORD dwCoInit) { (void)pvReserved; (void)dwCoInit; return 0; }
static inline void CoUninitialize(void) {}
static inline BOOL PtInRect(const RECT *lprc, POINT pt) {
    return (lprc && pt.x >= lprc->left && pt.x < lprc->right && pt.y >= lprc->top && pt.y < lprc->bottom) ? TRUE : FALSE;
}

/* ── Path normalization helper (Xbox/Win32 '\' -> Linux '/') ──────────── */
void doa3_linux_normalize_path(const char *in, char *out, size_t out_size);

/* ── Additional Win32 helpers needed by kernel / d3d / online ─────────── */
typedef void (*PAPCFUNC)(ULONG_PTR Parameter);
typedef struct _TIME_ZONE_INFORMATION {
    LONG Bias;
    WCHAR StandardName[32];
    SYSTEMTIME StandardDate;
    LONG StandardBias;
    WCHAR DaylightName[32];
    SYSTEMTIME DaylightDate;
    LONG DaylightBias;
} TIME_ZONE_INFORMATION, *PTIME_ZONE_INFORMATION, *LPTIME_ZONE_INFORMATION;

SIZE_T HeapSize(HANDLE hHeap, DWORD dwFlags, LPCVOID lpMem);
int GetThreadPriority(HANDLE hThread);
DWORD QueueUserAPC(PAPCFUNC pfnAPC, HANDLE hThread, ULONG_PTR dwData);
void RtlUnwind(PVOID TargetFrame, PVOID TargetIp, PEXCEPTION_RECORD ExceptionRecord, PVOID ReturnValue);
void RaiseException(DWORD dwExceptionCode, DWORD dwExceptionFlags, DWORD nNumberOfArguments, const ULONG_PTR *lpArguments);
#ifndef ERROR_ENVVAR_NOT_FOUND
#define ERROR_ENVVAR_NOT_FOUND 203u
#endif
DWORD GetEnvironmentVariableW(LPCWSTR lpName, LPWSTR lpBuffer, DWORD nSize);
DWORD GetWindowThreadProcessId(HWND hWnd, LPDWORD lpdwProcessId);
BOOL SystemTimeToTzSpecificLocalTime(const TIME_ZONE_INFORMATION *lpTimeZoneInformation,
                                     const SYSTEMTIME *lpUniversalTime,
                                     LPSYSTEMTIME lpLocalTime);

#ifdef __cplusplus
}
/* C++ MSVC array-deducing overloads for strcpy_s / wcscpy_s / _snprintf_s */
template <size_t N>
static inline int strcpy_s(char (&dst)[N], const char *src) {
    return strcpy_s(dst, N, src);
}
template <size_t N>
static inline int wcscpy_s(wchar_t (&dst)[N], const wchar_t *src) {
    return wcscpy_s(dst, N, src);
}
#endif

#endif /* DOA3_LINUX_WINDOWS_H */
