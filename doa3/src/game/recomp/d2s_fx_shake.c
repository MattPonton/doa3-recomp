/* DOA2 Ultimate's camera shake for the imported stages (rollback.488).
 *
 * DOA2U shakes a battle camera two ways, both stepped once a frame by
 * Battle::Cameras::UpdateCameraShake 0x38E80 and added to the camera's
 * render copy (PositionalDataBak) by ApplyCameraShakeChannels 0x39170:
 *
 *   an offset effect  SetShake 0x35090 (type 1-28): a table of ints from
 *                     g_apShakeOffsetTables 0x54FE0C (count 0x54FE38),
 *                     0xFFFF-terminated, one a frame; value * 0.0001 moves
 *                     eye and target up, or (types 5-8, 13-16, 26, 28)
 *                     sideways twice as far; types 17-24 loop (type - 8).
 *   six channels      StartCameraShakeEvent 0x35120 with a parameter block
 *                     {channel mask, period, amplitude, duration, amplitude
 *                     at start, at end, randomness}, the same block for every
 *                     channel in the mask: sine waves on target y (0), target
 *                     sideways (1), eye y (2), eye sideways (3), roll (4) and
 *                     field of view (5).
 *
 * DOA3 has no copy of it (no SetShake body: its mod-29 bytes are not in
 * Default.xbe). The host applies the result where the free camera applies
 * its pose (recomp_manual.c, the ApplyCameraForFrame 0x29E30 override): the
 * slot's eye / target / roll / fov are moved for that activation and put back
 * at the present, as DOA2U moves the Bak copy only. The shake is the current
 * camera's in DOA2U (GetCurrentCameraIndex 0x34DD0 at every stage caller);
 * here it is the imported stage's, on whatever battle camera is drawn.
 * DOA2U's random 0xD93F0 (31 bits) is d2s_fx_rand scaled to [0, 1).
 * GetGameSpeedScale is 1 (DOA3 runs the stages a frame at a time). */
#include "recomp_types.h"
#include <string.h>
#include <math.h>
#include "../doa2u_xbe.h"
#include "d2s_fx.h"

#define X_SHAKE_TABLES   0x54FE0Cu   /* g_apShakeOffsetTables: int * [count] */
#define X_SHAKE_COUNT    0x54FE38u   /* g_nCameraShakeTableCount */
#define SHAKE_NONE       0x1D        /* bCameraShakeEffect: nothing pending */
#define ANGLE_TO_RAD     9.58738e-05f   /* 2 pi / 65536 */

typedef struct {
    int period, duration;
    float amp, amp_start, amp_end;
    int phase;
    float randomness, prev_scale, scale;
    int elapsed;
    int active;
} Channel;

static struct {
    int pending;           /* bCameraShakeEffect (SHAKE_NONE: none) */
    int effect;            /* bActiveShakeEffect */
    int rotated;           /* fShakeOffsetRotated */
    int loops;             /* bShakeEffectLoops */
    int idx;               /* bShakeTableIdx */
    uint32_t table;        /* pShakeOffsetTable (DOA2.xbe va), 0 none */
    uint32_t table_start;
    Channel ch[6];
} s;

static float rnd01(void) { return (float)d2s_fx_rand() * (1.0f / 32768.0f); }

static void effect_clear(void)
{
    s.effect = 0; s.pending = SHAKE_NONE; s.rotated = 0;
    s.table = 0; s.table_start = 0; s.loops = 0; s.idx = 0;
}

void d2s_fx_shake_reset(void)
{
    memset(&s, 0, sizeof s);
    effect_clear();
}

/* SetShake 0x35090 (type mod 29) */
void d2s_fx_shake_set(int type)
{
    if (type > 0x1C) type %= 0x1D;
    s.pending = type;
}

/* StartCameraShakeEvent 0x35120; params a DOA2.xbe va (NULL block: all off) */
int d2s_fx_shake_start(uint32_t params)
{
    const uint32_t *p;
    float shared = 0.5f;
    int have = 0, k;
    if (!params) {
        for (k = 0; k < 6; k++) s.ch[k].active = 0;
        return 1;
    }
    if (!(p = (const uint32_t *)doa2u_xbe_at(params, 28))) return 0;
    for (k = 0; k < 6; k++) {
        Channel *c = &s.ch[k];
        float r;
        if (!(p[0] & (1u << k))) continue;
        c->period = (int)p[1];
        c->duration = (int)p[3];
        memcpy(&c->amp, &p[2], 4);
        memcpy(&c->amp_start, &p[4], 4);
        memcpy(&c->amp_end, &p[5], 4);
        c->elapsed = 0;
        memcpy(&c->randomness, &p[6], 4);
        if (!have) {
            shared = c->randomness == 0.0f ? 0.5f : rnd01();
            have = 1;
        }
        r = c->randomness * shared + (1.0f - c->randomness);
        c->scale = r;
        if (!c->active) { c->phase = 0; c->prev_scale = r; }
        else c->prev_scale = 1.0f;
        c->active = 1;
    }
    return 1;
}

/* the table index of an effect (UpdateCameraShake's ladder) */
static int effect_index(int e)
{
    if (e < 5) return e;
    if (e < 9) return e - 4;
    if (e < 13) return e - 4;
    if (e < 17) return e - 8;
    if (e < 26) return e - 0x10;
    if (e < 28) return e - 0x11;
    if (e < 29) return e - 0x12;
    return 0;
}

/* UpdateCameraShake 0x38E80: once a live frame */
void d2s_fx_shake_step(void)
{
    float shared = 0.5f;
    int have = 0, k;
    if (s.table) s.table += 4;
    if (s.pending != SHAKE_NONE && s.pending != s.effect) {
        int e = s.pending;
        if (e != 0) {
            uint32_t count = doa2u_xbe_u32(X_SHAKE_COUNT);
            if (e >= 0x11 && e <= 0x18) { s.loops = 1; e -= 8; }
            else s.loops = 0;
            s.rotated = (e >= 5 && e <= 8) || (e >= 13 && e <= 16) || e == 26 || e == 28;
            s.effect = e;
            s.pending = SHAKE_NONE;
            s.idx = effect_index(e);
            s.table = s.table_start = doa2u_xbe_u32(X_SHAKE_TABLES + (uint32_t)s.idx * 4u);
            if (!(s.idx >= 0 && (uint32_t)s.idx < count && s.table)) effect_clear();
        } else effect_clear();
    }
    if (s.effect > 0x1C || s.effect < 0) effect_clear();
    if (s.table && (!doa2u_xbe_at(s.table, 4) || doa2u_xbe_u32(s.table) == 0xFFFFu)) {
        if (!s.loops || !doa2u_xbe_at(s.table_start, 4)) { s.table = 0; s.rotated = 0; s.effect = 0; s.loops = 0; s.idx = 0; }
        else s.table = s.table_start;
    }
    for (k = 0; k < 6; k++) {
        Channel *c = &s.ch[k];
        if (!c->active) continue;
        if (c->duration <= 0 || c->period <= 0 || c->duration < ++c->elapsed) { c->active = 0; continue; }
        c->phase += (int)((1.0f / (float)c->period) * 360.0f * 182.04445f);
        if (c->phase > 0xFFFF) {
            float r = c->randomness > 1.0f ? 1.0f : c->randomness < 0.0f ? 0.0f : c->randomness;
            c->prev_scale = c->scale;
            c->randomness = r;
            if (r == 0.0f) c->scale = 1.0f;
            else {
                if (!have) { shared = rnd01(); have = 1; }
                c->scale = shared * r + (1.0f - r);
            }
            c->phase &= 0xFFFF;
        }
    }
}

/* ApplyCameraShakeChannels 0x39170 on a pose: eye / target (world), roll and
 * fov in radians (DOA3's camera +0xDC / +0xD8). 1 when anything moved. */
int d2s_fx_shake_pose(float eye[3], float target[3], float *roll, float *fov)
{
    float dx = target[0] - eye[0], dz = target[2] - eye[2], len = sqrtf(dx * dx + dz * dz);
    /* DOA2U's cos / sin of the camera's RotationY: the sideways axis
     * (x += cos a, z -= sin a), here from the view's direction */
    float cy = len > 1e-6f ? dz / len : 1.0f, sy = len > 1e-6f ? dx / len : 0.0f;
    int moved = 0, k;
    if (s.table && doa2u_xbe_at(s.table, 4)) {
        int v = (int)doa2u_xbe_u32(s.table);
        float o = (float)v * 0.0001f;
        if (o != 0.0f) {
            if (s.rotated) {
                float ox = cy * o + cy * o, oz = sy * o * -2.0f;
                eye[0] += ox; target[0] += ox; eye[2] += oz; target[2] += oz;
            } else { eye[1] += o; target[1] += o; }
            moved = 1;
        }
    }
    for (k = 0; k < 6; k++) {
        const Channel *c = &s.ch[k];
        float t, a, *p;
        if (!c->active || c->duration <= 0) continue;
        t = (float)c->phase * 1.5258789e-05f;
        if (t > 1.0f) t = 1.0f; else if (t < 0.0f) t = 0.0f;
        a = ((c->scale - c->prev_scale) * t + c->prev_scale) * d2s_fx_sin16(c->phase) * c->amp *
            ((c->amp_end - c->amp_start) * ((float)c->elapsed / (float)c->duration) + c->amp_start);
        if (k == 4) { *roll += a * ANGLE_TO_RAD; moved = 1; continue; }
        if (k == 5) { *fov += a * ANGLE_TO_RAD; moved = 1; continue; }
        p = k < 2 ? target : eye;
        if (k == 0 || k == 2) p[1] += a;
        else { p[0] += cy * a; p[2] -= sy * a; }
        moved = 1;
    }
    return moved;
}

int d2s_fx_shake_active(void)
{
    int k;
    if (s.table || s.pending != SHAKE_NONE) return 1;
    for (k = 0; k < 6; k++) if (s.ch[k].active) return 1;
    return 0;
}
