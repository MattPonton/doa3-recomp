#ifndef DOA3_LINUX_MMSYSTEM_H
#define DOA3_LINUX_MMSYSTEM_H
#include <windows.h>
#define TIMERR_NOERROR 0u
typedef UINT MMRESULT;
static inline MMRESULT timeBeginPeriod(UINT uPeriod) { (void)uPeriod; return TIMERR_NOERROR; }
static inline MMRESULT timeEndPeriod(UINT uPeriod)   { (void)uPeriod; return TIMERR_NOERROR; }
static inline DWORD timeGetTime(void) { return GetTickCount(); }
#endif
