#include "window_host.h"   /* rollback.449 */
#include "free_camera.h"
#ifndef _WIN32
#include <SDL3/SDL.h>
#endif
#include "free_camera_math.h"
#include "input/xinput_xbox.h"
#include "online/netplay_session.h"
#include <xinput.h>

static FreeCameraPose s_pose, s_normal;
static unsigned s_index, s_normal_index;
static int s_enabled, s_have_normal, s_captured, s_registered;
static float s_speed = 10.0f;     /* default; the slider spans 1-20 */
static float s_fov_degrees, s_normal_fov = 60.0f;
static LONG s_mouse_x, s_mouse_y;
static LARGE_INTEGER s_last, s_frequency;
/* rollback.471 (Matt): roll, radians, about the view axis (the camera's own
 * roll at +0xDC, which the game turns into its angle units) */
static float s_roll;
float free_camera_roll(void) { return s_roll; }

int free_camera_enabled(void) { return s_enabled; }
float free_camera_speed(void) { return s_speed; }
void free_camera_set_speed(float speed) { s_speed = fmaxf(1, fminf(20, speed)); }
float free_camera_fov(void) { return s_fov_degrees > 0 ? s_fov_degrees : s_normal_fov; }
void free_camera_set_fov(float degrees)
{
    if (isfinite(degrees)) s_fov_degrees = fmaxf(15, fminf(120, degrees));
}
void free_camera_reset_fov(void) { s_fov_degrees = 0; }
static int s_near_cm = 30;
int free_camera_near_cm(void) { return s_near_cm; }
void free_camera_set_near_cm(int cm) { s_near_cm = cm < 1 ? 1 : cm > 30 ? 30 : cm; }
float free_camera_projection_fov(unsigned index, float radians)
{
    const float to_degrees = 57.2957795131f;
    if (netplay_active() || !isfinite(radians) || radians <= 0 || radians >= 3.14159265f)
        return radians;
    /* Preserve auxiliary views while flying, just like the pose override. */
    if (s_enabled && index != s_index) return radians;
    s_normal_fov = radians * to_degrees;
    return s_fov_degrees > 0 ? s_fov_degrees / to_degrees : radians;
}

void free_camera_release_mouse(void)
{
    if (s_captured) {
#ifdef _WIN32
        ClipCursor(NULL);
        SetCursor(LoadCursor(NULL, IDC_ARROW));
        doa3_host_set_cursor(1);
#else
        SDL_Window *w = (SDL_Window *)doa3_linux_get_sdl_window();
        if (w) SDL_SetWindowRelativeMouseMode(w, false);
        ShowCursor(TRUE);
#endif
    }
    s_captured = 0;
    s_mouse_x = s_mouse_y = 0;
}

void free_camera_reset(void)
{
    if (s_have_normal) { s_pose = s_normal; s_index = s_normal_index; }
    s_roll = 0;
    s_mouse_x = s_mouse_y = 0;
}

int free_camera_set_enabled(int enabled)
{
    if (enabled && (!s_have_normal || netplay_active())) return 0;
    if (enabled && !s_enabled) free_camera_reset();
    s_enabled = !!enabled;
    xbox_InputSetCaptured(s_enabled);
    if (!s_enabled) free_camera_release_mouse();
    QueryPerformanceCounter(&s_last);
    return 1;
}

int free_camera_view(unsigned index, const float eye[3], const float target[3],
                     float out_eye[3], float out_target[3])
{
    FreeCameraPose normal;
    float forward[3];
    if (netplay_active()) {
        if (s_enabled) free_camera_set_enabled(0);
        return 0;
    }
    if (!free_camera_pose_from_view(&normal, eye, target)) return 0;
    /* Auxiliary camera slots must keep their own views. */
    if (s_enabled && index != s_index) return 0;
    s_normal = normal; s_normal_index = index; s_have_normal = 1;
    if (!s_enabled) return 0;
    free_camera_forward(&s_pose, forward);
    for (int i = 0; i < 3; ++i) {
        out_eye[i] = s_pose.eye[i];
        out_target[i] = s_pose.eye[i] + forward[i] * 100.0f;
    }
    return 1;
}

int free_camera_wndproc(HWND window, UINT message, WPARAM wp, LPARAM lp)
{
    (void)window;
    if ((message == WM_ACTIVATEAPP && !wp) || message == WM_KILLFOCUS ||
        message == WM_CLOSE || message == WM_DESTROY) free_camera_release_mouse();
    if (message == WM_SETCURSOR && s_captured && LOWORD(lp) == HTCLIENT) {
        SetCursor(NULL);
        return 1;
    }
#ifdef _WIN32
    if (message == WM_INPUT && s_captured) {
        RAWINPUT input;
        UINT size = sizeof(input);
        if (GetRawInputData((HRAWINPUT)lp, RID_INPUT, &input, &size, sizeof(RAWINPUTHEADER)) != (UINT)-1 &&
            input.header.dwType == RIM_TYPEMOUSE && !(input.data.mouse.usFlags & MOUSE_MOVE_ABSOLUTE)) {
            s_mouse_x += input.data.mouse.lLastX;
            s_mouse_y += input.data.mouse.lLastY;
        }
        /* DefWindowProc must still perform WM_INPUT foreground cleanup. */
    }
#endif
    return 0;
}

#ifndef _WIN32
void free_camera_sdl_motion(float dx, float dy)
{
    if (s_captured) {
        s_mouse_x += (LONG)dx;
        s_mouse_y += (LONG)dy;
    }
}
#endif

static float key(int code) { return (GetAsyncKeyState(code) & 0x8000) ? 1.0f : 0.0f; }

void free_camera_tick(HWND window, int menu_open)
{
    LARGE_INTEGER now;
    XINPUT_STATE pad = {0};
    float dt, lx = 0, ly = 0, rx = 0, ry = 0, vertical = 0, boost = 1, roll = 0;
    int roll_l = 0, roll_r = 0;
    if (!s_frequency.QuadPart) QueryPerformanceFrequency(&s_frequency);
    QueryPerformanceCounter(&now);
    dt = s_last.QuadPart ? (float)((double)(now.QuadPart - s_last.QuadPart) / s_frequency.QuadPart) : 0;
    s_last = now;
    if (s_enabled && netplay_active()) free_camera_set_enabled(0);
    if (!s_enabled || menu_open || !doa3_window_foreground(window) || IsIconic(doa3_window_root(window))) {   /* rollback.449 */
        free_camera_release_mouse();
        return;
    }
#ifdef _WIN32
    if (!s_registered) {
        /* RIDEV_INPUTSINK lets raw mouse deltas reach the child process while
         * the top-level host window holds foreground focus; gated above by
         * doa3_window_foreground(window). */
        RAWINPUTDEVICE device = {1, 2, (DWORD)(doa3_host_presents() ? RIDEV_INPUTSINK : 0), window};
        s_registered = RegisterRawInputDevices(&device, 1, sizeof(device)) != 0;
    }
    {
        RECT rect;
        GetClientRect(window, &rect);
        MapWindowPoints(window, NULL, (POINT *)&rect, 2);
        ClipCursor(&rect);
        SetCursor(NULL);
        if (!s_captured) doa3_host_set_cursor(0);
    }
#else
    if (!s_captured && window) {
        SDL_SetWindowRelativeMouseMode((SDL_Window *)window, true);
    }
#endif
    if (!s_captured) { s_mouse_x = s_mouse_y = 0; dt = 0; }
    s_captured = 1;
    dt = fmaxf(0, fminf(dt, 0.05f));
    if (xbox_InputGetRawState(&pad) == ERROR_SUCCESS) {
        free_camera_stick(pad.Gamepad.sThumbLX, pad.Gamepad.sThumbLY, 0.24f, &lx, &ly);
        free_camera_stick(pad.Gamepad.sThumbRX, pad.Gamepad.sThumbRY, 0.24f, &rx, &ry);
        vertical = (fmaxf(0, pad.Gamepad.bRightTrigger - 30.0f) -
                    fmaxf(0, pad.Gamepad.bLeftTrigger - 30.0f)) / 225.0f;
        /* rollback.471 (Matt): LB / RB roll left / right, both back to level;
         * fast / slow moved to the D-pad's up / down */
        roll_l = (pad.Gamepad.wButtons & XINPUT_GAMEPAD_LEFT_SHOULDER) != 0;
        roll_r = (pad.Gamepad.wButtons & XINPUT_GAMEPAD_RIGHT_SHOULDER) != 0;
        if (pad.Gamepad.wButtons & XINPUT_GAMEPAD_DPAD_UP) boost = 4;
        if (pad.Gamepad.wButtons & XINPUT_GAMEPAD_DPAD_DOWN) boost *= 0.25f;
    }
    if (key(VK_SHIFT)) boost *= 4;
    if (key(VK_CONTROL)) boost *= 0.25f;
    roll_l |= key('Z') != 0.0f;   /* keyboard: Z / C, both back to level */
    roll_r |= key('C') != 0.0f;
    {   /* rollback.472 (Matt): after both (level), the one let go of last is
         * ignored for 0.25 s, so a not quite simultaneous release does not tilt */
        static int s_both;
        static float s_block;
        if (roll_l && roll_r) { s_roll = 0; s_both = 1; s_block = 0; }
        else {
            if (s_both) { s_both = 0; s_block = 0.25f; }
            if (s_block > 0) s_block -= dt;
            else {
                roll = (float)roll_l - (float)roll_r;   /* rollback.472: LB tilts left (was reversed) */
                s_roll = remainderf(s_roll + roll * 1.2f * dt, 6.28318530718f);   /* about 70 degrees a second */
            }
        }
    }
    {   /* rollback.473 (Matt): the sticks, the mouse and up / down follow the
         * rolled view: "right" is the screen's right whatever the roll (at
         * LB's 90 degrees, the camera's up is the old left, so right on a
         * stick looks / moves toward the world's up). The roll itself stays
         * its own angle about the view, so the yaw / pitch frame is not
         * tilted by looking around. */
        float c = cosf(s_roll), sn = sinf(s_roll);
        float sx = lx + key('D') - key('A'), sv = vertical + key('E') - key('Q');
        float lkx = s_mouse_x * 0.0025f + rx * 2.2f * dt, lky = -s_mouse_y * 0.0025f + ry * 2.2f * dt;
        free_camera_step(&s_pose, dt, s_speed * boost,
            sx * c - sv * sn, ly + key('W') - key('S'), sx * sn + sv * c,
            lkx * c - lky * sn, lkx * sn + lky * c);
    }
    s_mouse_x = s_mouse_y = 0;
}
