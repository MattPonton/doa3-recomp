#include "doa3_ui.h"
#include "../game/doa3_title.h"   /* rollback.482: DOA3_GAME_TITLE */
#include "combat_overlay.h"
#include "combat_world.h"
#include "performance_overlay.h"
#include "pause_menu.h"
#include "../game/combat_debug.h"
#include "../game/training_dummy.h"
#include "../online/netboot.h"

#include "imgui.h"
#include "imgui_internal.h"   /* 2.0.1.36: ShadeVertsLinearColorGradientKeepAlpha (the notices) */
#ifdef _WIN32
#include "backends/imgui_impl_win32.h"
#else
#include "backends/imgui_impl_sdl3.h"
#include <SDL3/SDL.h>
#endif
#include "backends/imgui_impl_dx11.h"

#include <d3d11.h>
#include <xinput.h>
#include <stdio.h>
#include <string.h>
#include <stdlib.h>   /* rollback.430: getenv */
#include <float.h>
#include <math.h>
#include <functional>
#include <string>
#include <vector>   /* rollback.224 */
#include <algorithm>   /* rollback.240: std::stable_sort */
#include <cmath>       /* rollback.428: std::floor (MSVC does not bring it in) */
#include "ui_sprites.h"   /* rollback.343: C++, outside the extern "C" block below */

extern "C" {
#include "pad_mapping.h"
extern "C" const char *ds4_model_name(int slot);   /* input/ds4_device.c */
#include "../game/video_settings.h"
#include "../game/audio_settings.h"
#include "../game/window_host.h"   /* 2.0.1.29: doa3_host_dialog_begin / end */
#include "../audio/oal_output.h"
#include "../game/game_audio.h"
#include "../game/debug_settings.h"
#include "../game/debug_capture.h"
#include "../game/free_camera.h"
#include "../d3d/d3d8_debug_views.h"
#include "../d3d/d3d8_screenshot.h"
#include "../game/log_settings.h"
#include "../game/dip_switches.h"
#include "../game/update_check.h"
#include "../game/update_install.h"   /* 2.1.0.86 */
#include "../game/doa3_version.h"
#include "../game/doa2u_costumes.h"   /* 1.0.4: DOA2U import */
#include "../game/doa3pp_costumes.h"  /* rollback.474: 3++ costumes import */
extern "C" {
#include "../game/xiso_extract.h"
#include "../game/doa3pp.h"   /* rollback.437 */
#include "../game/doa2u_stage.h"   /* rollback.480: datahdd.afs (Yozakura) */
#include "../game/doa2u_xbe.h"     /* rollback.480: DOA2.xbe (DOA2U's own tables) */
#include "../game/ui_sounds.h"   /* 2.0.1.36 */
#include "../game/save_compat.h"
const WCHAR *xbox_path_disc_dir(void);
const WCHAR *xbox_path_doa2u_dir(void);   /* rollback.436 */
HWND doa3_window_root(HWND h);            /* window_host.c, rollback.449 */
int doa3_window_foreground(HWND h);       /* window_host.c, rollback.449 */
void doa3_host_set_cursor(int visible);   /* window_host.c */
}
#include <commdlg.h>
#include <objbase.h>
#include <shellapi.h>
#define DOA3_VER_STR_UI DOA3_VER_FULL_STR
#include "../online/netplay_session.h"
#include "../online/netplay.h"
#include "../online/net_upnp.h"
#include "../online/lobby.h"   /* rollback.220 */
ID3D11RenderTargetView *d3d8_GetPresentRTV(void);
UINT                    d3d8_GetPresentWidth(void);
UINT                    d3d8_GetPresentHeight(void);
ID3D11Device           *d3d8_GetD3D11Device(void);
ID3D11DeviceContext    *d3d8_GetD3D11Context(void);
ID3D11RenderTargetView *d3d8_GetDefaultRTV(void);
HWND                    d3d8_GetHWND(void);
UINT                    d3d8_GetBackbufferWidth(void);
UINT                    d3d8_GetBackbufferHeight(void);
void                    d3d8_RestoreDefaultTarget(void);
unsigned int            doa3_dbg_read32(unsigned int va);
unsigned int            doa3_dbg_read8(unsigned int va);
extern unsigned         g_doa3_frames_presented;
}

/* imgui_impl_win32's message handler, declared in its header. */
#ifdef _WIN32
extern IMGUI_IMPL_API LRESULT ImGui_ImplWin32_WndProcHandler(HWND, UINT, WPARAM, LPARAM);
#endif

namespace {

bool g_ready   = false;
bool g_visible = false;
bool g_screenshot_listening = false;
/* 1.0.4: the list menu (pause_menu.cpp). 2.1.0.73: the classic tabbed
 * window it replaced is gone; every screen is in the list now. */
enum MenuScreen { SCR_MAIN, SCR_DISPLAY, SCR_SOUND, SCR_GAME, SCR_QUIT,
                  SCR_CONTROLS, SCR_PLAYER, SCR_DEVICE, SCR_PHOTO, SCR_SPARRING, SCR_ONLINE, SCR_REPLAYS,
                  SCR_LOBBY, SCR_DEBUG };
MenuScreen g_screen = SCR_MAIN;
int g_quit_confirm;   /* 1.0.4.29: the Quit row's question (pm::Confirm) */
int g_restart_confirm; /* Main menu Restart row's question (pm::Confirm) */
pm::State g_pm_main, g_pm_display, g_pm_sound, g_pm_game, g_pm_quit,
          g_pm_controls, g_pm_player, g_pm_device, g_pm_photo, g_pm_sparring, g_pm_online, g_pm_replays,
          g_pm_lobby, g_pm_debug;
/* 1.0.4: after a binding is captured, the list ignores input until the
 * captured key or control is let go (so a held d-pad or A does not also
 * move the selection or start listening again). */
PadBinding g_bind_release = { 0, 0 };
bool g_screen_dirty = false;      /* a setting on this screen changed: save on Back */
bool g_sound_devices_dirty = true; /* refresh output device list on entering Sound */
/* 1.0.4: "Pause the game while this menu is open" ([General] PauseInMenu),
 * through the frame-advance hold (recomp_manual.c). */
bool g_pause_in_menu = false;
bool g_menu_paused = false;
void MenuBack();
/* Cursor over the game while the menu is closed (doa3_ui_wndproc).
 * 2.0.1.18: starts shown, as the window (and the host window) start it,
 * so the idle check hides it from the first frame (Matt: it stayed until
 * the mouse first moved over the game) */
bool g_cursor_shown = true;
ULONGLONG g_cursor_last_move, g_cursor_streak;
LPARAM g_cursor_last_pos = -1;
/* 2.1.0.52: Show Move Info / Show Frame Meter as they were when the last
 * Sparring fight ended, put back when the next one starts (this session). */
static unsigned g_sparring_panes;

/* Rebind capture state, mirroring MapperPanel's listening_/armed_ pair. */
int  g_listening = -1;   /* row capturing a binding, or -1 */
bool g_armed     = false; /* skip the frame the click started on */
int  g_pending_vk = 0;    /* VK grabbed by the wndproc while listening */
int  g_input_player = 0;

char g_status[128] = { 0 };
bool OnlineTyping();   /* rollback.224: the Online screen takes typed text */

/* 1.0.2: DOA3.exe's folder refused a test write at boot (main.c). */
extern "C" unsigned long g_doa3_folder_write_error;
const char *kFolderWarning =
    DOA3_GAME_TITLE " cannot write to its folder, so settings and game saves will not be kept. "
    "Move the game's folder somewhere you own (not Program Files or a synced OneDrive folder), "
    "or allow the application in Windows Security > Ransomware protection > Controlled folder access "
    "or in your antivirus.";
/* 1.0.2: Debug > Frame advance (recomp_manual.c). */
extern "C" volatile LONG g_doa3_frame_pause, g_doa3_frame_steps, g_doa3_frame_paused,
                         g_doa3_frame_step_trace, g_doa3_trace_frames, g_doa3_frame_slow_ms,
                         g_doa3_rthread_slow_ms;
extern "C" unsigned g_doa3_frames_presented;
extern "C" unsigned g_doa3_lifebar_frame;   /* rollback.460: nv2a_pgraph_d3d11.c */
void FramePauseToggle()
{
    InterlockedExchange(&g_doa3_frame_steps, 0);
    InterlockedExchange(&g_doa3_frame_pause, g_doa3_frame_pause ? 0 : 1);
}
void FrameStep()
{
    if (g_doa3_frame_pause) InterlockedIncrement(&g_doa3_frame_steps);
}
void DrawPausedBanner()
{
    if (!g_doa3_frame_paused || g_menu_paused) return;
    const ImGuiViewport *vp = ImGui::GetMainViewport();
    ImGui::SetNextWindowPos(ImVec2(vp->WorkPos.x + 16.0f, vp->WorkPos.y + vp->WorkSize.y - 16.0f),
                            ImGuiCond_Always, ImVec2(0.0f, 1.0f));
    ImGui::SetNextWindowBgAlpha(0.75f);
    if (ImGui::Begin("##paused_banner", nullptr,
                     ImGuiWindowFlags_NoDecoration | ImGuiWindowFlags_NoInputs |
                     ImGuiWindowFlags_NoSavedSettings | ImGuiWindowFlags_NoFocusOnAppearing |
                     ImGuiWindowFlags_NoNav | ImGuiWindowFlags_AlwaysAutoResize))
        ImGui::Text("Paused after frame %u   F7 resume   F8 step%s", g_doa3_frames_presented,
                    g_doa3_frame_step_trace ? " (traced)" : "");
    ImGui::End();
}

void SetStatus(const char *s)
{
    /* A failed save points at the reason when it is known. */
    if (g_doa3_folder_write_error && strncmp(s, "Could not write", 15) == 0)
        _snprintf_s(g_status, sizeof(g_status), _TRUNCATE, "%s: the game's folder is protected (see Game)", s);
    else
        _snprintf_s(g_status, sizeof(g_status), _TRUNCATE, "%s", s);
}

/* 0.2.16: menu size, [General] MenuScale= percent. The font is rebuilt at
 * the new size (sharp text) and every style size scaled, before the next
 * ImGui frame. 2.1.0.73: only the classic window used it; it went with that
 * window, so the fonts are built once at 100%. */
const int g_menu_scale = 100;
int   g_menu_scale_built = 0;
bool  g_debug_tab = false;
ImGuiStyle g_base_style;
void ApplyMenuScale()
{
    if (g_menu_scale_built == g_menu_scale) return;
    float s = g_menu_scale / 100.0f;
    ImGuiIO &io = ImGui::GetIO();
    io.Fonts->Clear();
    ImFontConfig cfg;
    cfg.SizePixels = 13.0f * s;
    io.Fonts->AddFontDefault(&cfg);
    pm::AddFonts(io.Fonts);   /* 1.0.4: the list menu's fonts */
    ImGui_ImplDX11_InvalidateDeviceObjects();   /* the font atlas is rebuilt on the next NewFrame */
    ImGui::GetStyle() = g_base_style;
    ImGui::GetStyle().ScaleAllSizes(s);
    g_menu_scale_built = g_menu_scale;
}

/* Every player's assigned controller, including native PS4 (rollback.337; was player 1's only).
 * The Win32 backend's hardcoded XInput-slot-0 navigation is disabled.
 * (rollback.339: always on now; the option is gone.) With it off, the controller kept
 * driving the game while the menu is open, so it must not also drive the
 * menu: report no gamepad (every button released) and leave the menu to
 * the mouse and keyboard. Rebinding reads the raw device separately. */
#ifndef _WIN32
ULONGLONG g_gp_b_last_ms = 0;   /* suppress synthetic Escape emitted alongside gamepad B (Steam Input) */
#endif
void UpdateGamepadNavigation()
{
    ImGuiIO &io = ImGui::GetIO();
    XINPUT_STATE state = {};
    bool connected = pad_mapping_capture_menu() != 0 &&
                     xbox_InputGetMenuState(&state) == ERROR_SUCCESS;   /* rollback.337: any player's pad */
#ifndef _WIN32
    if (connected && (state.Gamepad.wButtons & XINPUT_GAMEPAD_B))
        g_gp_b_last_ms = GetTickCount64();
#endif
    if (connected) io.BackendFlags |= ImGuiBackendFlags_HasGamepad;
    else io.BackendFlags &= ~ImGuiBackendFlags_HasGamepad;
    const struct { ImGuiKey key; WORD button; } buttons[] = {
        {ImGuiKey_GamepadStart, XINPUT_GAMEPAD_START}, {ImGuiKey_GamepadBack, XINPUT_GAMEPAD_BACK},
        {ImGuiKey_GamepadFaceDown, XINPUT_GAMEPAD_A}, {ImGuiKey_GamepadFaceRight, XINPUT_GAMEPAD_B},
        {ImGuiKey_GamepadFaceLeft, XINPUT_GAMEPAD_X}, {ImGuiKey_GamepadFaceUp, XINPUT_GAMEPAD_Y},
        {ImGuiKey_GamepadDpadUp, XINPUT_GAMEPAD_DPAD_UP}, {ImGuiKey_GamepadDpadDown, XINPUT_GAMEPAD_DPAD_DOWN},
        {ImGuiKey_GamepadDpadLeft, XINPUT_GAMEPAD_DPAD_LEFT}, {ImGuiKey_GamepadDpadRight, XINPUT_GAMEPAD_DPAD_RIGHT},
        {ImGuiKey_GamepadL1, XINPUT_GAMEPAD_LEFT_SHOULDER}, {ImGuiKey_GamepadR1, XINPUT_GAMEPAD_RIGHT_SHOULDER},
        {ImGuiKey_GamepadL3, XINPUT_GAMEPAD_LEFT_THUMB}, {ImGuiKey_GamepadR3, XINPUT_GAMEPAD_RIGHT_THUMB}
    };
    /* rollback.100: a keyboard player's own keys drive the menu like that
     * player's pad would (their A accepts, B goes back), only while this
     * window has the focus (two games on one PC read the same keyboard). */
    unsigned keys = 0;
    if (pad_mapping_capture_menu() && doa3_window_foreground(d3d8_GetHWND()) && !pm::TextEntryActive() && !OnlineTyping())
        keys = pad_mapping_menu_key_controls();   /* rollback.223: not while typing in a Chars row */
    if (keys) io.BackendFlags |= ImGuiBackendFlags_HasGamepad;
    auto held = [&](int ctl) { return (keys & (1u << ctl)) != 0; };
    const struct { ImGuiKey key; int a, b; } key_buttons[] = {
        {ImGuiKey_GamepadStart, PADCTL_START, -1}, {ImGuiKey_GamepadBack, PADCTL_BACK, -1},
        {ImGuiKey_GamepadFaceDown, PADCTL_A, -1}, {ImGuiKey_GamepadFaceRight, PADCTL_B, -1},
        {ImGuiKey_GamepadFaceLeft, PADCTL_X, -1}, {ImGuiKey_GamepadFaceUp, PADCTL_Y, -1},
        {ImGuiKey_GamepadDpadUp, PADCTL_DPAD_UP, PADCTL_LY_POS}, {ImGuiKey_GamepadDpadDown, PADCTL_DPAD_DOWN, PADCTL_LY_NEG},
        {ImGuiKey_GamepadDpadLeft, PADCTL_DPAD_LEFT, PADCTL_LX_NEG}, {ImGuiKey_GamepadDpadRight, PADCTL_DPAD_RIGHT, PADCTL_LX_POS},
        {ImGuiKey_GamepadL1, PADCTL_BLACK, -1}, {ImGuiKey_GamepadR1, PADCTL_WHITE, -1},
        {ImGuiKey_GamepadL3, PADCTL_LTHUMB, -1}, {ImGuiKey_GamepadR3, PADCTL_RTHUMB, -1}
    };
    for (const auto &b : buttons) {
        bool down = connected && (state.Gamepad.wButtons & b.button) != 0;
        for (const auto &k : key_buttons)
            if (k.key == b.key && (held(k.a) || (k.b >= 0 && held(k.b)))) down = true;
        io.AddKeyEvent(b.key, down);
    }
    auto analog = [&](ImGuiKey key, int value, int dead, int end) {
        float amount = connected ? (float)(value - dead) / (float)(end - dead) : 0.0f;
        if (amount < 0.0f) amount = 0.0f;
        if (amount > 1.0f) amount = 1.0f;
        io.AddKeyAnalogEvent(key, amount > 0.1f, amount);
    };
    auto trigger = [&](ImGuiKey key, int value, int ctl) {
        if (held(ctl)) io.AddKeyAnalogEvent(key, true, 1.0f);
        else analog(key, value, 30, 255);
    };
    trigger(ImGuiKey_GamepadL2, state.Gamepad.bLeftTrigger, PADCTL_LTRIGGER);
    trigger(ImGuiKey_GamepadR2, state.Gamepad.bRightTrigger, PADCTL_RTRIGGER);
    analog(ImGuiKey_GamepadLStickLeft, state.Gamepad.sThumbLX, -7849, -32768);
    analog(ImGuiKey_GamepadLStickRight, state.Gamepad.sThumbLX, 7849, 32767);
    analog(ImGuiKey_GamepadLStickUp, state.Gamepad.sThumbLY, 7849, 32767);
    analog(ImGuiKey_GamepadLStickDown, state.Gamepad.sThumbLY, -7849, -32768);
    auto rstick = [&](ImGuiKey key, int value, int dead, int end, int ctl) {
        if (held(ctl)) io.AddKeyAnalogEvent(key, true, 1.0f);
        else analog(key, value, dead, end);
    };
    rstick(ImGuiKey_GamepadRStickLeft, state.Gamepad.sThumbRX, -8689, -32768, PADCTL_RX_NEG);
    rstick(ImGuiKey_GamepadRStickRight, state.Gamepad.sThumbRX, 8689, 32767, PADCTL_RX_POS);
    rstick(ImGuiKey_GamepadRStickUp, state.Gamepad.sThumbRY, 8689, 32767, PADCTL_RY_POS);
    rstick(ImGuiKey_GamepadRStickDown, state.Gamepad.sThumbRY, -8689, -32768, PADCTL_RY_NEG);
}

/* ── Capture ───────────────────────────────────────────────────────────────
 * Returns true when a source was pressed. A key arrives via the wndproc (so we
 * get a real VK rather than translating back out of ImGuiKey); controller
 * sources are polled here. */
bool CapturePad(PadBinding &out);
bool CaptureBinding(PadBinding &out)
{
    int device = pad_mapping_device(g_input_player);
    bool keyboard = device == PAD_DEVICE_KEYBOARD || (device == PAD_DEVICE_AUTO && g_input_player == 0);
    if (g_pending_vk && keyboard) {
        out.kind = PADSRC_KEY;
        out.code = g_pending_vk;
        g_pending_vk = 0;
        return true;
    }
    g_pending_vk = 0;
    return CapturePad(out);
}

/* The first control held on this player's controller, if any. */
bool CapturePad(PadBinding &out)
{
    XINPUT_STATE xi;
    int assigned = xbox_InputAssignedSlot(g_input_player);
    for (DWORD port = 0; port < XBOX_HOST_CONTROLLERS; ++port) {
        if ((int)port != assigned) continue;
        if (xbox_InputReadPhysical((int)port, &xi) != ERROR_SUCCESS) continue;

        static const int kButtons[] = {
            XINPUT_GAMEPAD_A, XINPUT_GAMEPAD_B, XINPUT_GAMEPAD_X, XINPUT_GAMEPAD_Y,
            XINPUT_GAMEPAD_LEFT_SHOULDER, XINPUT_GAMEPAD_RIGHT_SHOULDER,
            XINPUT_GAMEPAD_START, XINPUT_GAMEPAD_BACK,
            XINPUT_GAMEPAD_LEFT_THUMB, XINPUT_GAMEPAD_RIGHT_THUMB,
            XINPUT_GAMEPAD_DPAD_UP, XINPUT_GAMEPAD_DPAD_DOWN,
            XINPUT_GAMEPAD_DPAD_LEFT, XINPUT_GAMEPAD_DPAD_RIGHT,
        };
        for (int b : kButtons) {
            if (xi.Gamepad.wButtons & b) {
                out.kind = PADSRC_PAD_BUTTON; out.code = b; return true;
            }
        }
        if (xi.Gamepad.bLeftTrigger  > 80) { out.kind = PADSRC_PAD_TRIGGER; out.code = 0; return true; }
        if (xi.Gamepad.bRightTrigger > 80) { out.kind = PADSRC_PAD_TRIGGER; out.code = 1; return true; }

        /* Sticks: well past the resting deadzone so a drifting stick does not
         * capture itself the moment a row starts listening. */
        const SHORT kDead = 16000;
        struct { SHORT v; int neg, pos; } ax[] = {
            { xi.Gamepad.sThumbLX, PADAXIS_LX_NEG, PADAXIS_LX_POS },
            { xi.Gamepad.sThumbLY, PADAXIS_LY_NEG, PADAXIS_LY_POS },
            { xi.Gamepad.sThumbRX, PADAXIS_RX_NEG, PADAXIS_RX_POS },
            { xi.Gamepad.sThumbRY, PADAXIS_RY_NEG, PADAXIS_RY_POS },
        };
        for (auto &a : ax) {
            if (a.v >  kDead) { out.kind = PADSRC_PAD_AXIS; out.code = a.pos; return true; }
            if (a.v < -kDead) { out.kind = PADSRC_PAD_AXIS; out.code = a.neg; return true; }
        }
    }
    return false;
}

/* "Xbox controller N" / "PS4 controller N" / "PS5 controller N", numbered
 * per model among the connected pads (slot order); an unplugged slot has no
 * number. */
static void ControllerLabel(int slot, DWORD physical, char *out, size_t n)
{
    const char *model = slot < 4 ? "Xbox controller" : ds4_model_name(slot - 4);
    if (!(physical & (1u << slot))) {
        _snprintf_s(out, n, _TRUNCATE, "%s (disconnected)", model);
        return;
    }
    int num = 1;
    for (int j = 0; j < slot; ++j) {
        if (!(physical & (1u << j))) continue;
        const char *m = j < 4 ? "Xbox controller" : ds4_model_name(j - 4);
        if (strcmp(m, model) == 0) ++num;
    }
    _snprintf_s(out, n, _TRUNCATE, "%s %d", model, num);
}

extern "C" volatile LONG g_doa3_trace_request;   /* recomp_manual.c */
extern "C" int g_doa3_state_request, g_doa3_state_status;
/* rollback_fight_window.c, DOA3_STATE_TEST */
extern "C" volatile LONG g_doa3_texdump_request;  /* nv2a_pgraph_d3d11.c */

/* Update availability is shown via the top-center notification toast
 * system with chime (TOAST_TOP_CENTER in PollToasts below). */

/* 1.0.2: DOA3.exe's folder refused a test write at boot (main.c): say so
 * over the game for 20 seconds, or until the menu is opened, and on the
 * General tab. */
ULONGLONG g_folder_banner_until;
bool FolderBannerPending()
{
    if (!g_doa3_folder_write_error) return false;
    if (!g_folder_banner_until) g_folder_banner_until = GetTickCount64() + 20000;
    return !g_visible && GetTickCount64() < g_folder_banner_until;
}
void DrawFolderBanner()
{
    if (!FolderBannerPending()) return;
    const ImGuiViewport *vp = ImGui::GetMainViewport();
    ImGui::SetNextWindowPos(ImVec2(vp->WorkPos.x + vp->WorkSize.x * 0.5f, vp->WorkPos.y + 64.0f),
                            ImGuiCond_Always, ImVec2(0.5f, 0.0f));
    ImGui::SetNextWindowBgAlpha(0.85f);
    if (ImGui::Begin("##folder_banner", nullptr,
                     ImGuiWindowFlags_NoDecoration | ImGuiWindowFlags_NoInputs |
                     ImGuiWindowFlags_NoSavedSettings | ImGuiWindowFlags_NoFocusOnAppearing |
                     ImGuiWindowFlags_NoNav | ImGuiWindowFlags_AlwaysAutoResize)) {
        ImGui::PushTextWrapPos(ImGui::GetFontSize() * 36.0f);
        ImGui::TextColored(ImVec4(1.0f, 0.55f, 0.45f, 1.0f), "%s", kFolderWarning);
        ImGui::PopTextWrapPos();
    }
    ImGui::End();
}

/* 1.0.2: controller hotkeys, on any connected controller, while the game
 * window has focus and no binding is being captured:
 *   L3 + R3      open / close this menu
 *   L3 + R1      screenshot
 *   L3 + Y       performance overlay on / off
 * A combination fires once when it becomes held. rollback.101: while L3 is
 * held the game does not see L3, R3, R1 or Y on that controller
 * (xinput_device.c hide_hotkeys), so a shortcut no longer reaches it. */
extern "C" void doa3_ui_toggle(void);
WORD g_hotkey_prev[XBOX_HOST_CONTROLLERS];
void MenuToMain();
void PollControllerHotkeys()
{
    /* 1.0.4: Escape or L3 + R3 held for 3 seconds goes to the main list
     * (the press itself has already opened the menu or gone back a
     * screen). Nothing happens if the press closed the menu. */
    static ULONGLONG s_hold_since;
    static bool s_hold_done;
    bool holding = false;
    HWND hwnd = d3d8_GetHWND();
    if (!hwnd || !doa3_window_foreground(hwnd) || g_listening >= 0 || g_screenshot_listening) {   /* rollback.449 */
        memset(g_hotkey_prev, 0, sizeof g_hotkey_prev);
        s_hold_since = 0;
        return;
    }
    if (GetAsyncKeyState(VK_ESCAPE) & 0x8000) holding = true;
    DWORD mask = xbox_InputPhysicalMask();
    for (int slot = 0; slot < XBOX_HOST_CONTROLLERS; ++slot) {
        XINPUT_STATE st;
        if (!(mask & (1u << slot)) || xbox_InputReadPhysical(slot, &st) != ERROR_SUCCESS) {
            g_hotkey_prev[slot] = 0;
            continue;
        }
        WORD now = st.Gamepad.wButtons, before = g_hotkey_prev[slot];
        g_hotkey_prev[slot] = now;
        auto held = [](WORD b, WORD combo) { return (b & combo) == combo; };
        auto fired = [&](WORD combo) { return held(now, combo) && !held(before, combo); };
        const WORD L3 = XINPUT_GAMEPAD_LEFT_THUMB, R3 = XINPUT_GAMEPAD_RIGHT_THUMB;
        const WORD L1 = XINPUT_GAMEPAD_LEFT_SHOULDER, R1 = XINPUT_GAMEPAD_RIGHT_SHOULDER;
        if (held(now, L3 | R3)) holding = true;
        if (fired(L3 | R3)) { doa3_ui_toggle(); continue; }
        if (fired(L3 | R1)) { d3d8_screenshot_request(); continue; }
        if (fired(L3 | XINPUT_GAMEPAD_Y)) { TogglePerformanceOverlay(); continue; }
        /* DOA5/6-style Sparring Move Info controls (while ESC menu is closed):
         * R3 alone locks/unlocks the pane (triggered on release without L3 so
         * the L3+R3 ESC-menu chord never accidentally toggles it); while
         * unlocked, Left/Right switches pages 1/3..3/3 of the selected side. */
        static bool s_r3_down[XBOX_HOST_CONTROLLERS];
        static bool s_r3_had_l3[XBOX_HOST_CONTROLLERS];
        static int  s_stick_lr_prev[XBOX_HOST_CONTROLLERS];
        if (!g_visible && (combat_debug_flags() & COMBAT_FRAMES) && CombatMoveHudHasPages()) {
            if (now & R3) {
                if (!s_r3_down[slot]) { s_r3_down[slot] = true; s_r3_had_l3[slot] = (now & L3) != 0; }
                else if (now & L3) s_r3_had_l3[slot] = true;
            } else if (s_r3_down[slot]) {
                bool had_l3 = s_r3_had_l3[slot];
                s_r3_down[slot] = false;
                s_r3_had_l3[slot] = false;
                if (!had_l3) CombatMoveHudToggleLock();
            }
            int stick_lr = st.Gamepad.sThumbLX < -16000 ? -1 : st.Gamepad.sThumbLX > 16000 ? 1 : 0;
            int prev_lr = s_stick_lr_prev[slot];
            s_stick_lr_prev[slot] = stick_lr;
            if (CombatMoveHudUnlocked()) {
                if (fired(XINPUT_GAMEPAD_DPAD_LEFT) || (stick_lr < 0 && prev_lr >= 0))
                    CombatMoveHudStepPage(-1);
                else if (fired(XINPUT_GAMEPAD_DPAD_RIGHT) || (stick_lr > 0 && prev_lr <= 0))
                    CombatMoveHudStepPage(+1);
            }
        } else {
            s_r3_down[slot] = false;
            s_r3_had_l3[slot] = false;
            s_stick_lr_prev[slot] = 0;
        }
    }
    if (!holding) { s_hold_since = 0; s_hold_done = false; return; }
    ULONGLONG t = GetTickCount64();
    if (!s_hold_since) s_hold_since = t;
    else if (!s_hold_done && t - s_hold_since >= 3000) {
        s_hold_done = true;
        if (g_visible && g_screen != SCR_MAIN) MenuToMain();
    }
}

/* 2.0.1.36 (Matt): the notices, after BUTTERPOP's Futuristic theme with its
 * progress meter: a dark gradient box glowing at its edge in the notice's
 * color (success green, error red, warning white, info blue), the text
 * (2.0.1.38, Matt: no icon), and a bar that starts full and drains left to right over the
 * notice's time. They slide up and fade in, and fade out at the end.
 *
 * Room notices (the host's: joined, ready, left) at the bottom center; the
 * others (a public room made while offline, screenshots) at the bottom
 * right; over the menu too. 2.0.1.37 (Matt): one at a time a place, the
 * others waiting their turn in order (up to 6 a place; when full, the
 * oldest waiting one goes). A notice's sound plays when it shows.
 * Replaces 1.0.2's screenshot notice and rollback.244's lobby one. */
enum { TOAST_SUCCESS = 0, TOAST_ERROR, TOAST_WARNING, TOAST_INFO };
enum { TOAST_CENTER = 0, TOAST_RIGHT, TOAST_TOP_CENTER, TOAST_PLACES };
struct Toast {
    char text[200];
    int sev, place;
    ULONGLONG born, dur;   /* born 0: waiting its turn */
    bool sound;            /* the coin, when it shows */
    bool over_menu;        /* 2.0.1.42: also while the menu is up (a joiner's errors) */
    bool live;             /* 2.0.1.42: a banner's: shows while the banner lasts, no meter */
};
static const ULONGLONG kToastLive = 1ull << 40;   /* a live notice's time: until its banner goes */
static const int kToastQueue = 6;   /* a place, the one showing too */
static Toast g_toasts[kToastQueue * TOAST_PLACES];   /* in order of arrival */
static int g_toast_n;

static void PushToast(int place, int sev, const char *text, ULONGLONG dur = 5000, bool sound = false,
                      bool over_menu = false, bool live = false)
{
    int same = 0, waiting = -1;
    for (int i = 0; i < g_toast_n; ++i)
        if (g_toasts[i].place == place) { ++same; if (waiting < 0 && !g_toasts[i].born) waiting = i; }
    if (same >= kToastQueue && waiting >= 0) {   /* full: the oldest waiting one makes room */
        memmove(&g_toasts[waiting], &g_toasts[waiting + 1], sizeof(Toast) * (size_t)(g_toast_n - waiting - 1));
        --g_toast_n;
    }
    if (g_toast_n >= (int)(sizeof g_toasts / sizeof g_toasts[0])) return;
    Toast &t = g_toasts[g_toast_n++];
    _snprintf_s(t.text, sizeof t.text, _TRUNCATE, "%s", text);
    t.sev = sev;
    t.place = place;
    t.born = 0;
    t.dur = dur;
    t.sound = sound;
    t.over_menu = over_menu;
    t.live = live;
}
static void ToastRemove(int i)
{
    memmove(&g_toasts[i], &g_toasts[i + 1], sizeof(Toast) * (size_t)(g_toast_n - i - 1));
    --g_toast_n;
}

/* 2.0.1.40 (Matt): one Ready notice a player until the host has looked at
 * the Room screen again (Ready / Unready over and over is not news): the
 * players (their lobby key, else the notice's text) shown since */
static std::vector<uint32_t> g_ready_shown;
static void ReadyNoticesReset() { g_ready_shown.clear(); }

/* what happened since the last frame, then the notices whose time is up go.
 * 2.0.1.40 (Matt): none while the menu is up (what arrives then is dropped,
 * and the ones waiting go when it opens). 2.0.1.42 (Matt): but a joiner's
 * errors (could not join, the room closed) show over it; and a banner's
 * notice waits while it is up, shown again once it closes if still on */
static int g_shot_seen = -1;
static void PollToasts()
{
    char b[128];
    int kind = 0, ok = 0;
    uint32_t key = 0;
    const bool menu = g_visible;
    int n = d3d8_screenshot_finished(&ok);
    if (g_shot_seen < 0) g_shot_seen = n;   /* nothing from before the first check */
    if (n != g_shot_seen) {
        g_shot_seen = n;
        PushToast(TOAST_RIGHT, ok ? TOAST_INFO : TOAST_ERROR,   /* 2.0.1.42 (Matt): information */
                  ok ? "Screenshot saved to the Screenshots folder."
                     : "Screenshot failed (check disk space and folder permissions).",
                  ok ? 2000 : 5000);   /* 2.1.0.46 (Matt): a saved one 2 s (2.1.0.45: 1 s); 2.1.0.47: a failed one 5 s, as the errors */
    }
    while (netplay_take_toast(b, sizeof b, &kind, &key)) {   /* the host's room */
        /* 2.0.1.39 (Matt): left a warning (was an error); 3 s.
         * 2.0.1.40 (Matt): the coin on Ready (was Joined), once a player */
        if (kind == NPL_TOAST_FAIL) {   /* 2.0.1.42: a joiner's error, over the menu too */
            PushToast(TOAST_CENTER, TOAST_ERROR, b, 5000, false, true);
            continue;
        }
        if (menu) continue;
        if (kind == NPL_TOAST_READY) {
            uint32_t id = key;
            if (!id) { id = 2166136261u; for (const char *c = b; *c; ++c) id = (id ^ (uint8_t)*c) * 16777619u; }
            if (std::find(g_ready_shown.begin(), g_ready_shown.end(), id) != g_ready_shown.end()) continue;
            g_ready_shown.push_back(id);
        }
        int sev = kind == NPL_TOAST_READY ? TOAST_SUCCESS : kind == NPL_TOAST_KICKED ? TOAST_ERROR :
                  kind == NPL_TOAST_JOINED || kind == NPL_TOAST_LEFT ? TOAST_WARNING : TOAST_INFO;
        PushToast(TOAST_CENTER, sev, b, 3000, kind == NPL_TOAST_READY);
    }
    /* 2.0.1.40 (Matt): the host removed this game, with the menu closed (with
     * it open, the Online screen says so, rollback.333) */
    if (!menu && netplay_take_kicked())
        PushToast(TOAST_CENTER, TOAST_ERROR, "You were kicked from the room.", 5000);
    if (doa2u_take_notice(b, sizeof b))   /* rollback.393: a DOA2U test file loaded (DOA3_DOA2U_DEV) */
        PushToast(TOAST_RIGHT, TOAST_INFO, b);
    {   /* Newer release available: top-center info alert with chime. */
        static bool s_update_toasted;
        if (!s_update_toasted && update_check_state() == 3) {
            if (menu && g_screen == SCR_GAME) {
                s_update_toasted = true;
            } else if (!menu) {
                s_update_toasted = true;
                _snprintf_s(b, sizeof b, _TRUNCATE, "New update %s can be installed from the GAME menu.",
                            update_check_latest());
                PushToast(TOAST_TOP_CENTER, TOAST_INFO, b, 8000, true);
            }
        }
    }
    {   /* offline: someone made a public room of a version this game has (server 6).
         * 2.1.0.48 (Matt): every one, queued (was the first in 15 s); the server's
         * announce_gap_seconds keeps one player from flooding them */
        lobby_room_new r;
        while (lobby_take_room_new(&r)) {
            npl_status nl;
            netplay_get(&nl);
            if (menu || !netplay_notifications() || nl.state != NPL_OFFLINE ||
                (netboot_active() && !netboot_is_replay_viewer())) continue;   /* 2.0.1.43: a saved replay is offline */
            if (!(r.variant == LOBBY_VARIANT_31 || (r.variant == LOBBY_VARIANT_3PP && doa3pp_installed()))) continue;
            _snprintf_s(b, sizeof b, _TRUNCATE, "%s has created a %s room.", r.name[0] ? r.name : "Someone",
                        r.type < LOBBY_TYPES ? lobby_type_names[r.type] : "new");
            PushToast(TOAST_RIGHT, TOAST_INFO, b, 5000, true);
        }
    }
    ULONGLONG now = GetTickCount64();
    {   /* 2.0.1.42 (Matt): the banner (netplay_banner: waiting, a match over, out
         * of sync, spectating, ...) as a live notice at the bottom center, the
         * old box at the top gone; a new text ends the one before */
        char bt[200];
        int bs = NPL_SEV_INFO, live = -1;
        bool has = netplay_banner_ex(bt, sizeof bt, &bs) != 0;
        for (int i = 0; i < g_toast_n; ++i) if (g_toasts[i].live) { live = i; break; }
        if (live >= 0 && (!has || strncmp(g_toasts[live].text, bt, sizeof g_toasts[0].text - 1) != 0)) {
            Toast &t = g_toasts[live];
            if (t.born && !menu) { t.dur = now - t.born + 300; t.live = false; }   /* fades out */
            else ToastRemove(live);
            live = -1;
        }
        if (has && live < 0) PushToast(TOAST_CENTER, bs, bt, kToastLive, false, false, true);   /* NPL_SEV_* = TOAST_* */
    }
    if (menu) {   /* only the ones for over the menu; a banner's waits */
        int w = 0;
        for (int i = 0; i < g_toast_n; ++i) {
            if (g_toasts[i].live) g_toasts[i].born = 0;
            if (g_toasts[i].over_menu || g_toasts[i].live) g_toasts[w++] = g_toasts[i];
        }
        g_toast_n = w;
    }
    int w = 0;
    for (int i = 0; i < g_toast_n; ++i)
        if (!g_toasts[i].born || now - g_toasts[i].born < g_toasts[i].dur) g_toasts[w++] = g_toasts[i];
    g_toast_n = w;
    for (int place = 0; place < TOAST_PLACES; ++place) {   /* the next one's turn; a banner's first */
        int next = -1;
        bool showing = false;
        for (int i = 0; i < g_toast_n && !showing; ++i) {
            const Toast &t = g_toasts[i];
            if (t.place != place) continue;
            if (t.born) showing = true;
            else if (!menu || t.over_menu) {
                if (next < 0 || (t.live && !g_toasts[next].live)) next = i;
            }
        }
        if (showing || next < 0) continue;
        g_toasts[next].born = now;
        if (g_toasts[next].sound) ui_sound_coin();
    }
}
bool ToastsPending()
{
    PollToasts();
    return g_toast_n > 0;
}

extern bool g_net_hud;
void DrawToasts()
{
    PollToasts();
    if (!g_toast_n) return;
    static const struct { int r, g, b; float a; } kSev[4] = {
        { 46, 204, 113, 1.0f }, { 231, 76, 60, 1.0f }, { 255, 255, 255, 0.8f }, { 52, 152, 219, 1.0f } };
    const ImGuiViewport *vp = ImGui::GetMainViewport();
    float s = vp->Size.y / 720.0f;
    if (s < 0.6f) s = 0.6f;
    ImFont *font = nullptr;
    pm::Fonts(nullptr, nullptr, &font, nullptr);   /* Poppins Medium */
    if (!font) font = ImGui::GetFont();
    const float fs = 17.0f * s, pad = 16.0f * s, R = 8.0f * s, bar = 3.0f * s;
    const float wrap = 440.0f * s;
    /* over the hints when the menu is up, and over the netplay bar */
    const float lift = (g_visible ? 64.0f * s : 24.0f * s) + (netboot_active() && g_net_hud ? ImGui::GetFontSize() * 2.6f : 0.0f);
    ImDrawList *dl = ImGui::GetForegroundDrawList();
    ULONGLONG now = GetTickCount64();
    for (int place = 0; place < TOAST_PLACES; ++place) {
        for (int i = 0; i < g_toast_n; ++i) {
            const Toast &t = g_toasts[i];
            if (t.place != place || !t.born || (g_visible && !t.over_menu)) continue;   /* the one showing there */
            const float age = (float)(now - t.born), left = (float)(t.dur - (now - t.born));
            float in = age / 300.0f, out = left / 300.0f;
            if (in > 1.0f) in = 1.0f;
            if (out > 1.0f) out = 1.0f;
            if (out < 0.0f) out = 0.0f;
            const float in_e = 1.0f - (1.0f - in) * (1.0f - in);   /* ease out */
            const float alpha = in_e < out ? in_e : out;
            ImVec2 ts = font->CalcTextSizeA(fs, FLT_MAX, wrap, t.text);
            float w = pad + ts.x + pad + 4.0f * s, h = pad + (ts.y > 26.0f * s ? ts.y : 26.0f * s) + pad;
            if (w < 280.0f * s) w = 280.0f * s;
            const bool is_top = place == TOAST_TOP_CENTER;
            const bool is_center = place == TOAST_CENTER || is_top;
            const float top = is_top ? vp->Pos.y + 24.0f * s : vp->Pos.y + vp->Size.y - lift - h;
            const float x = is_center ? vp->Pos.x + (vp->Size.x - w) * 0.5f : vp->Pos.x + vp->Size.x - 24.0f * s - w;
            const float y = is_top ? top - (1.0f - in_e) * 16.0f * s - (1.0f - out) * 8.0f * s
                                   : top + (1.0f - in_e) * 16.0f * s + (1.0f - out) * 8.0f * s;
            const ImVec2 a(x, y), b(x + w, y + h);
            const auto &sc = kSev[t.sev & 3];
            auto sev_col = [&](float f) { return IM_COL32(sc.r, sc.g, sc.b, (int)(255.0f * sc.a * f * alpha)); };
            /* a soft shadow under it, the 3 px glow in its color at the edge */
            for (int k = 3; k >= 1; --k)
                dl->AddRectFilled(ImVec2(a.x - k * 2.0f * s, a.y - k * 2.0f * s + 4.0f * s),
                                  ImVec2(b.x + k * 2.0f * s, b.y + k * 2.0f * s + 4.0f * s),
                                  IM_COL32(0, 0, 0, (int)(28 * alpha)), R + k * 2.0f * s);
            static const float kGlow[3] = { 0.45f, 0.25f, 0.12f };
            for (int k = 3; k >= 1; --k)
                dl->AddRect(ImVec2(a.x - k * s, a.y - k * s), ImVec2(b.x + k * s, b.y + k * s), sev_col(kGlow[k - 1]),
                            R + k * s, 0, 1.5f * s);
            /* the box: #17202A to #283747 at 135 degrees, 95%, a faint white ring inside */
            int v0 = dl->VtxBuffer.Size;
            dl->AddRectFilled(a, b, IM_COL32(255, 255, 255, (int)(242 * alpha)), R);
            ImGui::ShadeVertsLinearColorGradientKeepAlpha(dl, v0, dl->VtxBuffer.Size, a, b,
                                                          IM_COL32(0x17, 0x20, 0x2A, 255), IM_COL32(0x28, 0x37, 0x47, 255));
            dl->AddRect(ImVec2(a.x + 0.5f, a.y + 0.5f), ImVec2(b.x - 0.5f, b.y - 0.5f), IM_COL32(255, 255, 255, (int)(26 * alpha)), R, 0, 1.0f * s);
            {   /* 2.0.1.39 (Matt): a room notice's text centered, line by line */
                const ImU32 tc = IM_COL32(0xEC, 0xF0, 0xF1, (int)(255 * alpha));
                float ty = a.y + (h - ts.y) * 0.5f - bar * 0.5f;
                if (!is_center) dl->AddText(font, fs, ImVec2(a.x + pad, ty), tc, t.text, nullptr, wrap);
                else for (const char *p = t.text, *end = t.text + strlen(t.text); p < end;) {
                    const char *e = font->CalcWordWrapPosition(fs, p, end, wrap);
                    if (e == p) e = p + 1;
                    float lw = font->CalcTextSizeA(fs, FLT_MAX, 0.0f, p, e).x;
                    dl->AddText(font, fs, ImVec2(a.x + (w - lw) * 0.5f, ty), tc, p, e);
                    ty += fs;
                    p = e;
                    while (p < end && (*p == ' ' || *p == '\n')) ++p;
                }
            }
            /* the meter: full at first, its left end moving right as the time runs out;
             * 2.0.1.39 (Matt): a room notice's shrinks toward the middle from both ends */
            float frac = t.live ? 1.0f : left / (float)t.dur;
            if (frac < 0.0f) frac = 0.0f;
            const float bx0 = a.x + R, bx1 = b.x - R, gone = (bx1 - bx0) * (1.0f - frac);
            const float m0 = place == TOAST_CENTER ? bx0 + gone * 0.5f : bx0 + gone;
            const float m1 = place == TOAST_CENTER ? bx1 - gone * 0.5f : bx1;
            if (m1 > m0 && !t.live)   /* 2.0.1.42: a banner's lasts as long as it does */
                dl->AddRectFilled(ImVec2(m0, b.y - bar - 2.0f * s), ImVec2(m1, b.y - 2.0f * s), sev_col(1.0f), bar * 0.5f);
        }
    }
}

/* ── Online section ───────────────────────────────────────────────────────*/

/* Online play has something to show over the game (a wait, a disconnect, a
 * desync) even when the menu is closed. */
bool NetplayBannerPending()
{
    char b[8];
    return netplay_banner(b, sizeof(b)) != 0;
}

/* rollback.95: the connection bar along the bottom of the screen during
 * netplay (like the VF3 recomp's): status, ping, input delay, rollback
 * frames (0 until rollback is in), recent waits and the memory checks. */
bool g_net_hud = true;
static void HudPill(ImDrawList *dl, ImVec2 &at, float h, const char *label, const char *value, ImU32 value_col)
{
    ImFont *f = ImGui::GetFont();
    float fs = ImGui::GetFontSize();
    float fs_small = fs * 0.72f, pad = h * 0.45f, gap = label && label[0] ? h * 0.35f : 0.0f;
    ImVec2 lw = label && label[0] ? f->CalcTextSizeA(fs_small, FLT_MAX, 0, label) : ImVec2(0, 0);
    ImVec2 vw = f->CalcTextSizeA(fs, FLT_MAX, 0, value);
    float w = pad * 2 + lw.x + gap + vw.x;
    dl->AddRectFilled(at, ImVec2(at.x + w, at.y + h), IM_COL32(14, 18, 44, 225), h * 0.3f);
    dl->AddRect(at, ImVec2(at.x + w, at.y + h), IM_COL32(60, 70, 130, 255), h * 0.3f);
    if (lw.x > 0) dl->AddText(f, fs_small, ImVec2(at.x + pad, at.y + (h - fs_small) * 0.5f), IM_COL32(140, 150, 190, 255), label);
    dl->AddText(f, fs, ImVec2(at.x + pad + lw.x + gap, at.y + (h - fs) * 0.5f), value_col, value);
    at.x += w + h * 0.25f;
}
static float HudPillWidth(float h, const char *label, const char *value)
{
    ImFont *f = ImGui::GetFont();
    float fs = ImGui::GetFontSize(), fs_small = fs * 0.72f, pad = h * 0.45f, gap = label && label[0] ? h * 0.35f : 0.0f;
    float lw = label && label[0] ? f->CalcTextSizeA(fs_small, FLT_MAX, 0, label).x : 0.0f;
    return pad * 2 + lw + gap + f->CalcTextSizeA(fs, FLT_MAX, 0, value).x + h * 0.25f;
}
void DrawNetplayHud()
{
    netboot_hud_info hi;
    netboot_hud(&hi);
    if (!hi.active || !g_net_hud) return;
    char when[32];
    /* rollback.133: the game time from boot (frames / 60) and the frame:
     * the same moment on both sides and in a replay of the session, so a
     * moment can be named exactly (Matt) */
    snprintf(when, sizeof when, "%u:%02u  #%u", hi.frame / 3600u, (hi.frame / 60u) % 60u, hi.frame);
    const ImGuiViewport *vp = ImGui::GetMainViewport();
    float h = ImGui::GetFontSize() * 1.45f;
    ImDrawList *dl = ImGui::GetForegroundDrawList();
    const bool spectator = netboot_is_spectator() != 0, replay = netboot_is_replay() != 0;
    if (spectator || replay) {
        const char *mode = spectator ? "WATCHING" : "REPLAY";
        const bool ended = netboot_view_ended() != 0 || (spectator && hi.gone);
        const bool paused = netboot_view_paused() != 0;
        const bool ff = netboot_view_ff() != 0;
        const char *vstate = ended ? "ENDED" : paused ? "PAUSED" : ff ? "FAST FORWARD" :
                             (spectator && hi.stalling) ? "BUFFERING" : spectator ? "LIVE" : "PLAYING";
        ImU32 vcol = (ended || paused || (spectator && hi.stalling)) ? IM_COL32(255, 205, 90, 255) :
                     ff ? IM_COL32(130, 196, 255, 255) : IM_COL32(130, 225, 130, 255);
        float total = HudPillWidth(h, "", mode) + HudPillWidth(h, "TIME", when) + HudPillWidth(h, "", vstate);
        ImVec2 at(vp->Pos.x + (vp->Size.x - total) * 0.5f, vp->Pos.y + vp->Size.y - h - h * 0.35f);
        HudPill(dl, at, h, "", mode, IM_COL32(230, 232, 245, 255));
        HudPill(dl, at, h, "TIME", when, IM_COL32(230, 232, 245, 255));
        HudPill(dl, at, h, "", vstate, vcol);
        return;
    }
    char who[80], ping[16], delay[16], ahead[16], rb[16], wait[24], sync[32];
    const char *state = hi.gone ? "DISCONNECTED" : hi.stalling ? "WAITING" : "DIRECT";
    ImU32 state_col = hi.gone ? IM_COL32(255, 110, 100, 255) : hi.stalling ? IM_COL32(255, 205, 90, 255)
                                                                          : IM_COL32(130, 225, 130, 255);
    snprintf(who, sizeof who, "%s", hi.host ? "HOST" : "CLIENT");   /* which side this game is */
    if (hi.ping_ms >= 0) snprintf(ping, sizeof ping, "%d", hi.ping_ms); else snprintf(ping, sizeof ping, "-");
    /* rollback.192: yours / theirs (each player picks their own for the
     * fights), and this game's average lead over the other */
    if (hi.peer_delay >= 0) snprintf(delay, sizeof delay, "%d / %d", hi.delay, hi.peer_delay);
    else snprintf(delay, sizeof delay, "%d", hi.delay);
    {   float a = hi.ahead;
        if (a > -0.05f && a < 0.05f) a = 0.0f;
        snprintf(ahead, sizeof ahead, "%+.1f", a); }
    snprintf(rb, sizeof rb, "%d", hi.rollback);
    snprintf(wait, sizeof wait, "%u", hi.waits_recent);
    if (hi.desync) snprintf(sync, sizeof sync, "OUT @%u", hi.desync_frame);
    else snprintf(sync, sizeof sync, "OK %u", hi.hash_ok);
    float total = HudPillWidth(h, "", who) + HudPillWidth(h, "PING", ping) + HudPillWidth(h, "DELAY", delay) +
                  HudPillWidth(h, "AHEAD", ahead) + HudPillWidth(h, "RB", rb) + HudPillWidth(h, "WAITS", wait) + HudPillWidth(h, "SYNC", sync) +
                  HudPillWidth(h, "TIME", when) + HudPillWidth(h, "", state);
    ImVec2 at(vp->Pos.x + (vp->Size.x - total) * 0.5f, vp->Pos.y + vp->Size.y - h - h * 0.35f);
    HudPill(dl, at, h, "", who, IM_COL32(230, 232, 245, 255));
    HudPill(dl, at, h, "PING", ping, IM_COL32(230, 232, 245, 255));
    HudPill(dl, at, h, "DELAY", delay, IM_COL32(230, 232, 245, 255));
    HudPill(dl, at, h, "AHEAD", ahead, (hi.ahead >= 1.0f || hi.ahead <= -1.0f) ? IM_COL32(255, 205, 90, 255)
                                                                               : IM_COL32(230, 232, 245, 255));
    HudPill(dl, at, h, "RB", rb, IM_COL32(230, 232, 245, 255));
    HudPill(dl, at, h, "WAITS", wait, hi.waits_recent > 30 ? IM_COL32(255, 205, 90, 255) : IM_COL32(230, 232, 245, 255));
    HudPill(dl, at, h, "SYNC", sync, hi.desync ? IM_COL32(255, 110, 100, 255) : IM_COL32(130, 225, 130, 255));
    HudPill(dl, at, h, "TIME", when, IM_COL32(230, 232, 245, 255));
    HudPill(dl, at, h, "", state, state_col);
}

/* rollback.427 (Matt): in netplay, for the players, spectators and replays,
 * each player's name over the life bar of the side they drive (the bars'
 * left and right, not where the fighters stand): the guest port of the
 * side's fighter on point (training_side_port) is that player's number.
 * Placed by the HUD's own layout: the bars run from 6.8% to 93.2% of the
 * HUD width (the centered 16:9 area at 21:9 and 32:9) with their tops at
 * about 6% of the height, at 4:3 and 16:9 alike. */
extern "C" int doa3_select_slot_port(int slot);   /* rollback.429 */
extern "C" int doa3_select_is_tag(void);
/* rollback.457 (Matt): the name tags in the game's own italic, from the
 * player's loadfile.afs: sprite.xpr #0x18 (entry 69), textures 6 (A-Z a-c
 * d-u) and 7 (v-z 0-9 punctuation), 128x128 A8. Cells are 20 texels tall,
 * baseline 15 texels down, capitals 13 tall. Coordinates measured from the
 * textures (texel columns x0..x1 of each letter). In a fight the tag was
 * drawn at the alpha the game draws the fighters' names with (0x66);
 * 2.1.0.70 (Matt) raised it to 0x99 to be easier to read. On Character
 * Select it is opaque. The ImGui font is the fallback when the
 * textures are not there. */
struct NameGlyph { char c; unsigned char tex, x0, x1, row; };
static const NameGlyph kNameGlyphs[] = {
    { 'A', 0, 1, 15, 0 },
    { 'B', 0, 17, 31, 0 },
    { 'C', 0, 33, 47, 0 },
    { 'D', 0, 49, 63, 0 },
    { 'E', 0, 65, 79, 0 },
    { 'F', 0, 81, 94, 0 },
    { 'G', 0, 96, 110, 0 },
    { 'H', 0, 1, 17, 1 },
    { 'I', 0, 19, 26, 1 },
    { 'J', 0, 28, 41, 1 },
    { 'K', 0, 43, 59, 1 },
    { 'L', 0, 61, 73, 1 },
    { 'M', 0, 75, 93, 1 },
    { 'N', 0, 95, 110, 1 },
    { 'O', 0, 112, 126, 1 },
    { 'P', 0, 1, 14, 2 },
    { 'Q', 0, 16, 30, 2 },
    { 'R', 0, 32, 47, 2 },
    { 'S', 0, 49, 62, 2 },
    { 'T', 0, 64, 78, 2 },
    { 'U', 0, 80, 94, 2 },
    { 'V', 0, 96, 111, 2 },
    { 'W', 0, 1, 20, 3 },
    { 'X', 0, 22, 39, 3 },
    { 'Y', 0, 41, 55, 3 },
    { 'Z', 0, 57, 71, 3 },
    { 'a', 0, 73, 85, 3 },
    { 'b', 0, 87, 99, 3 },
    { 'c', 0, 101, 113, 3 },
    { 'd', 0, 1, 14, 4 },
    { 'e', 0, 16, 28, 4 },
    { 'f', 0, 30, 40, 4 },
    { 'g', 0, 42, 54, 4 },
    { 'h', 0, 56, 68, 4 },
    { 'i', 0, 70, 77, 4 },
    { 'j', 0, 79, 90, 4 },
    { 'k', 0, 92, 105, 4 },
    { 'l', 0, 107, 114, 4 },
    { 'm', 0, 1, 19, 5 },
    { 'n', 0, 21, 33, 5 },
    { 'o', 0, 35, 46, 5 },
    { 'p', 0, 48, 60, 5 },
    { 'q', 0, 62, 73, 5 },
    { 'r', 0, 75, 85, 5 },
    { 's', 0, 87, 98, 5 },
    { 't', 0, 100, 109, 5 },
    { 'u', 0, 111, 123, 5 },
    { 'v', 1, 1, 12, 0 },
    { 'w', 1, 14, 31, 0 },
    { 'x', 1, 33, 46, 0 },
    { 'y', 1, 48, 60, 0 },
    { 'z', 1, 62, 72, 0 },
    { '0', 1, 74, 85, 0 },
    { '1', 1, 87, 95, 0 },
    { '2', 1, 97, 109, 0 },
    { '3', 1, 111, 122, 0 },
    { '4', 1, 1, 14, 1 },
    { '5', 1, 16, 28, 1 },
    { '6', 1, 30, 42, 1 },
    { '7', 1, 44, 56, 1 },
    { '8', 1, 58, 69, 1 },
    { '9', 1, 71, 82, 1 },
    { ',', 1, 84, 90, 1 },
    { '.', 1, 92, 97, 1 },
    { ':', 1, 1, 7, 2 },
    { '\'', 1, 9, 14, 2 },
    { '"', 1, 16, 26, 2 },
    { '!', 1, 28, 35, 2 },
    { '?', 1, 37, 47, 2 },
    { '+', 1, 49, 58, 2 },
    { '-', 1, 60, 66, 2 },
    { '*', 1, 68, 78, 2 },
    { '/', 1, 80, 87, 2 },
    { '=', 1, 89, 98, 2 },
    { '_', 1, 100, 110, 2 },
    { '(', 1, 112, 119, 2 }
};
static const NameGlyph *NameGlyphOf(char c)
{
    for (const NameGlyph &g : kNameGlyphs) if (g.c == c) return &g;
    return nullptr;
}
static void NameTag(ImDrawList *dl, ImFont *f, float fs, float x, float bottom, bool right, const char *name, int alpha = 255,
                    float max_w = 0.0f)
{
    UiSprite t6 = ui_sprite_outlined(69, 6, 128, 128, 1), t7 = ui_sprite_outlined(69, 7, 128, 128, 1);
    if (t6.id && t7.id) {
        /* screen px per texel: capitals 56% of the old font size on Character
         * Select (rollback.458, Matt: 70% let 12 Ws overlap the next panel on
         * Tag's select), 70% in a fight */
        float s = fs * (alpha < 255 ? 0.70f : 0.56f) / 13.0f;   /* rollback.460: the fight's tags at rb457's size */
        const float adv_gap = 1.0f, space = 5.0f;
        float wtex = 0.0f;
        for (const char *p = name; *p; ++p) {
            const NameGlyph *g = NameGlyphOf(*p);
            if (!g && *p != ' ') g = NameGlyphOf('?');
            wtex += g ? (float)(g->x1 - g->x0) + adv_gap : space;
        }
        if (wtex > adv_gap) wtex -= adv_gap;
        if (max_w > 0.0f && wtex * s > max_w) s = max_w / wtex;   /* rollback.458: kept inside its panel */
        float pen = right ? x - wtex * s : x;
        float base = std::floor(bottom);
        ImU32 col = IM_COL32(255, 255, 255, alpha);
        for (const char *p = name; *p; ++p) {
            const NameGlyph *g = NameGlyphOf(*p);
            if (!g && *p != ' ') g = NameGlyphOf('?');
            if (!g) { pen += space * s; continue; }
            /* one texel either side for the baked outline */
            float u0 = (float)(g->x0 - 1), u1 = (float)(g->x1 + 1);
            float v0 = (float)(g->row * 20), v1 = v0 + 20.0f;
            ImVec2 a(std::floor(pen - s), base - 15.0f * s), b(a.x + (u1 - u0) * s, base + 5.0f * s);
            dl->AddImage(g->tex ? t7.id : t6.id, a, b, ImVec2(u0 / 128.0f, v0 / 128.0f), ImVec2(u1 / 128.0f, v1 / 128.0f), col);
            pen += ((float)(g->x1 - g->x0) + adv_gap) * s;
        }
        return;
    }
    ImVec2 ts = f->CalcTextSizeA(fs, FLT_MAX, 0, name);
    if (right) x -= ts.x;
    ImVec2 at(std::floor(x), std::floor(bottom - ts.y));
    /* rollback.430 (Matt): a 2-pixel outline, every offset within 2 px */
    for (int dy = -2; dy <= 2; ++dy)
        for (int dx = -2; dx <= 2; ++dx)
            if ((dx || dy) && dx * dx + dy * dy <= 5)
                dl->AddText(f, fs, ImVec2(at.x + (float)dx, at.y + (float)dy), IM_COL32(0, 0, 0, 220 * alpha / 255), name);
    dl->AddText(f, fs, at, IM_COL32(245, 245, 250, alpha), name);
}
/* rollback.430: DOA3_NAME_TAG_TEST=1 (DOA3_NAME_TAG_TEST.bat) shows 12 Ws (16 before rollback.442, 13 before rollback.444) on
 * every tag, offline too, to see the longest name */
static int NameTagTest()
{
    static int s_t = -1;
    if (s_t < 0) { const char *v = getenv("DOA3_NAME_TAG_TEST"); s_t = v && *v && strcmp(v, "0") ? 1 : 0; }
    return s_t;
}
/* rollback.458: the name tags draw over the game with the menu closed (the
 * frame used to be skipped then unless the netplay HUD was on) */
static bool NameTagsPending() { return netboot_active() || NameTagTest(); }
static const char *TagName(int port)
{
    if (NameTagTest()) return "WWWWWWWWWWWW";   /* rollback.444: the longest name, 12 */
    return port >= 0 ? netboot_player_name(port) : "";
}
static void DrawNetplayNames()
{
    if ((!netboot_active() && !NameTagTest()) || debug_hide_ui_get()) return;
    int sel = doa3_select_slot_port(0);
    if (sel != -2) training_fight_reset();
    else if (!training_fight_started()) return;   /* rollback.461: not _live(): its 1-second limit hid the tags in the pause menu */
    else {   /* rollback.460 (Matt): only while the life bars are drawn (GET READY, the fight, KO),
              * not over the intros, the round replays or the winner */
        if (g_doa3_frames_presented - g_doa3_lifebar_frame > 2u) return;
    }
    ImVec2 display = ImGui::GetIO().DisplaySize;
    if (display.x <= 0 || display.y <= 0) return;
    float aspect = video_display_aspect(video_get_aspect());
    float w = display.x, h = display.y;
    if (w / h > aspect) w = h * aspect; else h = w / aspect;
    float ix = std::floor((display.x - w) * 0.5f), iy = std::floor((display.y - h) * 0.5f);
    float hx = 0.0f, hw = w;
    {   float x0, ww;
        video_hud_region(1000u, &x0, &ww);   /* the HUD area as a share of the width */
        hx = w * x0 / 1000.0f; hw = w * ww / 1000.0f; }
    ImFont *f = ImGui::GetFont();
    float fs = h * 0.034f;
    ImDrawList *dl = ImGui::GetForegroundDrawList();
    if (sel != -2 && doa3_select_is_tag()) {
        /* rollback.429 (Matt): Tag's Character Select, a name over each of the
         * four panels (left team: slots 0 and 2, at the panels' top left;
         * right team: slots 1 and 3, at their top right). Panels measured on
         * his 16:9 shot as shares of the HUD width. */
        static const int slot_of[4] = { 0, 2, 1, 3 };
        static const float left[4] = { 0.0621f, 0.2760f, 0.5121f, 0.7267f };
        static const float rite[4] = { 0.2740f, 0.4879f, 0.7239f, 0.9386f };
        for (int pnl = 0; pnl < 4; ++pnl) {
            int port = doa3_select_slot_port(slot_of[pnl]);
            const char *name = TagName(port);
            if (!name || !name[0]) continue;
            bool right = pnl >= 2;
            float x = ix + hx + hw * (right ? rite[pnl] - 0.006f : left[pnl] + 0.006f);
            NameTag(dl, f, fs, x, iy + h * 0.156f, right, name, 255, hw * (rite[pnl] - left[pnl] - 0.012f));
        }
        return;
    }
    for (int side = 0; side < 2; ++side) {
        int port = sel != -2 ? doa3_select_slot_port(side) : training_side_port(side);
        const char *name = NameTagTest() ? TagName(port) : TagName(port < 0 ? -1 : port);
        if (!name || !name[0]) continue;
        NameTag(dl, f, fs, ix + hx + hw * (side == 0 ? 0.072f : 0.928f), iy + h * 0.054f, side != 0, name,
                sel != -2 ? 255 : 0x99);   /* in a fight: 0x66 (the game's names) until 2.1.0.70 */
    }
}

/* 2.0.1.42: no longer drawn: DrawToasts shows the banner as a notice */
void DrawNetplayBanner()
{
    char text[200];
    if (!netplay_banner(text, sizeof(text))) return;
    const ImGuiViewport *vp = ImGui::GetMainViewport();
    ImVec2 size = ImGui::CalcTextSize(text);
    ImGui::SetNextWindowPos(ImVec2(vp->WorkPos.x + vp->WorkSize.x * 0.5f, vp->WorkPos.y + 24.0f),
                            ImGuiCond_Always, ImVec2(0.5f, 0.0f));
    ImGui::SetNextWindowSize(ImVec2(size.x + 32.0f, 0.0f), ImGuiCond_Always);
    ImGui::SetNextWindowBgAlpha(0.75f);
    if (ImGui::Begin("##netplay_banner", nullptr,
                     ImGuiWindowFlags_NoDecoration | ImGuiWindowFlags_NoInputs |
                     ImGuiWindowFlags_NoSavedSettings | ImGuiWindowFlags_NoFocusOnAppearing |
                     ImGuiWindowFlags_NoNav | ImGuiWindowFlags_AlwaysAutoResize)) {
        ImGui::TextUnformatted(text);
    }
    ImGui::End();
}

static int HumanSide()
{
    int port = training_human_port();
    if (port < 0) return -1;
    return training_human_side();
}

void DrawTrainingBanner()
{
    TrainingStatus status;
    training_status(&status);
    if (status.mode==TRAINING_IDLE) return;
    ImGui::SetNextWindowPos(ImVec2(ImGui::GetIO().DisplaySize.x*.5f,12),ImGuiCond_Always,ImVec2(.5f,0));
    ImGui::SetNextWindowBgAlpha(.8f);
    if (ImGui::Begin("##training_recording",nullptr,ImGuiWindowFlags_NoDecoration |
        ImGuiWindowFlags_AlwaysAutoResize | ImGuiWindowFlags_NoInputs | ImGuiWindowFlags_NoSavedSettings))
        ImGui::Text("%s dummy | Slot %d | %.1fs | Escape: stop",
            status.mode==TRAINING_RECORD ? "Recording" : "Playing",status.slot+1,status.frame/60.0f);
    ImGui::End();
}

/* ── List menu screens (1.0.4) ──────────────────────────────────────────
 * Main, Display, Sound, Game and Quit use the list engine (pause_menu.cpp).
 * A screen's settings are saved to doa3_settings.ini when it is left (Back,
 * B, Esc, or closing the menu) if any of them changed. */

const char *const kMenuTitle = "DEAD OR ALIVE 3";
const char *const kMenuVersion = "v" DOA3_VER_STR_UI;

void SetMenuPause(bool on)
{
    if (on && !g_menu_paused && !g_doa3_frame_pause && !netplay_active() && !netboot_active()) {
        InterlockedExchange(&g_doa3_frame_steps, 0);
        InterlockedExchange(&g_doa3_frame_pause, 2);   /* 2: the menu's hold (also over a movie) */
        g_menu_paused = true;
    } else if (!on && g_menu_paused) {
        InterlockedExchange(&g_doa3_frame_pause, 0);
        g_menu_paused = false;
    }
}

/* With the menu's pause on, a held frame is shown as it was drawn, so a new
 * picture shape or resolution would only stretch it. Let the game run two
 * more frames (the second shows the first finished with the new setting,
 * as the render thread works one frame behind) and hold again. */
void MenuPauseRefresh()
{
    if (g_menu_paused && g_doa3_frame_pause == 2) InterlockedExchange(&g_doa3_frame_steps, 2);
}

void SaveScreen(MenuScreen scr)
{
    int ok = 1;
    switch (scr) {
    case SCR_DISPLAY:
        ok = video_settings_save();
        break;
    case SCR_SOUND:
        ok = audio_settings_save();
        break;
    case SCR_CONTROLS: case SCR_PLAYER: case SCR_DEVICE:
        if (!pad_mapping_save(NULL)) { SetStatus("Could not write doa3_input.ini"); return; }
        break;
    case SCR_GAME:
        ok = doa3_log_save();
        ok = update_check_save() && ok;
        ok = dip_save() && ok;
        ok = WritePrivateProfileStringA("General", "PauseInMenu", g_pause_in_menu ? "1" : "0",
                                        doa3_settings_ini_path()) && ok;
        break;
    default:
        return;
    }
    SetStatus(ok ? "Settings saved" : "Could not write doa3_settings.ini");
}

static bool OnlineMenuBack();
static void OnlineResetSubpage();

/* Leave the current screen: a list screen saves and returns to the main
 * list; the main list closes the menu. */
void MenuBack()
{
    if (g_screen == SCR_ONLINE && OnlineMenuBack()) return;
    if (g_screen == SCR_SPARRING && netboot_active()) { g_screen = SCR_ONLINE; return; }   /* 2.0.1.9 */
    /* rollback.256: a netplay game's menu is the Online screen alone (it is
     * put back each frame), so Esc closes it. Before, Esc went "back" to the
     * main list, the Online screen came back the next frame, and only B or
     * L3 + R3 closed the menu (Gulti). */
    if (g_screen == SCR_MAIN || netboot_active()) { doa3_ui_toggle(); return; }
    /* The device list goes back to its player's screen (saving later),
     * a player's screen to Controls, and the other screens to the main
     * list; changes are saved on leaving a screen for its parent. */
    if (g_screen == SCR_DEVICE) { g_screen = SCR_PLAYER; return; }
    if (g_screen == SCR_LOBBY) { g_screen = SCR_ONLINE; return; }     /* rollback.220 */
    if (g_screen_dirty) SaveScreen(g_screen);
    g_screen_dirty = false;
    g_screen = g_screen == SCR_PLAYER ? SCR_CONTROLS : SCR_MAIN;
    if (g_screen == SCR_CONTROLS) g_pm_controls.selected = 3 + g_input_player;   /* its Player row */
    g_listening = -1;
    g_armed = false;
    g_screenshot_listening = false;
}

/* Straight to the main list (the 3-second hold), saving the screen left. */
void MenuToMain()
{
    if (g_screen == SCR_ONLINE) OnlineResetSubpage();
    if (g_screen_dirty) SaveScreen(g_screen);
    g_screen_dirty = false;
    g_screen = SCR_MAIN;
    g_pm_main.Reset();
    g_listening = -1;
    g_armed = false;
    g_screenshot_listening = false;
}

static void GameScreenOnOpen();
void OpenScreen(MenuScreen scr, pm::State &st)
{
    g_screen = scr;
    g_screen_dirty = false;
    if (scr == SCR_SOUND) g_sound_devices_dirty = true;
    if (scr == SCR_ONLINE) OnlineResetSubpage();
    if (scr == SCR_GAME) GameScreenOnOpen();
    st.Reset();
}

static void OnlineDefaultSelection();   /* rollback.249 */
void DrawMainScreen()
{
    pm::Begin(g_pm_main, kMenuTitle, nullptr, true);
    if (g_doa3_folder_write_error) pm::Note(kFolderWarning, IM_COL32(255, 140, 115, 255));
    if (pm::Action("Game", "Pausing, update checks, dip switches and log files."))
        OpenScreen(SCR_GAME, g_pm_game);
    if (pm::Action("Online", netboot_active() ? "Netplay is running: its status."   /* rollback.249: second */
                                              : "Host or join another player; then both games restart into netplay.")) {
        OpenScreen(SCR_ONLINE, g_pm_online);
        OnlineDefaultSelection();
    }
    if (pm::Action("Display", "Window type, picture shape, internal resolution, movie range and the performance overlay."))
        OpenScreen(SCR_DISPLAY, g_pm_display);
    if (pm::Action("Sound", "Master volume, output device, the game's music, effects and voice levels, and streamer mode."))
        OpenScreen(SCR_SOUND, g_pm_sound);
    if (pm::Action("Controls", "Each player's controller, keys and buttons."))
        OpenScreen(SCR_CONTROLS, g_pm_controls);
    if (pm::Action("Photo Mode", "Free camera, hiding the fighters and the game's screens, and screenshots."))
        OpenScreen(SCR_PHOTO, g_pm_photo);
    if (pm::Action("Sparring", training_available()
                   ? "Dummy recording and playback, and move information, for Sparring."
                   : "Dummy recording and playback, and move information. Available in an offline Sparring fight.",
                   training_available() != 0))
        OpenScreen(SCR_SPARRING, g_pm_sparring);
    if (g_debug_tab && pm::Action("Debug", "Fight information, frame advance, vision modes and diagnostics."))
        OpenScreen(SCR_DEBUG, g_pm_debug);
    /* 1.0.4.29: asks on the row itself (red, "< NO >" / "< YES >") rather
     * than on a screen of its own */
    {
        const bool online = netboot_active() || netplay_active();
        if (!online) {
            if (pm::Confirm("Restart", "Are you sure you want to restart?", g_restart_confirm,
                            g_restart_confirm ? "Left / Right picks Yes or No. Progress is kept only as far as the game itself last saved."
                                              : "Restart " DOA3_GAME_TITLE ".")) {
                g_restart_confirm = 0;
                if (g_screen_dirty) { SaveScreen(g_screen); g_screen_dirty = false; }
                int ver = doa3_version_forced() ? doa3_version_running() : doa3_version_setting();
                netboot_restart_as(ver);
            }
        } else {
            g_restart_confirm = 0;
            pm::Action("Restart", "Restart " DOA3_GAME_TITLE ". Unavailable during online play.", false);
        }
    }
    if (pm::Confirm("Quit", "Are you sure you want to quit?", g_quit_confirm,
                    g_quit_confirm ? "Left / Right picks Yes or No. Progress is kept only as far as the game itself last saved."
                                   : "Close " DOA3_GAME_TITLE ".")) {
        g_quit_confirm = 0;
        HWND hwnd = d3d8_GetHWND();
        if (hwnd) PostMessageA(hwnd, WM_CLOSE, 0, 0);
    }
    if (pm::BackPressed()) doa3_ui_toggle();
    pm::End(g_status, kMenuVersion);
}

void DrawDisplayScreen()
{
    static const char *const kWindow[] = { "Windowed", "Borderless fullscreen" };
    static const char *const kScale[]  = { "1x (480p)", "2x (960p)", "3x (1440p)", "4x (1920p)", "5x (2400p)" };
    const char *kAspect[VIDEO_ASPECT_COUNT];
    for (int i = 0; i < VIDEO_ASPECT_COUNT; ++i) kAspect[i] = video_aspect_name(video_aspect_from_menu_index(i));

    pm::Begin(g_pm_display, kMenuTitle, "Display");
    int wm = video_get_window_mode();
    if (pm::Choice("Window type", wm, kWindow, 2,
                   "A normal window, or borderless fullscreen covering the screen the window is on.")) {
        video_set_window_mode(wm);
        MenuPauseRefresh();
        g_screen_dirty = true;
    }
    {   /* rollback.369: which screen; Automatic follows the window */
        static int s_nums[16];
        static char s_labels[17][64];
        static const char *s_names[18];
        int n = video_list_monitors(s_nums, s_labels + 1, 16), cur = video_get_monitor(), idx = 0, cnt;
        strcpy(s_labels[0], "Automatic");
        for (int i = 0; i <= n; ++i) s_names[i] = s_labels[i];
        cnt = n + 1;
        for (int i = 0; i < n; ++i) if (s_nums[i] == cur) idx = i + 1;
        if (cur && !idx && cnt < 18) {   /* saved, but not connected now */
            static char s_gone[64];
            _snprintf_s(s_gone, sizeof s_gone, _TRUNCATE, "Display %d: not connected", cur);
            s_names[cnt] = s_gone; idx = cnt++;
        }
        int pick = idx;
        if (pm::Choice("Monitor", pick, s_names, cnt,   /* rollback.370 (Matt): was Screen */
                       "Which monitor the game shows on (the numbers are Windows' display numbers). "
                       "Automatic uses the monitor the window is on.") && pick != idx) {
            video_set_monitor(pick == 0 ? 0 : pick <= n ? s_nums[pick - 1] : cur);
            MenuPauseRefresh();
            g_screen_dirty = true;
        }
    }
    int ar_idx = video_aspect_to_menu_index(video_get_aspect());
    if (pm::Choice("Aspect ratio", ar_idx, kAspect, VIDEO_ASPECT_COUNT,
                   "The shape of the picture. 4:3 is the original; the wide shapes show more of each scene.")) {
        video_set_aspect(video_aspect_from_menu_index(ar_idx));
        MenuPauseRefresh();
        g_screen_dirty = true;
    }
    static const char *const kOverscan[VIDEO_OVERSCAN_MAX + 1] = {
        "Off", "0.5%", "1.0%", "1.5%", "2.0%", "2.5%", "3.0%", "3.5%", "4.0%", "4.5%", "5.0%" };
    int ov = video_get_overscan();
    if (pm::Choice("Overscan", ov, kOverscan, VIDEO_OVERSCAN_MAX + 1,
                   "Zooms the game picture by 0.5% to 5% to simulate CRT monitor overscan, hiding edge "
                   "artifacts such as the original 1-pixel top and left UI gap. Menus and overlays are unaffected.")) {
        video_set_overscan(ov);
        g_screen_dirty = true;
    }
    int sc = video_get_scale() - 1;
    if (pm::Choice("Internal resolution", sc, kScale, 5,
                   "How sharp the 3D is. 1x is the Xbox's own resolution; higher is sharper and needs a "
                   "faster graphics card.")) {
        video_set_scale(sc + 1);
        MenuPauseRefresh();
        g_screen_dirty = true;
    }
    static const char *const kReflect[] = { "1x", "2x", "4x", "8x" };
    int rs = video_get_reflection_scale();
    int ri = rs == 8 ? 3 : rs == 4 ? 2 : rs == 2 ? 1 : 0;
    if (pm::Choice("Reflection resolution", ri, kReflect, 4,
                   "How sharp everything drawn off screen first is: stage reflections such as Ice Cave's floor and "
                   "Azuchi's, shadows, and the bloom and shimmer of DOA2U's stages. 1x is the Xbox's own size; "
                   "higher is sharper and needs a faster graphics card.")) {
        video_set_reflection_scale(1 << ri);
        g_screen_dirty = true;
    }
    static const char *const kMovieRange[] = { "Limited", "Full" };
    int mc = video_get_movie_full_range();
    if (pm::Choice("Movie range", mc, kMovieRange, 2,
                   "Limited shows the movies as the Xbox does (black at 16, white at 235). Full stretches "
                   "them to 0-255: deeper blacks and brighter whites.")) {
        video_set_movie_full_range(mc);
        g_screen_dirty = true;
    }
    bool perf = PerformanceOverlayEnabled();
    if (pm::Toggle("Performance overlay", perf,
                   "Frames per second and frame times in the corner (also L3 + Y on a controller). "
                   "For this session only."))
        TogglePerformanceOverlay();
    if (pm::Action("Reset to defaults", "Borderless fullscreen on the window's monitor, 16:9, overscan off, 3x, 1x reflections, limited movie range.")) {
        video_set_monitor(0);   /* rollback.369 */
        video_set_window_mode(VIDEO_BORDERLESS);
        video_set_aspect(VIDEO_ASPECT_16_9);
        video_set_overscan(0);
        video_set_scale(3);
        video_set_movie_full_range(0);
        video_set_reflection_scale(1);
        MenuPauseRefresh();
        ResetPerformanceOverlay();
        g_screen_dirty = true;
        SetStatus("Display settings reset to defaults");
    }
    if (pm::Action("Back", "Keeps your changes and goes back.") || pm::BackPressed()) MenuBack();
    pm::End(g_status, kMenuVersion);
}

/* Shared playback device list for ESC -> Sound and the Spectator / Watch Replay
 * menu. Refreshed whenever the menu or Sound screen opens (g_sound_devices_dirty)
 * so hot-plugged USB/Bluetooth headsets appear immediately. */
static const int kMaxOutDevs = 32;
static char g_out_dev_specs[kMaxOutDevs + 2][AUDIO_DEVICE_NAME_MAX];
static char g_out_dev_labels[kMaxOutDevs + 2][64];
static const char *g_out_dev_ptrs[kMaxOutDevs + 2];
static int g_out_dev_count = 0;

static void FormatOutputDeviceLabel(const char *spec, char *out, size_t cap, bool missing)
{
    if (!spec || !spec[0]) {
        _snprintf_s(out, cap, _TRUNCATE, "System Default");
        return;
    }
    const char *p = spec;
    static const char kOalPrefix[] = "OpenAL Soft on ";
    if (strncmp(p, kOalPrefix, sizeof(kOalPrefix) - 1) == 0)
        p += sizeof(kOalPrefix) - 1;
    const size_t max_chars = missing ? 22 : 34;
    size_t len = strlen(p);
    if (len > max_chars) {
        _snprintf_s(out, cap, _TRUNCATE, "%.*s...%s", (int)(max_chars - 3), p,
                    missing ? " (missing)" : "");
    } else {
        _snprintf_s(out, cap, _TRUNCATE, "%s%s", p, missing ? " (missing)" : "");
    }
}

static void RefreshOutputDeviceList()
{
    if (!g_sound_devices_dirty && g_out_dev_count > 0) return;
    char raw[kMaxOutDevs][256];
    int n = oal_enum_output_devices(raw, kMaxOutDevs);
    g_out_dev_specs[0][0] = '\0';
    FormatOutputDeviceLabel("", g_out_dev_labels[0], sizeof(g_out_dev_labels[0]), false);
    g_out_dev_ptrs[0] = g_out_dev_labels[0];
    g_out_dev_count = 1;
    for (int i = 0; i < n && g_out_dev_count < kMaxOutDevs + 1; ++i) {
        _snprintf_s(g_out_dev_specs[g_out_dev_count], sizeof(g_out_dev_specs[g_out_dev_count]), _TRUNCATE, "%s", raw[i]);
        FormatOutputDeviceLabel(raw[i], g_out_dev_labels[g_out_dev_count], sizeof(g_out_dev_labels[g_out_dev_count]), false);
        g_out_dev_ptrs[g_out_dev_count] = g_out_dev_labels[g_out_dev_count];
        g_out_dev_count++;
    }
    char cur[AUDIO_DEVICE_NAME_MAX];
    audio_output_device_get(cur, sizeof(cur));
    if (cur[0]) {
        bool found = false;
        for (int i = 1; i < g_out_dev_count; ++i) {
            if (strcmp(g_out_dev_specs[i], cur) == 0) { found = true; break; }
        }
        if (!found && g_out_dev_count < kMaxOutDevs + 2) {
            _snprintf_s(g_out_dev_specs[g_out_dev_count], sizeof(g_out_dev_specs[g_out_dev_count]), _TRUNCATE, "%s", cur);
            FormatOutputDeviceLabel(cur, g_out_dev_labels[g_out_dev_count], sizeof(g_out_dev_labels[g_out_dev_count]), true);
            g_out_dev_ptrs[g_out_dev_count] = g_out_dev_labels[g_out_dev_count];
            g_out_dev_count++;
        }
    }
    g_sound_devices_dirty = false;
}

static int FindCurrentOutputDeviceIndex()
{
    char cur[AUDIO_DEVICE_NAME_MAX];
    audio_output_device_get(cur, sizeof(cur));
    for (int i = 0; i < g_out_dev_count; ++i) {
        if (strcmp(g_out_dev_specs[i], cur) == 0) return i;
    }
    return 0;
}

void DrawSoundScreen()
{
    static const char *const kChannel[3] = { "Music", "Sound effects", "Voice" };
    RefreshOutputDeviceList();

    pm::Begin(g_pm_sound, kMenuTitle, "Sound");
    int volume = audio_get_volume();
    if (pm::Slider("Master volume", volume, 0, 100, 1, "%d%%",
                 "Overall level of the PC version, after the game's own mix (music, voices, effects and "
                 "movies). 100% leaves the game unchanged; the default is 50%.")) {
        audio_set_volume(volume);
        g_screen_dirty = true;
    }
    {
        int dev_idx = FindCurrentOutputDeviceIndex();
        char dev_help[384];
        const char *full_name = g_out_dev_specs[dev_idx];
        static const char kOalPrefix[] = "OpenAL Soft on ";
        if (full_name[0] && strncmp(full_name, kOalPrefix, sizeof(kOalPrefix) - 1) == 0)
            full_name += sizeof(kOalPrefix) - 1;
        if (full_name[0]) {
            _snprintf_s(dev_help, sizeof(dev_help), _TRUNCATE,
                        "Audio output: %s. Switches live without restarting; choose System Default to use your OS default device.",
                        full_name);
        } else {
            _snprintf_s(dev_help, sizeof(dev_help), _TRUNCATE,
                        "Playback device for game and movie audio. Switches live without restarting; System Default follows your OS default device at selection time.");
        }
        if (pm::Choice("Output device", dev_idx, g_out_dev_ptrs, g_out_dev_count, dev_help)) {
            audio_output_device_set(g_out_dev_specs[dev_idx]);
            g_screen_dirty = true;
        }
    }
    pm::Separator();
    const bool ready = game_audio_available() != 0;
    for (int ch = 0; ch < 3; ++ch) {
        int v = game_audio_get(ch);
        /* rollback.64: by 1, as the game's own Options */
        if (pm::Slider(kChannel[ch], v, 0, 100, 1, "%d%%",
                     ready ? "The same setting as the game's Options > Audio Setting. It is kept in the game's "
                             "save the next time the game saves (leaving Options, or after the credits)."
                           : "Available once the game has loaded its save.",
                     ready))
            game_audio_request(ch, v);
    }
    pm::Separator();
    bool streamer = audio_streamer_mode_get() != 0;
    if (pm::Toggle("Streamer mode", streamer,
                   "Silences Aerosmith's licensed songs (\"Nine Lives\", \"Amazing\" and \"Home Tonight\") "
                   "wherever they play, including the opening, the credits and the sound test. Your saved "
                   "music volume is never changed.")) {
        audio_streamer_mode_set(streamer ? 1 : 0);
        g_screen_dirty = true;
    }
    if (game_audio_streamer_muting()) pm::Note("A licensed song is muted right now.");
    if (pm::Action("Reset to defaults", "Master volume 50%, system default output device, streamer mode off. The game's own levels are not changed.")) {
        audio_set_volume(50);
        audio_output_device_set("");
        audio_streamer_mode_set(0);
        g_screen_dirty = true;
        SetStatus("Sound settings reset to defaults");
    }
    if (pm::Action("Back", "Keeps your changes and goes back.") || pm::BackPressed())
        MenuBack();
    pm::End(g_status, kMenuVersion);
}

/* 1.0.4: DOA2 Ultimate costume import (Game screen). The file dialog and
 * the copy run on a worker thread, so the game keeps running; the row shows
/* Additional Content: DOA2 Ultimate costumes (datahdd2.afs, datadvd.afs)
 * imported into HDD\D\2U, independently of the DOA2U stages. */
namespace d2cos {
enum { IDLE, PICKING, COPYING, DONE, FAILED, REMOVED };
volatile LONG g_state = IDLE;
int g_remove_confirm;
int g_choice = -1;
XisoProgress g_prog;
char g_err[512];
int g_imported = -1;

bool IsBusy() { return g_state == PICKING || g_state == COPYING; }

DWORD WINAPI Worker(LPVOID)
{
    WCHAR file[MAX_PATH] = { 0 };
    OPENFILENAMEW ofn;
    static const XisoWanted kWant[2] = {
        { DOA2U_DISC_DIR "\\" DOA2U_HDD2_NAME, DOA2U_HDD2_SIZE, DOA2U_HDD2_FNV },
        { DOA2U_DISC_DIR "\\" DOA2U_DVD_NAME,  DOA2U_DVD_SIZE,  DOA2U_DVD_FNV },
    };
    HRESULT co = CoInitializeEx(NULL, COINIT_APARTMENTTHREADED | COINIT_DISABLE_OLE1DDE);
    memset(&ofn, 0, sizeof ofn);
    ofn.lStructSize = sizeof ofn;
    ofn.lpstrFilter = L"Xbox disc image (*.xiso, *.iso)\0*.xiso;*.iso\0All files (*.*)\0*.*\0";
    ofn.lpstrFile = file;
    ofn.nMaxFile = MAX_PATH;
    ofn.lpstrTitle = L"Select your DEAD OR ALIVE 2 ULTIMATE disc image";
    ofn.Flags = OFN_FILEMUSTEXIST | OFN_PATHMUSTEXIST | OFN_HIDEREADONLY | OFN_NOCHANGEDIR;
    doa3_host_dialog_begin();
    const BOOL picked = GetOpenFileNameW(&ofn);
    doa3_host_dialog_end();
    if (!picked) {
        InterlockedExchange(&g_state, IDLE);
    } else {
        int ok;
        memset(&g_prog, 0, sizeof g_prog);
        InterlockedExchange(&g_state, COPYING);
        CreateDirectoryW(xbox_path_doa2u_dir(), NULL);
        ok = xiso_import(file, kWant, 2, xbox_path_doa2u_dir(), "DEAD OR ALIVE 2 ULTIMATE",
                         &g_prog, g_err, sizeof g_err);
        fprintf(stderr, "[DOA2U] costumes import: %s%s\n", ok ? "done" : "failed: ", ok ? "" : g_err);
        fflush(stderr);
        if (ok) doa2u_costumes_set_enabled(1);
        g_imported = doa2u_imported();
        InterlockedExchange(&g_state, ok ? DONE : FAILED);
    }
    if (SUCCEEDED(co)) CoUninitialize();
    return 0;
}

void Start()
{
    HANDLE t;
    if (g_state == PICKING || g_state == COPYING) return;
    g_err[0] = 0;
    InterlockedExchange(&g_state, PICKING);
    t = CreateThread(NULL, 0, Worker, NULL, 0, NULL);
    if (t) CloseHandle(t);
    else InterlockedExchange(&g_state, IDLE);
}

void Draw(bool busy)
{
    char value[64];
    LONG st = g_state;
    const bool online = netboot_active() || netplay_active();
    if (g_imported < 0) g_imported = doa2u_imported();
    if (g_imported && st != PICKING && st != COPYING) {
        static const char *const kOpts[3] = { "ON", "OFF", "REMOVE" };
        int live = doa2u_costumes_enabled() ? 0 : 1;
        if (g_choice < 0 || g_choice > 2) g_choice = live;
        bool changed = false, focused = false;
        const char *help = g_remove_confirm
            ? "Left / Right picks Yes or No."
            : g_choice == 2
                ? "Press Enter / A to delete the imported DEAD OR ALIVE 2 ULTIMATE costumes from storage (about 760 MB). "
                  "Imported stages are not touched. Takes effect at the next launch."
                : st == DONE
                    ? "Imported (Requires Restart). Enables or disables DEAD OR ALIVE 2 ULTIMATE costumes. "
                      "Select REMOVE and press Enter / A to delete them from storage."
                    : "Enables or disables the imported DEAD OR ALIVE 2 ULTIMATE costumes. Takes effect at the next launch. "
                      "Select REMOVE and press Enter / A to delete them from storage (about 760 MB).";
        if (pm::ChoiceConfirm("DEAD OR ALIVE 2 ULTIMATE costumes", g_choice, kOpts, 3, 2,
                              "Are you sure you want to remove DEAD OR ALIVE 2 ULTIMATE costumes?",
                              g_remove_confirm, help, !online && !busy, &changed, &focused)) {
            g_remove_confirm = 0;
            g_err[0] = 0;
            if (doa2u_remove(g_err, sizeof g_err)) {
                fprintf(stderr, "[DOA2U] imported costumes removed\n");
                g_imported = 0;
                g_choice = -1;
                InterlockedExchange(&g_state, REMOVED);
            } else {
                fprintf(stderr, "[DOA2U] removing imported costumes failed: %s\n", g_err);
                g_imported = doa2u_imported();
                InterlockedExchange(&g_state, FAILED);
            }
            fflush(stderr);
        } else {
            if (changed && g_choice != 2) {
                doa2u_costumes_set_enabled(g_choice == 0 ? 1 : 0);
                g_screen_dirty = true;
            }
            if (!focused && !g_remove_confirm) g_choice = doa2u_costumes_enabled() ? 0 : 1;
        }
    } else {
        g_remove_confirm = 0;
        g_choice = -1;
        if (st == COPYING) {
            LONG64 t = g_prog.bytes_total, d = g_prog.bytes_done;
            _snprintf_s(value, sizeof value, _TRUNCATE, "Importing (%d%%)", t > 0 ? (int)(d * 100 / t) : 0);
        } else if (st == PICKING) {
            _snprintf_s(value, sizeof value, _TRUNCATE, "Choosing the disc image...");
        } else if (st == REMOVED) {
            _snprintf_s(value, sizeof value, _TRUNCATE, "Removed (Requires Restart)");
        } else {
            _snprintf_s(value, sizeof value, _TRUNCATE, "Not imported");
        }
        if (pm::Action("Import DEAD OR ALIVE 2 ULTIMATE costumes",
                       "Imports the playable costumes from a valid DEAD OR ALIVE 2 ULTIMATE disc image into HDD\\D\\2U. "
                       "They are listed after your unlocked DEAD OR ALIVE 3 costumes. Requires 760 MB of free space in storage.",
                       !online && !busy && st != PICKING && st != COPYING, value))
            Start();
    }
    if (st == COPYING && pm::Action("Cancel the import", "Stops copying; nothing is kept."))
        InterlockedExchange(&g_prog.cancel, 1);
    if (st == FAILED && g_err[0]) pm::Note(g_err, IM_COL32(255, 140, 115, 255));
}
}   /* namespace d2cos */

/* Additional Content: DOA2 Ultimate stages + audio (datahdd.afs, DOA2.xbe,
 * bgm.afs, voice.afs) imported into HDD\D\2U, independently of costumes. */
namespace d2stg {
enum { IDLE, PICKING, COPYING, DONE, FAILED, REMOVED };
volatile LONG g_state = IDLE;
int g_remove_confirm;
int g_choice = -1;
XisoProgress g_prog;
char g_err[512];
int g_imported = -1;

bool IsBusy() { return g_state == PICKING || g_state == COPYING; }
int Imported() { return doa2u_stage_imported() && doa2u_audio_imported(); }

DWORD WINAPI Worker(LPVOID)
{
    WCHAR file[MAX_PATH] = { 0 };
    OPENFILENAMEW ofn;
    static const XisoWanted kAll[4] = {
        { DOA2U_DISC_DIR "\\" DOA2U_HDD_NAME,   DOA2U_HDD_SIZE,   DOA2U_HDD_FNV },
        { DOA2U_XBE_NAME,                       DOA2U_XBE_SIZE,   DOA2U_XBE_FNV },
        { DOA2U_DISC_DIR "\\" DOA2U_BGM_NAME,   DOA2U_BGM_SIZE,   DOA2U_BGM_FNV },
        { DOA2U_DISC_DIR "\\" DOA2U_VOICE_NAME, DOA2U_VOICE_SIZE, DOA2U_VOICE_FNV },
    };
    XisoWanted want[4];
    int nwant = 0;
    if (!doa2u_stage_archive_imported()) want[nwant++] = kAll[0];
    if (!doa2u_xbe_imported())           want[nwant++] = kAll[1];
    if (!doa2u_audio_imported()) { want[nwant++] = kAll[2]; want[nwant++] = kAll[3]; }
    HRESULT co = CoInitializeEx(NULL, COINIT_APARTMENTTHREADED | COINIT_DISABLE_OLE1DDE);
    memset(&ofn, 0, sizeof ofn);
    ofn.lStructSize = sizeof ofn;
    ofn.lpstrFilter = L"Xbox disc image (*.xiso, *.iso)\0*.xiso;*.iso\0All files (*.*)\0*.*\0";
    ofn.lpstrFile = file;
    ofn.nMaxFile = MAX_PATH;
    ofn.lpstrTitle = L"Select your DEAD OR ALIVE 2 ULTIMATE disc image";
    ofn.Flags = OFN_FILEMUSTEXIST | OFN_PATHMUSTEXIST | OFN_HIDEREADONLY | OFN_NOCHANGEDIR;
    doa3_host_dialog_begin();
    const BOOL picked = GetOpenFileNameW(&ofn);
    doa3_host_dialog_end();
    if (!picked) {
        InterlockedExchange(&g_state, IDLE);
    } else {
        int ok;
        memset(&g_prog, 0, sizeof g_prog);
        InterlockedExchange(&g_state, COPYING);
        CreateDirectoryW(xbox_path_doa2u_dir(), NULL);
        ok = !nwant || xiso_import(file, want, nwant, xbox_path_doa2u_dir(), "DEAD OR ALIVE 2 ULTIMATE",
                                   &g_prog, g_err, sizeof g_err);
        fprintf(stderr, "[DOA2U] stages import (%d file(s)): %s%s\n", nwant,
                ok ? "done" : "failed: ", ok ? "" : g_err);
        fflush(stderr);
        g_imported = Imported();
        InterlockedExchange(&g_state, ok ? DONE : FAILED);
    }
    if (SUCCEEDED(co)) CoUninitialize();
    return 0;
}

void Start()
{
    HANDLE t;
    if (g_state == PICKING || g_state == COPYING) return;
    g_err[0] = 0;
    InterlockedExchange(&g_state, PICKING);
    t = CreateThread(NULL, 0, Worker, NULL, 0, NULL);
    if (t) CloseHandle(t);
    else InterlockedExchange(&g_state, IDLE);
}

static int LiveChoice(bool fixed)
{
    int on = fixed ? dip_get(DIP_2U_STAGES) : dip_get_own(DIP_2U_STAGES);
    return on ? 0 : 1;          /* ON / OFF */
}

void Draw(bool busy)
{
    char value[64];
    LONG st = g_state;
    const bool online = netboot_active() || netplay_active();
    const bool fixed = dip_netplay_fixed() != 0;
    if (g_imported < 0) g_imported = Imported();
    if (g_imported && st != PICKING && st != COPYING) {
        static const char *const kOpts[3] = { "ON", "OFF", "REMOVE" };
        int live = LiveChoice(fixed);
        if (fixed || g_choice < 0 || g_choice > 2) g_choice = live;
        bool changed = false, focused = false;
        const char *help = g_remove_confirm
            ? "Left / Right picks Yes or No."
            : fixed
                ? "Offline only: always off in netplay."
                : g_choice == 2
                    ? "Press Enter / A to delete the imported DEAD OR ALIVE 2 ULTIMATE stages, music and voices "
                      "from storage (about 650 MB). Imported costumes are not touched. Takes effect at the next launch."
                    : st == DONE
                        ? "Imported (Requires Restart). Adds the stages of DEAD OR ALIVE 2 ULTIMATE to the stage lists "
                          "(Versus, Time Attack, Sparring, Watch, and Tag Battles where DOA2U has them). "
                          "Offline only. Select REMOVE and press Enter / A to delete the stage files."
                        : "Adds the stages of DEAD OR ALIVE 2 ULTIMATE to the stage lists (Versus, Time Attack, "
                          "Sparring, Watch, and Tag Battles where DOA2U has them). Takes effect at the next launch. "
                          "Offline only. Select REMOVE and press Enter / A to delete the stage files.";
        if (pm::ChoiceConfirm("DEAD OR ALIVE 2 ULTIMATE stages", g_choice, kOpts, 3, 2,
                              "Are you sure you want to remove DEAD OR ALIVE 2 ULTIMATE stages?",
                              g_remove_confirm, help, !online && !fixed && !busy, &changed, &focused)) {
            g_remove_confirm = 0;
            g_err[0] = 0;
            if (doa2u_stage_remove(g_err, sizeof g_err)) {
                fprintf(stderr, "[DOA2U] imported stages removed\n");
                dip_set(DIP_2U_STAGES, 0);
                g_screen_dirty = true;
                g_imported = 0;
                g_choice = -1;
                InterlockedExchange(&g_state, REMOVED);
            } else {
                fprintf(stderr, "[DOA2U] removing imported stages failed: %s\n", g_err);
                g_imported = Imported();
                InterlockedExchange(&g_state, FAILED);
            }
            fflush(stderr);
        } else {
            if (changed && g_choice != 2) {
                dip_set(DIP_2U_STAGES, g_choice == 0 ? 1 : 0);
                g_screen_dirty = true;
            }
            if (!focused && !g_remove_confirm) g_choice = LiveChoice(fixed);
        }
        if (g_imported) {
            static const char *const kBloomOpts[3] = { "ON", "STAGE ONLY", "OFF" };
            int bloom_val = fixed ? dip_get(DIP_2U_BLOOM) : dip_get_own(DIP_2U_BLOOM);
            int bloom_idx = bloom_val == DIP_2U_BLOOM_ON ? 0 : (bloom_val == DIP_2U_BLOOM_STAGE ? 1 : 2);
            if (pm::Choice("Bloom effect for DEAD OR ALIVE 2 ULTIMATE stages", bloom_idx, kBloomOpts, 3,
                           dip_help(DIP_2U_BLOOM), !fixed)) {
                int next_val = bloom_idx == 0 ? DIP_2U_BLOOM_ON : (bloom_idx == 1 ? DIP_2U_BLOOM_STAGE : DIP_2U_BLOOM_OFF);
                dip_set(DIP_2U_BLOOM, next_val);
                g_screen_dirty = true;
            }
        }
    } else {
        g_remove_confirm = 0;
        g_choice = -1;
        if (st == COPYING) {
            LONG64 t = g_prog.bytes_total, d = g_prog.bytes_done;
            _snprintf_s(value, sizeof value, _TRUNCATE, "Importing (%d%%)", t > 0 ? (int)(d * 100 / t) : 0);
        } else if (st == PICKING) {
            _snprintf_s(value, sizeof value, _TRUNCATE, "Choosing the disc image...");
        } else if (st == REMOVED) {
            _snprintf_s(value, sizeof value, _TRUNCATE, "Removed (Requires Restart)");
        } else {
            _snprintf_s(value, sizeof value, _TRUNCATE, "Not imported");
        }
        const bool audio_only = doa2u_stage_imported() && !doa2u_audio_imported();
        if (pm::Action("Import DEAD OR ALIVE 2 ULTIMATE stages",
                       audio_only
                           ? "Completes your DEAD OR ALIVE 2 ULTIMATE stage import by copying DOA2U's music and "
                             "voices (bgm.afs, voice.afs) from a valid disc image. Requires 360 MB of free space."
                           : "Imports the stages, music and voices from a valid DEAD OR ALIVE 2 ULTIMATE disc image "
                             "into HDD\\D\\2U. Requires 650 MB of free space in storage.",
                       !online && !busy && st != PICKING && st != COPYING, value))
            Start();
    }
    if (st == COPYING && pm::Action("Cancel the import", "Stops copying; nothing is kept."))
        InterlockedExchange(&g_prog.cancel, 1);
    if (st == FAILED && g_err[0]) pm::Note(g_err, IM_COL32(255, 140, 115, 255));
}
}   /* namespace d2stg */

/* Additional Content: DEAD OR ALIVE 3++ costumes (costumes.afs) in HDD\D\PP. */
namespace pp3cos {
enum { IDLE, PICKING, COPYING, DONE, FAILED, REMOVED };
volatile LONG g_state = IDLE;
int g_remove_confirm;
int g_choice = -1;
XisoProgress g_prog;
char g_err[512];
int g_imported = -1;

DWORD WINAPI Worker(LPVOID)
{
    WCHAR file[MAX_PATH] = { 0 };
    OPENFILENAMEW ofn;
    HRESULT co = CoInitializeEx(NULL, COINIT_APARTMENTTHREADED | COINIT_DISABLE_OLE1DDE);
    memset(&ofn, 0, sizeof ofn);
    ofn.lStructSize = sizeof ofn;
    ofn.lpstrFilter = L"DEAD OR ALIVE 3++ disc image, release archive or costumes.afs (*.xiso, *.iso, *.rar, *.afs)\0*.xiso;*.iso;*.rar;*.afs\0All files (*.*)\0*.*\0";
    ofn.lpstrFile = file;
    ofn.nMaxFile = MAX_PATH;
    ofn.lpstrTitle = L"Select your DEAD OR ALIVE 3++ disc image, release archive (.rar) or its costumes.afs";
    ofn.Flags = OFN_FILEMUSTEXIST | OFN_PATHMUSTEXIST | OFN_HIDEREADONLY | OFN_NOCHANGEDIR;
    doa3_host_dialog_begin();
    const BOOL picked = GetOpenFileNameW(&ofn);
    doa3_host_dialog_end();
    if (!picked) {
        InterlockedExchange(&g_state, IDLE);
    } else {
        int ok;
        memset(&g_prog, 0, sizeof g_prog);
        InterlockedExchange(&g_state, COPYING);
        ok = doa3pp_costumes_import(file, &g_prog, g_err, sizeof g_err);
        fprintf(stderr, "[DOA3++] costumes import: %s%s\n", ok ? "done" : "failed: ", ok ? "" : g_err);
        fflush(stderr);
        if (ok) doa3pp_costumes_set_enabled(1);
        g_imported = ok ? 1 : doa3pp_costumes_imported();
        InterlockedExchange(&g_state, ok ? DONE : FAILED);
    }
    if (SUCCEEDED(co)) CoUninitialize();
    return 0;
}

void Start()
{
    HANDLE t;
    if (g_state == PICKING || g_state == COPYING) return;
    g_err[0] = 0;
    InterlockedExchange(&g_state, PICKING);
    t = CreateThread(NULL, 0, Worker, NULL, 0, NULL);
    if (t) CloseHandle(t);
    else InterlockedExchange(&g_state, IDLE);
}

void Draw(bool busy)
{
    char value[64];
    LONG st = g_state;
    const bool online = netboot_active() || netplay_active();
    if (g_imported < 0) g_imported = doa3pp_costumes_imported();
    if (g_imported && st != PICKING && st != COPYING) {
        static const char *const kOpts[3] = { "ON", "OFF", "REMOVE" };
        int live = doa3pp_costumes_enabled() ? 0 : 1;
        if (g_choice < 0 || g_choice > 2) g_choice = live;
        bool changed = false, focused = false;
        const char *help = g_remove_confirm
            ? "Left / Right picks Yes or No."
            : g_choice == 2
                ? "Press Enter / A to delete the imported DEAD OR ALIVE 3++ costumes from storage (about 150 MB). "
                  "Takes effect at the next launch."
                : st == DONE
                    ? "Imported (Requires Restart). Enables or disables DEAD OR ALIVE 3++ costumes. "
                      "Select REMOVE and press Enter / A to delete them from storage."
                    : "Enables or disables the imported DEAD OR ALIVE 3++ costumes (costumes.afs). Takes effect "
                      "at the next launch. Select REMOVE and press Enter / A to delete them from storage (about 150 MB).";
        if (pm::ChoiceConfirm("DEAD OR ALIVE 3++ costumes", g_choice, kOpts, 3, 2,
                              "Are you sure you want to remove DEAD OR ALIVE 3++ costumes?",
                              g_remove_confirm, help, !online && !busy, &changed, &focused)) {
            g_remove_confirm = 0;
            g_err[0] = 0;
            if (doa3pp_costumes_remove(g_err, sizeof g_err)) {
                fprintf(stderr, "[DOA3++] imported costumes removed\n");
                g_imported = 0;
                g_choice = -1;
                InterlockedExchange(&g_state, REMOVED);
            } else {
                fprintf(stderr, "[DOA3++] removing imported costumes failed: %s\n", g_err);
                g_imported = doa3pp_costumes_imported();
                InterlockedExchange(&g_state, FAILED);
            }
            fflush(stderr);
        } else {
            if (changed && g_choice != 2) {
                doa3pp_costumes_set_enabled(g_choice == 0 ? 1 : 0);
                g_screen_dirty = true;
            }
            if (!focused && !g_remove_confirm) g_choice = doa3pp_costumes_enabled() ? 0 : 1;
        }
    } else {
        g_remove_confirm = 0;
        g_choice = -1;
        if (st == COPYING) {
            LONG64 t = g_prog.bytes_total, d = g_prog.bytes_done;
            _snprintf_s(value, sizeof value, _TRUNCATE, "Importing (%d%%)", t > 0 ? (int)(d * 100 / t) : 0);
        } else if (st == PICKING) {
            _snprintf_s(value, sizeof value, _TRUNCATE, "Choosing the file...");
        } else if (st == REMOVED) {
            _snprintf_s(value, sizeof value, _TRUNCATE, "Removed (Requires Restart)");
        } else {
            _snprintf_s(value, sizeof value, _TRUNCATE, "Not imported");
        }
        if (pm::Action("Import DEAD OR ALIVE 3++ costumes",
                       "Imports the DEAD OR ALIVE 3++ costumes (costumes.afs) from its disc image, its release "
                       "archive (.rar) or the file itself. Requires 150 MB of free space in storage.",
                       !online && !busy && st != PICKING && st != COPYING, value))
            Start();
    }
    if (st == COPYING && pm::Action("Cancel the import", "Stops copying; nothing is kept."))
        InterlockedExchange(&g_prog.cancel, 1);
    if (st == FAILED && g_err[0]) pm::Note(g_err, IM_COL32(255, 140, 115, 255));
}
}   /* namespace pp3cos */

/* Game version installer for DEAD OR ALIVE 3++ (HDD\D\PP). */
namespace pp3imp {
enum { IDLE, PICKING, COPYING, DONE, FAILED, REMOVED };
volatile LONG g_state = IDLE;
int g_remove_confirm;
XisoProgress g_prog;
char g_err[512];
const char *g_ver;
bool g_checked;

bool IsBusy() { return g_state == PICKING || g_state == COPYING; }
bool IsInstalled()
{
    if (!g_checked) { g_ver = doa3pp_installed(); g_checked = true; }
    return g_ver != NULL;
}

DWORD WINAPI Worker(LPVOID)
{
    WCHAR file[MAX_PATH] = { 0 };
    OPENFILENAMEW ofn;
    HRESULT co = CoInitializeEx(NULL, COINIT_APARTMENTTHREADED | COINIT_DISABLE_OLE1DDE);
    memset(&ofn, 0, sizeof ofn);
    ofn.lStructSize = sizeof ofn;
    ofn.lpstrFilter = L"DEAD OR ALIVE 3++ disc image or release archive (*.xiso, *.iso, *.rar)\0*.xiso;*.iso;*.rar\0All files (*.*)\0*.*\0";
    ofn.lpstrFile = file;
    ofn.nMaxFile = MAX_PATH;
    ofn.lpstrTitle = L"Select your DEAD OR ALIVE 3++ disc image or release archive (.rar)";
    ofn.Flags = OFN_FILEMUSTEXIST | OFN_PATHMUSTEXIST | OFN_HIDEREADONLY | OFN_NOCHANGEDIR;
    doa3_host_dialog_begin();
    const BOOL picked = GetOpenFileNameW(&ofn);
    doa3_host_dialog_end();
    if (!picked) {
        InterlockedExchange(&g_state, IDLE);
    } else {
        int ok;
        memset(&g_prog, 0, sizeof g_prog);
        InterlockedExchange(&g_state, COPYING);
        ok = doa3pp_install(file, &g_prog, g_err, sizeof g_err);
        fprintf(stderr, "[DOA3++] install: %s%s\n", ok ? "done" : "failed: ", ok ? "" : g_err);
        fflush(stderr);
        g_ver = doa3pp_installed();
        g_checked = true;
        pp3cos::g_imported = doa3pp_costumes_imported();
        InterlockedExchange(&g_state, ok ? DONE : FAILED);
    }
    if (SUCCEEDED(co)) CoUninitialize();
    return 0;
}

void Start()
{
    HANDLE t;
    if (g_state == PICKING || g_state == COPYING) return;
    g_err[0] = 0;
    InterlockedExchange(&g_state, PICKING);
    t = CreateThread(NULL, 0, Worker, NULL, 0, NULL);
    if (t) CloseHandle(t);
    else InterlockedExchange(&g_state, IDLE);
}

void DrawAction()
{
    char value[64];
    LONG st = g_state;
    const bool online = netboot_active() || netplay_active();
    IsInstalled();
    if (st == COPYING) {
        LONG64 t = g_prog.bytes_total, d = g_prog.bytes_done;
        _snprintf_s(value, sizeof value, _TRUNCATE, "Installing (%d%%)", t > 0 ? (int)(d * 100 / t) : 0);
    } else if (st == PICKING) {
        _snprintf_s(value, sizeof value, _TRUNCATE, "Choosing the file...");
    } else if (st == REMOVED) {
        _snprintf_s(value, sizeof value, _TRUNCATE, "Removed");
    } else if (g_ver) {
        _snprintf_s(value, sizeof value, _TRUNCATE, "Version %s installed", g_ver);
    } else {
        _snprintf_s(value, sizeof value, _TRUNCATE, "Not installed");
    }
    if (g_ver && st != PICKING && st != COPYING) {
        static const char kRemoveHelp[] =
            "Deletes the DEAD OR ALIVE 3++ files from storage (about 450 MB). Its imported costumes, your "
            "base game files and saves are not touched.";
        if (online || doa3_version_running() == DOA3_VERSION_PLUS) {
            g_remove_confirm = 0;
            pm::Action("Remove DEAD OR ALIVE 3++", online ? kRemoveHelp :
                       "DEAD OR ALIVE 3++ is running. Switch to another version first to remove it.", false, value);
        } else if (pm::Confirm("Remove DEAD OR ALIVE 3++", "Are you sure you want to remove DEAD OR ALIVE 3++?", g_remove_confirm,
                               g_remove_confirm ? "Left / Right picks Yes or No." : kRemoveHelp)) {
            g_remove_confirm = 0;
            g_err[0] = 0;
            if (doa3pp_remove(g_err, sizeof g_err)) {
                fprintf(stderr, "[DOA3++] removed\n");
                g_ver = NULL;
                if (doa3_version_setting() == DOA3_VERSION_PLUS)
                    doa3_version_set_setting(doa3_version_running());
                InterlockedExchange(&g_state, REMOVED);
            } else {
                fprintf(stderr, "[DOA3++] removing failed: %s\n", g_err);
                g_ver = doa3pp_installed();
                InterlockedExchange(&g_state, FAILED);
            }
            fflush(stderr);
        }
    } else {
        g_remove_confirm = 0;
        if (pm::Action("Install DEAD OR ALIVE 3++",
                       "Installs the DEAD OR ALIVE 3++ mod from its disc image or its release archive (.rar), with "
                       "its costumes when they are included. A disc image's other files must be the DEAD OR ALIVE 3 "
                       "(JAPAN) disc's. Requires 600 MB of free space in storage.",
                       !online && st != PICKING && st != COPYING, value))
            Start();
    }
    if (st == COPYING && pm::Action("Cancel the install", "Stops copying; nothing is kept."))
        InterlockedExchange(&g_prog.cancel, 1);
    if (st == FAILED && g_err[0]) pm::Note(g_err, IM_COL32(255, 140, 115, 255));
}
}   /* namespace pp3imp */

/* Game version installer for base regions (JAPAN in HDD\D\JP, EUROPE in HDD\D\EU). */
namespace regimp {
enum { IDLE, PICKING, COPYING, DONE, FAILED, REMOVED };
struct Slot {
    int version;
    const char *heading;
    const char *region;
    volatile LONG state;
    int remove_confirm;
    XisoProgress prog;
    char err[512];
    int installed;
    bool checked;
};
static Slot g_slots[2] = {
    { DOA3_VERSION_PAL,   "DEAD OR ALIVE 3 (EUROPE)", "EUROPE", IDLE, 0, {}, {}, 0, false },
    { DOA3_VERSION_JAPAN, "DEAD OR ALIVE 3 (JAPAN)",  "JAPAN",  IDLE, 0, {}, {}, 0, false },
};

Slot *FindSlot(int ver)
{
    return ver == DOA3_VERSION_PAL ? &g_slots[0] : &g_slots[1];
}

bool IsInstalled(int ver)
{
    Slot *s = FindSlot(ver);
    if (!s->checked) { s->installed = doa3_version_installed(s->version); s->checked = true; }
    return s->installed != 0;
}

bool AnyConfirmArmed() { return g_slots[0].remove_confirm != 0 || g_slots[1].remove_confirm != 0; }
void DisarmAll() { g_slots[0].remove_confirm = 0; g_slots[1].remove_confirm = 0; }

DWORD WINAPI Worker(LPVOID arg)
{
    Slot *s = (Slot *)arg;
    WCHAR file[MAX_PATH] = { 0 };
    WCHAR title[128];
    OPENFILENAMEW ofn;
    HRESULT co = CoInitializeEx(NULL, COINIT_APARTMENTTHREADED | COINIT_DISABLE_OLE1DDE);
    memset(&ofn, 0, sizeof ofn);
    ofn.lStructSize = sizeof ofn;
    ofn.lpstrFilter = L"Xbox disc image (*.xiso, *.iso)\0*.xiso;*.iso\0All files (*.*)\0*.*\0";
    ofn.lpstrFile = file;
    ofn.nMaxFile = MAX_PATH;
    _snwprintf_s(title, _countof(title), _TRUNCATE, L"Select your DEAD OR ALIVE 3 (%S) disc image", s->region);
    ofn.lpstrTitle = title;
    ofn.Flags = OFN_FILEMUSTEXIST | OFN_PATHMUSTEXIST | OFN_HIDEREADONLY | OFN_NOCHANGEDIR;
    doa3_host_dialog_begin();
    const BOOL picked = GetOpenFileNameW(&ofn);
    doa3_host_dialog_end();
    if (!picked) {
        InterlockedExchange(&s->state, IDLE);
    } else {
        int ok;
        memset(&s->prog, 0, sizeof s->prog);
        InterlockedExchange(&s->state, COPYING);
        ok = doa3_region_install(s->version, file, &s->prog, s->err, sizeof s->err);
        fprintf(stderr, "[%s] install: %s%s\n", s->region, ok ? "done" : "failed: ", ok ? "" : s->err);
        fflush(stderr);
        s->installed = doa3_version_installed(s->version);
        s->checked = true;
        InterlockedExchange(&s->state, ok ? DONE : FAILED);
    }
    if (SUCCEEDED(co)) CoUninitialize();
    return 0;
}

void Start(Slot *s)
{
    HANDLE t;
    if (s->state == PICKING || s->state == COPYING) return;
    s->err[0] = 0;
    InterlockedExchange(&s->state, PICKING);
    t = CreateThread(NULL, 0, Worker, s, 0, NULL);
    if (t) CloseHandle(t);
    else InterlockedExchange(&s->state, IDLE);
}

void DrawAction(int ver)
{
    Slot *s = FindSlot(ver);
    char value[64], lbl[96], help[256];
    LONG st = s->state;
    const bool online = netboot_active() || netplay_active();
    IsInstalled(ver);
    if (st == COPYING) {
        LONG64 t = s->prog.bytes_total, d = s->prog.bytes_done;
        _snprintf_s(value, sizeof value, _TRUNCATE, "Installing (%d%%)", t > 0 ? (int)(d * 100 / t) : 0);
    } else if (st == PICKING) {
        _snprintf_s(value, sizeof value, _TRUNCATE, "Choosing the file...");
    } else if (st == REMOVED) {
        _snprintf_s(value, sizeof value, _TRUNCATE, "Removed");
    } else if (s->installed) {
        _snprintf_s(value, sizeof value, _TRUNCATE, "Installed");
    } else {
        _snprintf_s(value, sizeof value, _TRUNCATE, "Not installed");
    }
    const int other_ver = (s->version == DOA3_VERSION_PAL) ? DOA3_VERSION_JAPAN : DOA3_VERSION_PAL;
    if (s->installed && st != PICKING && st != COPYING) {
        _snprintf_s(lbl, sizeof lbl, _TRUNCATE, "Remove %s", s->heading);
        _snprintf_s(help, sizeof help, _TRUNCATE,
                    "Deletes the %s files from storage (about 450 MB). Shared disc files and saves are not touched.",
                    s->heading);
        if (online || doa3_version_running() == s->version || !IsInstalled(other_ver)) {
            s->remove_confirm = 0;
            pm::Action(lbl,
                       online ? help
                       : doa3_version_running() == s->version ? "This version is currently running. Switch to another version first to remove it."
                       : "At least one base version (JAPAN or EUROPE) must remain installed.",
                       false, value);
        } else {
            char q[128];
            _snprintf_s(q, sizeof q, _TRUNCATE, "Are you sure you want to remove %s?", s->heading);
            if (pm::Confirm(lbl, q, s->remove_confirm,
                            s->remove_confirm ? "Left / Right picks Yes or No." : help)) {
                s->remove_confirm = 0;
                s->err[0] = 0;
                if (doa3_region_remove(s->version, s->err, sizeof s->err)) {
                    fprintf(stderr, "[%s] removed\n", s->region);
                    s->installed = 0;
                    if (doa3_version_setting() == s->version)
                        doa3_version_set_setting(other_ver);
                    InterlockedExchange(&s->state, REMOVED);
                } else {
                    fprintf(stderr, "[%s] removing failed: %s\n", s->region, s->err);
                    s->installed = doa3_version_installed(s->version);
                    InterlockedExchange(&s->state, FAILED);
                }
                fflush(stderr);
            }
        }
    } else {
        s->remove_confirm = 0;
        _snprintf_s(lbl, sizeof lbl, _TRUNCATE, "Install %s", s->heading);
        _snprintf_s(help, sizeof help, _TRUNCATE,
                    "Installs %s from its disc image (.xiso or .iso) into HDD\\D\\%s (about 450 MB; shares movies and audio with HDD\\D).",
                    s->heading, s->version == DOA3_VERSION_PAL ? "EU" : "JP");
        if (pm::Action(lbl, help, !online && st != PICKING && st != COPYING, value))
            Start(s);
    }
    if (st == COPYING && pm::Action("Cancel the install", "Stops copying; nothing is kept."))
        InterlockedExchange(&s->prog.cancel, 1);
    if (st == FAILED && s->err[0]) pm::Note(s->err, IM_COL32(255, 140, 115, 255));
}
}   /* namespace regimp */

static int g_ver_browse = -1;
static int g_ver_restart_armed = 0;

static int g_content_restart_armed;
static int g_boot_content_snap;
static int g_boot_pp3_cos, g_boot_d2u_cos, g_boot_d2u_stg;

static void ResetGameConfirms()
{
    g_ver_restart_armed = 0;
    g_content_restart_armed = 0;
    d2cos::g_remove_confirm = 0;
    d2stg::g_remove_confirm = 0;
    pp3cos::g_remove_confirm = 0;
    pp3imp::g_remove_confirm = 0;
    regimp::DisarmAll();
}

static void GameScreenOnOpen()
{
    g_ver_browse = -1;
    ResetGameConfirms();
}

static bool AnyGameConfirmArmed()
{
    return g_ver_restart_armed || g_content_restart_armed || d2cos::g_remove_confirm ||
           d2stg::g_remove_confirm || pp3cos::g_remove_confirm || pp3imp::g_remove_confirm ||
           regimp::AnyConfirmArmed();
}

void DrawGameScreen()
{
    pm::Begin(g_pm_game, kMenuTitle, "Game");
    if (g_doa3_folder_write_error) pm::Note(kFolderWarning, IM_COL32(255, 140, 115, 255));
    {   /* Unified Game version selector: always lists JAPAN, EUROPE, and 3++
         * with contextual Install / Restart now / Remove directly underneath. */
        static const char *const kVerLabels[3] = {
            "DEAD OR ALIVE 3 (JAPAN)",
            "DEAD OR ALIVE 3 (EUROPE)",
            "DEAD OR ALIVE 3++",
        };
        static const int kVerIds[3] = {
            DOA3_VERSION_JAPAN,
            DOA3_VERSION_PAL,
            DOA3_VERSION_PLUS,
        };
        const bool online = netboot_active() || netplay_active();
        const bool forced = doa3_version_forced() != 0;
        const bool jp_inst = regimp::IsInstalled(DOA3_VERSION_JAPAN) || doa3_version_running() == DOA3_VERSION_JAPAN;
        const bool eu_inst = regimp::IsInstalled(DOA3_VERSION_PAL)   || doa3_version_running() == DOA3_VERSION_PAL;
        const bool pp_inst = pp3imp::IsInstalled()                   || doa3_version_running() == DOA3_VERSION_PLUS;
        const int n_installed = (jp_inst ? 1 : 0) + (eu_inst ? 1 : 0) + (pp_inst ? 1 : 0);

        if (g_ver_browse < 0)
            g_ver_browse = forced ? doa3_version_running() : doa3_version_setting();
        int idx = 0;
        for (int k = 0; k < 3; k++) if (kVerIds[k] == g_ver_browse) { idx = k; break; }
        auto version_installed = [&](int v) -> bool {
            return v == DOA3_VERSION_JAPAN ? jp_inst : v == DOA3_VERSION_PAL ? eu_inst : pp_inst;
        };
        auto version_runnable = [&](int v) -> bool {
            if (!version_installed(v)) return false;
            if (v == DOA3_VERSION_PAL && !doa3_europe_runtime_supported() && doa3_version_running() != DOA3_VERSION_PAL)
                return false;
            return true;
        };
        if (pm::Choice("Game version", idx, kVerLabels, 3,
                       "Choose which version to launch, install or remove (JAPAN, EUROPE, or DEAD OR ALIVE 3++). "
                       "Each keeps its own save.", !online && !forced)) {
            g_ver_browse = kVerIds[idx];
            g_ver_restart_armed = 0;
            regimp::DisarmAll();
            pp3imp::g_remove_confirm = 0;
            if (version_runnable(g_ver_browse))
                doa3_version_set_setting(g_ver_browse);
        }
        const int chosen = kVerIds[idx];
        if (forced) {
            g_ver_restart_armed = 0;
            pm::Note("Set by the --version launch option for this run.");
        } else if (version_runnable(chosen) && chosen != doa3_version_running() && !online) {
            char q[96];
            _snprintf_s(q, sizeof q, _TRUNCATE, "Restart now as %s?", doa3_version_title(chosen));
            if (pm::Confirm("Restart now", q, g_ver_restart_armed,
                            g_ver_restart_armed ? "Left / Right picks Yes or No." :
                            "Restarts the game as the chosen version. Otherwise it starts at the next launch.")) {
                if (g_screen_dirty) { SaveScreen(g_screen); g_screen_dirty = false; }
                doa3_version_set_setting(chosen);
                netboot_restart_as(chosen);
            }
        } else {
            g_ver_restart_armed = 0;
        }
        if (chosen == DOA3_VERSION_PLUS)
            pp3imp::DrawAction();
        else
            regimp::DrawAction(chosen);

        if (n_installed > 1) {
            bool sync_saves = doa3_save_sync_enabled() != 0;
            if (pm::Toggle("Sync saves across versions", sync_saves,
                           "At boot, if another installed game version (JAPAN, EUROPE or DEAD OR ALIVE 3++) has "
                           "the most recently modified save, copies that whole save (unlocks, records and "
                           "settings) over this version's and re-signs it. Takes effect at the next launch.")) {
                doa3_save_sync_set_enabled(sync_saves ? 1 : 0);
                g_screen_dirty = true;
            }
        }
    }
    if (pm::Toggle("Pause while this menu is open", g_pause_in_menu,
                   "Holds the game (and its sound) while this menu is open, movies included. Never "
                   "during online play.")) {
        SetMenuPause(g_pause_in_menu);
        g_screen_dirty = true;
    }

    pm::Heading("Updates");
    bool upd = update_check_enabled() != 0;
    if (pm::Toggle("Check for updates at boot", upd,
                   "At start-up, asks GitHub for the latest release of this port (one small request; "
                   "nothing is downloaded or installed).")) {
        update_check_set_enabled(upd ? 1 : 0);
        g_screen_dirty = true;
    }
    {
        int st = update_check_state();
        char latest[64];
        const char *value = st == 1 ? "Checking..." : st == 2 ? "Up to date" :
                            st == 4 ? "Could not reach GitHub" : "";
        if (st == 3) {
            _snprintf_s(latest, sizeof latest, _TRUNCATE, "%s available", update_check_latest());
            value = latest;
        }
        if (pm::Action("Check for updates now", "Asks GitHub for the latest release now.", st != 1, value))
            update_check_now();
        /* 2.1.0.86: download and install it from here (update_install.h) */
        const int ist = update_install_state();
        if (st == 3 || ist == UPDATE_INSTALL_READY) {
            char line[96], label[64];
            const char *why = "";
            if (ist == UPDATE_INSTALL_DOWNLOADING || ist == UPDATE_INSTALL_VERIFYING) {
                unsigned long long done = 0, total = 0;
                update_install_progress(&done, &total);
                if (ist == UPDATE_INSTALL_VERIFYING)
                    _snprintf_s(line, sizeof line, _TRUNCATE, "Checking...");
                else if (total)
                    _snprintf_s(line, sizeof line, _TRUNCATE, "%.1f / %.1f MB",
                                done / 1048576.0, total / 1048576.0);
                else
                    _snprintf_s(line, sizeof line, _TRUNCATE, "%.1f MB", done / 1048576.0);
                if (pm::Action("Cancel the download", "Stops downloading the update.",
                               ist == UPDATE_INSTALL_DOWNLOADING, line))
                    update_install_cancel();
            } else if (ist == UPDATE_INSTALL_READY) {
                _snprintf_s(label, sizeof label, _TRUNCATE, "Restart and update to %s", update_install_version());
                const bool online = netboot_active() != 0;
                if (pm::Action(label,
                               online ? "Not during an online session. The update installs when you quit."
                                      : "Closes the game, installs the update and starts the new version. "
                                        "Otherwise it installs the next time you quit.",
                               !online, "Ready")) {
                    update_install_request_restart();
                    HWND hwnd = d3d8_GetHWND();
                    if (hwnd) PostMessageA(hwnd, WM_CLOSE, 0, 0);
                }
            } else {
                const bool can = update_install_can_start(&why) != 0;
                _snprintf_s(label, sizeof label, _TRUNCATE, "Download and install %s", update_check_latest());
                const char *value = ist == UPDATE_INSTALL_FAILED ? "Failed" : (can ? "" : "Unavailable");
                if (pm::Action(label,
                               ist == UPDATE_INSTALL_FAILED ? update_install_message()
                               : can ? "Downloads the update in the background (checked against its published "
                                       "checksum and signature). You can keep playing; it installs when you "
                                       "restart or quit."
                                     : why,
                               can, value))
                    update_install_start();
            }
        }
        if (st == 3 && pm::Action("Open the release page", "Opens the new release's page in your browser."))
            ShellExecuteA(NULL, "open", update_check_url(), NULL, NULL, SW_SHOWNORMAL);
    }

    pm::Heading("Dip switches");
    const bool fixed = dip_netplay_fixed() != 0;   /* rollback.67 */
    if (fixed) pm::Note("Set by the netplay profile, the same for both players.");
    dip_group cur_group = DIP_GROUP_OTHER;
    for (int i = 0; i < DIP_COUNT; i++) {
        dip_switch sw = (dip_switch)i;
        dip_group grp = dip_get_group(sw);
        if (grp == DIP_GROUP_OTHER) continue;
        if (dip_hidden(sw)) continue;
        if (grp != cur_group) {
            cur_group = grp;
            pm::SubHeading(dip_group_label(grp));
        }
        bool d = dip_get(sw) != 0;
        if (pm::Toggle(dip_label(sw), d, dip_help(sw), !fixed)) {
            dip_set(sw, d ? 1 : 0);
            g_screen_dirty = true;
        }
    }

    pm::Heading("Additional Content");
    if (!g_boot_content_snap) {
        g_boot_pp3_cos = (doa3pp_costumes_imported() && doa3pp_costumes_enabled()) ? 1 : 0;
        g_boot_d2u_cos = (doa2u_imported() && doa2u_costumes_enabled()) ? 1 : 0;
        g_boot_d2u_stg = (d2stg::Imported() && dip_get_own(DIP_2U_STAGES)) ? 1 : 0;
        g_boot_content_snap = 1;
    }
    pp3cos::Draw(pp3imp::IsBusy());
    d2cos::Draw(d2stg::IsBusy());
    d2stg::Draw(d2cos::IsBusy());
    {
        const bool online = netboot_active() || netplay_active();
        const int cur_pp3 = (pp3cos::g_imported > 0 && doa3pp_costumes_enabled()) ? 1 : 0;
        const int cur_d2c = (d2cos::g_imported  > 0 && doa2u_costumes_enabled()) ? 1 : 0;
        const int cur_d2s = (d2stg::g_imported  > 0 && dip_get_own(DIP_2U_STAGES)) ? 1 : 0;
        if (!online && !fixed &&
            (cur_pp3 != g_boot_pp3_cos || cur_d2c != g_boot_d2u_cos || cur_d2s != g_boot_d2u_stg)) {
            if (pm::Confirm("Restart now", "Restart now to apply changes?", g_content_restart_armed,
                            g_content_restart_armed ? "Left / Right picks Yes or No." :
                            "Restarts the game to apply your Additional Content changes. Otherwise they take effect at the next launch.")) {
                g_content_restart_armed = 0;
                if (g_screen_dirty) { SaveScreen(g_screen); g_screen_dirty = false; }
                int ver = doa3_version_forced() ? doa3_version_running() : doa3_version_setting();
                netboot_restart_as(ver);
            }
        } else {
            g_content_restart_armed = 0;
        }
    }

    pm::Heading("Logging");
    bool on = doa3_log_enabled() != 0;
    if (pm::Toggle("Write log files", on,
                   "Writes doa3_log.txt next to the game for bug reports, or doa3_netplay_log.txt during online "
                   "play. Starts as soon as it is switched on.")) {
        doa3_log_set_enabled(on ? 1 : 0);
        g_screen_dirty = true;
    }
    /* 2.1.0.72 (Matt): Create a trace file moved to Debug > Diagnostics. */

    if (pm::Action("Reset to defaults", "Pausing off, save sync off, update checks on, dip switches at their defaults, log files off.")) {
        g_pause_in_menu = false;
        SetMenuPause(false);
        doa3_save_sync_set_enabled(0);
        doa3_log_set_enabled(0);
        update_check_set_enabled(1);
        dip_reset();
        g_screen_dirty = true;
        SetStatus("Game settings reset to defaults");
    }
    if (pm::Action("Back", "Keeps your changes and goes back.") || pm::BackPressed()) MenuBack();
    pm::End(g_status, kMenuVersion);
}

void DrawQuitScreen()
{
    pm::Begin(g_pm_quit, kMenuTitle, "Quit");
    pm::Note("Close " DOA3_GAME_TITLE "? Progress is kept only as far as the game itself last saved.");
    if (pm::Action("No", "Back to the menu.") || pm::BackPressed()) MenuBack();
    if (pm::Action("Yes, quit", "Closes the game.")) {
        HWND hwnd = d3d8_GetHWND();
        if (hwnd) PostMessageA(hwnd, WM_CLOSE, 0, 0);
    }
    pm::End(g_status, kMenuVersion);
}


/* ── Controls (1.0.4) ─────────────────────────────────────────────────────
 * Controls: the two input policies, then one row per player that opens the
 * player's screen (its value is the device the player uses). The player's
 * screen: input device (opens a list, so looking through the devices never
 * takes one from another player), Xbox controller type, one row per
 * control, Reset to defaults and Back. Changes apply at once and are saved
 * to doa3_input.ini on leaving, like the other screens. */

/* The device a player uses, as a label: "Keyboard", "None", "PS5 controller 1",
 * or "Automatic (Xbox controller 1)". */
static void PlayerDeviceLabel(int player, char *out, size_t n)
{
    DWORD physical = xbox_InputPhysicalMask();
    int dev = pad_mapping_device(player), slot = xbox_InputAssignedSlot(player);
    char pad[64] = "";
    if (slot >= 0) ControllerLabel(slot, physical, pad, sizeof pad);
    if (dev == PAD_DEVICE_KEYBOARD) _snprintf_s(out, n, _TRUNCATE, "Keyboard");
    else if (dev == PAD_DEVICE_NONE) _snprintf_s(out, n, _TRUNCATE, "None");
    else if (dev == PAD_DEVICE_AUTO) {
        if (slot >= 0) _snprintf_s(out, n, _TRUNCATE, "Automatic (%s)", pad);
        else if (player == 0) _snprintf_s(out, n, _TRUNCATE, "Automatic (keyboard)");
        else _snprintf_s(out, n, _TRUNCATE, "Automatic (none connected)");
    } else {
        ControllerLabel(dev, physical, pad, sizeof pad);
        _snprintf_s(out, n, _TRUNCATE, "%s", pad);
    }
}

/* A control's name on the player screen (the .ini keys are terse). */
static const char *CtlName(int ctl)
{
    static const char *const names[][2] = {
        { "DPadUp", "Up" }, { "DPadDown", "Down" }, { "DPadLeft", "Left" }, { "DPadRight", "Right" },
        { "LThumb", "Left stick press" }, { "RThumb", "Right stick press" },
        { "LT", "Left trigger" }, { "RT", "Right trigger" },
        { "LX-", "Left stick left" }, { "LX+", "Left stick right" },
        { "LY-", "Left stick down" }, { "LY+", "Left stick up" },
        { "RX-", "Right stick left" }, { "RX+", "Right stick right" },
        { "RY-", "Right stick down" }, { "RY+", "Right stick up" },
    };
    const char *key = pad_ctl_key(ctl);
    for (const auto &n : names) if (strcmp(n[0], key) == 0) return n[1];
    return key;
}

void OpenPlayerScreen(int player)
{
    g_input_player = player;
    g_listening = -1; g_armed = false; g_pending_vk = 0;
    g_bind_release.kind = PADSRC_NONE;
    g_screen = SCR_PLAYER;
    g_pm_player.Reset();
}

void DrawControlsScreen()
{
    /* the screenshot key is captured by the window procedure; meanwhile
     * the list ignores the controller and mouse */
    pm::SetBlocked(g_screenshot_listening);
    pm::Begin(g_pm_controls, kMenuTitle, "Controls");
    bool focus_only = pad_mapping_focus_only() != 0;
    if (pm::Toggle("Input only when focused", focus_only,
                   "On: the game ignores the keyboard and controllers while another app is in front. "
                   "Off: it keeps reading them. For all players.")) {
        pad_mapping_set_focus_only(focus_only);
        g_screen_dirty = true;
    }
    {   /* 1.0.4: moved here from Photo Mode */
        PadBinding key = { PADSRC_KEY, debug_screenshot_key_get() };
        char name[80];
        if (g_screenshot_listening) _snprintf_s(name, sizeof name, _TRUNCATE, "Press a key");
        else pad_binding_label(key, name, sizeof name);
        bool clear = false;
        if (pm::Binding("Screenshot key", name, g_screenshot_listening,
                        "Saves a picture of the game (without this menu) to the Screenshots folder. Enter / A, "
                        "then press the key; Esc cancels. Delete / X puts it back to F12. On a controller, "
                        "L3 + RB takes one too.", clear)) {
            g_screenshot_listening = true;
            g_listening = -1;
            SetStatus("Press a key for screenshots (Esc cancels)");
        }
        if (clear) {
            debug_screenshot_key_set(VK_F12);
            SetStatus(debug_screenshot_key_save() ? "Screenshot key saved" : "Key changed; could not save settings");
        }
    }
    pm::Heading("Players");
    for (int p = 0; p < 4; ++p) {
        char label[32], value[96];
        _snprintf_s(label, sizeof label, _TRUNCATE, "Player %d", p + 1);
        PlayerDeviceLabel(p, value, sizeof value);
        if (pm::Action(label, "The device this player uses, its controller type, and its keys and buttons.",
                       true, value))
            OpenPlayerScreen(p);
    }
    if (pm::Action("Back", "Keeps your changes and goes back.") || pm::BackPressed()) MenuBack();
    pm::End(g_status, kMenuVersion);
}

void DrawPlayerScreen()
{
    static const char *const kTypes[] = { "Duke", "Controller S", "Fight Stick" };
    PadMapping *m = pad_mapping_get_player(g_input_player);
    char section[48];
    _snprintf_s(section, sizeof section, _TRUNCATE, "Controls > Player %d", g_input_player + 1);

    /* Capturing: arm once everything that started it is let go (the A or
     * Enter that selected the row would otherwise bind itself), then take
     * the first key or control. Afterwards, wait for it to be let go. */
    if (g_listening >= 0) {
        PadBinding held;
        if (!g_armed) {
            if (!CapturePad(held) && !(GetAsyncKeyState(VK_RETURN) & 0x8000) &&
                !(GetAsyncKeyState(VK_SPACE) & 0x8000) && !(GetAsyncKeyState(VK_LBUTTON) & 0x8000)) {
                g_armed = true;
                g_pending_vk = 0;
            }
        } else if (CaptureBinding(held)) {
            m->b[g_listening] = held;
            char lbl[96], msg[160];
            pad_binding_label(held, lbl, sizeof lbl);
            _snprintf_s(msg, sizeof msg, _TRUNCATE, "%s bound to %s", CtlName(g_listening), lbl);
            SetStatus(msg);
            g_listening = -1;
            g_armed = false;
            g_bind_release = held;
            g_screen_dirty = true;
        }
    }
    if (g_bind_release.kind != PADSRC_NONE) {
        PadBinding held;
        bool down = g_bind_release.kind == PADSRC_KEY ? (GetAsyncKeyState(g_bind_release.code) & 0x8000) != 0
                                                      : CapturePad(held);
        if (!down) g_bind_release.kind = PADSRC_NONE;
    }
    pm::SetBlocked(g_listening >= 0 || g_bind_release.kind != PADSRC_NONE);

    pm::Begin(g_pm_player, kMenuTitle, section);
    char device[96];
    PlayerDeviceLabel(g_input_player, device, sizeof device);
    if (pm::Action("Input device", "Automatic uses a free controller (and, for Player 1, the keyboard). Opens "
                   "the list of devices; choosing one another player has moves it to this player.",
                   true, device)) {
        g_screen = SCR_DEVICE;
        g_pm_device.Reset();
    }
    int type = pad_mapping_type(g_input_player);
    if (pm::Choice("Xbox controller type", type, kTypes, PAD_TYPE_COUNT,
                   "The kind of Xbox controller the game sees plugged in for this player.")) {
        pad_mapping_set_type(g_input_player, type);
        g_screen_dirty = true;
    }
    /* rollback.372 (Matt): before the bindings, where it is seen before
     * binding them one by one (was after the last) */
    /* rollback.413 (Matt): was "Reset to defaults" */
    if (pm::Action("Set key bindings to default", "This player's keys and buttons go back to the defaults. The input "
                   "device and controller type stay as they are.")) {
        pad_mapping_reset_player(g_input_player);
        g_listening = -1;
        g_screen_dirty = true;
        SetStatus("Bindings reset to default");
    }
    const char *group = nullptr;
    for (int row = 0; row < PADCTL_COUNT; ++row) {
        const int i = pad_ctl_display_order(row);
        const char *g = pad_ctl_group(i);
        if (!group || strcmp(g, group) != 0) { group = g; pm::Heading(g); }
        char value[96];
        const bool listening = g_listening == i;
        if (listening) _snprintf_s(value, sizeof value, _TRUNCATE, "%s", g_armed ? "Press an input" : "...");
        else pad_binding_label(m->b[i], value, sizeof value);
        bool clear = false;
        if (pm::Binding(CtlName(i), value, listening,
                        "Enter / A, then press the key or control to use. Delete / X clears it; Esc cancels.",
                        clear)) {
            g_listening = i;
            g_armed = false;
            g_pending_vk = 0;
            char msg[96];
            _snprintf_s(msg, sizeof msg, _TRUNCATE, "Press an input for %s (Esc cancels)", CtlName(i));
            SetStatus(msg);
        }
        if (clear) {
            m->b[i].kind = PADSRC_NONE; m->b[i].code = 0;
            g_screen_dirty = true;
        }
    }
    pm::Separator();
    if (pm::Action("Save", "Saves this player's controls and goes back to Controls.")) {
        g_screen_dirty = true;   /* write the file even when nothing changed */
        MenuBack();
    } else if (pm::BackPressed()) MenuBack();
    pm::Hint("Delete / X", "clear");
    pm::End(g_status, kMenuVersion);
}

void DrawDeviceScreen()
{
    DWORD physical = xbox_InputPhysicalMask();
    char section[48];
    _snprintf_s(section, sizeof section, _TRUNCATE, "Controls > Player %d > Input device", g_input_player + 1);
    pm::Begin(g_pm_device, kMenuTitle, section);
    const int cur = pad_mapping_device(g_input_player);
    auto pick = [&](int dev, const char *label, const char *help) {
        /* the value: this player's current choice, or who else has it */
        char value[48] = "";
        if (dev == cur) _snprintf_s(value, sizeof value, _TRUNCATE, "Current");
        else if (dev >= 0)
            for (int p = 0; p < 4; ++p) {
                if (p == g_input_player) continue;
                if (pad_mapping_device(p) == dev) {
                    _snprintf_s(value, sizeof value, _TRUNCATE, "Player %d", p + 1);
                    break;
                }
                if (pad_mapping_device(p) == PAD_DEVICE_AUTO && xbox_InputAssignedSlot(p) == dev) {
                    _snprintf_s(value, sizeof value, _TRUNCATE, "Player %d (automatic)", p + 1);
                    break;
                }
            }
        if (!pm::Action(label, help, true, value[0] ? value : nullptr)) return;
        if (dev != cur) {
            pad_mapping_set_device(g_input_player, dev);
            g_screen_dirty = true;
            SetStatus("Input device changed");
        }
        g_screen = SCR_PLAYER;
    };
    pick(PAD_DEVICE_AUTO, "Automatic", "A controller no other player has chosen (and, for Player 1, the keyboard).");
    pick(PAD_DEVICE_NONE, "None", "This player has no input.");
    pick(PAD_DEVICE_KEYBOARD, "Keyboard", "The keyboard keys bound on this player's screen.");
    int shown = 0;
    for (int i = 0; i < XBOX_HOST_CONTROLLERS; ++i) {
        /* connected controllers, and this player's choice even when unplugged */
        if (!(physical & (1u << i)) && i != cur) continue;
        char label[64];
        ControllerLabel(i, physical, label, sizeof label);
        pick(i, label, "Choosing a controller another player chose moves it to this player, and that "
                       "player's device becomes None.");
        ++shown;
    }
    if (!shown) pm::Note("No controllers connected.");
    if (pm::Action("Back", "Keeps the current device and goes back.") || pm::BackPressed()) MenuBack();
    pm::End(g_status, kMenuVersion);
}

/* ── Photo Mode (1.0.4) ─────────────────────────────────────────────────
 * Everything here lasts for the session only (as on the classic tab), so
 * the screen saves nothing. */
/* rollback.91: the Online screen in the list menu's style. Connect here
 * (Host gives a code to send; Join uses a code copied from the other
 * player), then the host's Start netplay restarts both games into netplay
 * from boot (online/netboot.c). In the restarted game it shows the
 * session's status. */
/* ── rollback.224: the Online screen ──────────────────────────────────────
 * Its own full screen, in the manner of vf3-recomp's: a page for what is
 * going on (the sessions, a name or a code being entered, creating a room,
 * hosting, joining), with its buttons where they are drawn: Up / Down /
 * Left / Right move between them by where they sit, Enter / A presses, B or
 * Backspace goes back, the mouse points and clicks. Text is typed on a
 * keyboard, or picked from an on-screen keypad with a pad (A types, X
 * deletes, Y pastes, Start is done). rollback.244: More (the direct
 * connection and the list settings) is gone; Replays is a page here. */
static const char kCodeChars[] = "23456789ABCDEFGHJKMNPQRSTUVWXYZ";
static const char kDigits[] = "0123456789";
/* rollback.249: no ! or ? (names go into replays; symbols are not needed) */
static const char kNameChars[] = "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789-_. ";
static const char kNamePad[] = "ABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789-_.";
static const char kNamePadLower[] = "abcdefghijklmnopqrstuvwxyz0123456789-_.";
static bool g_name_caps = true;          /* the name keypad's letters (CAPS, or L3) */

enum OnlinePage { OP_MAIN, OP_NAME, OP_CODE, OP_CREATE, OP_PIN, OP_REPLAYS };   /* rollback.244: More and the host's PIN page gone; Replays */
static OnlinePage g_op = OP_MAIN;
static bool g_op_typing;                 /* a page takes typed text (the window procedure leaves letters alone) */
static int  g_op_filter;                 /* 0 all, 1 open, 2 playing, 3 finished (rollback.240) */
static std::string g_op_sel;             /* the selected button's id (kept as the list changes) */
static char g_op_text[24];               /* the text being entered */
static char g_op_problem[160];
static struct { uint32_t session; char code[LOBBY_CODE_LEN + 1]; int mode; char name[24]; } g_op_pin_for;
static char g_op_joining[40];            /* what is being joined (a name or a code), for its page */
static bool g_op_code_watch_retry;       /* a code's join found a match on: watch it instead */
static char g_op_hostpin[5];
static int  g_op_last_pin = -1;          /* the PIN last entered (a code's retry as a watch) */

bool OnlineTyping() { return g_screen == SCR_ONLINE && g_visible && g_op_typing; }

static void TrimCopy(const char *in, char *out, int n)
{
    int a = 0, b;
    while (in[a] == ' ') ++a;
    for (b = 0; in[a + b] && b < n; ++b) out[b] = in[a + b];
    while (b > 0 && out[b - 1] == ' ') --b;
    out[b] = 0;
}

static int PinValue(const char *buf)
{
    int v = 0;
    for (int i = 0; i < 4; ++i) { if (buf[i] < '0' || buf[i] > '9') return -1; v = v * 10 + (buf[i] - '0'); }
    return v;
}

namespace osc {   /* the screen's drawing and focus */

struct Item {
    std::string id;
    ImVec2 a, b;
    std::function<void()> act;
};
struct Frame {
    ImDrawList *dl = nullptr;
    ImFont *title = nullptr, *label = nullptr, *text = nullptr, *head = nullptr;
    float u = 1.0f;                      /* 1/720 of the height */
    ImVec2 o, size;                      /* the 16:9 area */
    std::vector<Item> items;
    std::function<void()> pending;       /* a press, run after drawing */
    bool pad = false;                    /* the last input came from a pad */
    bool up, down, left, right, press, back, del, paste, done;
    ImVec2 mouse;
    bool clicked;
    bool modal = false;                  /* rollback.333: a question is up: only its buttons take input */
} F;
/* rollback.333: a question over the screen (the page stays visible behind
 * it, dimmed): Yes / No in red, No selected first; or a notice with OK.
 * Back closes it (as No). */
static struct { bool on = false, alert = false; std::string text; std::function<void()> yes; std::string prev; } g_modal;
static void Ask(const std::string &text, std::function<void()> yes)
{
    g_modal.on = true; g_modal.alert = false; g_modal.text = text; g_modal.yes = yes;
    g_modal.prev = g_op_sel; g_op_sel = "modal:no";
}
static void Notice(const std::string &text)
{
    g_modal.on = true; g_modal.alert = true; g_modal.text = text; g_modal.yes = nullptr;
    g_modal.prev = g_op_sel; g_op_sel = "modal:ok";
}
static void ModalClose() { g_modal.on = false; g_modal.yes = nullptr; g_op_sel = g_modal.prev; }
static bool Takes(const char *id) { return !F.modal || strncmp(id, "modal:", 6) == 0; }

static ImU32 Col(int r, int g, int b, int a = 255) { return IM_COL32(r, g, b, a); }
const ImU32 kText = IM_COL32(222, 228, 240, 255), kDim = IM_COL32(150, 160, 178, 255), kAccent = IM_COL32(52, 128, 255, 255),
            kSel = IM_COL32(28, 104, 236, 240), kBox = IM_COL32(255, 255, 255, 18), kBoxLine = IM_COL32(120, 150, 200, 110),
            kGood = IM_COL32(140, 220, 140, 255), kBad = IM_COL32(255, 140, 115, 255), kWarn = IM_COL32(255, 205, 110, 255);

static float S(float px) { return px * F.u; }
static ImVec2 P(float x, float y) { return ImVec2(F.o.x + S(x), F.o.y + S(y)); }

static void Text(ImFont *f, float size, float x, float y, ImU32 c, const char *t, float wrap = 0.0f)
{
    F.dl->AddText(f, S(size), P(x, y), c, t, nullptr, wrap > 0 ? S(wrap) : 0.0f);
}
static float TextW(ImFont *f, float size, const char *t) { return f->CalcTextSizeA(S(size), FLT_MAX, 0, t).x / F.u; }
static void TextC(ImFont *f, float size, float cx, float y, ImU32 c, const char *t)
{
    Text(f, size, cx - TextW(f, size, t) * 0.5f, y, c, t);
}

/* rollback.450 (Matt): text in a column w wide: cut with "..." when it is
 * longer, or, on the selected row (scroll), moving through the column like a
 * ticker (a second's pause at the start of each pass) */
static void TextFit(ImFont *f, float size, float x, float y, float w, ImU32 c, const char *t, bool scroll)
{
    float tw = TextW(f, size, t);
    if (tw <= w) { Text(f, size, x, y, c, t); return; }
    if (!scroll) {
        char buf[160];
        size_t n = strlen(t);
        if (n >= sizeof buf - 4) n = sizeof buf - 4;
        while (n > 0) {
            memcpy(buf, t, n);
            while (n > 0 && buf[n - 1] == ' ') --n;
            memcpy(buf + n, "...", 4);
            if (TextW(f, size, buf) <= w) break;
            --n;
        }
        Text(f, size, x, y, c, buf);
        return;
    }
    const float gap = 40.0f, speed = 40.0f, pause = 1.0f;   /* layout units, per second */
    const float cycle = (tw + gap) / speed + pause;
    float tt = (float)fmod(ImGui::GetTime(), (double)cycle) - pause;
    float off = tt > 0 ? tt * speed : 0.0f;
    F.dl->PushClipRect(P(x, y - 4), P(x + w, y + size * 1.6f), true);
    Text(f, size, x - off, y, c, t);
    Text(f, size, x - off + tw + gap, y, c, t);
    F.dl->PopClipRect();
}

static bool Selected(const char *id) { return g_op_sel == id; }

/* a button: a rounded box, lit when selected */
/* rollback.363: the selected button's color, rising and falling over 2 s */
static ImU32 GlowCol(bool danger = false)
{
    float ph = (float)fmod(ImGui::GetTime(), 2.0) * 0.5f;           /* 0..1 */
    float k = 0.42f + 0.58f * (ph < 0.5f ? ph * 2.0f : 2.0f - ph * 2.0f);
    int r = danger ? 214 : 28, g = danger ? 52 : 104, b = danger ? 44 : 236;
    return Col((int)(r * k), (int)(g * k), (int)(b * k), 245);
}
static bool g_btn_quiet;   /* rollback.364: the next Button draws no fill or edge when selected */
/* rollback.402: the "2U" badge (a session or player with the DOA2U costumes) */
static void Tag2U(float x, float y)
{
    F.dl->AddRectFilled(P(x, y), P(x + 40, y + 22), Col(40, 70, 130, 220), S(4));
    TextC(F.head, 14, x + 20, y + 3, Col(255, 255, 255), "2U");
}
/* rollback.480 (Matt): the player has DEAD OR ALIVE 3++'s costumes imported */
static void Tag3PP(float x, float y)
{
    F.dl->AddRectFilled(P(x, y), P(x + 40, y + 22), Col(40, 70, 130, 220), S(4));
    TextC(F.head, 14, x + 20, y + 3, Col(255, 255, 255), "3++");
}
/* rollback.432/433/445 (Matt): a room's game, like the 2U tag: JPN, EUR or 3++ */
/* 2.0.1.30: a tag at any size, h tall (22 is the list's), its text ts;
 * returns its width */
static float TagBox(float x, float y, float h, float ts, const char *t, int alpha = 255)
{
    const float k = h / 22.0f;
    float w = TextW(F.head, ts, t) + 16 * k;
    if (w < 40 * k) w = 40 * k;
    F.dl->AddRectFilled(P(x, y), P(x + w, y + h), Col(40, 70, 130, 220 * alpha / 255), S(4 * k));
    TextC(F.head, ts, x + w * 0.5f, y + 3 * k, Col(255, 255, 255, alpha), t);
    return w;
}
static float TagVariant(float x, float y, int v)
{
    return TagBox(x, y, 22, 14, v >= 0 && v < LOBBY_VARIANTS ? lobby_variant_tags[v] : "?");
}
/* 2.0.1.30 (Matt): a game version's tag, as the room list shows its rooms' */
static const char *VersionTagText(int v)
{
    return lobby_variant_tags[v == DOA3_VERSION_PLUS ? LOBBY_VARIANT_3PP : v == DOA3_VERSION_PAL ? LOBBY_VARIANT_32 : LOBBY_VARIANT_31];
}
/* rollback.463 (Matt): the room / netplay / watching / replay screens use
 * smaller buttons; their label size, set while those screens draw */
static float g_btn_ts = 20.0f;
static bool Button(const char *id, float x, float y, float w, float h, const char *label, std::function<void()> act,
                   bool enabled = true, bool accent = false, bool danger = false,   /* rollback.239: danger, red */
                   bool as_written = false)   /* rollback.359: the label's own case (the name keypad's letters) */
{
    Item it;
    it.id = id; it.a = P(x, y); it.b = P(x + w, y + h);
    bool hover = F.mouse.x >= it.a.x && F.mouse.x < it.b.x && F.mouse.y >= it.a.y && F.mouse.y < it.b.y;
    if (enabled && Takes(id)) {
        it.act = act;
        F.items.push_back(it);
        if (hover && ImGui::GetIO().MouseDelta.x * ImGui::GetIO().MouseDelta.x + ImGui::GetIO().MouseDelta.y * ImGui::GetIO().MouseDelta.y > 0)
            g_op_sel = id;
        if (hover && F.clicked) { g_op_sel = id; F.pending = act; }
    }
    bool sel = enabled && Takes(id) && Selected(id);
    /* rollback.362 (Matt): a danger button is red only while selected.
     * rollback.363 (Matt, after DOA3's own menus): the others sit on
     * see-through black, and the selected one glows: its color rises and
     * falls in a straight line over 2 seconds (DOA3's Are you sure? No:
     * from about 0.4 of its blue to all of it, 120 frames a cycle). */
    ImU32 bg;
    if (sel && g_btn_quiet) bg = Col(0, 0, 0, 0);   /* rollback.364: its parts show the selection */
    else if (sel) bg = GlowCol(danger);
    else bg = accent ? Col(40, 70, 130, 200) : Col(0, 0, 0, 150);
    F.dl->AddRectFilled(it.a, it.b, bg, S(6));
    if (!sel) F.dl->AddRect(it.a, it.b, kBoxLine, S(6), 0, S(1.2f));
    g_btn_quiet = false;
    ImU32 tc = !enabled ? Col(110, 116, 128) : sel ? Col(255, 255, 255) : kText;
    float ts = g_btn_ts;
    char up[96];   /* rollback.246: button labels in capitals */
    {   size_t i = 0;
        for (; label[i] && i + 1 < sizeof up; ++i) up[i] = (!as_written && label[i] >= 'a' && label[i] <= 'z') ? (char)(label[i] - 32) : label[i];
        up[i] = 0; }
    TextC(F.label, ts, x + w * 0.5f, y + (h - ts * 1.3f) * 0.5f, tc, up);
    return sel;
}

/* rollback.387 (Matt): the viewer's buttons show symbols, drawn (the menu
 * fonts have no such glyphs; SymButton): restart (a looping arrow), pause (||), play
 * (>), fast forward (>>), one frame (|>). Colors as Button's label. */
enum { ICON_RESTART, ICON_PAUSE, ICON_PLAY, ICON_FF, ICON_STEP, ICON_CAMERA, ICON_UI_ON, ICON_UI_OFF,   /* rollback.388: camera, UI */
       ICON_AUDIO, ICON_CONN };   /* 2.1.0.75 (Matt): the sound settings, the info bar. 2.1.0.76: a speaker, a circled i */
static bool SymButton(const char *id, float x, float y, float w, float h, int icon, std::function<void()> act,
                       bool enabled = true, bool accent = false)
{
    bool sel = Button(id, x, y, w, h, "", act, enabled, accent);
    ImU32 c = !enabled ? Col(110, 116, 128) : sel ? Col(255, 255, 255) : kText;
    float cx = x + w * 0.5f, cy = y + h * 0.5f, r = h * 0.24f;   /* r: half the symbol's height */
    ImDrawList *dl = F.dl;
    auto tri = [&](float lx, float half) {   /* a right-pointing triangle from lx, width ~1.7 half */
        dl->AddTriangleFilled(P(lx, cy - half), P(lx + half * 1.7f, cy), P(lx, cy + half), c);
    };
    switch (icon) {
    case ICON_PAUSE:
        dl->AddRectFilled(P(cx - r * 0.8f, cy - r), P(cx - r * 0.25f, cy + r), c);
        dl->AddRectFilled(P(cx + r * 0.25f, cy - r), P(cx + r * 0.8f, cy + r), c);
        break;
    case ICON_PLAY:
        tri(cx - r * 0.7f, r);
        break;
    case ICON_FF:
        tri(cx - r * 1.6f, r);
        tri(cx + r * 0.0f, r);
        break;
    case ICON_STEP:
        dl->AddRectFilled(P(cx - r * 1.25f, cy - r), P(cx - r * 0.75f, cy + r), c);
        tri(cx - r * 0.4f, r);
        break;
    case ICON_CAMERA: {   /* a body, its top bump and the lens */
        const float bw = r * 1.5f, bh = r * 0.95f;
        dl->AddRectFilled(P(cx - r * 0.5f, cy - bh - r * 0.35f), P(cx + r * 0.5f, cy - bh + 0.5f), c, S(r * 0.15f));
        dl->AddRectFilled(P(cx - bw, cy - bh), P(cx + bw, cy + bh), c, S(r * 0.25f));
        dl->AddCircleFilled(P(cx, cy + r * 0.05f), S(r * 0.62f), sel ? GlowCol() : Col(0, 0, 0, 230), 24);
        dl->AddCircleFilled(P(cx, cy + r * 0.05f), S(r * 0.36f), c, 20);
        break;
    }
    case ICON_UI_ON:     /* rollback.388 (Matt): a small square with UI; lit while the HUD shows, */
    case ICON_UI_OFF: {  /* hollow while hidden */
        const float hs = r * 1.15f;
        if (icon == ICON_UI_ON) dl->AddRectFilled(P(cx - hs, cy - hs), P(cx + hs, cy + hs), c, S(r * 0.2f));
        else dl->AddRect(P(cx - hs, cy - hs), P(cx + hs, cy + hs), c, S(r * 0.2f), 0, S(r * 0.18f));
        TextC(F.label, r * 1.3f, cx, cy - r * 1.3f * 0.62f, icon == ICON_UI_ON ? (sel ? GlowCol() : Col(0, 0, 0, 230)) : c, "UI");
        break;
    }
    case ICON_AUDIO: {   /* 2.1.0.76 (Matt, from Gultigargar): a speaker, its cone and two sound waves */
        const float bl = cx - r * 1.25f, cb = cx - r * 0.7f, ct = cx + r * 0.05f, th = r * 0.2f;
        dl->AddRectFilled(P(bl, cy - r * 0.4f), P(cb, cy + r * 0.4f), c);
        dl->AddQuadFilled(P(cb, cy - r * 0.4f), P(ct, cy - r), P(ct, cy + r), P(cb, cy + r * 0.4f), c);
        for (int k = 1; k <= 2; ++k) {
            dl->PathArcTo(P(ct, cy), S(r * (0.15f + 0.45f * k)), -0.8f, 0.8f, 12);
            dl->PathStroke(c, 0, S(th));
        }
        break;
    }
    case ICON_CONN: {    /* 2.1.0.76 (Matt): information, a circled i (was two arrows) */
        const float rr = r * 1.15f, th = r * 0.18f, bw = r * 0.13f;
        dl->AddCircle(P(cx, cy), S(rr), c, 28, S(th));
        dl->AddCircleFilled(P(cx, cy - r * 0.52f), S(r * 0.15f), c, 12);
        dl->AddRectFilled(P(cx - bw, cy - r * 0.22f), P(cx + bw, cy + r * 0.62f), c);
        break;
    }
    case ICON_RESTART: {
        /* rollback.390 (Matt): the gap at 6 o'clock; drawn from just right of it round to just left,
         * the arrowhead there pointing on, anticlockwise (radians, y down) */
        const float a0 = 2.094f, a1 = 7.330f;   /* 120 degrees round to 60 + 360 */
        ImVec2 ctr = P(cx, cy);
        float rr = S(r * 1.1f);
        dl->PathArcTo(ctr, rr, a0, a1, 32);
        dl->PathStroke(c, 0, S(r * 0.32f));
        /* the arrowhead at the arc's start (a0), pointing back along it (anticlockwise) */
        ImVec2 tip(ctr.x + cosf(a0) * rr, ctr.y + sinf(a0) * rr);
        ImVec2 tan(sinf(a0), -cosf(a0));          /* anticlockwise direction at a0 */
        ImVec2 nrm(cosf(a0), sinf(a0));
        float hl = S(r * 0.8f), hw = S(r * 0.6f);
        ImVec2 head(tip.x + tan.x * hl * 0.6f, tip.y + tan.y * hl * 0.6f);
        ImVec2 b1(tip.x - tan.x * hl * 0.4f + nrm.x * hw, tip.y - tan.y * hl * 0.4f + nrm.y * hw);
        ImVec2 b2(tip.x - tan.x * hl * 0.4f - nrm.x * hw, tip.y - tan.y * hl * 0.4f - nrm.y * hw);
        dl->AddTriangleFilled(head, b1, b2, c);
        break;
    }
    }
    return sel;
}

/* rollback.246: an on / off switch after its label ("LABEL  [o ]"); the
 * switch is what is selected and pressed. x, y: the label's left, the
 * row's top (h tall); returns the right end. */
static float ToggleW(const char *label) { return TextW(F.head, 18, label) + 16 + 72; }
static float Toggle(const char *id, float x, float y, float h, const char *label, bool on, std::function<void()> act)
{
    Text(F.head, 18, x, y + (h - 18 * 1.3f) * 0.5f, kDim, label);
    float sx = x + TextW(F.head, 18, label) + 16, sw = 72, sh = 38, sy = y + (h - sh) * 0.5f;
    Item it;
    it.id = id; it.a = P(sx - 6, sy - 6); it.b = P(sx + sw + 6, sy + sh + 6);
    bool hover = F.mouse.x >= it.a.x && F.mouse.x < it.b.x && F.mouse.y >= it.a.y && F.mouse.y < it.b.y;
    if (Takes(id)) {   /* rollback.333 */
        it.act = act;
        F.items.push_back(it);
        if (hover && (ImGui::GetIO().MouseDelta.x != 0 || ImGui::GetIO().MouseDelta.y != 0)) g_op_sel = id;
        if (hover && F.clicked) { g_op_sel = id; F.pending = act; }
    }
    bool sel = Takes(id) && Selected(id);
    float r = sh * 0.5f;
    if (sel) F.dl->AddRect(P(sx - 5, sy - 5), P(sx + sw + 5, sy + sh + 5), kAccent, S(r + 5), 0, S(2.5f));
    F.dl->AddRectFilled(P(sx, sy), P(sx + sw, sy + sh), on ? Col(20, 92, 200) : Col(220, 222, 230, 40), S(r));
    if (!on) F.dl->AddRect(P(sx, sy), P(sx + sw, sy + sh), Col(150, 156, 170), S(r), 0, S(2));
    float kr = on ? r - 5 : r - 9, kx = on ? sx + sw - r : sx + r, ky = sy + r;
    F.dl->AddCircleFilled(P(kx, ky), S(kr), on ? Col(232, 240, 255) : Col(120, 126, 140), 32);
    if (on) {   /* a check */
        F.dl->AddLine(P(kx - 6, ky), P(kx - 1.5f, ky + 5), Col(20, 92, 200), S(3));
        F.dl->AddLine(P(kx - 1.5f, ky + 5), P(kx + 7, ky - 5), Col(20, 92, 200), S(3));
    } else F.dl->AddLine(P(kx - 5, ky), P(kx + 5, ky), Col(230, 232, 240), S(2.5f));   /* a dash */
    return sx + sw;
}

/* letters in boxes; cursor: the box being typed into lit */
static void Boxes(float cx, float y, const char *t, int n, float box, bool cursor, int dash_after = -1, bool mask = false)
{
    float gap = box * 0.18f, dash = dash_after >= 0 ? box * 0.5f : 0.0f;
    float w = n * box + (n - 1) * gap + dash;
    float x = cx - w * 0.5f;
    int len = (int)strlen(t);
    for (int i = 0; i < n; ++i) {
        if (i == dash_after) {
            F.dl->AddRectFilled(P(x + dash * 0.2f, y + box * 0.5f - 2), P(x + dash * 0.8f - gap, y + box * 0.5f + 2), kDim, S(2));
            x += dash;
        }
        bool on = cursor && i == len;
        F.dl->AddRectFilled(P(x, y), P(x + box, y + box), on ? Col(52, 128, 255, 60) : kBox, S(6));
        F.dl->AddRect(P(x, y), P(x + box, y + box), on ? kAccent : kBoxLine, S(6), 0, S(on ? 2.5f : 1.2f));
        if (i < len) {
            char c[2] = { mask ? '*' : t[i], 0 };
            float ts = box * 0.6f;
            /* rollback.466 (Matt): centred on the letter's own outline (the
             * line box sat it high and, for some, to one side) */
            ImFontBaked *bk = F.label->GetFontBaked(S(ts));
            const ImFontGlyph *g = bk ? bk->FindGlyph((ImWchar)(unsigned char)c[0]) : nullptr;
            if (g && g->X1 > g->X0) {
                ImVec2 m = P(x + box * 0.5f, y + box * 0.5f);
                F.dl->AddText(F.label, S(ts), ImVec2(std::floor(m.x - (g->X0 + g->X1) * 0.5f + 0.5f), std::floor(m.y - (g->Y0 + g->Y1) * 0.5f + 0.5f)), kText, c);
            } else
                TextC(F.label, ts, x + box * 0.5f, y + (box - ts * 1.25f) * 0.5f, kText, c);
        } else if (on && fmod(ImGui::GetTime(), 1.0) < 0.6) {
            F.dl->AddRectFilled(P(x + box * 0.3f, y + box * 0.78f), P(x + box * 0.7f, y + box * 0.82f), kAccent);
        }
        x += box + gap;
    }
}

/* an on-screen keypad (for a pad or the mouse): its keys, then Delete and OK */
static void Keypad(const char *keys, int per_row, float cx, float y, float key, std::function<void(char)> type,
                   std::function<void()> del, std::function<void()> ok,
                   std::function<void()> caps = nullptr, bool caps_on = false,   /* rollback.249: a CAPS key */
                   const char *ok_label = "OK")   /* rollback.364: Submit on the PIN pad */
{
    int n = (int)strlen(keys);
    float gap = S(1) * 0 + key * 0.12f;
    float w = per_row * key + (per_row - 1) * gap;
    float x0 = cx - w * 0.5f;
    int i = 0;
    for (int row = 0; i < n; ++row) {
        for (int c = 0; c < per_row && i < n; ++c, ++i) {
            char id[16], lab[2] = { keys[i], 0 };
            _snprintf_s(id, sizeof id, _TRUNCATE, "key:%d", i);   /* rollback.249: by place (CAPS changes the letters) */
            char ch = keys[i];
            Button(id, x0 + c * (key + gap), y + row * (key + gap), key, key, lab, [type, ch] { type(ch); }, true, false, false, true);   /* rollback.359: as written, so Caps Lock off shows lower case */
        }
        if (i >= n) {
            float yy = y + (row + 1) * (key + gap);
            const float bw = key * 3 + gap * 2;
            if (caps) {   /* rollback.359 (Matt): Caps Lock, Save, Delete; Caps Lock lit while on */
                Button("key:caps", x0, yy, bw, key, "Caps Lock", caps, true, caps_on);
                if (ok) Button("key:ok", cx - bw * 0.5f, yy, bw, key, "Save", ok, true, true);
                Button("key:del", x0 + w - bw, yy, bw, key, "Delete", del);
            } else {
                Button("key:del", x0, yy, bw, key, "Delete", del);
                if (ok) Button("key:ok", x0 + w - bw, yy, bw, key, ok_label, ok, true, true);
            }
        }
    }
}

/* progress: the steps, each done, under way or still to come */
static void Steps(float cx, float y, const char *const *names, int n, int at, bool failed = false)
{
    float span = 170.0f, x0 = cx - span * (n - 1) * 0.5f;
    for (int i = 0; i < n; ++i) {
        float x = x0 + span * i;
        if (i) F.dl->AddLine(P(x - span + 16, y), P(x - 16, y), i <= at ? kAccent : kBoxLine, S(2));
        ImU32 c = i < at ? kAccent : i == at ? (failed ? kBad : kAccent) : kBoxLine;
        if (i < at) F.dl->AddCircleFilled(P(x, y), S(12), c, 24);
        else F.dl->AddCircle(P(x, y), S(12), c, 24, S(2.5f));
        if (i == at && !failed) F.dl->AddCircleFilled(P(x, y), S(5 + 2 * (float)fabs(sin(ImGui::GetTime() * 3))), c, 16);
        TextC(F.text, 16, x, y + 20, i <= at ? kText : kDim, names[i]);
    }
}

static void Hints(const char *const *pairs, int n)   /* key, what: along the bottom */
{
    float x = 60, y = 668;
    for (int i = 0; i < n; ++i) {
        const char *k = pairs[i * 2], *w = pairs[i * 2 + 1];
        float kw = TextW(F.label, 16, k) + 16;
        F.dl->AddRectFilled(P(x, y - 2), P(x + kw, y + 22), Col(255, 255, 255, 30), S(4));
        Text(F.label, 16, x + 8, y, kText, k);
        x += kw + 8;
        Text(F.text, 16, x, y, kDim, w);
        x += TextW(F.text, 16, w) + 24;
    }
}

/* Begin: the input and the backdrop. */
static float g_status_y = 630.0f;   /* rollback.466: the room screen puts the message over its buttons */
static void Begin()
{
    ImGuiIO &io = ImGui::GetIO();
    const ImGuiViewport *vp = ImGui::GetMainViewport();
    ImGui::SetNextWindowPos(vp->Pos);
    ImGui::SetNextWindowSize(vp->Size);
    ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(0, 0));
    ImGui::PushStyleVar(ImGuiStyleVar_WindowBorderSize, 0.0f);
    ImGui::Begin("##online_screen", nullptr,
                 ImGuiWindowFlags_NoDecoration | ImGuiWindowFlags_NoBackground | ImGuiWindowFlags_NoMove |
                 ImGuiWindowFlags_NoSavedSettings | ImGuiWindowFlags_NoNav | ImGuiWindowFlags_NoScrollWithMouse |
                 ImGuiWindowFlags_NoBringToFrontOnFocus);
    ImGui::PopStyleVar(2);
    if (!ImGui::IsWindowFocused()) ImGui::SetWindowFocus();
    static bool s_pad;
    Frame keep;
    F = keep;
    F.pad = s_pad;
    F.dl = ImGui::GetWindowDrawList();
    pm::Fonts(&F.title, &F.label, &F.text, &F.head);
    if (!F.title) F.title = ImGui::GetFont();
    if (!F.label) F.label = F.title;
    if (!F.text) F.text = F.title;
    if (!F.head) F.head = F.text;
    float W = vp->Size.x, H = vp->Size.y;
    float lw = W < H * (16.0f / 9.0f) ? W : H * (16.0f / 9.0f), lh = lw * 9.0f / 16.0f;
    F.u = lh / 720.0f;
    F.o = ImVec2(vp->Pos.x + (W - lw) * 0.5f, vp->Pos.y + (H - lh) * 0.5f);
    F.size = ImVec2(lw, lh);
    {   /* rollback.349: black like the main menu (pause_menu.cpp): opaque on the
         * left, fading toward the right so the game shows through; a little
         * less clear at the right end than the main menu's 72, as this page's
         * lists and buttons reach across. Was 4, 8, 18 and a blue glow. */
        const ImU32 bl = Col(0, 0, 0, 236), bm = Col(0, 0, 0, 176), br = Col(0, 0, 0, 110);
        float lx = vp->Pos.x + (W - lw) * 0.5f, mid = lx + lw * 0.55f, top = vp->Pos.y, bot = vp->Pos.y + H;
        if (lx > vp->Pos.x) F.dl->AddRectFilled(vp->Pos, ImVec2(lx, bot), bl);
        F.dl->AddRectFilledMultiColor(ImVec2(lx, top), ImVec2(mid, bot), bl, bm, bm, bl);
        F.dl->AddRectFilledMultiColor(ImVec2(mid, top), ImVec2(lx + lw, bot), bm, br, br, bm);
        if (lx + lw < vp->Pos.x + W) F.dl->AddRectFilled(ImVec2(lx + lw, top), ImVec2(vp->Pos.x + W, bot), br);
    }
    auto key = [](ImGuiKey k) { return ImGui::IsKeyPressed(k, true); };
    auto key1 = [](ImGuiKey k) { return ImGui::IsKeyPressed(k, false); };
    const double now_in = ImGui::GetTime();
    bool kb_up = key(ImGuiKey_UpArrow), kb_down = key(ImGuiKey_DownArrow), kb_left = key(ImGuiKey_LeftArrow), kb_right = key(ImGuiKey_RightArrow);
    bool kb_press = !g_op_typing && (key1(ImGuiKey_Enter) || key1(ImGuiKey_KeypadEnter) || key1(ImGuiKey_Space));
    bool kb_back = !g_op_typing && key1(ImGuiKey_Backspace);
    bool gp_up = key(ImGuiKey_GamepadDpadUp) || key(ImGuiKey_GamepadLStickUp), gp_down = key(ImGuiKey_GamepadDpadDown) || key(ImGuiKey_GamepadLStickDown);
    bool gp_left = key(ImGuiKey_GamepadDpadLeft) || key(ImGuiKey_GamepadLStickLeft), gp_right = key(ImGuiKey_GamepadDpadRight) || key(ImGuiKey_GamepadLStickRight);
    bool gp_a = key1(ImGuiKey_GamepadFaceDown), gp_b = key1(ImGuiKey_GamepadFaceRight), gp_x = key(ImGuiKey_GamepadFaceLeft),
         gp_y = key1(ImGuiKey_GamepadFaceUp), gp_start = key1(ImGuiKey_GamepadStart);
    /* Deduplicate per-action cross-source duplicates (Steam Input Desktop layout
     * sending keyboard keys alongside native SDL3 gamepad input across frames). */
    static double s_gp_act_t[6] = { -1, -1, -1, -1, -1, -1 };
    static double s_kb_act_t[6] = { -1, -1, -1, -1, -1, -1 };
    if (!g_op_typing) {
        auto dedup = [&](int slot, bool &kb, bool &gp, bool gp_held) {
            if (gp || gp_held) {
                if (gp && s_kb_act_t[slot] >= 0.0 && now_in - s_kb_act_t[slot] < 0.15)
                    gp = false;
                s_gp_act_t[slot] = now_in;
                kb = false;
            } else if (kb) {
                if (s_gp_act_t[slot] >= 0.0 && now_in - s_gp_act_t[slot] < 0.20)
                    kb = false;
                else
                    s_kb_act_t[slot] = now_in;
            }
        };
        dedup(0, kb_up,    gp_up,    ImGui::IsKeyDown(ImGuiKey_GamepadDpadUp)    || ImGui::IsKeyDown(ImGuiKey_GamepadLStickUp));
        dedup(1, kb_down,  gp_down,  ImGui::IsKeyDown(ImGuiKey_GamepadDpadDown)  || ImGui::IsKeyDown(ImGuiKey_GamepadLStickDown));
        dedup(2, kb_left,  gp_left,  ImGui::IsKeyDown(ImGuiKey_GamepadDpadLeft)  || ImGui::IsKeyDown(ImGuiKey_GamepadLStickLeft));
        dedup(3, kb_right, gp_right, ImGui::IsKeyDown(ImGuiKey_GamepadDpadRight) || ImGui::IsKeyDown(ImGuiKey_GamepadLStickRight));
        dedup(4, kb_press, gp_a,     ImGui::IsKeyDown(ImGuiKey_GamepadFaceDown));
        dedup(5, kb_back,  gp_b,     ImGui::IsKeyDown(ImGuiKey_GamepadFaceRight));
    }
    if (gp_up || gp_down || gp_left || gp_right || gp_a || gp_b || gp_x || gp_y || gp_start) s_pad = true;
    if (kb_up || kb_down || kb_left || kb_right || io.InputQueueCharacters.Size || io.MouseDelta.x || io.MouseDelta.y) s_pad = false;
    F.pad = s_pad;
    F.up = kb_up || gp_up; F.down = kb_down || gp_down; F.left = kb_left || gp_left; F.right = kb_right || gp_right;
    F.press = gp_a || kb_press;   /* typing: Enter is done */
    F.back = gp_b || kb_back;
    F.del = gp_x || (g_op_typing && key(ImGuiKey_Backspace));
    F.paste = gp_y || ((io.KeyCtrl) && key1(ImGuiKey_V));
    F.done = gp_start || (g_op_typing && (key1(ImGuiKey_Enter) || key1(ImGuiKey_KeypadEnter)));
    F.mouse = io.MousePos;
    F.clicked = ImGui::IsMouseClicked(ImGuiMouseButton_Left);
    if (F.clicked && io.MouseDelta.x == 0.0f && io.MouseDelta.y == 0.0f &&
        s_gp_act_t[4] >= 0.0 && now_in - s_gp_act_t[4] < 0.20)
        F.clicked = false;
    if (g_modal.on && F.back) { ModalClose(); F.back = false; }   /* rollback.333: Back is No */
    F.modal = g_modal.on;
}
/* rollback.333: drawn last (End), over the page */
static void ModalDraw()
{
    if (!g_modal.on) return;
    const ImGuiViewport *vp = ImGui::GetMainViewport();
    F.dl->AddRectFilled(vp->Pos, ImVec2(vp->Pos.x + vp->Size.x, vp->Pos.y + vp->Size.y), Col(0, 0, 0, 150));
    const float bx = 340, bw = 600;
    std::vector<std::string> lines;
    {   /* the text, wrapped (rollback.445: the box grows with it) */
        std::string t = g_modal.text, line;
        size_t i = 0;
        while (i < t.size()) {
            size_t sp = t.find(' ', i);
            std::string word = t.substr(i, sp == std::string::npos ? std::string::npos : sp - i);
            std::string tryl = line.empty() ? word : line + " " + word;
            if (!line.empty() && TextW(F.text, 20, tryl.c_str()) > bw - 60) { lines.push_back(line); line = word; }
            else line = tryl;
            if (sp == std::string::npos) break;
            i = sp + 1;
        }
        if (!line.empty()) lines.push_back(line);
    }
    const float bh = std::max(220.0f, 34.0f + 28.0f * (float)lines.size() + 116.0f), by = 360 - bh * 0.5f;
    F.dl->AddRectFilled(P(bx, by), P(bx + bw, by + bh), Col(14, 20, 36, 250), S(10));
    F.dl->AddRect(P(bx, by), P(bx + bw, by + bh), g_modal.alert ? kAccent : Col(214, 52, 44, 230), S(10), 0, S(2));
    {   float y = by + 34;
        for (const std::string &l : lines) { TextC(F.text, 20, bx + bw * 0.5f, y, kText, l.c_str()); y += 28; }
    }
    if (g_modal.alert) {
        Button("modal:ok", bx + bw * 0.5f - 100, by + bh - 80, 200, 56, "OK", [] { ModalClose(); }, true, true);
    } else {
        /* rollback.363 (Matt): Yes, then No, as DOA3's own Are you sure?
         * (No selected first); No blue when selected, Yes red */
        Button("modal:yes", bx + 70, by + bh - 80, 200, 56, "Yes", [] { auto f = g_modal.yes; ModalClose(); if (f) f(); }, true, false, true);
        Button("modal:no", bx + bw - 270, by + bh - 80, 200, 56, "No", [] { ModalClose(); });
    }
}

/* End: move the selection by where the buttons sit, press, and finish. */
static void End()
{
    ModalDraw();   /* rollback.333 */
    int n = (int)F.items.size(), cur = -1;
    for (int i = 0; i < n; ++i) if (F.items[i].id == g_op_sel) cur = i;
    if (n && cur < 0) { cur = 0; g_op_sel = F.items[0].id; }
    if (n && (F.up || F.down || F.left || F.right)) {
        const Item &c = F.items[cur];
        ImVec2 cc((c.a.x + c.b.x) * 0.5f, (c.a.y + c.b.y) * 0.5f);
        int best = -1;
        float best_d = FLT_MAX;
        for (int pass = 0; pass < ((F.left || F.right) ? 2 : 1) && best < 0; ++pass) {
            for (int i = 0; i < n; ++i) {
                if (i == cur) continue;
                const Item &t = F.items[i];
                ImVec2 tc((t.a.x + t.b.x) * 0.5f, (t.a.y + t.b.y) * 0.5f);
                float dx = tc.x - cc.x, dy = tc.y - cc.y, d;
                if (F.up || F.down) {
                    if (F.up ? dy >= -1 : dy <= 1) continue;
                    d = fabsf(dy) + fabsf(dx) * 2.5f;
                } else {
                    if (F.left ? dx >= -1 : dx <= 1) continue;
                    if (pass == 0) {
                        if (fabsf(dy) > (c.b.y - c.a.y) * 0.6f) continue;   /* along the same line */
                        d = fabsf(dx);
                    } else {
                        if (fabsf(dx) <= fabsf(dy) * 0.5f) continue;        /* cross-column fallback (e.g. room Kick buttons) */
                        d = fabsf(dx) + fabsf(dy) * 2.5f;
                    }
                }
                if (d < best_d) { best_d = d; best = i; }
            }
        }
        if (best >= 0) g_op_sel = F.items[best].id;
    }
    if (F.press && n && !F.pending) {
        for (const Item &it : F.items) if (it.id == g_op_sel) { F.pending = it.act; break; }
    }
    if (g_status[0]) TextC(F.text, 18, 640, g_status_y, Col(150, 196, 255), g_status);
    g_status_y = 630.0f;
    Text(F.text, 13, 60, 700, Col(96, 104, 120), kMenuVersion);
    ImGui::End();
    if (F.pending) { auto f = F.pending; F.pending = nullptr; f(); }
}

} /* namespace osc */

/* ---- text entry, shared by the name, code and PIN pages ---- */
static void EntryAdd(const char *allowed, int max, const char *what, bool upper)
{
    int len = (int)strlen(g_op_text);
    for (; what && *what && len < max; ++what) {
        char c = *what;
        if (upper && c >= 'a' && c <= 'z') c = (char)(c - 'a' + 'A');
        if (c && strchr(allowed, c)) { g_op_text[len++] = c; g_op_text[len] = 0; g_op_problem[0] = 0; }
    }
}
static void EntryDel() { size_t l = strlen(g_op_text); if (l) g_op_text[l - 1] = 0; g_op_problem[0] = 0; }
static void EntryTyped(const char *allowed, int max, bool upper)
{
    ImGuiIO &io = ImGui::GetIO();
    for (int i = 0; i < io.InputQueueCharacters.Size; ++i) {
        unsigned c = io.InputQueueCharacters[i];
        if (c >= 0x20 && c < 0x7F) { char s[2] = { (char)c, 0 }; EntryAdd(allowed, max, s, upper); }
    }
    io.InputQueueCharacters.resize(0);
    if (osc::F.del) EntryDel();
    if (osc::F.paste) { const char *clip = ImGui::GetClipboardText(); EntryAdd(allowed, max, clip, upper); }
}

/* Joining or creating a room needs a player name. Without one, the name page
 * opens first; saving it continues to where the player was going, and
 * leaving the name page any other way drops that. */
static std::function<void()> g_after_name;
static const char *g_after_name_why = "";

static void OpGo(OnlinePage p)
{
    if (p != OP_NAME) g_after_name = nullptr;
    g_op = p;
    g_op_typing = false;
    g_op_problem[0] = 0;
    g_op_sel.clear();
    lobby_clear_message();
}

static bool HaveName() { return lobby_name()[0] != 0; }
static void WithName(const char *why, std::function<void()> then)
{
    if (HaveName()) { then(); return; }
    g_op_text[0] = 0;
    OpGo(OP_NAME);
    g_after_name = std::move(then);
    g_after_name_why = why;
}

/* rollback.249: the Online screen opens on Create room */
static void OnlineDefaultSelection() { if (g_op == OP_MAIN) g_op_sel = "act:create"; }

static void OpConnect(uint32_t session, const char *code, int mode, bool priv, const char *name, int version = -1)
{
    if (mode == LOBBY_JOIN && !HaveName()) {
        std::string c = code ? code : "", n = name ? name : "";
        WithName("Set your player name before you join a room.", [session, c, mode, priv, n, version] {
            OpConnect(session, c.c_str(), mode, priv, n.c_str(), version);
        });
        return;
    }
    /* rollback.445: a room of another installed version: the restarts for it
     * run that version, and the lobby hears that variant first */
    netboot_set_session_version(version);
    lobby_set_variant(version < 0 ? -1 : version == DOA3_VERSION_PLUS ? LOBBY_VARIANT_3PP :
                      version == DOA3_VERSION_PAL ? LOBBY_VARIANT_32 : LOBBY_VARIANT_31);
    _snprintf_s(g_op_pin_for.code, sizeof g_op_pin_for.code, _TRUNCATE, "%s", code ? code : "");
    _snprintf_s(g_op_pin_for.name, sizeof g_op_pin_for.name, _TRUNCATE, "%s", name ? name : "");
    g_op_pin_for.session = session; g_op_pin_for.mode = mode;
    _snprintf_s(g_op_joining, sizeof g_op_joining, _TRUNCATE, "%s", name && name[0] ? name : code ? code : "");
    if (priv) { g_op_text[0] = 0; OpGo(OP_PIN); return; }
    g_op_last_pin = -1;
    g_op_code_watch_retry = session == 0 && mode == LOBBY_JOIN;
    lobby_connect(session, code, mode, -1);
    SetStatus(mode == LOBBY_WATCH ? "Asking to watch..." : "Asking to join...");
}

/* rollback.231: the fights' input delay (the rest of the ping is rollback),
 * Auto or 0-8, stepped by its arrows; saved at once. id: a prefix. */
static void DelayControl(const char *id, float x, float y)
{
    using namespace osc;
    int idx = netplay_delay_auto() ? 0 : netplay_delay_manual() + 1;
    if (idx < 0 || idx > 9) idx = 0;
    auto set = [](int i) {
        if (i < 0) i = 9;
        if (i > 9) i = 0;
        netplay_set_delay(i == 0, i == 0 ? netplay_delay_manual() : i - 1);
        netplay_settings_save();
    };
    char a[32], b[32], v[24];
    _snprintf_s(a, sizeof a, _TRUNCATE, "%s:dl", id);
    _snprintf_s(b, sizeof b, _TRUNCATE, "%s:dr", id);
    if (idx == 0) _snprintf_s(v, sizeof v, _TRUNCATE, "Auto");
    else _snprintf_s(v, sizeof v, _TRUNCATE, "%d frame%s", idx - 1, idx - 1 == 1 ? "" : "s");
    /* rollback.463: smaller (was 50 px arrows, a 170 px value; 282 wide) */
    Text(F.head, 13, x, y - 18, kDim, "INPUT DELAY (FIGHTS)");
    Button(a, x, y, 40, 40, "<", [idx, set] { set(idx - 1); });
    F.dl->AddRectFilled(P(x + 46, y), P(x + 186, y + 40), Col(255, 255, 255, 14), S(6));
    TextC(F.label, 16, x + 116, y + 11, kText, v);
    Button(b, x + 192, y, 40, 40, ">", [idx, set] { set(idx + 1); });
}

/* ---- the pages ---- */
static void PageName()
{
    using namespace osc;
    g_op_typing = true;
    EntryTyped(kNameChars, LOBBY_NAME_LEN, false);   /* rollback.442/444: 12 */
    auto save = [] {
        char nm[LOBBY_NAME_LEN + 1];
        TrimCopy(g_op_text, nm, LOBBY_NAME_LEN);
        if (!nm[0]) { _snprintf_s(g_op_problem, sizeof g_op_problem, _TRUNCATE, "Type a name first."); return; }
        lobby_set_name(nm);
        SetStatus("Name saved");
        std::function<void()> next = std::move(g_after_name);
        OpGo(OP_MAIN);
        if (next) next();
    };
    if (F.done) save();
    TextC(F.title, 44, 640, 90, Col(255, 255, 255), "YOUR NAME");
    if (g_after_name) TextC(F.text, 20, 640, 150, kWarn, g_after_name_why);
    else TextC(F.text, 20, 640, 150, kDim, "What others see in the lobby.");
    Boxes(640, 200, g_op_text, LOBBY_NAME_LEN, 54, true);
    if (ImGui::IsKeyPressed(ImGuiKey_GamepadL3, false)) g_name_caps = !g_name_caps;   /* rollback.249 */
    Keypad(g_name_caps ? kNamePad : kNamePadLower, 13, 640, 300, 52, [](char c) { char s[2] = { c, 0 }; EntryAdd(kNameChars, LOBBY_NAME_LEN, s, false); },
           EntryDel, save, [] { g_name_caps = !g_name_caps; }, g_name_caps);
    if (g_op_problem[0]) TextC(F.text, 18, 640, 600, kBad, g_op_problem);
    static const char *const hk[] = { "Type", "letters", "Backspace", "delete", "Enter", "save", "Esc", "cancel" };
    static const char *const hp[] = { "A", "type", "X", "delete", "L3", "caps", "Start", "save", "B", "cancel" };
    Hints(F.pad ? hp : hk, F.pad ? 5 : 4);
    if (F.back) OpGo(OP_MAIN);
}

static void PageCode()
{
    using namespace osc;
    g_op_typing = true;
    EntryTyped(kCodeChars, LOBBY_CODE_LEN, true);
    auto go = [] {
        if (strlen(g_op_text) != LOBBY_CODE_LEN) { _snprintf_s(g_op_problem, sizeof g_op_problem, _TRUNCATE, "A room code has 6 letters."); return; }
        char code[LOBBY_CODE_LEN + 1];
        strcpy(code, g_op_text);
        OpGo(OP_MAIN);
        OpConnect(0, code, LOBBY_JOIN, false, code);
    };
    if (strlen(g_op_text) == LOBBY_CODE_LEN || F.done) go();
    TextC(F.title, 44, 640, 90, Col(255, 255, 255), "ENTER A ROOM CODE");
    TextC(F.text, 20, 640, 150, kDim, "The 6 letters the host gave you. An open room is joined; a match on is watched.");
    Boxes(640, 200, g_op_text, LOBBY_CODE_LEN, 72, true, 3);
    Keypad(kCodeChars, 11, 640, 320, 56, [](char c) { char s[2] = { c, 0 }; EntryAdd(kCodeChars, LOBBY_CODE_LEN, s, true); },
           EntryDel, nullptr);
    if (g_op_problem[0]) TextC(F.text, 18, 640, 560, kBad, g_op_problem);
    static const char *const hk[] = { "Type", "the code", "Ctrl+V", "paste", "Backspace", "delete", "Esc", "back" };
    static const char *const hp[] = { "A", "type", "X", "delete", "Y", "paste", "B", "back" };
    Hints(F.pad ? hp : hk, 4);
    if (F.back) OpGo(OP_MAIN);
}

/* rollback.365: a row of PIN digit boxes. The digits are centered on their
 * glyph's own box (the font's line box sits them high); a digit that
 * changes slides: stepped up, the new one comes in from above and the old
 * one leaves below; stepped down, the other way. cur: the digit being set
 * (it glows), or -1. row: which row this is, for its animation state. */
static void DigitSlots(int row, float x0, float y, float box, float gap, const char *pin, int cur, bool mask)
{
    using namespace osc;
    struct Slot { char shown, from; double t0; int dir; };
    static Slot st[2][4];
    const float ts = box * 0.6f;
    const double dur = 0.14;
    double now = ImGui::GetTime();
    ImFontBaked *bk = F.label->GetFontBaked(S(ts));
    auto draw = [&](char ch, float cx, float cy, ImU32 col) {
        if (!ch) return;
        if (mask) ch = '*';
        ImFontGlyph *g = bk ? bk->FindGlyph((ImWchar)ch) : nullptr;
        char t[2] = { ch, 0 };
        float gx = g ? (g->X0 + g->X1) * 0.5f / F.u : TextW(F.label, ts, t) * 0.5f;
        float gy = g ? (g->Y0 + g->Y1) * 0.5f / F.u : ts * 0.62f;
        Text(F.label, ts, cx - gx, cy - gy, col, t);
    };
    for (int i = 0; i < 4; ++i) {
        float xi = x0 + i * (box + gap), cx = xi + box * 0.5f, cy = y + box * 0.5f;
        char ch = pin[i] && i < (int)strlen(pin) ? pin[i] : 0;
        Slot &sl = st[row & 1][i];
        if (ch != sl.shown) {
            int up = 1;
            if (ch >= '0' && ch <= '9' && sl.shown >= '0' && sl.shown <= '9') up = ((ch - sl.shown + 10) % 10) <= 5 ? 1 : -1;
            sl.from = sl.shown; sl.dir = up; sl.t0 = now; sl.shown = ch;
        }
        F.dl->AddRectFilled(P(xi, y), P(xi + box, y + box), i == cur ? GlowCol() : Col(0, 0, 0, 150), S(6));
        F.dl->AddRect(P(xi, y), P(xi + box, y + box), i == cur ? kAccent : kBoxLine, S(6), 0, S(i == cur ? 2.5f : 1.2f));
        ImU32 col = i == cur ? Col(255, 255, 255) : kText;
        float e = (float)((now - sl.t0) / dur);
        if (e >= 1.0f || sl.t0 == 0) { draw(ch, cx, cy, col); continue; }
        e = 1.0f - (1.0f - e) * (1.0f - e) * (1.0f - e);   /* ease out */
        F.dl->PushClipRect(P(xi + 2, y + 2), P(xi + box - 2, y + box - 2), true);
        draw(sl.from, cx, cy + sl.dir * e * box, col);            /* the old one leaves */
        draw(ch, cx, cy - sl.dir * (1.0f - e) * box, col);        /* the new one comes in */
        F.dl->PopClipRect();
    }
}

/* rollback.365 (Matt): the PIN is set like the room's own on Create room:
 * four digits, Left / Right move, Up / Down step one, a typed digit sets it
 * and moves on; nothing is sent until Submit (or Enter), so a slip costs no
 * wrong-PIN wait. A on the digits goes to Submit. */
static void PagePin()
{
    using namespace osc;
    static int s_cur;
    g_op_typing = true;   /* Enter and Backspace are the page's */
    if (strlen(g_op_text) != 4 || PinValue(g_op_text) < 0) { _snprintf_s(g_op_text, sizeof g_op_text, _TRUNCATE, "0000"); s_cur = 0; }
    if (g_op_sel != "pin:digits" && g_op_sel != "pin:submit") g_op_sel = "pin:digits";
    auto go = [] {
        int pin = PinValue(g_op_text);
        if (pin < 0) { _snprintf_s(g_op_problem, sizeof g_op_problem, _TRUNCATE, "The PIN has 4 digits."); return; }
        OpGo(OP_MAIN);
        g_op_last_pin = pin;
        g_op_code_watch_retry = g_op_pin_for.session == 0 && g_op_pin_for.mode == LOBBY_JOIN;
        lobby_connect(g_op_pin_for.session, g_op_pin_for.code, g_op_pin_for.mode, pin);
        SetStatus(g_op_pin_for.mode == LOBBY_WATCH ? "Asking to watch..." : "Asking to join...");
    };
    {   ImGuiIO &io = ImGui::GetIO();   /* typed digits, wherever the selection is */
        for (int i = 0; i < io.InputQueueCharacters.Size; ++i) {
            unsigned c = io.InputQueueCharacters[i];
            if (c >= '0' && c <= '9') { g_op_text[s_cur] = (char)c; if (s_cur < 3) s_cur++; g_op_sel = "pin:digits"; g_op_problem[0] = 0; }
        }
        io.InputQueueCharacters.resize(0);
    }
    if (Selected("pin:digits") && !F.modal) {
        char &d = g_op_text[s_cur];
        if (F.up) d = d >= '9' ? '0' : (char)(d + 1);
        if (F.down) d = d <= '0' ? '9' : (char)(d - 1);
        if (F.left && s_cur > 0) s_cur--;
        if (F.right && s_cur < 3) s_cur++;
        if (F.up || F.down) g_op_problem[0] = 0;
        F.up = F.down = F.left = F.right = false;   /* not the selection's */
    }
    if (F.del && s_cur > 0) s_cur--;
    if (F.done) { F.done = false; go(); }
    char sub[96];
    _snprintf_s(sub, sizeof sub, _TRUNCATE, "%s is private: its 4-digit PIN.",
                g_op_pin_for.name[0] ? g_op_pin_for.name : "This room");
    TextC(F.title, 44, 640, 90, Col(255, 255, 255), "ENTER THE PIN");
    TextC(F.text, 20, 640, 150, kDim, sub);
    const float box = 88, gap = box * 0.18f, bw = 4 * box + 3 * gap, bx = 640 - bw * 0.5f, by = 250;
    g_btn_quiet = true;   /* the digit being set shows the selection */
    bool on = Button("pin:digits", bx - 10, by - 10, bw + 20, box + 20, "", [] { g_op_sel = "pin:submit"; });
    DigitSlots(1, bx, by, box, gap, g_op_text, on ? s_cur : -1, false);
    if (on) {   /* the arrows over the digit being set; the mouse may click them or a digit */
        float cx = bx + s_cur * (box + gap) + box * 0.5f;
        F.dl->AddTriangleFilled(P(cx, by - 30), P(cx - 12, by - 16), P(cx + 12, by - 16), kAccent);
        F.dl->AddTriangleFilled(P(cx, by + box + 30), P(cx - 12, by + box + 16), P(cx + 12, by + box + 16), kAccent);
    }
    if (F.clicked) {
        ImVec2 m = F.mouse;
        auto in = [&](float x0, float y0, float x1, float y1) { return m.x >= P(x0, y0).x && m.x < P(x1, y1).x && m.y >= P(x0, y0).y && m.y < P(x1, y1).y; };
        float cx = bx + s_cur * (box + gap) + box * 0.5f;
        char &d = g_op_text[s_cur];
        if (on && in(cx - 24, by - 40, cx + 24, by - 8)) { d = d >= '9' ? '0' : (char)(d + 1); F.pending = nullptr; }
        else if (on && in(cx - 24, by + box + 8, cx + 24, by + box + 40)) { d = d <= '0' ? '9' : (char)(d - 1); F.pending = nullptr; }
        else for (int i = 0; i < 4; ++i) {
            float xi = bx + i * (box + gap);
            if (in(xi, by, xi + box, by + box)) { s_cur = i; g_op_sel = "pin:digits"; F.pending = nullptr; }
        }
    }
    Button("pin:submit", 490, 420, 300, 56, "Submit", go, true, true);
    if (g_op_problem[0]) TextC(F.text, 18, 640, 500, kBad, g_op_problem);
    static const char *const hk[] = { "Up/Down", "digit", "Left/Right", "move", "Enter", "submit", "Esc", "back" };
    static const char *const hp[] = { "Up/Down", "digit", "Left/Right", "move", "A", "to Submit", "B", "back" };
    Hints(F.pad ? hp : hk, 4);
    if (F.back) OpGo(OP_MAIN);
}

/* rollback.244: the room's PIN is edited where it shows. A / Enter on it
 * puts arrows over a digit: Up / Down step it, Left / Right move along,
 * a digit typed sets it and moves on, Backspace moves back; A / Enter
 * again keeps it, B puts back what it was. */
static bool g_pin_edit;
static int  g_pin_digit;
static char g_pin_keep[5];
static float s_pin_bx = 87;   /* rollback.246: where the PIN boxes start (the row is centered) */
static void PinEditBegin()
{
    if (PinValue(g_op_hostpin) < 0) _snprintf_s(g_op_hostpin, sizeof g_op_hostpin, _TRUNCATE, "%04d", netplay_host_pin());
    memcpy(g_pin_keep, g_op_hostpin, 5);
    g_pin_edit = true;
    g_pin_digit = 0;
    g_op_sel = "create:pin";
}
static void PinEditEnd(bool keep)
{
    if (!g_pin_edit) return;
    g_pin_edit = false;
    if (!keep) { memcpy(g_op_hostpin, g_pin_keep, 5); return; }
    int pin = PinValue(g_op_hostpin);
    if (pin >= 0) { netplay_set_host_privacy(1, pin); SetStatus("PIN set"); }
}

/* rollback.343: the pictures the Create room page takes from loadfile.afs:
 * entry 37 (sprite#0E: the mode icons, the lock, the P1-P4 badges) and 68
 * (sprite#17: the Controller S, the arrows) */
enum { kSprIcons = 37, kSprPads = 68 };
enum { kTexLock = 10, kTexBadges = 22, kTexControllerS = 6, kTexArrows = 8 };
enum { kTexWatchCam = 6, kTexFilm = 8 };
enum { kSprPeople = 26, kTexPersonEdge = 10, kTexPerson = 11 };   /* rollback.352: sprite#04's person and its edge */   /* rollback.348, entry 37: the tripod camera (Watch mode), the film strip (Theater) */
/* rollback.348: an icon of entry 37 on a light tile (the icons are dark
 * grey); false when the picture cannot be had */
static bool IconTile(int tex, float x, float y, float size, int alpha = 255)
{
    using namespace osc;
    UiSprite ic = ui_sprite(kSprIcons, tex, tex == kTexLock ? 64 : 128, tex == kTexLock ? 64 : 128);
    if (!ic.id) return false;
    F.dl->AddRectFilled(P(x, y), P(x + size, y + size), Col(176, 188, 210, alpha * 235 / 255), S(size * 0.14f));
    F.dl->AddImage(ImTextureRef(ic.id), P(x + 1, y + 1), P(x + size - 1, y + size - 1), ImVec2(0, 0), ImVec2(1, 1), Col(255, 255, 255, alpha));
    return true;
}
/* a button with an icon before its label; plain when the icon is missing */
static bool IconButton(const char *id, int tex, float x, float y, float w, float h, const char *label, std::function<void()> act)
{
    using namespace osc;
    float isz = h - 16, ts = 20.0f;
    char up[96];
    size_t i = 0;
    for (; label[i] && i + 1 < sizeof up; ++i) up[i] = (label[i] >= 'a' && label[i] <= 'z') ? (char)(label[i] - 32) : label[i];
    up[i] = 0;
    float tw = TextW(F.label, ts, up), gx = x + (w - (isz + 12 + tw)) * 0.5f;
    bool sel = Button(id, x, y, w, h, "", act);
    if (IconTile(tex, gx, y + 8, isz)) Text(F.label, ts, gx + isz + 12, y + (h - ts * 1.3f) * 0.5f, sel ? Col(255, 255, 255) : kText, up);
    else TextC(F.label, ts, x + w * 0.5f, y + (h - ts * 1.3f) * 0.5f, sel ? Col(255, 255, 255) : kText, up);
    return sel;
}
static int TypeIcon(int type)
{
    switch (type) {
    case LOBBY_TYPE_FREEPLAY:   return 0;   /* the DOA3 logo */
    case LOBBY_TYPE_TIMEATTACK: return 1;
    case LOBBY_TYPE_SURVIVAL:   return 2;
    case LOBBY_TYPE_TAG:        return 3;
    case LOBBY_TYPE_SINGLES:    return 5;
    default:                    return 7;   /* Sparring */
    }
}

/* rollback.465 (Matt): Y on the open room brings this page back as Room
 * options: Done in place of Create room, and no fewer players than are in */
static bool g_room_edit;
static bool g_create_pin_show;
/* 2.0.1.21: the GAME VERSION chosen on Create room (DOA3_VERSION_*; -1 the
 * running one), and the version the open room was made with */
static int g_create_version = -1, g_room_version = -1;
/* the version row's pictures. 2.0.1.30 (Matt): the room list's tags (JPN,
 * 3++) in place of Japan's flag and a boxed "++", which read as the
 * player's country; centred on (cx, cy), h tall */
static void VersionMark(int v, float cx, float cy, float h, int alpha)
{
    using namespace osc;
    const char *t = VersionTagText(v);
    const float ts = h * 14 / 22.0f, k = h / 22.0f;
    float w = TextW(F.head, ts, t) + 16 * k;
    if (w < 40 * k) w = 40 * k;
    TagBox(cx - w * 0.5f, cy - h * 0.5f, h, ts, t, alpha);
}
static void PageCreate()
{
    using namespace osc;
    bool priv = netplay_host_private() != 0;
    int type = netplay_room_type(), players = netplay_room_players();
    int min_players = 2;
    if (g_room_edit) {
        npl_status st;
        netplay_get(&st);
        int in = 0;
        for (int k = 0; k < 4; ++k) in += st.pin[k] ? 1 : 0;
        if (st.state == NPL_CONNECTED && in < 2) in = 2;
        if (in > min_players) min_players = in;
    }
    /* rollback.251: four players: VS types and FREE PLAY only */
    auto four_ok = [](int t) { return t == LOBBY_TYPE_SINGLES || t == LOBBY_TYPE_TAG || t == LOBBY_TYPE_FREEPLAY; };
    if (players >= 3 && !four_ok(type)) { netplay_set_room_kind(LOBBY_TYPE_FREEPLAY, players); type = LOBBY_TYPE_FREEPLAY; }   /* rollback.334: three too */
    {   /* rollback.346: once, so the Co-Op switch (the ini's CoOp) and the lobby agree with the default VS Singles */
        static bool s_synced;
        if (!s_synced) { s_synced = true; netplay_set_room_kind(type, players); }
    }
    if (!g_op_hostpin[0]) _snprintf_s(g_op_hostpin, sizeof g_op_hostpin, _TRUNCATE, "%04d", netplay_host_pin());
    if (g_pin_edit && !priv) PinEditEnd(false);
    g_op_typing = g_pin_edit;   /* Enter and Backspace are the editor's */
    bool back = F.back;
    if (g_pin_edit) {
        ImGuiIO &io = ImGui::GetIO();
        for (int i = 0; i < io.InputQueueCharacters.Size; ++i) {
            unsigned c = io.InputQueueCharacters[i];
            if (c >= '0' && c <= '9') {
                g_op_hostpin[g_pin_digit] = (char)c;
                if (g_pin_digit < 3) g_pin_digit++;
            }
        }
        io.InputQueueCharacters.resize(0);
        char &d = g_op_hostpin[g_pin_digit];
        if (F.up) d = d >= '9' ? '0' : (char)(d + 1);
        if (F.down) d = d <= '0' ? '9' : (char)(d - 1);
        if (F.left && g_pin_digit > 0) g_pin_digit--;
        if (F.right && g_pin_digit < 3) g_pin_digit++;
        if (F.del && g_pin_digit > 0) g_pin_digit--;
        F.up = F.down = F.left = F.right = false;   /* not the selection's */
        if (F.done) { PinEditEnd(true); F.done = false; }
        if (back) { PinEditEnd(false); back = false; }
    }
    TextC(F.title, 40, 640, 30, Col(255, 255, 255), g_room_edit ? "ROOM OPTIONS" : "CREATE A ROOM");   /* rollback.345: the line under it went for room */
    /* rollback.226: what the room is for, and how many play; rollback.246:
     * each row and its heading centered */
    /* rollback.345: one column down the middle (inside a 4:3 screen's
     * width): the players, a row of Controller S pictures; the room type, a
     * carousel of the game's mode icons; who can come in. Left / Right on
     * the players or the carousel change them, Up / Down move between.
     * The pictures are the player's loadfile.afs's (ui_sprites.h); the page
     * is drawn plain without them. */
    const double now = ImGui::GetTime();
    const float dt = ImGui::GetIO().DeltaTime > 0.1f ? 0.1f : ImGui::GetIO().DeltaTime;
    auto take = [](const char *id, float x0, float y0, float x1, float y1, std::function<void()> act) {
        Item it;
        it.id = id; it.a = P(x0, y0); it.b = P(x1, y1);
        bool hover = F.mouse.x >= it.a.x && F.mouse.x < it.b.x && F.mouse.y >= it.a.y && F.mouse.y < it.b.y;
        if (!Takes(id)) return false;
        it.act = act;
        F.items.push_back(it);
        if (hover && (ImGui::GetIO().MouseDelta.x != 0 || ImGui::GetIO().MouseDelta.y != 0)) g_op_sel = id;
        if (hover && F.clicked) g_op_sel = id;
        bool sel = Selected(id);
        F.dl->AddRectFilled(it.a, it.b, Col(255, 255, 255, sel ? 26 : 12), S(8));
        F.dl->AddRect(it.a, it.b, sel ? kAccent : kBoxLine, S(8), 0, S(sel ? 2.5f : 1.2f));
        return sel;
    };
    auto arrows = [now](float y, float xl, float xr, bool sel) {   /* flashing while selected */
        float fl = 0.55f + 0.45f * (float)sin(now * 6.0);
        ImU32 ac = Col(255, 255, 255, (int)(255 * (sel ? fl : 0.4f)));
        UiSprite arr = ui_sprite(kSprPads, kTexArrows, 32, 32);
        if (arr.id) {
            /* rollback.364: rows 0-12 only (row 14 starts the texture's next
             * picture, which showed as a lit line under the arrows), and
             * clear of the seam columns 11-12 the two halves share */
            F.dl->AddImage(ImTextureRef(arr.id), P(xl, y - 16), P(xl + 26, y + 16), ImVec2(0, 0), ImVec2(11 / 32.0f, 13 / 32.0f), ac);
            F.dl->AddImage(ImTextureRef(arr.id), P(xr - 26, y - 16), P(xr, y + 16), ImVec2(13 / 32.0f, 0), ImVec2(24 / 32.0f, 13 / 32.0f), ac);
        } else {
            F.dl->AddTriangleFilled(P(xl, y), P(xl + 26, y - 15), P(xl + 26, y + 15), ac);
            F.dl->AddTriangleFilled(P(xr, y), P(xr - 26, y - 15), P(xr - 26, y + 15), ac);
        }
    };
    auto clicked_left = [](float xmid) { return F.mouse.x < P(xmid, 0).x; };
    /* 2.0.1.21 (Matt): with DEAD OR ALIVE 3++ installed too, a GAME VERSION
     * row (JAPAN or ++); the players and the room types shrink to 0.8 to
     * make room for it, and nothing below them moves. 2.0.1.22 (Matt): the
     * row is the first on the page, and starts on the version the game was
     * started with (offline), not the one running. Left / Right pick JAPAN or
     * ++ as they pick Public or Private. The room's version can be chosen
     * when it is created; Room options show it locked (the lobby has it). */
    const bool ver_row = doa3pp_installed() != nullptr;
    const float zs = ver_row ? 0.8f : 1.0f;   /* the players' and room types' pictures */
    const int run_ver = doa3_version_running();
    int ver = g_room_edit ? (g_room_version >= 0 ? g_room_version : run_ver)
                          : (ver_row && g_create_version >= 0 ? g_create_version : doa3_version_home());
    if (ver != DOA3_VERSION_PLUS) ver = DOA3_VERSION_JAPAN;
    if (ver_row) {
        TextC(F.head, 16, 640, 82, kDim, "GAME VERSION");
        const bool can = !g_room_edit;
        /* 2.0.1.23 (Matt): the page opens with the chosen version selected
         * (it opened on JAPAN, glowing beside a chosen ++) */
        if (can && g_op_sel.empty()) g_op_sel = ver == DOA3_VERSION_PLUS ? "create:plus" : "create:japan";
        if (can && !g_pin_edit && !F.modal && (Selected("create:japan") || Selected("create:plus")) && (F.left || F.right)) {
            g_create_version = F.right ? DOA3_VERSION_PLUS : DOA3_VERSION_JAPAN;
            g_op_sel = F.right ? "create:plus" : "create:japan";
            ver = g_create_version;
            F.left = F.right = false;
        }
        const float bw = 150, bh = 38, by = 100;
        static const int kVer[2] = { DOA3_VERSION_JAPAN, DOA3_VERSION_PLUS };
        for (int i = 0; i < 2; ++i) {
            const int v = kVer[i];
            const float bx = i ? 647.0f : 633.0f - bw;
            Button(i ? "create:plus" : "create:japan", bx, by, bw, bh, "", [v] { g_create_version = v; }, can, ver == v);
            VersionMark(v, bx + bw * 0.5f, by + bh * 0.5f, 28, can || ver == v ? 255 : 110);
        }
    }
    {   /* the players: 2 -> 3 -> 4 -> 2 */
        char head[24];
        _snprintf_s(head, sizeof head, _TRUNCATE, "PLAYERS: %d", players);
        TextC(F.head, 16, 640, ver_row ? 148.0f : 92.0f, kDim, head);
        auto set_players = [type, four_ok, min_players](int n) {
            if (n < min_players) n = 4;   /* rollback.465: in Room options, not below the players in */
            if (n > 4) n = min_players;
            netplay_set_room_kind(n >= 3 && !four_ok(type) ? LOBBY_TYPE_FREEPLAY : type, n);   /* rollback.334 */
        };
        const float x0 = 248, x1 = 1032, y0 = ver_row ? 166.0f : 112.0f, y1 = ver_row ? 242.0f : 210.0f;
        bool sel = take("create:players", x0, y0, x1, y1, [players, set_players] { set_players(players + 1); });
        if (sel && F.clicked && F.mouse.y >= P(0, y0).y && F.mouse.y < P(0, y1).y) {   /* the arrows' ends */
            if (clicked_left(x0 + 90)) F.pending = [players, set_players] { set_players(players - 1); };
            else if (!clicked_left(x1 - 90)) F.pending = [players, set_players] { set_players(players + 1); };
            else F.pending = nullptr;   /* the controllers themselves: selected only */
        }
        if (sel && !g_pin_edit && (F.left || F.right)) {
            int n = players + (F.right ? 1 : -1);
            F.left = F.right = false;   /* not the selection's */
            set_players(n);
        }
        /* the row stays centered: each controller slides to its place, a new one pops in */
        static int s_shown = 0;
        static double s_pop[4];
        static float s_x[4];
        const float step = 164 * zs;
        for (int k = 0; k < players; ++k) {
            float tx = 640 + (k - (players - 1) * 0.5f) * step;
            if (k >= s_shown) { s_pop[k] = s_shown ? now : -1.0; s_x[k] = tx; }
            s_x[k] += (tx - s_x[k]) * (dt * 14 > 1 ? 1 : dt * 14);
        }
        s_shown = players;
        UiSprite pad = ui_sprite(kSprPads, kTexControllerS, 256, 256), badge = ui_sprite(kSprIcons, kTexBadges, 64, 32);
        const float cy = (y0 + y1) * 0.5f + 4;
        for (int k = 0; k < players; ++k) {
            float t = (float)((now - s_pop[k]) / 0.18), sc = 1.0f;
            if (t < 1.0f) { float u = (t < 0 ? 0 : t) - 1.0f; sc = 1.0f + 2.7f * u * u * u + 1.7f * u * u; }   /* a little past full size */
            sc *= zs;
            float cx = s_x[k], hw = 62 * sc, hh = 41.5f * sc;   /* the front view: 212 x 142 of the 256 x 256 picture */
            if (pad.id)
                F.dl->AddImage(ImTextureRef(pad.id), P(cx - hw, cy - hh), P(cx + hw, cy + hh), ImVec2(0, 0), ImVec2(212 / 256.0f, 142 / 256.0f));
            else
                F.dl->AddRectFilled(P(cx - hw, cy - hh), P(cx + hw, cy + hh), Col(40, 46, 60), S(14 * sc));
            float bx = cx - 70 * sc, by = cy - 46 * sc;
            if (badge.id) {
                ImVec2 uv0((k & 1) * 0.5f, (k >> 1) * 0.5f);
                F.dl->AddImage(ImTextureRef(badge.id), P(bx, by), P(bx + 40 * sc, by + 20 * sc), uv0, ImVec2(uv0.x + 0.5f, uv0.y + 0.5f));
            } else {
                char b[4] = { 'P', (char)('1' + k), 0 };
                Text(F.label, 18, bx + 4, by, kText, b);
            }
        }
        arrows((y0 + y1) * 0.5f, x0 + 16, x1 - 16, sel);
    }
    {   /* the room type: a carousel, the chosen one in the middle, the rest
         * smaller and fading out to the ends; types a room this size cannot
         * have are dimmed and skipped */
        TextC(F.head, 16, 640, ver_row ? 250.0f : 222.0f, kDim, "ROOM TYPE");
        static const int kRing[] = { LOBBY_TYPE_FREEPLAY, LOBBY_TYPE_SINGLES, LOBBY_TYPE_TAG,   /* Matt's order: */
                                     LOBBY_TYPE_SPARRING, LOBBY_TYPE_TIMEATTACK, LOBBY_TYPE_SURVIVAL };   /* the two-player ones last */
        const int nr = (int)(sizeof kRing / sizeof kRing[0]);
        int at = 0;
        for (int i = 0; i < nr; ++i) if (kRing[i] == type) at = i;
        auto ok = [players, four_ok](int t) { return players < 3 || four_ok(t); };   /* rollback.251: CO-OP and Sparring are two-player */
        auto step_to = [nr, at, players, ok](int dir) {
            for (int j = 1; j < nr; ++j) {
                int t = kRing[((at + dir * j) % nr + nr) % nr];
                if (ok(t)) { netplay_set_room_kind(t, players); return; }
            }
        };
        const float x0 = 248, x1 = 1032, y0 = ver_row ? 268.0f : 242.0f, y1 = 378.0f;
        bool sel = take("create:type", x0, y0, x1, y1, [step_to] { step_to(1); });
        if (sel && !g_pin_edit && (F.left || F.right)) {
            int dir = F.right ? 1 : -1;
            F.left = F.right = false;
            step_to(dir);
        }
        /* the carousel turns to the chosen type the short way round */
        static float s_pos = -1;
        if (s_pos < 0) s_pos = (float)at;
        float d = (float)at - s_pos;
        while (d > nr * 0.5f) d -= nr;
        while (d < -nr * 0.5f) d += nr;
        s_pos += d * (dt * 12 > 1 ? 1 : dt * 12);
        if (s_pos < 0) s_pos += nr;
        if (s_pos >= nr) s_pos -= nr;
        const float sp = 150 * zs, cxm = 640, cym = ver_row ? 312.0f : 292.0f;
        int pick = -1;
        float pick_d = FLT_MAX;
        for (int pass = 0; pass < 2; ++pass)   /* the far ones first, the middle one on top */
            for (int i = 0; i < nr; ++i) {
                float off = (float)i - s_pos;
                while (off > nr * 0.5f) off -= nr;
                while (off < -nr * 0.5f) off += nr;
                float ao = fabsf(off);
                if ((pass == 0) != (ao >= 0.5f) || ao > 2.6f) continue;
                float sc = (1.0f - 0.24f * (ao < 2 ? ao : 2.0f)) * zs;
                float fade = ao < 1.4f ? 1.0f : 1.0f - (ao - 1.4f) / 1.2f;
                if (fade <= 0) continue;
                int t = kRing[i];
                bool en = ok(t);
                float cx = cxm + off * sp, half = 44 * sc;
                int a = (int)(255 * fade * (en ? 1.0f : 0.35f));
                UiSprite ic = ui_sprite(kSprIcons, TypeIcon(t), 128, 128);
                F.dl->AddRectFilled(P(cx - half, cym - half), P(cx + half, cym + half), Col(176, 188, 210, (int)(a * (ao < 0.5f ? 0.92f : 0.6f))), S(10 * sc));
                if (ic.id)
                    F.dl->AddImage(ImTextureRef(ic.id), P(cx - half + 2, cym - half + 2), P(cx + half - 2, cym + half - 2), ImVec2(0, 0), ImVec2(1, 1), Col(255, 255, 255, a));
                if (ao < 0.5f) {
                    char up[40];
                    size_t k = 0;
                    for (const char *c = lobby_type_names[t]; *c && k + 1 < sizeof up; ++c) up[k++] = (*c >= 'a' && *c <= 'z') ? (char)(*c - 32) : *c;
                    up[k] = 0;
                    TextC(F.label, 20, cx, cym + half + 6, sel ? Col(255, 255, 255) : kText, up);
                }
                if (F.clicked && en) {   /* a click on an icon picks it */
                    ImVec2 a0 = P(cx - half, cym - half), a1 = P(cx + half, cym + half);
                    if (F.mouse.x >= a0.x && F.mouse.x < a1.x && F.mouse.y >= a0.y && F.mouse.y < a1.y && ao < pick_d) { pick = t; pick_d = ao; }
                }
            }
        if (sel && F.clicked) {
            if (pick >= 0) F.pending = [pick, players] { netplay_set_room_kind(pick, players); };
            else if (F.mouse.y >= P(0, y0).y && F.mouse.y < P(0, y1).y && clicked_left(x0 + 90)) F.pending = [step_to] { step_to(-1); };
            else if (F.mouse.y >= P(0, y0).y && F.mouse.y < P(0, y1).y && !clicked_left(x1 - 90)) F.pending = [step_to] { step_to(1); };
            else F.pending = nullptr;
        }
        arrows(cym, x0 + 16, x1 - 16, sel);
    }
    /* rollback.364 (Matt): ROOM PRIVACY (was WHO CAN COME IN); Left / Right
     * pick Public or Private the way they set the players and the room type,
     * and Private no longer opens the PIN: Down goes to it, A edits it */
    TextC(F.head, 16, 640, 388, kDim, "ROOM PRIVACY");
    auto go_public = [] { netplay_set_host_privacy(0, netplay_host_pin()); };
    auto go_private = [] {
        if (netplay_host_private()) return;
        int pin = netplay_host_pin();
        if (pin == 0) pin = (int)((GetTickCount() ^ (GetTickCount() >> 7) ^ (unsigned)rand() * 7919u) % 10000u);   /* not 0000 */
        _snprintf_s(g_op_hostpin, sizeof g_op_hostpin, _TRUNCATE, "%04d", pin);
        netplay_set_host_privacy(1, pin);
    };
    if (!g_pin_edit && !F.modal && (Selected("create:public") || Selected("create:private")) && (F.left || F.right)) {
        if (F.right) { go_private(); g_op_sel = "create:private"; }
        else { go_public(); g_op_sel = "create:public"; }
        F.left = F.right = false;
        priv = netplay_host_private() != 0;
    }
    Button("create:public", 413, 406, 220, 42, "Public", go_public, true, !priv);
    Button("create:private", 647, 406, 220, 42, "Private", go_private, true, priv);
    {   /* rollback.343: the lock before "PRIVATE" */
        UiSprite lk = ui_sprite(kSprIcons, kTexLock, 64, 64);
        if (lk.id) {
            float lx = 647 + 110 - TextW(F.label, 20, "PRIVATE") * 0.5f - 36;
            F.dl->AddImage(ImTextureRef(lk.id), P(lx, 413), P(lx + 28, 441));
        }
    }
    {   /* rollback.352: three people before "PUBLIC" (Matt's idea): sprite#04's
         * person (loadfile.afs 26, texture 11, white, A8) over its dark edge
         * (texture 10), the two behind smaller and grey */
        UiSprite edge = ui_sprite(kSprPeople, kTexPersonEdge, 16, 32), body = ui_sprite(kSprPeople, kTexPerson, 16, 32);
        if (edge.id && body.id) {
            const ImVec2 uv1(14 / 16.0f, 26 / 32.0f);   /* the figure, 14 x 26 */
            auto person = [&](float cx, float top, float h, ImU32 tint) {
                float w = h * 14 / 26.0f;
                F.dl->AddImage(ImTextureRef(edge.id), P(cx - w * 0.5f, top), P(cx + w * 0.5f, top + h), ImVec2(0, 0), uv1);
                F.dl->AddImage(ImTextureRef(body.id), P(cx - w * 0.5f, top), P(cx + w * 0.5f, top + h), ImVec2(0, 0), uv1, tint);
            };
            const float h = 28, gw = 2 * 0.42f * h + 0.82f * h * 14 / 26.0f;   /* the group's width */
            float gx = 413 + 110 - TextW(F.label, 20, "PUBLIC") * 0.5f - 10 - gw, cx = gx + gw * 0.5f, top = 413;
            for (int side = -1; side <= 1; side += 2) person(cx + side * 0.42f * h, top, 0.82f * h, Col(170, 170, 170));
            person(cx, top, h, Col(255, 255, 255));
        }
    }
    if (priv) {
        const float box = 56, gap = box * 0.18f, bw = 4 * box + 3 * gap;
        bool rp = netplay_replay_private() != 0;
        const char *rl = "PRIVATE REPLAY";
        float lw = TextW(F.head, 18, "PIN") + 16;
        /* rollback.347: PRIVATE REPLAY first, then the PIN and Show;
         * rollback.351: the PIN's boxes centered, the others either side */
        const float bx = 640 - bw * 0.5f;
        const float rx = bx - 8 - lw - 36 - ToggleW(rl);
        Text(F.head, 18, bx - 8 - lw, 476 + (56 - 18 * 1.3f) * 0.5f, kDim, "PIN");
        s_pin_bx = bx;
        g_btn_quiet = g_pin_edit;   /* rollback.364: while editing, only the digit being set glows */
        Button("create:pin", bx - 8, 472, bw + 16, box + 8, "", [] {
            if (g_pin_edit) PinEditEnd(true); else PinEditBegin();
        });
        DigitSlots(0, bx, 476, box, gap, g_op_hostpin, g_pin_edit ? g_pin_digit : -1, !g_create_pin_show && !g_pin_edit);   /* rollback.365 */
        if (g_pin_edit) {   /* the arrows over the digit being set; the mouse may click them or a digit */
            float x = bx + g_pin_digit * (box + gap), cx = x + box * 0.5f;
            ImU32 c = kAccent;
            (void)x;
            /* rollback.364: smaller and closer, clear of Public / Private */
            F.dl->AddTriangleFilled(P(cx, 459), P(cx - 9, 470), P(cx + 9, 470), c);
            F.dl->AddTriangleFilled(P(cx, 549), P(cx - 9, 538), P(cx + 9, 538), c);
            if (F.clicked) {
                ImVec2 m = F.mouse;
                auto in = [&](float x0, float y0, float x1, float y1) { return m.x >= P(x0, y0).x && m.x < P(x1, y1).x && m.y >= P(x0, y0).y && m.y < P(x1, y1).y; };
                char &d = g_op_hostpin[g_pin_digit];
                if (in(cx - 20, 452, cx + 20, 474)) { d = d >= '9' ? '0' : (char)(d + 1); F.pending = nullptr; }
                else if (in(cx - 20, 534, cx + 20, 556)) { d = d <= '0' ? '9' : (char)(d - 1); F.pending = nullptr; }
                else for (int i = 0; i < 4; ++i) {
                    float xi = bx + i * (box + gap);
                    if (in(xi, 476, xi + box, 476 + box)) { g_pin_digit = i; F.pending = nullptr; }
                }
            }
        }
        float sx = bx - 8 + bw + 16 + 28;
        Button("create:show", sx, 476, 160, 56, g_create_pin_show ? "Hide" : "Show", [] { g_create_pin_show = !g_create_pin_show; });
        Toggle("create:replay", rx, 476, 56, rl, rp, [rp] {   /* rollback.246: a switch */
            netplay_set_replay_private(rp ? 0 : 1);
            netplay_settings_save();
        });
        TextC(F.text, 15, 640, 566, g_pin_edit ? kText : kDim,
              g_pin_edit ? "Up / Down change the digit, Left / Right move, or type the digits; A / Enter keeps the PIN." :
              rp ? "A / Enter on the PIN changes it. Private replay: spectators and replay viewers need the PIN too."
                 : "A / Enter on the PIN changes it. Anyone may watch the match and its replay; only players need the PIN.");
        if (!g_pin_edit && ImGui::IsKeyPressed(ImGuiKey_GamepadFaceUp, false)) g_create_pin_show = !g_create_pin_show;
    }
    Button("create:go", 440, 588, 400, 42, g_room_edit ? "Done" : "Create room", [ver, run_ver] {
        PinEditEnd(true);
        if (netplay_host_private() && PinValue(g_op_hostpin) < 0) { SetStatus("Set a 4-digit PIN first"); return; }
        if (g_room_edit) {   /* rollback.465: the open room takes the new options */
            netplay_host_update_lobby();
            g_room_edit = false;
            SetStatus("Room options changed");
            OpGo(OP_MAIN);
            return;
        }
        lobby_announce_next_host();     /* 2.0.1.36: a public room is told to the games offline (server 6) */
        netplay_host(netplay_port());   /* (resets the room's version to the running one) */
        g_room_version = ver;
        if (ver != run_ver) {   /* 2.0.1.21: a room of the other installed version: the lobby
                                 * lists it as that version, and the restart into the match
                                 * runs it, as joining such a room does (OpConnect) */
            netboot_set_session_version(ver);
            lobby_set_variant(ver == DOA3_VERSION_PLUS ? LOBBY_VARIANT_3PP : LOBBY_VARIANT_31);
            fprintf(stderr, "[ONLINE] hosting a %s room\n", doa3_version_title(ver));
            fflush(stderr);
        }
        SetStatus("Opening a room...");
        OpGo(OP_MAIN);
    }, true, true);
    /* rollback.346: Up / Down go section by section (the nearest-button rule
     * took Down from the room types past Public / Private to Create room) */
    if (!g_pin_edit && !F.modal && (F.up || F.down)) {
        const char *to = nullptr, *who = priv ? "create:private" : "create:public";
        /* 2.0.1.22: the version row above the players */
        const char *vrow = ver_row && !g_room_edit ? (ver == DOA3_VERSION_PLUS ? "create:plus" : "create:japan") : nullptr;
        if (Selected("create:japan") || Selected("create:plus")) { if (F.down) to = "create:players"; }
        else if (Selected("create:players")) to = F.down ? "create:type" : vrow;
        else if (Selected("create:type")) to = F.up ? "create:players" : who;
        else if ((Selected("create:public") || Selected("create:private")) && F.up) to = "create:type";
        else if ((Selected("create:public") || Selected("create:private")) && F.down) to = priv ? "create:pin" : "create:go";   /* rollback.364 */
        else if (Selected("create:go") && F.up) to = priv ? "create:pin" : who;
        if (to) { g_op_sel = to; F.up = F.down = false; }
    }
    if (g_pin_edit) {
        static const char *const hk[] = { "Up/Down", "change", "0-9", "type", "Enter", "keep", "Esc", "undo" };
        static const char *const hp[] = { "Up/Down", "change", "Left/Right", "digit", "A", "keep", "B", "undo" };
        Hints(F.pad ? hp : hk, 4);
    } else {
        static const char *const hk[] = { "Arrows", "choose", "Enter", "select", "Backspace", "back" };
        static const char *const hp[] = { "D-pad", "choose", "A", "select", "Y", "show PIN", "B", "back" };
        static const char *const hkp[] = { "Left/Right", "players", "Up/Down", "choose", "Backspace", "back" };   /* rollback.343 */
        static const char *const hpp[] = { "Left/Right", "players", "Up/Down", "choose", "B", "back" };
        static const char *const hkt[] = { "Left/Right", "room type", "Up/Down", "choose", "Backspace", "back" };   /* rollback.345 */
        static const char *const hpt[] = { "Left/Right", "room type", "Up/Down", "choose", "B", "back" };
        static const char *const hkv[] = { "Left/Right", "game version", "Up/Down", "choose", "Backspace", "back" };   /* 2.0.1.21 */
        static const char *const hpv[] = { "Left/Right", "game version", "Up/Down", "choose", "B", "back" };
        if (Selected("create:players")) Hints(F.pad ? hpp : hkp, 3);
        else if (Selected("create:type")) Hints(F.pad ? hpt : hkt, 3);
        else if (Selected("create:japan") || Selected("create:plus")) Hints(F.pad ? hpv : hkv, 3);
        else Hints(F.pad ? hp : hk, F.pad ? 4 : 3);
    }
    if (g_pin_edit) {   /* the editor keeps the selection; a click elsewhere keeps the PIN */
        ImVec2 m = F.mouse;
        float x0 = s_pin_bx - 8, x1 = s_pin_bx + 4 * 56 + 3 * 56 * 0.18f + 8;
        bool on_pin = m.x >= P(x0, 442).x && m.x < P(x1, 562).x && m.y >= P(x0, 442).y && m.y < P(x0, 562).y;
        if (F.clicked && !on_pin) PinEditEnd(true);
        else g_op_sel = "create:pin";
    }
    if (back) {
        g_create_pin_show = false;
        if (g_room_edit) { netplay_host_update_lobby(); g_room_edit = false; }   /* rollback.465: Back keeps the changes too */
        OpGo(OP_MAIN);
    }
}

/* rollback.244: the saved replays, in the lobby list's manner; Auto-save
 * is Save replays (rollback.216) */
static void PageReplays()
{
    using namespace osc;
    static netboot_replay s_list[200];
    static int s_n = -1, s_first;
    static double s_read_at;
    g_op_typing = false;
    double now = ImGui::GetTime();
    if (s_n < 0 || now - s_read_at > 2.0) { s_n = netboot_replay_list(s_list, 200); s_read_at = now; }
    {   /* rollback.348: the film strip before the title */
        float x = IconTile(kTexFilm, 60, 40, 84) ? 160.0f : 60.0f;
        Text(F.title, 52, x, 40, Col(255, 255, 255), "REPLAYS");
        Text(F.head, 20, x + 4, 104, kDim, "YOUR NETPLAY SESSIONS");
    }
    bool save = netboot_save_replays() != 0;
    /* rollback.246: Back and the switch on one line, so Left / Right go
     * between them and Up from the list reaches them */
    Button("rep:back", 60, 140, 200, 58, "Back", [] { OpGo(OP_MAIN); });
    {   const char *lab = "AUTO-SAVE REPLAYS";
        Toggle("rep:auto", 1220 - ToggleW(lab), 140, 58, lab, save, [save] {
            netboot_set_save_replays(save ? 0 : 1);
            SetStatus(save ? "Replays are no longer saved" : "Replays are automatically saved"); });
    }
    {   char cnt[48];
        _snprintf_s(cnt, sizeof cnt, _TRUNCATE, "%d saved", s_n > 0 ? s_n : 0);
        Text(F.text, 18, 1220 - TextW(F.text, 18, cnt), 230, kDim, cnt);
    }
    const float tx = 60, tw = 1160, ty = 280, rh = 44;
    Text(F.head, 16, tx + 16, ty, kDim, "DATE");
    Text(F.head, 16, tx + 230, ty, kDim, "TYPE");   /* rollback.246 */
    Text(F.head, 16, tx + 480, ty, kDim, "LENGTH");   /* rollback.348: 40 over for the icons */
    Text(F.head, 16, tx + 570, ty, kDim, "PLAYER 1 (3)");
    Text(F.head, 16, tx + 830, ty, kDim, "PLAYER 2 (4)");
    F.dl->AddLine(P(tx, ty + 26), P(tx + tw, ty + 26), kBoxLine, S(1));
    const int per = 6;
    int sel_row = -1;
    for (int i = 0; i < s_n; ++i) {
        char id[24];
        _snprintf_s(id, sizeof id, _TRUNCATE, "rep:%d", i);
        if (g_op_sel == id) sel_row = i;
    }
    if (sel_row >= 0) {
        if (sel_row < s_first) s_first = sel_row;
        if (sel_row >= s_first + per) s_first = sel_row - per + 1;
    }
    if (s_first > s_n - per) s_first = s_n - per;
    if (s_first < 0) s_first = 0;
    for (int i = s_first; i < s_n && i < s_first + per; ++i) {
        const netboot_replay &r = s_list[i];
        char id[24], when[48], len[24], p1[96], p2[96];
        _snprintf_s(id, sizeof id, _TRUNCATE, "rep:%d", i);
        float y = ty + 34 + (i - s_first) * (rh + 6);
        std::string file = r.file;
        const int game = r.game;
        bool sel = Button(id, tx, y, tw, rh, "", [file, game] {
            /* 2.0.0: a replay plays on the version it was recorded on */
            if (game >= 0 && game != DOA3_VERSION_JAPAN && !(game == DOA3_VERSION_PLUS && doa3pp_installed())) {
                Notice(game == DOA3_VERSION_PLUS ? "This replay requires the DEAD OR ALIVE 3++ mod to be installed." :
                       "This replay is for a version of DEAD OR ALIVE 3 this game does not have.");
                return;
            }
            netboot_play_replay(file.c_str());
            SetStatus("Could not start the replay");
        });
        ImU32 tc = sel ? Col(255, 255, 255) : kText;
        unsigned secs = r.frames / 60u;
        _snprintf_s(when, sizeof when, _TRUNCATE, "%04u-%02u-%02u %02u:%02u", r.year, r.month, r.day, r.hour, r.minute);
        _snprintf_s(len, sizeof len, _TRUNCATE, "%u:%02u", secs / 60u, secs % 60u);
        /* rollback.246: the names (older replays: the player keys) */
        if (r.name1[0]) _snprintf_s(p1, sizeof p1, _TRUNCATE, "%s%s", r.name1, r.mine == 1 ? " (you)" : "");
        else _snprintf_s(p1, sizeof p1, _TRUNCATE, "%08X%s", r.p1, r.mine == 1 ? " (you)" : "");
        if (r.name2[0]) _snprintf_s(p2, sizeof p2, _TRUNCATE, "%s%s", r.name2, r.mine == 2 ? " (you)" : "");
        else _snprintf_s(p2, sizeof p2, _TRUNCATE, "%08X%s", r.p2, r.mine == 2 ? " (you)" : "");
        if (r.players >= 3) {   /* rollback.251: players 3 and 4 after 1 and 2 (rollback.334: no 4th of three) */
            char a[96], b[96];
            _snprintf_s(a, sizeof a, _TRUNCATE, "%s, %s%s", p1, r.name3[0] ? r.name3 : "P3", r.mine == 3 ? " (you)" : "");
            if (r.players == 4) _snprintf_s(b, sizeof b, _TRUNCATE, "%s, %s%s", p2, r.name4[0] ? r.name4 : "P4", r.mine == 4 ? " (you)" : "");
            else _snprintf_s(b, sizeof b, _TRUNCATE, "%s", p2);
            memcpy(p1, a, sizeof p1); memcpy(p2, b, sizeof p2);
        }
        Text(F.label, 18, tx + 16, y + 11, tc, when);
        if (r.game >= 0) {   /* 2.0.0 (Matt): the game it was played on, as the lobby's tag, ending 8 before the type */
            const int v = r.game == DOA3_VERSION_PLUS ? LOBBY_VARIANT_3PP : r.game == DOA3_VERSION_PAL ? LOBBY_VARIANT_32 : LOBBY_VARIANT_31;
            float w = TextW(F.head, 14, lobby_variant_tags[v]) + 16;
            if (w < 40) w = 40;
            TagVariant(tx + 222 - w, y + 11, v);
        }
        {   float kx = tx + 230;   /* rollback.348: the type's icon before it */
            if (r.room >= 0 && r.room < LOBBY_TYPES && IconTile(TypeIcon(r.room), kx, y + 6, rh - 12)) kx += rh - 12 + 8;
            const char *rt = r.room >= 0 && r.room < LOBBY_TYPES ? lobby_type_names[r.room] : "-";
            Text(F.text, 18, kx, y + 11, tc, rt);
            if (r.d2) Tag2U(kx + TextW(F.text, 18, rt) + 10, y + 11); }   /* rollback.402 */
        Text(F.text, 18, tx + 480, y + 11, tc, len);
        {   /* rollback.450: names kept inside their columns (cut, or scrolling on the selected row) */
            const float watch_x = tx + tw - 16 - TextW(F.label, 18, "Watch") - (rh - 12) - 10;
            TextFit(F.text, 18, tx + 570, y + 11, 830 - 570 - 16, tc, p1, sel);
            TextFit(F.text, 18, tx + 830, y + 11, watch_x - (tx + 830) - 16, tc, p2, sel);
        }
        Text(F.label, 18, tx + tw - 16 - TextW(F.label, 18, "Watch"), y + 11, sel ? Col(255, 255, 255) : kAccent, "Watch");
        IconTile(kTexFilm, tx + tw - 16 - TextW(F.label, 18, "Watch") - (rh - 12) - 10, y + 6, rh - 12);   /* rollback.348 */
    }
    if (s_n <= 0) {
        TextC(F.label, 24, 640, 400, kText, "No replays yet.");
        TextC(F.text, 18, 640, 440, kDim, save ? "Each netplay session from now on is saved here."
                                               : "Turn Auto-save replays on to keep each netplay session here.");
    } else if (s_n > per) {
        char more[48];
        _snprintf_s(more, sizeof more, _TRUNCATE, "%d-%d of %d", s_first + 1, s_first + per < s_n ? s_first + per : s_n, s_n);
        Text(F.text, 16, 1220 - TextW(F.text, 16, more), 640, kDim, more);
    }
    static const char *const hk[] = { "Arrows", "choose", "Enter", "watch", "Backspace", "back" };
    static const char *const hp[] = { "D-pad", "choose", "A", "watch", "B", "back" };
    Hints(F.pad ? hp : hk, 3);
    if (F.back) OpGo(OP_MAIN);
}

/* the sessions */
static void PageMain(const lobby_info &li, const npl_status &nl)
{
    using namespace osc;
    static DWORD s_refresh;
    static lobby_entry list[LOBBY_LIST_MAX];
    g_op_typing = false;
    if (li.online && (!s_refresh || GetTickCount() - s_refresh > 3000)) { lobby_refresh(); s_refresh = GetTickCount(); }
    Text(F.title, 52, 60, 40, Col(255, 255, 255), "ONLINE");
    Text(F.head, 20, 64, 104, kDim, "DEAD OR ALIVE 3");
    /* the buttons; rollback.249: Create room, Enter code, Replays and the
     * name in one row (the input delay is on the room's page now) */
    /* rollback.225: both always pressable; without the lobby a room still opens (listed once it answers, and
     * its direct code works meanwhile), and a code says why it cannot be used */
    Button("act:create", 60, 140, 278, 58, "Create room", [] {
        WithName("Set your player name before you create a room.", [] {
            g_op_hostpin[0] = 0;
            g_create_version = -1;   /* 2.0.1.22: the version row starts on the version started with */
            OpGo(OP_CREATE);
        });
    });
    bool online = li.online;
    Button("act:code", 354, 140, 278, 58, "Enter code", [online] {
        if (!online) { SetStatus("The lobby is not reachable, so room codes cannot be used now."); return; }
        WithName("Set your player name before you join a room.", [] { g_op_text[0] = 0; OpGo(OP_CODE); });
    });
    Button("act:replays", 648, 140, 278, 58, "Replays", [] { OpGo(OP_REPLAYS); });   /* rollback.244: was More; rollback.349: no icon (the only one in the row) */
    {   /* 2.0.1.36 (Matt): offline, a notice when someone makes a public room */
        const char *lab = "NOTIFICATIONS";
        bool on = netplay_notifications() != 0;
        Toggle("notify", 1220 - ToggleW(lab), 86, 44, lab, on, [on] {
            netplay_set_notifications(on ? 0 : 1);
            netplay_settings_save();
        });
    }
    {   /* the name (was a chip at the top right) */
        char who[48];
        const char *nm = lobby_name();
        _snprintf_s(who, sizeof who, _TRUNCATE, "%s", nm[0] ? nm : "Set your name");
        Button("chip", 942, 140, 278, 58, "", [] { _snprintf_s(g_op_text, sizeof g_op_text, _TRUNCATE, "%s", lobby_name()); OpGo(OP_NAME); });
        ImU32 c = Selected("chip") ? Col(255, 255, 255) : kText;
        if (nm[0]) {
            TextC(F.text, 13, 942 + 139, 147, Selected("chip") ? Col(220, 230, 255) : kDim, "PLAYING AS");
            TextC(F.label, 20, 942 + 139, 165, c, who);
        } else TextC(F.label, 20, 942 + 139, 156, c, "SET YOUR NAME");
    }
    /* the filter */
    static const char *const kFilt[] = { "All", "Open", "Playing", "Finished" };   /* rollback.240: Finished */
    /* rollback.249: LB / RB step through them (round), keys 1-4 pick one */
    if (ImGui::IsKeyPressed(ImGuiKey_GamepadL1, false)) { g_op_filter = (g_op_filter + 3) % 4; F.pad = true; }
    if (ImGui::IsKeyPressed(ImGuiKey_GamepadR1, false)) { g_op_filter = (g_op_filter + 1) % 4; F.pad = true; }
    for (int i = 0; i < 4; ++i)
        if (ImGui::IsKeyPressed((ImGuiKey)(ImGuiKey_1 + i), false) || ImGui::IsKeyPressed((ImGuiKey)(ImGuiKey_Keypad1 + i), false)) g_op_filter = i;
    for (int i = 0; i < 4; ++i) {
        char id[16];
        _snprintf_s(id, sizeof id, _TRUNCATE, "filt:%d", i);
        bool on = g_op_filter == i;
        float x = 60 + i * 130;
        Button(id, x, 220, 120, 40, kFilt[i], [i] { g_op_filter = i; }, true, on);   /* the filter on: filled */
        if (on) F.dl->AddRectFilled(P(x + 10, 262), P(x + 110, 265), kAccent);
    }
    int n = lobby_list(list, LOBBY_LIST_MAX);
    std::vector<const lobby_entry *> rows;
    for (int i = 0; i < n; ++i) {
        int st = list[i].state;
        if (g_op_filter == 1 && st != 1) continue;
        if (g_op_filter == 2 && st != 2) continue;
        if (g_op_filter == 3 && st != 3) continue;
        rows.push_back(&list[i]);
    }
    /* rollback.240: Open rooms first, then Playing, then Finished; within
     * each, by type in the Create room order */
    std::stable_sort(rows.begin(), rows.end(), [](const lobby_entry *a, const lobby_entry *b) {
        auto rank = [](int st) { return st == 1 ? 0 : st == 2 ? 1 : st == 3 ? 2 : 3; };
        bool oa = a->variant != LOBBY_VARIANT_UNKNOWN && a->variant != LOBBY_VARIANT_THIS,
             ob = b->variant != LOBBY_VARIANT_UNKNOWN && b->variant != LOBBY_VARIANT_THIS;   /* rollback.432: other games last */
        /* 2.0.1.25 (Matt): the status first, so every open room shows first
         * whatever its version; within each status the running version's
         * rooms first */
        /* 2.0.1.32 (Matt): then public rooms before private ones (most players
         * have no PIN), then the version, then the type; ties keep the
         * server's order (oldest room first) */
        int ra = rank(a->state), rb = rank(b->state);
        if (ra != rb) return ra < rb;
        if ((a->priv != 0) != (b->priv != 0)) return b->priv != 0;
        if (oa != ob) return ob;
        return a->type < b->type;
    });
    {   char cnt[64];
        if (li.online) _snprintf_s(cnt, sizeof cnt, _TRUNCATE, "%d online, %d hosting", li.games, li.hosting);
        else _snprintf_s(cnt, sizeof cnt, _TRUNCATE, "%s", li.configured ? "Reaching the lobby..." : "");
        Text(F.text, 18, 1220 - TextW(F.text, 18, cnt), 230, kDim, cnt);
    }
    /* the table */
    const float tx = 60, tw = 1160, ty = 280, rh = 44;
    Text(F.head, 16, tx + 118, ty, kDim, "HOST");   /* rollback.360: after the lock's column; rollback.448: and the game's tag */
    Text(F.head, 16, tx + 380, ty, kDim, "TYPE");
    Text(F.head, 16, tx + 700, ty, kDim, "PLAYERS");   /* 2.0.1.24 (Matt): in / the room's size */
    Text(F.head, 16, tx + 820, ty, kDim, "STATUS");
    Text(F.head, 16, tx + 980, ty, kDim, "WATCHING");
    F.dl->AddLine(P(tx, ty + 26), P(tx + tw, ty + 26), kBoxLine, S(1));
    static int s_first;
    const int per = 6;   /* 2.0.1.33 (Matt): six rows fit (was 5) */
    int sel_row = -1;
    auto row_id = [&rows](int i) {
        char id[24];
        _snprintf_s(id, sizeof id, _TRUNCATE, "room:%08X", rows[i]->session);
        return std::string(id);
    };
    for (int i = 0; i < (int)rows.size(); ++i)
        if (g_op_sel == row_id(i)) sel_row = i;
    /* 2.0.1.24 (Matt): more than 5 rooms scroll. Only the rows shown are
     * buttons, so Up / Down at the first or last one shown take the next
     * room; the mouse wheel over the table scrolls it (the selection kept
     * among the rows shown). */
    const int nrows = (int)rows.size();
    if (sel_row >= 0 && !F.modal) {
        if (F.down && sel_row == s_first + per - 1 && sel_row + 1 < nrows) { g_op_sel = row_id(++sel_row); F.down = false; }
        else if (F.up && sel_row == s_first && sel_row > 0) { g_op_sel = row_id(--sel_row); F.up = false; }
    }
    {   const float wheel = ImGui::GetIO().MouseWheel;
        const ImVec2 a = P(tx, ty + 34), b2 = P(tx + tw + 24, ty + 34 + per * (rh + 6));
        if (wheel != 0 && !F.modal && nrows > per && F.mouse.x >= a.x && F.mouse.x < b2.x && F.mouse.y >= a.y && F.mouse.y < b2.y) {
            s_first += wheel > 0 ? -1 : 1;
            if (s_first > nrows - per) s_first = nrows - per;
            if (s_first < 0) s_first = 0;
            if (sel_row >= 0 && sel_row < s_first) g_op_sel = row_id(sel_row = s_first);
            if (sel_row >= s_first + per) g_op_sel = row_id(sel_row = s_first + per - 1);
        }
    }
    if (sel_row >= 0) {
        if (sel_row < s_first) s_first = sel_row;
        if (sel_row >= s_first + per) s_first = sel_row - per + 1;
    }
    if (s_first > (int)rows.size() - per) s_first = (int)rows.size() - per;
    if (s_first < 0) s_first = 0;
    const bool pp_have = doa3pp_installed() != nullptr;   /* 2.0.1.26: once a frame */
    for (int i = s_first; i < (int)rows.size() && i < s_first + per; ++i) {
        const lobby_entry &e = *rows[i];
        char id[24];
        _snprintf_s(id, sizeof id, _TRUNCATE, "room:%08X", e.session);
        float y = ty + 34 + (i - s_first) * (rh + 6);
        lobby_entry copy = e;
        const bool other = e.variant != LOBBY_VARIANT_UNKNOWN && e.variant != LOBBY_VARIANT_THIS;   /* rollback.432: another game's room, not joinable */
        /* 2.0.1.26 (Matt): another version's room whose version is installed
         * can be joined (switching to it, rollback.445): it shows Join /
         * Watch and is not dimmed */
        const bool other_have = other && (e.variant == LOBBY_VARIANT_31 || (e.variant == LOBBY_VARIANT_3PP && pp_have));
        bool sel = Button(id, tx, y, tw, rh, "", [copy, other] {
            if (other) {
                /* rollback.445 (Matt): a version that is installed: ask to switch to it
                 * (red, Yes / No, No first); else the reason (rollback.434) */
                const int v = copy.variant == LOBBY_VARIANT_3PP ? DOA3_VERSION_PLUS :
                              copy.variant == LOBBY_VARIANT_31 ? DOA3_VERSION_JAPAN : -1;
                const bool have = v == DOA3_VERSION_JAPAN || (v == DOA3_VERSION_PLUS && doa3pp_installed());
                if (!have) {
                    Notice(copy.variant < LOBBY_VARIANTS ? lobby_variant_needs[copy.variant] :
                           "This room is for a version of DEAD OR ALIVE 3 this game does not have.");
                    return;
                }
                char q[300];
                _snprintf_s(q, sizeof q, _TRUNCATE, "Your current running version is %s. This room uses %s. "
                            "Are you ok with switching to the room version?",
                            doa3_version_title(doa3_version_running()), doa3_version_title(v));
                Ask(q, [copy, v] {
                    bool watch = copy.state >= 2;
                    OpConnect(copy.session, "", watch ? LOBBY_WATCH : LOBBY_JOIN, copy.priv != 0 && !(watch && copy.watch_open),
                              copy.name, v);
                });
                return;
            }
            bool watch = copy.state >= 2;   /* rollback.244: watching a private room may need no PIN */
            OpConnect(copy.session, "", watch ? LOBBY_WATCH : LOBBY_JOIN, copy.priv != 0 && !(watch && copy.watch_open), copy.name);
        });
        ImU32 tc = other && !other_have ? kDim : sel ? Col(255, 255, 255) : kText;
        /* rollback.360 (Matt): a private room's lock in its own column before
         * the host (was "[PIN]" after the name); faint when the match can be
         * watched without the PIN (was "[PIN to play]"). Without the picture,
         * the words as before. */
        bool free_watch = e.state >= 2 && e.watch_open;
        bool lock = false;
        if (e.priv) {   /* rollback.361: the lock alone, as on Create room's Private (no light tile) */
            UiSprite lk = ui_sprite(kSprIcons, kTexLock, 64, 64);
            if (lk.id) {
                F.dl->AddImage(ImTextureRef(lk.id), P(tx + 16, y + 8), P(tx + 44, y + 36), ImVec2(0, 0), ImVec2(1, 1),
                               Col(255, 255, 255, free_watch ? 90 : 255));
                lock = true;
            }
        }
        char nm[40];
        _snprintf_s(nm, sizeof nm, _TRUNCATE, "%s%s", e.name,
                    !e.priv || lock ? "" : free_watch ? "  [PIN to play]" : "  [PIN]");   /* rollback.244 */
        /* rollback.448 (Matt): the game's tag in its own column before the host, as the lock */
        if (e.variant != LOBBY_VARIANT_UNKNOWN) TagVariant(tx + 58, y + 11, e.variant);   /* rollback.432/443 */
        Text(F.label, 20, tx + 118, y + 10, tc, nm);
        const char *st = e.state == 3 ? "Finished (watch from the start)" : e.state == 2 ? "In a match" : "Open";
        ImU32 dot = e.state == 2 ? kWarn : e.state == 3 ? kDim : kGood;
        {   char k[48];
            _snprintf_s(k, sizeof k, _TRUNCATE, "%s", lobby_type_names[e.type < LOBBY_TYPES ? e.type : 0]);   /* 2.0.1.24: the size is under PLAYERS (was "(4P)") */
            float kx = tx + 380;   /* rollback.348: the type's icon before it */
            if (IconTile(TypeIcon(e.type < LOBBY_TYPES ? e.type : 0), kx, y + 6, rh - 12)) kx += rh - 12 + 10;
            Text(F.text, 18, kx, y + 11, tc, k);
            if (e.d2 && e.state >= 2) Tag2U(kx + TextW(F.text, 18, k) + 10, y + 11); }   /* rollback.402 */
        if (e.state == 3) st = "Finished";
        {   /* 2.0.1.24: players in / the room's size. 2.0.1.31 (Matt): as Create
             * room's Public people, one per seat left to right: white for each
             * player in, grey at 50% (2.0.1.34: was 80%, too lit) for each free seat (all grey when the lobby
             * does not say: a server before 5, a finished session) */
            UiSprite edge = ui_sprite(kSprPeople, kTexPersonEdge, 16, 32), body = ui_sprite(kSprPeople, kTexPerson, 16, 32);
            const int seats = e.players >= 2 && e.players <= 4 ? e.players : 2, in = e.in < seats ? e.in : seats;
            if (edge.id && body.id) {
                const ImVec2 uv1(14 / 16.0f, 26 / 32.0f);   /* the figure, 14 x 26 */
                const float h = 26, w = h * 14 / 26.0f, gap = 5, top = y + (rh - h) * 0.5f;
                const int dim = other && !other_have ? 140 : 255;   /* as the row's text dims */
                for (int k = 0; k < seats; ++k) {
                    const bool here = k < in;
                    const int a = (here ? 255 : 128) * dim / 255;
                    const float x = tx + 704 + k * (w + gap);
                    F.dl->AddImage(ImTextureRef(edge.id), P(x, top), P(x + w, top + h), ImVec2(0, 0), uv1, Col(255, 255, 255, a));
                    F.dl->AddImage(ImTextureRef(body.id), P(x, top), P(x + w, top + h), ImVec2(0, 0), uv1,
                                   here ? Col(255, 255, 255, a) : Col(170, 170, 170, a));
                }
            } else {
                char pl[16];
                if (e.in) _snprintf_s(pl, sizeof pl, _TRUNCATE, "%d/%d", e.in, e.players);
                else _snprintf_s(pl, sizeof pl, _TRUNCATE, "-/%d", e.players);
                Text(F.text, 18, tx + 720, y + 11, tc, pl);
            }
        }
        F.dl->AddCircleFilled(P(tx + 826, y + rh * 0.5f), S(5), dot, 12);
        Text(F.text, 18, tx + 840, y + 11, tc, st);
        if (e.specs) { char w[8]; _snprintf_s(w, sizeof w, _TRUNCATE, "%d", e.specs); Text(F.text, 18, tx + 1000, y + 11, tc, w); }
        if (other && !other_have) continue;   /* rollback.432-435: no Join / Watch (Matt); pressing it gives the reason */
        const char *act = e.state >= 2 ? "Watch" : "Join";
        float ax = tx + tw - 16 - TextW(F.label, 18, act);
        Text(F.label, 18, ax, y + 11, sel ? Col(255, 255, 255) : kAccent, act);
        if (e.state >= 2) IconTile(kTexWatchCam, ax - (rh - 12) - 10, y + 6, rh - 12);   /* rollback.348: the tripod camera */
    }
    if (rows.empty()) {
        const char *big = !li.configured ? "No lobby server is set." : !li.online ? "Reaching the lobby..." :
                          n && g_op_filter ? "None like that right now." : "Nobody is hosting right now.";
        const char *detail = !li.configured ? "Add Server=address:port under [Online] in doa3_settings.ini." :
                            !li.online ? "If this stays, the lobby server may be down." :
                            n && g_op_filter ? "All shows every room." : "Create a room, and give its code to the other player.";
        TextC(F.label, 24, 640, 400, !li.configured || !li.online ? kWarn : kText, big);
        TextC(F.text, 18, 640, 440, kDim, detail);
    } else if ((int)rows.size() > per) {
        {   /* 2.0.1.24: a scroll bar beside the rows */
            const float top = ty + 34, h = per * (rh + 6) - 6, x = tx + tw + 10;
            const float th = h * per / (float)rows.size(), off = (h - th) * s_first / (float)((int)rows.size() - per);
            F.dl->AddRectFilled(P(x, top), P(x + 6, top + h), Col(255, 255, 255, 30), S(3));
            F.dl->AddRectFilled(P(x, top + off), P(x + 6, top + off + th), Col(255, 255, 255, 140), S(3));
        }
        char more[48];
        _snprintf_s(more, sizeof more, _TRUNCATE, "%d-%d of %d", s_first + 1, s_first + per < (int)rows.size() ? s_first + per : (int)rows.size(), (int)rows.size());
        Text(F.text, 16, 1220 - TextW(F.text, 16, more), 640, kDim, more);
    }
    /* 2.0.1.33: under the sixth row (was 600), the status line under it */
    if (li.message[0]) TextC(F.text, 18, 640, 618, kWarn, li.message);
    else if (nl.event[0]) TextC(F.text, 18, 640, 618, kWarn, nl.event);   /* a join that did not get through */
    g_status_y = 642.0f;
    static const char *const hk[] = { "Arrows", "choose", "Enter", "select", "1-4", "filter", "Esc", "back" };
    static const char *const hp[] = { "D-pad", "choose", "A", "select", "LB/RB", "filter", "B", "back" };
    Hints(F.pad ? hp : hk, 4);
    if (F.back) MenuBack();
}

/* hosting, joining, connected */
/* rollback.465: the key a keyboard player has on Y (for the hints) */
static const char *KeyNameY()
{
    static char name[32];
    const PadMapping *m = pad_mapping_get_player(0);
    name[0] = 0;
    if (m && m->b[PADCTL_Y].kind == PADSRC_KEY) {
        UINT sc = MapVirtualKeyA((UINT)m->b[PADCTL_Y].code, MAPVK_VK_TO_VSC);
        if (!GetKeyNameTextA((LONG)(sc << 16), name, sizeof name)) name[0] = 0;
    }
    return name[0] ? name : "Y";
}
/* rollback.465: a small square with the copy symbol (two overlapping sheets) */
static void CopyButton(const char *id, float x, float y, float sz, std::function<void()> act)
{
    using namespace osc;
    bool sel = Button(id, x, y, sz, sz, "", act);
    ImU32 c = sel ? Col(255, 255, 255) : kText;
    const float a = sz * 0.22f, w = sz * 0.36f, h = sz * 0.44f, o = sz * 0.13f;
    F.dl->AddRect(P(x + a + o, y + a), P(x + a + o + w, y + a + h), c, S(3), 0, S(2));
    F.dl->AddRectFilled(P(x + a, y + a + o), P(x + a + w, y + a + o + h), sel ? GlowCol() : Col(20, 24, 32, 255), S(3));
    F.dl->AddRect(P(x + a, y + a + o), P(x + a + w, y + a + o + h), c, S(3), 0, S(2));
}
/* rollback.465 (Matt): the room, after DOA2U's lobby: the room code (with a
 * copy square) and the room's settings on the left, its players down the
 * right, the buttons along the bottom. No steps line and no input delay (Auto,
 * which the room sets). The host's Y (or the key on Y) opens Room options:
 * the Create a room page again, changing the open room. */
static void PageSession(const npl_status &nl, const lobby_info &li)
{
    if (nl.is_host) ReadyNoticesReset();   /* 2.0.1.40: the host has seen who is ready */
    using namespace osc;
    g_op_typing = false;
    g_room_edit = false;
    g_btn_ts = 16.0f;   /* rollback.463: smaller buttons */
    {   /* rollback.398 (Matt): when a player joins the host's room, the
         * selection lands on Disconnect, not on Kick; so does a Kick whose
         * player has gone */
        static int s_prev_state = -1;
        if (nl.state != s_prev_state) {
            if (nl.state == NPL_CONNECTED && nl.is_host && s_prev_state == NPL_HOSTING) g_op_sel = "conn:stop";
            s_prev_state = nl.state;
        }
        if (nl.state == NPL_CONNECTED && nl.is_host && g_op_sel.compare(0, 9, "conn:kick") == 0 && g_op_sel.size() == 10) {
            int k = g_op_sel[9] - '0';
            if (k < 1 || k > 3 || !nl.pin[k]) g_op_sel = "conn:stop";
        }
    }
    if (!netplay_delay_auto()) { netplay_set_delay(1, netplay_delay_manual()); netplay_settings_save(); }   /* Auto */

    if (nl.state == NPL_CONNECTING) {   /* joining: no room to show yet */
        char t[80];
        _snprintf_s(t, sizeof t, _TRUNCATE, "JOINING %s", g_op_joining[0] ? g_op_joining : "");
        TextC(F.title, 40, 640, 200, Col(255, 255, 255), t);
        TextC(F.text, 18, 640, 290, kDim, "Reaching the host's game (directly, through both routers)...");
        Button("join:stop", 540, 486, 200, 44, "Cancel joining", [] { netplay_disconnect(); });   /* rollback.350: was Stop */
        {   /* 2.1.0.45 (Matt, for Gultigargar): the attempt in plain words and how long it
             * has run (was the event line "Connecting to X (2 addresses)..." in the
             * warning color, read as a failure while a slow NAT was still getting through) */
            static ULONGLONG s_t0;
            static int s_frame = -10;   /* this page's last frame: counting from when it appears */
            const ULONGLONG now = GetTickCount64();
            const int f = ImGui::GetFrameCount();
            if (f - s_frame > 2) s_t0 = now;
            s_frame = f;
            char a[96];
            _snprintf_s(a, sizeof a, _TRUNCATE, "Attempting to connect to %s... %u s",
                        nl.peer_name[0] ? nl.peer_name : g_op_joining[0] ? g_op_joining : "the host",
                        (unsigned)((now - s_t0) / 1000));
            TextC(F.text, 18, 640, 560, kDim, a);
        }
        static const char *const hk[] = { "Arrows", "choose", "Enter", "select", "Esc", "close the menu" };
        static const char *const hp[] = { "D-pad", "choose", "A", "select", "B", "close the menu" };
        Hints(F.pad ? hp : hk, 3);
        g_btn_ts = 20.0f;
        if (F.back) MenuBack();
        return;
    }

    const bool host = nl.is_host != 0, open = nl.state == NPL_HOSTING;
    const int np = nl.players >= 3 && nl.players <= 4 ? nl.players : 2;
    const int type = host ? netplay_room_type() : nl.room_type;
    const float lx = 70, rx = 650, rw = 560;   /* the left column, the right one */

    /* ---- left: the room code, the settings ---- */
    if (host) {
        if (li.configured) {
            Text(F.head, 15, lx, 40, kDim, "ROOM CODE");
            /* 2.0.1.20 (Matt): the copy square left of the code, the code after it */
            const float box = 52, gap = box * 0.18f, w = LOBBY_CODE_LEN * box + (LOBBY_CODE_LEN - 1) * gap + box * 0.5f;
            const float cx = lx + box + 14;
            Boxes(cx + w * 0.5f, 64, li.host_on ? li.code : "", LOBBY_CODE_LEN, box, false, 3);
            if (li.host_on)
                CopyButton("room:copy", lx, 64, box, [li] { ImGui::SetClipboardText(li.code); SetStatus("Room code copied"); });
        } else {   /* rollback.244: no lobby server: the direct code */
            Text(F.head, 15, lx, 40, kDim, "DIRECT CODE");
            Text(F.text, 17, lx, 74, kDim, "No lobby server: give the other player");
            Text(F.text, 17, lx, 96, kDim, "your direct code.");
            if (nl.my_code[0]) CopyButton("room:copy", lx + 330, 64, 52, [nl] { ImGui::SetClipboardText(nl.my_code); SetStatus("Direct code copied"); });
        }
    } else {
        Text(F.head, 15, lx, 40, kDim, "ROOM");
        Text(F.title, 30, lx, 62, Col(255, 255, 255), nl.peer_name[0] ? nl.peer_name : "The host's room");
    }
    {   /* 2.0.1.30 (Matt): the room's game version, tagged as the room list tags it */
        const int v = netboot_session_version();
        Text(F.head, 15, lx, 134, kDim, "GAME VERSION");
        const float w = TagBox(lx, 156, 28, 18, VersionTagText(v));
        Text(F.label, 20, lx + w + 12, 158, Col(255, 255, 255), doa3_version_title(v));
    }
    {   /* the room type: its icon and name (2.0.1.30: smaller, under the version) */
        Text(F.head, 15, lx, 202, kDim, "ROOM TYPE");
        const float ic = 72, y = 224;
        F.dl->AddRectFilled(P(lx, y), P(lx + ic, y + ic), Col(176, 188, 210, 235), S(9));
        UiSprite t = type >= 0 ? ui_sprite(kSprIcons, TypeIcon(type), 128, 128) : UiSprite{};
        if (t.id) F.dl->AddImage(ImTextureRef(t.id), P(lx + 2, y + 2), P(lx + ic - 2, y + ic - 2));
        char up[40] = "...";
        if (type >= 0) {
            size_t k = 0;
            for (const char *c = lobby_type_names[type]; *c && k + 1 < sizeof up; ++c) up[k++] = (*c >= 'a' && *c <= 'z') ? (char)(*c - 32) : *c;
            up[k] = 0;
        }
        Text(F.label, 24, lx + ic + 18, y + 20, Col(255, 255, 255), up);
    }
    if (host) {   /* privacy */
        const bool priv = netplay_host_private() != 0;
        Text(F.head, 15, lx, 314, kDim, "ROOM PRIVACY");
        UiSprite lk = ui_sprite(kSprIcons, kTexLock, 64, 64);
        if (priv) {
            static bool s_show;
            if (lk.id) F.dl->AddImage(ImTextureRef(lk.id), P(lx, 340), P(lx + 26, 366));
            char p[48];
            if (s_show) _snprintf_s(p, sizeof p, _TRUNCATE, "Private  -  PIN %04d", netplay_host_pin());
            else _snprintf_s(p, sizeof p, _TRUNCATE, "Private  -  PIN ****");
            Button("host:pin", lx + 34, 336, 250, 34, p, [] { s_show = !s_show; });   /* shows / hides the PIN */
        } else {
            UiSprite edge = ui_sprite(kSprPeople, kTexPersonEdge, 16, 32), body = ui_sprite(kSprPeople, kTexPerson, 16, 32);
            if (edge.id && body.id) {
                const ImVec2 uv1(14 / 16.0f, 26 / 32.0f);
                auto person = [&](float cx, float top, float h, ImU32 tint) {
                    float w = h * 14 / 26.0f;
                    F.dl->AddImage(ImTextureRef(edge.id), P(cx - w * 0.5f, top), P(cx + w * 0.5f, top + h), ImVec2(0, 0), uv1);
                    F.dl->AddImage(ImTextureRef(body.id), P(cx - w * 0.5f, top), P(cx + w * 0.5f, top + h), ImVec2(0, 0), uv1, tint);
                };
                for (int side = -1; side <= 1; side += 2) person(lx + 14 + side * 11, 342, 21, Col(170, 170, 170));
                person(lx + 14, 340, 26, Col(255, 255, 255));
            }
            Text(F.label, 18, lx + 40, 342, kText, "PUBLIC");
        }
        if (li.wrong_pins) {
            char w[80];
            _snprintf_s(w, sizeof w, _TRUNCATE, "%d wrong PIN %s for your room.", li.wrong_pins, li.wrong_pins == 1 ? "try" : "tries");
            Text(F.text, 16, lx, 376, kWarn, w);
        }
        /* 2.0.1.35 (Matt): under Start netplay (they swapped places) */
        Button("room:opts", lx, 460, 200, 40, "Room options", [] { g_room_edit = true; g_op_hostpin[0] = 0; g_op = OP_CREATE; g_op_sel = "create:players"; });
        if (!F.modal && ImGui::IsKeyPressed(ImGuiKey_GamepadFaceUp, false)) { g_room_edit = true; g_op_hostpin[0] = 0; g_op = OP_CREATE; g_op_sel = "create:players"; }
    }
    if ((nl.d2_all || nl.ppp_all) && !open)   /* rollback.480: and the 3++ ones */
        Text(F.text, 16, lx, host ? 570 : 314, kGood, nl.d2_all && nl.ppp_all ? "DOA2U and 3++ costumes enabled." :
             nl.d2_all ? "DOA2U costumes enabled." : "3++ costumes enabled.");

    /* ---- right: the players ---- */
    {
        int in = 0, rd = 0;
        for (int k = 0; k < np; ++k) { in += nl.pin[k] || (k == 0 && host) ? 1 : 0; rd += k > 0 && nl.pin[k] && nl.pready[k]; }
        if (open) in = 1;
        char h[32];
        _snprintf_s(h, sizeof h, _TRUNCATE, "PLAYERS  %d / %d", in, np);
        Text(F.head, 15, rx, 34, kDim, h);
        /* rollback.467 (Matt): the game's PLAYER-1..4 plates (sprite 37 texture 11,
         * 128 x 128: four 124 x 22 pills at rows 1, 27, 53, 79; COM under them)
         * over each card's top left corner, in place of rb466's small P badges */
        const float ch = np == 4 ? 78 : 96, step = ch + 18;
        UiSprite plate = ui_sprite(kSprIcons, 11, 128, 128);
        static const float kPlateV[4] = { 1, 27, 53, 79 };
        for (int k = 0; k < np; ++k) {
            float y = 72 + k * step, my = y + ch * 0.5f + 4;
            bool here = open ? k == 0 : (nl.pin[k] != 0 || (!host && !nl.pin[0] && !nl.pin[1] && k < 2));
            bool ready = k == 0 || (here && nl.pready[k]);
            const char *name;
            if (open) name = k == 0 ? lobby_name() : "";
            else if (nl.pname[k][0]) name = nl.pname[k];
            else if (!host && k == 0) name = nl.peer_name;         /* a joiner before the roster */
            else if (!host && k == 1) name = lobby_name();
            else name = "";
            bool me = (host && k == 0) || (!host && name[0] && strcmp(name, lobby_name()) == 0);
            ImU32 edge = !here ? kBoxLine : ready ? kGood : kWarn;
            F.dl->AddRectFilled(P(rx, y), P(rx + rw, y + ch), Col(255, 255, 255, here ? 18 : 8), S(8));
            F.dl->AddRect(P(rx, y), P(rx + rw, y + ch), edge, S(8), 0, S(2));
            F.dl->AddRectFilled(P(rx, y), P(rx + 8, y + ch), here ? (k == 0 ? Col(214, 168, 40) : edge) : Col(60, 66, 80), S(8), ImDrawFlags_RoundCornersLeft);
            if (plate.id)
                F.dl->AddImage(ImTextureRef(plate.id), P(rx + 16, y - 12), P(rx + 16 + 141, y + 13),
                               ImVec2(2 / 128.0f, kPlateV[k] / 128.0f), ImVec2(126 / 128.0f, (kPlateV[k] + 22) / 128.0f),
                               here ? Col(255, 255, 255) : Col(255, 255, 255, 110));
            else {
                char b[12];
                _snprintf_s(b, sizeof b, _TRUNCATE, "PLAYER-%d", k + 1);
                Text(F.label, 16, rx + 22, y - 10, here ? kText : kDim, b);
            }
            const float nx = rx + 24;
            Text(F.label, 22, nx, my - 15, here ? Col(255, 255, 255) : kDim, here ? (name[0] ? name : "(no name)") : "Waiting...");
            if (here && me) {
                float w = TextW(F.label, 22, name[0] ? name : "(no name)");
                Text(F.head, 13, nx + w + 10, my - 9, kDim, "YOU");
            }
            if (here) {
                /* top right: the 2U / 3++ tags; bottom row: the connection and its
                 * ping on the left, under the name (rollback.486, Matt), the state
                 * (and Kick) on the right */
                float tx = rx + rw - 16;
                const int link = nl.plink[k];
                const float ping = nl.pping[k];
                {
                    const float row = y + ch - 28;   /* the state's text row */
                    float lx = nx;
                    if (link == 1 || link == 2) {
                        ImU32 lc = kText;
                        float cx = lx + 11, base = row + 15;   /* icons sit on the text's baseline */
                        if (link == 2) {   /* Wi-Fi: three arcs over a dot */
                            for (int r = 0; r < 3; ++r) {
                                float rad = S(5.0f + r * 5.0f);
                                F.dl->PathArcTo(P(cx, base), rad, -2.36f, -0.785f, 10);
                                F.dl->PathStroke(lc, 0, S(2.0f));
                            }
                            F.dl->AddCircleFilled(P(cx, base - 1), S(2.2f), lc);
                        } else {   /* wired: four columns, shortest on the left (Matt) */
                            for (int b = 0; b < 4; ++b) {
                                float bx = cx - 9 + b * 5;
                                F.dl->AddRectFilled(P(bx, base - 4 - b * 4), P(bx + 3, base), lc, S(1));   /* 4, 8, 12, 16 tall: the Wi-Fi fan's height */
                            }
                        }
                        lx += 28;
                    }
                    if (!me && ping >= 0) {
                        char ms[16];
                        _snprintf_s(ms, sizeof ms, _TRUNCATE, "%.0f ms", ping);
                        Text(F.text, 15, lx, row, ping < 60 ? kGood : ping < 120 ? kText : kWarn, ms);
                    }
                }
                if (nl.pd2[k]) { Tag2U(tx - 44, y + 12); tx -= 48; }   /* rollback.401 */
                if (nl.ppp[k]) Tag3PP(tx - 44, y + 12);   /* rollback.480 */
                const char *st = k == 0 ? "Starts the match" : ready ? "Ready" : "Not ready";
                float sw = TextW(F.text, 15, st);
                float sx = rx + rw - 16 - sw - (host && k > 0 ? 84 : 0);
                Text(F.text, 15, sx, y + ch - 28, k == 0 ? kDim : ready ? kGood : kWarn, st);
                if (host && k > 0 && nl.pin[k]) {   /* rollback.333 */
                    char id[16], q[96];
                    _snprintf_s(id, sizeof id, _TRUNCATE, "conn:kick%d", k);
                    _snprintf_s(q, sizeof q, _TRUNCATE, "Are you sure you want to kick %s?", name[0] ? name : "this player");
                    std::string qs = q;
                    int slot = k;
                    Button(id, rx + rw - 86, y + ch - 34, 70, 26, "Kick", [qs, slot] { osc::Ask(qs, [slot] { netplay_kick(slot); }); }, true, false, true);
                }
            }
        }
    }

    /* ---- the status line and the buttons ---- */
    {
        char w[128];
        ImU32 wc = kDim;
        const char *who = nl.peer_name[0] ? nl.peer_name : "The other player";
        if (open) _snprintf_s(w, sizeof w, _TRUNCATE, "Waiting for %s. Give out your room code.", np == 2 ? "an opponent" : "players");
        else if (host) {
            bool go = np >= 3 ? nl.all_ready != 0 : nl.peer_ready != 0;
            int in = 0, rd = 0;
            for (int k = 1; k < np; ++k) { in += nl.pin[k]; rd += nl.pin[k] && nl.pready[k]; }
            if (go) { _snprintf_s(w, sizeof w, _TRUNCATE, "Everyone is ready. Start: every game restarts and plays from the very start."); wc = kGood; }
            else if (in < np - 1) _snprintf_s(w, sizeof w, _TRUNCATE, "%d of %d players have joined.", in, np - 1);
            else if (np == 2) _snprintf_s(w, sizeof w, _TRUNCATE, "Waiting for %s to ready up.", who);
            else _snprintf_s(w, sizeof w, _TRUNCATE, "%d of %d players are ready.", rd, np - 1);
        } else {
            if (nl.my_ready) { _snprintf_s(w, sizeof w, _TRUNCATE, "You are ready: waiting for the host to start."); wc = kGood; }
            else _snprintf_s(w, sizeof w, _TRUNCATE, "Ready up: the host can start once everyone is.");
        }
        TextC(F.text, 17, 640, 462, wc, w);   /* rollback.466 (Matt): the messages over the buttons */
    }
    /* 2.0.1.30 (Matt): the buttons in the left column, under Room options
     * (they were centred under the message) */
    const float by0 = 456, by1 = 512;
    if (host) {
        bool go = !open && (np >= 3 ? nl.all_ready != 0 : nl.peer_ready != 0);
        Button("conn:start", lx, 404, 200, 44, "Start netplay", [] { netplay_start_netboot(); }, go, true);
        if (open)
            Button("host:stop", lx, by1, 200, 44, "Close room", [] {   /* rollback.350: was Stop; rollback.374: asked first */
                osc::Ask("Are you sure you want to close your room?", [] { netplay_disconnect(); });
            }, true, false, true);
    } else {
        bool rdy = nl.my_ready != 0;
        Button("conn:ready", lx, by0, 200, 44, rdy ? "Unready" : "Ready up", [rdy] { netplay_set_ready(rdy ? 0 : 1); }, true, !rdy);
    }
    if (!open)
        Button("conn:stop", lx, by1, 200, 44, host ? "Close room" : "Leave room", [host] {   /* rollback.364: asked first */
            osc::Ask(host ? "Are you sure you want to close your room?" : "Are you sure you want to leave this room?", [] { netplay_disconnect(); });
        }, true, false, true);
    if (nl.event[0]) TextC(F.text, 16, 640, 488, kWarn, nl.event);
    g_status_y = 514.0f;
    g_btn_ts = 20.0f;
    {
        static char ky[48];
        _snprintf_s(ky, sizeof ky, _TRUNCATE, "%s", KeyNameY());
        const char *hk[] = { "Arrows", "choose", "Enter", "select", ky, "room options", "Esc", "close the menu" };
        const char *hp[] = { "D-pad", "choose", "A", "select", "Y", "room options", "B", "close the menu" };
        const char *hk2[] = { "Arrows", "choose", "Enter", "select", "Esc", "close the menu" };
        const char *hp2[] = { "D-pad", "choose", "A", "select", "B", "close the menu" };
        if (host) Hints(F.pad ? hp : hk, 4);
        else Hints(F.pad ? hp2 : hk2, 3);
    }
    if (F.back) MenuBack();
}

/* netplay itself (the restarted games): the list screen, as before */
/* rollback.237: a netplay game's menu is this screen alone, drawn like the
 * offline Online screen (osc) rather than the list. The session's state,
 * the room code for spectators, the connection bar, and leaving. */
static bool s_net_audio;   /* 2.1.0.75: the sound rows shown (speaker button); off each session */
static void DrawOnlineNetplayScreen()
{
    using namespace osc;
    g_op_typing = false;
    netboot_hud_info hi;
    netboot_hud(&hi);
    const bool spectator = netboot_is_spectator() != 0, replay = netboot_is_replay() != 0;
    osc::Begin();
    TextC(F.title, 40, 640, 70, Col(255, 255, 255), spectator ? "WATCHING" : replay ? "REPLAY" : "NETPLAY");
    {
        char sub[160];
        if (spectator || replay)
            _snprintf_s(sub, sizeof sub, _TRUNCATE, "%s", spectator ? "Watching a match from the host's game." : "Playing back a saved session.");
        else if (hi.ping_ms >= 0)
            _snprintf_s(sub, sizeof sub, _TRUNCATE, "%s  -  %s   %d ms", hi.host ? "Host" : "Joined", hi.peer, hi.ping_ms);
        else
            _snprintf_s(sub, sizeof sub, _TRUNCATE, "%s  -  %s", hi.host ? "Host" : "Joined", hi.peer);
        TextC(F.text, 20, 640, 135, kDim, sub);
    }
    if (!spectator && !replay) {
        char d[160];
        if (hi.peer_delay >= 0)
            _snprintf_s(d, sizeof d, _TRUNCATE, "Input delay: yours %d, theirs %d     Ahead %.1f frames", hi.delay, hi.peer_delay, hi.ahead);
        else
            _snprintf_s(d, sizeof d, _TRUNCATE, "Input delay: yours %d", hi.delay);
        TextC(F.text, 18, 640, 185, kText, d);
    }
    if (!spectator && !replay) {
        char st[160];
        ImU32 c = kGood;
        if (hi.gone) { _snprintf_s(st, sizeof st, _TRUNCATE, "The other player has left: netplay has ended."); c = kWarn; }
        else if (hi.desync) { _snprintf_s(st, sizeof st, _TRUNCATE, "OUT OF SYNC since frame %u (the log has the details).", hi.desync_frame); c = kBad; }
        else if (hi.stalling) { _snprintf_s(st, sizeof st, _TRUNCATE, "Waiting for the other player..."); c = kWarn; }
        else _snprintf_s(st, sizeof st, _TRUNCATE, "In sync.");
        TextC(F.text, 18, 640, 220, c, st);
    } else if (spectator) {
        if (hi.gone || netboot_view_ended()) TextC(F.text, 18, 640, 220, kDim, "Match ended.");
        else if (hi.stalling) TextC(F.text, 18, 640, 220, kWarn, "Buffering...");
    } else if (netboot_view_ended()) {
        TextC(F.text, 18, 640, 220, kDim, "Replay ended.");
    }
    if (netboot_room_code()[0]) {   /* rollback.220: the lobby room, open for spectators */
        char w[48];
        TextC(F.head, 16, 640, 270, kDim, "ROOM CODE");
        Boxes(640, 296, netboot_room_code(), (int)strlen(netboot_room_code()), 48, false, 3);   /* rollback.464: 48 (was 64) */
        _snprintf_s(w, sizeof w, _TRUNCATE, "%d watching", netboot_spectators());
        TextC(F.text, 16, 640, 356, kDim, w);
    }
    /* rollback.463 (Matt): smaller buttons, all in one row along the bottom:
     * a viewer's (Save replay; UI, Pause, Fast forward, Restart replay) were
     * a row of their own above the others. rollback.330/331/381/382/387/388/
     * 390: the viewer's buttons; Pause is still made first, so a menu opened
     * with nothing selected starts on it (rollback.386). */
    g_btn_ts = 16.0f;
    {
        const bool viewer = spectator || replay;
        const bool paused = netboot_view_paused() != 0, ff = netboot_view_ff() != 0;
        const bool vended = netboot_view_ended() != 0;
        const bool restart = replay && netboot_can_restart_replay() != 0;
        const bool photo = replay;
        const bool ended = viewer || hi.gone;
        const int saving = spectator ? netboot_spec_saving() : 0;   /* 0 no, 1 saving, 2 saved */
        const bool room = netboot_room_code()[0] != 0, direct = netboot_spectate_code()[0] != 0;
        const bool spar = !ended && training_coop_menu() != 0;   /* 2.0.1.9: CO-OP Sparring's tools */
        const float bh = 44, iw = 72, y = 572;   /* rollback.468 (Matt): low, the hint line just over the key hints (was 480) */
        float gap = 14, group = 30, pad = 36;
        const char *l_save = saving == 2 ? "Replay saved" : saving ? "Saving replay..." : "Save replay";
        const char *l_leave = ended ? (replay && !spectator ? "Close replay" : "Return to offline") : "Leave netplay";
        auto bw = [&pad](const char *t) {
            char up[96]; size_t i = 0;
            for (; t[i] && i + 1 < sizeof up; ++i) up[i] = (t[i] >= 'a' && t[i] <= 'z') ? (char)(t[i] - 32) : t[i];
            up[i] = 0;
            float w = TextW(F.label, 16, up) + pad;
            return w < 120 ? 120.0f : w;
        };
        float w_save, w_room, w_direct, w_leave, w_spar, total;
        int ni = viewer ? 2 + (photo ? 1 : 0) + (restart ? 1 : 0) : 0;
        for (int pass = 0; pass < 2; ++pass) {   /* the second, tighter, when the row is wider than the screen's 1180 */
            int n = 0;
            w_save = bw("Saving replay..."); w_room = bw("Copy room code");
            w_direct = bw("Copy direct code"); w_leave = bw(l_leave); w_spar = bw("Sparring");
            total = 0;
            if (spar) { total += w_spar; ++n; }
            if (spectator) { total += w_save; ++n; }
            total += ni * iw; n += ni;
            total += 2 * iw + w_leave + (room ? w_room : 0) + (direct ? w_direct : 0);   /* sound, info bar */
            n += 3 + (room ? 1 : 0) + (direct ? 1 : 0);
            total += (n - 1) * gap + (viewer ? 2.0f : 1.0f) * (group - gap);   /* rollback.468: Connection bar | the viewer's | the rest */
            if (total <= 1180.0f) break;
            gap = 8; group = 16; pad = 20;
        }
        float x = 640 - total * 0.5f;
        float x_save = 0, x_ui = 0, x_pause, x_ff, x_restart = 0, x_spar = 0;
        /* rollback.468 (Matt): Connection bar first, at the left; 2.1.0.75: after the sound button.
         * 2.1.0.76 (Matt, from Gultigargar): the info button back at the far left, sound after it */
        const float x_hud = x;
        x += iw + gap;
        const float x_aud = x;
        x += iw + group;
        if (spar) { x_spar = x; x += w_spar + gap; }
        if (spectator) { x_save = x; x += w_save + gap; }
        if (photo) { x_ui = x; x += iw + gap; }
        x_pause = x; x += viewer ? iw + gap : 0;
        x_ff = x; x += viewer ? iw + gap : 0;
        if (restart) { x_restart = x; x += iw + gap; }
        if (viewer) x += group - gap;
        if (viewer) {
            SymButton("view:pause", x_pause, y, iw, bh, paused ? ICON_PLAY : ICON_PAUSE,
                       [paused] { netboot_view_set_paused(paused ? 0 : 1); }, !vended);
            if (spectator)
                Button("view:save", x_save, y, w_save, bh, l_save, [] {
                    if (netboot_spec_save_replay()) SetStatus("Saving the replay to the Replays folder");
                    else SetStatus("Could not save the replay"); }, saving == 0);
            if (paused) /* rollback.381: one frame while paused */
                SymButton("view:ff", x_ff, y, iw, bh, ICON_STEP, [] { netboot_view_step(); }, !vended);
            else   /* fast forward latched on: the button's blue */
                SymButton("view:ff", x_ff, y, iw, bh, ICON_FF, [ff] { netboot_view_set_ff(ff ? 0 : 1); }, !vended, ff);
            if (photo) {   /* rollback.388: the HUD */
                const bool ui_hidden = debug_hide_ui_get() != 0;
                SymButton("view:hud", x_ui, y, iw, bh, ui_hidden ? ICON_UI_OFF : ICON_UI_ON,
                           [ui_hidden] { debug_hide_ui_set(ui_hidden ? 0 : 1); });
            }
            if (restart)
                SymButton("view:restart", x_restart, y, iw, bh, ICON_RESTART, [] { netboot_restart_replay(); });
        }
        /* 2.1.0.75 (Matt): the info / connection bar as a symbol, lit while it shows */
        SymButton("net:hud", x_hud, y, iw, bh, ICON_CONN, [] { g_net_hud = !g_net_hud; }, true, g_net_hud);
        SymButton("net:audio", x_aud, y, iw, bh, ICON_AUDIO, [] {
            s_net_audio = !s_net_audio;
            if (!s_net_audio) g_op_sel = "net:audio";   /* not left on a row that is gone */
        }, true, s_net_audio);
        /* Master volume slider & Output device selector (persisted to
         * doa3_settings.ini like the Sound menu). 2.1.0.75 (Matt): shown by the
         * speaker button, for the players too. Registered after view:pause so
         * opening the menu with nothing selected still starts on Pause. */
        if (s_net_audio) {
        {
            const float vx = 360.0f, vy = 414.0f, vw = 560.0f, vh = 44.0f;
            const float track_x = vx + 188.0f, track_w = 248.0f, track_h = 8.0f;
            const float track_y = vy + (vh - track_h) * 0.5f;
            int vol = audio_get_volume();
            static bool s_vol_drag = false;

            Item it;
            it.id = "view:vol";
            it.a = P(vx, vy);
            it.b = P(vx + vw, vy + vh);
            const bool can_take = Takes("view:vol");
            const bool hover = F.mouse.x >= it.a.x && F.mouse.x < it.b.x && F.mouse.y >= it.a.y && F.mouse.y < it.b.y;
            if (can_take) {
                it.act = [] {};
                F.items.push_back(it);
                if (hover && (ImGui::GetIO().MouseDelta.x != 0.0f || ImGui::GetIO().MouseDelta.y != 0.0f))
                    g_op_sel = "view:vol";
            }
            const bool sel = can_take && Selected("view:vol");

            ImVec2 ta = P(track_x, vy), tb = P(track_x + track_w, vy + vh);
            const bool track_hover = F.mouse.x >= ta.x - S(8) && F.mouse.x <= tb.x + S(8) &&
                                     F.mouse.y >= ta.y && F.mouse.y < tb.y;
            int new_vol = vol;
            bool save_now = false;

            if (sel && !F.modal) {
                if (F.left) {
                    new_vol = vol > 0 ? vol - 1 : 0;
                    F.left = false;
                    save_now = (new_vol != vol);
                } else if (F.right) {
                    new_vol = vol < 100 ? vol + 1 : 100;
                    F.right = false;
                    save_now = (new_vol != vol);
                }
            }
            if (can_take && F.clicked && hover) {
                g_op_sel = "view:vol";
                if (track_hover) {
                    s_vol_drag = true;
                } else if (F.mouse.x >= tb.x) {
                    const float mid = tb.x + (it.b.x - tb.x) * 0.5f;
                    new_vol = F.mouse.x < mid ? (vol > 0 ? vol - 1 : 0) : (vol < 100 ? vol + 1 : 100);
                    save_now = (new_vol != vol);
                }
            }
            if (s_vol_drag) {
                if (!can_take || !ImGui::IsMouseDown(ImGuiMouseButton_Left)) {
                    s_vol_drag = false;
                    save_now = true;
                } else {
                    float t = (F.mouse.x - ta.x) / (tb.x - ta.x);
                    if (t < 0.0f) t = 0.0f;
                    if (t > 1.0f) t = 1.0f;
                    new_vol = (int)(t * 100.0f + 0.5f);
                }
            }
            if (new_vol != vol) {
                audio_set_volume(new_vol);
                vol = new_vol;
            }
            if (save_now) audio_settings_save();

            const ImU32 bg = sel ? GlowCol(false) : Col(0, 0, 0, 150);
            F.dl->AddRectFilled(it.a, it.b, bg, S(6));
            if (!sel) F.dl->AddRect(it.a, it.b, kBoxLine, S(6), 0, S(1.2f));
            const ImU32 tc = sel ? Col(255, 255, 255) : kText;
            Text(F.label, 16, vx + 18.0f, vy + (vh - 16.0f * 1.3f) * 0.5f, tc, "MASTER VOLUME");

            const ImVec2 bar_a = P(track_x, track_y);
            const ImVec2 bar_b = P(track_x + track_w, track_y + track_h);
            F.dl->AddRectFilled(bar_a, bar_b, sel ? Col(0, 0, 0, 120) : Col(255, 255, 255, 42), S(4));
            const float fill_w = track_w * ((float)vol / 100.0f);
            if (fill_w > 0.0f) {
                F.dl->AddRectFilled(bar_a, P(track_x + fill_w, track_y + track_h),
                                    sel ? Col(255, 255, 255, 240) : kAccent, S(4));
            }
            const float knob_x = track_x + fill_w;
            F.dl->AddCircleFilled(P(knob_x, track_y + track_h * 0.5f), S(6.5f),
                                  sel ? Col(255, 255, 255) : kText, 16);

            char pct[24];
            _snprintf_s(pct, sizeof(pct), _TRUNCATE, "<  %d%%  >", vol);
            const float pw = TextW(F.label, 16, pct);
            Text(F.label, 16, vx + vw - 16.0f - pw, vy + (vh - 16.0f * 1.3f) * 0.5f, tc, pct);
        }
        {
            RefreshOutputDeviceList();
            const float dx = 360.0f, dy = 468.0f, dw = 560.0f, dh = 44.0f;
            int dev_idx = FindCurrentOutputDeviceIndex();
            auto step_device = [](int delta) {
                if (g_out_dev_count <= 0) return;
                int idx = FindCurrentOutputDeviceIndex();
                idx = (idx + delta + g_out_dev_count) % g_out_dev_count;
                audio_output_device_set(g_out_dev_specs[idx]);
                audio_settings_save();
            };

            Item it;
            it.id = "view:outdev";
            it.a = P(dx, dy);
            it.b = P(dx + dw, dy + dh);
            const bool can_take = Takes("view:outdev");
            const bool hover = F.mouse.x >= it.a.x && F.mouse.x < it.b.x && F.mouse.y >= it.a.y && F.mouse.y < it.b.y;
            if (can_take) {
                it.act = [step_device] { step_device(+1); };
                F.items.push_back(it);
                if (hover && (ImGui::GetIO().MouseDelta.x != 0.0f || ImGui::GetIO().MouseDelta.y != 0.0f))
                    g_op_sel = "view:outdev";
            }
            const bool sel = can_take && Selected("view:outdev");

            if (sel && !F.modal) {
                if (F.left) {
                    step_device(-1);
                    F.left = false;
                    dev_idx = FindCurrentOutputDeviceIndex();
                } else if (F.right) {
                    step_device(+1);
                    F.right = false;
                    dev_idx = FindCurrentOutputDeviceIndex();
                }
            }
            if (can_take && F.clicked && hover) {
                g_op_sel = "view:outdev";
                const float val_left = P(dx + 188.0f, dy).x;
                const float mid = val_left + (it.b.x - val_left) * 0.5f;
                step_device((F.mouse.x >= val_left && F.mouse.x < mid) ? -1 : +1);
                dev_idx = FindCurrentOutputDeviceIndex();
            }

            const ImU32 bg = sel ? GlowCol(false) : Col(0, 0, 0, 150);
            F.dl->AddRectFilled(it.a, it.b, bg, S(6));
            if (!sel) F.dl->AddRect(it.a, it.b, kBoxLine, S(6), 0, S(1.2f));
            const ImU32 tc = sel ? Col(255, 255, 255) : kText;
            Text(F.label, 16, dx + 18.0f, dy + (dh - 16.0f * 1.3f) * 0.5f, tc, "OUTPUT DEVICE");

            char val[96];
            _snprintf_s(val, sizeof(val), _TRUNCATE, "<  %s  >",
                        (dev_idx >= 0 && dev_idx < g_out_dev_count) ? g_out_dev_labels[dev_idx] : "System Default");
            const float vw_txt = TextW(F.label, 16, val);
            const float val_x = dx + dw - 16.0f - vw_txt;
            Text(F.label, 16, val_x < dx + 182.0f ? dx + 182.0f : val_x,
                 dy + (dh - 16.0f * 1.3f) * 0.5f, tc, val);
        }
        }   /* s_net_audio */

        if (spar)
            Button("net:spar", x_spar, y, w_spar, bh, "Sparring", [] { OpenScreen(SCR_SPARRING, g_pm_sparring); });
        if (room) {
            Button("net:room", x, y, w_room, bh, "Copy room code", [] {
                ImGui::SetClipboardText(netboot_room_code()); SetStatus("Room code copied"); });
            x += w_room + gap;
        }
        if (direct) {
            Button("net:spec", x, y, w_direct, bh, "Copy direct code", [] {
                ImGui::SetClipboardText(netboot_spectate_code()); SetStatus("Direct spectator code copied"); });
            x += w_direct + gap;
        }
        if (replay && !spectator)   /* rollback.465 (Matt): Close replay asks first, red */
            Button("net:leave", x, y, w_leave, bh, l_leave, [] {
                osc::Ask("Are you sure you want to close the replay?", [] { netboot_return_offline(); }); }, true, false, true);
        else if (ended)
            Button("net:leave", x, y, w_leave, bh, l_leave, [] { netboot_return_offline(); }, true, true);   /* rollback.462: Close replay */
        else
            Button("net:leave", x, y, w_leave, bh, l_leave, [] {   /* rollback.333: a question (was Confirm Leave?) */
                osc::Ask("Are you sure you want to leave netplay? It ends for every player, and this game restarts offline.",
                         [] { netboot_return_offline(); }); }, true, false, true);
        if (viewer)
            TextC(F.text, 16, 640, 630, kDim, spectator && saving == 1 ? "The replay is finished when the match ends (or when you leave)." :
                                              vended ? (spectator ? "The session has ended." : "The replay has ended.") :
                                              F.pad ? "Outside the menu: A pauses, hold RT to fast forward (one frame while paused)."
                                                    : "Outside the menu: Space pauses, hold Right to fast forward (one frame while paused).");
        else if (!ended)
            TextC(F.text, 16, 640, 630, kDim, "Each player uses their own Player 1 controls.");
    }
    g_status_y = 540.0f;   /* rollback.468: the menu's message over the buttons */
    g_btn_ts = 20.0f;
    static const char *const hk[] = { "Arrows", "choose", "Enter", "select", "Esc", "close the menu" };
    static const char *const hp[] = { "D-pad", "choose", "A", "select", "B", "close the menu" };
    Hints(F.pad ? hp : hk, 3);
    const bool back = F.back;
    osc::End();
    if (back) doa3_ui_toggle();
}

static bool OnlineMenuBack()
{
    if (osc::g_modal.on) { osc::ModalClose(); return true; }
    if (netboot_active()) return false;
    if (g_op == OP_CREATE && g_pin_edit) { PinEditEnd(false); g_op_typing = false; return true; }
    npl_status nl;
    netplay_get(&nl);
    if (nl.state != NPL_OFFLINE && g_op == OP_CREATE && g_room_edit && nl.is_host) {
        g_create_pin_show = false;
        netplay_host_update_lobby();
        g_room_edit = false;
        OpGo(OP_MAIN);
        return true;
    }
    if (nl.state != NPL_OFFLINE && g_op != OP_REPLAYS) {
        if (g_op != OP_MAIN) OpGo(OP_MAIN);
        return false;
    }
    if (g_op != OP_MAIN) {
        g_create_pin_show = false;
        OpGo(OP_MAIN);
        return true;
    }
    return false;
}

static void OnlineResetSubpage()
{
    if (osc::g_modal.on) osc::ModalClose();
    if (g_pin_edit) PinEditEnd(false);
    if (g_room_edit) {
        npl_status nl;
        netplay_get(&nl);
        if (nl.state != NPL_OFFLINE && nl.is_host) netplay_host_update_lobby();
        g_room_edit = false;
    }
    g_create_pin_show = false;
    g_op_typing = false;
    if (g_op != OP_MAIN) OpGo(OP_MAIN);
}

void DrawLobbyScreen() { g_screen = SCR_ONLINE; OpGo(OP_MAIN); }

void DrawOnlineScreen()
{
    npl_status nl;
    lobby_info li;
    static char s_copied[64];
    /* rollback.92: the connection also runs while the menu holds the game */
    netplay_poll();
    if (netboot_active()) { DrawOnlineNetplayScreen(); return; }
    netplay_lobby_open();   /* rollback.220 */
    netplay_get(&nl);
    lobby_get(&li);
    {   /* the room code (else the direct code) goes to the clipboard as soon as it exists */
        const char *code = li.configured ? (li.host_on ? li.code : "") : nl.my_code;
        if (nl.state == NPL_HOSTING && code[0] && strcmp(s_copied, code) != 0) {
            ImGui::SetClipboardText(code);
            strncpy(s_copied, code, sizeof s_copied - 1);
            SetStatus("Room code copied");
        }
        if (nl.state == NPL_OFFLINE) s_copied[0] = 0;
    }
    {   /* the lobby's answers: a PIN asked for, a code's room in a match (watch it) */
        uint32_t session; char code[LOBBY_CODE_LEN + 1]; int mode;
        int err = lobby_take_error();
        if (err == 2 && g_op_code_watch_retry) {   /* a code's room has its match on: watch it */
            g_op_code_watch_retry = false;
            lobby_clear_message();
            lobby_connect(0, g_op_pin_for.code, LOBBY_WATCH, g_op_last_pin);
            SetStatus("A match is on in that room: watching it...");
        }
        if (lobby_take_pin_needed(&session, code, &mode)) {
            g_op_pin_for.session = session; g_op_pin_for.mode = mode;
            strcpy(g_op_pin_for.code, code);
            if (!g_op_pin_for.name[0]) strcpy(g_op_pin_for.name, code);
            g_op_text[0] = 0;
            g_op = OP_PIN;
            g_op_problem[0] = 0;
            if (err == 8 || err == 9) _snprintf_s(g_op_problem, sizeof g_op_problem, _TRUNCATE, "%s", li.message);
        }
        if (err == 9 && g_op == OP_PIN) _snprintf_s(g_op_problem, sizeof g_op_problem, _TRUNCATE, "%s", li.message);
    }
    osc::Begin();
    if (netplay_take_kicked()) { g_op = OP_MAIN; osc::Notice("The host removed you from the room. You can still watch its match from the lobby."); }   /* rollback.333 */
    if (netplay_take_files_refused()) {   /* 2.0.1.42 (Matt): found before the restart, not after it */
        g_op = OP_MAIN;
        osc::Notice("You could not join the room: your game files are not the same as the host's.");
    }
    if (nl.state == NPL_OFFLINE) g_room_edit = false;   /* rollback.465 */
    if (nl.state != NPL_OFFLINE && g_op == OP_CREATE && g_room_edit && nl.is_host) PageCreate();   /* Room options */
    else if (nl.state != NPL_OFFLINE && g_op != OP_REPLAYS) PageSession(nl, li);
    else switch (g_op) {
        case OP_NAME:   PageName(); break;
        case OP_CODE:   PageCode(); break;
        case OP_PIN:    PagePin(); break;
        case OP_CREATE: PageCreate(); break;
        case OP_REPLAYS: PageReplays(); break;   /* rollback.244 */
        default:        PageMain(li, nl); break;
    }
    osc::End();
}

void DrawPhotoScreen()
{
    pm::Begin(g_pm_photo, kMenuTitle, "Photo Mode");
    const bool online = netplay_active() != 0;
    pm::Heading("Free camera");
    bool camera = free_camera_enabled() != 0;
    if (pm::Toggle("Free camera", camera,
                   "Close this menu to fly. Keyboard: WASD move, the mouse looks, E / Q up and down, Shift "
                   "fast, Ctrl slow, Z / C roll (both together: level). Controller: left stick moves, right "
                   "stick looks, RT / LT up and down, D-pad up fast, D-pad down slow, LB / RB roll (both "
                   "together: level). Fighter controls are blocked while flying; the fight keeps running. "
                   "Not available online.", !online)) {
        if (!free_camera_set_enabled(camera ? 1 : 0))
            SetStatus("Enter an offline 3D scene before turning on the camera");
    }
    int speed = (int)(free_camera_speed() + 0.5f);
    if (pm::Step("Camera speed", speed, 1, 20, 1, "%d", "How fast the free camera moves. The default is 10.",
                 !online))
        free_camera_set_speed((float)speed);
    int near_cm = free_camera_near_cm();
    if (pm::Step("Near clip", near_cm, 1, 30, 1, near_cm == 30 ? "30 cm (game)" : "%d cm",
                 "How close to the free camera things can be before they are cut away. The game's is 30 cm; "
                 "lower lets you get closer. Very low values can make distant surfaces flicker.", !online))
        free_camera_set_near_cm(near_cm);
    if (pm::Action("Reset to game camera", "Puts the free camera back where the game's camera is.", !online))
        free_camera_reset();
    pm::Heading("Hide");
    for (int side = 0; side < 2; ++side) {
        bool hide = debug_hide_player_get(side) != 0;
        if (pm::Toggle(side ? "Hide Player 2" : "Hide Player 1", hide,
                       "Hides the fighter. Gameplay and collision stay as they are. Not available online.",
                       !online))
            debug_hide_player_set(side, hide);
    }
    bool hidden = debug_hide_ui_get() != 0;
    if (pm::Toggle("Hide UI", hidden,
                   "Hides the game's screen overlays, the HUD and menus included (some fades may go too). "
                   "Escape always opens this menu, so you can bring them back."))
        debug_hide_ui_set(hidden);
    pm::Heading("Screenshots");
    {
        PadBinding key = { PADSRC_KEY, debug_screenshot_key_get() };
        char name[80];
        pad_binding_label(key, name, sizeof name);
        if (pm::Action("Take screenshot", "Saves the game at its render resolution, without this menu, to the "
                       "Screenshots folder. The screenshot key (set in Controls) does the same.", true, name))
            d3d8_screenshot_request();
        const char *shot = d3d8_screenshot_status();
        if (shot && shot[0]) pm::Note(shot);
    }
    pm::Separator();
    if (pm::Action("Reset to defaults", "Free camera off at speed 10, near clip 30 cm, nothing hidden.")) {
        free_camera_set_enabled(0);
        free_camera_set_speed(10);
        free_camera_reset_fov();
        free_camera_set_near_cm(30);
        debug_hide_ui_set(0);
        debug_hide_player_set(0, 0);
        debug_hide_player_set(1, 0);
        SetStatus("Photo Mode reset to defaults");
    }
    if (pm::Action("Back", "Goes back. These settings last until the game is closed.") || pm::BackPressed())
        MenuBack();
    pm::End(g_status, kMenuVersion);
}

/* ── Debug (1.0.4) ─────────────────────────────────────────────────────
 * The classic Debug tab's rows in the list style. Fight information and
 * frame advance are off during online play. */
void DrawDebugScreen()
{
    pm::Begin(g_pm_debug, kMenuTitle, "Debug");
    const bool online = netplay_active() != 0 || netboot_active() != 0;

    pm::Heading("Fight information");
    {
        static const struct { unsigned bit; const char *label, *help; } rows[] = {
            { COMBAT_HITBOXES, "Show hitboxes",
              "Red (Player 1) and pink (Player 2) solid spheres. Amber: an attack that already made "
              "contact. Drawn through characters and scenery." },
            { COMBAT_HURTBOXES, "Show hurtboxes",
              "Green (Player 1) and cyan (Player 2) wireframes. Drawn through characters and scenery." },
            { COMBAT_CLOTH, "Show cloth colliders",
              "The shapes hair, skirts and other cloth are kept out of: yellow for Player 1, orange for "
              "Player 2, light blue for shapes cloth is kept inside. Drawn through characters." },
            { COMBAT_SLIPPERY_GROUND, "Slippery ground",
              "Blue: slippery surfaces. Hazards respect scene depth." },
            { COMBAT_SPECIAL_BOUNDARIES, "Special boundaries",
              "Purple: ledges, breakable barriers and other stage reactions; what they do depends on "
              "the stage and floor level. Panels have a 3 m display height." },
            { COMBAT_WALLS, "Ordinary walls", "Orange: the other boundaries, ordinary walls included." },
            { COMBAT_STAGE_OBJECTS, "Collidable objects",
              "Orange: objects with collision, at the game's collision dimensions." },
        };
        unsigned flags = combat_debug_flags();
        for (const auto &r : rows) {
            bool on = (flags & r.bit) != 0;
            if (r.bit == COMBAT_HITBOXES || r.bit == COMBAT_HURTBOXES) {
                /* rollback.414 (Matt): Off / All / one slot, as the cloth row */
                int attack = r.bit == COMBAT_HITBOXES;
                static const char *names[2 + 32];
                int count = CombatVolumeNames(attack, names, 2 + 32);
                int pick = CombatVolumePick(attack);
                int index = !on ? 0 : pick + 2 < count ? pick + 2 : 1;
                char help[400];
                _snprintf_s(help, sizeof help, _TRUNCATE, "%s Left / Right: Off, All, or one collision slot "
                            "(P1 / P2 and its number; %s), drawn in white with its label. Not available online.",
                            r.help, attack ? "\"not active\" until an attack uses it" : "sphere or capsule");
                if (pm::Choice(attack ? "Hitboxes" : "Hurtboxes", index, names, count, help, !online)) {
                    if (index == 0) {
                        combat_debug_set_flags(flags & ~r.bit);
                    } else {
                        CombatVolumeSetPick(attack, index - 2);
                        if (!on) combat_debug_set_flags(flags | r.bit);
                    }
                    flags = combat_debug_flags();
                }
                continue;
            }
            if (r.bit == COMBAT_CLOTH) {
                /* Off / All / one collider, on one row (left / right) */
                static const char *names[CLOTH_DEBUG_MAX + 2];
                int count = ClothColliderNames(names, CLOTH_DEBUG_MAX + 2);
                int pick = ClothColliderPick();
                int index = !on ? 0 : pick + 2 < count ? pick + 2 : 1;
                char help[400];
                _snprintf_s(help, sizeof help, _TRUNCATE, "%s Left / Right: Off, All, or one collider (P1 / "
                            "P2, its number, shape and bone), drawn in white with its label. Not available "
                            "online.", r.help);
                if (pm::Choice("Cloth colliders", index, names, count, help, !online)) {
                    if (index == 0) {
                        combat_debug_set_flags(flags & ~r.bit);
                    } else {
                        ClothColliderSetPick(index - 2);
                        if (!on) combat_debug_set_flags(flags | r.bit);
                    }
                }
                continue;
            }
            char help[400];
            _snprintf_s(help, sizeof help, _TRUNCATE, "%s Not available online.", r.help);
            if (pm::Toggle(r.label, on, help, !online))
                combat_debug_set_flags(on ? (flags | r.bit) : (flags & ~r.bit));
        }
        if (*combat_world_error()) pm::Note(combat_world_error());
    }

    pm::Heading("Frame advance");
    {
        bool paused = g_doa3_frame_pause != 0;
        char frame[32];
        _snprintf_s(frame, sizeof frame, _TRUNCATE, "frame %u", g_doa3_frames_presented);
        if (pm::Action(paused ? "Resume" : "Pause",
                       "Holds the game at the end of a frame, with the sound off (F7). F7 and F8 work with "
                       "this menu closed. Not available online or while a movie is playing.", !online, frame))
            FramePauseToggle();
        if (pm::Action("Step one frame", "Lets exactly one more frame run (F8; hold to keep stepping).",
                       paused && !online, "F8"))
            FrameStep();
        bool trace = g_doa3_frame_step_trace != 0;
        if (pm::Toggle("Trace each stepped frame", trace,
                       "Each stepped frame writes mtrace_manual_*.txt and aa_*.bmp to the Diagnostics folder."))
            InterlockedExchange(&g_doa3_frame_step_trace, trace ? 1 : 0);
        static int s_trace_n = 10;
        pm::Step("Frames to trace", s_trace_n, 2, 30, 1, "%d",
                 "How many frames Trace the next frames writes.");
        char left[32] = "";
        if (g_doa3_trace_frames > 0)
            _snprintf_s(left, sizeof left, _TRUNCATE, "%ld left", g_doa3_trace_frames);
        if (pm::Action("Trace the next frames",
                       "Writes a trace and a screenshot for each of the next frames to the Diagnostics "
                       "folder. Each frame takes about 20 MB at 4x internal resolution.", true,
                       left[0] ? left : nullptr)) {
            InterlockedExchange(&g_doa3_trace_frames, s_trace_n);
            SetStatus("The next frames will be traced to the Diagnostics folder");
        }
        int slow = (int)g_doa3_frame_slow_ms;
        if (pm::Slider("Simulate a slow PC", slow, 0, 120, 5, slow ? "+%d ms" : "Off",
                       "Makes every frame take this much longer, with the game's clocks running normally, "
                       "to reproduce what slower computers see. 80 ms is about 11 frames per second. Not "
                       "saved; off at every launch."))
            InterlockedExchange(&g_doa3_frame_slow_ms, slow);
        int rslow = (int)g_doa3_rthread_slow_ms;
        if (pm::Slider("Simulate a slow GPU thread", rslow, 0, 30, 1, rslow ? "+%d ms" : "Off",
                       "Delays the thread that turns the game's graphics commands into PC graphics by this "
                       "much per batch (several per frame), so it falls behind as it can on slower "
                       "computers. Not saved; off at every launch."))
            InterlockedExchange(&g_doa3_rthread_slow_ms, rslow);
    }

    pm::Heading("Vision modes");
    {
        static const char *const views[] = { "Normal", "Wireframe", "Vertex colors", "UV checker", "Distance" };
        static const char *const view_help[] = {
            "Original game rendering.",
            "Shows triangle edges to inspect meshes and intersecting surfaces.",
            "Shows vertex lighting and colors without textures or fog.",
            "Shows the first UV set: red is U, green is V, blue is checker squares.",
            "Shows distance along the view direction: black is near, white is far."
        };
        int view = d3d8_debug_view_get();
        if (view < 0 || view > 4) view = 0;
        char help[200];
        _snprintf_s(help, sizeof help, _TRUNCATE, "%s Views apply to depth-tested geometry; transparency "
                    "and cutouts may appear solid. Temporary.", view_help[view]);
        if (pm::Choice("Render view", view, views, 5, help)) d3d8_debug_view_set(view);
        if (view == D3D8_DEBUG_DISTANCE) {
            static const char *const ranges[] = { "10", "100", "1,000", "10,000", "100,000" };
            static const float range_v[] = { 10, 100, 1000, 10000, 100000 };
            float range = d3d8_debug_distance_get();
            int r = 0;
            for (int i = 1; i < 5; ++i)
                if (fabsf(log10f(range) - log10f(range_v[i])) <
                    fabsf(log10f(range) - log10f(range_v[r]))) r = i;
            if (pm::Choice("Distance range", r, ranges, 5, "The distance that shows as white."))
                d3d8_debug_distance_set(range_v[r]);
        }
        bool backfaces = d3d8_debug_backfaces_get() != 0;
        if (pm::Toggle("Show backfaces", backfaces,
                       "Draws the back of every triangle too. Only geometry the game submits can show."))
            d3d8_debug_backfaces_set(backfaces);
        if (pm::Action("Restore normal rendering", "Normal view, backfaces off."))
            d3d8_debug_views_reset();
        if (d3d8_debug_view_error()[0]) pm::Note(d3d8_debug_view_error(), IM_COL32(255, 140, 115, 255));
    }

    pm::Heading("Diagnostics");
    {
        char env_value[8];
        bool env_forced = GetEnvironmentVariableA("DOA3_AUTO_CAPTURE", env_value, sizeof env_value) > 0;
        bool cap = doa3_auto_capture_enabled() != 0;
        if (pm::Toggle("Automatic diagnostic captures", cap,
                       env_forced ? "Set by the DOA3_AUTO_CAPTURE environment variable for this launch."
                                  : "Writes developer traces (mtrace_*.txt) and their screenshots (aa_*.bmp) "
                                    "to the Diagnostics folder while you play, for bug reports. Leave off "
                                    "for normal play. Choose Save to keep it for next time.", !env_forced))
            doa3_auto_capture_set(cap ? 1 : 0);
        if (pm::Action("Create a trace file",
                       "Records the next frame's graphics commands (mtrace_manual_*.txt) and a screenshot "
                       "(aa_*.bmp) in the Diagnostics folder next to the game, for a visual bug on screen now. "
                       "The folder is emptied at the next launch, so send the files before restarting.")) {
            InterlockedExchange(&g_doa3_trace_request, 1);
            SetStatus("The next frame will be traced to the Diagnostics folder");
        }
        if (pm::Action("Save the next frame's textures",
                       "Saves every texture drawn in the next frame as a .dds file in a Textures folder next "
                       "to the game, named by its memory address and size.")) {
            InterlockedExchange(&g_doa3_texdump_request, 1);
            SetStatus("The next frame's textures will be saved to the Textures folder");
        }
        if (pm::Action("Save a game memory snapshot",
                       "Writes the game's 64 MB of memory to a Snapshots folder next to the game. Take two a "
                       "second apart while a logic bug is showing and two once it is gone.")) {
            unsigned fr = doa3_save_ram_snapshot();
            char msg[96];
            if (fr) _snprintf_s(msg, sizeof msg, _TRUNCATE, "Saved Snapshots\\ram_%06u.bin", fr);
            else strcpy_s(msg, "Could not write the snapshot");
            SetStatus(msg);
        }
    }

    pm::Separator();
    if (pm::Action("Save", "Keeps the automatic captures setting for next time; the rest lasts until the game is closed."))
        SetStatus(debug_settings_save() ? "Settings saved" : "Could not write doa3_settings.ini");
    if (pm::Action("Reset to defaults", "Overlays off, normal rendering, automatic captures off.")) {
        doa3_auto_capture_set(0);
        combat_debug_set_flags(0);
        g_sparring_panes = 0;
        ClothColliderSetPick(-1);
        d3d8_debug_views_reset();
        SetStatus("Debug settings reset to defaults");
    }
    if (pm::Action("Back", "Goes back.") || pm::BackPressed()) MenuBack();
    pm::End(g_status, kMenuVersion);
}

/* ── Sparring (1.0.4) ───────────────────────────────────────────────────
 * The classic tab's rows, one per line; everything lasts for the session. */
void DrawSparringScreen()
{
    static int slot = 0;
    static bool loop = false;
    pm::Begin(g_pm_sparring, kMenuTitle, "Sparring");
    const bool coop = training_coop_menu() != 0;   /* 2.0.1.9: CO-OP Sparring in netplay */
    if (!training_available() && !coop) {
        pm::Note("Available only in an offline Sparring fight, or in CO-OP Sparring online.");
        if (pm::Action("Back", "Goes back.") || pm::BackPressed()) MenuBack();
        pm::End(g_status, kMenuVersion);
        return;
    }
    const bool online = netplay_active() != 0 && !coop;
    {
        int view = CombatMoveInfoView();
        if (pm::Choice("Show Skill Info", view, CombatMoveInfoViewNames(), CombatMoveInfoViewCount(),
                       "DOA5/6-style Skill Info panel showing frame data (startup / active / recovery) "
                       "for the current move and the whole string, critical damage, advantage on hit/guard, status, facing, and move type. "
                       "LEFT shows Player 1, RIGHT Player 2.", !online))
            CombatMoveInfoSetView(view);
        unsigned flags = combat_debug_stored_flags();
        bool meter = (combat_debug_flags() & COMBAT_FRAME_METER) != 0;
        if (pm::Toggle("Show Frame Meter", meter,
                       "160-frame 2-row phase meter (startup, active, recovery, hit stun, guard stun, "
                       "knockdown) with live startup, total frames, and advantage summary.",
                       !online))
            combat_debug_set_flags(meter ? (flags | COMBAT_FRAME_METER) : (flags & ~COMBAT_FRAME_METER));
    }
    if (coop) {   /* 2.0.1.9: online, the panes are each player's own; Stagger Escape is shared */
        pm::Heading("Stagger Escape");
        const int cpu = training_coop_stagger_side();
        for (int side = 0; side < 2; ++side) {
            const bool shared = side == cpu;
            char label[48];
            _snprintf_s(label, sizeof label, _TRUNCATE, "Fighter %d (%s) Value", side + 1,
                        shared ? "CPU" : cpu >= 0 ? "your team" : "player");
            int pct = shared ? training_coop_stagger_get() : 0;
            if (pm::Step(label, pct, 0, 100, 5, "%d%%",
                         shared ? "Holds how quickly the CPU team recovers from a critical stun, as in offline "
                                  "Sparring. Both players share this value: a change by either applies to both "
                                  "games a few frames later. 0% leaves the game's own value."
                                : "Not available for a fighter a player controls.", shared))
                training_coop_stagger_set(pct);
        }
        pm::Separator();
        if (pm::Action("Back", "Goes back to the netplay menu. The Skill Info and Frame Meter choices are yours alone.") ||
            pm::BackPressed())
            MenuBack();
        pm::End(g_status, kMenuVersion);
        return;
    }

    pm::Heading("Dummy recording");
    TrainingStatus status;
    training_status(&status);
    char slots[3][32];
    const char *slot_names[3];
    for (int i = 0; i < 3; ++i) {
        _snprintf_s(slots[i], sizeof slots[i], _TRUNCATE, "%d   (%.1f / %.0f s)", i + 1,
                    status.length[i] / 60.0f, TRAINING_MAX_FRAMES / 60.0f);
        slot_names[i] = slots[i];
    }
    pm::Choice("Slot", slot, slot_names, 3,
               "Each slot holds up to 10 seconds, for this Sparring session. Recording again replaces it.");
    pm::Toggle("Loop playback", loop, "Play the slot over and over until Escape.");
    const bool ready = training_can_record() != 0;
    const char *why = "Enter a solo Sparring fight, close the game's pause menu, and turn off Exercise and the "
                      "free camera to record or play.";
    if (pm::Action("Record dummy", ready ? "You control the dummy until Escape; its inputs go into the slot. "
                   "Directions replay relative to the dummy's facing; positions are not reset." : why, ready) &&
        training_start(TRAINING_RECORD, slot, 0))
        doa3_ui_toggle();
    if (pm::Action("Play", ready ? "The dummy plays the slot back (Escape stops it)." : why,
                   ready && status.length[slot] != 0) &&
        training_start(TRAINING_PLAY, slot, loop))
        doa3_ui_toggle();
    if (pm::Action("Clear slot", "Empties the slot.", status.length[slot] != 0)) training_clear(slot);
    if (!ready) pm::Note("Not available right now.");

    {   /* Second controller drives the dummy (0.1.12) */
        int enabled = 0, port = 1;
        training_control_get(&enabled, &port);
        int human = training_human_port();
        bool tag = training_control_partner() != 0;
        const char *who = tag ? "Partner" : "Dummy";
        const char *cpu = tag ? "your controller" : "CPU";
        pm::Heading("Second controller");
        bool on = enabled != 0;
        if (pm::Toggle(tag ? "Controller controls your tag partner" : "Controller controls the dummy", on,
                       tag ? "Tag Sparring: the chosen controller plays your tag partner while it is on point; "
                             "you play the other member. It goes back to your controller when that controller "
                             "is unplugged."
                           : "The chosen controller plays the dummy. It goes back to the CPU when that "
                             "controller is unplugged, and while a recording plays or records."))
            training_control_set(on ? 1 : 0, port);
        char ports[4][48];
        const char *port_names[4];
        for (int p = 0; p < 4; ++p) {
            _snprintf_s(ports[p], sizeof ports[p], _TRUNCATE, "Player %d%s", p + 1,
                        p == human ? " (yours)" : training_port_connected(p) ? "" : " (not connected)");
            port_names[p] = ports[p];
        }
        int pick = port;
        if (pm::Choice("Controller", pick, port_names, 4,
                       "Which player's controller (as set in Controls). Your own is skipped.")) {
            if (pick == human) pick = (pick + (pick == (port + 1) % 4 ? 1 : 3)) % 4;
            training_control_set(enabled, pick);
        }
        char line[96];
        if (!enabled) _snprintf_s(line, sizeof line, _TRUNCATE, "%s: %s", who, cpu);
        else if (training_control_active()) _snprintf_s(line, sizeof line, _TRUNCATE, "%s: Player %d controller", who, port + 1);
        else if (port == human) _snprintf_s(line, sizeof line, _TRUNCATE, "%s: %s (that is your own controller)", who, cpu);
        else if (!training_port_connected(port)) _snprintf_s(line, sizeof line, _TRUNCATE, "%s: %s (no controller there)", who, cpu);
        else if (tag) _snprintf_s(line, sizeof line, _TRUNCATE, "Partner: your controller until the fight is running");
        else _snprintf_s(line, sizeof line, _TRUNCATE, "Dummy: CPU until the fight is running and this menu is closed");
        pm::Note(line);
    }

    if (g_doa3_state_status) {   /* rollback.31: save state test (also F5 / F9, menu open or not) */
        const char *st = g_doa3_state_status == 1 ? "Starting" : g_doa3_state_status == 2 ? "Running" : "Stopped";
        pm::Heading("Save state (test)");
        if (pm::Action("Save state", "Saves a full state at the next frame boundary (F5).",
                       g_doa3_state_status == 2, st))
            g_doa3_state_request = 1;
        if (pm::Action("Load state", "Loads the saved state at the next frame boundary (F9).",
                       g_doa3_state_status == 2))
            g_doa3_state_request = 2;
    }
    pm::Heading("Stagger Escape");
    {
        static const char *kStaggerHelp =
            "Holds how quickly the fighter recovers from a critical stun. Each input in a critical stun or "
            "guard break adds 3% (up to 100%) and every idle frame takes 1%; 0% plays the stun at normal "
            "speed, 100% at double. Above 0% the value is held at the start of every frame (that frame's "
            "input applies on top); 0% leaves the game's own value.";
        int human = HumanSide();
        /* rollback.414 (Matt): one row, 0% to 100% in 5% steps with no wrap;
         * 0% is no hold (the game's own value), above it the hold is on */
        for (int side = 0; side < 2; ++side) {
            int hold = 0; float value = 1.0f;
            training_stagger_hold_get(side, &hold, &value);
            const char *tagname = side == human ? " (you)" : human >= 0 ? " (dummy)" : "";
            char label[48];
            _snprintf_s(label, sizeof label, _TRUNCATE, "Fighter %d%s Value", side + 1, tagname);
            int pct = hold ? (int)((value - 1.0f) * 100.0f + 0.5f) : 0;
            if (pm::Step(label, pct, 0, 100, 5, "%d%%", kStaggerHelp))
                training_stagger_hold(side, pct > 0 ? 1 : 0, 1.0f + pct / 100.0f);
        }   /* rollback.426 (Matt): no "Now:" note; the rows are the held values */
    }
    pm::Separator();
    if (pm::Action("Back", "Goes back. These settings last for this Sparring session.") || pm::BackPressed())
        MenuBack();
    pm::End(g_status, kMenuVersion);
}

void DrawPauseMenu()
{
    pm::SetBlocked(false);   /* only Controls and the player screen block, while capturing */
    if (netboot_active() && g_screen != SCR_ONLINE &&
        !(g_screen == SCR_SPARRING && training_coop_menu()))   /* 2.0.1.9: and CO-OP Sparring's */
        g_screen = SCR_ONLINE;   /* rollback.237: netplay has the Online menu only */
    switch (g_screen) {
    case SCR_MAIN:    DrawMainScreen(); break;
    case SCR_DISPLAY: DrawDisplayScreen(); break;
    case SCR_SOUND:   DrawSoundScreen(); break;
    case SCR_GAME:    DrawGameScreen(); break;
    case SCR_QUIT:    DrawQuitScreen(); break;
    case SCR_CONTROLS: DrawControlsScreen(); break;
    case SCR_PLAYER:  DrawPlayerScreen(); break;
    case SCR_DEVICE:  DrawDeviceScreen(); break;
    case SCR_PHOTO:   DrawPhotoScreen(); break;
    case SCR_DEBUG:   DrawDebugScreen(); break;
    case SCR_ONLINE:  DrawOnlineScreen(); break;
    case SCR_LOBBY: DrawLobbyScreen(); break;
    case SCR_SPARRING: DrawSparringScreen(); break;
    }
}

} /* namespace */

/* ── C API ─────────────────────────────────────────────────────────────── */

static void LoadMenuSettings(void);
extern "C" int doa3_ui_init(void)
{
    if (g_ready) return 1;

    HWND hwnd = d3d8_GetHWND();
    ID3D11Device *dev = d3d8_GetD3D11Device();
    ID3D11DeviceContext *ctx = d3d8_GetD3D11Context();
    if (!hwnd || !dev || !ctx) return 0;

    IMGUI_CHECKVERSION();
    ImGui::CreateContext();
    ImGuiIO &io = ImGui::GetIO();
    /* No imgui.ini: the overlay is one centred window, and writing a settings
     * file into the game's working directory is just clutter. */
    io.IniFilename = nullptr;
    /* Navigation and binding capture use the game's unified controller path. */
    io.ConfigFlags |= ImGuiConfigFlags_NavEnableGamepad;
    ImGui::StyleColorsDark();
    g_base_style = ImGui::GetStyle();
    {   char v[8];
        g_debug_tab = GetEnvironmentVariableA("DOA3_DEBUG", v, sizeof v) > 0 && v[0] == '1'; }
    LoadMenuSettings();

#ifdef _WIN32
    if (!ImGui_ImplWin32_Init(hwnd)) { ImGui::DestroyContext(); return 0; }
    if (!ImGui_ImplDX11_Init(dev, ctx)) {
        ImGui_ImplWin32_Shutdown();
        ImGui::DestroyContext();
        return 0;
    }
#else
    if (!ImGui_ImplSDL3_InitForD3D((SDL_Window *)hwnd)) { ImGui::DestroyContext(); return 0; }
    ImGui_ImplSDL3_SetGamepadMode(ImGui_ImplSDL3_GamepadMode_Manual, nullptr, 0);
    if (!ImGui_ImplDX11_Init(dev, ctx)) {
        ImGui_ImplSDL3_Shutdown();
        ImGui::DestroyContext();
        return 0;
    }
#endif

    g_ready = true;
    return 1;
}

extern "C" void doa3_ui_shutdown(void)
{
    combat_world_shutdown();
    if (!g_ready) return;
    g_ready = false;
    ui_sprites_release();   /* rollback.343 */
    ImGui_ImplDX11_Shutdown();
#ifdef _WIN32
    ImGui_ImplWin32_Shutdown();
#else
    ImGui_ImplSDL3_Shutdown();
#endif
    ImGui::DestroyContext();
}

extern "C" int doa3_ui_visible(void) { return g_visible ? 1 : 0; }

/* [General] PauseInMenu, read once. The first Esc press
 * toggles the menu before doa3_ui_init has run (that waits for the first
 * frame with something to draw), so the toggle reads them too: until 1.0.4.12
 * the first opening never paused. */
static void LoadMenuSettings(void)
{
    static bool s_loaded;
    if (s_loaded) return;
    s_loaded = true;
    g_pause_in_menu = GetPrivateProfileIntA("General", "PauseInMenu", 0, doa3_settings_ini_path()) != 0;
}

extern "C" void doa3_ui_toggle(void)
{
    LoadMenuSettings();
    g_quit_confirm = 0;
    g_restart_confirm = 0;
    ResetGameConfirms();
    if (g_visible && g_screen_dirty) SaveScreen(g_screen);   /* closed from a list screen */
    g_screen_dirty = false;
    g_visible = !g_visible;
    /* 1.0.4: opens where it was closed, except on a screen that no longer
     * applies (Sparring outside Sparring, the Debug window once hidden) or
     * the Quit question; those open the main list. */
    if (g_visible && ((g_screen == SCR_SPARRING && !training_available() && !training_coop_menu()) || g_screen == SCR_QUIT ||
                      (g_screen == SCR_DEBUG && !g_debug_tab)))
        g_screen = SCR_MAIN;
    SetMenuPause(g_visible && g_pause_in_menu);
    if (g_visible) g_status[0] = 0;   /* no message left over from last time */
    if (g_visible) g_sound_devices_dirty = true;
    if (g_visible) training_stop();
    g_listening = -1;
    g_armed = false;
    g_pending_vk = 0;
    g_screenshot_listening = false;
    /* The input mapping applies the configured menu capture policy. */
    pad_mapping_set_menu_open(g_visible ? 1 : 0);
    if (g_visible) free_camera_release_mouse();
    else { g_cursor_shown = true; g_cursor_last_move = GetTickCount64(); }   /* hides after 1 s idle */
    /* Show or hide the cursor now, without waiting for the mouse to move
     * (the window's thread answers WM_SETCURSOR; this may be the pad's). */
    doa3_host_set_cursor(1);
    {
        HWND hwnd = d3d8_GetHWND();
        POINT pt;
        RECT rc;
        if (hwnd && GetCursorPos(&pt) && GetWindowRect(hwnd, &rc) && PtInRect(&rc, pt)) {
            HWND over = WindowFromPoint(pt);
            if (over == hwnd || over == doa3_window_root(hwnd))
                PostMessageA(hwnd, WM_SETCURSOR, (WPARAM)hwnd, MAKELPARAM(HTCLIENT, WM_MOUSEMOVE));
        }
    }
}

extern "C" int doa3_ui_wndproc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp)
{
    if (msg == WM_KILLFOCUS || (msg == WM_ACTIVATEAPP && !wp)) {
        g_screenshot_listening = false;
        g_listening = -1;
        g_armed = false;
        g_pending_vk = 0;
    }
    /* Escape: cancel a listening row first, otherwise toggle the overlay. It is
     * handled here rather than as a bindable key so the menu can always be
     * closed, whatever the mapping says. */
    if (msg == WM_KEYDOWN && wp == VK_ESCAPE && !(lp & (1 << 30))) {
#ifndef _WIN32
        /* Ignore synthetic Escape emitted by Steam Input Desktop layout right
         * after a physical gamepad B press while the menu is open. */
        if (g_visible && g_gp_b_last_ms && GetTickCount64() - g_gp_b_last_ms < 200)
            return 1;
#endif
        if (g_visible && g_screenshot_listening) {
            g_screenshot_listening = false;
            SetStatus("Screenshot binding cancelled");
        } else if (g_visible && g_listening >= 0) {
            g_listening = -1;
            g_armed = false;
            SetStatus("Rebind cancelled");
        } else if (g_visible && g_screen == SCR_MAIN && (g_quit_confirm || g_restart_confirm)) {
            g_quit_confirm = 0;   /* 1.0.4.29: Esc answers the Quit / Restart question with No */
            g_restart_confirm = 0;
        } else if (g_visible && g_screen == SCR_GAME && AnyGameConfirmArmed()) {
            ResetGameConfirms();
        } else if (g_visible && g_screen != SCR_MAIN) {
            MenuBack();   /* 1.0.4: Esc goes back a screen */
        } else {
            doa3_ui_toggle();
        }
        return 1;
    }

    /* 1.0.2: Frame advance hotkeys, only while the Debug tab is enabled.
     * F8 repeats when held, stepping continuously. */
    if (g_debug_tab && msg == WM_KEYDOWN && !(g_visible && (g_listening >= 0 || g_screenshot_listening))) {
        if (wp == VK_F7 && !(lp & (1 << 30))) { FramePauseToggle(); return 1; }
        if (wp == VK_F8) { FrameStep(); return 1; }
    }

    if (msg == WM_KEYDOWN && wp == 'D' && g_visible && !(lp & (1 << 30)) &&
        (GetAsyncKeyState(VK_CONTROL) & 0x8000) && (GetAsyncKeyState(VK_SHIFT) & 0x8000)) {
        g_debug_tab = !g_debug_tab;
        SetStatus(g_debug_tab ? "Debug tab shown for this session" : "Debug tab hidden");
        return 1;
    }
    if ((msg == WM_KEYDOWN && wp != VK_SNAPSHOT && !(lp & (1 << 30))) ||
        (msg == WM_KEYUP && wp == VK_SNAPSHOT)) {
        if (g_visible && g_screenshot_listening) {
            if (debug_screenshot_key_set((int)wp)) {
                g_screenshot_listening = false;
                SetStatus(debug_screenshot_key_save() ? "Screenshot key saved" : "Key changed; could not save settings");
            } else SetStatus("Choose a single key other than Escape or a modifier");
            return 1;
        }
        /* rollback.33: save state test hotkeys, F5 save / F9 load, while the
         * test is running (DOA3_STATE_TEST). */
        if (msg == WM_KEYDOWN && g_doa3_state_status == 2 && (wp == VK_F5 || wp == VK_F9)) {
            g_doa3_state_request = wp == VK_F5 ? 1 : 2;
            return 1;
        }
        if (!g_visible && (int)wp == debug_screenshot_key_get() &&
            !(GetAsyncKeyState(VK_CONTROL) & 0x8000) && !(GetAsyncKeyState(VK_MENU) & 0x8000) &&
            !(GetAsyncKeyState(VK_LWIN) & 0x8000) && !(GetAsyncKeyState(VK_RWIN) & 0x8000)) {
            d3d8_screenshot_request();
            return 1;
        }
    }

    /* 1.0.2: the game has no use for the mouse, so while this menu is closed
     * the cursor over the game hides after a second without movement and
     * comes back after a quarter second of moving it (a bumped mouse does not
     * bring it back). The menu and the first-run setup always show it. */
    if (msg == WM_MOUSEMOVE && !g_visible) {
        ULONGLONG now = GetTickCount64();
        if (lp != g_cursor_last_pos) {             /* Windows repeats moves on the spot */
            g_cursor_last_pos = lp;
            if (now - g_cursor_last_move > 200) g_cursor_streak = now;   /* a new movement */
            g_cursor_last_move = now;
            if (!g_cursor_shown && now - g_cursor_streak >= 250) {
                g_cursor_shown = true;
                SetCursor(LoadCursor(NULL, IDC_ARROW));
                doa3_host_set_cursor(1);
            }
        }
    }
    if (msg == WM_SETCURSOR && !g_visible && LOWORD(lp) == HTCLIENT) {
        SetCursor(g_cursor_shown ? LoadCursor(NULL, IDC_ARROW) : NULL);
        return 1;
    }

    if (!g_ready || !g_visible) return 0;

    /* Grab the raw VK for a listening row before ImGui swallows it. */
    if (msg == WM_KEYDOWN && g_listening >= 0 && g_armed && wp != VK_ESCAPE)
        g_pending_vk = (int)wp;

    /* rollback.100: a key a keyboard player has bound means that player's
     * button in the menu (fed in UpdateGamepadNavigation), not its menu
     * meaning: Enter bound to B goes back. Keys nobody bound keep theirs.
     * Not while a text field or a rebind row has the keyboard.
     * rollback.195: key-ups always go through. A key pressed to bind a row
     * reaches ImGui as a key-down (the row is listening, so it is not
     * filtered); once bound, its key-up was swallowed here, so ImGui kept
     * it held and repeated it: binding Up to the Up arrow scrolled the list
     * up on its own, then Down to the Down arrow scrolled it again (a new
     * tester's first keyboard setup). A key-up for a key ImGui does not
     * think is down does nothing. */
    if (msg == WM_KEYDOWN && g_listening < 0 && !g_screenshot_listening &&
        !ImGui::GetIO().WantTextInput && !pm::TextEntryActive() && !OnlineTyping() && pad_mapping_capture_menu() &&   /* rollback.223/224 */
        pad_mapping_menu_key_bound((int)wp))
        return 1;
#ifdef _WIN32
    ImGui_ImplWin32_WndProcHandler(hwnd, msg, wp, lp);
#endif

    /* Keep mouse/keyboard out of the game while the overlay has them. */
    ImGuiIO &io = ImGui::GetIO();
    switch (msg) {
    case WM_KEYDOWN: case WM_KEYUP: case WM_SYSKEYDOWN: case WM_SYSKEYUP: case WM_CHAR:
        return io.WantCaptureKeyboard ? 1 : 0;
    case WM_MOUSEMOVE:
    case WM_LBUTTONDOWN: case WM_LBUTTONUP: case WM_LBUTTONDBLCLK:
    case WM_RBUTTONDOWN: case WM_RBUTTONUP: case WM_RBUTTONDBLCLK:
    case WM_MBUTTONDOWN: case WM_MBUTTONUP: case WM_MBUTTONDBLCLK:
    case WM_MOUSEWHEEL:  case WM_MOUSEHWHEEL:
        return io.WantCaptureMouse ? 1 : 0;
    default:
        return 0;
    }
}

#ifndef _WIN32
static int sdl_scancode_to_vk(SDL_Scancode sc)
{
    if (sc >= SDL_SCANCODE_A && sc <= SDL_SCANCODE_Z) return 'A' + (int)(sc - SDL_SCANCODE_A);
    if (sc >= SDL_SCANCODE_1 && sc <= SDL_SCANCODE_9) return '1' + (int)(sc - SDL_SCANCODE_1);
    if (sc == SDL_SCANCODE_0) return '0';
    if (sc >= SDL_SCANCODE_F1 && sc <= SDL_SCANCODE_F12) return VK_F1 + (int)(sc - SDL_SCANCODE_F1);
    if (sc >= SDL_SCANCODE_KP_1 && sc <= SDL_SCANCODE_KP_9) return VK_NUMPAD1 + (int)(sc - SDL_SCANCODE_KP_1);
    switch (sc) {
    case SDL_SCANCODE_BACKSPACE:    return VK_BACK;
    case SDL_SCANCODE_TAB:          return VK_TAB;
    case SDL_SCANCODE_RETURN:
    case SDL_SCANCODE_KP_ENTER:     return VK_RETURN;
    case SDL_SCANCODE_LSHIFT:       return VK_LSHIFT;
    case SDL_SCANCODE_RSHIFT:       return VK_RSHIFT;
    case SDL_SCANCODE_LCTRL:        return VK_LCONTROL;
    case SDL_SCANCODE_RCTRL:        return VK_RCONTROL;
    case SDL_SCANCODE_LALT:         return VK_LMENU;
    case SDL_SCANCODE_RALT:         return VK_RMENU;
    case SDL_SCANCODE_PAUSE:        return VK_PAUSE;
    case SDL_SCANCODE_CAPSLOCK:     return VK_CAPITAL;
    case SDL_SCANCODE_ESCAPE:       return VK_ESCAPE;
    case SDL_SCANCODE_SPACE:        return VK_SPACE;
    case SDL_SCANCODE_PAGEUP:       return VK_PRIOR;
    case SDL_SCANCODE_PAGEDOWN:     return VK_NEXT;
    case SDL_SCANCODE_END:          return VK_END;
    case SDL_SCANCODE_HOME:         return VK_HOME;
    case SDL_SCANCODE_LEFT:         return VK_LEFT;
    case SDL_SCANCODE_UP:           return VK_UP;
    case SDL_SCANCODE_RIGHT:        return VK_RIGHT;
    case SDL_SCANCODE_DOWN:         return VK_DOWN;
    case SDL_SCANCODE_INSERT:       return VK_INSERT;
    case SDL_SCANCODE_DELETE:       return VK_DELETE;
    case SDL_SCANCODE_KP_0:         return VK_NUMPAD0;
    case SDL_SCANCODE_SEMICOLON:    return VK_OEM_1;
    case SDL_SCANCODE_EQUALS:       return VK_OEM_PLUS;
    case SDL_SCANCODE_COMMA:        return VK_OEM_COMMA;
    case SDL_SCANCODE_MINUS:        return VK_OEM_MINUS;
    case SDL_SCANCODE_PERIOD:       return VK_OEM_PERIOD;
    case SDL_SCANCODE_SLASH:        return VK_OEM_2;
    case SDL_SCANCODE_GRAVE:        return VK_OEM_3;
    case SDL_SCANCODE_LEFTBRACKET:  return VK_OEM_4;
    case SDL_SCANCODE_BACKSLASH:    return VK_OEM_5;
    case SDL_SCANCODE_RIGHTBRACKET: return VK_OEM_6;
    case SDL_SCANCODE_APOSTROPHE:   return VK_OEM_7;
    default:                        return 0;
    }
}

extern "C" int doa3_ui_sdl_event(const void *sdl_ev)
{
    if (!g_ready || !sdl_ev) return 0;
    const SDL_Event *ev = (const SDL_Event *)sdl_ev;
    if (ev->type == SDL_EVENT_MOUSE_MOTION) {
        g_cursor_last_move = GetTickCount64();
        if (!g_cursor_shown) { g_cursor_shown = true; ShowCursor(TRUE); }
    }
    if (!g_visible) return 0;
    if (ev->type == SDL_EVENT_KEY_DOWN) {
        int vk = sdl_scancode_to_vk(ev->key.scancode);
        if (g_listening >= 0 && g_armed && vk != 0 && vk != VK_ESCAPE && !ev->key.repeat)
            g_pending_vk = vk;
        /* Match doa3_ui_wndproc on Windows: swallow bound player menu keys on
         * key-down so they only drive ImGui via UpdateGamepadNavigation(), not
         * twice as both keyboard and gamepad keys. Key-ups still pass through. */
        if (g_listening < 0 && !g_screenshot_listening &&
            !ImGui::GetIO().WantTextInput && !pm::TextEntryActive() && !OnlineTyping() &&
            pad_mapping_capture_menu() && vk != 0 && pad_mapping_menu_key_bound(vk))
            return 1;
    }
    ImGui_ImplSDL3_ProcessEvent(ev);
    ImGuiIO &io = ImGui::GetIO();
    if (ev->type == SDL_EVENT_KEY_DOWN || ev->type == SDL_EVENT_KEY_UP || ev->type == SDL_EVENT_TEXT_INPUT)
        return io.WantCaptureKeyboard ? 1 : 0;
    if (ev->type == SDL_EVENT_MOUSE_MOTION || ev->type == SDL_EVENT_MOUSE_BUTTON_DOWN ||
        ev->type == SDL_EVENT_MOUSE_BUTTON_UP || ev->type == SDL_EVENT_MOUSE_WHEEL)
        return io.WantCaptureMouse ? 1 : 0;
    return 0;
}
#endif

extern "C" void doa3_ui_render(void)
{
    PollControllerHotkeys();   /* 1.0.2 */
    /* 1.0.2: hide the cursor after a second without mouse movement. */
    if (g_cursor_shown && !g_visible && GetTickCount64() - g_cursor_last_move > 1000) {
        g_cursor_shown = false;
        doa3_host_set_cursor(0);
        HWND hwnd = d3d8_GetHWND();
        POINT pt;
        if (hwnd && GetCursorPos(&pt)) {
            HWND over = WindowFromPoint(pt);
            if (over == hwnd || over == doa3_window_root(hwnd))
                PostMessageA(hwnd, WM_SETCURSOR, (WPARAM)hwnd, MAKELPARAM(HTCLIENT, WM_MOUSEMOVE));
        }
    }
    TickPerformanceOverlay();
    free_camera_tick(d3d8_GetHWND(), g_visible ? 1 : 0);
    {   /* rollback.413 (Matt): Show Move Info is set from the Sparring menu
         * only, which closes when Sparring ends; it goes off with it.
         * 2.1.0.52: and comes back on with the next Sparring fight, for the
         * session (g_sparring_panes). */
        static bool s_sparring;
        const unsigned panes = COMBAT_FRAMES | COMBAT_FRAME_METER;
        bool now = training_available() != 0;
        if (s_sparring && !now) {
            g_sparring_panes = combat_debug_stored_flags() & panes;
            if (g_sparring_panes) {
                combat_debug_set_flags(combat_debug_stored_flags() & ~panes);
                CombatMoveHudResetView();
            }
        } else if (!s_sparring && now && g_sparring_panes) {
            combat_debug_set_flags(combat_debug_stored_flags() | g_sparring_panes);
            g_sparring_panes = 0;
        }
        s_sparring = now;
    }
    TrainingStatus training;
    training_status(&training);
    if (!training_available() && training.mode!=TRAINING_IDLE) {
        training_stop();
        training_status(&training);
    }
    /* Nothing to do on a normal frame unless the menu is open or online play
     * has something to say over the game. */
    if (!g_visible && !NetplayBannerPending() && !(netboot_active() && g_net_hud) && !NameTagsPending() && !combat_debug_flags() && !PerformanceOverlayEnabled() && training.mode==TRAINING_IDLE &&
        !ToastsPending() && !FolderBannerPending() &&
        !g_doa3_frame_paused) return;
    if (!g_ready && !doa3_ui_init()) return;

    ID3D11DeviceContext *ctx = d3d8_GetD3D11Context();
    /* Drawn after the guest frame has been scaled into the window, so the
     * overlay is at window resolution and lines up with the mouse. */
    ID3D11RenderTargetView *rtv = d3d8_GetPresentRTV();
    if (!ctx || !rtv) return;

    /* The overlay replaces the output-merger targets and the viewport below.
     * Save the viewport: the guest only re-sets its own when it calls
     * SetViewport, not once a frame. */
    D3D11_VIEWPORT prev_vp[D3D11_VIEWPORT_AND_SCISSORRECT_OBJECT_COUNT_PER_PIPELINE];
    UINT prev_nvp = D3D11_VIEWPORT_AND_SCISSORRECT_OBJECT_COUNT_PER_PIPELINE;
    ctx->RSGetViewports(&prev_nvp, prev_vp);
    /* ...and the output-merger targets (0.0.177). This used to end with
     * d3d8_RestoreDefaultTarget(), which marks the guest frame as bound; when
     * the frame was presented with an offscreen target bound (Zack costume
     * 3's environment-map pass), the presenter then put that offscreen
     * target back while the layer believed the guest frame was bound, so
     * the next frame's switch to the frame buffer was skipped and every
     * draw went into the 256x256 target: the black Zack cutscenes, with the
     * performance overlay or the menu up. Changing the internal resolution
     * rebinds the guest frame, which is why that cleared it. */
    ID3D11RenderTargetView *prev_rtv = nullptr;
    ID3D11DepthStencilView *prev_dsv = nullptr;
    ctx->OMGetRenderTargets(1, &prev_rtv, &prev_dsv);

    if (!ImGui::IsAnyItemActive()) ApplyMenuScale();   /* not while the slider is held */
    ImGui_ImplDX11_NewFrame();
    {   /* rollback.112: with the menu closed, something drawn over the game
         * (the netplay connection bar, the performance overlay) must not
         * make the backend set the arrow every frame: the idle hide above
         * owns the cursor then (Matt: it stayed up in netplay). */
        ImGuiIO &cio = ImGui::GetIO();
        if (g_visible) cio.ConfigFlags &= ~ImGuiConfigFlags_NoMouseCursorChange;
        else cio.ConfigFlags |= ImGuiConfigFlags_NoMouseCursorChange;
    }
#ifdef _WIN32
    ImGui_ImplWin32_NewFrame();
#else
    ImGui_ImplSDL3_NewFrame();
#endif
    UpdateGamepadNavigation();
    ImGui::NewFrame();

    DrawCombatDebugOverlay();
    DrawPerformanceOverlay();
    DrawTrainingBanner();
    DrawFolderBanner();
    DrawPausedBanner();
    if (g_visible) DrawPauseMenu();
    DrawNetplayNames();   /* rollback.427 */
    DrawNetplayHud();
    DrawToasts();   /* 2.0.1.36: the notices, over everything */

    ImGui::Render();

    /* The pgraph translator and the movie presenter each bind their own target
     * and viewport; bind the backbuffer explicitly rather than inheriting
     * whatever the last draw left set. */
    D3D11_VIEWPORT vp;
    vp.TopLeftX = 0.0f; vp.TopLeftY = 0.0f;
    vp.Width  = (FLOAT)d3d8_GetPresentWidth();
    vp.Height = (FLOAT)d3d8_GetPresentHeight();
    vp.MinDepth = 0.0f; vp.MaxDepth = 1.0f;
    ctx->OMSetRenderTargets(1, &rtv, nullptr);
    ctx->RSSetViewports(1, &vp);

    ImGui_ImplDX11_RenderDrawData(ImGui::GetDrawData());
    /* Hand the output merger back as it was, depth buffer included. The bind
     * above passes a null depth-stencil view; leaving that bound means every
     * guest draw afterwards runs with no depth test and no depth writes. */
    ctx->OMSetRenderTargets(1, &prev_rtv, prev_dsv);
    if (prev_rtv) prev_rtv->Release();
    if (prev_dsv) prev_dsv->Release();
    if (prev_nvp) ctx->RSSetViewports(prev_nvp, prev_vp);
}
