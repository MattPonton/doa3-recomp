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
#include "backends/imgui_impl_win32.h"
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
#include "../game/game_audio.h"
#include "../game/debug_settings.h"
#include "../game/debug_capture.h"
#include "../game/free_camera.h"
#include "../d3d/d3d8_debug_views.h"
#include "../d3d/d3d8_screenshot.h"
#include "../game/log_settings.h"
#include "../game/dip_switches.h"
#include "../game/update_check.h"
#include "../game/doa3_version.h"
#include "../game/doa2u_costumes.h"   /* 1.0.4: DOA2U import */
#include "../game/doa3pp_costumes.h"  /* rollback.474: 3++ costumes import */
extern "C" {
#include "../game/xiso_extract.h"
#include "../game/doa3pp.h"   /* rollback.437 */
#include "../game/doa2u_stage.h"   /* rollback.480: datahdd.afs (Yozakura) */
#include "../game/doa2u_xbe.h"     /* rollback.480: DOA2.xbe (DOA2U's own tables) */
const WCHAR *xbox_path_disc_dir(void);
const WCHAR *xbox_path_doa2u_dir(void);   /* rollback.436 */
int doa3_window_foreground(HWND h);       /* window_host.c, rollback.449 */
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
extern IMGUI_IMPL_API LRESULT ImGui_ImplWin32_WndProcHandler(HWND, UINT, WPARAM, LPARAM);

namespace {

bool g_ready   = false;
bool g_visible = false;
bool g_screenshot_listening = false;
/* 1.0.2: controller hotkeys switch tabs (L1 / R1); see PollControllerHotkeys. */
int g_tab_current = 0, g_tab_request = -1;
/* 1.0.4: the list menu (pause_menu.cpp). The screens not yet moved to it
 * open the tabbed window on their tab (SCR_CLASSIC); leaving it comes back
 * to the list. */
enum MenuScreen { SCR_MAIN, SCR_DISPLAY, SCR_SOUND, SCR_GAME, SCR_QUIT, SCR_CLASSIC,
                  SCR_CONTROLS, SCR_PLAYER, SCR_DEVICE, SCR_PHOTO, SCR_SPARRING, SCR_ONLINE, SCR_REPLAYS,
                  SCR_LOBBY, SCR_DEBUG };
MenuScreen g_screen = SCR_MAIN;
int g_quit_confirm;   /* 1.0.4.29: the Quit row's question (pm::Confirm) */
pm::State g_pm_main, g_pm_display, g_pm_sound, g_pm_game, g_pm_quit,
          g_pm_controls, g_pm_player, g_pm_device, g_pm_photo, g_pm_sparring, g_pm_online, g_pm_replays,
          g_pm_lobby, g_pm_debug;
/* 1.0.4: after a binding is captured, the list ignores input until the
 * captured key or control is let go (so a held d-pad or A does not also
 * move the selection or start listening again). */
PadBinding g_bind_release = { 0, 0 };
bool g_screen_dirty = false;      /* a setting on this screen changed: save on Back */
/* 1.0.4: "Pause the game while this menu is open" ([General] PauseInMenu),
 * through the frame-advance hold (recomp_manual.c). */
bool g_pause_in_menu = false;
bool g_menu_paused = false;
void MenuBack();
/* Cursor over the game while the menu is closed (doa3_ui_wndproc). */
bool g_cursor_shown = false;
ULONGLONG g_cursor_last_move, g_cursor_streak;
LPARAM g_cursor_last_pos = -1;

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

/* 0.2.16: a "(?)" after the previous item; its text shows on hover, so the
 * long explanations no longer take up the tabs. */
void HelpMarker(const char *text)
{
    ImGui::SameLine();
    ImGui::TextDisabled("(?)");
    if (ImGui::IsItemHovered(ImGuiHoveredFlags_ForTooltip)) {
        ImGui::BeginTooltip();
        ImGui::PushTextWrapPos(ImGui::GetFontSize() * 30.0f);
        ImGui::TextUnformatted(text);
        ImGui::PopTextWrapPos();
        ImGui::EndTooltip();
    }
}

/* 0.2.16: menu size (General tab), [General] MenuScale= percent. The font is
 * rebuilt at the new size (sharp text) and every style size scaled, before
 * the next ImGui frame. */
int   g_menu_scale = 100;
int   g_menu_scale_built = 0;
bool  g_menu_resize = false;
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
    g_menu_resize = true;
}

/* Every player's assigned controller, including native PS4 (rollback.337; was player 1's only).
 * The Win32 backend's hardcoded XInput-slot-0 navigation is disabled.
 * (rollback.339: always on now; the option is gone.) With it off, the controller kept
 * driving the game while the menu is open, so it must not also drive the
 * menu: report no gamepad (every button released) and leave the menu to
 * the mouse and keyboard. Rebinding reads the raw device separately. */
void UpdateGamepadNavigation()
{
    ImGuiIO &io = ImGui::GetIO();
    XINPUT_STATE state = {};
    bool connected = pad_mapping_capture_menu() != 0 &&
                     xbox_InputGetMenuState(&state) == ERROR_SUCCESS;   /* rollback.337: any player's pad */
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

/* ── Controls section ─────────────────────────────────────────────────────*/

/* "Reset to defaults" and "Save" at the right end of the row, the last
 * status message at the left. Returns 1 for reset, 2 for save. */
int ResetSaveRow()
{
    const ImGuiStyle &style = ImGui::GetStyle();
    float w = ImGui::CalcTextSize("Reset to defaults").x + ImGui::CalcTextSize("Save").x +
              style.FramePadding.x * 4.0f + style.ItemSpacing.x;
    float right = ImGui::GetCursorPosX() + ImGui::GetContentRegionAvail().x;
    int hit = 0;
    ImGui::AlignTextToFramePadding();
    if (g_status[0]) ImGui::TextDisabled("%s", g_status);
    else ImGui::TextUnformatted("");
    ImGui::SameLine(right - w);
    if (ImGui::Button("Reset to defaults")) hit = 1;
    ImGui::SameLine();
    if (ImGui::Button("Save")) hit = 2;
    return hit;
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

static void DrawPlayerControls()
{
    static const char *types[] = { "Duke", "Controller S", "Fight Stick" };
    DWORD physical = xbox_InputPhysicalMask();
    PadMapping *m = pad_mapping_get_player(g_input_player);
    char device_labels[3 + XBOX_HOST_CONTROLLERS][64];
    strcpy_s(device_labels[0], "Automatic");
    strcpy_s(device_labels[1], "None");
    strcpy_s(device_labels[2], "Keyboard");
    for (int i = 0; i < XBOX_HOST_CONTROLLERS; ++i)
        ControllerLabel(i, physical, device_labels[i + 3], sizeof device_labels[i + 3]);
    const int devices[] = { PAD_DEVICE_AUTO, PAD_DEVICE_NONE, PAD_DEVICE_KEYBOARD, 0, 1, 2, 3, 4, 5, 6, 7 };
    int selected = 0;
    for (int i = 0; i < 3 + XBOX_HOST_CONTROLLERS; ++i) if (devices[i] == pad_mapping_device(g_input_player)) selected = i;
    ImGui::SetNextItemWidth(270.0f);
    if (ImGui::BeginCombo("Input device", device_labels[selected])) {
        for (int i = 0; i < 3 + XBOX_HOST_CONTROLLERS; ++i) {
            /* Only connected controllers are offered. The current choice stays
             * listed (as "disconnected") so an assignment to an unplugged
             * pad can still be seen and changed. */
            if (i >= 3 && !(physical & (1u << (i - 3))) && i != selected) continue;
            if (!ImGui::Selectable(device_labels[i], i == selected)) continue;
            pad_mapping_set_device(g_input_player, devices[i]);
            g_listening = -1; g_pending_vk = 0;
            SetStatus("Device changed; Save to keep settings");
        }
        if (!(physical & ((1u << XBOX_HOST_CONTROLLERS) - 1u)))
            ImGui::TextDisabled("No controllers connected");
        ImGui::EndCombo();
    }
    int type = pad_mapping_type(g_input_player);
    ImGui::SetNextItemWidth(270.0f);
    if (ImGui::Combo("Xbox controller type", &type, types, PAD_TYPE_COUNT)) {
        pad_mapping_set_type(g_input_player, type);
        g_listening = -1; g_pending_vk = 0;
        SetStatus("Controller type changed.");
    }
    int slot = xbox_InputAssignedSlot(g_input_player);
    if (slot >= 0) {
        char using_label[64];
        ControllerLabel(slot, physical, using_label, sizeof using_label);
        ImGui::TextDisabled("Using %s", using_label);
    }
    else if (pad_mapping_device(g_input_player) == PAD_DEVICE_KEYBOARD)
        ImGui::TextDisabled("Using keyboard; bind keys below");
    else ImGui::TextDisabled("No physical controller assigned");
    ImGui::TextWrapped("Each player has separate bindings. Assigning a controller moves it from any other explicit assignment. "
                       "Automatic uses an available controller; Player 1 can also use bound keys.");

    switch (ResetSaveRow()) {
    case 1:
        pad_mapping_reset_player(g_input_player);
        g_listening = -1;
        SetStatus("This player's key bindings set to default");
        break;
    case 2:
        SetStatus(pad_mapping_save(NULL) ? "Saved doa3_input.ini"
                                         : "Could not write doa3_input.ini");
        break;
    }

    ImGui::Separator();

    if (!ImGui::BeginTable("##pad", 2,
                           ImGuiTableFlags_Borders | ImGuiTableFlags_RowBg |
                           ImGuiTableFlags_ScrollY | ImGuiTableFlags_SizingStretchProp))
        return;

    ImGui::TableSetupColumn("Xbox control", ImGuiTableColumnFlags_WidthFixed, 140.0f);
    ImGui::TableSetupColumn("Bound to");
    ImGui::TableSetupScrollFreeze(0, 1);
    ImGui::TableHeadersRow();

    const char *group = nullptr;
    for (int row = 0; row < PADCTL_COUNT; ++row) {
        const int i = pad_ctl_display_order(row);
        const char *g = pad_ctl_group(i);
        if (!group || strcmp(g, group) != 0) {
            group = g;
            ImGui::TableNextRow(ImGuiTableRowFlags_Headers);
            ImGui::TableSetColumnIndex(0);
            ImGui::TextDisabled("%s", g);
            ImGui::TableSetColumnIndex(1);
            ImGui::TextUnformatted("");
        }

        ImGui::TableNextRow();
        ImGui::TableSetColumnIndex(0);
        ImGui::TextUnformatted(pad_ctl_key(i));

        ImGui::TableSetColumnIndex(1);
        ImGui::PushID(i);
        const bool listening = (g_listening == i);
        char label[96];
        if (listening) _snprintf_s(label, sizeof(label), _TRUNCATE, "%s", "[ press an input ]");
        else           pad_binding_label(m->b[i], label, sizeof(label));

        if (listening) ImGui::PushStyleColor(ImGuiCol_Button, ImVec4(0.55f, 0.38f, 0.10f, 1.0f));
        if (ImGui::Button(label, ImVec2(-1.0f, 0.0f))) {
            g_listening  = listening ? -1 : i;
            g_armed      = false;
            g_pending_vk = 0;
        }
        if (listening) ImGui::PopStyleColor();

        if (ImGui::BeginPopupContextItem("##ctx")) {
            if (ImGui::MenuItem("Clear")) { m->b[i].kind = PADSRC_NONE; m->b[i].code = 0; }
            ImGui::EndPopup();
        }
        ImGui::PopID();
    }
    ImGui::EndTable();

    /* Resolve a listening row. Skipping one frame keeps the initiating mouse
     * click (and a key still held from opening the menu) out of the capture. */
    if (g_listening >= 0 && g_listening < PADCTL_COUNT) {
        if (!g_armed) {
            g_armed = true;
        } else {
            PadBinding cap;
            if (CaptureBinding(cap)) {
                m->b[g_listening] = cap;
                char lbl[96];
                pad_binding_label(cap, lbl, sizeof(lbl));
                char msg[160];
                _snprintf_s(msg, sizeof(msg), _TRUNCATE, "%s bound to %s",
                            pad_ctl_key(g_listening), lbl);
                SetStatus(msg);
                g_listening = -1;
                g_armed = false;
            }
        }
    }


}

extern "C" volatile LONG g_doa3_trace_request;   /* recomp_manual.c */
extern "C" int g_doa3_state_request, g_doa3_state_status;
/* rollback_fight_window.c, DOA3_STATE_TEST */
extern "C" volatile LONG g_doa3_texdump_request;  /* nv2a_pgraph_d3d11.c */

void DrawControlsSection()
{
    static const char *players[] = { "Player 1", "Player 2", "Player 3", "Player 4" };
    bool focus_only = pad_mapping_focus_only() != 0;
    if (ImGui::Checkbox("Input only when focused", &focus_only)) {
        pad_mapping_set_focus_only(focus_only);
        SetStatus("Input focus setting changed.");
    }
    ImGui::TextDisabled("Applies to keyboard and controllers for all players.");
    if (ImGui::IsItemHovered())
        ImGui::SetTooltip("Turn off to allow gameplay input while another app is active.");
    if (ImGui::BeginTabBar("Player controllers")) {
        for (int player = 0; player < 4; ++player) {
            if (!ImGui::BeginTabItem(players[player])) continue;
            if (g_input_player != player) {
                g_input_player = player;
                g_listening = -1; g_armed = false; g_pending_vk = 0;
                g_status[0] = 0;
            }
            ImGui::PushID(player);
            DrawPlayerControls();
            ImGui::PopID();
            ImGui::EndTabItem();
        }
        ImGui::EndTabBar();
    }
}
/* ── Video section ────────────────────────────────────────────────────────*/

void DrawVideoSection()
{
    static const char *kWindow[] = { "Windowed", "Borderless fullscreen" };
    const char *kAspect[VIDEO_ASPECT_COUNT];
    for (int i = 0; i < VIDEO_ASPECT_COUNT; ++i) kAspect[i] = video_aspect_name(i);
    static const char *kScale[]  = { "1x (480p)", "2x (960p)", "3x (1440p)", "4x (1920p)", "5x (2400p)" };

    switch (ResetSaveRow()) {
    case 1:
        video_set_window_mode(VIDEO_BORDERLESS);
        video_set_aspect(VIDEO_ASPECT_16_9);
        video_set_scale(3);
        g_menu_scale = 100;
        ResetPerformanceOverlay();
        SetStatus("Video settings reset to defaults");
        break;
    case 2: {
        int ok = video_settings_save();
        char v[16]; _snprintf_s(v, sizeof v, _TRUNCATE, "%d", g_menu_scale);
        ok = WritePrivateProfileStringA("General", "MenuScale", v, doa3_settings_ini_path()) && ok;
        SetStatus(ok ? "Saved doa3_settings.ini" : "Could not write doa3_settings.ini");
        break;
    }
    }

    ImGui::Separator();

    int wm = video_get_window_mode();
    if (ImGui::Combo("Window type", &wm, kWindow, IM_ARRAYSIZE(kWindow)) &&
        wm != video_get_window_mode())
        video_set_window_mode(wm);

    int ar = video_get_aspect();
    if (ImGui::Combo("Aspect ratio", &ar, kAspect, IM_ARRAYSIZE(kAspect)) &&
        ar != video_get_aspect())
        video_set_aspect(ar);

    int sc = video_get_scale() - 1;
    if (ImGui::Combo("Internal resolution", &sc, kScale, IM_ARRAYSIZE(kScale)) &&
        sc + 1 != video_get_scale())
        video_set_scale(sc + 1);

    /* 0.2.17: the Escape menu's own size (was in General in 0.2.16). */
    ImGui::Spacing();
    ImGui::SeparatorText("Menu");
    ImGui::SetNextItemWidth(ImGui::GetFontSize() * 12.0f);
    ImGui::SliderInt("Menu size", &g_menu_scale, 100, 250, "%d%%", ImGuiSliderFlags_AlwaysClamp);
    if (ImGui::IsItemDeactivatedAfterEdit()) g_menu_scale = (g_menu_scale + 12) / 25 * 25;   /* 25 % steps */
    HelpMarker("Size of this menu and its text, in 25% steps; applied when you let go of the slider.");

    ImGui::Spacing();
    ImGui::SeparatorText("Performance");
    DrawPerformanceDebugMenu();
}

/* Audio output settings. */

void DrawAudioSection()
{
    switch (ResetSaveRow()) {
    case 1:
        audio_set_volume(50);
        audio_streamer_mode_set(0);
        SetStatus("Audio settings reset to defaults");
        break;
    case 2:
        SetStatus(audio_settings_save() ? "Saved doa3_settings.ini"
                                       : "Could not write doa3_settings.ini");
        break;
    }

    ImGui::Separator();
    int volume = audio_get_volume();
    if (ImGui::SliderInt("Master volume", &volume, 0, 100, "%d%%",
                         ImGuiSliderFlags_AlwaysClamp))
        audio_set_volume(volume);
    ImGui::TextWrapped("Overall output level of the PC version, applied after the game's own mix "
                       "(music, voices, sound effects and movies). 100%% leaves the game unchanged; the default is 50%%. "
                       "Choose Save to keep it for next time.");

    ImGui::Spacing();
    ImGui::SeparatorText("Game volume");
    {
        static const char *const names[3] = { "Music", "Sound effects", "Voice" };
        const bool ready = game_audio_available() != 0;
        if (!ready) ImGui::BeginDisabled();
        for (int ch = 0; ch < 3; ++ch) {
            int v = game_audio_get(ch);
            if (ImGui::SliderInt(names[ch], &v, 0, 100, "%d", ImGuiSliderFlags_AlwaysClamp))
                game_audio_request(ch, v);
        }
        if (!ready) ImGui::EndDisabled();
        ImGui::TextWrapped("The same settings as the game's Options > Audio Setting. "
                           "They apply immediately and are stored in the game's save the next time the game "
                           "saves (leaving Options, or after the credits).");
    }

    ImGui::Spacing();
    ImGui::SeparatorText("Streaming");
    {
        bool streamer = audio_streamer_mode_get() != 0;
        if (ImGui::Checkbox("Streamer mode", &streamer))
            audio_streamer_mode_set(streamer ? 1 : 0);
        ImGui::TextWrapped("Silences Aerosmith's licensed songs (\"Nine Lives\", \"Amazing\" and \"Home Tonight\") "
                           "wherever they play, including the opening, the credits and the sound test, by "
                           "setting the game's music volume to 0 while they play, then restoring your level. "
                           "Your saved music volume is never changed.");
        if (game_audio_streamer_muting())
            ImGui::TextDisabled("A licensed song is muted right now.");
    }
}

/* ── General section ──────────────────────────────────────────────────────*/

void DrawGeneralSection()
{
    switch (ResetSaveRow()) {
    case 1:
        doa3_log_set_enabled(0);
        update_check_set_enabled(1);
        dip_reset();
        SetStatus("General settings reset to defaults");
        break;
    case 2: {
        int ok = doa3_log_save();
        ok = update_check_save() && ok;
        ok = dip_save() && ok;
        SetStatus(ok ? "Saved doa3_settings.ini"
                     : "Could not write doa3_settings.ini");
        break;
    }
    }

    ImGui::Separator();

    if (g_doa3_folder_write_error) {
        ImGui::PushTextWrapPos(0.0f);
        ImGui::TextColored(ImVec4(1.0f, 0.55f, 0.45f, 1.0f), "%s (Windows error %lu)", kFolderWarning,
                           g_doa3_folder_write_error);
        ImGui::PopTextWrapPos();
        ImGui::Separator();
    }

    /* 1.0.2: close the game from the menu (same as the window's close button
     * or Alt+F4). */
    ImGui::PushStyleColor(ImGuiCol_Button,        ImVec4(0.62f, 0.12f, 0.12f, 1.0f));
    ImGui::PushStyleColor(ImGuiCol_ButtonHovered, ImVec4(0.78f, 0.18f, 0.18f, 1.0f));
    ImGui::PushStyleColor(ImGuiCol_ButtonActive,  ImVec4(0.90f, 0.22f, 0.22f, 1.0f));
    if (ImGui::Button("Exit Game")) {
        HWND hwnd = d3d8_GetHWND();
        if (hwnd) PostMessageA(hwnd, WM_CLOSE, 0, 0);
    }
    ImGui::PopStyleColor(3);
    HelpMarker("Closes " DOA3_GAME_TITLE ". Settings you have not saved are not kept, and progress is "
               "kept only as far as the game itself last saved.");
    ImGui::Spacing();

    bool upd = update_check_enabled() != 0;
    if (ImGui::Checkbox("Check for updates at boot", &upd))
        update_check_set_enabled(upd ? 1 : 0);
    HelpMarker("At start-up, asks GitHub for the latest release of this port (one small request; "
               "nothing is downloaded or installed). A newer release is announced over the game "
               "and here.");
    {
        int st = update_check_state();
        if (st == 1) ImGui::TextDisabled("Checking for updates...");
        else if (st == 2) ImGui::TextDisabled("Up to date (version %s).", DOA3_VER_STR_UI);
        else if (st == 4) ImGui::TextDisabled("Could not reach GitHub to check for updates.");
        else if (st == 3) {
            ImGui::Text("Version %s is available (you have %s).", update_check_latest(), DOA3_VER_STR_UI);
            ImGui::SameLine();
            if (ImGui::SmallButton("Open release page"))
                ShellExecuteA(NULL, "open", update_check_url(), NULL, NULL, SW_SHOWNORMAL);
        }
        if (st != 1) {
            if (st) ImGui::SameLine();
            if (ImGui::SmallButton("Check now")) update_check_now();
        }
    }

    /* Dip switches: quality-of-life toggles for the game, all off by default
     * (off = the original game's behaviour). */
    ImGui::Spacing();
    ImGui::SeparatorText("Dip Switches");
    for (int i = 0; i < DIP_COUNT; i++) {
        if (dip_hidden((dip_switch)i)) continue;
        bool d = dip_get((dip_switch)i) != 0;
        if (ImGui::Checkbox(dip_label((dip_switch)i), &d))
            dip_set((dip_switch)i, d ? 1 : 0);
        if (ImGui::IsItemHovered(ImGuiHoveredFlags_ForTooltip)) {
            ImGui::BeginTooltip();
            ImGui::PushTextWrapPos(ImGui::GetFontSize() * 28.0f);
            ImGui::TextUnformatted(dip_help((dip_switch)i));
            ImGui::PopTextWrapPos();
            ImGui::EndTooltip();
        }
    }

    /* 1.0.2: what a bug report needs, without the Debug tab. */
    ImGui::Spacing();
    ImGui::SeparatorText("Logging");
    bool on = doa3_log_enabled() != 0;
    if (ImGui::Checkbox("Write log files", &on))
        doa3_log_set_enabled(on ? 1 : 0);
    HelpMarker("Writes doa3_log.txt next to the game, for bug reports. Choose Save to keep this "
               "setting for next time.");
    if (ImGui::Button("Create a trace file")) {
        InterlockedExchange(&g_doa3_trace_request, 1);
        SetStatus("The next frame will be traced to the Diagnostics folder");
    }
    HelpMarker("Records the next frame's graphics commands (mtrace_manual_*.txt) and a screenshot "
               "(aa_*.bmp) in the Diagnostics folder next to the game. Use it while a visual bug is "
               "on screen; the game keeps running behind this menu. The folder is emptied at the next "
               "launch, so send the files before restarting the game.");
}

/* 0.2.16: a newer release: a notice at the top for 12 seconds, or until the
 * menu is opened (the General tab has the details and the link). */
ULONGLONG g_update_banner_until;
bool UpdateBannerPending()
{
    if (update_check_state() != 3) return false;
    if (!g_update_banner_until) g_update_banner_until = GetTickCount64() + 12000;
    return !g_visible && GetTickCount64() < g_update_banner_until;
}
void DrawUpdateBanner()
{
    if (!UpdateBannerPending()) return;
    char text[160];
    _snprintf_s(text, sizeof text, _TRUNCATE, DOA3_GAME_TITLE " recomp %s is available. Esc > Game for the release page.",
                update_check_latest());
    const ImGuiViewport *vp = ImGui::GetMainViewport();
    ImGui::SetNextWindowPos(ImVec2(vp->WorkPos.x + vp->WorkSize.x * 0.5f, vp->WorkPos.y + 24.0f),
                            ImGuiCond_Always, ImVec2(0.5f, 0.0f));
    ImGui::SetNextWindowBgAlpha(0.75f);
    if (ImGui::Begin("##update_banner", nullptr,
                     ImGuiWindowFlags_NoDecoration | ImGuiWindowFlags_NoInputs |
                     ImGuiWindowFlags_NoSavedSettings | ImGuiWindowFlags_NoFocusOnAppearing |
                     ImGuiWindowFlags_NoNav | ImGuiWindowFlags_AlwaysAutoResize))
        ImGui::TextUnformatted(text);
    ImGui::End();
}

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
 *   L1 / R1      previous / next tab, while the menu is open
 *   L3 + R1      screenshot
 *   L3 + Y       performance overlay on / off
 * A combination fires once when it becomes held. rollback.101: while L3 is
 * held the game does not see L3, R3, R1 or Y on that controller
 * (xinput_device.c hide_hotkeys), so a shortcut no longer reaches it. */
extern "C" void doa3_ui_toggle(void);
WORD g_hotkey_prev[XBOX_HOST_CONTROLLERS];
int NextTab(int from, int dir)
{
    for (int k = 1; k <= 7; ++k) {
        int t = ((from + dir * k) % 7 + 7) % 7;
        if (t == 5 && !training_available()) continue;
        if (t == 6 && !g_debug_tab) continue;
        return t;
    }
    return from;
}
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
        if (g_visible && g_screen == SCR_CLASSIC && !(now & L3) && !(before & L3)) {
            if (fired(L1)) g_tab_request = NextTab(g_tab_current, -1);
            else if (fired(R1)) g_tab_request = NextTab(g_tab_current, +1);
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

/* 1.0.2: a short notice when a screenshot has been written (or failed). It
 * appears after the frame was captured, so it is never in the picture. */
ULONGLONG g_shot_toast_until;
int g_shot_toast_seen = -1, g_shot_toast_ok;
bool ScreenshotToastPending()
{
    int ok = 0, n = d3d8_screenshot_finished(&ok);
    if (g_shot_toast_seen < 0) g_shot_toast_seen = n;   /* nothing from before this check */
    if (n != g_shot_toast_seen) {
        g_shot_toast_seen = n;
        g_shot_toast_ok = ok;
        g_shot_toast_until = GetTickCount64() + 2500;
    }
    return GetTickCount64() < g_shot_toast_until;
}
void DrawScreenshotToast()
{
    if (!ScreenshotToastPending()) return;
    const ImGuiViewport *vp = ImGui::GetMainViewport();
    ImGui::SetNextWindowPos(ImVec2(vp->WorkPos.x + vp->WorkSize.x - 16.0f,
                                   vp->WorkPos.y + vp->WorkSize.y - 16.0f),
                            ImGuiCond_Always, ImVec2(1.0f, 1.0f));
    ImGui::SetNextWindowBgAlpha(0.75f);
    if (ImGui::Begin("##screenshot_toast", nullptr,
                     ImGuiWindowFlags_NoDecoration | ImGuiWindowFlags_NoInputs |
                     ImGuiWindowFlags_NoSavedSettings | ImGuiWindowFlags_NoFocusOnAppearing |
                     ImGuiWindowFlags_NoNav | ImGuiWindowFlags_AlwaysAutoResize))
        ImGui::TextUnformatted(g_shot_toast_ok ? "Screenshot saved to the Screenshots folder."
                                               : "Screenshot failed (check disk space and folder permissions).");
    ImGui::End();
}

/* rollback.244: the host's notices from its room ("<name> joined your
 * lobby", "<name> is ready") as a small box at the bottom center, for 4 s,
 * unless the Online screen (which shows it) is open. */
static char g_lt_text[96];
static ULONGLONG g_lt_until;
bool LobbyToastPending()
{
    char b[96];
    if (netplay_take_toast(b, sizeof b) && !(g_visible && g_screen == SCR_ONLINE)) {
        _snprintf_s(g_lt_text, sizeof g_lt_text, _TRUNCATE, "%s", b);
        g_lt_until = GetTickCount64() + 4000;
    }
    if (doa2u_take_notice(b, sizeof b)) {   /* rollback.393: a DOA2U test file loaded (DOA3_DOA2U_DEV) */
        _snprintf_s(g_lt_text, sizeof g_lt_text, _TRUNCATE, "%s", b);
        g_lt_until = GetTickCount64() + 5000;
    }
    return GetTickCount64() < g_lt_until;
}
extern bool g_net_hud;
void DrawLobbyToast()
{
    LobbyToastPending();   /* also while the menu is up: one for the Online screen is dropped */
    if (GetTickCount64() >= g_lt_until || !g_lt_text[0]) return;
    const ImGuiViewport *vp = ImGui::GetMainViewport();
    ImFont *f = ImGui::GetFont();
    float fs = ImGui::GetFontSize() * 1.15f;
    ImVec2 ts = f->CalcTextSizeA(fs, FLT_MAX, 0, g_lt_text);
    float padx = fs * 1.2f, pady = fs * 0.6f;
    float w = ts.x + padx * 2, h = ts.y + pady * 2;
    float bottom = vp->Pos.y + vp->Size.y - (netboot_active() && g_net_hud ? ImGui::GetFontSize() * 2.6f : 0.0f) - vp->Size.y * 0.06f;
    ImVec2 a(vp->Pos.x + (vp->Size.x - w) * 0.5f, bottom - h), b(a.x + w, bottom);
    ULONGLONG left = g_lt_until - GetTickCount64();
    float alpha = left < 400 ? left / 400.0f : 1.0f;
    ImDrawList *dl = ImGui::GetForegroundDrawList();
    dl->AddRectFilled(a, b, IM_COL32(14, 22, 48, (int)(232 * alpha)), h * 0.25f);
    dl->AddRect(a, b, IM_COL32(52, 128, 255, (int)(255 * alpha)), h * 0.25f, 0, 1.5f);
    dl->AddText(f, fs, ImVec2(a.x + padx, a.y + pady), IM_COL32(235, 240, 250, (int)(255 * alpha)), g_lt_text);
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
    char who[80], ping[16], delay[16], ahead[16], rb[16], wait[24], sync[32], when[32];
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
    /* rollback.133: the game time from boot (frames / 60) and the frame:
     * the same moment on both sides and in a replay of the session, so a
     * moment can be named exactly (Matt) */
    snprintf(when, sizeof when, "%u:%02u  #%u", hi.frame / 3600u, (hi.frame / 60u) % 60u, hi.frame);
    const ImGuiViewport *vp = ImGui::GetMainViewport();
    float h = ImGui::GetFontSize() * 1.45f;
    float total = HudPillWidth(h, "", who) + HudPillWidth(h, "PING", ping) + HudPillWidth(h, "DELAY", delay) +
                  HudPillWidth(h, "AHEAD", ahead) + HudPillWidth(h, "RB", rb) + HudPillWidth(h, "WAITS", wait) + HudPillWidth(h, "SYNC", sync) +
                  HudPillWidth(h, "TIME", when) + HudPillWidth(h, "", state);
    ImVec2 at(vp->Pos.x + (vp->Size.x - total) * 0.5f, vp->Pos.y + vp->Size.y - h - h * 0.35f);
    ImDrawList *dl = ImGui::GetForegroundDrawList();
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
 * textures (texel columns x0..x1 of each letter). In a fight the tag is
 * drawn at the alpha the game draws the fighters' names with (0x66); on
 * Character Select it is opaque. The ImGui font is the fallback when the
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
                sel != -2 ? 255 : 0x66);   /* rollback.457: in a fight, the fighters' names' alpha */
    }
}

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

void DrawOnlineSection()
{
    static const char *kState[] = { "Off", "Armed - waiting for VS character select", "Session running" };
    static char s_join[128];
    static int  s_join_init = 0;
    static int  s_port = 0;
    np_status st;
    npl_status nl;
    netplay_get_status(&st);
    netplay_get(&nl);
    if (!s_join_init) {
        s_join_init = 1;
        s_join[0] = 0;   /* starts empty; nothing pre-filled */
    }
    if (!s_port) s_port = (int)netplay_port();

    bool online = nl.state != NPL_OFFLINE;
    bool connected = nl.state == NPL_CONNECTED || nl.state == NPL_INMATCH;

    if (netboot_active()) {
        /* rollback.89: this game is the restarted netplay one */
        char line[240];
        netboot_status(line, sizeof line);
        ImGui::TextWrapped("%s", line);
        ImGui::TextDisabled("Each player uses their own Player 1 controls (Controls screen). Esc > Online > Leave netplay ends it.");
        return;
    }

    /* status, with Save at the right end of the same line */
    {
        const ImGuiStyle &style = ImGui::GetStyle();
        float w = ImGui::CalcTextSize("Save").x + style.FramePadding.x * 2.0f;
        float right = ImGui::GetCursorPosX() + ImGui::GetContentRegionAvail().x;
        ImGui::AlignTextToFramePadding();
        ImGui::PushTextWrapPos(right - w - style.ItemSpacing.x);
        if (nl.state == NPL_INMATCH && nl.stalling)
            ImGui::TextColored(ImVec4(1.0f, 0.8f, 0.3f, 1.0f), "%s", nl.status);
        else if (nl.desynced)
            ImGui::TextColored(ImVec4(1.0f, 0.45f, 0.35f, 1.0f), "%s", nl.status);
        else
            ImGui::TextWrapped("%s", nl.status);
        ImGui::PopTextWrapPos();
        ImGui::SameLine(right - w);
        if (ImGui::Button("Save")) {
            netplay_set_port((unsigned short)s_port);
            SetStatus(netplay_settings_save() ? "Saved doa3_settings.ini" : "Could not write doa3_settings.ini");
        }
        if (g_status[0]) ImGui::TextDisabled("%s", g_status);
    }
    if (nl.event[0]) ImGui::TextWrapped("%s", nl.event);

    (void)connected;
    if (nl.is_host && online) {
        /* the host's code: the one thing the other player needs */
        ImGui::SeparatorText("Your code");
        if (nl.my_code[0]) {
            ImGui::Text("%s", nl.my_code);
            ImGui::SameLine();
            if (ImGui::SmallButton("Copy")) { ImGui::SetClipboardText(nl.my_code); SetStatus("Code copied"); }
            if (nl.my_code_note[0]) ImGui::TextDisabled("%s", nl.my_code_note);
        }
    } else if (!online) {
        ImGui::SeparatorText("Join");
        ImGui::SetNextItemWidth(220);
        bool enter = ImGui::InputText("##code", s_join, sizeof(s_join), ImGuiInputTextFlags_EnterReturnsTrue);
        ImGui::SameLine();
        if (ImGui::Button("Join") || enter) netplay_use_code(s_join);
        ImGui::SameLine();
        if (ImGui::Button("Host")) {
            netplay_set_port((unsigned short)s_port);
            netplay_host((unsigned short)s_port);
        }
    }
    if (connected && nl.is_host) {
        /* rollback.89: netplay runs from boot, so both games restart */
        if (ImGui::Button("Start netplay")) netplay_start_netboot();
        ImGui::SameLine();
        ImGui::TextDisabled("Both games restart and play together from the start.");
    } else if (connected) {
        ImGui::TextDisabled("Connected. Waiting for the host to press Start netplay (both games restart).");
    }
    if (online && ImGui::Button("Disconnect")) netplay_disconnect();
    if (nl.hint[0]) ImGui::TextWrapped("%s", nl.hint);

    /* delay */
    ImGui::SeparatorText("Input delay");
    {
        int automatic = netplay_delay_auto();
        int manual = netplay_delay_manual();
        bool in_match = nl.state == NPL_INMATCH;
        if (in_match) ImGui::BeginDisabled();
        if (ImGui::RadioButton("Auto (from the ping)", automatic != 0)) netplay_set_delay(1, manual);
        ImGui::SameLine();
        if (ImGui::RadioButton("Manual", automatic == 0)) netplay_set_delay(0, manual);
        ImGui::SameLine();
        ImGui::SetNextItemWidth(120);
        if (ImGui::SliderInt("frames", &manual, 0, 8)) netplay_set_delay(automatic, manual);
        if (in_match) ImGui::EndDisabled();
    }

    ImGui::Separator();
    if (nl.state == NPL_INMATCH)
        ImGui::Text("%s Battle online, %.1f frames ahead of the other side",
                    nl.match_tag ? "Tag" : "Single", nl.frames_ahead);

    ImGui::Separator();
    if (ImGui::CollapsingHeader("Developer Settings")) {
        static int role = NP_ROLE_HOST;
        bool armed = netplay_armed() != 0;
        bool running = st.state == NP_STATE_ACTIVE;

        if (running || online) ImGui::BeginDisabled();
        ImGui::RadioButton("Host path", &role, NP_ROLE_HOST);
        ImGui::SameLine();
        ImGui::RadioButton("Joiner path", &role, NP_ROLE_JOINER);
        bool mirror = netplay_mirror() != 0;
        if (ImGui::Checkbox("Player 2 mirrors Player 1 (one controller)", &mirror))
            netplay_set_mirror(mirror ? 1 : 0);
        if (ImGui::Checkbox("Arm local session", &armed))
            netplay_set_armed(armed ? 1 : 0, role);
        if (running || online) ImGui::EndDisabled();

        bool diag = netplay_diag() != 0;
        if (ImGui::Checkbox("Diagnostic logs", &diag))
            netplay_set_diag(diag ? 1 : 0);
        ImGui::Text("State: %s", kState[st.state < 3 ? st.state : 0]);
        if (running) {
            ImGui::Text("%s Battle, %s path, frame %u",
                        st.tag ? "Tag" : "Single",
                        st.role == NP_ROLE_JOINER ? "joiner" : "host", st.frame);
            ImGui::Text("Digest %016llX", (unsigned long long)st.digest);
        }
        ImGui::Text("Sessions completed: %u", st.sessions);
        if (st.last_log[0]) ImGui::TextDisabled("Last log: %s", st.last_log);

        /* Determinism check: record a session, then replay it (ideally in a
         * fresh launch) and see whether every frame's digest matches. */
        ImGui::Separator();
        bool record = netplay_record() != 0;
        if (ImGui::Checkbox("Record each session to a replay file", &record))
            netplay_set_record(record ? 1 : 0);

        static char s_files[32][128];
        static int s_nfiles = -1, s_pick = 0;
        if (s_nfiles < 0 || ImGui::Button("Refresh")) {
            s_nfiles = netplay_list_replays(s_files, 32);
            if (s_pick >= s_nfiles) s_pick = 0;
        }
        if (s_nfiles > 0) {
            ImGui::SameLine();
            ImGui::SetNextItemWidth(330);
            if (ImGui::BeginCombo("##replay", s_files[s_pick])) {
                for (int i = 0; i < s_nfiles; i++)
                    if (ImGui::Selectable(s_files[i], i == s_pick)) s_pick = i;
                ImGui::EndCombo();
            }
            if (running) ImGui::BeginDisabled();
            if (ImGui::Button("Replay selected")) netplay_request_replay(s_files[s_pick]);
            if (running) ImGui::EndDisabled();
        } else {
            ImGui::SameLine();
            ImGui::TextDisabled("No replay files yet");
        }
        if (running && st.replaying) {
            if (st.diverged_at == 0xFFFFFFFFu)
                ImGui::Text("Replay frame %u / %u - matching", st.frame, st.replay_frames);
            else
                ImGui::TextColored(ImVec4(1.0f, 0.45f, 0.35f, 1.0f),
                                   "Replay frame %u / %u - diverged at frame %u",
                                   st.frame, st.replay_frames, st.diverged_at);
        }
        if (st.message[0]) ImGui::TextWrapped("%s", st.message);
    }
}

void DrawDebugSection()
{
    switch (ResetSaveRow()) {
    case 1:
        doa3_auto_capture_set(0);
        combat_debug_set_flags(0);
        ClothColliderSetPick(-1);
        d3d8_debug_views_reset();
        SetStatus("Debug settings reset to defaults");
        break;
    case 2:
        SetStatus(debug_settings_save() ? "Saved doa3_settings.ini"
                                        : "Could not write doa3_settings.ini");
        break;
    }
    ImGui::Separator();
    DrawCombatDebugMenu();   /* hitboxes, hurtboxes, stage hazards */
    if (ImGui::CollapsingHeader("Frame advance")) {
        bool paused = g_doa3_frame_pause != 0;
        if (ImGui::Button(paused ? "Resume (F7)" : "Pause (F7)")) FramePauseToggle();
        ImGui::SameLine();
        ImGui::BeginDisabled(!paused);
        if (ImGui::Button("Step one frame (F8)")) FrameStep();
        ImGui::EndDisabled();
        ImGui::SameLine();
        ImGui::TextDisabled("frame %u", g_doa3_frames_presented);
        bool trace = g_doa3_frame_step_trace != 0;
        if (ImGui::Checkbox("Trace each stepped frame", &trace))
            InterlockedExchange(&g_doa3_frame_step_trace, trace ? 1 : 0);
        HelpMarker("Pause holds the game at the end of a frame, with the sound off; Step lets exactly one "
                   "more frame run (hold F8 to keep stepping). With the trace option, each stepped frame "
                   "writes mtrace_manual_*.txt and aa_*.bmp to the Diagnostics folder. F7 and F8 work with "
                   "this menu closed while the Debug tab is enabled. Not available during online play or "
                   "while a movie is playing.");
        ImGui::Spacing();
        static int s_trace_n = 10;
        ImGui::SetNextItemWidth(ImGui::GetFontSize() * 10.0f);
        ImGui::SliderInt("##trace_n", &s_trace_n, 2, 30, "%d frames");
        ImGui::SameLine();
        if (ImGui::Button("Trace the next frames")) {
            InterlockedExchange(&g_doa3_trace_frames, s_trace_n);
            SetStatus("The next frames will be traced to the Diagnostics folder");
        }
        HelpMarker("Writes a trace and a screenshot for each of the next frames, starting with the next "
                   "one. Each frame takes about 20 MB at 4x internal resolution.");
        if (g_doa3_trace_frames > 0) ImGui::TextDisabled("%ld frame(s) left to trace", g_doa3_trace_frames);
        ImGui::Spacing();
        int slow = (int)g_doa3_frame_slow_ms;
        ImGui::SetNextItemWidth(ImGui::GetFontSize() * 10.0f);
        if (ImGui::SliderInt("Simulate a slow PC", &slow, 0, 120, slow ? "+%d ms per frame" : "off"))
            InterlockedExchange(&g_doa3_frame_slow_ms, slow);
        HelpMarker("Makes every frame take this much longer, with the game's clocks running normally, to "
                   "reproduce what slower computers see (Omega's KO slowed to about 90 ms per frame on a "
                   "player's laptop). 80 ms is about 11 frames per second. Not saved; off at every launch.");
        int rslow = (int)g_doa3_rthread_slow_ms;
        ImGui::SetNextItemWidth(ImGui::GetFontSize() * 10.0f);
        if (ImGui::SliderInt("Simulate a slow GPU thread", &rslow, 0, 30, rslow ? "+%d ms per batch" : "off"))
            InterlockedExchange(&g_doa3_rthread_slow_ms, rslow);
        HelpMarker("Delays the thread that turns the game's graphics commands into PC graphics by this much "
                   "per batch of commands (several per frame), so it falls behind the game as it can on slower "
                   "computers. Not saved; off at "
                   "every launch.");
    }
    if (ImGui::CollapsingHeader("Vision modes")) {
        int view = d3d8_debug_view_get();
        if (ImGui::Combo("Render view", &view, "Normal\0Wireframe\0Vertex colors\0UV checker\0Distance\0"))
            d3d8_debug_view_set(view);
        const char *view_help[] = {
            "Original game rendering.",
            "Shows triangle edges to inspect meshes and intersecting surfaces.",
            "Shows vertex lighting/colors without textures or fog.",
            "Shows the first UV set: red = U, green = V, blue = checker squares.",
            "Shows distance along the view direction: black is near, white is far."
        };
        HelpMarker(view_help[d3d8_debug_view_get()]);
        if (view == D3D8_DEBUG_DISTANCE) {
            float range = d3d8_debug_distance_get();
            if (ImGui::SliderFloat("Distance range", &range, 10, 100000, "%.0f", ImGuiSliderFlags_Logarithmic))
                d3d8_debug_distance_set(range);
        }
        bool backfaces = d3d8_debug_backfaces_get() != 0;
        if (ImGui::Checkbox("Show backfaces", &backfaces)) d3d8_debug_backfaces_set(backfaces);
        if (ImGui::Button("Restore normal rendering")) d3d8_debug_views_reset();
        HelpMarker("Views apply to depth-tested geometry. Transparency and cutouts may appear solid. "
                   "Backfaces can only reveal geometry submitted by the game. These options are temporary.");
        if (d3d8_debug_view_error()[0]) ImGui::TextWrapped("%s", d3d8_debug_view_error());
    }
    if (ImGui::CollapsingHeader("Diagnostics")) {
        bool cap = doa3_auto_capture_enabled() != 0;
        char env_value[8];
        bool env_forced = GetEnvironmentVariableA("DOA3_AUTO_CAPTURE", env_value, sizeof env_value) > 0;
        if (env_forced) ImGui::BeginDisabled();
        if (ImGui::Checkbox("Automatic diagnostic captures", &cap))
            doa3_auto_capture_set(cap ? 1 : 0);
        if (env_forced) ImGui::EndDisabled();
        HelpMarker("Writes developer traces (mtrace_*.txt) and their screenshots (aa_*.bmp) to the "
                   "Diagnostics folder next to the game while you play, for bug reports. Leave off for "
                   "normal play. Choose Save to keep this setting for next time.");
        if (env_forced)
            ImGui::TextDisabled("Set by the DOA3_AUTO_CAPTURE environment variable for this launch.");
        ImGui::TextDisabled("Create a trace file: Game > Logging.");
        if (ImGui::Button("Save the next frame's textures")) {
            InterlockedExchange(&g_doa3_texdump_request, 1);
            SetStatus("The next frame's textures will be saved to the Textures folder");
        }
        HelpMarker("Saves every texture drawn in the next frame as a .dds file in a Textures folder next "
                   "to the game, named by its memory address and size. Files are kept between launches.");
        if (ImGui::Button("Save a game memory snapshot")) {
            unsigned fr = doa3_save_ram_snapshot();
            char msg[96];
            if (fr) _snprintf_s(msg, sizeof msg, _TRUNCATE, "Saved Snapshots\\ram_%06u.bin", fr);
            else strcpy_s(msg, "Could not write the snapshot");
            SetStatus(msg);
        }
        HelpMarker("Writes the game's 64 MB of memory to a Snapshots folder next to the game (kept between "
                   "launches). Take two a second apart while a logic bug is showing and two once it is gone, "
                   "for comparison.");
    }
}

/* 0.2.17: Photo Mode tab (from Debug): free camera, hiding the fighters and
 * the HUD, and screenshots. */
void DrawPhotoModeSection()
{
    switch (ResetSaveRow()) {
    case 1:
        free_camera_set_enabled(0);
        free_camera_set_speed(10);
        free_camera_reset_fov();
        debug_hide_ui_set(0);
        debug_hide_player_set(0, 0);
        debug_hide_player_set(1, 0);
        debug_screenshot_key_set(VK_F12);
        g_screenshot_listening = false;
        SetStatus("Photo Mode settings reset to defaults");
        break;
    case 2:
        SetStatus(debug_settings_save() && debug_screenshot_key_save() ? "Saved doa3_settings.ini"
                                                                       : "Could not write doa3_settings.ini");
        break;
    }
    ImGui::SeparatorText("Free camera");
    {
        bool camera = free_camera_enabled() != 0;
        if (ImGui::Checkbox("Free camera", &camera)) {
            if (!free_camera_set_enabled(camera ? 1 : 0))
                SetStatus("Enter an offline 3D scene before enabling the camera.");
        }
        float speed = free_camera_speed();
        if (ImGui::SliderFloat("Camera speed", &speed, 1.0f, 20.0f, "%.1f", ImGuiSliderFlags_AlwaysClamp))
            free_camera_set_speed(speed);
        if (ImGui::Button("Reset to game camera")) free_camera_reset();
        HelpMarker("Close this menu to fly. Keyboard: WASD move, mouse looks, E/Q up/down, Shift fast, "
                   "Ctrl slow, Z/C roll (both: level). Controller: left stick moves, right stick looks, RT/LT up/down, "
                   "D-pad up fast, D-pad down slow, LB/RB roll (both: level). Esc releases the mouse. Untick Free camera to restore the game view. Fighter "
                   "controls are blocked while flying; the fight keeps running. Camera mode is temporary "
                   "and unavailable during online play.");
    }
    ImGui::SeparatorText("Hide characters and HUD");
    {
        ImGui::BeginDisabled(netplay_active() != 0);
        for (int side = 0; side < 2; ++side) {
            bool hide = debug_hide_player_get(side) != 0;
            if (ImGui::Checkbox(side ? "Hide Player 2" : "Hide Player 1", &hide))
                debug_hide_player_set(side, hide);
        }
        ImGui::EndDisabled();
        HelpMarker("Character visibility is session only. Gameplay and collision boxes stay active.");
        bool hidden = debug_hide_ui_get() != 0;
        if (ImGui::Checkbox("Hide UI", &hidden)) debug_hide_ui_set(hidden);
        HelpMarker("Hides game screen overlays, including HUD and menus. Some fades may also disappear. "
                   "Escape always opens these settings so you can restore the UI.");
        ImGui::SeparatorText("Screenshots");
        PadBinding key = { PADSRC_KEY, debug_screenshot_key_get() };
        char name[80];
        pad_binding_label(key, name, sizeof(name));
        ImGui::Text("Screenshot key: %s (change it in Controls)", name);
        if (ImGui::Button("Take screenshot")) d3d8_screenshot_request();
        ImGui::TextWrapped("%s", d3d8_screenshot_status());
        HelpMarker("Captures the game at its render resolution without this settings menu.");
    }
}

static int HumanSide()
{
    int port = training_human_port();
    if (port < 0) return -1;
    return training_human_side();
}

void DrawTrainingSection()
{
    static int slot=0;
    static bool loop=false;
    TrainingStatus status;
    training_status(&status);
    if (!training_available()) {
        ImGui::TextDisabled("Available only in offline Sparring.");
        return;
    }
    DrawMoveInfoToggle();   /* 0.2.18: frame data (was Debug > Fight information) */
    ImGui::SeparatorText("Dummy input recording");
    ImGui::TextUnformatted("Record inputs as the dummy to have it play them back.");
    HelpMarker("Record temporarily gives you control of the dummy; press Escape to finish recording "
               "or stop playback. Each slot holds up to 10 seconds. Directions replay relative to the "
               "dummy's facing, so forward stays forward when the fighters switch sides; positions are "
               "not reset. Recordings last for the current Sparring session; recording "
               "again replaces the selected slot. Guard, counter-action and counter-hit settings are in "
               "the game's own Sparring pause menu.");
    ImGui::SetNextItemWidth(ImGui::GetFontSize() * 4.0f);
    ImGui::Combo("Slot", &slot, "1\0" "2\0" "3\0");
    ImGui::SameLine();
    ImGui::TextDisabled("%.1f / %.0f s", status.length[slot]/60.0f, TRAINING_MAX_FRAMES/60.0f);
    ImGui::SameLine();
    ImGui::Checkbox("Loop", &loop);
    bool ready=training_can_record()!=0;
    ImGui::BeginDisabled(!ready);
    if (ImGui::Button("Record dummy") && training_start(TRAINING_RECORD,slot,0)) {
        g_visible=false;
        pad_mapping_set_menu_open(0);
    }
    ImGui::SameLine();
    ImGui::BeginDisabled(!status.length[slot]);
    if (ImGui::Button("Play") && training_start(TRAINING_PLAY,slot,loop)) {
        g_visible=false;
        pad_mapping_set_menu_open(0);
    }
    ImGui::EndDisabled();
    ImGui::EndDisabled();
    ImGui::SameLine();
    if (ImGui::Button("Clear slot")) training_clear(slot);
    if (!ready) {
        ImGui::TextDisabled("Not available right now");
        HelpMarker("Enter a solo Sparring fight, close the game's pause menu, and turn off Exercise "
                   "and free camera to record or play.");
    }

    /* Second controller drives the dummy (0.1.12). */
    ImGui::Spacing();
    ImGui::SeparatorText("Second controller");
    {
        int enabled = 0, port = 1;
        training_control_get(&enabled, &port);
        int human = training_human_port();
        bool tag = training_control_partner() != 0;
        const char *who = tag ? "Partner" : "Dummy";
        const char *cpu = tag ? "your controller" : "CPU";
        bool on = enabled != 0;
        if (ImGui::Checkbox(tag ? "Controller controls your tag partner###ctrl2" : "Controller controls the dummy###ctrl2", &on))
            training_control_set(on ? 1 : 0, port);
        HelpMarker(tag ?
            "Tag Sparring: the chosen controller plays your tag partner while it is on point, as when "
            "two players share a team in Tag Battle; you play the other member. Ports follow Controls > "
            "Player N. The partner goes back to your controller whenever that controller is unplugged." :
            "Ports follow Controls > Player N. The dummy goes back to the CPU whenever that controller is "
            "unplugged, and while a recording plays or records.");
        char preview[48];
        _snprintf_s(preview, sizeof preview, _TRUNCATE, "Player %d port%s", port + 1,
                    port == human ? " (yours)" : training_port_connected(port) ? "" : " (not connected)");
        ImGui::SetNextItemWidth(ImGui::GetFontSize() * 15.0f);
        if (ImGui::BeginCombo("Second controller", preview)) {
            for (int p = 0; p < 4; ++p) {
                char item[48];
                _snprintf_s(item, sizeof item, _TRUNCATE, "Player %d port%s", p + 1,
                            p == human ? " (yours)" : training_port_connected(p) ? "" : " (not connected)");
                ImGui::BeginDisabled(p == human);
                if (ImGui::Selectable(item, p == port)) training_control_set(enabled, p);
                ImGui::EndDisabled();
            }
            ImGui::EndCombo();
        }
        if (!enabled) ImGui::TextDisabled("%s: %s", who, cpu);
        else if (training_control_active()) ImGui::TextDisabled("%s: Player %d controller", who, port + 1);
        else if (port == human) ImGui::TextDisabled("%s: %s (that is your own port)", who, cpu);
        else if (!training_port_connected(port)) ImGui::TextDisabled("%s: %s (no controller on that port)", who, cpu);
        else if (tag) ImGui::TextDisabled("Partner: your controller until the fight is running");
        else ImGui::TextDisabled("Dummy: CPU until the fight is running and this menu is closed");
    }

    /* Stagger Escape (0.1.12). */
    ImGui::Spacing();
    if (g_doa3_state_status) {   /* rollback.31: save state test */
        ImGui::SeparatorText("Save state (test)");
        const char *st = g_doa3_state_status == 1 ? "starting" : g_doa3_state_status == 2 ? "running" : "stopped";
        ImGui::Text("Save state test: %s", st);
        ImGui::BeginDisabled(g_doa3_state_status != 2);
        if (ImGui::Button("Save state")) g_doa3_state_request = 1;
        ImGui::SameLine();
        if (ImGui::Button("Load state")) g_doa3_state_request = 2;
        ImGui::EndDisabled();
        ImGui::TextDisabled("Keyboard: F5 saves, F9 loads (also with this menu closed).");
        ImGui::Spacing();
    }
    ImGui::SeparatorText("Stagger Escape");
    ImGui::TextUnformatted("Hold how quickly each fighter recovers from a critical stun.");
    HelpMarker("The critical-stun mash value: each input in a critical stun or guard break adds 3% (up to "
               "100%) and every idle frame takes 1% (down to 0%); it sets how fast the stun animation "
               "plays (0% = normal speed, 100% = double). Hold sets the value at the start of every frame, "
               "and the game applies that frame's input on top.");
    {
        int human = HumanSide();
        for (int side = 0; side < 2; ++side) {
            int hold = 0; float value = 1.0f;
            training_stagger_hold_get(side, &hold, &value);
            ImGui::PushID(side);
            /* Shown as a percentage: 1.00 (none) = 0 %, 2.00 (max) = 100 %. */
            ImGui::AlignTextToFramePadding();
            ImGui::Text("Fighter %d%s: %3.0f%%", side + 1,
                        side == human ? " (you)  " : human >= 0 ? " (dummy)" : "",
                        (training_stagger_get(side) - 1.0f) * 100.0f);
            ImGui::SameLine();
            bool h = hold != 0;
            if (ImGui::Checkbox("Hold", &h)) training_stagger_hold(side, h ? 1 : 0, value);
            ImGui::SameLine();
            ImGui::SetNextItemWidth(ImGui::GetFontSize() * 12.0f);
            float pct = (value - 1.0f) * 100.0f;
            if (ImGui::SliderFloat("##value", &pct, 0.0f, 100.0f, "%.0f%%"))
                training_stagger_hold(side, hold, 1.0f + pct / 100.0f);
            ImGui::PopID();
        }
    }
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

void DrawMenu()
{
    const ImGuiViewport *vp = ImGui::GetMainViewport();
    ImGui::SetNextWindowPos(ImVec2(vp->WorkPos.x + vp->WorkSize.x * 0.5f,
                                   vp->WorkPos.y + vp->WorkSize.y * 0.5f),
                            ImGuiCond_Appearing, ImVec2(0.5f, 0.5f));
    {   float s = g_menu_scale_built ? g_menu_scale_built / 100.0f : 1.0f;
        ImGui::SetNextWindowSize(ImVec2(560 * s, 460 * s), g_menu_resize ? ImGuiCond_Always : ImGuiCond_Appearing);
        g_menu_resize = false; }

    bool open = true;
    bool debug_visible = false;
    if (ImGui::Begin(DOA3_GAME_TITLE, &open, ImGuiWindowFlags_NoCollapse)) {
        if (ImGui::BeginTabBar("##tabs")) {
            /* 0.2.16: General first; the Online tab is hidden until online
             * play works on this version of the game. */
            /* 1.0.2: tab index order (L1 / R1 move through the enabled ones). */
            auto tab = [&](int index, const char *name) {
                ImGuiTabItemFlags f = g_tab_request == index ? ImGuiTabItemFlags_SetSelected : 0;
                if (!ImGui::BeginTabItem(name, nullptr, f)) return false;
                g_tab_current = index;
                return true;
            };
            if (tab(0, "General")) {
                DrawGeneralSection();
                ImGui::EndTabItem();
            }
            if (tab(1, "Controls")) {
                DrawControlsSection();
                ImGui::EndTabItem();
            }
            if (tab(2, "Video")) {
                DrawVideoSection();
                ImGui::EndTabItem();
            }
            if (tab(3, "Audio")) {
                DrawAudioSection();
                ImGui::EndTabItem();
            }
            if (tab(4, "Photo Mode")) {
                debug_visible = true;    /* the screenshot key listener lives here now */
                DrawPhotoModeSection();
                ImGui::EndTabItem();
            }
            ImGui::BeginDisabled(!training_available());
            if (tab(5, "Sparring")) {
                DrawTrainingSection();
                ImGui::EndTabItem();
            }
            ImGui::EndDisabled();
            /* 0.2.17: Debug is hidden unless DOA3_DEBUG=1 is set, or toggled
             * for this session with Ctrl+Shift+D while this menu is open. */
            if (g_debug_tab && tab(6, "Debug")) {
                DrawDebugSection();
                ImGui::EndTabItem();
            }
            g_tab_request = -1;

            ImGui::EndTabBar();
        }
    }
    ImGui::End();
    if (!debug_visible || !open) g_screenshot_listening = false;

    if (!open) MenuBack();
    /* B on a pad leaves the window too (not while a binding is listened for,
     * an item is being edited, or a popup is open). */
    else if (ImGui::IsKeyPressed(ImGuiKey_GamepadFaceRight, false) && g_listening < 0 &&
             !g_screenshot_listening && !ImGui::IsAnyItemActive() &&
             !ImGui::IsPopupOpen(nullptr, ImGuiPopupFlags_AnyPopupId | ImGuiPopupFlags_AnyPopupLevel))
        MenuBack();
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
    case SCR_DISPLAY: {
        char v[16];
        ok = video_settings_save();
        _snprintf_s(v, sizeof v, _TRUNCATE, "%d", g_menu_scale);
        ok = WritePrivateProfileStringA("General", "MenuScale", v, doa3_settings_ini_path()) && ok;
        break;
    }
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

/* Leave the current screen: a list screen saves and returns to the main
 * list; the main list closes the menu. */
void MenuBack()
{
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
    if (g_screen_dirty) SaveScreen(g_screen);
    g_screen_dirty = false;
    g_screen = SCR_MAIN;
    g_pm_main.Reset();
    g_listening = -1;
    g_armed = false;
    g_screenshot_listening = false;
}

void OpenScreen(MenuScreen scr, pm::State &st)
{
    g_screen = scr;
    g_screen_dirty = false;
    st.Reset();
}

void OpenClassic(int tab)
{
    g_screen = SCR_CLASSIC;
    g_screen_dirty = false;
    g_tab_request = tab;
    g_menu_resize = true;    /* centred again at its size */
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
    if (pm::Action("Sound", "Overall volume, the game's music, effects and voice levels, and streamer mode."))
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
    for (int i = 0; i < VIDEO_ASPECT_COUNT; ++i) kAspect[i] = video_aspect_name(i);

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
    int ar = video_get_aspect();
    if (pm::Choice("Aspect ratio", ar, kAspect, VIDEO_ASPECT_COUNT,
                   "The shape of the picture. 4:3 is the original; the wide shapes show more of each scene.")) {
        video_set_aspect(ar);
        MenuPauseRefresh();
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
                   "How sharp stage reflections such as Ice Cave's floor are. 1x is the Xbox's own size; "
                   "higher is sharper and needs a faster graphics card. Reflections drawn at the screen's "
                   "size, such as Azuchi's, follow Internal resolution instead.")) {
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
    int ms = g_menu_scale;
    /* 1.0.4.26: only the Debug tab still uses the classic window */
    if (g_debug_tab && pm::Step("Classic menu size", ms, 100, 250, 25, "%d%%",
                 "The size of the classic window (the Debug tab) and its text.")) {
        g_menu_scale = ms;
        g_screen_dirty = true;
    }
    if (pm::Action("Reset to defaults", "Borderless fullscreen on the window's monitor, 16:9, 3x, 1x reflections, limited movie range.")) {
        video_set_monitor(0);   /* rollback.369 */
        video_set_window_mode(VIDEO_BORDERLESS);
        video_set_aspect(VIDEO_ASPECT_16_9);
        video_set_scale(3);
        video_set_movie_full_range(0);
        video_set_reflection_scale(1);
        MenuPauseRefresh();
        g_menu_scale = 100;
        ResetPerformanceOverlay();
        g_screen_dirty = true;
        SetStatus("Display settings reset to defaults");
    }
    if (pm::Action("Back", "Keeps your changes and goes back.") || pm::BackPressed()) MenuBack();
    pm::End(g_status, kMenuVersion);
}

void DrawSoundScreen()
{
    static const char *const kChannel[3] = { "Music", "Sound effects", "Voice" };
    pm::Begin(g_pm_sound, kMenuTitle, "Sound");
    int volume = audio_get_volume();
    if (pm::Slider("Master volume", volume, 0, 100, 1, "%d%%",
                 "Overall level of the PC version, after the game's own mix (music, voices, effects and "
                 "movies). 100% leaves the game unchanged; the default is 50%.")) {
        audio_set_volume(volume);
        g_screen_dirty = true;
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
    if (pm::Action("Reset to defaults", "Master volume 50%, streamer mode off. The game's own levels are not changed.")) {
        audio_set_volume(50);
        audio_streamer_mode_set(0);
        g_screen_dirty = true;
        SetStatus("Sound settings reset to defaults");
    }
    if (pm::Action("Back", "Keeps your changes and goes back.") || pm::BackPressed()) MenuBack();
    pm::End(g_status, kMenuVersion);
}

/* 1.0.4: DOA2 Ultimate costume import (Game screen). The file dialog and
 * the copy run on a worker thread, so the game keeps running; the row shows
 * the progress. */
namespace d2imp {
enum { IDLE, PICKING, COPYING, DONE, FAILED, REMOVED };
volatile LONG g_state = IDLE;
int g_remove_confirm;   /* the "Remove imported costumes" row's question (pm::Confirm), as Quit's */
XisoProgress g_prog;
char g_err[512];
int g_imported = -1;   /* Imported(), cached; -1 = not checked yet */
int g_costumes;        /* doa2u_imported(), cached by Imported() (rollback.480) */

/* rollback.480: the costumes' two archives and the stages' (datahdd.afs,
 * DOA2U's Yozakura and Koku An): imported means all three are there. */
int Imported() { g_costumes = doa2u_imported(); return g_costumes && doa2u_stage_imported(); }

DWORD WINAPI Worker(LPVOID)
{
    WCHAR file[MAX_PATH] = { 0 };
    OPENFILENAMEW ofn;
    static const XisoWanted kAll[4] = {
        { DOA2U_DISC_DIR "\\" DOA2U_HDD2_NAME, DOA2U_HDD2_SIZE, DOA2U_HDD2_FNV },
        { DOA2U_DISC_DIR "\\" DOA2U_DVD_NAME,  DOA2U_DVD_SIZE,  DOA2U_DVD_FNV },
        { DOA2U_DISC_DIR "\\" DOA2U_HDD_NAME,  DOA2U_HDD_SIZE,  DOA2U_HDD_FNV },   /* rollback.480 */
        { DOA2U_XBE_NAME, DOA2U_XBE_SIZE, DOA2U_XBE_FNV },   /* rollback.480: DOA2U's tables, read at run time */
    };
    /* rollback.480: only what is missing, so costumes imported before the
     * stage was added take just datahdd.afs (267 MB) and DOA2.xbe */
    XisoWanted want[4];
    int nwant = 0;
    if (!doa2u_imported()) { want[nwant++] = kAll[0]; want[nwant++] = kAll[1]; }
    if (!doa2u_stage_archive_imported()) want[nwant++] = kAll[2];
    if (!doa2u_xbe_imported()) want[nwant++] = kAll[3];
    HRESULT co = CoInitializeEx(NULL, COINIT_APARTMENTTHREADED | COINIT_DISABLE_OLE1DDE);
    memset(&ofn, 0, sizeof ofn);
    ofn.lStructSize = sizeof ofn;
    ofn.lpstrFilter = L"Xbox disc image (*.xiso, *.iso)\0*.xiso;*.iso\0All files (*.*)\0*.*\0";
    ofn.lpstrFile = file;
    ofn.nMaxFile = MAX_PATH;
    ofn.lpstrTitle = L"Select your DEAD OR ALIVE 2 ULTIMATE disc image";
    ofn.Flags = OFN_FILEMUSTEXIST | OFN_PATHMUSTEXIST | OFN_HIDEREADONLY | OFN_NOCHANGEDIR;
    if (!GetOpenFileNameW(&ofn)) {
        InterlockedExchange(&g_state, IDLE);
    } else {
        int ok;
        memset(&g_prog, 0, sizeof g_prog);
        InterlockedExchange(&g_state, COPYING);
        CreateDirectoryW(xbox_path_doa2u_dir(), NULL);   /* rollback.436: HDD\\D_2U */
        ok = !nwant || xiso_import(file, want, nwant, xbox_path_doa2u_dir(), "DEAD OR ALIVE 2 ULTIMATE",
                                   &g_prog, g_err, sizeof g_err);
        fprintf(stderr, "[DOA2U] import of %d file(s) from the disc image: %s%s\n", nwant,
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

void Draw()
{
    char value[64];
    LONG st = g_state;
    const bool online = netboot_active() || netplay_active();
    if (g_imported < 0) g_imported = Imported();
    pm::Heading("DEAD OR ALIVE 2 ULTIMATE");
    if (st == COPYING) {
        LONG64 t = g_prog.bytes_total, d = g_prog.bytes_done;
        _snprintf_s(value, sizeof value, _TRUNCATE, "Importing (%d%%)", t > 0 ? (int)(d * 100 / t) : 0);
    } else if (st == PICKING) {
        _snprintf_s(value, sizeof value, _TRUNCATE, "Choosing the disc image...");
    } else if (st == DONE) {
        _snprintf_s(value, sizeof value, _TRUNCATE, "Imported (Requires Restart)");
    } else {
        _snprintf_s(value, sizeof value, _TRUNCATE, "%s", g_imported ? "Imported" : "Not imported");
    }
    if (st == REMOVED) _snprintf_s(value, sizeof value, _TRUNCATE, "Removed (Requires Restart)");
    if (g_imported && st != PICKING && st != COPYING) {
        /* 1.0.4: once imported, the row removes them, asking first as Quit
         * does (red, the question, "< NO >" / "< YES >") */
        static const char kRemoveHelp[] =
            "Deletes the imported DEAD OR ALIVE 2 ULTIMATE costumes and stages from storage (about 1 GB). "
            "They stay in the game until it restarts.";
        if (online) {
            g_remove_confirm = 0;
            pm::Action("Remove imported costumes and stage", kRemoveHelp, false, value);
        } else if (pm::Confirm("Remove imported costumes and stage",
                               "Are you sure you want to remove the imported costumes and stage?", g_remove_confirm,
                               g_remove_confirm ? "Left / Right picks Yes or No." : kRemoveHelp)) {
            g_remove_confirm = 0;
            g_err[0] = 0;
            if (doa2u_remove(g_err, sizeof g_err) && doa2u_stage_remove(g_err, sizeof g_err)) {   /* rollback.480 */
                fprintf(stderr, "[DOA2U] imported costumes and stage removed\n");
                g_imported = 0;
                InterlockedExchange(&g_state, REMOVED);
            } else {
                fprintf(stderr, "[DOA2U] removing the imported costumes and stage failed: %s\n", g_err);
                g_imported = Imported();
                InterlockedExchange(&g_state, FAILED);
            }
            fflush(stderr);
        }
    } else {
        g_remove_confirm = 0;
        /* rollback.480: and the stage archive; with the costumes already
         * there, only the stage (267 MB) is copied */
        const bool costumes = g_costumes != 0;
        if (pm::Action(costumes ? "Import stage" : "Import costumes and stage",
                       costumes ?
                       "Imports THE YOZAKURA and KOKU AN stages from a valid DEAD OR ALIVE 2 ULTIMATE disc image. "
                       "The dip switches \"Add DOA2U's Yozakura to the stage list\" and \"Add DOA2U's Koku An "
                       "to the stage list\" add them to the stage list. Requires 300 MB of free space in storage." :
                       "Imports the playable costumes and THE YOZAKURA and KOKU AN stages from a valid DEAD OR "
                       "ALIVE 2 ULTIMATE disc image. The costumes are listed after your unlocked DEAD OR ALIVE 3 "
                       "costumes; the dip switches \"Add DOA2U's Yozakura to the stage list\" and \"Add DOA2U's "
                       "Koku An to the stage list\" add the stages. "
                       "Requires 1.1 GB of free space in storage.",
                       !online && st != PICKING && st != COPYING, value))
            Start();
    }
    if (st == COPYING && pm::Action("Cancel the import", "Stops copying; nothing is kept."))
        InterlockedExchange(&g_prog.cancel, 1);
    if (st == FAILED && g_err[0]) pm::Note(g_err, IM_COL32(255, 140, 115, 255));
}
}   /* namespace d2imp */

/* rollback.474 (Matt): GAME > DEAD OR ALIVE 3++ > Import costumes: the
 * release's costumes.afs, from its disc image or the loose file, into
 * HDD\\D_3PP (doa3pp_costumes.c), as the DOA2U import (worker thread). */
namespace pp3cos {
enum { IDLE, PICKING, COPYING, DONE, FAILED, REMOVED };
volatile LONG g_state = IDLE;
int g_remove_confirm;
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
    ofn.lpstrFilter = L"DEAD OR ALIVE 3++ disc image or costumes.afs (*.xiso, *.iso, *.afs)\0*.xiso;*.iso;*.afs\0All files (*.*)\0*.*\0";
    ofn.lpstrFile = file;
    ofn.nMaxFile = MAX_PATH;
    ofn.lpstrTitle = L"Select your DEAD OR ALIVE 3++ disc image or its costumes.afs";
    ofn.Flags = OFN_FILEMUSTEXIST | OFN_PATHMUSTEXIST | OFN_HIDEREADONLY | OFN_NOCHANGEDIR;
    if (!GetOpenFileNameW(&ofn)) {
        InterlockedExchange(&g_state, IDLE);
    } else {
        int ok;
        memset(&g_prog, 0, sizeof g_prog);
        InterlockedExchange(&g_state, COPYING);
        ok = doa3pp_costumes_import(file, &g_prog, g_err, sizeof g_err);
        fprintf(stderr, "[DOA3++] costumes import: %s%s\n", ok ? "done" : "failed: ", ok ? "" : g_err);
        fflush(stderr);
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
    if (st == COPYING) {
        LONG64 t = g_prog.bytes_total, d = g_prog.bytes_done;
        _snprintf_s(value, sizeof value, _TRUNCATE, "Importing (%d%%)", t > 0 ? (int)(d * 100 / t) : 0);
    } else if (st == PICKING) {
        _snprintf_s(value, sizeof value, _TRUNCATE, "Choosing the file...");
    } else if (st == DONE) {
        _snprintf_s(value, sizeof value, _TRUNCATE, "Imported (Requires Restart)");
    } else if (st == REMOVED) {
        _snprintf_s(value, sizeof value, _TRUNCATE, "Removed (Requires Restart)");
    } else {
        _snprintf_s(value, sizeof value, _TRUNCATE, "%s", g_imported ? "Imported" : "Not imported");
    }
    if (g_imported && st != PICKING && st != COPYING) {
        static const char kRemoveHelp[] =
            "Deletes the imported DEAD OR ALIVE 3++ costumes from storage (about 150 MB). "
            "They stay in the costume lists until the game restarts.";
        if (online || busy) {
            g_remove_confirm = 0;
            pm::Action("Remove imported costumes", kRemoveHelp, false, value);
        } else if (pm::Confirm("Remove imported costumes", "Are you sure you want to remove imported costumes?", g_remove_confirm,
                               g_remove_confirm ? "Left / Right picks Yes or No." : kRemoveHelp)) {
            g_remove_confirm = 0;
            g_err[0] = 0;
            if (doa3pp_costumes_remove(g_err, sizeof g_err)) {
                fprintf(stderr, "[DOA3++] imported costumes removed\n");
                g_imported = 0;
                InterlockedExchange(&g_state, REMOVED);
            } else {
                fprintf(stderr, "[DOA3++] removing the imported costumes failed: %s\n", g_err);
                g_imported = doa3pp_costumes_imported();
                InterlockedExchange(&g_state, FAILED);
            }
            fflush(stderr);
        }
    } else {
        g_remove_confirm = 0;
        if (pm::Action("Import costumes",
                       "Imports the DEAD OR ALIVE 3++ costumes (costumes.afs) from its disc image, or from the file "
                       "itself. They are added to the costume lists of both game versions, after any DEAD OR ALIVE 2 "
                       "ULTIMATE costumes. Requires 150 MB of free space in storage.",
                       !online && !busy && st != PICKING && st != COPYING, value))
            Start();
    }
    if (st == COPYING && pm::Action("Cancel the import", "Stops copying; nothing is kept."))
        InterlockedExchange(&g_prog.cancel, 1);
    if (st == FAILED && g_err[0]) pm::Note(g_err, IM_COL32(255, 140, 115, 255));
}
}   /* namespace pp3cos */

/* rollback.437 (Matt): GAME > DEAD OR ALIVE 3++: installs the mod's own
 * files (Default.xbe, loadfile.afs) from a 3++ disc image into HDD\\D_3PP,
 * as the DOA2U import does (the file dialog and the copy on a worker
 * thread). doa3pp.c checks the image is a known 3++ release on a 3.1 disc. */
namespace pp3imp {
enum { IDLE, PICKING, COPYING, DONE, FAILED, REMOVED };
volatile LONG g_state = IDLE;
int g_remove_confirm;
XisoProgress g_prog;
char g_err[512];
const char *g_ver;     /* doa3pp_installed(), cached */
bool g_checked;

DWORD WINAPI Worker(LPVOID)
{
    WCHAR file[MAX_PATH] = { 0 };
    OPENFILENAMEW ofn;
    HRESULT co = CoInitializeEx(NULL, COINIT_APARTMENTTHREADED | COINIT_DISABLE_OLE1DDE);
    memset(&ofn, 0, sizeof ofn);
    ofn.lStructSize = sizeof ofn;
    ofn.lpstrFilter = L"Xbox disc image (*.xiso, *.iso)\0*.xiso;*.iso\0All files (*.*)\0*.*\0";
    ofn.lpstrFile = file;
    ofn.nMaxFile = MAX_PATH;
    ofn.lpstrTitle = L"Select your DEAD OR ALIVE 3++ disc image";
    ofn.Flags = OFN_FILEMUSTEXIST | OFN_PATHMUSTEXIST | OFN_HIDEREADONLY | OFN_NOCHANGEDIR;
    if (!GetOpenFileNameW(&ofn)) {
        InterlockedExchange(&g_state, IDLE);
    } else {
        int ok;
        memset(&g_prog, 0, sizeof g_prog);
        InterlockedExchange(&g_state, COPYING);
        ok = doa3pp_install(file, &g_prog, g_err, sizeof g_err);
        fprintf(stderr, "[DOA3++] install from the disc image: %s%s\n", ok ? "done" : "failed: ", ok ? "" : g_err);
        fflush(stderr);
        g_ver = doa3pp_installed();
        pp3cos::g_imported = doa3pp_costumes_imported();   /* rollback.474: the image's costumes came along */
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

void Draw()
{
    char value[64];
    LONG st = g_state;
    const bool online = netboot_active() || netplay_active();
    if (!g_checked) { g_ver = doa3pp_installed(); g_checked = true; }
    pm::Heading("DEAD OR ALIVE 3++");
    if (st == COPYING) {
        LONG64 t = g_prog.bytes_total, d = g_prog.bytes_done;
        _snprintf_s(value, sizeof value, _TRUNCATE, "Installing (%d%%)", t > 0 ? (int)(d * 100 / t) : 0);
    } else if (st == PICKING) {
        _snprintf_s(value, sizeof value, _TRUNCATE, "Choosing the disc image...");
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
            "DEAD OR ALIVE 3 (JAPAN) files and saves are not touched.";
        if (online || doa3_version_running() == DOA3_VERSION_PLUS) {   /* rollback.441: not while it runs */
            g_remove_confirm = 0;
            pm::Action("Remove DEAD OR ALIVE 3++", online ? kRemoveHelp :
                       "DEAD OR ALIVE 3++ is running. Start DEAD OR ALIVE 3 (JAPAN) to remove it.", false, value);
        } else if (pm::Confirm("Remove DEAD OR ALIVE 3++", "Are you sure you want to remove DEAD OR ALIVE 3++?", g_remove_confirm,
                               g_remove_confirm ? "Left / Right picks Yes or No." : kRemoveHelp)) {
            g_remove_confirm = 0;
            g_err[0] = 0;
            if (doa3pp_remove(g_err, sizeof g_err)) {
                fprintf(stderr, "[DOA3++] removed\n");
                g_ver = NULL;
                doa3_version_set_setting(DOA3_VERSION_JAPAN);   /* rollback.441 */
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
                       "Installs the DEAD OR ALIVE 3++ mod from its disc image, with its costumes when the image "
                       "has them. The image's other files must be the DEAD OR ALIVE 3 (JAPAN) disc's. Requires "
                       "600 MB of free space in storage.",
                       !online && st != PICKING && st != COPYING, value))
            Start();
    }
    if (st == COPYING && pm::Action("Cancel the install", "Stops copying; nothing is kept."))
        InterlockedExchange(&g_prog.cancel, 1);
    if (st == FAILED && g_err[0]) pm::Note(g_err, IM_COL32(255, 140, 115, 255));
    pp3cos::Draw(st == PICKING || st == COPYING);   /* rollback.474; rollback.475: for 3.1 too */
}
}   /* namespace pp3imp */

void DrawGameScreen()
{
    pm::Begin(g_pm_game, kMenuTitle, "Game");
    if (g_doa3_folder_write_error) pm::Note(kFolderWarning, IM_COL32(255, 140, 115, 255));
    {   /* rollback.441 (Matt): which version boots, when more than one is installed */
        static int s_restart_armed;
        if (!pp3imp::g_checked) { pp3imp::g_ver = doa3pp_installed(); pp3imp::g_checked = true; }
        if (pp3imp::g_ver || doa3_version_running() != DOA3_VERSION_JAPAN) {
            static const char *const kVer[2] = { "DEAD OR ALIVE 3 (JAPAN)", "DEAD OR ALIVE 3++" };
            const bool online = netboot_active() || netplay_active();
            const bool forced = doa3_version_forced() != 0;
            int idx = (forced ? doa3_version_running() : doa3_version_setting()) == DOA3_VERSION_PLUS ? 1 : 0;
            if (pm::Choice("Game version", idx, kVer, 2,
                           "The game version to start: DEAD OR ALIVE 3 (JAPAN), or the DEAD OR ALIVE 3++ mod. "
                           "Each keeps its own save.", !online && !forced))
                doa3_version_set_setting(idx ? DOA3_VERSION_PLUS : DOA3_VERSION_JAPAN);
            const int chosen = idx ? DOA3_VERSION_PLUS : DOA3_VERSION_JAPAN;
            if (forced) {
                s_restart_armed = 0;
                pm::Note("Set by the --version launch option for this run.");
            } else if (chosen != doa3_version_running() && !online) {
                char q[96];
                _snprintf_s(q, sizeof q, _TRUNCATE, "Restart now as %s?", doa3_version_title(chosen));
                if (pm::Confirm("Restart now", q, s_restart_armed,
                                s_restart_armed ? "Left / Right picks Yes or No." :
                                "Restarts the game as the chosen version. Otherwise it starts at the next launch."))
                    netboot_restart_as(chosen);
            } else {
                s_restart_armed = 0;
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
        if (st == 3 && pm::Action("Open the release page", "Opens the new release's page in your browser."))
            ShellExecuteA(NULL, "open", update_check_url(), NULL, NULL, SW_SHOWNORMAL);
    }

    pm::Heading("Dip switches");
    const bool fixed = dip_netplay_fixed() != 0;   /* rollback.67 */
    if (fixed) pm::Note("Set by the netplay profile, the same for both players.");
    for (int i = 0; i < DIP_COUNT; i++) {
        if (dip_hidden((dip_switch)i)) continue;
        bool d = dip_get((dip_switch)i) != 0;
        if (pm::Toggle(dip_label((dip_switch)i), d, dip_help((dip_switch)i), !fixed)) {
            dip_set((dip_switch)i, d ? 1 : 0);
            g_screen_dirty = true;
        }
    }

    pp3imp::Draw();  /* rollback.437 */
    d2imp::Draw();   /* 1.0.4 */

    pm::Heading("Logging");
    bool on = doa3_log_enabled() != 0;
    if (pm::Toggle("Write log files", on,
                   "Writes doa3_log.txt next to the game, for bug reports. Takes effect at the next launch.")) {
        doa3_log_set_enabled(on ? 1 : 0);
        g_screen_dirty = true;
    }
    if (pm::Action("Create a trace file",
                   "Records the next frame's graphics commands (mtrace_manual_*.txt) and a screenshot "
                   "(aa_*.bmp) in the Diagnostics folder next to the game, for a visual bug on screen now. "
                   "The folder is emptied at the next launch, so send the files before restarting.")) {
        InterlockedExchange(&g_doa3_trace_request, 1);
        SetStatus("The next frame will be traced to the Diagnostics folder");
    }

    if (pm::Action("Reset to defaults", "Pausing off, update checks on, every dip switch off, log files off.")) {
        g_pause_in_menu = false;
        SetMenuPause(false);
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
static float TagVariant(float x, float y, int v)
{
    const char *t = v >= 0 && v < LOBBY_VARIANTS ? lobby_variant_tags[v] : "?";
    float w = TextW(F.head, 14, t) + 16;
    if (w < 40) w = 40;
    F.dl->AddRectFilled(P(x, y), P(x + w, y + 22), Col(40, 70, 130, 220), S(4));
    TextC(F.head, 14, x + w * 0.5f, y + 3, Col(255, 255, 255), t);
    return w;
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
enum { ICON_RESTART, ICON_PAUSE, ICON_PLAY, ICON_FF, ICON_STEP, ICON_CAMERA, ICON_UI_ON, ICON_UI_OFF };   /* rollback.388: camera, UI */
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
    bool kb_up = key(ImGuiKey_UpArrow), kb_down = key(ImGuiKey_DownArrow), kb_left = key(ImGuiKey_LeftArrow), kb_right = key(ImGuiKey_RightArrow);
    bool gp_up = key(ImGuiKey_GamepadDpadUp) || key(ImGuiKey_GamepadLStickUp), gp_down = key(ImGuiKey_GamepadDpadDown) || key(ImGuiKey_GamepadLStickDown);
    bool gp_left = key(ImGuiKey_GamepadDpadLeft) || key(ImGuiKey_GamepadLStickLeft), gp_right = key(ImGuiKey_GamepadDpadRight) || key(ImGuiKey_GamepadLStickRight);
    bool gp_a = key1(ImGuiKey_GamepadFaceDown), gp_b = key1(ImGuiKey_GamepadFaceRight), gp_x = key(ImGuiKey_GamepadFaceLeft),
         gp_y = key1(ImGuiKey_GamepadFaceUp), gp_start = key1(ImGuiKey_GamepadStart);
    if (gp_up || gp_down || gp_left || gp_right || gp_a || gp_b || gp_x || gp_y || gp_start) s_pad = true;
    if (kb_up || kb_down || kb_left || kb_right || io.InputQueueCharacters.Size || io.MouseDelta.x || io.MouseDelta.y) s_pad = false;
    F.pad = s_pad;
    F.up = kb_up || gp_up; F.down = kb_down || gp_down; F.left = kb_left || gp_left; F.right = kb_right || gp_right;
    F.press = gp_a || (!g_op_typing && (key1(ImGuiKey_Enter) || key1(ImGuiKey_KeypadEnter)));   /* typing: Enter is done */
    F.back = gp_b || (!g_op_typing && key1(ImGuiKey_Backspace));
    F.del = gp_x || (g_op_typing && key(ImGuiKey_Backspace));
    F.paste = gp_y || ((io.KeyCtrl) && key1(ImGuiKey_V));
    F.done = gp_start || (g_op_typing && (key1(ImGuiKey_Enter) || key1(ImGuiKey_KeypadEnter)));
    if (!g_op_typing && key1(ImGuiKey_Space)) F.press = true;
    F.mouse = io.MousePos;
    F.clicked = ImGui::IsMouseClicked(ImGuiMouseButton_Left);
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
        for (int i = 0; i < n; ++i) {
            if (i == cur) continue;
            const Item &t = F.items[i];
            ImVec2 tc((t.a.x + t.b.x) * 0.5f, (t.a.y + t.b.y) * 0.5f);
            float dx = tc.x - cc.x, dy = tc.y - cc.y, d;
            if (F.up || F.down) {
                if (F.up ? dy >= -1 : dy <= 1) continue;
                d = fabsf(dy) + fabsf(dx) * 2.5f;
            } else {
                if (fabsf(dy) > (c.b.y - c.a.y) * 0.6f) continue;   /* along the same line */
                if (F.left ? dx >= -1 : dx <= 1) continue;
                d = fabsf(dx);
            }
            if (d < best_d) { best_d = d; best = i; }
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

static void OpGo(OnlinePage p)
{
    g_op = p;
    g_op_problem[0] = 0;
    g_op_sel.clear();
    lobby_clear_message();
}

/* rollback.249: the Online screen opens on Create room */
static void OnlineDefaultSelection() { if (g_op == OP_MAIN) g_op_sel = "act:create"; }

static void OpConnect(uint32_t session, const char *code, int mode, bool priv, const char *name, int version = -1)
{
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
        OpGo(OP_MAIN);
    };
    if (F.done) save();
    TextC(F.title, 44, 640, 90, Col(255, 255, 255), "YOUR NAME");
    TextC(F.text, 20, 640, 150, kDim, "What others see in the lobby.");
    Boxes(640, 200, g_op_text, LOBBY_NAME_LEN, 54, true);
    if (ImGui::IsKeyPressed(ImGuiKey_GamepadL3, false)) g_name_caps = !g_name_caps;   /* rollback.249 */
    Keypad(g_name_caps ? kNamePad : kNamePadLower, 13, 640, 300, 52, [](char c) { char s[2] = { c, 0 }; EntryAdd(kNameChars, LOBBY_NAME_LEN, s, false); },
           EntryDel, save, [] { g_name_caps = !g_name_caps; }, g_name_caps);
    if (g_op_problem[0]) TextC(F.text, 18, 640, 600, kBad, g_op_problem);
    static const char *const hk[] = { "Type", "letters", "Backspace", "delete", "Enter", "save", "Esc", "close" };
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
    static const char *const hk[] = { "Type", "the code", "Ctrl+V", "paste", "Backspace", "delete", "Esc", "close" };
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
    static const char *const hk[] = { "Up/Down", "digit", "Left/Right", "move", "Enter", "submit", "Esc", "close" };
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
static void PageCreate()
{
    using namespace osc;
    static bool s_pin_show;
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
    {   /* the players: 2 -> 3 -> 4 -> 2 */
        char head[24];
        _snprintf_s(head, sizeof head, _TRUNCATE, "PLAYERS: %d", players);
        TextC(F.head, 16, 640, 92, kDim, head);
        auto set_players = [type, four_ok, min_players](int n) {
            if (n < min_players) n = 4;   /* rollback.465: in Room options, not below the players in */
            if (n > 4) n = min_players;
            netplay_set_room_kind(n >= 3 && !four_ok(type) ? LOBBY_TYPE_FREEPLAY : type, n);   /* rollback.334 */
        };
        const float x0 = 248, x1 = 1032, y0 = 112, y1 = 210;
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
        const float step = 164;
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
        TextC(F.head, 16, 640, 222, kDim, "ROOM TYPE");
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
        const float x0 = 248, x1 = 1032, y0 = 242, y1 = 378;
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
        const float sp = 150, cxm = 640, cym = 292;
        int pick = -1;
        float pick_d = FLT_MAX;
        for (int pass = 0; pass < 2; ++pass)   /* the far ones first, the middle one on top */
            for (int i = 0; i < nr; ++i) {
                float off = (float)i - s_pos;
                while (off > nr * 0.5f) off -= nr;
                while (off < -nr * 0.5f) off += nr;
                float ao = fabsf(off);
                if ((pass == 0) != (ao >= 0.5f) || ao > 2.6f) continue;
                float sc = 1.0f - 0.24f * (ao < 2 ? ao : 2.0f);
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
        DigitSlots(0, bx, 476, box, gap, g_op_hostpin, g_pin_edit ? g_pin_digit : -1, !s_pin_show && !g_pin_edit);   /* rollback.365 */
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
        Button("create:show", sx, 476, 160, 56, s_pin_show ? "Hide" : "Show", [] { s_pin_show = !s_pin_show; });
        Toggle("create:replay", rx, 476, 56, rl, rp, [rp] {   /* rollback.246: a switch */
            netplay_set_replay_private(rp ? 0 : 1);
            netplay_settings_save();
        });
        TextC(F.text, 15, 640, 566, g_pin_edit ? kText : kDim,
              g_pin_edit ? "Up / Down change the digit, Left / Right move, or type the digits; A / Enter keeps the PIN." :
              rp ? "A / Enter on the PIN changes it. Private replay: spectators and replay viewers need the PIN too."
                 : "A / Enter on the PIN changes it. Anyone may watch the match and its replay; only players need the PIN.");
        if (!g_pin_edit && ImGui::IsKeyPressed(ImGuiKey_GamepadFaceUp, false)) s_pin_show = !s_pin_show;
    }
    Button("create:go", 440, 588, 400, 42, g_room_edit ? "Done" : "Create room", [] {
        PinEditEnd(true);
        if (netplay_host_private() && PinValue(g_op_hostpin) < 0) { SetStatus("Set a 4-digit PIN first"); return; }
        if (g_room_edit) {   /* rollback.465: the open room takes the new options */
            netplay_host_update_lobby();
            g_room_edit = false;
            SetStatus("Room options changed");
            OpGo(OP_MAIN);
            return;
        }
        netplay_host(netplay_port());
        SetStatus("Opening a room...");
        OpGo(OP_MAIN);
    }, true, true);
    /* rollback.346: Up / Down go section by section (the nearest-button rule
     * took Down from the room types past Public / Private to Create room) */
    if (!g_pin_edit && !F.modal && (F.up || F.down)) {
        const char *to = nullptr, *who = priv ? "create:private" : "create:public";
        if (Selected("create:players") && F.down) to = "create:type";
        else if (Selected("create:type")) to = F.up ? "create:players" : who;
        else if ((Selected("create:public") || Selected("create:private")) && F.up) to = "create:type";
        else if ((Selected("create:public") || Selected("create:private")) && F.down) to = priv ? "create:pin" : "create:go";   /* rollback.364 */
        else if (Selected("create:go") && F.up) to = priv ? "create:pin" : who;
        if (to) { g_op_sel = to; F.up = F.down = false; }
    }
    if (g_pin_edit) {
        static const char *const hk[] = { "Up/Down", "change", "0-9", "type", "Enter", "keep", "Esc", "close" };
        static const char *const hp[] = { "Up/Down", "change", "Left/Right", "digit", "A", "keep", "B", "undo" };
        Hints(F.pad ? hp : hk, 4);
    } else {
        static const char *const hk[] = { "Arrows", "choose", "Enter", "select", "Backspace", "back" };
        static const char *const hp[] = { "D-pad", "choose", "A", "select", "Y", "show PIN", "B", "back" };
        static const char *const hkp[] = { "Left/Right", "players", "Up/Down", "choose", "Backspace", "back" };   /* rollback.343 */
        static const char *const hpp[] = { "Left/Right", "players", "Up/Down", "choose", "B", "back" };
        static const char *const hkt[] = { "Left/Right", "room type", "Up/Down", "choose", "Backspace", "back" };   /* rollback.345 */
        static const char *const hpt[] = { "Left/Right", "room type", "Up/Down", "choose", "B", "back" };
        if (Selected("create:players")) Hints(F.pad ? hpp : hkp, 3);
        else if (Selected("create:type")) Hints(F.pad ? hpt : hkt, 3);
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
        s_pin_show = false;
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
    Button("act:create", 60, 140, 278, 58, "Create room", [] { g_op_hostpin[0] = 0; OpGo(OP_CREATE); });
    bool online = li.online;
    Button("act:code", 354, 140, 278, 58, "Enter code", [online] {
        if (!online) { SetStatus("The lobby is not reachable, so room codes cannot be used now."); return; }
        g_op_text[0] = 0; OpGo(OP_CODE);
    });
    Button("act:replays", 648, 140, 278, 58, "Replays", [] { OpGo(OP_REPLAYS); });   /* rollback.244: was More; rollback.349: no icon (the only one in the row) */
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
        if (oa != ob) return ob;
        int ra = rank(a->state), rb = rank(b->state);
        if (ra != rb) return ra < rb;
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
    Text(F.head, 16, tx + 660, ty, kDim, "STATUS");
    Text(F.head, 16, tx + 940, ty, kDim, "WATCHING");
    F.dl->AddLine(P(tx, ty + 26), P(tx + tw, ty + 26), kBoxLine, S(1));
    static int s_first;
    const int per = 5;
    int sel_row = -1;
    for (int i = 0; i < (int)rows.size(); ++i) {
        char id[24];
        _snprintf_s(id, sizeof id, _TRUNCATE, "room:%08X", rows[i]->session);
        if (g_op_sel == id) sel_row = i;
    }
    if (sel_row >= 0) {
        if (sel_row < s_first) s_first = sel_row;
        if (sel_row >= s_first + per) s_first = sel_row - per + 1;
    }
    if (s_first > (int)rows.size() - per) s_first = (int)rows.size() - per;
    if (s_first < 0) s_first = 0;
    for (int i = s_first; i < (int)rows.size() && i < s_first + per; ++i) {
        const lobby_entry &e = *rows[i];
        char id[24];
        _snprintf_s(id, sizeof id, _TRUNCATE, "room:%08X", e.session);
        float y = ty + 34 + (i - s_first) * (rh + 6);
        lobby_entry copy = e;
        const bool other = e.variant != LOBBY_VARIANT_UNKNOWN && e.variant != LOBBY_VARIANT_THIS;   /* rollback.432: another game's room, not joinable */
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
        ImU32 tc = other ? kDim : sel ? Col(255, 255, 255) : kText;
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
            _snprintf_s(k, sizeof k, _TRUNCATE, "%s%s", lobby_type_names[e.type < LOBBY_TYPES ? e.type : 0], e.players == 4 ? "  (4P)" : e.players == 3 ? "  (3P)" : "");
            float kx = tx + 380;   /* rollback.348: the type's icon before it */
            if (IconTile(TypeIcon(e.type < LOBBY_TYPES ? e.type : 0), kx, y + 6, rh - 12)) kx += rh - 12 + 10;
            Text(F.text, 18, kx, y + 11, tc, k);
            if (e.d2 && e.state >= 2) Tag2U(kx + TextW(F.text, 18, k) + 10, y + 11); }   /* rollback.402 */
        if (e.state == 3) st = "Finished";
        F.dl->AddCircleFilled(P(tx + 666, y + rh * 0.5f), S(5), dot, 12);
        Text(F.text, 18, tx + 680, y + 11, tc, st);
        if (e.specs) { char w[8]; _snprintf_s(w, sizeof w, _TRUNCATE, "%d", e.specs); Text(F.text, 18, tx + 960, y + 11, tc, w); }
        if (other) continue;   /* rollback.432-435: no Join / Watch (Matt); pressing it gives the reason */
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
        char more[48];
        _snprintf_s(more, sizeof more, _TRUNCATE, "%d-%d of %d", s_first + 1, s_first + per < (int)rows.size() ? s_first + per : (int)rows.size(), (int)rows.size());
        Text(F.text, 16, 1220 - TextW(F.text, 16, more), 640, kDim, more);
    }
    if (li.message[0]) TextC(F.text, 18, 640, 600, kWarn, li.message);
    else if (nl.event[0]) TextC(F.text, 18, 640, 600, kWarn, nl.event);   /* a join that did not get through */
    static const char *const hk[] = { "Arrows", "choose", "Enter", "select", "1-4", "filter", "Esc", "close" };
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
        if (nl.event[0]) TextC(F.text, 18, 640, 560, kWarn, nl.event);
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
            const float box = 52, gap = box * 0.18f, w = LOBBY_CODE_LEN * box + (LOBBY_CODE_LEN - 1) * gap + box * 0.5f;
            Boxes(lx + w * 0.5f, 64, li.host_on ? li.code : "", LOBBY_CODE_LEN, box, false, 3);
            if (li.host_on)
                CopyButton("room:copy", lx + w + 14, 64, box, [li] { ImGui::SetClipboardText(li.code); SetStatus("Room code copied"); });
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
    {   /* the room type: its icon and name */
        Text(F.head, 15, lx, 140, kDim, "ROOM TYPE");
        const float ic = 84, y = 162;
        F.dl->AddRectFilled(P(lx, y), P(lx + ic, y + ic), Col(176, 188, 210, 235), S(9));
        UiSprite t = type >= 0 ? ui_sprite(kSprIcons, TypeIcon(type), 128, 128) : UiSprite{};
        if (t.id) F.dl->AddImage(ImTextureRef(t.id), P(lx + 2, y + 2), P(lx + ic - 2, y + ic - 2));
        char up[40] = "...";
        if (type >= 0) {
            size_t k = 0;
            for (const char *c = lobby_type_names[type]; *c && k + 1 < sizeof up; ++c) up[k++] = (*c >= 'a' && *c <= 'z') ? (char)(*c - 32) : *c;
            up[k] = 0;
        }
        Text(F.label, 24, lx + ic + 18, y + 26, Col(255, 255, 255), up);
    }
    if (host) {   /* privacy */
        const bool priv = netplay_host_private() != 0;
        Text(F.head, 15, lx, 270, kDim, "ROOM PRIVACY");
        UiSprite lk = ui_sprite(kSprIcons, kTexLock, 64, 64);
        if (priv) {
            static bool s_show;
            if (lk.id) F.dl->AddImage(ImTextureRef(lk.id), P(lx, 296), P(lx + 26, 322));
            char p[48];
            if (s_show) _snprintf_s(p, sizeof p, _TRUNCATE, "Private  -  PIN %04d", netplay_host_pin());
            else _snprintf_s(p, sizeof p, _TRUNCATE, "Private  -  PIN ****");
            Button("host:pin", lx + 34, 292, 250, 34, p, [] { s_show = !s_show; });   /* shows / hides the PIN */
        } else {
            UiSprite edge = ui_sprite(kSprPeople, kTexPersonEdge, 16, 32), body = ui_sprite(kSprPeople, kTexPerson, 16, 32);
            if (edge.id && body.id) {
                const ImVec2 uv1(14 / 16.0f, 26 / 32.0f);
                auto person = [&](float cx, float top, float h, ImU32 tint) {
                    float w = h * 14 / 26.0f;
                    F.dl->AddImage(ImTextureRef(edge.id), P(cx - w * 0.5f, top), P(cx + w * 0.5f, top + h), ImVec2(0, 0), uv1);
                    F.dl->AddImage(ImTextureRef(body.id), P(cx - w * 0.5f, top), P(cx + w * 0.5f, top + h), ImVec2(0, 0), uv1, tint);
                };
                for (int side = -1; side <= 1; side += 2) person(lx + 14 + side * 11, 298, 21, Col(170, 170, 170));
                person(lx + 14, 296, 26, Col(255, 255, 255));
            }
            Text(F.label, 18, lx + 40, 298, kText, "PUBLIC");
        }
        if (li.wrong_pins) {
            char w[80];
            _snprintf_s(w, sizeof w, _TRUNCATE, "%d wrong PIN %s for your room.", li.wrong_pins, li.wrong_pins == 1 ? "try" : "tries");
            Text(F.text, 16, lx, 334, kWarn, w);
        }
        Button("room:opts", lx, 364, 200, 40, "Room options", [] { g_room_edit = true; g_op_hostpin[0] = 0; g_op = OP_CREATE; g_op_sel = "create:players"; });
        if (!F.modal && ImGui::IsKeyPressed(ImGuiKey_GamepadFaceUp, false)) { g_room_edit = true; g_op_hostpin[0] = 0; g_op = OP_CREATE; g_op_sel = "create:players"; }
    }
    if ((nl.d2_all || nl.ppp_all) && !open)   /* rollback.480: and the 3++ ones */
        Text(F.text, 16, lx, host ? 418 : 270, kGood, nl.d2_all && nl.ppp_all ? "DOA2U and 3++ costumes enabled." :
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
    if (host) {
        bool go = !open && (np >= 3 ? nl.all_ready != 0 : nl.peer_ready != 0);
        Button("conn:start", 432, 556, 200, 44, "Start netplay", [] { netplay_start_netboot(); }, go, true);
        if (open)
            Button("host:stop", 648, 556, 200, 44, "Close room", [] {   /* rollback.350: was Stop; rollback.374: asked first */
                osc::Ask("Are you sure you want to close your room?", [] { netplay_disconnect(); });
            }, true, false, true);
    } else {
        bool rdy = nl.my_ready != 0;
        Button("conn:ready", 432, 556, 200, 44, rdy ? "Unready" : "Ready up", [rdy] { netplay_set_ready(rdy ? 0 : 1); }, true, !rdy);
    }
    if (!open)
        Button("conn:stop", 648, 556, 200, 44, host ? "Close room" : "Leave room", [host] {   /* rollback.364: asked first */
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
    {
        char st[160];
        ImU32 c = kGood;
        if (hi.gone) { _snprintf_s(st, sizeof st, _TRUNCATE, "The other player has left: netplay has ended."); c = kWarn; }
        else if (hi.desync) { _snprintf_s(st, sizeof st, _TRUNCATE, "OUT OF SYNC since frame %u (the log has the details).", hi.desync_frame); c = kBad; }
        else if (hi.stalling) { _snprintf_s(st, sizeof st, _TRUNCATE, "Waiting for the other player..."); c = kWarn; }
        else _snprintf_s(st, sizeof st, _TRUNCATE, "In sync.");
        TextC(F.text, 18, 640, 220, c, st);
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
        const float bh = 44, iw = 72, y = 572;   /* rollback.468 (Matt): low, the hint line just over the key hints (was 480) */
        float gap = 14, group = 30, pad = 36;
        const char *l_save = saving == 2 ? "Replay saved" : saving ? "Saving replay..." : "Save replay";
        const char *l_hud = g_net_hud ? "Connection bar: On" : "Connection bar: Off";
        const char *l_leave = ended ? (replay && !spectator ? "Close replay" : "Return to offline") : "Leave netplay";
        auto bw = [&pad](const char *t) {
            char up[96]; size_t i = 0;
            for (; t[i] && i + 1 < sizeof up; ++i) up[i] = (t[i] >= 'a' && t[i] <= 'z') ? (char)(t[i] - 32) : t[i];
            up[i] = 0;
            float w = TextW(F.label, 16, up) + pad;
            return w < 120 ? 120.0f : w;
        };
        float w_save, w_hud, w_room, w_direct, w_leave, total;
        int ni = viewer ? 2 + (photo ? 1 : 0) + (restart ? 1 : 0) : 0;
        for (int pass = 0; pass < 2; ++pass) {   /* the second, tighter, when the row is wider than the screen's 1180 */
            int n = 0;
            w_save = bw("Saving replay..."); w_hud = bw("Connection bar: Off"); w_room = bw("Copy room code");
            w_direct = bw("Copy direct code"); w_leave = bw(l_leave);
            total = 0;
            if (spectator) { total += w_save; ++n; }
            total += ni * iw; n += ni;
            total += w_hud + w_leave + (room ? w_room : 0) + (direct ? w_direct : 0);
            n += 2 + (room ? 1 : 0) + (direct ? 1 : 0);
            total += (n - 1) * gap + (viewer ? 2.0f : 1.0f) * (group - gap);   /* rollback.468: Connection bar | the viewer's | the rest */
            if (total <= 1180.0f) break;
            gap = 8; group = 16; pad = 20;
        }
        float x = 640 - total * 0.5f;
        float x_save = 0, x_ui = 0, x_pause, x_ff, x_restart = 0;
        const float x_hud = x;   /* rollback.468 (Matt): Connection bar first, at the left */
        x += w_hud + group;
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
        Button("net:hud", x_hud, y, w_hud, bh, l_hud, [] { g_net_hud = !g_net_hud; });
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
        pm::Note("Trace files: Game > Logging.");
    }

    pm::Separator();
    if (pm::Action("Save", "Keeps the automatic captures setting for next time; the rest lasts until the game is closed."))
        SetStatus(debug_settings_save() ? "Settings saved" : "Could not write doa3_settings.ini");
    if (pm::Action("Reset to defaults", "Overlays off, normal rendering, automatic captures off.")) {
        doa3_auto_capture_set(0);
        combat_debug_set_flags(0);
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
    if (!training_available()) {
        pm::Note("Available only in an offline Sparring fight.");
        if (pm::Action("Back", "Goes back.") || pm::BackPressed()) MenuBack();
        pm::End(g_status, kMenuVersion);
        return;
    }
    const bool online = netplay_active() != 0;
    {
        unsigned flags = combat_debug_flags();
        bool frames = (flags & COMBAT_FRAMES) != 0;
        if (pm::Toggle("Show Move Info", frames,
                       "Each attack's base startup (first active frame), active duration and recovery, beside "
                       "the observed strike frames: blue startup, red active, yellow recovery, gray missing "
                       "samples. Cancels shorten the observation, not the base timing. Hit/block advantage is "
                       "not measured yet.", !online))
            combat_debug_set_flags(frames ? (flags | COMBAT_FRAMES) : (flags & ~COMBAT_FRAMES));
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
    if (netboot_active() && g_screen != SCR_ONLINE) g_screen = SCR_ONLINE;   /* rollback.237: netplay has the Online menu only */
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
    case SCR_CLASSIC: DrawMenu(); break;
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

    if (!ImGui_ImplWin32_Init(hwnd)) { ImGui::DestroyContext(); return 0; }
    if (!ImGui_ImplDX11_Init(dev, ctx)) {
        ImGui_ImplWin32_Shutdown();
        ImGui::DestroyContext();
        return 0;
    }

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
    ImGui_ImplWin32_Shutdown();
    ImGui::DestroyContext();
}

extern "C" int doa3_ui_visible(void) { return g_visible ? 1 : 0; }

/* [General] PauseInMenu and MenuScale, read once. The first Esc press
 * toggles the menu before doa3_ui_init has run (that waits for the first
 * frame with something to draw), so the toggle reads them too: until 1.0.4.12
 * the first opening never paused. */
static void LoadMenuSettings(void)
{
    static bool s_loaded;
    if (s_loaded) return;
    s_loaded = true;
    g_pause_in_menu = GetPrivateProfileIntA("General", "PauseInMenu", 0, doa3_settings_ini_path()) != 0;
    g_menu_scale = (int)GetPrivateProfileIntA("General", "MenuScale", 100, doa3_settings_ini_path());
    if (g_menu_scale < 100 || g_menu_scale > 250) g_menu_scale = 100;
}

extern "C" void doa3_ui_toggle(void)
{
    LoadMenuSettings();
    g_quit_confirm = 0;
    d2imp::g_remove_confirm = 0;
    if (g_visible && g_screen_dirty) SaveScreen(g_screen);   /* closed from a list screen */
    g_screen_dirty = false;
    g_visible = !g_visible;
    /* 1.0.4: opens where it was closed, except on a screen that no longer
     * applies (Sparring outside Sparring, the Debug window once hidden) or
     * the Quit question; those open the main list. */
    if (g_visible && ((g_screen == SCR_SPARRING && !training_available()) || g_screen == SCR_QUIT ||
                      (g_screen == SCR_CLASSIC && !g_debug_tab)))
        g_screen = SCR_MAIN;
    SetMenuPause(g_visible && g_pause_in_menu);
    if (g_visible) g_status[0] = 0;   /* no message left over from last time */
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
    {
        HWND hwnd = d3d8_GetHWND();
        POINT pt;
        RECT rc;
        if (hwnd && GetCursorPos(&pt) && GetWindowRect(hwnd, &rc) && PtInRect(&rc, pt) &&
            WindowFromPoint(pt) == hwnd)
            PostMessageA(hwnd, WM_SETCURSOR, (WPARAM)hwnd, MAKELPARAM(HTCLIENT, WM_MOUSEMOVE));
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
        if (g_visible && g_screenshot_listening) {
            g_screenshot_listening = false;
            SetStatus("Screenshot binding cancelled");
        } else if (g_visible && g_listening >= 0) {
            g_listening = -1;
            g_armed = false;
            SetStatus("Rebind cancelled");
        } else if (g_visible && g_screen == SCR_MAIN && g_quit_confirm) {
            g_quit_confirm = 0;   /* 1.0.4.29: Esc answers the Quit question with No */
        } else if (g_visible && g_screen == SCR_GAME && d2imp::g_remove_confirm) {
            d2imp::g_remove_confirm = 0;   /* 1.0.4: and the Remove imported costumes question */
        } else if (g_visible && g_screen == SCR_GAME && (pp3cos::g_remove_confirm || pp3imp::g_remove_confirm)) {
            pp3cos::g_remove_confirm = pp3imp::g_remove_confirm = 0;   /* rollback.475: the 3++ rows' questions too */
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
    ImGui_ImplWin32_WndProcHandler(hwnd, msg, wp, lp);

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

extern "C" void doa3_ui_render(void)
{
    PollControllerHotkeys();   /* 1.0.2 */
    /* 1.0.2: hide the cursor after a second without mouse movement. */
    if (g_cursor_shown && !g_visible && GetTickCount64() - g_cursor_last_move > 1000) {
        g_cursor_shown = false;
        HWND hwnd = d3d8_GetHWND();
        POINT pt;
        if (hwnd && GetCursorPos(&pt) && WindowFromPoint(pt) == hwnd)
            PostMessageA(hwnd, WM_SETCURSOR, (WPARAM)hwnd, MAKELPARAM(HTCLIENT, WM_MOUSEMOVE));
    }
    TickPerformanceOverlay();
    free_camera_tick(d3d8_GetHWND(), g_visible ? 1 : 0);
    {   /* rollback.413 (Matt): Show Move Info is set from the Sparring menu
         * only, which closes when Sparring ends; it goes off with it */
        static bool s_sparring;
        bool now = training_available() != 0;
        if (s_sparring && !now && (combat_debug_flags() & COMBAT_FRAMES))
            combat_debug_set_flags(combat_debug_flags() & ~COMBAT_FRAMES);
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
        !UpdateBannerPending() && !ScreenshotToastPending() && !FolderBannerPending() && !LobbyToastPending() &&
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
    ImGui_ImplWin32_NewFrame();
    UpdateGamepadNavigation();
    ImGui::NewFrame();

    DrawCombatDebugOverlay();
    DrawPerformanceOverlay();
    DrawTrainingBanner();
    DrawUpdateBanner();
    DrawScreenshotToast();
    DrawFolderBanner();
    DrawPausedBanner();
    if (g_visible) DrawPauseMenu();
    DrawNetplayNames();   /* rollback.427 */
    DrawNetplayBanner();
    DrawNetplayHud();
    DrawLobbyToast();   /* rollback.244 */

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
