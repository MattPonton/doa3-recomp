#ifndef DOA3_LINUX_SHELLAPI_H
#define DOA3_LINUX_SHELLAPI_H
#include <windows.h>
#ifdef __cplusplus
extern "C" {
#endif
HINSTANCE ShellExecuteA(HWND hwnd, LPCSTR op, LPCSTR file, LPCSTR params, LPCSTR dir, INT show);
/* Splits a command line at spaces outside double quotes. One block: free it
 * with LocalFree. */
LPWSTR *CommandLineToArgvW(LPCWSTR lpCmdLine, int *pNumArgs);
static inline void DragAcceptFiles(HWND hwnd, BOOL accept) { (void)hwnd; (void)accept; }
static inline UINT DragQueryFileW(HDROP hDrop, UINT iFile, LPWSTR lpszFile, UINT cch) {
    (void)hDrop; (void)iFile; (void)lpszFile; (void)cch; return 0;
}
static inline void DragFinish(HDROP hDrop) { (void)hDrop; }
#ifdef __cplusplus
}
#endif
#endif
