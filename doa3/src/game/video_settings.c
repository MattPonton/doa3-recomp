/**
 * Video settings (see video_settings.h).
 */
#include "window_host.h"   /* rollback.449 */
#include "exe_path.h"
#include <windows.h>
#include <stdlib.h>
#include <stdio.h>
#include <string.h>
#include <stdint.h>
#include <stddef.h>
#include <math.h>

#include "video_settings.h"
#include "xbe_layout.h"   /* DOA3_XBE_ID_<version> */

extern HWND d3d8_GetHWND(void);
extern ptrdiff_t g_xbox_mem_offset;

static int g_window_mode = VIDEO_BORDERLESS;
static int g_aspect      = VIDEO_ASPECT_16_9;
static int g_scale       = 3;
static volatile int g_movie_full_range;   /* read by the movie decode thread */
static int g_monitor;   /* rollback.369: 0 the window's screen, else Windows' display number */

int video_get_window_mode(void) { return g_window_mode; }
int video_get_aspect(void)      { return g_aspect; }
int video_get_scale(void)       { return g_scale; }
int video_get_movie_full_range(void) { return g_movie_full_range; }
void video_set_movie_full_range(int on) { g_movie_full_range = on ? 1 : 0; }
static int g_reflection_scale = 1;
static int valid_reflection_scale(int s) { return s == 2 || s == 4 || s == 8 ? s : 1; }
int video_get_reflection_scale(void) { return g_reflection_scale; }
void video_set_reflection_scale(int scale) { g_reflection_scale = valid_reflection_scale(scale); }
static volatile int g_overscan = 0;   /* 2.1.0.67: half-percent steps, 0..10 */
static int valid_overscan(int p) { return p < 0 ? 0 : p > VIDEO_OVERSCAN_MAX ? VIDEO_OVERSCAN_MAX : p; }
int video_get_overscan(void) { return g_overscan; }
void video_set_overscan(int half_percent) { g_overscan = valid_overscan(half_percent); }
/* INI "Overscan" is in percent: "3" or "2.5". Builds before 2.1.0.67 read
 * whole percent and stop at the '.', so "2.5" reads there as 2%. */
static int parse_overscan(const char *v)
{
    int whole = 0, neg = 0;
    while (*v == ' ') ++v;
    if (*v == '-') { neg = 1; ++v; }
    while (*v >= '0' && *v <= '9') { if (whole < 1000) whole = whole * 10 + (*v - '0'); ++v; }
    int steps = whole * 2;
    if (*v == '.' && v[1] >= '5' && v[1] <= '9') ++steps;
    return neg ? 0 : steps;
}

static int valid_aspect(int aspect)
{
    return aspect >= 0 && aspect < VIDEO_ASPECT_COUNT ? aspect : VIDEO_ASPECT_16_9;
}

int video_is_ultrawide(void)
{
    return g_aspect == VIDEO_ASPECT_21_9 || g_aspect == VIDEO_ASPECT_32_9;
}

/* Display order in the Aspect ratio menu: 16:10 sits after 16:9 and before
 * 21:9, while keeping existing AspectRatio=0..4 values in doa3_settings.ini
 * backward-compatible for 21:9 and 32:9 users. */
static const int k_aspect_menu_order[VIDEO_ASPECT_COUNT] = {
    VIDEO_ASPECT_4_3_FULL,
    VIDEO_ASPECT_4_3_ANAMORPHIC,
    VIDEO_ASPECT_16_9,
    VIDEO_ASPECT_16_10,
    VIDEO_ASPECT_21_9,
    VIDEO_ASPECT_32_9,
};

int video_aspect_from_menu_index(int idx)
{
    if (idx < 0 || idx >= VIDEO_ASPECT_COUNT) return VIDEO_ASPECT_16_9;
    return k_aspect_menu_order[idx];
}

int video_aspect_to_menu_index(int aspect)
{
    int a = valid_aspect(aspect);
    for (int i = 0; i < VIDEO_ASPECT_COUNT; ++i)
        if (k_aspect_menu_order[i] == a) return i;
    return 2; /* 16:9 */
}

const char *video_aspect_name(int aspect)
{
    static const char *names[] = {
        "4:3 (Full Screen)", "4:3 (Anamorphic)", "16:9", "21:9", "32:9", "16:10"
    };
    return names[valid_aspect(aspect)];
}

float video_display_aspect(int aspect)
{
    switch (valid_aspect(aspect)) {
    case VIDEO_ASPECT_4_3_FULL: case VIDEO_ASPECT_4_3_ANAMORPHIC: return 4.0f / 3.0f;
    case VIDEO_ASPECT_16_10: return 16.0f / 10.0f;
    case VIDEO_ASPECT_21_9: return 21.0f / 9.0f;
    case VIDEO_ASPECT_32_9: return 32.0f / 9.0f;
    default: return 16.0f / 9.0f;
    }
}

float video_projection_ratio(int aspect)
{
    switch (valid_aspect(aspect)) {
    case VIDEO_ASPECT_4_3_FULL: return 3.0f / 4.0f;
    case VIDEO_ASPECT_16_10: return 10.0f / 16.0f;
    case VIDEO_ASPECT_21_9: return 9.0f / 21.0f;
    case VIDEO_ASPECT_32_9: return 9.0f / 32.0f;
    default: return 9.0f / 16.0f;
    }
}

void video_hud_region(unsigned target_width, float *x, float *width)
{
    float w = (float)target_width;
    if (g_aspect == VIDEO_ASPECT_21_9) w *= 16.0f / 21.0f;
    else if (g_aspect == VIDEO_ASPECT_32_9) w *= 0.5f;
    /* 0.2.25: whole pixels, so the 16:9 canvas sits on the same pixel grid
     * at 21:9 and 32:9 as at 16:9 (32:9 at 1x put it 0.75 px right). */
    *x = floorf(((float)target_width - w) * 0.5f + 0.5f);
    *width = w;
}

const char *doa3_settings_ini_path(void)
{
    static char path[MAX_PATH];
    if (path[0]) return path;
    doa3_exe_file_ansi("doa3_settings.ini", path, sizeof path);   /* 1.0.2: non-ANSI folders */
    return path;
}

static int video_default_aspect(void)
{
#ifndef _WIN32
    /* Detect Steam Deck (Gaming Mode env var, or DMI product name Jupiter/Galileo
     * which works in both Gaming Mode and Desktop Mode) and default to 16:10. */
    const char *sd = getenv("SteamDeck");
    if (sd && sd[0] && strcmp(sd, "0") != 0) return VIDEO_ASPECT_16_10;
    {
        FILE *f = fopen("/sys/devices/virtual/dmi/id/product_name", "r");
        if (f) {
            char buf[64] = { 0 };
            if (fgets(buf, sizeof(buf), f)) {
                if (strstr(buf, "Jupiter") || strstr(buf, "Galileo")) {
                    fclose(f);
                    return VIDEO_ASPECT_16_10;
                }
            }
            fclose(f);
        }
    }
#endif
    return VIDEO_ASPECT_16_9;
}

int video_settings_load(void)
{
    const char *p = doa3_settings_ini_path();
    int wm = (int)GetPrivateProfileIntA("Video", "WindowMode", VIDEO_BORDERLESS, p);
    int legacy = (int)GetPrivateProfileIntA("Video", "Widescreen", 1, p);
    int ar = (int)GetPrivateProfileIntA("Video", "AspectRatio",
        legacy == 0 ? VIDEO_ASPECT_4_3_ANAMORPHIC : video_default_aspect(), p);
    int sc = (int)GetPrivateProfileIntA("Video", "InternalResolution", 3, p);
    g_window_mode = (wm == VIDEO_WINDOWED) ? VIDEO_WINDOWED : VIDEO_BORDERLESS;
    {   /* rollback.199: DOA3_ASPECT=0..5 for a test run (replays at several
         * aspect ratios from a batch file); not saved unless changed in the menu */
        const char *e = getenv("DOA3_ASPECT");
        if (e && e[0] >= '0' && e[0] < '0' + VIDEO_ASPECT_COUNT && !e[1]) ar = e[0] - '0';
    }
    g_aspect      = valid_aspect(ar);
    g_scale       = (sc >= 1 && sc <= 5) ? sc : 3;   /* rollback.198: 5x */
    g_movie_full_range = GetPrivateProfileIntA("Video", "MovieColors", 0, p) == 1;
    g_reflection_scale = valid_reflection_scale((int)GetPrivateProfileIntA("Video", "ReflectionResolution", 1, p));
    {
        char ov[16];
        GetPrivateProfileStringA("Video", "Overscan", "0", ov, sizeof(ov), p);
        g_overscan = valid_overscan(parse_overscan(ov));
    }
    g_monitor = (int)GetPrivateProfileIntA("Video", "Monitor", 0, p);   /* rollback.369 */
    if (g_monitor < 0 || g_monitor > 64) g_monitor = 0;
    return GetFileAttributesA(p) != INVALID_FILE_ATTRIBUTES;
}

int video_settings_save(void)
{
    const char *p = doa3_settings_ini_path();
    char aspect[16], mon[16], ov[16];
    _snprintf_s(aspect, sizeof(aspect), _TRUNCATE, "%d", g_aspect);
    _snprintf_s(mon, sizeof(mon), _TRUNCATE, "%d", g_monitor);
    _snprintf_s(ov, sizeof(ov), _TRUNCATE, (g_overscan & 1) ? "%d.5" : "%d", g_overscan / 2);
    /* WindowMode: 0 = windowed, 1 = borderless fullscreen.
     * AspectRatio: Full 4:3, Anamorphic 4:3, 16:9, 21:9, 32:9 (0..4).
     * Keep Widescreen for older builds: 0 = either 4:3 mode, 1 = wider.
     * InternalResolution: 1 = 480 lines, 2 = 960, 3 = 1440, 4 = 1920, 5 = 2400.
     * MovieColors: 0 = Limited (video levels), 1 = Full.
     * ReflectionResolution: 1, 2, 4 or 8 times the Xbox's reflection size.
     * Overscan: presentation zoom in percent, 0 (Off) to 5 in 0.5 steps.
     * Monitor: 0 = the screen the window is on, N = Windows' display N. */
    return WritePrivateProfileStringA("Video", "WindowMode",
                                      g_window_mode ? "1" : "0", p) &&
           WritePrivateProfileStringA("Video", "Widescreen",
                                      g_aspect <= VIDEO_ASPECT_4_3_ANAMORPHIC ? "0" : "1", p) &&
           WritePrivateProfileStringA("Video", "AspectRatio", aspect, p) &&
           WritePrivateProfileStringA("Video", "InternalResolution",
                                      g_scale == 5 ? "5" : g_scale == 4 ? "4" : g_scale == 3 ? "3" : g_scale == 2 ? "2" : "1", p) &&
           WritePrivateProfileStringA("Video", "MovieColors", g_movie_full_range ? "1" : "0", p) &&
           WritePrivateProfileStringA("Video", "ReflectionResolution",
                                      g_reflection_scale == 8 ? "8" : g_reflection_scale == 4 ? "4" :
                                      g_reflection_scale == 2 ? "2" : "1", p) &&
           WritePrivateProfileStringA("Video", "Overscan", ov, p) &&
           WritePrivateProfileStringA("Video", "Monitor", mon, p);
}

/* 480 lines at 1x. The translator maps every guest vertex onto whatever size
 * this target is, so a larger target rasterises the scene at that resolution
 * rather than scaling up a 480-line picture. */
static void video_base_size(int aspect, unsigned *w, unsigned *h)
{
    *h = 480;
    switch (valid_aspect(aspect)) {
    case VIDEO_ASPECT_4_3_FULL: case VIDEO_ASPECT_4_3_ANAMORPHIC: *w = 640; break;
    case VIDEO_ASPECT_16_10: *w = 768; break;
    case VIDEO_ASPECT_21_9: *w = 1120; break;
    case VIDEO_ASPECT_32_9: *w = 1707; break;
    default: *w = 854; break;
    }
}

void video_guest_target_size(int aspect, unsigned *w, unsigned *h)
{
    video_base_size(aspect, w, h);
    *w *= (unsigned)g_scale;
    *h *= (unsigned)g_scale;
}

void video_set_scale(int scale)
{
    /* Applied at the next frame boundary, like the aspect. */
    g_scale = (scale >= 1 && scale <= 5) ? scale : 3;
}

/* XC_VIDEO dword: XGetVideoFlags returns (value >> 16) & 0x5F, and
 * XC_VIDEO_FLAGS_WIDESCREEN is bit 0 (0x01), XC_VIDEO_FLAGS_PAL_60HZ is bit 6
 * (0x40). On EUROPE (PAL-I), report PAL-60 so the game runs at 60 Hz instead
 * of 50 Hz (sub_0017C1B0 checks bit 0x40 when XGetVideoStandard() == 3). */
unsigned video_xc_video_value(void)
{
    unsigned v = g_aspect != VIDEO_ASPECT_4_3_FULL ? 0x00010000u : 0u;
#if defined(DOA3_XBE_ID_MULTI)
    if (DOA3_IS_PAL()) v |= 0x00400000u;
#elif defined(DOA3_XBE_ID_EUROPE)
    v |= 0x00400000u;
#endif
    return v;
}

void video_set_aspect(int aspect)
{
    /* The d3d8 layer notices the change at the next frame boundary and
     * rebuilds the guest target (d3d8_device.c, present path). */
    g_aspect = valid_aspect(aspect);
}

/* Apply projection data before guest startup and at native frame boundaries.
 * D3D init (3.1 sub_0017B8D0; 3.0 sub_001539C0) caches XC_VIDEO in three
 * places: a projection flag, present flags, and raw video flags. Before init
 * has set the guest present width to 720, leave those caches alone; the
 * kernel query returns the requested setting directly. */
void video_sync_guest_widescreen(void)
{
#if defined(DOA3_XBE_ID_MULTI)
    volatile uint8_t *m = (volatile uint8_t *)(uintptr_t)g_xbox_mem_offset;
    volatile uint32_t *pp_w, *pp_fl, *vflag, *ws;
    if (!g_xbox_mem_offset) return;
    if (DOA3_IS_PAL()) {
        *(volatile float *)(m + 0x252018) = video_projection_ratio(g_aspect);
        m[0x3F4FC4] = 1;
        pp_w  = (volatile uint32_t *)(m + 0xA03CA0);
        pp_fl = (volatile uint32_t *)(m + 0xA03CC8);
        vflag = (volatile uint32_t *)(m + 0xA03CE8);
        ws    = (volatile uint32_t *)(m + 0xA03D4C);
    } else {
        *(volatile float *)(m + 0x251620) = video_projection_ratio(g_aspect);
        m[0x3F456C] = 1;
        pp_w  = (volatile uint32_t *)(m + 0xA48C30);
        pp_fl = (volatile uint32_t *)(m + 0xA48C58);
        vflag = (volatile uint32_t *)(m + 0xA48C78);
        ws    = (volatile uint32_t *)(m + 0xA48CDC);
    }
#elif defined(DOA3_XBE_ID_JAPAN)
    volatile uint8_t *m = (volatile uint8_t *)(uintptr_t)g_xbox_mem_offset;
    volatile uint32_t *pp_w, *pp_fl, *vflag, *ws;
    if (!g_xbox_mem_offset) return;
    /* Retail Japanese 3.1: file 0x244C20 = VA 0x251620 in .rdata.
     * 00 00 10 3F is the complete little-endian float 9/16; write all
     * four bytes so non-exact ratios such as 9/21 retain their mantissa.
     * Projection routines (e.g. sub_00027720) read this through MEMF. */
    *(volatile float *)(m + 0x251620) = video_projection_ratio(g_aspect);
    /* 0.1.35: the game's default for its movie display option (Options; 0
     * = 4:3, 1 = 16:9) is the .data byte 0x3F456C = 0. It is read when a
     * new save is made (sub_000204B0) and by the Options Default buttons
     * (0xC2590, 0xC2786, 0xC35FA, 0xC37AA). The port's default is 16:9; a
     * saved setting is not changed. */
    m[0x3F456C] = 1;
    /* sub_0017B8D0 caches XC_VIDEO here. Preserve all unrelated flag bits. */
    pp_w = (volatile uint32_t *)(m + 0xA48C30);
    pp_fl = (volatile uint32_t *)(m + 0xA48C58);
    vflag = (volatile uint32_t *)(m + 0xA48C78);
    ws = (volatile uint32_t *)(m + 0xA48CDC);
#elif defined(DOA3_XBE_ID_EUROPE)
    volatile uint8_t *m = (volatile uint8_t *)(uintptr_t)g_xbox_mem_offset;
    volatile uint32_t *pp_w, *pp_fl, *vflag, *ws;
    if (!g_xbox_mem_offset) return;
    /* Retail European 3.2: VA 0x252018 in .rdata holds 9/16. */
    *(volatile float *)(m + 0x252018) = video_projection_ratio(g_aspect);
    /* Default for movie display option (0 = 4:3, 1 = 16:9) in .data. */
    m[0x3F4FC4] = 1;
    /* sub_0017C1B0 caches XC_VIDEO here. */
    pp_w = (volatile uint32_t *)(m + 0xA03CA0);
    pp_fl = (volatile uint32_t *)(m + 0xA03CC8);
    vflag = (volatile uint32_t *)(m + 0xA03CE8);
    ws = (volatile uint32_t *)(m + 0xA03D4C);
#elif defined(DOA3_XBE_ID_USA)
    volatile uint8_t *m = (volatile uint8_t *)(uintptr_t)g_xbox_mem_offset;
    volatile uint32_t *pp_w  = (volatile uint32_t *)(m + 0x90F4A8);
    volatile uint32_t *pp_fl = (volatile uint32_t *)(m + 0x90F4D0);
    volatile uint32_t *vflag = (volatile uint32_t *)(m + 0x90F4E0);
    volatile uint32_t *ws    = (volatile uint32_t *)(m + 0x90F544);
#else
    return;
#endif
#if defined(DOA3_XBE_ID_JAPAN) || defined(DOA3_XBE_ID_EUROPE) || defined(DOA3_XBE_ID_USA)
    int on = g_aspect != VIDEO_ASPECT_4_3_FULL;
    if (!g_xbox_mem_offset || *pp_w != 0x2D0u) return;
    if (on) { *ws |= 1u;  *pp_fl |= 0x10u;  *vflag |= 1u; }
    else    { *ws &= ~1u; *pp_fl &= ~0x10u; *vflag &= ~1u; }
#endif
}

#ifdef _WIN32
/* rollback.369: the displays, by Windows' number (\\.\DISPLAYn) */
typedef struct { int want, n; HMONITOR found; int nums[16]; char labels[16][64]; } MonEnum;
static int display_number(const char *dev)
{
    const char *p = strstr(dev, "DISPLAY");
    return p ? atoi(p + 7) : 0;
}
static BOOL CALLBACK mon_cb(HMONITOR h, HDC dc, LPRECT r, LPARAM lp)
{
    MonEnum *e = (MonEnum *)lp;
    MONITORINFOEXA mi;
    int num;
    (void)dc; (void)r;
    memset(&mi, 0, sizeof mi);
    mi.cbSize = sizeof mi;
    if (!GetMonitorInfoA(h, (MONITORINFO *)&mi)) return TRUE;
    num = display_number(mi.szDevice);
    if (e->want && num == e->want) e->found = h;
    if (e->n < 16) {
        e->nums[e->n] = num;
        _snprintf_s(e->labels[e->n], 64, _TRUNCATE, "Display %d: %ld x %ld%s", num,
                    mi.rcMonitor.right - mi.rcMonitor.left, mi.rcMonitor.bottom - mi.rcMonitor.top,
                    (mi.dwFlags & MONITORINFOF_PRIMARY) ? ", main" : "");
        e->n++;
    }
    return TRUE;
}
int video_list_monitors(int *nums, char (*labels)[64], int max)
{
    MonEnum e;
    int i, k;
    memset(&e, 0, sizeof e);
    EnumDisplayMonitors(NULL, NULL, mon_cb, (LPARAM)&e);
    for (i = 1; i < e.n; i++)   /* by number */
        for (k = i; k > 0 && e.nums[k - 1] > e.nums[k]; k--) {
            int t = e.nums[k]; char l[64];
            e.nums[k] = e.nums[k - 1]; e.nums[k - 1] = t;
            memcpy(l, e.labels[k], 64); memcpy(e.labels[k], e.labels[k - 1], 64); memcpy(e.labels[k - 1], l, 64);
        }
    for (i = 0; i < e.n && i < max; i++) { nums[i] = e.nums[i]; memcpy(labels[i], e.labels[i], 64); }
    return i < max ? i : max;
}
#else
#include <SDL3/SDL.h>
int video_list_monitors(int *nums, char (*labels)[64], int max)
{
    int count = 0;
    SDL_DisplayID *ids = SDL_GetDisplays(&count);
    if (!ids) return 0;
    int n = 0;
    for (int i = 0; i < count && n < max; ++i) {
        SDL_Rect b;
        memset(&b, 0, sizeof(b));
        SDL_GetDisplayBounds(ids[i], &b);
        nums[n] = i + 1;
        snprintf(labels[n], 64, "Display %d: %d x %d%s", i + 1, b.w, b.h, i == 0 ? ", main" : "");
        n++;
    }
    SDL_free(ids);
    return n;
}
#endif
int video_get_monitor(void) { return g_monitor; }
void video_set_monitor(int n)
{
    g_monitor = n > 0 ? n : 0;
    video_apply_window_mode(d3d8_GetHWND(), g_window_mode);
}

void video_apply_window_mode(HWND hwnd, int mode)
{
#ifdef _WIN32
    MONITORINFO mi;
    HMONITOR mon;
    if (!hwnd) return;
    {   /* rollback.449: inside the window host (window_host.c) the host's own
         * window takes the mode, size and screen; it sizes this one to fit */
        HWND root = GetAncestor(hwnd, GA_ROOT);
        if (root && root != hwnd) {
            PostMessageA(root, DOA3_HOST_MSG_WINMODE, (WPARAM)((unsigned)mode | ((unsigned)g_aspect << 8)), (LPARAM)g_monitor);
            return;
        }
    }
    mon = MonitorFromWindow(hwnd, MONITOR_DEFAULTTOPRIMARY);
    if (g_monitor) {   /* rollback.369: the chosen display, when connected */
        MonEnum e;
        memset(&e, 0, sizeof e);
        e.want = g_monitor;
        EnumDisplayMonitors(NULL, NULL, mon_cb, (LPARAM)&e);
        if (e.found) mon = e.found;
    }
    memset(&mi, 0, sizeof(mi));
    mi.cbSize = sizeof(mi);
    if (!GetMonitorInfoA(mon, &mi)) return;

    if (mode == VIDEO_BORDERLESS) {
        RECT r = mi.rcMonitor;
        SetWindowLongPtrA(hwnd, GWL_STYLE, WS_POPUP | WS_VISIBLE);
        SetWindowPos(hwnd, HWND_TOP, r.left, r.top, r.right - r.left, r.bottom - r.top,
                     SWP_FRAMECHANGED | SWP_SHOWWINDOW);
    } else {
        unsigned cw, ch;
        RECT r, wa = mi.rcWork;
        video_base_size(g_aspect, &cw, &ch);
        r.left = 0; r.top = 0; r.right = (LONG)cw; r.bottom = (LONG)ch;
        AdjustWindowRect(&r, WS_OVERLAPPEDWINDOW, FALSE);
        SetWindowLongPtrA(hwnd, GWL_STYLE, WS_OVERLAPPEDWINDOW | WS_VISIBLE);
        SetWindowPos(hwnd, HWND_NOTOPMOST,
                     wa.left + ((wa.right - wa.left) - (r.right - r.left)) / 2,
                     wa.top + ((wa.bottom - wa.top) - (r.bottom - r.top)) / 2,
                     r.right - r.left, r.bottom - r.top,
                     SWP_FRAMECHANGED | SWP_SHOWWINDOW);
    }
#else
    SDL_Window *w = (SDL_Window *)hwnd;
    if (!w) return;
    if (mode == VIDEO_BORDERLESS) {
        if (g_monitor > 0) {
            int count = 0;
            SDL_DisplayID *ids = SDL_GetDisplays(&count);
            if (ids && g_monitor <= count) {
                SDL_Rect b;
                if (SDL_GetDisplayBounds(ids[g_monitor - 1], &b)) {
                    SDL_SetWindowFullscreen(w, false);
                    SDL_SetWindowPosition(w, b.x, b.y);
                }
            }
            if (ids) SDL_free(ids);
        }
        SDL_SetWindowFullscreen(w, true);
    } else {
        unsigned cw, ch;
        video_base_size(g_aspect, &cw, &ch);
        SDL_SetWindowFullscreen(w, false);
        SDL_SetWindowSize(w, (int)cw, (int)ch);
        SDL_SetWindowPosition(w, SDL_WINDOWPOS_CENTERED, SDL_WINDOWPOS_CENTERED);
    }
#endif
}

/* rollback.449: the window host applies a game's mode to its window */
void video_host_apply(int mode, int aspect, int monitor, HWND host)
{
    g_window_mode = (mode == VIDEO_WINDOWED) ? VIDEO_WINDOWED : VIDEO_BORDERLESS;
    g_aspect = valid_aspect(aspect);
    g_monitor = monitor > 0 && monitor <= 64 ? monitor : 0;
    video_apply_window_mode(host, g_window_mode);
}

void video_set_window_mode(int mode)
{
    g_window_mode = (mode == VIDEO_WINDOWED) ? VIDEO_WINDOWED : VIDEO_BORDERLESS;
    video_apply_window_mode(d3d8_GetHWND(), g_window_mode);
}
