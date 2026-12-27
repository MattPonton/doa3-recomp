/* rollback.480: DOA2 Ultimate's Yozakura as DOA3 stage 0x58.
 *
 * DOA2.xbe's Yozakura code (0x1E3BD0-0x1E7350) hand ported onto DOA3's
 * stage engine: its tables, its update and draw (the scenery and its
 * occlusion fades, the fade props, the wind, the falling and kicked-up
 * petals, the cherry trees' blossoms, the river: its surface, simulation,
 * floaters and reflection, the glow), its props and its footstep surfaces.
 * What every imported stage shares (files, Stage Select, the ground, lights,
 * fog, sounds, footsteps, the draw hook) is d2s.c's. The overrides that call
 * in here are in recomp_manual.c. Research: docs/YOZAKURA_PORT.md; the
 * method: docs/STAGE_IMPORT_GUIDE.md. Offline only. */
#define RECOMP_GENERATED_CODE
#include "recomp_types.h"
#include "gen/recomp_funcs.h"
#include "xbe_layout.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>
#include <windows.h>
#include "../doa2u_stage.h"
#include "../doa2u_xbe.h"
#include "d2s.h"
#include "d2s_fx.h"
#include "yozakura.h"

uint32_t xbox_HeapAllocHigh(uint32_t size, uint32_t alignment);
uint32_t xbox_HeapAlloc(uint32_t size, uint32_t alignment);        /* the low heap: GPU-visible */

/* ── guest addresses (DOA3.1, Ghidra names) ─────────────────────────────── */
#define A_STAGE_BANK_INDEX   D2S_VA(0xC59865u)   /* StageBankIndex: the slot being drawn */
#define A_SLOT_FILES         D2S_VA(0x5A0D70u)   /* per slot {xpr, dat, ?} buffers */
#define A_SLOT_DAT          (D2S_VA(0x5A0D70u) + 4u)   /* rollback.491: the slot's dat, {xpr, dat, ?} a slot (12 bytes), set at its load (0xC590DC, SetupFloorAndWalls' copy, is 0 or stale before a fight's floor setup: the Stage Select reel) */
#define A_WORLD_MATRIX       D2S_VA(0x5964B0u)
#define A_PAUSED             D2S_VA(0x5A27A0u)   /* 1 in the pause */
#define A_RS_STENCILENABLE   D2S_VA(0x1EB164u)   /* D3D__RenderState[STENCILENABLE] */
/* the camera (d2s_camera_update; test_camera writes them) */
#define A_EYE_X   D2S_VA(0x59C5B4u)
#define A_EYE_Y   D2S_VA(0x5A27BCu)
#define A_EYE_Z   D2S_VA(0x596AD8u)
#define A_TGT_X   D2S_VA(0x5A26C4u)
#define A_TGT_Y   D2S_VA(0x591F58u)
#define A_TGT_Z   D2S_VA(0x5964F4u)
#define A_VIEW    D2S_VA(0x598B30u)

static uint32_t s_fx_list;   /* guest: the effects' render list (see fx_begin) */
#define FX_LIST_SIZE     0x200000u
static uint32_t s_refl_list;  /* guest: the mirrored scenery's render list */
#define REFL_LIST_SIZE   0x80000u

/* DOA3_YOZ_DEBUG (testing): bits that skip parts of the draw */
#define DBG_BG8      0x01u   /* the ZFUNC ALWAYS ground pieces */
#define DBG_SCENERY  0x02u
#define DBG_PROPS    0x04u
#define DBG_FAR      0x08u
#define DBG_LIT      0x10u
#define DBG_RIVER    0x20u
#define DBG_PETALS   0x40u   /* 0x6D */
#define DBG_FX       0x80u   /* no effects list (falling petals, particles) */
#define DBG_NOFOG    0x400u  /* no fog override (d2s.c) */
#define DBG_NOLIGHTS 0x800u  /* no stage / fighter light overrides (d2s.c) */
#define DBG_NOFADES  0x2000u /* no occlusion fades (scenery stays solid) */
#define DBG_GPETALS  0x4000u /* no petals kicked up from the ground */
#define DBG_NOREFL   0x8000u /* no reflection on the river */
#define DBG_NOSIM    0x10000u /* the river's surface stays still */
#define DBG_NOGLOW   0x20000u /* no glow over the frame */
#define DBG_FPETALS  0x40000u /* no falling petals */

static int yoz_current(void) { return d2s_current() == D2S_YOZAKURA; }
static D2SMat s_stage;   /* stage space: world, then (0, 1, 0) (2U's 0xE34830) */
static int tables_load(void);

/* ── Yozakura's tables, from the player's DOA2.xbe ──────────────────────
 * Read once at setup (doa2u_xbe.h) by their DOA2.xbe addresses; the counts
 * are the loops' in DOA2U's code. */
#define X_BG8                0x74820Cu   /* u16 objects drawn with ZFUNC ALWAYS */
#define X_SCENERY            0x748220u   /* {u16 object, u8 fade (0xFF none), u8} */
#define X_FAR                0x7483B8u   /* u16 objects: sky, mountains, far scenery */
#define X_RIVER_SPHERE       0x74E7E8u   /* x, y, z, r (stage space) */
#define X_PETAL_GROUPS       0x74E7F8u   /* 0x1C bytes a group */
#define X_KICK_BONES         0x74E8D8u   /* u16 bone ids */
#define X_KICK_VY            0x74E8E4u
#define X_KICK_R             0x74E8FCu
#define X_INSTANCES          0x74E918u   /* {x, y, z, int rx, ry, rz} */
#define X_PROP_LIGHTS        0x74E978u   /* per instance 4 lights of 20 dwords */
#define X_INST_LIT_OBJ       0x74EE78u   /* u32 objects */
#define X_WIND               0x7ADAE4u   /* Yozakura's wind block (0x26B130) */
#define X_REFL_OBJS          0x74EEA8u   /* u16 objects the river reflects (0x1E4A00) */
#define X_TREES              0x74EF8Cu   /* the stage props, {x, height, z, radius} x 2 (Yozakura_GetPropCollider 0x1E6AD0) */
#define N_REFL    23
#define N_SCENERY 101
#define N_FAR     35
static uint32_t k_yoz_prop_lights[4][80];
static uint16_t k_bg8[8], k_far[N_FAR], k_scenery[N_SCENERY][2], k_kick_bone[6];
static float k_river_sphere[4], k_kick_vy[6], k_kick_r[6];
static struct { float x, y, z; int32_t rx, ry, rz; } k_inst[4];
static uint32_t k_inst_lit_obj[4];
static uint16_t k_refl_obj[N_REFL];
static float k_tree[2][4];
static struct { float o[3], spread, vx, vz; uint16_t count, river; } k_pgroup[7];
static struct {
    float bias; float a_amp, a_amp_rand; int a_period, a_period_rand;
    float b_amp; int b_period;
    int el0, az0, el_amp, el_period, az_amp, az_period;
} k_wind;
#define PETALS 890
static uint16_t xu16(uint32_t va) { uint16_t v; doa2u_xbe_read(va, &v, 2); return v; }
static int tables_load(void)
{
    int ok = 1, i;
    uint32_t n = 0;
    ok &= doa2u_xbe_read(X_PROP_LIGHTS, k_yoz_prop_lights, sizeof k_yoz_prop_lights);
    ok &= doa2u_xbe_read(X_BG8, k_bg8, sizeof k_bg8);
    ok &= doa2u_xbe_read(X_FAR, k_far, sizeof k_far);
    ok &= doa2u_xbe_read(X_RIVER_SPHERE, k_river_sphere, sizeof k_river_sphere);
    ok &= doa2u_xbe_read(X_KICK_BONES, k_kick_bone, sizeof k_kick_bone);
    ok &= doa2u_xbe_read(X_KICK_VY, k_kick_vy, sizeof k_kick_vy);
    ok &= doa2u_xbe_read(X_KICK_R, k_kick_r, sizeof k_kick_r);
    ok &= doa2u_xbe_read(X_INST_LIT_OBJ, k_inst_lit_obj, sizeof k_inst_lit_obj);
    ok &= doa2u_xbe_read(X_INSTANCES, k_inst, sizeof k_inst);
    ok &= doa2u_xbe_read(X_PETAL_GROUPS, k_pgroup, sizeof k_pgroup);
    ok &= doa2u_xbe_read(X_REFL_OBJS, k_refl_obj, sizeof k_refl_obj);
    ok &= doa2u_xbe_read(X_TREES, k_tree, sizeof k_tree);
    for (i = 0; i < N_SCENERY; i++) {
        const uint8_t *e = (const uint8_t *)doa2u_xbe_at(X_SCENERY + (uint32_t)i * 4u, 4);
        if (!e) { ok = 0; break; }
        k_scenery[i][0] = (uint16_t)(e[0] | e[1] << 8);
        k_scenery[i][1] = e[2];
    }
    k_wind.bias = doa2u_xbe_f32(X_WIND + 0x00);
    k_wind.a_amp = doa2u_xbe_f32(X_WIND + 0x08);
    k_wind.a_period = (int16_t)xu16(X_WIND + 0x0C);
    k_wind.a_amp_rand = doa2u_xbe_f32(X_WIND + 0x10);
    k_wind.a_period_rand = (int16_t)xu16(X_WIND + 0x14);
    k_wind.b_amp = doa2u_xbe_f32(X_WIND + 0x18);
    k_wind.b_period = (int16_t)xu16(X_WIND + 0x1C);
    k_wind.el0 = xu16(X_WIND + 0x1E);
    k_wind.az0 = xu16(X_WIND + 0x20);
    k_wind.el_amp = xu16(X_WIND + 0x22);
    k_wind.el_period = (int16_t)xu16(X_WIND + 0x24);
    k_wind.az_amp = xu16(X_WIND + 0x26);
    k_wind.az_period = (int16_t)xu16(X_WIND + 0x28);
    /* what the code relies on */
    for (i = 0; i < 7; i++) n += k_pgroup[i].count;
    if (n > PETALS || k_wind.a_period <= 0 || k_wind.a_period_rand <= 0 || k_wind.b_period <= 0 ||
        k_wind.el_period <= 0 || k_wind.az_period <= 0 || !(k_river_sphere[3] > 0.0f)) ok = 0;
    for (i = 0; i < 6; i++) if (k_kick_bone[i] >= 23) ok = 0;   /* DOA3's skeleton rows (SKEL_STRIDE / 0x40) */
    for (i = 0; i < N_REFL; i++) if (k_refl_obj[i] >= 0x280u) ok = 0;   /* a slot's 0xA00-byte object table */
    return ok;
}

/* ── per-frame state (2U's 0xE33C68.. / 0xE34780..) ───────────────────── */
static float s_fade[31];            /* scenery fade alphas (0x748014, stride 0x10) */
static float s_group[8];            /* group weights (0xE347A0..) */
static uint8_t s_group_on[8];       /* their targets (0xE34797..) */
static float s_prop_alpha[4];       /* Yozakura_FadePropAlpha (stride 0xC) */
static float s_inst2_shown;         /* 0xE33C78 */
static D2SMat s_inst_m[4];             /* 0xE33D70 */
static float s_river;               /* FLOAT_00E347CC: the river's blend */
static int s_river_on;              /* DAT_00E34788 */
static int s_first;                 /* the first frame on the stage: fades jump */

/* The render flags DOA2U sets at load and Init (SetXPRObjectRenderFlags,
 * d2s_fx_render_flags), all (1, 0): depth writes off, blended. Yozakura_
 * LoadSlot (0x1E5440) 0x6D, the petals on the ground; Yozakura_
 * InitFadePropObjects (0x1E43B0) the cherry trees' canopies, 0x74EE78 {7,
 * 8, 9, 0xA} and 0xB, 0xE, 0xF, 0x10. Until 2026-12-20 none was set: the
 * canopies' layers wrote depth and cut each other, as Koku An's window
 * shafts did. The same Init gives 0x74EE78's four, 0xB, 0xE and 0xF texture
 * type 16 on stage 1 (FUN_00286540(obj, 2, 0x10)): BLENDTEXTUREALPHAPM, the
 * second blossom layer (premultiplied, DXT4) laid over the first as it is.
 * Without it (until 2026-12-20) stage 1 kept type 4, BLENDTEXTUREALPHA,
 * which multiplied that layer by its alpha again: the blossoms came out
 * grey, see-through and too dim for the glow, where DOA2U's are pink-white
 * and the lit side blooms. */
static void render_flags_init(void)
{
    static const uint8_t k_obj[] = { 0x6D, 0x0B, 0x0E, 0x0F, 0x10 };
    const uint32_t *t = (const uint32_t *)doa2u_xbe_at(0x74EE78u, 16u);
    unsigned i;
    for (i = 0; i < sizeof k_obj; i++) d2s_fx_render_flags(d2s_obj_at(k_obj[i]), 1, 0);
    if (t) for (i = 0; i < 4; i++) if (t[i] < 0x280u) {
        d2s_fx_render_flags(d2s_obj_at(t[i]), 1, 0);
        d2s_fx_set_tex_type(d2s_obj_at(t[i]), 2, 0x10);
    }
    for (i = 1; i < 4; i++) d2s_fx_set_tex_type(d2s_obj_at(k_obj[i]), 2, 0x10);   /* 0xB, 0xE, 0xF */
}

static void state_reset(void)
{
    int i;
    for (i = 0; i < 31; i++) s_fade[i] = 1.0f;
    for (i = 0; i < 8; i++) { s_group[i] = 1.0f; s_group_on[i] = 1; }
    for (i = 0; i < 4; i++) s_prop_alpha[i] = 1.0f;
    s_inst2_shown = 1.0f;
    s_river = 0.0f;
    s_first = 1;
}

/* Yozakura_GetCutscenePhase (0x1E3C50): 3 in a fight (bit 0: the
 * camera-driven group fades run, bit 1: the occlusion fades run). */
static unsigned cutscene_phase(void) { return 3; }

static float approach(float v, int on, float step)
{
    v += on ? step : -step;
    return v < 0.0f ? 0.0f : v > 1.0f ? 1.0f : v;
}

/* The group weights part of Yozakura_UpdateVisibilityFades (0x1E54E0). */
static void update_groups(void)
{
    float step = s_first ? 1.0f : 0.02f, ez = d2s_eye[2];
    int i;
    /* DOA2U shows the river (0xE347CC) only while the eye is on its side
     * (0xE34788: eye z < -8) and its sphere (X_RIVER_SPHERE, stage space) is
     * in view or the camera looks down (pitch 0x301..0x4000), fading over 20
     * frames; otherwise the still 0xA9 stands in. The user's choice
     * (2026-12-12): the river always renders (0xA8, its reflection, its
     * surface 0xAA, the floating petals and the ripples). Restore
     * ez < -8.0f ? 2 : 0 and approach(s_river, on, 0.05f) with
     * on = s_river_on && (d2s_sphere_visible(...) || pitch) for DOA2U's rule. */
    (void)approach;
    s_river_on = 2;
    s_river = 1.0f;
    if (!(cutscene_phase() & 1)) {
        for (i = 0; i < 7; i++) { s_group_on[i] = 1; s_group[i] = 1.0f; }
        return;
    }
    if (ez >= -12.0f) {
        s_group_on[3] = 1; s_group_on[1] = 1; s_group_on[0] = 1;
        if (ez >= -6.0f) { s_group_on[2] = 0; s_group_on[4] = 0; s_group_on[5] = 0; }
        else {
            s_group_on[2] = 1; s_group_on[4] = 1; s_group_on[5] = 1;
            if (d2s_yaw < 0x6800u) s_group_on[3] = 0;
        }
    } else {
        s_group_on[0] = 0; s_group_on[1] = 0; s_group_on[2] = 1;
        s_group_on[3] = 0; s_group_on[4] = 1; s_group_on[5] = 1;
    }
    s_group_on[6] = 0;
    for (i = 0; i < 7; i++) s_group[i] = approach(s_group[i], s_group_on[i], step);
}

/* The occlusion part of Yozakura_UpdateVisibilityFades (0x1E54E0): the
 * dat's section 5 ("PVX", count 0x1F at +0x10, offsets at +0x14) holds 31
 * occluders ("VPL": +8 vertices {count, (x, y, z)...}, +0xC triangles
 * {count, (i0, i1, i2)...}, +0x10 bounding sphere), all relative to their
 * own start and in stage space; fade entry i (0x748010) is occluder i,
 * from 1 down to 0. An occluder fades out while it crosses the line from
 * the eye to a fighter (0x14B4D0: the sphere first, then segment against
 * triangle, 0x2E1C0) or comes within the near plane's reach of the eye
 * (0x14B5E0, point to triangle 0x2E640), and back in otherwise, 0.1 a
 * frame. (2U leaves out a fighter standing in the river.) */
static void sub3(const float *a, const float *b, float *o) { o[0] = a[0] - b[0]; o[1] = a[1] - b[1]; o[2] = a[2] - b[2]; }
static float dot3(const float *a, const float *b) { return a[0] * b[0] + a[1] * b[1] + a[2] * b[2]; }
static float dist3(const float *a, const float *b) { float d[3]; sub3(a, b, d); return sqrtf(dot3(d, d)); }
static void update_fades(void)
{
    uint32_t slot = MEM8(A_STAGE_BANK_INDEX), dat = MEM32(A_SLOT_DAT + slot * 12u), sec, i;
    float rate = s_first ? 1.0f : 0.1f, fp[2][3];
    int p;
    if (!dat || memcmp((const void *)XBOX_PTR(dat), "LNK", 4) || MEM32(dat + 8) < 6) return;
    sec = dat + MEM32(dat + 0x10 + 5 * 4);
    for (p = 0; p < 2; p++) memcpy(fp[p], (const void *)XBOX_PTR(D2S_PLAYERS + (uint32_t)p * 0x68u + 4u), 12);
    if (d2s_test()) {
        static int s_n;
        if (s_n++ % 600 == 0) {
            float c[3], cl[3];
            uint32_t occ = sec + MEM32(sec + 0x14);
            memcpy(cl, (const void *)XBOX_PTR(occ + 0x10), 12);
            d2s_to_world(&s_stage, cl, c);
            fprintf(stderr, "[YOZAKURA] fades: section %08X count %u, occluder 0 at %.1f %.1f %.1f, eye %.1f %.1f %.1f, "
                    "P1 %.2f %.2f %.2f P2 %.2f %.2f %.2f, near %.2f\n", sec, MEM32(sec + 0x10), c[0], c[1], c[2],
                    d2s_eye[0], d2s_eye[1], d2s_eye[2], fp[0][0], fp[0][1], fp[0][2], fp[1][0], fp[1][1], fp[1][2], d2s_near_r);
            fflush(stderr);
        }
    }
    if (MEM32(sec + 0x10) != 31u) return;
    for (i = 0; i < 31; i++) {
        uint32_t occ = sec + MEM32(sec + 0x14 + i * 4u);
        int vis;
        if (!(cutscene_phase() & 2) || (d2s_dbg() & DBG_NOFADES)) continue;
        vis = d2s_occluder_clear(occ, &s_stage, fp, NULL);
        s_fade[i] = approach(s_fade[i], vis, rate);
    }
    if (d2s_test()) {   /* testing: which occluders are faded, on a change */
        static uint32_t s_last = 0;
        static int s_lines;
        uint32_t m = 0;
        for (i = 0; i < 31; i++) if (s_fade[i] < 0.5f) m |= 1u << i;
        if (m != s_last && s_lines < 60) {
            s_lines++;
            fprintf(stderr, "[YOZAKURA] faded occluders %08X (eye %.1f %.1f %.1f, near %.2f, P1 %.1f %.1f %.1f)\n", m,
                    d2s_eye[0], d2s_eye[1], d2s_eye[2], d2s_near_r, fp[0][0], fp[0][1], fp[0][2]);
            fflush(stderr);
        }
        s_last = m;
    }
}

/* Yozakura_UpdateFadePropAlphas (0x1E5030) and _UpdateFadePropInstances
 * (0x1E66E0): the instance matrices and their weights (groups 4-7). */
static void update_props(void)
{
    float step = s_first ? 1.0f : 0.1f;
    int i;
    /* Yozakura_FadePropAlpha[0..3] (0xE33C60, stride 0xC): instances 0/1
     * follow scenery fades 2*4 / 1*3, 2 hides behind the camera, 3 ramps */
    s_prop_alpha[0] = s_fade[2] * s_fade[4];
    s_prop_alpha[1] = s_fade[1] * s_fade[3];
    s_inst2_shown = (d2s_eye[0] < -13.0f && d2s_eye[2] < -24.0f) ? 0.0f : 1.0f;
    s_prop_alpha[2] = s_inst2_shown;
    s_prop_alpha[3] = approach(s_prop_alpha[3], d2s_eye[0] >= -12.0f, 0.1f);
    for (i = 0; i < 4; i++) {
        int shown = 1;
        d2s_w = s_stage;
        d2s_w_translate(k_inst[i].x, k_inst[i].y, k_inst[i].z);
        d2s_w_rot_z((uint32_t)k_inst[i].rz);
        d2s_w_rot_y((uint32_t)k_inst[i].ry);
        d2s_w_rot_x((uint32_t)k_inst[i].rx);
        s_inst_m[i] = d2s_w;
        if (cutscene_phase() & 1) {
            float dx = k_inst[i].x - d2s_eye[0], dz = k_inst[i].z - d2s_eye[2];
            if (sqrtf(dx * dx + dz * dz) < 6.0f && d2s_eye[1] > 3.3f) shown = 0;
        }
        s_group[4 + i] = approach(s_group[4 + i], shown, step);
    }
}

/* Yozakura_DrawFadeProps (0x1E44B0), in a fight: per instance its base
 * (0x34; instance 2 only while shown) and its top (0x12), faded by the
 * instance's alpha; then 0x9B with instance 0's. */
static void draw_fade_props(void)
{
    int i;
    d2s_set_blend(0x302, 0x303);
    for (i = 0; i < 4; i++) {
        d2s_w = s_inst_m[i];
        if (i != 2 || s_inst2_shown == 1.0f) d2s_draw_opaque(0x34);
        if (s_prop_alpha[i] == 1.0f) d2s_draw_opaque(0x12);
        else d2s_draw_alpha(0x12, s_prop_alpha[i]);
    }
    d2s_w = s_stage;
    if (s_prop_alpha[0] == 1.0f) d2s_draw_opaque(0x9B);
    else d2s_draw_alpha(0x9B, s_prop_alpha[0]);
}

/* Yozakura_DrawFadePropsLit (0x1E4660): each instance under its own 4
 * lights (X_PROP_LIGHTS, 4 sets of 4 lights of 20 dwords), drawn through
 * DOA3's light descs (0x9B3048, 0x58 bytes each: ApplyActiveLight is
 * 0xBBF20, CommitLights 0x180060). */
#define A_LIGHT_DESCS D2S_VA(0x9B3048u)
static void apply_lights(const uint32_t *src)
{
    static const uint8_t to[20] = { 0, 2, 3, 4, 6, 7, 8, 9, 10, 11, 12, 13, 14, 15, 16, 17, 18, 19, 20, 21 };
    int i, k;
    for (i = 0; i < 4; i++) {
        for (k = 0; k < 20; k++) MEM32(A_LIGHT_DESCS + i * 0x58u + to[k] * 4u) = src[i * 20 + k];
        PUSH32(esp, (uint32_t)i); PUSH32(esp, 0); sub_000BBF20(); esp += 4;
    }
    PUSH32(esp, 0); sub_00180060();
}
static void draw_fade_props_lit(void)
{
    static uint8_t saved[4 * 0x58];
    int i, k;
    memcpy(saved, (const void *)XBOX_PTR(A_LIGHT_DESCS), sizeof saved);
    d2s_set_blend(0x302, 0x303);
    if (d2s_test()) {   /* testing: the lit fade props' alphas when they change */
        static float s_last[4] = { -1.0f, -1.0f, -1.0f, -1.0f };
        float a[4];
        for (i = 0; i < 4; i++) a[i] = s_group[4 + i] * s_prop_alpha[i];
        if (memcmp(a, s_last, sizeof a)) {
            memcpy(s_last, a, sizeof a);
            fprintf(stderr, "[YOZAKURA] lit fade props: alpha %.2f %.2f %.2f %.2f (eye %.1f %.1f %.1f)\n",
                    a[0], a[1], a[2], a[3], d2s_eye[0], d2s_eye[1], d2s_eye[2]);
            fflush(stderr);
        }
    }
    for (i = 0; i < 4; i++) {
        float a = s_group[4 + i] * s_prop_alpha[i];
        apply_lights(k_yoz_prop_lights[i]);
        d2s_w = s_inst_m[i];
        if (a == 0.0f) continue;
        if (a == 1.0f) { d2s_draw_opaque(0x0B); d2s_draw_opaque(0x0E); d2s_draw_opaque(0x0F); d2s_draw_opaque(k_inst_lit_obj[i]); }
        else { d2s_draw_alpha(0x0B, a); d2s_draw_alpha(0x0E, a); d2s_draw_alpha(0x0F, a); d2s_draw_alpha(k_inst_lit_obj[i], a); }
    }
    memcpy((void *)XBOX_PTR(A_LIGHT_DESCS), saved, sizeof saved);
    for (k = 0; k < 4; k++) { PUSH32(esp, (uint32_t)k); PUSH32(esp, 0); sub_000BBF20(); esp += 4; }
    PUSH32(esp, 0); sub_00180060();
}

/* Yozakura_DrawSceneryObjects (0x1E5B40). */
static void draw_scenery(void)
{
    int i;
    uint32_t stencil;
    d2s_w = s_stage;
    if (!(d2s_dbg() & DBG_BG8)) {
        d2s_set_rs(0x40354, 0x207);   /* DEPTH_FUNC ALWAYS */
        for (i = 0; i < 8; i++) d2s_draw_opaque(k_bg8[i]);
        d2s_set_rs(0x40354, 0x203);   /* LEQUAL, DOA3's */
    }
    d2s_w = s_stage;
    if (!(d2s_dbg() & DBG_SCENERY)) for (i = 0; i < N_SCENERY; i++) {
        uint16_t f = k_scenery[i][1];
        float a = f == 0xFF ? 1.0f : s_fade[f];
        if (a < 1.0f) d2s_draw_alpha(k_scenery[i][0], a);
        else d2s_draw_opaque(k_scenery[i][0]);
    }
    if (!(d2s_dbg() & DBG_PROPS)) draw_fade_props();
    /* the far scenery takes no shadows: no stencil (2U also sets its ref 0) */
    stencil = MEM32(A_RS_STENCILENABLE);
    d2s_set_stencil_enable(0);
    d2s_w = s_stage;
    if (!(d2s_dbg() & DBG_FAR)) for (i = 0; i < N_FAR; i++) d2s_draw_opaque(k_far[i]);
    if (!(d2s_dbg() & DBG_LIT)) draw_fade_props_lit();
    /* the river: 0xA9 still, or 0xA8 (the rippling surface) blended in */
    d2s_w = s_stage;
    d2s_w_translate(0.0f, -0.5f, 0.0f);
    if (d2s_dbg() & DBG_RIVER) ;
    else if (s_river <= 0.0f) d2s_draw_opaque(0xA9);
    else d2s_draw_ex(0xA8, 0x100, s_river);
    d2s_set_stencil_enable(stencil);
}

/* ── wind (DOA2.xbe 0x26B130 / 0x26B810, Yozakura's block X_WIND) ─────── */
/* 2U's stage wind: a strength from two waves plus a bias, along a
 * direction whose elevation and azimuth swing in triangles; each frame's
 * vector goes into a 64-entry ring (0xE5AA40). Yozakura_UpdateTrailChain
 * (0x1E4280) then copies its chain's root into all its entries before
 * setting the root to the ring's newest vector (X and Z times 1.2), so the
 * falling petals read the previous frame's root whatever their band. The
 * gust timers (+0x2A..+0x30) are 0 for Yozakura: it always blows. */
static struct { int a_t, a_period, b_t, el_t, az_t; float a_amp, root[3], used[3]; } s_wind;

static uint32_t s_rng = 0x2D5A1F3u;
static int rnd(void) { s_rng = s_rng * 1103515245u + 12345u; return (int)((s_rng >> 16) & 0x7FFFu); }   /* Core::Math::Random */
static float rndf(void) { return (float)rnd() * (1.0f / 32768.0f); }
static float sin16(int a) { float s, c; d2s_sincos16((uint32_t)a, &s, &c); return s; }
static float cos16(int a) { float s, c; d2s_sincos16((uint32_t)a, &s, &c); return c; }
/* 0x26B360 type 1: a hump from 0 to amp and back over the period */
static float wind_hump(float amp, int t, int period) { return (cos16((0x10000 / period) * t + 0x8000) + 1.0f) * amp * 0.5f; }
/* 0x26B530: a triangle from -amp/2 to amp/2 and back */
static int wind_tri(int amp, int t, int period)
{
    int half = period / 2;
    if (!half) return 0;
    if (t >= half) t = period - t - 1;
    return (int)(((float)t / (float)half - 0.5f) * (float)amp);
}
static void wind_reset(void)
{
    memset(&s_wind, 0, sizeof s_wind);
    s_wind.a_period = k_wind.a_period + rnd() % k_wind.a_period_rand;
    s_wind.a_amp = rndf() * k_wind.a_amp_rand + k_wind.a_amp;
}
static void wind_step(void)
{
    float s = wind_hump(s_wind.a_amp, s_wind.a_t, s_wind.a_period) + wind_hump(k_wind.b_amp, s_wind.b_t, k_wind.b_period) + k_wind.bias;
    int el, az;
    if (s < 0.0f) s = 0.0f;
    if (++s_wind.a_t >= s_wind.a_period) {
        s_wind.a_t = 0;
        s_wind.a_period = k_wind.a_period + rnd() % k_wind.a_period_rand;
        s_wind.a_amp = rndf() * k_wind.a_amp_rand + k_wind.a_amp;
    }
    if (++s_wind.b_t >= k_wind.b_period) s_wind.b_t = 0;
    el = wind_tri(k_wind.el_amp, s_wind.el_t, k_wind.el_period) + k_wind.el0;
    az = wind_tri(k_wind.az_amp, s_wind.az_t, k_wind.az_period) + k_wind.az0;
    if (++s_wind.el_t >= k_wind.el_period) s_wind.el_t = 0;
    if (++s_wind.az_t >= k_wind.az_period) s_wind.az_t = 0;
    /* the trail chain: the entries take the old root, the root the new vector */
    memcpy(s_wind.used, s_wind.root, sizeof s_wind.used);
    s_wind.root[0] = sin16(az) * cos16(el) * s * 1.2f;
    s_wind.root[1] = sin16(el) * s;
    s_wind.root[2] = cos16(az) * cos16(el) * s * 1.2f;
}

/* ── the effects list ─────────────────────────────────────────────────── */
/* Petals are hundreds of objects a frame and DOA3's render list holds about
 * 760 (0xAD8A78..0xB58A78, 0x2B0 bytes an object), so they are queued by
 * DrawStageObject into a list of their own (its write pointer 0xB58A78
 * pointed there for the while) and run by the list executor right after
 * the frame's opaque list (recomp_manual.c, 0x180730): after the stage and
 * the fighters, as 2U's FlushRenderQueue effect slots run. */
#define A_LIST_END     D2S_VA(0xB58A78u)   /* the opaque list's write pointer */
#define FX_OBJ_ROOM    0x400u      /* an object header (0x290) and its commands */
static uint32_t s_fx_end, s_fx_saved;
static int fx_begin(void)
{
    if (!s_fx_list || (d2s_dbg() & DBG_FX)) return 0;
    s_fx_end = s_fx_list;
    s_fx_saved = MEM32(A_LIST_END);
    MEM32(A_LIST_END) = s_fx_end;
    return 1;
}
static int fx_room(void) { return MEM32(A_LIST_END) + FX_OBJ_ROOM <= s_fx_list + FX_LIST_SIZE; }
/* The next object DrawStageObject takes has a new serial (0xAD38F0), so
 * it starts a header of its own in the opaque list again. */
static void fx_end(void)
{
    s_fx_end = MEM32(A_LIST_END);
    MEM32(A_LIST_END) = s_fx_saved;
}
/* ── the river's reflection ───────────────────────────────────────────── */
/* DOA2U (Yozakura_DrawSurfaceSim 0x1E69F0, run by the effect slot 0x1E6F60
 * between the ground and the river's surface 0xAA; its block: object 0xC4,
 * h = -6, clear alpha river * 0.5, x = z = 0, callbacks 0x1E4A00 / 0x1E6970
 * / 0x1E69B0, flags 0: no fighters, mode 0) runs 0x278720: the target
 * cleared (colour 0, alpha the clear alpha, z, stencil 0xFF), colour
 * writes RGB only (the alpha stays the clear's: the water's blend), the
 * camera mirrored about y = -6 (LookAt from the mirrored eye to the
 * mirrored target, the roll negated), the scene (0x1E4A00: the 23 objects
 * of X_REFL_OBJS under the stage's lights, at stage space * Scale(1, 0.9,
 * 1)), the frame's target and view back, then the water 0xC4 at T(0, -6,
 * 0) with DOA2U's water shader (0x7AF0D8 / 0x7AF0F0, from the player's
 * DOA2.xbe: DOA3's 0x299F40 is another program, 25 instructions to its
 * 30) and the target on stage 0. The port runs that through d2s_mirror.c
 * (the rule for every 2U stage's reflections: guide 14). Before
 * 2026-12-08 it ran DOA3's water pass 0xE31E0, which mirrors the world
 * under the real view instead. */
#define X_WATER_DECL   0x7AF0D8u   /* 20 bytes (stream 0: v0, v2, v9) */
#define X_WATER_PROG   0x7AF0F0u
#define REFL_H         (-6.0f)
static D2SMirror s_mir;
static uint32_t s_refl_vsh;
static int s_refl_ready = -1;

static int refl_setup(void)
{
    if (s_refl_ready >= 0) return s_refl_ready;
    s_refl_ready = 0;
    if (!s_mir.hdr || !s_refl_list) return 0;
    s_refl_vsh = d2s_vsh_create(X_WATER_DECL, 20u, X_WATER_PROG);
    fprintf(stderr, "[YOZAKURA] river reflection: target %08X, water shader %08X\n", s_mir.hdr, s_refl_vsh);
    fflush(stderr);
    if (!s_refl_vsh) return 0;
    s_refl_ready = 1;
    return 1;
}

/* 0x1E4A00, the scene: through a render list of its own run there and then
 * (as the effects', fx_begin) */
static void refl_scene(void)
{
    uint32_t saved_end, end;
    int i, k;
    apply_lights(d2s_tables(D2S_YOZAKURA)->lights);
    d2s_set_blend(0x302, 0x303);
    saved_end = MEM32(A_LIST_END);
    MEM32(A_LIST_END) = s_refl_list;
    for (i = 0; i < N_REFL; i++) {
        if (MEM32(A_LIST_END) + FX_OBJ_ROOM > s_refl_list + REFL_LIST_SIZE) break;
        d2s_w = s_stage;
        for (k = 0; k < 4; k++) d2s_w.m[4 + k] *= 0.9f;
        d2s_w_apply();
        d2s_draw_object(d2s_obj_at(k_refl_obj[i]), 1.0f);
    }
    end = MEM32(A_LIST_END);
    MEM32(A_LIST_END) = saved_end;
    if (end != s_refl_list) {
        PUSH32(esp, end);
        eax = s_refl_list;
        PUSH32(esp, 0); sub_00180730_gen();
        esp += 4;
    }
}

static void river_reflect(void)
{
    uint32_t water;
    float a;
    D2SMat w;
    if (!(s_river > 0.0f) || (d2s_dbg() & DBG_NOREFL) || !d2s_objs || !refl_setup()) return;
    water = d2s_obj_at(0xC4);
    if (!water) return;
    a = s_river * 0.5f * 255.0f;
    d2s_mirror_begin(&s_mir, REFL_H, (uint32_t)(a < 0 ? 0 : a > 255 ? 255 : (int)a) << 24, D2S_MIRROR_WATER);
    if (s_mir.on) refl_scene();
    d2s_mirror_end(&s_mir);
    w = d2s_world;
    d2s_w = w; d2s_w_translate(0.0f, REFL_H, 0.0f); w = d2s_w;
    d2s_mirror_water(&s_mir, s_refl_vsh, water, &w);
}

/* Extra effect slot 5 (0x1E6FF0 -> 0x1E6C90): the glow, once the scene is
 * down. DOA2U's post-effect pass (0x2761C0 {3, 3, 0.1, 0.8}, 0x276830):
 * the frame's bright parts (over 0.6: max(0, 2 * (c - 0.1) - 1)) at a third
 * of its size, blurred down and across, added back twice 0.8 (its
 * cutscene 0x1A dims or skips it; the port has no cutscenes). The host
 * runs it (d3d8_post_glow.c), asked for in the push buffer by NOP marker
 * 0xAE: threshold and TFACTOR as the NV2A has them, 8 bits each. */
static void glow(void)
{
    if (d2s_dbg() & DBG_NOGLOW) return;
    d2s_set_rs(0x40100, 0xAE000000u | (204u << 8) | 26u);   /* 0.8, 0.1 */
}

void yoz_fx_flush(void)
{
    uint32_t end = s_fx_end;
    s_fx_end = s_fx_list;
    /* only in a frame Yozakura was drawn in: the stage bank keeps its id
     * after the fight, through the menus that follow */
    if (!yoz_current() || !(d2s_drawn == D2S_YOZAKURA + 1)) return;
    if (s_fx_list && end && end != s_fx_list) {
        PUSH32(esp, end);
        eax = s_fx_list;
        PUSH32(esp, 0); sub_00180730_gen();
        esp += 4;
    }
    glow();
}

/* ── falling petals (0x1E7000, 0x1E3CD0, 0x1E5D20, 0x1E5E50) ──────────── */
/* 7 groups (X_PETAL_GROUPS, 0x1C bytes each): origin, spread, X / Z drift and a
 * count; groups 2, 4 and 5 fall into the river (a floating petal where one
 * lands below -4.8), the others start over below 0.5. Group g's petals are
 * drawn at the group's weight (0xE347A0 + 4g: the visibility pass's
 * camera groups, 4..6 shared with the fade-prop instances as in 2U). */
typedef struct { float o[3], p[3], v[3], fall, wf; uint16_t rx, ry, sx, sy; uint8_t g; } Petal;
static Petal s_pet[PETALS];
static int s_pet_start[8];
/* the river's floating petals (0x1E4AB0 / 0x1E4B80, 32 of them) */
typedef struct { float p[3], vx; int life; uint16_t ry, spin; } Floater;
static Floater s_float[32];

static void petal_respawn(Petal *q)
{
    q->p[0] = (rndf() - 0.5f) + q->o[0];
    q->p[1] = rndf() * 2.0f + q->o[1];
    q->p[2] = (rndf() - 0.5f) + q->o[2];
    q->v[0] = rndf() * k_pgroup[q->g].vx;
    q->v[1] = 0.0f;
    q->v[2] = rndf() * k_pgroup[q->g].vz;
    q->fall = (rndf() * 0.6f + 0.4f) * -0.015f;
    q->wf = rndf() * 0.9f + 0.1f;
    q->rx = (uint16_t)(rnd() << 1); q->ry = (uint16_t)(rnd() << 1);
    q->sx = (uint16_t)(rnd() & 0x7FF); q->sy = (uint16_t)(rnd() & 0x7FF);
}
static void floater_spawn(float x, float z, uint16_t ry)
{
    int i;
    for (i = 0; i < 32; i++) if (s_float[i].life <= 0) {
        Floater *f = &s_float[i];
        f->p[0] = x; f->p[1] = -5.8f; f->p[2] = z;
        f->vx = -0.004f - rndf() * 0.002f;
        f->ry = ry; f->spin = (uint16_t)(rnd() & 0xFF);
        f->life = 1;
        return;
    }
}
static void petals_step(void)
{
    int g, i;
    for (g = 0; g < 7; g++) {
        if (s_group[g] == 0.0f) continue;
        for (i = s_pet_start[g]; i < s_pet_start[g + 1]; i++) {
            Petal *q = &s_pet[i];
            q->p[0] += q->wf * s_wind.used[0] + q->v[0];
            q->p[1] += q->fall + q->v[1];
            q->p[2] += q->wf * s_wind.used[2] + q->v[2];
            q->rx = (uint16_t)(q->rx + q->sx); q->ry = (uint16_t)(q->ry + q->sy);
            if (!k_pgroup[g].river) { if (q->p[1] < 0.5f) petal_respawn(q); }
            else if (q->p[1] < -4.8f) { floater_spawn(q->p[0], q->p[2], q->ry); petal_respawn(q); }
        }
    }
}
static void petals_reset(void)
{
    int g, i, n = 0;
    for (g = 0; g < 7; g++) {
        s_pet_start[g] = n;
        for (i = 0; i < k_pgroup[g].count; i++, n++) {
            Petal *q = &s_pet[n];
            q->g = (uint8_t)g;
            q->o[0] = (rndf() - 0.5f) * k_pgroup[g].spread + k_pgroup[g].o[0];
            q->o[1] = (rndf() - 0.5f) * 2.0f + k_pgroup[g].o[1];
            q->o[2] = (rndf() - 0.5f) * k_pgroup[g].spread + k_pgroup[g].o[2];
            petal_respawn(q);
        }
    }
    s_pet_start[7] = n;
    memset(s_float, 0, sizeof s_float);
    wind_reset();
    for (i = 0; i < 120; i++) petals_step();
}
static void floaters_step(void)
{
    int i;
    for (i = 0; i < 32; i++) {
        Floater *f = &s_float[i];
        if (f->life <= 0) continue;
        f->ry = (uint16_t)(f->ry + f->spin);
        f->p[0] += f->vx;
        if (++f->life > 3000) f->life = -1;
    }
}
/* ── petals kicked up from the ground (0x1E3E60, 0x1E3F70, 0x1E6500,
 * 0x1E5FA0, 0x1E6370, 0x1E41E0) ─────────────────────────────────────────── */
/* Six bones a fighter (X_KICK_BONES; DOA2U's first 15 bone
 * ids are DOA3's, as the costume converter has it) keep a 10-frame history
 * of their world position and how far each moved over the 9 frames before.
 * A bone low over the ground (under its height + 0.5) that moved more than
 * 0.8 kicks up 2 petals around it (object 0x70; a pool of 128): thrown
 * along the bone's motion, they spin, fall and settle flat on the ground,
 * where they stay until out of view. DOA3's bones are the skeleton
 * matrices its shadow pass reads (0x51330): 0x590850 + 0x5C0 a fighter,
 * 0x40 a bone, the position in the last row; a fighter is shown while
 * byte +0x52 of its Player record is set. */
#define A_SKELETONS D2S_VA(0x590850u)
#define SKEL_STRIDE 0x5C0u
typedef struct { float p[3], v[3], grav, damp; uint16_t rx, ry, sx, sy; int life; } GPetal;
static GPetal s_gp[128];
static struct { float p[4]; } s_bh[2][6][10];   /* x, y, z, moved */
static int s_bh_at;
static void bones_reset(void)
{
    int f, j, k;
    s_bh_at = 0;
    for (f = 0; f < 2; f++)
        for (j = 0; j < 6; j++) {
            float b[3];
            d2s_bone_pos(f, k_kick_bone[j], b);
            for (k = 0; k < 10; k++) memcpy(s_bh[f][j][k].p, b, 12);
        }
}
static void bones_record(void)
{
    int f, j;
    if (++s_bh_at > 9) s_bh_at = 0;
    for (f = 0; f < 2; f++)
        for (j = 0; j < 6; j++) {
            float *e = s_bh[f][j][s_bh_at].p;
            d2s_bone_pos(f, k_kick_bone[j], e);
            if (d2s_fighter_shown(f)) e[3] = dist3(e, s_bh[f][j][(s_bh_at + 1) % 10].p);
        }
}
static void gpetals_clear(void)
{
    int i;
    for (i = 0; i < 128; i++) s_gp[i].life = -1;
}
static float clampf(float v, float lim) { return v > lim ? lim : v < -lim ? -lim : v; }
static void gpetals_spawn(int k, const float *pos, float *vel)
{
    float r = k_kick_r[k];
    int i, n = 0;
    for (i = 0; i < 128; i++) {
        GPetal *q = &s_gp[i];
        float d[3], len, f;
        if (q->life >= 1) continue;
        q->p[0] = (rndf() - 0.5f) * 0.7f + pos[0];
        q->p[2] = (rndf() - 0.5f) * 0.7f + pos[2];
        q->p[1] = d2s_ground_height(q->p[0], q->p[2]) - 1.0f;
        q->rx = 0;
        q->ry = (uint16_t)(rnd() << 1);
        d[0] = q->p[0] - pos[0]; d[1] = 0.0f; d[2] = q->p[2] - pos[2];
        len = sqrtf(d[0] * d[0] + d[2] * d[2]);
        if (len > 0.0f) { f = 1.0f / (len * 15.0f); d[0] *= f; d[2] *= f; }
        if (vel[1] < 0.0f) vel[1] = -vel[1];
        f = (r - (len < r ? len : r)) / r;
        q->v[0] = (vel[0] + d[0]) * f;
        q->v[1] = vel[1] * f * 2.0f;
        q->v[2] = (vel[2] + d[2]) * f;
        if (rnd() % 10 == 0) {
            q->v[0] = clampf(q->v[0], 0.12f); q->v[2] = clampf(q->v[2], 0.12f);
            if (q->v[1] > 0.06f) q->v[1] = 0.06f;
        } else {
            q->v[0] = clampf(q->v[0], 0.08f); q->v[2] = clampf(q->v[2], 0.08f);
            if (q->v[1] > 0.025f) q->v[1] = 0.025f;
        }
        q->grav = (rndf() * 0.7f + 0.3f) * -0.00035f;
        q->damp = rndf() * 0.05f + 0.9f;
        if (rnd() % 20 == 0) { q->sx = (uint16_t)(rnd() % 0x7FF + 0x600); q->sy = (uint16_t)(rnd() % 0x7FF + 0x600); }
        else { q->sx = (uint16_t)(rnd() % 0x7FF); q->sy = (uint16_t)(rnd() % 0x7FF); }
        q->life = rnd() % 3 - (int)((1.0f - f) * -2.0f) + 6000;
        if (++n > 1) return;
    }
}
static void gpetals_kick(void)
{
    int f, j;
    for (f = 0; f < 2; f++) {
        if (!d2s_fighter_shown(f)) continue;
        for (j = 0; j < 6; j++) {
            const float *c = s_bh[f][j][s_bh_at].p, *o = s_bh[f][j][(s_bh_at + 1) % 10].p;
            float v[3], pos[3];
            if (!(c[1] < d2s_ground_height(c[0], c[2]) + 0.5f && c[3] > 0.8f)) continue;
            v[0] = clampf(c[0] - o[0], 0.05f);
            v[1] = c[1] - o[1];
            if (v[1] > 0.0f) { if (v[1] > 0.05f) v[1] = 0.05f; }
            else if (v[1] > -0.075f) v[1] = -0.075f;
            v[1] *= k_kick_vy[j];
            v[2] = clampf(c[2] - o[2], 0.05f);
            memcpy(pos, c, 12);
            gpetals_spawn(j, pos, v);
        }
    }
}
static void gpetals_step(void)
{
    int i;
    for (i = 0; i < 128; i++) {
        GPetal *q = &s_gp[i];
        float g, w[3];
        if (q->life < 0) continue;
        if (q->life == 7) {   /* settled: stays while in view */
            d2s_to_world(&s_stage, q->p, w);
            if (!d2s_sphere_visible(w, 0.1f)) q->life = -1;
            continue;
        }
        if (q->life >= 6000) { q->life--; continue; }
        q->p[0] += q->v[0]; q->p[1] += q->v[1]; q->p[2] += q->v[2];
        g = d2s_ground_height(q->p[0], q->p[2]) - 0.98f;
        q->v[1] += q->grav;
        if (q->v[1] > 0.0f) q->v[1] *= q->damp;
        q->v[0] *= q->damp; q->v[2] *= q->damp;
        if (g <= q->p[1]) { q->rx = (uint16_t)(q->rx + q->sx); q->ry = (uint16_t)(q->ry + q->sy); }
        else {
            q->p[1] = g;
            q->rx = (q->rx > 0x4000u && q->rx <= 0xBFFFu) ? 0x8000u : 0u;
            q->life = 7;
        }
    }
}
static void draw_gpetals(void)
{
    int i;
    d2s_set_blend(0x302, 0x303);
    for (i = 0; i < 128 && fx_room(); i++) {
        const GPetal *q = &s_gp[i];
        if (q->life <= 0) continue;
        d2s_w = s_stage;
        d2s_w_translate(q->p[0], q->p[1], q->p[2]);
        d2s_w_rot_y(q->ry);
        d2s_w_rot_x(q->rx);
        d2s_draw_alpha(0x70, 1.0f);
    }
}

/* ── the stage props: the two cherry trees ───────────────────────────────
 * DOA2U's stages declare props through an interface (0x6E3480 by stage:
 * count, collider, inactive, impact); DOA3 kept the system as per-stage
 * switches (0xE8DC0, 0xE8E60, 0xE8F60, 0xE8FD0), which Forest's 0x30 trees
 * use. Yozakura's (0x74EF7C) are the two trunks: upright cylinders (DOA3's
 * collider: base x, ground height, z, radii +0x10 / +0x18, height +0x14).
 * DOA3's fighter code does the rest as for Forest: the trunks block, can be
 * thrown and slammed into (the prop index at 0x9B2458, DOA2U's 0xDF38DC),
 * and a slam calls the impact, which starts that tree's blossom shower
 * (Yozakura_OnPropImpact 0x1E6B60): 128 blossoms (0x1E5100) in a disc of 3
 * around the trunk, 3.5-5 up, drifting with petal group 1 or 2's wind,
 * spinning down (0x1E6B80) and settling flat; once all are down they fade
 * out at 0.005 a frame (Yozakura_UpdateAndDraw 0x1E7350), drawn as the
 * kicked-up petals (0x1E52D0: object 0x70). */
typedef struct { float p[3], v[3], g; uint16_t rx, ry, sx, sy; int on; } Blossom;
static Blossom s_bl[128];
static int s_bl_state = -1, s_bl_tree;   /* -1 none, 0 start, 1 falling, 2 fading */
static float s_bl_alpha;
static int yoz_prop_count(void) { return k_tree[0][3] > 0.0f ? 2 : -1; }
static int yoz_prop_collider(unsigned i, uint32_t out)
{
    float x, z;
    if (i >= 2) return 0;
    x = k_tree[i][0]; z = k_tree[i][2];
    MEMF(out + 0x00) = x;
    MEMF(out + 0x04) = d2s_ground_height(x, z);
    MEMF(out + 0x08) = z;
    MEMF(out + 0x10) = k_tree[i][3];
    MEMF(out + 0x14) = k_tree[i][1];
    MEMF(out + 0x18) = k_tree[i][3];
    return 1;
}
static void yoz_prop_impact(unsigned i, unsigned f)
{
    if (i < 2) { s_bl_tree = (int)i; s_bl_state = 0; }
    {   static unsigned s_n;
        if (s_n++ < 32) {
            fprintf(stderr, "[YOZAKURA] prop %u hit (fighter %u): blossom shower\n", i, f);
            fflush(stderr);
        }
    }
}
const D2SProps yoz_props = { yoz_prop_count, yoz_prop_collider, NULL, yoz_prop_impact };
static void blossoms_start(void)
{
    const int t = s_bl_tree, g = t ? 2 : 1;
    int i;
    for (i = 0; i < 128; i++) {
        Blossom *q = &s_bl[i];
        int a = rnd() << 1;
        float d = rndf() * 3.0f;
        q->p[0] = cos16(a) * d + k_tree[t][0];
        q->p[1] = rndf() * 1.5f + 3.5f;
        d = rndf() * 3.0f;
        q->p[2] = sin16(a) * d + k_tree[t][2];
        q->v[0] = rndf() * k_pgroup[g].vx * 0.5f;
        q->v[1] = rndf() * -0.001f - 0.005f;
        q->v[2] = rndf() * k_pgroup[g].vz * 0.5f;
        q->g = (rndf() * 0.7f + 0.3f) * -0.0001f;
        q->rx = (uint16_t)(rnd() << 1);
        q->ry = (uint16_t)(rnd() << 1);
        q->sx = (uint16_t)(rnd() % 0xFFF);
        q->sy = (uint16_t)(rnd() % 0xFFF);
        q->on = 1;
    }
    s_bl_state = 1;
    s_bl_alpha = 1.0f;
    if (d2s_test()) {
        fprintf(stderr, "[YOZAKURA] blossom shower from tree %d (%.2f, %.2f): first at %.2f %.2f %.2f v %.4f %.4f %.4f\n", t,
                k_tree[t][0], k_tree[t][2], s_bl[0].p[0], s_bl[0].p[1], s_bl[0].p[2], s_bl[0].v[0], s_bl[0].v[1], s_bl[0].v[2]);
        fflush(stderr);
    }
}
static void blossoms_step(void)
{
    int i, any = 0;
    for (i = 0; i < 128; i++) {
        Blossom *q = &s_bl[i];
        float gh;
        if (!q->on) continue;
        any = 1;
        q->p[1] += q->v[1];
        q->p[0] += q->v[0];
        q->p[2] += q->v[2];
        q->v[1] += q->g;
        gh = d2s_ground_height(q->p[0], q->p[2]) - 0.98f;
        if (gh <= q->p[1]) { q->rx = (uint16_t)(q->rx + q->sx); q->ry = (uint16_t)(q->ry + q->sy); }
        else {
            q->p[1] = gh;
            q->rx = (q->rx < 0x4001u || q->rx > 0xBFFFu) ? 0u : 0x8000u;
            q->on = 0;
        }
    }
    if (!any) s_bl_state = 2;
}
/* 2026-12-22, the KO replay: DOA2U records no shower (its replay shows the
 * fight's last one going on), but the replayed hit must set it off as the
 * fight's did (STAGE_IMPORT_GUIDE rule 10), and the trunk impact is DOA3's
 * fight code's alone (0xE8FD0). The shower is the random state at its start
 * and its steps, so each record keeps {state, tree, that random state, the
 * steps, alpha} and a played record rebuilds it: started again from the
 * same random state and stepped on to the record's steps (a rewind or a jump
 * rebuilds it from its start). Bytes: 0 the state + 1, 1 the tree, 2-5 the
 * random state, 6-7 the steps, 8-11 alpha, 12 1 = written. */
static uint32_t s_bl_seed;   /* s_rng at the shower's start */
static unsigned s_bl_age;    /* its blossoms_step calls */
static struct { uint8_t b[D2S_REPLAY_BYTES]; int fed; } s_blrp;
static void blossoms_start_seeded(uint32_t seed, int keep_rng)
{
    uint32_t keep = s_rng;
    s_rng = s_bl_seed = seed;
    blossoms_start();
    if (keep_rng) s_rng = keep;   /* a replay's rebuild: the petals' draws stay as they were */
    s_bl_age = 0;
}
void yoz_replay(uint8_t *b, int play)
{
    if (!play) {
        memset(b, 0, D2S_REPLAY_BYTES);
        b[0] = (uint8_t)(s_bl_state + 1);
        b[1] = (uint8_t)s_bl_tree;
        memcpy(b + 2, &s_bl_seed, 4);
        b[6] = (uint8_t)s_bl_age; b[7] = (uint8_t)(s_bl_age >> 8);
        memcpy(b + 8, &s_bl_alpha, 4);
        b[12] = 1;
        return;
    }
    if (b[12]) { memcpy(s_blrp.b, b, D2S_REPLAY_BYTES); s_blrp.fed = 1; }
}
static void blossoms_replay(void)
{
    const uint8_t *b = s_blrp.b;
    int st = (int)b[0] - 1, tree = b[1] & 1;
    uint32_t seed;
    unsigned age = (unsigned)b[6] | (unsigned)b[7] << 8;
    memcpy(&seed, b + 2, 4);
    if (st <= 0) { s_bl_state = -1; return; }   /* none yet (0: its start is the next frame's) */
    if ((s_bl_state != 1 && s_bl_state != 2) || s_bl_tree != tree || s_bl_seed != seed || s_bl_age > age) {
        s_bl_tree = tree;
        blossoms_start_seeded(seed, 1);
    }
    while (s_bl_age < age && s_bl_state == 1) { blossoms_step(); s_bl_age++; }
    s_bl_state = st;
    memcpy(&s_bl_alpha, b + 8, 4);
}
static void blossoms_update(int live)
{
    /* DOA3_YOZTEST_SHOWER=1 (testing): a shower every 10 s, the trees in turn */
    static int s_test = -1;
    static unsigned s_t;
    if (d2s_replay()) {   /* the played record's shower (yoz_replay) */
        if (s_blrp.fed) blossoms_replay();
        return;
    }
    s_blrp.fed = 0;
    if (s_test < 0) { const char *v = getenv("DOA3_YOZTEST_SHOWER"); s_test = v && *v == '1' && d2s_test(); }
    if (s_test && live && ++s_t % 600 == 60) { s_bl_tree = (int)(s_t / 600 % 2); s_bl_state = 0; }
    if (s_bl_state == 0) blossoms_start_seeded(s_rng, 0);
    else if (s_bl_state == 1) { if (live) { blossoms_step(); s_bl_age++; } }
    else if (s_bl_state == 2 && live && s_bl_alpha > 0.0f && (s_bl_alpha -= 0.005f) < 0.0f) s_bl_state = -1;
}
static void draw_blossoms(void)
{
    int i;
    if (s_bl_state != 1 && s_bl_state != 2) return;
    d2s_set_blend(0x302, 0x303);
    for (i = 0; i < 128 && fx_room(); i++) {
        const Blossom *q = &s_bl[i];
        d2s_w = s_stage;
        d2s_w_translate(q->p[0], q->p[1], q->p[2]);
        d2s_w_rot_y(q->ry);
        d2s_w_rot_x(q->rx);
        d2s_draw_alpha(0x70, s_bl_alpha);
    }
}

/* 0x286620 (0.002, 0.0001, object 0xAA): the river's surface flows, its
 * texture coordinates moved on a frame. A registered object's stream k is
 * a D3D vertex buffer at +0x14 + 16k ({Common, Data, Lock}; DOA3's
 * 0x17E9A0 binds it), its count at +0x10 + 16k; the coordinates sit after
 * position and normal (stream 0, 0x20 a vertex) or position and colour
 * (stream 2, DOAU's 1, 0x18). The host checks vertex data before reusing a
 * cached mesh, so the change shows. */
static void scroll_uv(uint32_t o, float du, float dv)
{
    static const uint32_t uv_at[4] = { 0x18, 0, 0x10, 0 }, stride[4] = { 0x20, 0, 0x18, 0 };
    uint32_t k, i;
    if (!o) return;
    for (k = 0; k < 4; k += 2) {
        uint32_t nv = MEM32(o + 0x10 + 16 * k), res = MEM32(o + 0x14 + 16 * k), data;
        if (!nv || !res || nv > 0x10000u) continue;
        data = MEM32(res + 4) & 0x03FFFFFFu;
        if (d2s_test()) {
            static int s_logged;
            if (!s_logged++) {
                fprintf(stderr, "[YOZAKURA] river uv: object %08X stream %u: %u vertices, buffer %08X {%08X %08X}\n",
                        o, k, nv, res, MEM32(res), MEM32(res + 4));
                fflush(stderr);
            }
        }
        if (!data) continue;
        for (i = 0; i < nv; i++) {
            uint32_t v = data + i * stride[k] + uv_at[k];
            MEM32(v) = d2s_f2u(d2s_u2f(MEM32(v)) + du);
            MEM32(v + 4) = d2s_f2u(d2s_u2f(MEM32(v + 4)) + dv);
        }
    }
}

/* ── the river's surface (Yozakura_SetupSlotSurfaceSim 0x1E4860,
 * Yozakura_ResetSurfaceSim 0x1E68E0, Yozakura_AddRandomRiverImpulse
 * 0x1E4950, 0x278000, 0x2784E0) ──────────────────────────────────────────
 * The water (object 0xC4) ripples: a hexagonal grid of heights, one node a
 * vertex, from the dat. Its top table: +4 the node count (node 0 is none),
 * +8 a lookup grid (z0, dz, rows, then each row's offset: x0, dx, count,
 * node or -1 each), +0xC the nodes (16 bytes: 6 neighbours, 0 none, then
 * the offset in +0x10's block of a -1-ended list of vertex offsets, of
 * which 2U writes the first). The converted dat keeps 2U's sections 1-5 as
 * its sections 1-5. A frame: every 5th frame a node at random over the
 * river is pushed to -0.05; with no fighter shown, 1 in 128 frames a random
 * node to -1; each node's speed = speed * 0.995 + (sum of neighbours - 6 *
 * height) * 0.01 + height * -0.00005, then height += speed; the normals
 * (0, 1, 0) plus two triangles' sums a node (2U's own winding, the second
 * with y negative), unnormalised, go into the water's vertices (+0xC),
 * which DOA3's water shader bends the reflection with. */
#define SIM_MAX 4096
static struct { uint32_t dat, grid, grid_n; int n, ok; } s_sim;
static float s_sim_h[SIM_MAX + 1], s_sim_v[SIM_MAX + 1], s_sim_nrm[SIM_MAX + 1][3];
static uint16_t s_sim_nbr[SIM_MAX][6];
static uint32_t s_sim_voff[SIM_MAX];
static unsigned s_sim_count;   /* DAT_00E34780: live frames since the stage's init */

static void sim_reset(void)
{
    int i;
    memset(s_sim_h, 0, sizeof s_sim_h); memset(s_sim_v, 0, sizeof s_sim_v);
    for (i = 1; i < s_sim.n; i++) s_sim_h[i] = (rndf() * 2.0f - 1.0f) * 0.01f;   /* 0x277F60 */
    s_sim_count = 0;
}
/* the dat's sections 1-4, read once a dat */
static int sim_setup(void)
{
    uint32_t slot = MEM8(A_STAGE_BANK_INDEX), dat = MEM32(A_SLOT_DAT + slot * 12u), sec[6], i, k;
    if (dat == s_sim.dat) return s_sim.ok;
    s_sim.dat = dat; s_sim.ok = 0; s_sim.n = 0;
    if (!dat || memcmp((const void *)XBOX_PTR(dat), "LNK", 4) || MEM32(dat + 8) < 6) goto bad;
    for (k = 1; k < 6; k++) sec[k] = MEM32(dat + 0x10 + 4 * k);
    for (k = 1; k < 5; k++) if (sec[k] > sec[k + 1]) goto bad;
    s_sim.n = (int)MEM32(dat + sec[1]);
    if (s_sim.n < 2 || s_sim.n > SIM_MAX || sec[4] - sec[3] < (uint32_t)s_sim.n * 16u) goto bad;
    for (i = 1; i < (uint32_t)s_sim.n; i++) {
        uint32_t c = dat + sec[3] + i * 16u, p = MEM32(c + 12);
        for (k = 0; k < 6; k++) {
            s_sim_nbr[i][k] = MEM16(c + 2 * k);
            if (s_sim_nbr[i][k] >= (uint32_t)s_sim.n) goto bad;
        }
        if (p > sec[5] - sec[4] || sec[5] - sec[4] - p < 4u) goto bad;
        s_sim_voff[i] = MEM32(dat + sec[4] + p);
    }
    s_sim.grid = dat + sec[2]; s_sim.grid_n = sec[3] - sec[2];
    s_sim.ok = 1;
    sim_reset();
    if (0) {
bad:
        fprintf(stderr, "[YOZAKURA] river surface: dat %08X not as expected (%d nodes), the water stays still\n", dat, s_sim.n);
        fflush(stderr);
        s_sim.n = 0;
        return 0;
    }
    fprintf(stderr, "[YOZAKURA] river surface: %d nodes\n", s_sim.n - 1);
    fflush(stderr);
    return 1;
}
/* 0x278540: the entry of a (start, step, count, entries...) line nearest v */
static int sim_pick(uint32_t line, float v, uint32_t *out)
{
    float v0 = d2s_u2f(MEM32(line)), d = d2s_u2f(MEM32(line + 4)), t, f;
    uint32_t cnt = MEM32(line + 8);
    int i;
    if (!(v0 - d * 0.5f < v) || !(v < (float)cnt * d + v0 + d * 0.5f) || !cnt) return 0;
    t = (v - v0) / d;
    f = floorf(t);
    i = (int)f + (t - f >= 0.5f);
    if (i > (int)cnt - 1) i = (int)cnt - 1;
    if (i < 0) i = 0;
    *out = line + 12u + 4u * (uint32_t)i;
    return 1;
}
static int sim_lookup(float x, float z)
{
    uint32_t g = s_sim.grid, e, row, end = s_sim.grid + s_sim.grid_n, n;
    if (s_sim.grid_n < 12 || !sim_pick(g, z, &e) || e + 4 > end) return -1;
    row = g + MEM32(e);
    if (row < g || row + 12 > end || !sim_pick(row, x, &e) || e + 4 > end) return -1;
    n = MEM32(e);
    return n < (uint32_t)s_sim.n ? (int)n : -1;
}
static void sim_tri(int i, int a, int b, float nx, float ny, float nz)
{
    int k, at[3] = { i, a, b };
    for (k = 0; k < 3; k++) { s_sim_nrm[at[k]][0] += nx; s_sim_nrm[at[k]][1] += ny; s_sim_nrm[at[k]][2] += nz; }
}
static void river_sim(void)
{
    const float s = 1.0f, damp = 0.995f, couple = 0.01f, pull = -0.00005f;   /* 0xE34878.. (0x1E68E0) */
    const float a = s * 0.8660254f, b = s * 0.5f, ny1 = b * a - a * s * -0.5f, ny2 = b * 0.0f - a * s;
    uint32_t o, nv, res, data;
    int n, i;
    if ((d2s_dbg() & DBG_NOSIM) || !sim_setup()) return;
    n = s_sim.n;
    if (s_sim_count % 5 == 0) {   /* 0x1E4950 */
        float x = (rndf() - 0.5f) * 30.0f - 35.0f, z = (rndf() - 0.5f) * 10.0f - 14.0f;
        int k = sim_lookup(x, z);
        if (k >= 0) s_sim_h[k] = -0.05f;
    }
    if (!d2s_fighter_shown(0) && !d2s_fighter_shown(1) && (rnd() & 0x7F) == 0)
        s_sim_h[(uint32_t)rnd() % (uint32_t)(n - 1) + 2] = -1.0f;   /* up to n: one spare node */
    for (i = 1; i < n; i++) {
        const uint16_t *q = s_sim_nbr[i];
        float sum = s_sim_h[q[0]] + s_sim_h[q[1]] + s_sim_h[q[2]] + s_sim_h[q[3]] + s_sim_h[q[4]] + s_sim_h[q[5]];
        s_sim_v[i] = s_sim_h[i] * pull + (sum - s_sim_h[i] * 6.0f) * couple + damp * s_sim_v[i];
    }
    for (i = 1; i < n; i++) {
        s_sim_h[i] += s_sim_v[i];
        s_sim_nrm[i][0] = 0.0f; s_sim_nrm[i][1] = 1.0f; s_sim_nrm[i][2] = 0.0f;
    }
    for (i = 1; i < n; i++) {
        const uint16_t *q = s_sim_nbr[i];
        float d5, d;
        if (!q[5]) continue;
        d5 = s_sim_h[q[5]] - s_sim_h[i];
        if (q[4]) {
            d = s_sim_h[q[4]] - s_sim_h[i];
            sim_tri(i, q[4], q[5], a * d - d5 * a, ny1, d5 * s * -0.5f - b * d);
        }
        if (q[3]) {
            d = s_sim_h[q[3]] - s_sim_h[i];
            sim_tri(i, q[5], q[3], d * a - d5 * 0.0f, ny2, d5 * s - d * b);
        }
    }
    /* 0x2784E0: into stream 0 of the water (0x20 a vertex, normal at +0xC) */
    o = d2s_obj_at(0xC4);
    if (!o) return;
    nv = MEM32(o + 0x10); res = MEM32(o + 0x14);
    if (!nv || nv > 0x10000u || !res) return;
    data = MEM32(res + 4) & 0x03FFFFFFu;
    if (!data) return;
    for (i = 1; i < n; i++) {
        uint32_t v = s_sim_voff[i];
        if (v % 0x20u || v / 0x20u >= nv) continue;
        memcpy((void *)XBOX_PTR(data + v + 0xC), s_sim_nrm[i], 12);
    }
}

static void draw_petals(void)
{
    int g, i;
    d2s_set_blend(0x302, 0x303);
    for (g = 0; g < 7; g++) {
        float a = s_group[g];
        if (a <= 0.0f) continue;
        for (i = s_pet_start[g]; i < s_pet_start[g + 1] && fx_room(); i++) {
            const Petal *q = &s_pet[i];
            d2s_w = d2s_world;
            d2s_w_translate(q->p[0], q->p[1], q->p[2]);
            d2s_w_rot_y(q->ry);
            d2s_w_rot_x(q->rx);
            d2s_draw_alpha(0x70, a);
        }
    }
}

/* Extra effect slot 1 (0x1E6F60), which 2U's FlushRenderQueue runs after
 * the fighters: the ground (Yozakura_DrawObject6D, 0x1E53C0) and, while
 * the river shows, its reflection and water (river_reflect), its surface
 * (0xAA, additive at half the river's blend: draw_river_surface) and the
 * floating petals (0x1E4BE0, object 0x71). The reflection and the surface
 * run in DOA3's hook before the depth-sorted list (yoz_fx1): after the last
 * list, as they did until 2026-12-23, the river was missing round the
 * fighters' hair. */
static void draw_river_surface(void)
{
    if (!(s_river > 0.0f)) return;
    d2s_set_blend(0x302, 1);
    d2s_w = s_stage;
    d2s_draw_ex(0xAA, 0x700, s_river * 0.5f);
    d2s_set_blend(0x302, 0x303);
}
static void yoz_fx1(void)
{
    river_reflect();
    draw_river_surface();
}
static void draw_ground(void)
{
    int i;
    d2s_set_blend(0x302, 0x303);
    d2s_w = s_stage;
    if (!(d2s_dbg() & DBG_PETALS)) d2s_draw_opaque(0x6D);
    if (s_river > 0.0f) {
        for (i = 0; i < 32; i++) if (s_float[i].life > 0) {
            d2s_w = s_stage;
            d2s_w_translate(s_float[i].p[0], s_float[i].p[1], s_float[i].p[2]);
            d2s_w_rot_y(s_float[i].ry);
            d2s_draw_opaque(0x71);
        }
    }
}

/* DOA3_YOZTEST_CAM="ex,ey,ez,tx,ty,tz" (testing, with DOA3_YOZAKURA_STORY):
 * the frame's view replaced by a LookAt from the eye to the target (world
 * space), e.g. down at the river, which the fight's camera seldom shows. */
/* DOA3_YOZTEST_CAM="head,dist,yaw,dy": round P1's head (the highest of its
 * bones), dist away at yaw degrees, dy above it (hair close-ups); "head2"
 * round P2's (DOA3_YOZTEST_OPP picks who that is). The core
 * calls it before every imported stage's draw. */
void yoz_test_camera(void)
{
    static int s_on = -1;
    static float s_head[3];
    static float e[3], t[3];
    float z[3], x[3], y[3], len, *m;
    int k;
    if (s_on < 0) {
        const char *v = getenv("DOA3_YOZTEST_CAM");
        s_on = v && d2s_test() && sscanf(v, "%f,%f,%f,%f,%f,%f", &e[0], &e[1], &e[2], &t[0], &t[1], &t[2]) == 6;
        if (v && d2s_test() && sscanf(v, "head,%f,%f,%f", &s_head[0], &s_head[1], &s_head[2]) == 3) s_on = 2;
        if (v && d2s_test() && sscanf(v, "head2,%f,%f,%f", &s_head[0], &s_head[1], &s_head[2]) == 3) s_on = 3;
    }
    if (!s_on) return;
    if (s_on >= 2) {
        int f = s_on - 2;
        float b[3], r = s_head[1] * 0.0174532925f;
        if (!d2s_live_fight() || !d2s_fighter_shown(f)) return;
        d2s_bone_pos(f, 0, t);
        for (k = 1; k < 16; k++) { d2s_bone_pos(f, k, b); if (b[1] > t[1] && b[1] < t[1] + 2.0f) memcpy(t, b, 12); }
        e[0] = t[0] + s_head[0] * sinf(r); e[1] = t[1] + s_head[2]; e[2] = t[2] + s_head[0] * cosf(r);
    }
    for (k = 0; k < 3; k++) z[k] = t[k] - e[k];
    len = sqrtf(z[0] * z[0] + z[1] * z[1] + z[2] * z[2]);
    if (len < 1e-4f) return;
    for (k = 0; k < 3; k++) z[k] /= len;
    x[0] = -z[2]; x[1] = 0.0f; x[2] = z[0];   /* z x up, as DOA3's camera (0x29E30) */
    len = sqrtf(x[0] * x[0] + x[2] * x[2]);
    if (len < 1e-4f) return;
    x[0] /= len; x[2] /= len;
    y[0] = x[1] * z[2] - x[2] * z[1]; y[1] = x[2] * z[0] - x[0] * z[2]; y[2] = x[0] * z[1] - x[1] * z[0];   /* x x z */
    m = (float *)XBOX_PTR(A_VIEW);
    for (k = 0; k < 3; k++) { m[k * 4 + 0] = x[k]; m[k * 4 + 1] = y[k]; m[k * 4 + 2] = z[k]; m[k * 4 + 3] = 0.0f; }
    m[12] = -(x[0] * e[0] + x[1] * e[1] + x[2] * e[2]);
    m[13] = -(y[0] * e[0] + y[1] * e[1] + y[2] * e[2]);
    m[14] = -(z[0] * e[0] + z[1] * e[1] + z[2] * e[2]);
    m[15] = 1.0f;
    MEM32(A_EYE_X) = d2s_f2u(e[0]); MEM32(A_EYE_Y) = d2s_f2u(e[1]); MEM32(A_EYE_Z) = d2s_f2u(e[2]);
    MEM32(A_TGT_X) = d2s_f2u(t[0]); MEM32(A_TGT_Y) = d2s_f2u(t[1]); MEM32(A_TGT_Z) = d2s_f2u(t[2]);
    PUSH32(esp, A_VIEW); PUSH32(esp, 0); PUSH32(esp, 0); sub_001DC3F0();   /* SetTransform(VIEW, view) */
}

/* ── the core's entry points (d2s.c) ─────────────────────────────────── */
/* At d2s_names_init: the tables and the effects' allocations. */
int yoz_boot(void)
{
    if (!tables_load()) return 0;
    if (!(s_fx_list = xbox_HeapAllocHigh(FX_LIST_SIZE, 16))) return 0;
    /* the river's reflection (river_reflect): without it the river has none */
    s_refl_list = xbox_HeapAllocHigh(REFL_LIST_SIZE, 16);
    if (!s_refl_list || !d2s_mirror_create(&s_mir, 8, 8)) {   /* 256 x 256 */
        fprintf(stderr, "[YOZAKURA] could not allocate the river's reflection: the river has none\n");
        fflush(stderr);
        s_refl_list = 0;
    }
    return 1;
}

/* StageSurfaceSE_Yozakura (0x1E6D30): 2 (the bridge's boards) for
 * -20 < z < -10, 0 on DOA2U's floor type 8 (the stone paving; the converted
 * grid holds DOA3's values), 5 elsewhere (earth). */
int yoz_surface(float x, float z)
{
    if (z > -20.0f && z < -10.0f) return 2;
    return doa2u_stage_floor_type(D2S_YOZAKURA, 0, x, z) == 8 ? 0 : 5;
}

/* Yozakura_UpdateAndDraw: the stage's frame, inside DrawCurrentStage
 * (d2s_draw_current); `live` once a frame out of the pause. */
void yoz_draw(int live)
{
    uint32_t slot = MEM8(A_STAGE_BANK_INDEX), xpr = MEM32(A_SLOT_FILES + slot * 12u);
    static uint32_t s_last_xpr;
    if (!xpr) return;
    if (d2s_take_load(D2S_YOZAKURA)) s_last_xpr = 0;   /* rollback.490: loaded again at the same address */
    if (xpr != s_last_xpr) { s_last_xpr = xpr; render_flags_init(); state_reset(); petals_reset(); bones_reset(); gpetals_clear(); s_bl_state = -1; s_sim.dat = 0; d2s_take_fight_start(D2S_YOZAKURA); }
    else if (d2s_take_fight_start(D2S_YOZAKURA)) { state_reset(); petals_reset(); bones_reset(); gpetals_clear(); s_bl_state = -1; }   /* rollback.491: a fight on the reel's / last fight's copy: DOA2U's state of a load */
    /* 2026-12-22: FUN_001E6E00, on the stage's reset (+0x87: a round, the KO
     * replay's start, d2s_take_reset) and while a replay runs backwards
     * (0x8A7ED4): the bone history and the kicked-up petals start over, so
     * the replay kicks its own instead of carrying the fight's last ones */
    if (d2s_take_reset(D2S_YOZAKURA) || (d2s_replay() && d2s_time_step() < 0.0f)) { bones_reset(); gpetals_clear(); }
    d2s_camera_update();
    d2s_push_matrix();
    d2s_m_copy_from_guest(&d2s_world, A_WORLD_MATRIX);
    d2s_w = d2s_world;
    d2s_w_translate(0.0f, 1.0f, 0.0f);
    s_stage = d2s_w;
    update_groups();
    update_fades();
    update_props();
    if (live) {
        s_sim_count++;
        bones_record();
        wind_step();
        if (s_river_on && s_river > 0.0f) {
            floaters_step();
            scroll_uv(d2s_obj_at(0xAA), 0.002f, 0.0001f);
            river_sim();
        }
    }
    draw_scenery();
    if (live) {
        gpetals_kick();
        gpetals_step();
        petals_step();
    }
    blossoms_update(live);
    if (d2s_test()) {   /* testing: the kicked-up petals */
        static unsigned s_n;
        if (s_n++ % 300 == 0) {
            int i, air = 0, down = 0;
            float b[3];
            for (i = 0; i < 128; i++) { if (s_gp[i].life == 7) down++; else if (s_gp[i].life > 0) air++; }
            d2s_bone_pos(0, 1, b);
            fprintf(stderr, "[YOZAKURA] ground petals: %d in the air, %d down; P1 bone 1 at %.2f %.2f %.2f, ground %.2f, shown %d %d\n",
                    air, down, b[0], b[1], b[2], d2s_ground_height(b[0], b[2]), d2s_fighter_shown(0), d2s_fighter_shown(1));
            fflush(stderr);
        }
    }
    d2s_extra_effect(1, yoz_fx1);
    if (fx_begin()) {
        if (!(d2s_dbg() & DBG_GPETALS)) draw_gpetals();
        draw_blossoms();
        if (!(d2s_dbg() & DBG_FPETALS)) draw_petals();
        fx_end();
    }
    draw_ground();
    d2s_pop_matrix();
    s_first = 0;
}
