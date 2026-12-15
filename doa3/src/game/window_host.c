/*
 * window_host.c - one game window across restarts (rollback.449). See
 * window_host.h.
 */
#define COBJMACROS
#include "window_host.h"
#include "doa3_title.h"   /* rollback.482: DOA3_GAME_TITLE */
#include "video_settings.h"
#include "../d3d/d3d8_presentation.h"
#include <d3d11_1.h>
#include <dxgi1_2.h>
#include <shellapi.h>
#include <stdio.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>
#include <wchar.h>

#ifdef _WIN32

#define COPYDATA_RESTART 0xD03A0001u
#define COPYDATA_SURFACE 0xD03A0002u

typedef struct {
    uint64_t handle;
    uint32_t width;
    uint32_t height;
} HostSurfaceMsg;

static HWND   s_parent;          /* child: the host's window */
static int    s_parent_checked;
static int    s_has_host_gpu;
static LUID   s_host_gpu_luid;
static HANDLE s_child_req;
static HANDLE s_child_done;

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
    p = wcsstr(c, L"--host-gpu=");
    if (p && s_parent) {
        wchar_t *end = NULL;
        unsigned long hi = wcstoul(p + 11, &end, 16);
        if (end && *end == L':') {
            unsigned long lo = wcstoul(end + 1, NULL, 16);
            s_host_gpu_luid.HighPart = (LONG)hi;
            s_host_gpu_luid.LowPart = (DWORD)lo;
            s_has_host_gpu = 1;
        }
    }
}

HWND doa3_host_window(void) { find_parent(); return s_parent; }

int doa3_host_presents(void)
{
    find_parent();
    return s_parent != NULL && s_has_host_gpu;
}

int doa3_host_adapter_luid(LUID *out_luid)
{
    find_parent();
    if (!s_parent || !s_has_host_gpu) return 0;
    if (out_luid) *out_luid = s_host_gpu_luid;
    return 1;
}

static int ensure_child_events(void)
{
    DWORD host_pid = 0;
    wchar_t name[96];
    if (s_child_req && s_child_done) return 1;
    if (!doa3_host_presents()) return 0;
    GetWindowThreadProcessId(s_parent, &host_pid);
    if (!host_pid) return 0;
    if (!s_child_req) {
        _snwprintf_s(name, 96, _TRUNCATE, L"Local\\DOA3HostPresReq_%lu", (unsigned long)host_pid);
        s_child_req = OpenEventW(EVENT_MODIFY_STATE | SYNCHRONIZE, FALSE, name);
    }
    if (!s_child_done) {
        _snwprintf_s(name, 96, _TRUNCATE, L"Local\\DOA3HostPresDone_%lu", (unsigned long)host_pid);
        s_child_done = OpenEventW(EVENT_MODIFY_STATE | SYNCHRONIZE, FALSE, name);
    }
    return s_child_req != NULL && s_child_done != NULL;
}

int doa3_host_register_surface(HANDLE shared_nt_handle, UINT width, UINT height)
{
    DWORD host_pid = 0;
    HANDLE host_proc, dup = NULL;
    HostSurfaceMsg msg;
    COPYDATASTRUCT cd;
    DWORD_PTR res = 0;
    BOOL sent;
    if (!doa3_host_presents() || !shared_nt_handle || !width || !height) return 0;
    if (!ensure_child_events()) return 0;
    GetWindowThreadProcessId(s_parent, &host_pid);
    if (!host_pid) return 0;
    host_proc = OpenProcess(PROCESS_DUP_HANDLE, FALSE, host_pid);
    if (!host_proc) return 0;
    if (!DuplicateHandle(GetCurrentProcess(), shared_nt_handle, host_proc, &dup,
                         0, FALSE, DUPLICATE_SAME_ACCESS)) {
        CloseHandle(host_proc);
        return 0;
    }
    msg.handle = (uint64_t)(uintptr_t)dup;
    msg.width = (uint32_t)width;
    msg.height = (uint32_t)height;
    cd.dwData = COPYDATA_SURFACE;
    cd.cbData = (DWORD)sizeof(msg);
    cd.lpData = &msg;
    sent = SendMessageTimeoutW(s_parent, WM_COPYDATA, 0, (LPARAM)&cd,
                               SMTO_ABORTIFHUNG, 5000, &res) != 0;
    if (!sent) {
        /* Host did not receive ownership of dup; close it remotely. */
        DuplicateHandle(host_proc, dup, NULL, NULL, 0, FALSE, DUPLICATE_CLOSE_SOURCE);
    }
    CloseHandle(host_proc);
    return sent && res != 0;
}

void doa3_host_unregister_surface(void)
{
    HostSurfaceMsg msg;
    COPYDATASTRUCT cd;
    DWORD_PTR res = 0;
    if (!doa3_host_presents()) return;
    memset(&msg, 0, sizeof(msg));
    cd.dwData = COPYDATA_SURFACE;
    cd.cbData = (DWORD)sizeof(msg);
    cd.lpData = &msg;
    SendMessageTimeoutW(s_parent, WM_COPYDATA, 0, (LPARAM)&cd,
                        SMTO_ABORTIFHUNG, 2000, &res);
}

int doa3_host_present_frame(void)
{
    if (!ensure_child_events()) return 0;
    ResetEvent(s_child_done);
    SetEvent(s_child_req);
    return WaitForSingleObject(s_child_done, 500) == WAIT_OBJECT_0;
}

void doa3_host_set_cursor(int visible)
{
    if (doa3_host_presents())
        PostMessageW(s_parent, DOA3_HOST_MSG_CURSOR, visible ? 1 : 0, 0);
}

void doa3_host_accept_files(int enable)
{
    if (doa3_host_presents())
        PostMessageW(s_parent, DOA3_HOST_MSG_DROPFILES, enable ? 1 : 0, 0);
}

void doa3_host_dialog_begin(void)
{
    DWORD_PTR res;
    if (doa3_host_window())
        SendMessageTimeoutW(s_parent, DOA3_HOST_MSG_ALLOWFG, 0, 0, SMTO_ABORTIFHUNG, 1000, &res);
}

void doa3_host_dialog_end(void)
{
    if (doa3_host_window() && GetForegroundWindow() != s_parent) SetForegroundWindow(s_parent);
}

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

/* Host-side D3D11 swap chain presenter (allows OBS Game Capture to hook the
 * top-level host window and stay live across child restarts). */
static int                 s_host_d3d;
static ID3D11Device       *s_dev;
static ID3D11Device1      *s_dev1;
static ID3D11DeviceContext *s_ctx;
static IDXGISwapChain     *s_swap;
static UINT                s_swap_flags;
static UINT                s_swap_w, s_swap_h;
static LUID                s_luid;

static CRITICAL_SECTION    s_pres_cs;
static int                 s_pres_cs_init;
static ID3D11Texture2D    *s_shared_tex;
static IDXGIKeyedMutex    *s_shared_km;
static UINT                s_shared_w, s_shared_h;
static int                 s_clear_requested;
static HANDLE              s_pres_req;
static HANDLE              s_pres_done;
static HANDLE              s_pres_stop;
static HANDLE              s_pres_thread;

static int                 s_cursor_visible = 1;
static unsigned            s_mouse_buttons;

static void host_present_swap(IDXGISwapChain *swap, UINT swap_flags)
{
    UINT flags = 0;
    if (swap_flags & DXGI_SWAP_CHAIN_FLAG_ALLOW_TEARING) {
        BOOL fullscreen = FALSE;
        if (SUCCEEDED(IDXGISwapChain_GetFullscreenState(swap, &fullscreen, NULL)) && !fullscreen)
            flags = DXGI_PRESENT_ALLOW_TEARING;
    }
    IDXGISwapChain_Present(swap, 0, flags);
}

static void host_clear_backbuffer(void)
{
    RECT rc;
    UINT w = 0, h = 0;
    ID3D11Texture2D *bb = NULL;
    ID3D11RenderTargetView *rtv = NULL;
    const FLOAT black[4] = { 0.0f, 0.0f, 0.0f, 1.0f };
    if (!s_swap || !s_dev || !s_ctx) return;
    if (s_host && GetClientRect(s_host, &rc)) {
        w = (UINT)(rc.right - rc.left);
        h = (UINT)(rc.bottom - rc.top);
    }
    if (w && h && (w != s_swap_w || h != s_swap_h)) {
        if (SUCCEEDED(IDXGISwapChain_ResizeBuffers(s_swap, 0, w, h, DXGI_FORMAT_UNKNOWN, s_swap_flags))) {
            s_swap_w = w;
            s_swap_h = h;
        }
    }
    if (SUCCEEDED(IDXGISwapChain_GetBuffer(s_swap, 0, &IID_ID3D11Texture2D, (void **)&bb)) && bb) {
        if (SUCCEEDED(ID3D11Device_CreateRenderTargetView(s_dev, (ID3D11Resource *)bb, NULL, &rtv)) && rtv) {
            ID3D11DeviceContext_ClearRenderTargetView(s_ctx, rtv, black);
            ID3D11RenderTargetView_Release(rtv);
        }
        ID3D11Texture2D_Release(bb);
    }
    host_present_swap(s_swap, s_swap_flags);
}

static DWORD WINAPI host_present_thread(void *arg)
{
    HANDLE handles[2];
    (void)arg;
    handles[0] = s_pres_stop;
    handles[1] = s_pres_req;
    for (;;) {
        DWORD wr = WaitForMultipleObjects(2, handles, FALSE, INFINITE);
        if (wr == WAIT_OBJECT_0) break;
        if (wr != WAIT_OBJECT_0 + 1) continue;

        EnterCriticalSection(&s_pres_cs);
        if (s_clear_requested) {
            s_clear_requested = 0;
            host_clear_backbuffer();
        } else if (s_shared_tex && s_shared_km && s_swap && s_ctx) {
            if (s_shared_w && s_shared_h && (s_swap_w != s_shared_w || s_swap_h != s_shared_h)) {
                if (SUCCEEDED(IDXGISwapChain_ResizeBuffers(s_swap, 0, s_shared_w, s_shared_h,
                                                           DXGI_FORMAT_UNKNOWN, s_swap_flags))) {
                    s_swap_w = s_shared_w;
                    s_swap_h = s_shared_h;
                }
            }
            if (SUCCEEDED(IDXGIKeyedMutex_AcquireSync(s_shared_km, 1, 200))) {
                ID3D11Texture2D *bb = NULL;
                if (SUCCEEDED(IDXGISwapChain_GetBuffer(s_swap, 0, &IID_ID3D11Texture2D, (void **)&bb)) && bb) {
                    D3D11_TEXTURE2D_DESC bbd;
                    ID3D11Texture2D_GetDesc(bb, &bbd);
                    if (bbd.Width == s_shared_w && bbd.Height == s_shared_h) {
                        ID3D11DeviceContext_CopyResource(s_ctx, (ID3D11Resource *)bb,
                                                         (ID3D11Resource *)s_shared_tex);
                    } else if (bbd.Width && bbd.Height && s_shared_w && s_shared_h) {
                        D3D11_BOX box;
                        box.left = 0; box.top = 0; box.front = 0;
                        box.right = bbd.Width < s_shared_w ? bbd.Width : s_shared_w;
                        box.bottom = bbd.Height < s_shared_h ? bbd.Height : s_shared_h;
                        box.back = 1;
                        ID3D11DeviceContext_CopySubresourceRegion(s_ctx, (ID3D11Resource *)bb, 0, 0, 0, 0,
                                                                  (ID3D11Resource *)s_shared_tex, 0, &box);
                    }
                    ID3D11Texture2D_Release(bb);
                }
                IDXGIKeyedMutex_ReleaseSync(s_shared_km, 0);
                host_present_swap(s_swap, s_swap_flags);
            }
        }
        LeaveCriticalSection(&s_pres_cs);
        SetEvent(s_pres_done);
    }
    return 0;
}

static void host_d3d_release_surface_locked(void)
{
    if (s_shared_km)  { IDXGIKeyedMutex_Release(s_shared_km);  s_shared_km = NULL; }
    if (s_shared_tex) { ID3D11Texture2D_Release(s_shared_tex); s_shared_tex = NULL; }
    s_shared_w = 0;
    s_shared_h = 0;
}

static void host_d3d_clear_for_restart(void)
{
    if (!s_host_d3d) return;
    EnterCriticalSection(&s_pres_cs);
    host_d3d_release_surface_locked();
    s_clear_requested = 1;
    LeaveCriticalSection(&s_pres_cs);
    ResetEvent(s_pres_done);
    SetEvent(s_pres_req);
    WaitForSingleObject(s_pres_done, 500);
}

static void host_d3d_shutdown(void)
{
    if (s_pres_thread) {
        if (s_pres_stop) SetEvent(s_pres_stop);
        WaitForSingleObject(s_pres_thread, 3000);
        CloseHandle(s_pres_thread);
        s_pres_thread = NULL;
    }
    if (s_pres_cs_init) {
        EnterCriticalSection(&s_pres_cs);
        host_d3d_release_surface_locked();
        LeaveCriticalSection(&s_pres_cs);
        DeleteCriticalSection(&s_pres_cs);
        s_pres_cs_init = 0;
    } else {
        host_d3d_release_surface_locked();
    }
    if (s_pres_req)  { CloseHandle(s_pres_req);  s_pres_req = NULL; }
    if (s_pres_done) { CloseHandle(s_pres_done); s_pres_done = NULL; }
    if (s_pres_stop) { CloseHandle(s_pres_stop); s_pres_stop = NULL; }
    if (s_ctx)  { ID3D11DeviceContext_ClearState(s_ctx); ID3D11DeviceContext_Flush(s_ctx); ID3D11DeviceContext_Release(s_ctx); s_ctx = NULL; }
    if (s_swap) { IDXGISwapChain_Release(s_swap); s_swap = NULL; }
    if (s_dev1) { ID3D11Device1_Release(s_dev1); s_dev1 = NULL; }
    if (s_dev)  { ID3D11Device_Release(s_dev); s_dev = NULL; }
    s_host_d3d = 0;
}

static int host_d3d_init(HWND hwnd)
{
    DXGI_SWAP_CHAIN_DESC scd;
    RECT rc;
    UINT sw = 640, sh = 480;
    IDXGIDevice *dxgi_dev = NULL;
    IDXGIAdapter *adapter = NULL;
    DXGI_ADAPTER_DESC adesc;
    wchar_t name[96];
    DWORD pid = GetCurrentProcessId();

    if (GetClientRect(hwnd, &rc) && rc.right > rc.left && rc.bottom > rc.top) {
        sw = (UINT)(rc.right - rc.left);
        sh = (UINT)(rc.bottom - rc.top);
    }
    memset(&scd, 0, sizeof(scd));
    scd.BufferCount = 1;
    scd.BufferDesc.Width = sw;
    scd.BufferDesc.Height = sh;
    scd.BufferDesc.Format = DXGI_FORMAT_R8G8B8A8_UNORM;
    scd.BufferDesc.RefreshRate.Numerator = 60;
    scd.BufferDesc.RefreshRate.Denominator = 1;
    scd.BufferUsage = DXGI_USAGE_RENDER_TARGET_OUTPUT;
    scd.OutputWindow = hwnd;
    scd.SampleDesc.Count = 1;
    scd.SampleDesc.Quality = 0;
    scd.Windowed = TRUE;
    scd.SwapEffect = DXGI_SWAP_EFFECT_DISCARD;

    if (FAILED(d3d8_create_presentation(D3D_DRIVER_TYPE_HARDWARE, 0, TRUE, &scd,
                                        &s_swap, &s_dev, &s_ctx)))
        goto fail;

    s_swap_flags = scd.Flags;
    s_swap_w = scd.BufferDesc.Width;
    s_swap_h = scd.BufferDesc.Height;

    if (FAILED(ID3D11Device_QueryInterface(s_dev, &IID_ID3D11Device1, (void **)&s_dev1)) || !s_dev1)
        goto fail;

    if (FAILED(ID3D11Device_QueryInterface(s_dev, &IID_IDXGIDevice, (void **)&dxgi_dev)) || !dxgi_dev)
        goto fail;
    if (FAILED(IDXGIDevice_GetAdapter(dxgi_dev, &adapter)) || !adapter) {
        IDXGIDevice_Release(dxgi_dev);
        goto fail;
    }
    IDXGIDevice_Release(dxgi_dev);
    memset(&adesc, 0, sizeof(adesc));
    if (FAILED(IDXGIAdapter_GetDesc(adapter, &adesc))) {
        IDXGIAdapter_Release(adapter);
        goto fail;
    }
    IDXGIAdapter_Release(adapter);
    s_luid = adesc.AdapterLuid;

    /* Present an initial black frame immediately so capture hooks attach at boot. */
    host_clear_backbuffer();

    _snwprintf_s(name, 96, _TRUNCATE, L"Local\\DOA3HostPresReq_%lu", (unsigned long)pid);
    s_pres_req = CreateEventW(NULL, FALSE, FALSE, name);
    _snwprintf_s(name, 96, _TRUNCATE, L"Local\\DOA3HostPresDone_%lu", (unsigned long)pid);
    s_pres_done = CreateEventW(NULL, FALSE, FALSE, name);
    s_pres_stop = CreateEventW(NULL, TRUE, FALSE, NULL);
    if (!s_pres_req || !s_pres_done || !s_pres_stop)
        goto fail;

    InitializeCriticalSection(&s_pres_cs);
    s_pres_cs_init = 1;

    s_pres_thread = CreateThread(NULL, 0, host_present_thread, NULL, 0, NULL);
    if (!s_pres_thread)
        goto fail;
    SetThreadPriority(s_pres_thread, THREAD_PRIORITY_ABOVE_NORMAL);

    s_host_d3d = 1;
    return 1;

fail:
    host_d3d_shutdown();
    return 0;
}

static int host_open_surface(const HostSurfaceMsg *msg)
{
    HANDLE h;
    ID3D11Texture2D *tex = NULL;
    IDXGIKeyedMutex *km = NULL;
    if (!s_host_d3d || !s_dev1 || !msg) return 0;
    h = (HANDLE)(uintptr_t)msg->handle;
    if (!h) {
        EnterCriticalSection(&s_pres_cs);
        host_d3d_release_surface_locked();
        LeaveCriticalSection(&s_pres_cs);
        return 1;
    }
    if (SUCCEEDED(ID3D11Device1_OpenSharedResource1(s_dev1, h, &IID_ID3D11Texture2D, (void **)&tex)) && tex) {
        if (FAILED(ID3D11Texture2D_QueryInterface(tex, &IID_IDXGIKeyedMutex, (void **)&km))) {
            ID3D11Texture2D_Release(tex);
            tex = NULL;
            km = NULL;
        }
    }
    CloseHandle(h);
    if (!tex || !km) return 0;
    EnterCriticalSection(&s_pres_cs);
    host_d3d_release_surface_locked();
    s_shared_tex = tex;
    s_shared_km = km;
    s_shared_w = msg->width;
    s_shared_h = msg->height;
    LeaveCriticalSection(&s_pres_cs);
    return 1;
}

static void strip_flag(wchar_t *out, const wchar_t *flag)
{
    wchar_t *p;
    while ((p = wcsstr(out, flag)) != NULL) {
        wchar_t *q = p + 1;
        while (*q && *q != L' ') q++;
        memmove(p, q, (wcslen(q) + 1) * sizeof(wchar_t));
    }
}

/* the command line without any --child-of=... / --host-gpu=..., then ours */
static wchar_t *child_cmdline(const wchar_t *cmd)
{
    size_t n = wcslen(cmd) + 128;
    wchar_t *out = (wchar_t *)malloc(n * sizeof(wchar_t));
    size_t l;
    if (!out) return NULL;
    wcscpy_s(out, n, cmd);
    strip_flag(out, L" --child-of=");
    strip_flag(out, L" --host-gpu=");
    l = wcslen(out);
    if (s_host_d3d) {
        _snwprintf_s(out + l, n - l, _TRUNCATE, L" --child-of=%llx --host-gpu=%lx:%lx",
                     (unsigned long long)(uintptr_t)s_host,
                     (unsigned long)s_luid.HighPart,
                     (unsigned long)s_luid.LowPart);
    } else {
        _snwprintf_s(out + l, n - l, _TRUNCATE, L" --child-of=%llx",
                     (unsigned long long)(uintptr_t)s_host);
    }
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
    s_cursor_visible = 1;
    s_mouse_buttons = 0;
    return 1;
}

static void fit_child(void)
{
    RECT rc;
    if (s_child && IsWindow(s_child) && GetClientRect(s_host, &rc) &&
        rc.right > rc.left && rc.bottom > rc.top) {
        SetWindowPos(s_child, NULL, 0, 0, rc.right - rc.left, rc.bottom - rc.top,
                     SWP_NOZORDER | SWP_NOACTIVATE | SWP_ASYNCWINDOWPOS);
    }
}

static void host_update_cursor_now(HWND h)
{
    POINT pt;
    RECT rc;
    if (GetCursorPos(&pt) && WindowFromPoint(pt) == h &&
        ScreenToClient(h, &pt) && GetClientRect(h, &rc) && PtInRect(&rc, pt)) {
        SetCursor(s_cursor_visible ? LoadCursorW(NULL, (LPCWSTR)IDC_ARROW) : NULL);
    }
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
        if (cd && cd->dwData == COPYDATA_SURFACE && cd->cbData == sizeof(HostSurfaceMsg)) {
            return host_open_surface((const HostSurfaceMsg *)cd->lpData) ? TRUE : FALSE;
        }
        return FALSE;
    }
    case DOA3_HOST_MSG_CHILD:
        s_child = (HWND)w;
        fit_child();
        if (!s_host_d3d && GetForegroundWindow() == h) SetFocus(s_child);
        PostMessageW(s_child, WM_ACTIVATEAPP, GetForegroundWindow() == h, 0);
        return 0;
    case DOA3_HOST_MSG_WINMODE:
        video_host_apply((int)(w & 0xFF), (int)((w >> 8) & 0xFF), (int)l, h);
        return 0;
    case DOA3_HOST_MSG_CURSOR:
        s_cursor_visible = (w != 0);
        host_update_cursor_now(h);
        return 0;
    case DOA3_HOST_MSG_DROPFILES:
        DragAcceptFiles(h, w != 0);
        return 0;
    case DOA3_HOST_MSG_ALLOWFG: {   /* 2.0.1.29: only for our own game process */
        DWORD pid = 0;
        if (s_child && IsWindow(s_child) && GetWindowThreadProcessId(s_child, &pid) && pid)
            AllowSetForegroundWindow(pid);
        return 0;
    }
    case WM_DROPFILES:
        if (s_host_d3d) {
            WCHAR path[MAX_PATH];
            HDROP drop = (HDROP)w;
            if (s_child && IsWindow(s_child) && DragQueryFileW(drop, 0, path, MAX_PATH)) {
                COPYDATASTRUCT cd;
                DWORD_PTR res = 0;
                cd.dwData = DOA3_HOST_COPYDATA_DROPFILE;
                cd.cbData = (DWORD)((wcslen(path) + 1) * sizeof(WCHAR));
                cd.lpData = path;
                SendMessageTimeoutW(s_child, WM_COPYDATA, 0, (LPARAM)&cd,
                                    SMTO_ABORTIFHUNG, 2000, &res);
            }
            DragFinish(drop);
            return 0;
        }
        break;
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
        if (!s_host_d3d && LOWORD(w) != WA_INACTIVE && s_child) SetFocus(s_child);
        break;
    case WM_SETFOCUS:
        if (s_host_d3d) {
            if (s_child) PostMessageW(s_child, WM_SETFOCUS, 0, 0);
            return 0;
        }
        if (s_child) SetFocus(s_child);
        return 0;
    case WM_KILLFOCUS:
        if (s_host_d3d && s_child) PostMessageW(s_child, WM_KILLFOCUS, 0, 0);
        break;
    case WM_ACTIVATEAPP:
    case WM_DEVICECHANGE:   /* only top-level windows get these: the game's input needs them */
        if (s_child) PostMessageW(s_child, m, w, l);
        break;
    case WM_KEYDOWN:
    case WM_KEYUP:
    case WM_CHAR:
    case WM_UNICHAR:
        if (s_host_d3d) {
            if (s_child) PostMessageW(s_child, m, w, l);
            return 0;
        }
        break;
    case WM_SYSKEYDOWN:
    case WM_SYSKEYUP:
    case WM_SYSCHAR:
        if (s_host_d3d) {
            if (s_child) PostMessageW(s_child, m, w, l);
            if (m == WM_SYSKEYDOWN && w == VK_F4) break; /* allow Alt+F4 close */
            return 0;
        }
        break;
    case WM_LBUTTONDOWN: case WM_RBUTTONDOWN: case WM_MBUTTONDOWN: case WM_XBUTTONDOWN:
        if (s_host_d3d) {
            unsigned bit = (m == WM_LBUTTONDOWN) ? 1u : (m == WM_RBUTTONDOWN) ? 2u :
                           (m == WM_MBUTTONDOWN) ? 4u : (HIWORD(w) == XBUTTON1 ? 8u : 16u);
            if (!s_mouse_buttons) SetCapture(h);
            s_mouse_buttons |= bit;
            if (s_child) PostMessageW(s_child, m, w, l);
            return 0;
        }
        break;
    case WM_LBUTTONUP: case WM_RBUTTONUP: case WM_MBUTTONUP: case WM_XBUTTONUP:
        if (s_host_d3d) {
            unsigned bit = (m == WM_LBUTTONUP) ? 1u : (m == WM_RBUTTONUP) ? 2u :
                           (m == WM_MBUTTONUP) ? 4u : (HIWORD(w) == XBUTTON1 ? 8u : 16u);
            s_mouse_buttons &= ~bit;
            if (!s_mouse_buttons && GetCapture() == h) ReleaseCapture();
            if (s_child) PostMessageW(s_child, m, w, l);
            return 0;
        }
        break;
    case WM_CAPTURECHANGED:
        s_mouse_buttons = 0;
        break;
    case WM_MOUSEMOVE:
    case WM_LBUTTONDBLCLK: case WM_RBUTTONDBLCLK: case WM_MBUTTONDBLCLK: case WM_XBUTTONDBLCLK:
    case WM_MOUSEWHEEL: case WM_MOUSEHWHEEL:
        if (s_host_d3d) {
            if (s_child) PostMessageW(s_child, m, w, l);
            return 0;
        }
        break;
    case WM_SETCURSOR:
        if (s_host_d3d && LOWORD(l) == HTCLIENT) {
            SetCursor(s_cursor_visible ? LoadCursorW(NULL, (LPCWSTR)IDC_ARROW) : NULL);
            return TRUE;
        }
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
    case WM_ERASEBKGND:
        if (s_host_d3d) return 1;
        {
            RECT rc;
            GetClientRect(h, &rc);
            FillRect((HDC)w, &rc, (HBRUSH)GetStockObject(BLACK_BRUSH));
            return 1;
        }
    case WM_PAINT:
        if (s_host_d3d) {
            ValidateRect(h, NULL);
            return 0;
        }
        break;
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
    s_host = CreateWindowExW(0, L"DOA3Host", DOA3_GAME_TITLE_W, WS_OVERLAPPEDWINDOW,
                             CW_USEDEFAULT, CW_USEDEFAULT, r.right - r.left, r.bottom - r.top,
                             NULL, NULL, wc.hInstance, NULL);
    if (!s_host) return 0;   /* run the game in this process instead */
    video_settings_load();
    video_apply_window_mode(s_host, video_get_window_mode());
    ShowWindow(s_host, SW_SHOW);
    UpdateWindow(s_host);
    SetForegroundWindow(s_host);

    if (!host_d3d_init(s_host)) {
        /* Fallback to legacy WS_CHILD rendering when host D3D11 is unavailable. */
        LONG_PTR style = GetWindowLongPtrW(s_host, GWL_STYLE);
        SetWindowLongPtrW(s_host, GWL_STYLE, style | WS_CLIPCHILDREN);
    }

    if (!start_child(GetCommandLineW(), NULL)) {
        host_d3d_shutdown();
        DestroyWindow(s_host);
        return 0;
    }

    for (;;) {
        DWORD wr = MsgWaitForMultipleObjects(1, &s_proc, FALSE, INFINITE, QS_ALLINPUT);
        if (wr == WAIT_OBJECT_0) {   /* the game ended */
            GetExitCodeProcess(s_proc, &code);
            if (s_next_cmd) {   /* a restart it asked for */
                wchar_t *cmd = s_next_cmd, *env = s_next_env;
                s_next_cmd = s_next_env = NULL;
                if (s_host_d3d) host_d3d_clear_for_restart();
                else InvalidateRect(s_host, NULL, TRUE);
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
                    host_d3d_shutdown();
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
    host_d3d_shutdown();
    if (IsWindow(s_host)) { ShowWindow(s_host, SW_HIDE); DestroyWindow(s_host); }
    *out_code = (int)code;
    return 1;
}
#else
#include <SDL3/SDL.h>
#include <unistd.h>
#include <sys/syscall.h>
#include <sys/resource.h>

int doa3_host_main(int *code) { (void)code; return 0; }
HWND doa3_host_window(void) { return NULL; }
int doa3_host_presents(void) { return 0; }
int doa3_host_adapter_luid(LUID *out_luid) { (void)out_luid; return 0; }
int doa3_host_register_surface(HANDLE h, UINT w, UINT hi) { (void)h; (void)w; (void)hi; return 0; }
void doa3_host_unregister_surface(void) {}
int doa3_host_present_frame(void) { return 0; }
void doa3_host_set_cursor(int visible) { ShowCursor(visible ? TRUE : FALSE); }
void doa3_host_accept_files(int enable) { (void)enable; }
void doa3_host_dialog_begin(void) {}
void doa3_host_dialog_end(void) {}
HWND doa3_window_root(HWND h) { return h; }
int doa3_window_foreground(HWND h) {
    SDL_Window *w = (SDL_Window *)h;
    if (!w) return 0;
    return (SDL_GetWindowFlags(w) & SDL_WINDOW_INPUT_FOCUS) != 0;
}

/* In a forked child before execv: close every descriptor but stdin, stdout and
 * stderr, as CreateProcess(bInheritHandles FALSE) does on Windows. Otherwise
 * the new game inherits the old one's sockets, and its netplay port is still
 * bound when it opens it again ("could not open the UDP port again after the
 * restart"). Only async-signal-safe calls: the game has many threads. */
void doa3_close_inherited_fds(void)
{
    struct rlimit rl;
    long fd, max = 4096;
#ifdef SYS_close_range
    if (syscall(SYS_close_range, 3u, ~0u, 0u) == 0) return;   /* Linux 5.9+ */
#endif
    if (getrlimit(RLIMIT_NOFILE, &rl) == 0 && rl.rlim_cur != RLIM_INFINITY && (long)rl.rlim_cur > 0)
        max = (long)rl.rlim_cur;
    for (fd = 3; fd < max; fd++) close((int)fd);
}

/* Parse Windows-style wide command line into argv and spawn a fresh process. */
int doa3_spawn_game(wchar_t *cmdline)
{
    if (!cmdline) return 0;
    char utf8[2048];
    WideCharToMultiByte(CP_UTF8, 0, cmdline, -1, utf8, (int)sizeof(utf8), NULL, NULL);
    char *argv[64];
    int argc = 0;
    char *p = utf8;
    while (*p && argc < 63) {
        while (*p == ' ' || *p == '\t') ++p;
        if (!*p) break;
        if (*p == '"') {
            ++p;
            argv[argc++] = p;
            while (*p && *p != '"') ++p;
            if (*p == '"') *p++ = '\0';
        } else {
            argv[argc++] = p;
            while (*p && *p != ' ' && *p != '\t') ++p;
            if (*p) *p++ = '\0';
        }
    }
    argv[argc] = NULL;
    if (argc == 0) return 0;
    char exe[1024];
    ssize_t n = readlink("/proc/self/exe", exe, sizeof(exe) - 1);
    if (n > 0) { exe[n] = '\0'; argv[0] = exe; }
    pid_t pid = fork();
    if (pid < 0) return 0;
    if (pid == 0) {
        doa3_close_inherited_fds();
        execv(argv[0], argv);
        _exit(127);
    }
    return 1;
}
#endif
