#ifndef DOA3_LINUX_COMMDLG_H
#define DOA3_LINUX_COMMDLG_H
#include <windows.h>

#define OFN_READONLY            0x00000001u
#define OFN_OVERWRITEPROMPT     0x00000002u
#define OFN_HIDEREADONLY        0x00000004u
#define OFN_NOCHANGEDIR         0x00000008u
#define OFN_PATHMUSTEXIST       0x00000800u
#define OFN_FILEMUSTEXIST       0x00001000u

typedef struct tagOFNW {
    DWORD        lStructSize;
    HWND         hwndOwner;
    HINSTANCE    hInstance;
    LPCWSTR      lpstrFilter;
    LPWSTR       lpstrCustomFilter;
    DWORD        nMaxCustFilter;
    DWORD        nFilterIndex;
    LPWSTR       lpstrFile;
    DWORD        nMaxFile;
    LPWSTR       lpstrFileTitle;
    DWORD        nMaxFileTitle;
    LPCWSTR      lpstrInitialDir;
    LPCWSTR      lpstrTitle;
    DWORD        Flags;
    WORD         nFileOffset;
    WORD         nFileExtension;
    LPCWSTR      lpstrDefExt;
    LPARAM       lCustData;
    PVOID        lpfnHook;
    LPCWSTR      lpTemplateName;
} OPENFILENAMEW, *LPOPENFILENAMEW;

#ifdef __cplusplus
extern "C" {
#endif
BOOL GetOpenFileNameW(LPOPENFILENAMEW lpofn);
#ifdef __cplusplus
}
#endif
#endif
