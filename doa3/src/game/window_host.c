/*
 * window_host.c - one game window across restarts (rollback.449). See
 * window_host.h.
 */
#include "window_host.h"
#include "doa3_title.h"   /* rollback.482: DOA3_GAME_TITLE */
#include "video_settings.h"
#include <stdio.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>
#include <wchar.h>

#define COPYDATA_RESTART 0xD03A0001u

static HWND s_parent;          /* child: the host's window */
static int  s_parent_checked;

static void find_parent(void)
{
    const wchar_t *c, *p;
    if (s_parent_checked) return;
    s_parent_checked = 1;
    c = GetCommandLineW();
    p = wcsstr(c, L"--child-of=");
    if (p) {
        unsigned long long v = wcstoull(p + 11, NULL, 16);
        HWND h = (HWND)(uintptr_t)v;
        if (h && IsWindow(h)) s_parent = h;
    }
}

HWND doa3_host_window(void) { find_parent(); return s_parent; }

HWND doa3_window_root(HWND h)
{
    HWND r = h ? GetAncestor(h, GA_ROOT) : NULL;
    return r ? r : h;
}

int doa3_window_foreground(HWND h)
{
    return h && GetForegroundWindow() == doa3_window_root(h);
}

int doa3_spawn_game(wchar_t *cmdline)
{
    find_parent();
    if (s_parent) {
        /* the command line, then this process's environment (the restarts
         * set some of it for the next game) */
        wchar_t *env = GetEnvironmentStringsW(), *e;
        size_t cl = wcslen(cmdline), el = 0;
        COPYDATASTRUCT cd;
        unsigned char *buf;
        DWORD_PTR res = 0;
        if (env) for (e = env; *e; e += wcslen(e) + 1) {}
        if (env) el = (size_t)(e - env) + 1;
        buf = (unsigned char *)malloc(4 + (cl + 1) * 2 + el * 2);
        if (!buf) { if (env) FreeEnvironmentStringsW(env); return 0; }
        *(uint32_t *)buf = (uint32_t)cl;
        memcpy(buf + 4, cmdline, (cl + 1) * 2);
        if (el) memcpy(buf + 4 + (cl + 1) * 2, env, el * 2);
        if (env) FreeEnvironmentStringsW(env);
        cd.dwData = COPYDATA_RESTART;
        cd.cbData = (DWORD)(4 + (cl + 1) * 2 + el * 2);
        cd.lpData = buf;
        if (SendMessageTimeoutW(s_parent, WM_COPYDATA, 0, (LPARAM)&cd, SMTO_ABORTIFHUNG, 5000, &res) && res) {
            free(buf);
            fprintf(stderr, "[WINDOW] the next game starts in the same window\n");
            fflush(stderr);
            return 1;
        }
        free(buf);
        fprintf(stderr, "[WINDOW] the window's host did not answer; starting a new window\n");
        fflush(stderr);
    }
    {
        wchar_t exe[MAX_PATH];
        STARTUPINFOW si; PROCESS_INFORMATION pi;
        memset(&si, 0, sizeof si); si.cb = sizeof si;
        memset(&pi, 0, sizeof pi);
        if (!GetModuleFileNameW(NULL, exe, MAX_PATH)) return 0;
        AllowSetForegroundWindow(ASFW_ANY);
        if (!CreateProcessW(exe, cmdline, NULL, NULL, FALSE, 0, NULL, NULL, &si, &pi)) return 0;
        AllowSetForegroundWindow(pi.dwProcessId);
        CloseHandle(pi.hThread);
        CloseHandle(pi.hProcess);
        return 1;
    }
}

/* ── the host ─────────────────────────────────────────────────────────── */
static HWND s_host, s_child;
static HANDLE s_proc;
static wchar_t *s_next_cmd, *s_next_env;
static HICON s_icon_big, s_icon_small;

/* the command line without any --child-of=..., then ours */
static wchar_t *child_cmdline(const wchar_t *cmd)
{
    size_t n = wcslen(cmd) + 64;
    wchar_t *out = (wchar_t *)malloc(n * sizeof(wchar_t)), *p;
    if (!out) return NULL;
    wcscpy_s(out, n, cmd);
    while ((p = wcsstr(out, L" --child-of=")) != NULL) {
        wchar_t *q = p + 1;
        while (*q && *q != L' ') q++;
        memmove(p, q, (wcslen(q) + 1) * sizeof(wchar_t));
    }
    {   size_t l = wcslen(out);
        _snwprintf_s(out + l, n - l, _TRUNCATE, L" --child-of=%llx", (unsigned long long)(uintptr_t)s_host); }
    return out;
}

static int start_child(const wchar_t *cmd, const wchar_t *env)
{
    wchar_t exe[MAX_PATH], *cl = child_cmdline(cmd);
    STARTUPINFOW si; PROCESS_INFORMATION pi;
    int ok;
    if (!cl || !GetModuleFileNameW(NULL, exe, MAX_PATH)) { free(cl); return 0; }
    memset(&si, 0, sizeof si); si.cb = sizeof si;
    memset(&pi, 0, sizeof pi);
    ok = CreateProcessW(exe, cl, NULL, NULL, FALSE, env ? CREATE_UNICODE_ENVIRONMENT : 0, (LPVOID)env, NULL, &si, &pi) != 0;
    free(cl);
    if (!ok) return 0;
    CloseHandle(pi.hThread);
    if (s_proc) CloseHandle(s_proc);
    s_proc = pi.hProcess;
    s_child = NULL;   /* the new game says which window is its own */
    return 1;
}

static void fit_child(void)
{
    RECT rc;
    if (s_child && IsWindow(s_child) && GetClientRect(s_host, &rc))
        SetWindowPos(s_child, NULL, 0, 0, rc.right, rc.bottom, SWP_NOZORDER | SWP_NOACTIVATE | SWP_ASYNCWINDOWPOS);
}

static LRESULT CALLBACK host_proc(HWND h, UINT m, WPARAM w, LPARAM l)
{
    switch (m) {
    case WM_COPYDATA: {
        const COPYDATASTRUCT *cd = (const COPYDATASTRUCT *)l;
        if (cd && cd->dwData == COPYDATA_RESTART && cd->cbData >= 6) {
            uint32_t cl = *(const uint32_t *)cd->lpData;
            const wchar_t *cmd = (const wchar_t *)((const unsigned char *)cd->lpData + 4);
            size_t envb = cd->cbData - 4 - ((size_t)cl + 1) * 2;
            if ((size_t)cl * 2 + 6 > cd->cbData) return FALSE;
            free(s_next_cmd); free(s_next_env);
            s_next_cmd = (wchar_t *)malloc(((size_t)cl + 1) * 2);
            s_next_env = envb >= 4 ? (wchar_t *)malloc(envb) : NULL;
            if (!s_next_cmd) return FALSE;
            memcpy(s_next_cmd, cmd, ((size_t)cl + 1) * 2);
            if (s_next_env) memcpy(s_next_env, cmd + cl + 1, envb);
            return TRUE;
        }
        return FALSE;
    }
    case DOA3_HOST_MSG_CHILD:
        s_child = (HWND)w;
        fit_child();
        if (GetForegroundWindow() == h) SetFocus(s_child);
        PostMessageW(s_child, WM_ACTIVATEAPP, GetForegroundWindow() == h, 0);
        return 0;
    case DOA3_HOST_MSG_WINMODE:
        video_host_apply((int)(w & 0xFF), (int)((w >> 8) & 0xFF), (int)l, h);
        return 0;
    case WM_SETICON:   /* the game's title icon: keep our own copy (the game's goes with its process) */
        if (l) {
            HICON c = CopyIcon((HICON)l);
            if (c) {
                HICON *slot = w == ICON_BIG ? &s_icon_big : &s_icon_small, old = *slot;
                *slot = c;
                DefWindowProcW(h, m, w, (LPARAM)c);
                if (old) DestroyIcon(old);
                return 0;
            }
        }
        break;
    case WM_SIZE:
        fit_child();
        return 0;
    case WM_ACTIVATE:
        if (LOWORD(w) != WA_INACTIVE && s_child) SetFocus(s_child);
        break;
    case WM_SETFOCUS:
        if (s_child) SetFocus(s_child);
        return 0;
    case WM_ACTIVATEAPP:
    case WM_DEVICECHANGE:   /* only top-level windows get these: the game's input needs them */
        if (s_child) PostMessageW(s_child, m, w, l);
        break;
    case WM_CLOSE:
        if (s_child && IsWindow(s_child)) {   /* the game closes itself (its exit path) */
            PostMessageW(s_child, WM_CLOSE, 0, 0);
            SetTimer(h, 1, 10000, NULL);
            return 0;
        }
        DestroyWindow(h);
        return 0;
    case WM_TIMER:   /* the game did not close: end it */
        if (w == 1) { KillTimer(h, 1); if (s_proc) TerminateProcess(s_proc, 1); }
        return 0;
    case WM_ERASEBKGND: {
        RECT rc;
        GetClientRect(h, &rc);
        FillRect((HDC)w, &rc, (HBRUSH)GetStockObject(BLACK_BRUSH));
        return 1;
    }
    case WM_DESTROY:
        PostQuitMessage(0);
        return 0;
    }
    return DefWindowProcW(h, m, w, l);
}

int doa3_host_main(int *out_code)
{
    const wchar_t *v = _wgetenv(L"DOA3_SINGLE_WINDOW");
    WNDCLASSEXW wc;
    RECT r = { 0, 0, 640, 480 };
    DWORD code = 0;
    *out_code = 0;
    find_parent();
    if (s_parent || (v && v[0] == L'0')) return 0;   /* the game itself */

    memset(&wc, 0, sizeof wc);
    wc.cbSize = sizeof wc;
    wc.lpfnWndProc = host_proc;
    wc.hInstance = GetModuleHandleW(NULL);
    wc.lpszClassName = L"DOA3Host";
    wc.hCursor = LoadCursorW(NULL, (LPCWSTR)IDC_ARROW);
    wc.hIcon = (HICON)LoadImageW(wc.hInstance, MAKEINTRESOURCEW(1), IMAGE_ICON,
                                 GetSystemMetrics(SM_CXICON), GetSystemMetrics(SM_CYICON), 0);
    wc.hIconSm = (HICON)LoadImageW(wc.hInstance, MAKEINTRESOURCEW(1), IMAGE_ICON,
                                   GetSystemMetrics(SM_CXSMICON), GetSystemMetrics(SM_CYSMICON), 0);
    wc.hbrBackground = (HBRUSH)GetStockObject(BLACK_BRUSH);
    RegisterClassExW(&wc);
    AdjustWindowRect(&r, WS_OVERLAPPEDWINDOW, FALSE);
    s_host = CreateWindowExW(0, L"DOA3Host", DOA3_GAME_TITLE_W, WS_OVERLAPPEDWINDOW | WS_CLIPCHILDREN,
                             CW_USEDEFAULT, CW_USEDEFAULT, r.right - r.left, r.bottom - r.top,
                             NULL, NULL, wc.hInstance, NULL);
    if (!s_host) return 0;   /* run the game in this process instead */
    video_settings_load();
    video_apply_window_mode(s_host, video_get_window_mode());
    ShowWindow(s_host, SW_SHOW);
    UpdateWindow(s_host);
    SetForegroundWindow(s_host);
    if (!start_child(GetCommandLineW(), NULL)) { DestroyWindow(s_host); return 0; }

    for (;;) {
        DWORD wr = MsgWaitForMultipleObjects(1, &s_proc, FALSE, INFINITE, QS_ALLINPUT);
        if (wr == WAIT_OBJECT_0) {   /* the game ended */
            GetExitCodeProcess(s_proc, &code);
            if (s_next_cmd) {   /* a restart it asked for */
                wchar_t *cmd = s_next_cmd, *env = s_next_env;
                s_next_cmd = s_next_env = NULL;
                InvalidateRect(s_host, NULL, TRUE);
                if (start_child(cmd, env)) { free(cmd); free(env); continue; }
                free(cmd); free(env);
            }
            break;
        }
        {
            MSG msg;
            while (PeekMessageW(&msg, NULL, 0, 0, PM_REMOVE)) {
                if (msg.message == WM_QUIT) {   /* the window closed with the game gone or killed */
                    if (s_proc) { WaitForSingleObject(s_proc, 2000); GetExitCodeProcess(s_proc, &code); }
                    *out_code = (int)code;
                    return 1;
                }
                TranslateMessage(&msg);
                DispatchMessageW(&msg);
            }
        }
    }
    /* rollback.459: hidden first, then destroyed, then the process ends at
     * once (main calls ExitProcess): Matt's Discord stream stayed "live"
     * after quitting with the window host. */
    if (IsWindow(s_host)) { ShowWindow(s_host, SW_HIDE); DestroyWindow(s_host); }
    *out_code = (int)code;
    return 1;
}
