/**
 * Xbox Input -> Windows Controller Compatibility Layer
 *
 * Translates Xbox controller API calls to Windows XInput or native PS4 input.
 *
 * Each guest port selects Automatic, None, Keyboard, or an explicit host
 * slot. Explicit devices are reserved before automatic ports are packed.
 * Player 1's Automatic mode retains the legacy keyboard overlay/fallback.
 */

#include "xinput_xbox.h"
#include "pad_mapping.h"
#include "ds4_device.h"
#include <xinput.h>
#include <stdlib.h>
#include <string.h>
#include <stdio.h>

#pragma comment(lib, "xinput.lib")

/* Guest reads always fetch fresh input. Device discovery can reuse connection
 * information from those reads instead of polling the same pad a second time.
 * Idle connected slots are checked every 250ms, empty slots every second. */
static struct { BOOL connected, probed; DWORD last_probe; } s_slot[XBOX_HOST_CONTROLLERS];
/* Guest port -> host slot, -1 = no controller. */
static int   s_port_slot[XBOX_MAX_CONTROLLERS] = { -1, -1, -1, -1 };
static DWORD s_kb_packet;
static BOOL s_active = TRUE;
static BOOL s_captured;

/* rollback.480: test autopilot (DOA3_AUTOPAD=1, never set by the game):
 * player 1 counts as plugged in, and the game side (yozakura.c, yoz_frame)
 * says each frame which buttons it holds: g_autopad_buttons (digital, XBOX_
 * GAMEPAD_*) and g_autopad_analog (bit n: analog button n, 0 = A). It is
 * applied after the focus check, so a run needs no window in focus. */
volatile unsigned short g_autopad_buttons;
volatile unsigned char g_autopad_analog;
static int autopad_on(void)
{
    static int s_on = -1;
    if (s_on < 0) { const char *v = getenv("DOA3_AUTOPAD"); s_on = v && *v && strcmp(v, "0") ? 1 : 0; }
    return s_on;
}
static void autopad_apply(DWORD port, XBOX_GAMEPAD *g)
{
    int k;
    if (port != 0 || !autopad_on()) return;
    g->wButtons |= g_autopad_buttons;
    for (k = 0; k < 8; k++) if (g_autopad_analog & (1u << k)) g->bAnalogButtons[k] = 0xFF;
}
static BOOL s_rumbling[XBOX_HOST_CONTROLLERS];
static DWORD s_reconfigured;
static struct {
    BOOL seen;
    DWORD source_packet, packet;
    XBOX_GAMEPAD gamepad;
} s_guest_state[XBOX_MAX_CONTROLLERS];

static void finish_guest_state(DWORD port, XBOX_INPUT_STATE *state)
{
    DWORD source_packet = state->dwPacketNumber;
    if (s_captured || (!s_active && pad_mapping_focus_only()))
        memset(&state->Gamepad, 0, sizeof(state->Gamepad));
    autopad_apply(port, &state->Gamepad);
    /* Focus/capture changes can release or restore held buttons without a
     * new hardware packet. Report those changes to the guest as well. */
    if (!s_guest_state[port].seen) {
        s_guest_state[port].seen = TRUE;
        s_guest_state[port].packet = source_packet;
    } else if (source_packet != s_guest_state[port].source_packet ||
               memcmp(&state->Gamepad, &s_guest_state[port].gamepad, sizeof(state->Gamepad))) {
        ++s_guest_state[port].packet;
    }
    s_guest_state[port].source_packet = source_packet;
    s_guest_state[port].gamepad = state->Gamepad;
    state->dwPacketNumber = s_guest_state[port].packet;
}

static void stop_slot(int slot)
{
    XINPUT_VIBRATION off = { 0, 0 };
    /* DS4 writes are asynchronous: stop even if the last request reported
     * an earlier write failure and the worker has since recovered. */
    if (slot >= 0 && slot < XBOX_HOST_CONTROLLERS && (s_rumbling[slot] || slot >= 4)) {
        if (slot < 4) XInputSetState((DWORD)slot, &off);
        else ds4_set_rumble(slot - 4, &off);
        s_rumbling[slot] = FALSE;
    }
}

void xbox_InputStopRumble(void)
{
    for (int slot = 0; slot < XBOX_HOST_CONTROLLERS; ++slot) stop_slot(slot);
}

void xbox_InputSetActive(BOOL active)
{
    s_active = active;
    if (!active) xbox_InputStopRumble();
}

static void probe_slots(void)
{
    DWORD now = GetTickCount();
    DWORD i;
    if (ds4_probe())
        for (i = 4; i < XBOX_HOST_CONTROLLERS; ++i) s_slot[i].probed = FALSE;
    for (i = 0; i < XBOX_HOST_CONTROLLERS; i++) {
        XINPUT_STATE st;
        DWORD interval = s_slot[i].connected ? 250 : 1000;
        if (s_slot[i].probed && (now - s_slot[i].last_probe) < interval)
            continue;
        s_slot[i].probed = TRUE;
        s_slot[i].last_probe = now;
        s_slot[i].connected = ((i < 4 ? XInputGetState(i, &st) : ds4_read((int)i - 4, &st)) == ERROR_SUCCESS);
    }
}

static DWORD read_slot(int slot, XINPUT_STATE *state)
{
    DWORD result = slot < 4 ? XInputGetState((DWORD)slot, state) : ds4_read(slot - 4, state);
    s_slot[slot].connected = result == ERROR_SUCCESS;
    s_slot[slot].probed = TRUE;
    s_slot[slot].last_probe = GetTickCount();
    return result;
}

DWORD xbox_InputReadPhysical(int slot, XINPUT_STATE *state)
{
    if (!state || slot < 0 || slot >= XBOX_HOST_CONTROLLERS) return ERROR_DEVICE_NOT_CONNECTED;
    return read_slot(slot, state);
}

static void rebuild_map(void)
{
    int p, i;
    DWORD reserved = 0;
    int previous[XBOX_MAX_CONTROLLERS];
    memcpy(previous, s_port_slot, sizeof(previous));
    for (i = 0; i < XBOX_MAX_CONTROLLERS; i++) s_port_slot[i] = -1;
    for (p = 0; p < XBOX_MAX_CONTROLLERS; ++p) {
        i = pad_mapping_device(p);
        if (i >= 0 && i < XBOX_HOST_CONTROLLERS && !(reserved & (1u << i))) {
            reserved |= 1u << i; /* Reserve even while disconnected. */
            if (s_slot[i].connected) s_port_slot[p] = i;
        }
    }
    for (p = 0; p < XBOX_MAX_CONTROLLERS; ++p) {
        if (pad_mapping_device(p) != PAD_DEVICE_AUTO) continue;
        for (i = 0; i < XBOX_HOST_CONTROLLERS; ++i) {
            if (!s_slot[i].connected || (reserved & (1u << i))) continue;
            s_port_slot[p] = i;
            reserved |= 1u << i;
            break;
        }
    }
    /* A connected pad can move to a different guest port after hot-unplug.
     * Do not leave it playing the old player's effect. */
    for (i = 0; i < XBOX_MAX_CONTROLLERS; i++)
        if (previous[i] != s_port_slot[i]) stop_slot(previous[i]);
}

static int port_has_keyboard(DWORD dwPort)
{
    int device = pad_mapping_device((int)dwPort);
    if (dwPort == 0 && autopad_on()) return 1;   /* rollback.480: the test autopilot's pad */
    return device == PAD_DEVICE_KEYBOARD ||
        (device == PAD_DEVICE_AUTO && dwPort == 0 && pad_mapping_player_has_key(0));
}

void xbox_InputConfigurationChanged(void)
{
    static int devices[4] = {-1,-1,-1,-1}, types[4];
    int previous[4];
    memcpy(previous, s_port_slot, sizeof previous);
    rebuild_map();
    for (int p = 0; p < 4; ++p) {
        int device = pad_mapping_device(p), type = pad_mapping_type(p);
        if (devices[p] != device || types[p] != type || previous[p] != s_port_slot[p]) {
            s_reconfigured |= 1u << p;
            stop_slot(previous[p]);
        }
        devices[p] = device;
        types[p] = type;
    }
}
DWORD xbox_InputTakeReconfiguredMask(void)
{
    DWORD mask = s_reconfigured;
    s_reconfigured = 0;
    return mask;
}
DWORD xbox_InputPhysicalMask(void)
{
    DWORD mask = 0;
    probe_slots();
    rebuild_map();
    for (int i = 0; i < XBOX_HOST_CONTROLLERS; ++i) if (s_slot[i].connected) mask |= 1u << i;
    return mask;
}
int xbox_InputAssignedSlot(int player)
{
    return player >= 0 && player < 4 ? s_port_slot[player] : -1;
}
BYTE xbox_InputGuestSubtype(int player)
{
    /* Original Xbox XID subtypes, not Windows XInput subtype values. */
    static const BYTE subtypes[] = { 0x01, 0x02, 0x20 };
    int type = pad_mapping_type(player);
    return subtypes[type >= 0 && type < PAD_TYPE_COUNT ? type : 0];
}

void xbox_InputInit(void)
{
    probe_slots();
    rebuild_map();
}

DWORD xbox_InputHostMask(void)
{
    DWORD mask = 0, i;
    probe_slots();
    rebuild_map();
    for (i = 0; i < XBOX_MAX_CONTROLLERS; i++)
        if (s_port_slot[i] >= 0 || port_has_keyboard(i)) mask |= (1u << i);
    return mask;
}

void xbox_InputSetCaptured(BOOL captured)
{
    s_captured = captured;
    if (captured) xbox_InputStopRumble();
}

DWORD xbox_InputGetRawState(XINPUT_STATE *state)
{
    probe_slots();
    rebuild_map();
    memset(state, 0, sizeof(*state));
    if (!s_active || s_port_slot[0] < 0) return ERROR_DEVICE_NOT_CONNECTED;
    DWORD result = read_slot(s_port_slot[0], state);
    if (result != ERROR_SUCCESS) rebuild_map();
    return result;
}

/* rollback.337: the menu's controller: every player's assigned pad, taken
 * together (buttons of any, each stick and trigger from whichever pushes it
 * furthest), so whoever holds a controller can steer the menu (Matt: only
 * player 1's could) */
DWORD xbox_InputGetMenuState(XINPUT_STATE *state)
{
    int p, q, any = 0, seen[4];
    probe_slots();
    rebuild_map();
    memset(state, 0, sizeof(*state));
    if (!s_active) return ERROR_DEVICE_NOT_CONNECTED;
    for (p = 0; p < 4; ++p) {
        XINPUT_STATE st;
        int slot = s_port_slot[p], dup = 0;
        seen[p] = slot;
        if (slot < 0) continue;
        for (q = 0; q < p; ++q) if (seen[q] == slot) dup = 1;
        if (dup || read_slot(slot, &st) != ERROR_SUCCESS) continue;
        any = 1;
        state->Gamepad.wButtons |= st.Gamepad.wButtons;
        if (st.Gamepad.bLeftTrigger > state->Gamepad.bLeftTrigger) state->Gamepad.bLeftTrigger = st.Gamepad.bLeftTrigger;
        if (st.Gamepad.bRightTrigger > state->Gamepad.bRightTrigger) state->Gamepad.bRightTrigger = st.Gamepad.bRightTrigger;
#define FARTHER(f) if (abs((int)st.Gamepad.f) > abs((int)state->Gamepad.f)) state->Gamepad.f = st.Gamepad.f
        FARTHER(sThumbLX); FARTHER(sThumbLY); FARTHER(sThumbRX); FARTHER(sThumbRY);
#undef FARTHER
    }
    return any ? ERROR_SUCCESS : ERROR_DEVICE_NOT_CONNECTED;
}

/* rollback.101: the menu's controller shortcuts (L3 + R3, L3 + R1,
 * L3 + Y; doa3_ui.cpp PollControllerHotkeys) stay out of the game. While L3
 * is held on a controller the game sees neither L3 nor R3 / R1 / Y on it,
 * and a button hidden that way stays hidden until it is let go, so a
 * shortcut does not skip the attract demo or throw an attack (Matt: Black
 * on R1 attacked on every L3 + R1 screenshot). The game has no use for L3. */
static WORD s_hotkey_hidden[XBOX_HOST_CONTROLLERS];
static void hide_hotkeys(int slot, XINPUT_STATE *st)
{
    const WORD partners = XINPUT_GAMEPAD_RIGHT_THUMB | XINPUT_GAMEPAD_RIGHT_SHOULDER | XINPUT_GAMEPAD_Y;
    WORD b = st->Gamepad.wButtons, hide;
    if (slot < 0 || slot >= XBOX_HOST_CONTROLLERS) return;
    hide = s_hotkey_hidden[slot] & b;
    if (b & XINPUT_GAMEPAD_LEFT_THUMB) hide |= XINPUT_GAMEPAD_LEFT_THUMB | (b & partners);
    s_hotkey_hidden[slot] = hide;
    st->Gamepad.wButtons = (WORD)(b & ~hide);
}

DWORD xbox_InputGetState(DWORD dwPort, XBOX_INPUT_STATE *pState)
{
    XINPUT_STATE xi_state;
    int slot;

    if (dwPort >= XBOX_MAX_CONTROLLERS || !pState) {
        return ERROR_DEVICE_NOT_CONNECTED;
    }

    slot = s_port_slot[dwPort];
    if (slot >= 0 && read_slot(slot, &xi_state) == ERROR_SUCCESS) {
        hide_hotkeys(slot, &xi_state);
        memset(pState, 0, sizeof(XBOX_INPUT_STATE));
        pState->dwPacketNumber = xi_state.dwPacketNumber;
        pad_mapping_apply_player((int)dwPort, &xi_state, &pState->Gamepad, port_has_keyboard(dwPort));
        finish_guest_state(dwPort, pState);
        return ERROR_SUCCESS;
    }
    if (slot >= 0) {
        /* Unplugged since the last poll: drop it now, XGetDeviceChanges
         * reports the removal on its next call. */
        rebuild_map();
    }

    /* Explicit Keyboard remains present for binding; Automatic only exposes
     * a keyboard fallback on player 1 when keys are bound. */
    if (!port_has_keyboard(dwPort))
        return ERROR_DEVICE_NOT_CONNECTED;

    memset(pState, 0, sizeof(XBOX_INPUT_STATE));
    pState->dwPacketNumber = ++s_kb_packet;
    pad_mapping_apply_player((int)dwPort, NULL, &pState->Gamepad, 1);
    finish_guest_state(dwPort, pState);
    return ERROR_SUCCESS;
}

static DWORD xbox_InputSetState_local(const XBOX_VIBRATION *pVibration)
{
    XINPUT_VIBRATION xi_vib;
    int slot = s_port_slot[0];
    xi_vib.wLeftMotorSpeed = s_active && !s_captured ? pVibration->wLeftMotorSpeed : 0;
    xi_vib.wRightMotorSpeed = s_active && !s_captured ? pVibration->wRightMotorSpeed : 0;
    return slot < 4 ? XInputSetState((DWORD)slot, &xi_vib) : ds4_set_rumble(slot - 4, &xi_vib);
}

DWORD xbox_InputSetState(DWORD dwPort, const XBOX_VIBRATION *pVibration)
{
    XINPUT_VIBRATION xi_vib;
    DWORD result;
    int slot;

    if (dwPort >= XBOX_MAX_CONTROLLERS || !pVibration) {
        return ERROR_DEVICE_NOT_CONNECTED;
    }
    {   /* rollback.122: netplay. This side's controller (port 0 here) plays
         * this side's player: the joiner is the game's player 2, so the
         * game's rumble for port 1 is its, and port 0's (the host's player,
         * with the host's vibration setting) is the other player's, felt on
         * the other PC. Before, the joiner's pad took player 1's rumble
         * (Matt, rb121: vibration off in his settings, on in Gultigargar's,
         * and his pad rumbled). Both games get the same result, as the other
         * side's port is no device here. */
        extern int netboot_active(void);
        extern int netboot_local_port(void), netboot_ports(void);
        if (netboot_active()) {   /* rollback.251: up to four ports; only this game's own rumbles here */
            if ((int)dwPort >= netboot_ports()) return ERROR_DEVICE_NOT_CONNECTED;
            if ((int)dwPort != netboot_local_port()) return ERROR_SUCCESS;
            if (s_port_slot[0] < 0) return ERROR_SUCCESS;
            (void)xbox_InputSetState_local(pVibration);
            return ERROR_SUCCESS;
        }
    }
    slot = s_port_slot[dwPort];
    if (slot < 0)
        return port_has_keyboard(dwPort) ? ERROR_SUCCESS : ERROR_DEVICE_NOT_CONNECTED;

    xi_vib.wLeftMotorSpeed = s_active && !s_captured ? pVibration->wLeftMotorSpeed : 0;
    xi_vib.wRightMotorSpeed = s_active && !s_captured ? pVibration->wRightMotorSpeed : 0;

    result = slot < 4 ? XInputSetState((DWORD)slot, &xi_vib) : ds4_set_rumble(slot - 4, &xi_vib);
    if (result == ERROR_SUCCESS)
        s_rumbling[slot] = xi_vib.wLeftMotorSpeed || xi_vib.wRightMotorSpeed;
    return result;
}

DWORD xbox_InputSetFeedback(DWORD dwPort, void *feedback)
{
    XBOX_VIBRATION vibration;
    DWORD result;
    BYTE *packet = (BYTE *)feedback;
    if (!packet) return ERROR_INVALID_PARAMETER;
    /* The guest packet is packed and often unaligned. Its 64-byte header
     * precedes a two-byte device report header and the two 16-bit motors.
     * DOA3 3.1's sub_000A50A0 passes pad+0x2F and writes pad+0x71/+0x73. */
    memcpy(&vibration.wLeftMotorSpeed, packet + 0x42, sizeof(WORD));
    memcpy(&vibration.wRightMotorSpeed, packet + 0x44, sizeof(WORD));
    result = xbox_InputSetState(dwPort, &vibration);
    memcpy(packet, &result, sizeof(result));
    return result;
}

BOOL xbox_InputIsConnected(DWORD dwPort)
{
    if (dwPort >= XBOX_MAX_CONTROLLERS) return FALSE;
    return s_port_slot[dwPort] >= 0 || port_has_keyboard(dwPort);
}

DWORD xbox_InputGetCapabilities(DWORD dwPort, DWORD dwFlags, XBOX_INPUT_CAPABILITIES *pCaps)
{
    XINPUT_CAPABILITIES xi_caps;
    DWORD result;
    int slot;

    if (dwPort >= XBOX_MAX_CONTROLLERS || !pCaps) {
        return ERROR_DEVICE_NOT_CONNECTED;
    }
    slot = s_port_slot[dwPort];
    memset(pCaps, 0, sizeof(XBOX_INPUT_CAPABILITIES));
    if (slot < 0) {
        if (!port_has_keyboard(dwPort)) return ERROR_DEVICE_NOT_CONNECTED;
        pCaps->SubType = xbox_InputGuestSubtype((int)dwPort);
        return ERROR_SUCCESS;
    }

    if (slot >= 4) {
        if (!s_slot[slot].connected) return ERROR_DEVICE_NOT_CONNECTED;
        pCaps->Type = XINPUT_DEVTYPE_GAMEPAD;
        pCaps->SubType = xbox_InputGuestSubtype((int)dwPort);
        pCaps->Flags = ds4_has_rumble(slot - 4) ? XINPUT_CAPS_FFB_SUPPORTED : 0;
        return ERROR_SUCCESS;
    }
    result = XInputGetCapabilities((DWORD)slot, dwFlags, &xi_caps);
    if (result != ERROR_SUCCESS) return result;

    pCaps->Type = xi_caps.Type;
    pCaps->SubType = xbox_InputGuestSubtype((int)dwPort);
    pCaps->Flags = xi_caps.Flags;

    return ERROR_SUCCESS;
}
