#include "../game/exe_path.h"
#include "pad_mapping.h"

#include <windows.h>
#include <xinput.h>
#include "ds4_device.h"   /* rollback.337 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static PadMapping g_maps[4];
static int g_devices[4] = {PAD_DEVICE_AUTO,PAD_DEVICE_NONE,PAD_DEVICE_NONE,PAD_DEVICE_NONE};
static int g_types[4];
static int        g_menu_open = 0;
static int        g_use_keys  = 1;   /* set per call by pad_mapping_apply_port */
static int        g_initialised = 0;
static int        g_focus_only = 1;

/* ── Row metadata ──────────────────────────────────────────────────────── */

static const struct { const char *key, *group; int axis; } k_ctl[PADCTL_COUNT] = {
    { "DPadUp",    "D-Pad",   0 }, { "DPadDown",  "D-Pad",   0 },
    { "DPadLeft",  "D-Pad",   0 }, { "DPadRight", "D-Pad",   0 },
    { "Start",     "System",  0 }, { "Back",      "System",  0 },
    { "LThumb",    "System",  0 }, { "RThumb",    "System",  0 },

    { "A",         "Buttons", 0 }, { "B",         "Buttons", 0 },
    { "X",         "Buttons", 0 }, { "Y",         "Buttons", 0 },
    { "Black",     "Buttons", 0 }, { "White",     "Buttons", 0 },
    { "LT",        "Buttons", 0 }, { "RT",        "Buttons", 0 },

    { "LX-",       "Sticks",  1 }, { "LX+",       "Sticks",  1 },
    { "LY-",       "Sticks",  1 }, { "LY+",       "Sticks",  1 },
    { "RX-",       "Sticks",  1 }, { "RX+",       "Sticks",  1 },
    { "RY-",       "Sticks",  1 }, { "RY+",       "Sticks",  1 },
};

const char *pad_ctl_key(int c)   { return (c >= 0 && c < PADCTL_COUNT) ? k_ctl[c].key   : "?"; }
const char *pad_ctl_group(int c) { return (c >= 0 && c < PADCTL_COUNT) ? k_ctl[c].group : "?"; }
int         pad_ctl_is_axis(int c){ return (c >= 0 && c < PADCTL_COUNT) ? k_ctl[c].axis  : 0; }
/* 1.0.2: the Controls table lists White above Black (left shoulder before
 * right). Only the display order changes; the ini keys stay as they are. */
int pad_ctl_display_order(int row)
{
    if (row == PADCTL_BLACK) return PADCTL_WHITE;
    if (row == PADCTL_WHITE) return PADCTL_BLACK;
    return row;
}

/* Xbox wButtons bit for the eight digital controls (same values as XInput's). */
static WORD ctl_xbox_bit(int c)
{
    switch (c) {
    case PADCTL_DPAD_UP:    return XBOX_GAMEPAD_DPAD_UP;
    case PADCTL_DPAD_DOWN:  return XBOX_GAMEPAD_DPAD_DOWN;
    case PADCTL_DPAD_LEFT:  return XBOX_GAMEPAD_DPAD_LEFT;
    case PADCTL_DPAD_RIGHT: return XBOX_GAMEPAD_DPAD_RIGHT;
    case PADCTL_START:      return XBOX_GAMEPAD_START;
    case PADCTL_BACK:       return XBOX_GAMEPAD_BACK;
    case PADCTL_LTHUMB:     return XBOX_GAMEPAD_LEFT_THUMB;
    case PADCTL_RTHUMB:     return XBOX_GAMEPAD_RIGHT_THUMB;
    default:                return 0;
    }
}

/* ── Defaults: the translation this layer did before it was remappable ──── */

static void reset_mapping(PadMapping *m)
{
    static const struct { int ctl, kind, code; } d[] = {
        { PADCTL_DPAD_UP,    PADSRC_PAD_BUTTON,  XINPUT_GAMEPAD_DPAD_UP },
        { PADCTL_DPAD_DOWN,  PADSRC_PAD_BUTTON,  XINPUT_GAMEPAD_DPAD_DOWN },
        { PADCTL_DPAD_LEFT,  PADSRC_PAD_BUTTON,  XINPUT_GAMEPAD_DPAD_LEFT },
        { PADCTL_DPAD_RIGHT, PADSRC_PAD_BUTTON,  XINPUT_GAMEPAD_DPAD_RIGHT },
        { PADCTL_START,      PADSRC_PAD_BUTTON,  XINPUT_GAMEPAD_START },
        { PADCTL_BACK,       PADSRC_PAD_BUTTON,  XINPUT_GAMEPAD_BACK },
        { PADCTL_LTHUMB,     PADSRC_PAD_BUTTON,  XINPUT_GAMEPAD_LEFT_THUMB },
        { PADCTL_RTHUMB,     PADSRC_PAD_BUTTON,  XINPUT_GAMEPAD_RIGHT_THUMB },

        { PADCTL_A,          PADSRC_PAD_BUTTON,  XINPUT_GAMEPAD_A },
        { PADCTL_B,          PADSRC_PAD_BUTTON,  XINPUT_GAMEPAD_B },
        { PADCTL_X,          PADSRC_PAD_BUTTON,  XINPUT_GAMEPAD_X },
        { PADCTL_Y,          PADSRC_PAD_BUTTON,  XINPUT_GAMEPAD_Y },
        /* Xbox Black/White sit where XInput has the shoulder buttons: White
         * on LB, Black on RB (1.0.2; the other way round before). */
        { PADCTL_BLACK,      PADSRC_PAD_BUTTON,  XINPUT_GAMEPAD_RIGHT_SHOULDER },
        { PADCTL_WHITE,      PADSRC_PAD_BUTTON,  XINPUT_GAMEPAD_LEFT_SHOULDER },
        { PADCTL_LTRIGGER,   PADSRC_PAD_TRIGGER, 0 },
        { PADCTL_RTRIGGER,   PADSRC_PAD_TRIGGER, 1 },

        { PADCTL_LX_NEG,     PADSRC_PAD_AXIS,    PADAXIS_LX_NEG },
        { PADCTL_LX_POS,     PADSRC_PAD_AXIS,    PADAXIS_LX_POS },
        { PADCTL_LY_NEG,     PADSRC_PAD_AXIS,    PADAXIS_LY_NEG },
        { PADCTL_LY_POS,     PADSRC_PAD_AXIS,    PADAXIS_LY_POS },
        { PADCTL_RX_NEG,     PADSRC_PAD_AXIS,    PADAXIS_RX_NEG },
        { PADCTL_RX_POS,     PADSRC_PAD_AXIS,    PADAXIS_RX_POS },
        { PADCTL_RY_NEG,     PADSRC_PAD_AXIS,    PADAXIS_RY_NEG },
        { PADCTL_RY_POS,     PADSRC_PAD_AXIS,    PADAXIS_RY_POS },
    };
    size_t i;
    memset(m, 0, sizeof(*m));
    for (i = 0; i < sizeof(d) / sizeof(d[0]); i++) {
        m->b[d[i].ctl].kind = d[i].kind;
        m->b[d[i].ctl].code = d[i].code;
    }
}

void pad_mapping_reset_defaults(void)
{
    g_focus_only = 1;
    for (int p = 0; p < 4; ++p) {
        reset_mapping(&g_maps[p]);
        g_devices[p] = p == 0 ? PAD_DEVICE_AUTO : PAD_DEVICE_NONE;
        g_types[p] = PAD_TYPE_DUKE;
    }
    g_initialised = 1;
}

PadMapping *pad_mapping_get_player(int player)
{
    if (!g_initialised) pad_mapping_reset_defaults();
    return &g_maps[player >= 0 && player < 4 ? player : 0];
}
PadMapping *pad_mapping_get(void) { return pad_mapping_get_player(0); }
int pad_mapping_focus_only(void) { pad_mapping_get(); return g_focus_only; }
void pad_mapping_set_focus_only(int enabled) { pad_mapping_get(); g_focus_only = enabled != 0; }
/* rollback.339: the open menu always takes the controllers (Matt: a full
 * screen menu with the game behind it still playing has no use); the
 * option is gone and an older ini's CaptureMenu=0 is ignored */
int pad_mapping_capture_menu(void) { return 1; }
void pad_mapping_set_capture_menu(int enabled) { (void)enabled; }
/* 0.2.18: the keyboard layout "Reset to defaults" gives a player whose input
 * device is Keyboard (Matt's layout): WASD for the D-pad, Enter / Backspace
 * for Start / Back, K L over M , for X Y over A B, ; Black, J White, N / .
 * for the left / right triggers. Thumb clicks unassigned. 1.0.2: T G F H
 * for the left stick (up, down, left, right), the arrow keys for the right. */
static void reset_keyboard_mapping(PadMapping *m)
{
    static const struct { int ctl, vk; } d[] = {
        { PADCTL_DPAD_UP, 'W' }, { PADCTL_DPAD_DOWN, 'S' },
        { PADCTL_DPAD_LEFT, 'A' }, { PADCTL_DPAD_RIGHT, 'D' },
        { PADCTL_START, VK_RETURN }, { PADCTL_BACK, VK_BACK },
        { PADCTL_A, 'M' }, { PADCTL_B, VK_OEM_COMMA }, { PADCTL_X, 'K' }, { PADCTL_Y, 'L' },
        { PADCTL_BLACK, VK_OEM_1 }, { PADCTL_WHITE, 'J' },
        { PADCTL_LTRIGGER, 'N' }, { PADCTL_RTRIGGER, VK_OEM_PERIOD },
        /* 1.0.2: T G F H for the left stick, the arrow keys for the right
         * (up, down, left, right). A key gives the full deflection. */
        { PADCTL_LY_POS, 'T' }, { PADCTL_LY_NEG, 'G' },
        { PADCTL_LX_NEG, 'F' }, { PADCTL_LX_POS, 'H' },
        { PADCTL_RY_POS, VK_UP },   { PADCTL_RY_NEG, VK_DOWN },
        { PADCTL_RX_NEG, VK_LEFT }, { PADCTL_RX_POS, VK_RIGHT },
    };
    memset(m, 0, sizeof(*m));
    for (size_t i = 0; i < sizeof(d) / sizeof(d[0]); i++) {
        m->b[d[i].ctl].kind = PADSRC_KEY;
        m->b[d[i].ctl].code = d[i].vk;
    }
}

void pad_mapping_reset_player(int player)
{
    PadMapping *m = pad_mapping_get_player(player);
    if (pad_mapping_device(player) == PAD_DEVICE_KEYBOARD) reset_keyboard_mapping(m);
    else reset_mapping(m);
}
int pad_mapping_device(int p) { pad_mapping_get(); return p >= 0 && p < 4 ? g_devices[p] : PAD_DEVICE_NONE; }
int pad_mapping_type(int p) { pad_mapping_get(); return p >= 0 && p < 4 ? g_types[p] : PAD_TYPE_DUKE; }
void pad_mapping_set_device(int p, int device)
{
    pad_mapping_get();
    if (p < 0 || p >= 4 || device < PAD_DEVICE_KEYBOARD || device >= XBOX_HOST_CONTROLLERS) return;
    /* A physical controller can belong to only one explicit assignment. */
    if (device >= 0) for (int i = 0; i < 4; ++i)
        if (i != p && g_devices[i] == device) g_devices[i] = PAD_DEVICE_NONE;
    g_devices[p] = device;
    xbox_InputConfigurationChanged();
}
void pad_mapping_set_type(int p, int type)
{
    pad_mapping_get();
    if (p < 0 || p >= 4 || type < 0 || type >= PAD_TYPE_COUNT || g_types[p] == type) return;
    g_types[p] = type;
    xbox_InputConfigurationChanged();
}

/* 1.0.4: after the Escape menu closes, a player's input stays neutral until
 * everything they hold is let go, so the B / Enter that closed it (or a
 * held stick) does not reach the game as a fresh press. */
static unsigned g_release_wait;
void pad_mapping_set_menu_open(int open)
{
    if (g_menu_open && !open) g_release_wait = 0xFFu;
    g_menu_open = open ? 1 : 0;
}
int  pad_mapping_menu_open(void)         { return g_menu_open; }

int pad_mapping_player_has_key(int player)
{
    int i;
    PadMapping *m = pad_mapping_get_player(player);
    for (i = 0; i < PADCTL_COUNT; i++)
        if (m->b[i].kind == PADSRC_KEY) return 1;
    return 0;
}
int pad_mapping_has_key_binding(void) { return pad_mapping_player_has_key(0); }

static int menu_keyboard_player(int p)
{
    int device = pad_mapping_device(p);
    return device == PAD_DEVICE_KEYBOARD ||
           (p == 0 && device == PAD_DEVICE_AUTO && pad_mapping_player_has_key(0));
}

unsigned pad_mapping_menu_key_controls(void)
{
    unsigned held = 0;
    int p, i;
    for (p = 0; p < 4; p++) {
        PadMapping *m;
        if (!menu_keyboard_player(p)) continue;
        m = pad_mapping_get_player(p);
        for (i = 0; i < PADCTL_COUNT; i++)
            if (m->b[i].kind == PADSRC_KEY && m->b[i].code != VK_ESCAPE &&
                (GetAsyncKeyState(m->b[i].code) & 0x8000))
                held |= 1u << i;
    }
    return held;
}

/* rollback.101: the controls that mean something in the Escape menu (move,
 * A accept, B back, X clear). A key bound to anything else, such as the
 * default keyboard layout's arrows on the right stick or Enter on Start,
 * keeps its menu meaning (Matt). */
static int menu_control(int i)
{
    return (i >= PADCTL_DPAD_UP && i <= PADCTL_DPAD_RIGHT) ||
           (i >= PADCTL_LX_NEG && i <= PADCTL_LY_POS) ||
           i == PADCTL_A || i == PADCTL_B || i == PADCTL_X;
}

int pad_mapping_menu_key_bound(int vk)
{
    int p, i;
    if (vk == VK_ESCAPE) return 0;
    for (p = 0; p < 4; p++) {
        PadMapping *m;
        if (!menu_keyboard_player(p)) continue;
        m = pad_mapping_get_player(p);
        for (i = 0; i < PADCTL_COUNT; i++)
            if (menu_control(i) && m->b[i].kind == PADSRC_KEY && m->b[i].code == vk) return 1;
    }
    return 0;
}

/* ── Labels ────────────────────────────────────────────────────────────── */

static const char *pad_button_name(int bit)
{
    switch (bit) {
    case XINPUT_GAMEPAD_DPAD_UP:        return "Pad Up";
    case XINPUT_GAMEPAD_DPAD_DOWN:      return "Pad Down";
    case XINPUT_GAMEPAD_DPAD_LEFT:      return "Pad Left";
    case XINPUT_GAMEPAD_DPAD_RIGHT:     return "Pad Right";
    case XINPUT_GAMEPAD_START:          return "Start";
    case XINPUT_GAMEPAD_BACK:           return "Back";
    case XINPUT_GAMEPAD_LEFT_THUMB:     return "L3";
    case XINPUT_GAMEPAD_RIGHT_THUMB:    return "R3";
    case XINPUT_GAMEPAD_LEFT_SHOULDER:  return "LB";
    case XINPUT_GAMEPAD_RIGHT_SHOULDER: return "RB";
    case XINPUT_GAMEPAD_A:              return "A";
    case XINPUT_GAMEPAD_B:              return "B";
    case XINPUT_GAMEPAD_X:              return "X";
    case XINPUT_GAMEPAD_Y:              return "Y";
    default:                            return "Button?";
    }
}

static const char *pad_axis_name(int code)
{
    switch (code) {
    case PADAXIS_LX_NEG: return "LS Left";
    case PADAXIS_LX_POS: return "LS Right";
    case PADAXIS_LY_NEG: return "LS Down";
    case PADAXIS_LY_POS: return "LS Up";
    case PADAXIS_RX_NEG: return "RS Left";
    case PADAXIS_RX_POS: return "RS Right";
    case PADAXIS_RY_NEG: return "RS Down";
    case PADAXIS_RY_POS: return "RS Up";
    default:             return "Axis?";
    }
}

void pad_binding_label(PadBinding b, char *out, size_t n)
{
    if (!out || n == 0) return;
    switch (b.kind) {
    case PADSRC_PAD_BUTTON:  _snprintf_s(out, n, _TRUNCATE, "%s", pad_button_name(b.code)); return;
    case PADSRC_PAD_TRIGGER: _snprintf_s(out, n, _TRUNCATE, "%s", b.code ? "Right Trigger" : "Left Trigger"); return;
    case PADSRC_PAD_AXIS:    _snprintf_s(out, n, _TRUNCATE, "%s", pad_axis_name(b.code)); return;
    case PADSRC_KEY: {
        /* GetKeyNameText wants the scan code in bits 16..23. */
        UINT sc = MapVirtualKeyA((UINT)b.code, MAPVK_VK_TO_VSC);
        char name[64] = { 0 };
        LONG lp = (LONG)(sc << 16);
        /* The arrows and the navigation block share scan codes with the
         * number pad; the extended bit names them "Up" rather than "Num 8". */
        switch (b.code) {
        case VK_UP: case VK_DOWN: case VK_LEFT: case VK_RIGHT:
        case VK_INSERT: case VK_DELETE: case VK_HOME: case VK_END:
        case VK_PRIOR: case VK_NEXT: case VK_DIVIDE: case VK_RCONTROL: case VK_RMENU:
            lp |= 1L << 24; break;
        default: break;
        }
        if (sc && GetKeyNameTextA(lp, name, (int)sizeof(name)) > 0)
            _snprintf_s(out, n, _TRUNCATE, "Key %s", name);
        else
            _snprintf_s(out, n, _TRUNCATE, "Key 0x%02X", b.code);
        return;
    }
    default: _snprintf_s(out, n, _TRUNCATE, "%s", "-"); return;
    }
}

/* ── Persistence ───────────────────────────────────────────────────────── */

const char *pad_mapping_default_path(void)
{
    static char path[MAX_PATH];
    if (path[0]) return path;
    doa3_exe_file_ansi("doa3_input.ini", path, sizeof path);   /* 1.0.2: non-ANSI folders */
    return path;
}

int pad_mapping_save(const char *path)
{
    FILE *f = NULL;
    int i, p;
    pad_mapping_get();
    if (!path) path = pad_mapping_default_path();
    if (fopen_s(&f, path, "wb") != 0 || !f) return 0;
    fprintf(f, "# DOA3 pad mapping. Control = kind:code\n");
    fprintf(f, "# kind 0=unbound 1=pad button 2=pad trigger 3=pad axis 4=key(VK)\n");
    fprintf(f, "[Input]\nFocusOnly=%d\n", g_focus_only);
    for (i = 0; i < 4; ++i) {   /* rollback.337: each DirectInput slot's controller, so Device= keeps meaning it */
        GUID g;
        if (ds4_slot_guid(i, &g))
            fprintf(f, "DirectInput%d={%08lX-%04X-%04X-%02X%02X-%02X%02X%02X%02X%02X%02X}\n", i + 1,
                    (unsigned long)g.Data1, g.Data2, g.Data3, g.Data4[0], g.Data4[1], g.Data4[2], g.Data4[3],
                    g.Data4[4], g.Data4[5], g.Data4[6], g.Data4[7]);
    }
    for (p = 0; p < 4; ++p) {
        PadMapping *m = pad_mapping_get_player(p);
        fprintf(f, "[Player%d]\nDevice=%d\nType=%d\n", p + 1, g_devices[p], g_types[p]);
        for (i = 0; i < PADCTL_COUNT; i++)
            fprintf(f, "%s=%d:%d\n", pad_ctl_key(i), m->b[i].kind, m->b[i].code);
    }
    fclose(f);
    return 1;
}

int pad_mapping_load(const char *path)
{
    FILE *f = NULL;
    char line[256];
    int player = -1; /* Legacy unsectioned bindings apply to all pads. */
    PadMapping *m;
    if (!path) path = pad_mapping_default_path();
    if (fopen_s(&f, path, "rb") != 0 || !f) return 0;

    /* Start from defaults so a partial file still leaves every other row
     * working rather than silently unbound. */
    pad_mapping_reset_defaults();
    m = pad_mapping_get();

    while (fgets(line, sizeof(line), f)) {
        char *eq, *colon;
        int i, kind, code, value;
        if (line[0] == '[') {
            player = -2;
            if (!strncmp(line, "[Input]", 7)) player = -3;
#ifdef _MSC_VER
            if (sscanf_s(line, "[Player%d]", &value) == 1 && value >= 1 && value <= 4) player = value - 1;
#else
            if (sscanf(line, "[Player%d]", &value) == 1 && value >= 1 && value <= 4) player = value - 1;
#endif
            continue;
        }
        if (player == -2) continue;
        if (line[0] == '#' || line[0] == ';') continue;
        eq = strchr(line, '=');
        if (!eq) continue;
        *eq = 0;
        if (player == -3 && !strncmp(line, "DirectInput", 11)) {   /* rollback.337 */
            unsigned long d1; unsigned d2, d3, b[8];
            int slot = atoi(line + 11) - 1;
            if (slot >= 0 && slot < 4 &&
#ifdef _MSC_VER
                sscanf_s(eq + 1, "{%8lx-%4x-%4x-%2x%2x-%2x%2x%2x%2x%2x%2x}", &d1, &d2, &d3,
                         &b[0], &b[1], &b[2], &b[3], &b[4], &b[5], &b[6], &b[7]) == 11) {
#else
                sscanf(eq + 1, "{%8lx-%4x-%4x-%2x%2x-%2x%2x%2x%2x%2x%2x}", &d1, &d2, &d3,
                       &b[0], &b[1], &b[2], &b[3], &b[4], &b[5], &b[6], &b[7]) == 11) {
#endif
                GUID g;
                int k;
                g.Data1 = d1; g.Data2 = (unsigned short)d2; g.Data3 = (unsigned short)d3;
                for (k = 0; k < 8; ++k) g.Data4[k] = (unsigned char)b[k];
                ds4_pin(slot, &g);
            }
            continue;
        }
        if (player == -3) {
            char extra;
#ifdef _MSC_VER
            if (sscanf_s(eq + 1, "%d %c", &value, &extra, 1u) == 1 &&
#else
            if (sscanf(eq + 1, "%d %c", &value, &extra) == 1 &&
#endif
                (value == 0 || value == 1)) {
                if (!strcmp(line, "FocusOnly")) g_focus_only = value;
                /* CaptureMenu: ignored (rollback.339) */
            }
            continue;
        }
#ifdef _MSC_VER
        if (player >= 0 && sscanf_s(eq + 1, "%d", &value) == 1) {
#else
        if (player >= 0 && sscanf(eq + 1, "%d", &value) == 1) {
#endif
            if (!strcmp(line, "Device")) {
                if (value >= PAD_DEVICE_KEYBOARD && value < XBOX_HOST_CONTROLLERS) g_devices[player] = value;
                continue;
            }
            if (!strcmp(line, "Type")) {
                if (value >= 0 && value < PAD_TYPE_COUNT) g_types[player] = value;
                continue;
            }
        }
        colon = strchr(eq + 1, ':');
        if (!colon) continue;
        *colon = 0;
        kind = atoi(eq + 1);
        code = atoi(colon + 1);
        if (kind < PADSRC_NONE || kind > PADSRC_KEY) continue;
        for (i = 0; i < PADCTL_COUNT; i++) {
            if (strcmp(line, pad_ctl_key(i)) == 0) {
                for (int p = 0; p < 4; ++p) if (player == -1 || p == player) {
                    m = pad_mapping_get_player(p);
                    m->b[i].kind = kind;
                    m->b[i].code = code;
                }
                break;
            }
        }
    }
    fclose(f);
    for (int p = 0; p < 4; ++p) if (g_devices[p] >= 0)
        for (int q = p + 1; q < 4; ++q)
            if (g_devices[q] == g_devices[p]) g_devices[q] = PAD_DEVICE_NONE;
    xbox_InputConfigurationChanged();
    return 1;
}

/* ── Apply ─────────────────────────────────────────────────────────────── */

/* Is this source currently active, and how strongly (0..255)? */
static int source_value(PadBinding b, const XINPUT_STATE *xi)
{
    switch (b.kind) {
    case PADSRC_PAD_BUTTON:
        return (xi && (xi->Gamepad.wButtons & (WORD)b.code)) ? 255 : 0;
    case PADSRC_PAD_TRIGGER:
        if (!xi) return 0;
        return b.code ? xi->Gamepad.bRightTrigger : xi->Gamepad.bLeftTrigger;
    case PADSRC_PAD_AXIS: {
        int v;
        if (!xi) return 0;
        switch (b.code) {
        case PADAXIS_LX_NEG: v = -(int)xi->Gamepad.sThumbLX; break;
        case PADAXIS_LX_POS: v =  (int)xi->Gamepad.sThumbLX; break;
        case PADAXIS_LY_NEG: v = -(int)xi->Gamepad.sThumbLY; break;
        case PADAXIS_LY_POS: v =  (int)xi->Gamepad.sThumbLY; break;
        case PADAXIS_RX_NEG: v = -(int)xi->Gamepad.sThumbRX; break;
        case PADAXIS_RX_POS: v =  (int)xi->Gamepad.sThumbRX; break;
        case PADAXIS_RY_NEG: v = -(int)xi->Gamepad.sThumbRY; break;
        case PADAXIS_RY_POS: v =  (int)xi->Gamepad.sThumbRY; break;
        default: return 0;
        }
        if (v <= 0) return 0;
        return (v * 255) / 32767;
    }
    case PADSRC_KEY:
        /* Suppressed while the menu has the keyboard, so typing in the UI does
         * not also drive the game. Controller sources stay live. */
        if (g_menu_open || !g_use_keys) return 0;
        return (GetAsyncKeyState(b.code) & 0x8000) ? 255 : 0;
    default:
        return 0;
    }
}

/* Axis contribution in stick units, preserving a stick source's full
 * resolution instead of quantising it through the 0..255 button scale. */
static int axis_magnitude(PadBinding b, const XINPUT_STATE *xi)
{
    if (b.kind == PADSRC_PAD_AXIS && xi) {
        int v;
        switch (b.code) {
        case PADAXIS_LX_NEG: v = -(int)xi->Gamepad.sThumbLX; break;
        case PADAXIS_LX_POS: v =  (int)xi->Gamepad.sThumbLX; break;
        case PADAXIS_LY_NEG: v = -(int)xi->Gamepad.sThumbLY; break;
        case PADAXIS_LY_POS: v =  (int)xi->Gamepad.sThumbLY; break;
        case PADAXIS_RX_NEG: v = -(int)xi->Gamepad.sThumbRX; break;
        case PADAXIS_RX_POS: v =  (int)xi->Gamepad.sThumbRX; break;
        case PADAXIS_RY_NEG: v = -(int)xi->Gamepad.sThumbRY; break;
        case PADAXIS_RY_POS: v =  (int)xi->Gamepad.sThumbRY; break;
        default: return 0;
        }
        return (v > 0) ? v : 0;
    }
    /* Any other source is on/off: full deflection when held. */
    return source_value(b, xi) ? 32767 : 0;
}

static SHORT clamp_axis(int v)
{
    if (v >  32767) return  32767;
    if (v < -32768) return (SHORT)-32768;
    return (SHORT)v;
}

void pad_mapping_apply(const void *xinput_state, XBOX_GAMEPAD *out)
{
    pad_mapping_apply_port(xinput_state, out, 1);
}

void pad_mapping_apply_port(const void *xinput_state, XBOX_GAMEPAD *out, int use_keyboard)
{
    pad_mapping_apply_player(0, xinput_state, out, use_keyboard);
}

void pad_mapping_apply_player(int player, const void *xinput_state, XBOX_GAMEPAD *out, int use_keyboard)
{
    const XINPUT_STATE *xi = (const XINPUT_STATE *)xinput_state;
    PadMapping *m = pad_mapping_get_player(player);
    int i;

    if (!out) return;
    memset(out, 0, sizeof(*out));
    /* Keep raw controller reads available to menu navigation and rebinding.
     * Only the guest-facing state is neutral while the Escape menu owns it. */
    if (g_menu_open) return;   /* rollback.339: always */
    g_use_keys = use_keyboard ? 1 : 0;

    /* Digital controls -> wButtons bits. */
    for (i = PADCTL_DPAD_UP; i <= PADCTL_RTHUMB; i++)
        if (source_value(m->b[i], xi) >= XBOX_ANALOG_BUTTON_THRESHOLD)
            out->wButtons |= ctl_xbox_bit(i);

    /* Analog buttons -> bAnalogButtons[0..7], same order as the enum. */
    for (i = PADCTL_A; i <= PADCTL_RTRIGGER; i++) {
        int v = source_value(m->b[i], xi);
        if (v > 255) v = 255;
        out->bAnalogButtons[i - PADCTL_A] = (BYTE)v;
    }

    /* Stick axes: each side contributes independently, then sum and clamp, so
     * two opposing keys cancel the way a real stick would. */
    out->sThumbLX = clamp_axis(axis_magnitude(m->b[PADCTL_LX_POS], xi) -
                               axis_magnitude(m->b[PADCTL_LX_NEG], xi));
    out->sThumbLY = clamp_axis(axis_magnitude(m->b[PADCTL_LY_POS], xi) -
                               axis_magnitude(m->b[PADCTL_LY_NEG], xi));
    out->sThumbRX = clamp_axis(axis_magnitude(m->b[PADCTL_RX_POS], xi) -
                               axis_magnitude(m->b[PADCTL_RX_NEG], xi));
    out->sThumbRY = clamp_axis(axis_magnitude(m->b[PADCTL_RY_POS], xi) -
                               axis_magnitude(m->b[PADCTL_RY_NEG], xi));

    if (player >= 0 && player < 8 && (g_release_wait & (1u << player))) {
        int held = out->wButtons != 0;
        for (i = 0; i < 8; i++) if (out->bAnalogButtons[i] > 30) held = 1;
        if (out->sThumbLX > 8000 || out->sThumbLX < -8000 || out->sThumbLY > 8000 || out->sThumbLY < -8000 ||
            out->sThumbRX > 8000 || out->sThumbRX < -8000 || out->sThumbRY > 8000 || out->sThumbRY < -8000)
            held = 1;
        if (held) memset(out, 0, sizeof(*out));
        else g_release_wait &= ~(1u << player);
    }
}
