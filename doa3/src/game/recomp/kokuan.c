/* rollback.480: DOA2 Ultimate's Koku An as DOA3 stage 0x57.
 *
 * DOA2.xbe's Koku An code (0x1E75A0-0x1F0500: Init 0x1EFA50, UpdateAndDraw
 * 0x1F01B0, Lifecycle 0x1EE740) hand ported onto DOA3's stage engine. What
 * every imported stage shares (files, Stage Select, the ground, lights,
 * fog, sounds, footsteps, the draw hook) is d2s.c's. Research and status:
 * docs/KOKUAN_PORT.md; the method: docs/STAGE_IMPORT_GUIDE.md. Offline
 * only.
 *
 * The stage has two areas (DOA2U's SubStageID): the upper walkway (0) and
 * the courtyard below it (1). Its state byte (0xE37330) is the area + 1
 * each live frame (0x1EE850; Init leaves 3 until then); UpdateAndDraw draws
 * the walkway's objects for state 1 and the courtyard's for 2 or 3.
 *
 * Its scenery is drawn from tables in DOA2.xbe, read where they are
 * (doa2u_xbe_at) each frame:
 *   object lists  u16 object, or {object, fade} / {object, fade on the
 *                 walkway, fade in the courtyard}; some go through the
 *                 remap table (0xE374F8: {object, camera mask} for each of
 *                 0x203 objects, built by 0x1E75F0), which leaves out an
 *                 object whose mask has a bit of the camera's region
 *                 (0xE374E0, 0x1E77C0);
 *   instances     {x, y, z, 0, y angle, fade, mask} (0x18 bytes) or
 *                 {.., fade, fade, mask} (0x1C): one object at each;
 *   fades         0x74F068, 39 of {occluder, alpha, minimum alpha, clear,
 *                 area, transition mask}: an alpha a frame (0x1EAD20).
 * DrawObjectEx(obj, 0x400, a) and DrawObjectIfVisible (0x287B20: every
 * material to list 4, at any alpha) are DOA3's faded draw into the frame's
 * last list (d2s_draw_alpha); DrawOpaqueObject, DrawObjectEx(.., 0x700, 1)
 * and 0x288C00(.., 0x702) its stage draw (d2s_draw_opaque): 0x700 draws all of the object's materials at once,
 * where DOA3's stage draw defers its alpha materials. */
#define RECOMP_GENERATED_CODE
#include "recomp_types.h"
#include "gen/recomp_funcs.h"
#include "xbe_layout.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>
#include "../doa2u_stage.h"
#include "../doa2u_xbe.h"
#include "d2s.h"
#include "d2s_fx.h"
#include "kokuan.h"

#define A_STAGE_BANK_INDEX   0xC59865u   /* StageBankIndex: the slot being drawn */
#define A_SLOT_FILES         0x5A0D70u   /* per slot {xpr, dat, ?} buffers */
#define A_SLOT_DAT          (0x5A0D70u + 4u)   /* rollback.491: the slot's dat, {xpr, dat, ?} a slot (12 bytes), set at its load (0xC590DC, SetupFloorAndWalls' copy, is 0 or stale before a fight's floor setup: the Stage Select reel) */
#define A_WORLD_MATRIX       0x5964B0u
#define A_PAUSED             0x5A27A0u   /* 1 in the pause */
#define A_TGT_X   0x5A26C4u
#define A_TGT_Y   0x591F58u
#define A_TGT_Z   0x5964F4u

#define TAG "[KOKUAN]"
#define X_DEFORM 0x752560u   /* the courtyard's deformable snow (objects 185, 420) */
#define N_OBJS   0x203u      /* the remap table's objects */
#define N_FADES  39
#define N_PANELS 36

/* DOA3_YOZ_DEBUG bits (testing) this file reads */
#define DBG_NOFADES  0x2000u

static D2SMat s_stage;          /* stage space: world, then (0, 1, 0) (0xE372F0) */
static int s_area;              /* SubStageID */
static int s_state = 3, s_state_prev = 3;   /* 0xE37330 / 0xE37331 */
static unsigned s_cam;          /* the camera's region bits (0xE374E0) */
static uint16_t s_mask[N_OBJS]; /* each object's camera mask (0xE374FA) */
static struct {                 /* 0x74F068 */
    int16_t occ;
    float a, min;
    uint8_t clear;
    int8_t area;
    uint8_t trans;
} s_fade[N_FADES];
static int s_ready;             /* nk_boot read the tables */
static int s_first;             /* the first frame on the stage */
static float s_last_eye[3], s_last_tgt[3];

/* ── DOA2.xbe's tables ────────────────────────────────────────────────── */
static const int16_t *xs(uint32_t va, uint32_t n) { return (const int16_t *)doa2u_xbe_at(va, n * 2u); }
static const uint8_t *xb(uint32_t va, uint32_t n) { return (const uint8_t *)doa2u_xbe_at(va, n); }

#define X_FADES        0x74F068u
#define X_MASK2        0x74EFBCu   /* 8 objects: camera bit 2 */
#define X_MASK4        0x74EFCCu   /* 22: bit 4 */
#define X_MASK8        0x74EFF8u   /* 16: bit 8 */
#define X_MASK10       0x74F018u   /* 10: bit 0x10 */
#define X_MASK20       0x74F02Cu   /* 23: bit 0x20 */
#define X_LIGHTS_LOWER 0x751070u   /* the courtyard's stage lights (4 descs of 0x58) */
#define X_LIGHTS_3     0x7511D0u   /* cutscene 0x12's */
#define X_LIGHTS_4     0x751330u   /* the walkway's roofs and inner walls */
#define X_FOG_UPPER    0x751CD0u
#define X_FOG_LOWER    0x751CF0u
#define X_PROP_BASE    0x751DA0u   /* the prop's place (0x751DB0 in cutscene 0x11) */
#define X_PROP_PIECES  0x751DC0u   /* {x, y, z, rx, ry, rz, ?} offsets, 0x1C each */
#define X_PROP_OBJS    0x751D10u   /* u16 object a piece */
#define X_PANELS       0x74FF90u   /* the breakable panels, 0x1C each */

static int tables_load(void)
{
    const uint8_t *f = xb(X_FADES, N_FADES * 16u);
    const int16_t *m;
    int i;
    if (!f || !xs(0x752620u, 2) || !xb(X_PANELS, N_PANELS * 0x1Cu)) return 0;
    for (i = 0; i < N_FADES; i++) {
        const uint8_t *e = f + i * 16;
        memcpy(&s_fade[i].occ, e, 2);
        memcpy(&s_fade[i].min, e + 8, 4);
        s_fade[i].area = (int8_t)e[0xD];
        s_fade[i].trans = e[0xE];
        s_fade[i].a = 1.0f;
        s_fade[i].clear = 1;
    }
    /* 0x1E75F0 */
    memset(s_mask, 0, sizeof s_mask);
#define MASK(va, n, bit) do { if (!(m = xs(va, n))) return 0; for (i = 0; i < (n); i++) if ((uint16_t)m[i] < N_OBJS) s_mask[m[i]] |= (bit); } while (0)
    MASK(X_MASK2, 8, 2);
    MASK(X_MASK4, 22, 4);
    MASK(X_MASK8, 16, 8);
    MASK(X_MASK10, 10, 0x10);
    MASK(X_MASK20, 23, 0x20);
#undef MASK
    return 1;
}

/* ── drawing ──────────────────────────────────────────────────────────── */
static float fade(int i) { return i < 0 || i >= N_FADES ? 1.0f : s_fade[i].a; }
static float fade2(int i, int k) { float a = fade(i), b = fade(k); return a < b ? a : b; }
static void put(uint32_t id, float a)
{
    if (id >= 0x280u) return;   /* a slot's 0xA00-byte object table */
    if (a >= 1.0f) d2s_draw_opaque(id);
    else d2s_draw_alpha(id, a);
}
static int culled(uint32_t id) { return id < N_OBJS && (s_mask[id] & s_cam); }
/* through the remap table: shown unless the camera's region masks it */
static void put_m(uint32_t id, float a) { if (!culled(id)) put(id, a); }
static void at_stage(void) { d2s_w = s_stage; }

/* u16 objects */
static void ids(uint32_t va, int n, int masked)
{
    const int16_t *e = xs(va, (uint32_t)n);
    int i;
    if (!e) return;
    for (i = 0; i < n; i++) { if (masked) put_m((uint16_t)e[i], 1.0f); else put((uint16_t)e[i], 1.0f); }
}
/* {object, fade} */
static void ids_f(uint32_t va, int n, int masked)
{
    const int16_t *e = xs(va, (uint32_t)n * 2u);
    int i;
    if (!e) return;
    for (i = 0; i < n; i++, e += 2) { if (masked) put_m((uint16_t)e[0], fade(e[1])); else put((uint16_t)e[0], fade(e[1])); }
}
/* {object, fade on the walkway, fade in the courtyard} */
static void ids_ff(uint32_t va, int n, int masked)
{
    const int16_t *e = xs(va, (uint32_t)n * 3u);
    int i;
    if (!e) return;
    for (i = 0; i < n; i++, e += 3) {
        float a = fade(s_area == 0 ? e[1] : e[2]);
        if (masked) put_m((uint16_t)e[0], a); else put((uint16_t)e[0], a);
    }
}
/* {object, fade, fade}: the lower alpha */
static void ids_f2(uint32_t va, int n)
{
    const int16_t *e = xs(va, (uint32_t)n * 3u);
    int i;
    if (!e) return;
    for (i = 0; i < n; i++, e += 3) put((uint16_t)e[0], fade2(e[1], e[2]));
}
/* instances {x, y, z, 0, y angle, fade, mask} of one object; `masked` 0:
 * the mask word is not checked */
static void inst(uint32_t va, int n, uint32_t id, int masked)
{
    const uint8_t *e = xb(va, (uint32_t)n * 0x18u);
    int i;
    if (!e) return;
    for (i = 0; i < n; i++, e += 0x18) {
        float p[3]; uint32_t ry; int16_t f, mk;
        memcpy(p, e, 12); memcpy(&ry, e + 0x10, 4); memcpy(&f, e + 0x14, 2); memcpy(&mk, e + 0x16, 2);
        if (masked && (s_cam & (unsigned)(int)mk)) continue;
        at_stage(); d2s_w_translate(p[0], p[1], p[2]); d2s_w_rot_y(ry);
        put(id, fade(f));
    }
}
/* {x, y, z, 0, y angle, fade, fade, mask}: the lower alpha */
static void inst2(uint32_t va, int n, uint32_t id)
{
    const uint8_t *e = xb(va, (uint32_t)n * 0x1Cu);
    int i;
    if (!e) return;
    for (i = 0; i < n; i++, e += 0x1C) {
        float p[3]; uint32_t ry; int16_t f0, f1, mk;
        memcpy(p, e, 12); memcpy(&ry, e + 0x10, 4); memcpy(&f0, e + 0x14, 2); memcpy(&f1, e + 0x16, 2); memcpy(&mk, e + 0x18, 2);
        if (s_cam & (unsigned)(int)mk) continue;
        at_stage(); d2s_w_translate(p[0], p[1], p[2]); d2s_w_rot_y(ry);
        put(id, fade2(f0, f1));
    }
}

/* 0x1EA560 (EAX the set): the stage lights the next objects are drawn
 * under. 0 / 1 (the walkway) leave them; 2 the courtyard's, 3 cutscene
 * 0x12's, 4 the walkway roofs'. (It also picks the fighters' lights:
 * not ported yet, docs/KOKUAN_PORT.md.) */
static void lights(int set)
{
    const uint32_t *src;
    uint32_t va;
    switch (set) {
    case 0: case 1: return;
    case 3: va = X_LIGHTS_3; break;
    case 4: va = X_LIGHTS_4; break;
    default: va = X_LIGHTS_LOWER; break;
    }
    if ((src = (const uint32_t *)doa2u_xbe_at(va, 4u * 0x58u)) != NULL) d2s_apply_lights(src, 1);
}
/* The fighters' lights (ApplyKokuAnLightSet's second half, into
 * FighterLightDescs): the walkway's (sets 0 / 1) 0x751490, in a win pose or
 * the menu (0x149FE0 / 0x14A050) 0x7515F0; the courtyard's (set 2)
 * 0x751750 / 0x7518B0. The win pose's are DOA3's close-up table here, as
 * the core's proxy does for every imported stage. */
const uint32_t *nk_fighter_lights(int win)
{
    uint32_t va = d2s_area(D2S_KOKUAN) == 0 ? (win ? 0x7515F0u : 0x751490u) : (win ? 0x7518B0u : 0x751750u);
    return (const uint32_t *)doa2u_xbe_at(va, 4u * 0x58u);
}
/* the stage's own lights (its row of DOA2U's light table), as DOA2U's
 * frame begins with them (saved by 0x1EE850, put back by 0x1EE9C0) */
static void lights_base(void)
{
    const D2SStageTables *t = d2s_tables(D2S_KOKUAN);
    if (t) d2s_apply_lights(t->lights, 0);
}

/* ── the update ───────────────────────────────────────────────────────── */
/* 0x1E77C0: the camera's region on the walkway, which leaves objects out */
static void camera_region(void)
{
    float x = d2s_eye[0], z = d2s_eye[2];
    s_cam = 0;
    if (s_area != 0) return;
    if (x < -11.5f) s_cam = z < -3.0f ? 2u : 4u;
    if (x > 4.0f) s_cam |= z >= -3.0f ? 8u : 0x10u;
    if (x >= -11.5f && x <= 4.0f && z >= -3.0f) s_cam |= 0x20u;
}

/* 0x355A0 on the current camera: it moved over 0.5 (eye or target) since
 * the last frame, a cut: the fades jump */
static int camera_cut(void)
{
    float t[3], de = 0.0f, dt = 0.0f;
    int k, cut;
    t[0] = d2s_u2f(MEM32(A_TGT_X)); t[1] = d2s_u2f(MEM32(A_TGT_Y)); t[2] = d2s_u2f(MEM32(A_TGT_Z));
    for (k = 0; k < 3; k++) {
        de += (d2s_eye[k] - s_last_eye[k]) * (d2s_eye[k] - s_last_eye[k]);
        dt += (t[k] - s_last_tgt[k]) * (t[k] - s_last_tgt[k]);
    }
    cut = de > 0.25f || dt > 0.25f;
    memcpy(s_last_eye, d2s_eye, sizeof s_last_eye);
    memcpy(s_last_tgt, t, sizeof s_last_tgt);
    return cut;
}

/* 0x1EAD20: each fade's occluder (the dat's section 2, DOA2U's too) clear
 * of both fighters and the near plane brings it in, else out, 0.1 a frame
 * (1 on a camera cut), never under its minimum. A fade of the other area
 * stays 1. DOA2U leaves out a fighter outside the ground (floor type over
 * 14) behind a wall (0x146230); here outside the ground is enough.
 * Transition cutscenes (camera state 0x1B, the fall) pick fades by their
 * transition mask instead: with the fall (docs/KOKUAN_PORT.md). */
static void update_fades(int cut, int live)
{
    uint32_t slot = MEM8(A_STAGE_BANK_INDEX), dat = MEM32(A_SLOT_DAT + slot * 12u), sec, n;
    float rate = cut || s_first ? 1.0f : 0.1f, fp[2][3];
    int use[2], p, i;
    if (!live) return;
    if (!dat || memcmp((const void *)XBOX_PTR(dat), "LNK", 4) || MEM32(dat + 8) < 3) return;
    sec = dat + MEM32(dat + 0x10 + 2 * 4);
    n = MEM32(sec + 0x10);
    for (p = 0; p < 2; p++) {
        memcpy(fp[p], (const void *)XBOX_PTR(D2S_PLAYERS + (uint32_t)p * 0x68u + 4u), 12);
        use[p] = d2s_fighter_shown(p) && doa2u_stage_floor_type(D2S_KOKUAN, s_area, fp[p][0], fp[p][2]) <= 14;
    }
    for (i = 0; i < N_FADES; i++) {
        float a;
        if ((s_fade[i].area >= 0 && s_fade[i].area != s_area) || (d2s_dbg() & DBG_NOFADES) ||
            s_fade[i].occ < 0 || (uint32_t)s_fade[i].occ >= n) {
            s_fade[i].a = 1.0f;
            continue;
        }
        s_fade[i].clear = (uint8_t)d2s_occluder_clear(sec + MEM32(sec + 0x14 + (uint32_t)s_fade[i].occ * 4u), &s_stage, fp, use);
        a = s_fade[i].a + (s_fade[i].clear ? rate : -rate);
        if (a > 1.0f) a = 1.0f;
        if (a < s_fade[i].min) a = s_fade[i].min;
        s_fade[i].a = a;
    }
    if (d2s_test()) {   /* testing: which are faded, on a change */
        static uint64_t s_last;
        static int s_lines;
        uint64_t m = 0;
        for (i = 0; i < N_FADES; i++) if (s_fade[i].a < 0.5f) m |= 1ull << i;
        if (m != s_last && s_lines++ < 60) {
            fprintf(stderr, TAG " faded %010llX (area %d, eye %.1f %.1f %.1f, camera region %02X)\n",
                    (unsigned long long)m, s_area, d2s_eye[0], d2s_eye[1], d2s_eye[2], s_cam);
            fflush(stderr);
        }
        s_last = m;
    }
}

/* ── the scenery, as UpdateAndDraw calls it ──────────────────────────── */
/* 0x1E7850: the walkway's lattice (0x700) and its glow, added (0x1F6:
 * five flat quads on the walkway floor, the window light's pools). It is
 * DrawOpaqueObject of an alpha-word-1 material (CullType 0: depth writes
 * on), which DOA2U queues to list 1 with the call's blend; DOA3's 0x17D900
 * queues it to the stage list 0xC58A90, the same point of the flush. The
 * core's rule for added glows ahead of the fighters' blended parts (d2s.c
 * added_before_hair) turns its depth writes off. The shafts of light
 * under the windows are draw_1e8ad0's. */
#define NK_LATTICE_GLOW 0x1F6u
static void draw_1e7850(void)
{
    const int16_t *e = xs(0x74F2D8u, 17);
    int i;
    at_stage();
    if (e) for (i = 0; i < 17; i++) put_m((uint16_t)e[i], 1.0f);
    d2s_set_blend(0x302, 1);
    put_m(NK_LATTICE_GLOW, 1.0f);
    d2s_set_blend(0x302, 0x303);
}
/* 0x1E7900 */
static void draw_1e7900(void)
{
    inst(0x74F300u, 0x15, 0xBA, 0);
    at_stage();
    if (s_area == 0) {
        put(0x13, 1.0f); put(0x15, 1.0f); put(0x18, 1.0f);
        put(0x14, fade(7)); put(0x16, fade(7));
        put(0x19, fade(8)); put(0x17, fade(8));
        put(0x107, 1.0f);
    } else {
        put(0x10, fade(9)); put(0x11, fade(10)); put(0x12, fade(11));
    }
}
/* 0x1E7B10, 0x1E7BE0 */
static void draw_1e7b10(void) { at_stage(); ids_ff(0x74F4F8u, 6, 1); }
static void draw_1e7be0(void) { at_stage(); ids_f(0x74F51Cu, 15, 1); ids_ff(0x74F558u, 13, 1); }
/* 0x1E7D60 */
static void draw_1e7d60(void) { inst(0x74F5A8u, 4, 0x104, 1); inst(0x74F608u, 5, 0x105, 1); }
/* 0x1E7EA0 */
static void draw_1e7ea0(void)
{
    inst2(0x74F740u, 9, 0x102);
    inst(0x74F840u, 15, 0x103, 1);
    inst(0x74F680u, 4, 0x154, 1);
    inst(0x74F6E0u, 4, 0x157, 1);
}
/* 0x1E8100: four remapped objects (0x1BA-0x1BD), each drawn while one of
 * its two fades (9-13) is down, at the higher of the two; then instances */
static void draw_1e8100(void)
{
    static const struct { uint16_t id; int8_t f0, f1; } k[4] = { { 0x1BA, 9, 12 }, { 0x1BB, 10, 12 }, { 0x1BC, 11, 13 }, { 0x1BD, 10, 13 } };
    int i;
    at_stage();
    for (i = 0; i < 4; i++) {
        float a = fade(k[i].f0), b = fade(k[i].f1);
        if (a * b < 1.0f) put_m(k[i].id, a > b ? a : b);
    }
    inst(0x74F9A8u, 9, 0x102, 1);
    inst(0x74FAE0u, 6, 0x154, 1);
    inst(0x74FA80u, 4, 0x155, 1);
    {   /* {x, y, z, ..} 0x18 apart, fade at +0x14, mask at +0x16, no angle */
        const uint8_t *e = xb(0x74FB70u, 4u * 0x18u);
        if (e) for (i = 0; i < 4; i++, e += 0x18) {
            float p[3]; int16_t f, mk;
            memcpy(p, e, 12); memcpy(&f, e + 0x14, 2); memcpy(&mk, e + 0x16, 2);
            if (s_cam & (unsigned)(int)mk) continue;
            at_stage(); d2s_w_translate(p[0], p[1], p[2]);
            put(0x156, fade(f));
        }
    }
    inst(0x74FBD0u, 2, 0x157, 1);
    at_stage();
}
/* 0x1E8730 */
static void draw_1e8730(void)
{
    if (s_area == 0) inst(0x74FC20u, 13, 0x106, 1);
    else inst(0x74FD58u, 9, 0x106, 0);
    at_stage();
    put(0xBB, fade(s_area != 0 ? 9 : 7));
    put(0xBC, fade(s_area != 0 ? 11 : 8));
}
/* 0x1E8900, 0x1E8C60, 0x1E8B70 */
static void draw_1e8900(void) { at_stage(); ids_f(0x74FE30u, 14, 1); ids_ff(0x74FE68u, 18, 1); }
static void draw_1e8c60(void) { at_stage(); ids(0x74FF5Cu, 23, 1); }
static void draw_1e8b70(void) { at_stage(); ids_f(0x74FF30u, 3, 0); ids_ff(0x74FF3Cu, 3, 0); }
/* 0x1E8AD0 (DrawKokuAnWindowLightShafts): the light shafts under the
 * walkway's barred windows, 0x74FEF0 {object, fade}: four sheets a window
 * (0xD9-0xE0 fade 14, 0xCD-0xD4 fade 16), a box from the window down
 * into the walkway, blended SRCALPHA / INVSRCALPHA. DOA2U draws them with
 * DrawObjectIfVisible (0x287B20) at 1 and DrawObjectEx 0x400 faded: both
 * queue every material to list 4, drawn after the fighters' sorted list.
 * DOA3's list 4 is the last list (d2s_draw_alpha, 0x17DD20). Until
 * 2026-12-20 put() sent them at 1 through the stage draw (0x17D900),
 * ahead of the fighters: only a sliver of each shaft showed (the user:
 * "bald / wrong alpha"). */
static void draw_1e8ad0(void)
{
    const int16_t *e = xs(0x74FEF0u, 16u * 2u);
    int i;
    at_stage();
    if (e) for (i = 0; i < 16; i++, e += 2) d2s_draw_alpha((uint16_t)e[0], fade(e[1]));
}
/* 0x1E8CB0: the breakable panels, whole (their pieces once broken: not
 * ported yet). On the walkway each its type's object (0x1AD-0x1B0), in
 * the courtyard 0x1B0. */
static uint8_t s_pbroken[N_PANELS];   /* the panels' broken flags (+0x19), the fall's section */
static void draw_panels(void)
{
    const uint8_t *e = xb(X_PANELS, N_PANELS * 0x1Cu);
    int i;
    if (!e) return;
    for (i = 0; i < N_PANELS; i++, e += 0x1C) {
        float p[3]; uint32_t ry; int16_t f0, f1;
        uint8_t type = e[0x18];
        memcpy(p, e, 12); memcpy(&ry, e + 0x10, 4); memcpy(&f0, e + 0x14, 2); memcpy(&f1, e + 0x16, 2);
        if (s_pbroken[i] == 1 || (s_state >= 0 && s_state <= 1 && type > 4)) continue;
        at_stage(); d2s_w_translate(p[0], p[1], p[2]); d2s_w_rot_y(ry);
        put(s_state >= 0 && s_state <= 1 && type <= 2 ? 0x1ADu + type : 0x1B0u, fade2(f0, f1));
    }
    at_stage();
}
/* 0x1E9370 */
static void draw_1e9370(void)
{
    at_stage();
    ids(0x7506B4u, 6, 1);
    if (s_state >= 0 && s_state < 2) {   /* the fades are not used here */
        const int16_t *g = xs(0x75069Cu, 6), *e = xs(0x7506A8u, 6);
        int i;
        if (g) for (i = 0; i < 3; i++) put_m((uint16_t)g[i * 2], 1.0f);
        if (e) { put((uint16_t)e[0], 1.0f); put((uint16_t)e[3], 1.0f); }
    } else {
        ids_f(0x75069Cu, 3, 0);
        ids_f2(0x7506A8u, 2);
    }
}
/* 0x1E9540 */
static void draw_1e9540(void)
{
    at_stage();
    ids_f(0x7506C0u, 9, 1);
    ids_ff(0x7506E8u, 11, 1);
    if (s_state != 0) { ids(0x75072Cu, 5, 0); ids_f(0x750738u, 2, 0); }
}
/* 0x1E9740 */
static void draw_1e9740(void) { at_stage(); ids_f(0x750910u, 8, 0); }
/* 0x1EA1D0: {x, y, z, .., fade, fade} 0x14 apart */
static void draw_1ea1d0(void)
{
    const uint8_t *e = xb(0x750CA0u, 6u * 0x14u);
    int i;
    if (!e) return;
    for (i = 0; i < 6; i++, e += 0x14) {
        float p[3]; int16_t f0, f1;
        memcpy(p, e, 12); memcpy(&f0, e + 0x10, 2); memcpy(&f1, e + 0x12, 2);
        at_stage(); d2s_w_translate(p[0], p[1], p[2]);
        put(0x141, fade2(f0, f1));
    }
    at_stage();
}
/* 0x1EA290 */
static void draw_1ea290(void)
{
    const float *v = (const float *)doa2u_xbe_at(0x750D18u, 8u * 16u);   /* x, y, z, 0x10 apart */
    int i;
    if (!v) return;
    for (i = 0; i < 8; i++) { at_stage(); d2s_w_translate(v[i * 4], v[i * 4 + 1], v[i * 4 + 2]); put(0xFD, 1.0f); }
    at_stage();
}
/* ── the hanging lanterns ─────────────────────────────────────────────
 * Four lanterns (0x750DE8 {x, y, z, 0, y angle}, 0x14 apart) each with an
 * upright cylinder (0xE37D08, 0x20 bytes {x, y min, z, -, y max, radius,
 * alpha, hidden}; 0x1EA2F0 at Init: the lantern's place, y max 3, radius 1,
 * alpha 1) that ProcessCylinderOccluderFades (0x14B690, from 0x1EA3A0's
 * draw) fades: hidden while the eye or one of two near-plane points (NDC
 * -1.25 / +1.25, through the inverse of the view * projection 0x87A900) is
 * inside it, or the line from one of them to a shown fighter's bone 0
 * crosses it (the crossing found on the vertical plane through its axis
 * square to the line); alpha falls (rises when clear) 0.1 a frame, 1 on a
 * camera cut, within 0..1. DOA2U compares the cylinders' stage-space
 * coordinates with the world eye as they are (stage space is the world
 * raised 1): kept. Cutscenes skip the fighters (not run here). Cutscene
 * 0x12 and the menu flyby use a second set (0x750D98, 0xE37250): not
 * ported, as 0x1EA710. */
#define X_LANTERNS   0x750DE8u
#define X_GLOWS      0x750EB8u   /* 6 {x, y, z, .., fade, fade} 0x14 apart (object 0x93) */
#define X_HALOS      0x750F80u   /* 4 {x, y, z, ..} 0x14 apart: the lanterns' (object 0x94) */
#define X_HALOS_WALK 0x750FD0u   /* 8 more, not in the courtyard */
typedef struct { float x, y0, z, y1, r, a; int hidden; } Cyl;
static Cyl s_cyl[4];
static int s_cut;   /* this frame's camera cut */

/* 0x1EA2F0 */
static void cyl_init(void)
{
    const uint8_t *e = xb(X_LANTERNS, 4u * 0x14u);
    int i;
    memset(s_cyl, 0, sizeof s_cyl);
    for (i = 0; i < 4; i++) {
        float p[3] = { 0.0f, 0.0f, 0.0f };
        if (e) memcpy(p, e + i * 0x14, 12);
        s_cyl[i].x = p[0]; s_cyl[i].y0 = p[1]; s_cyl[i].z = p[2];
        s_cyl[i].y1 = 3.0f; s_cyl[i].r = 1.0f; s_cyl[i].a = 1.0f;
    }
}
static int inv4(const float *m, float *o)
{
    float t[16], det;
    int i;
    t[0] = m[5]*m[10]*m[15] - m[5]*m[11]*m[14] - m[9]*m[6]*m[15] + m[9]*m[7]*m[14] + m[13]*m[6]*m[11] - m[13]*m[7]*m[10];
    t[4] = -m[4]*m[10]*m[15] + m[4]*m[11]*m[14] + m[8]*m[6]*m[15] - m[8]*m[7]*m[14] - m[12]*m[6]*m[11] + m[12]*m[7]*m[10];
    t[8] = m[4]*m[9]*m[15] - m[4]*m[11]*m[13] - m[8]*m[5]*m[15] + m[8]*m[7]*m[13] + m[12]*m[5]*m[11] - m[12]*m[7]*m[9];
    t[12] = -m[4]*m[9]*m[14] + m[4]*m[10]*m[13] + m[8]*m[5]*m[14] - m[8]*m[6]*m[13] - m[12]*m[5]*m[10] + m[12]*m[6]*m[9];
    t[1] = -m[1]*m[10]*m[15] + m[1]*m[11]*m[14] + m[9]*m[2]*m[15] - m[9]*m[3]*m[14] - m[13]*m[2]*m[11] + m[13]*m[3]*m[10];
    t[5] = m[0]*m[10]*m[15] - m[0]*m[11]*m[14] - m[8]*m[2]*m[15] + m[8]*m[3]*m[14] + m[12]*m[2]*m[11] - m[12]*m[3]*m[10];
    t[9] = -m[0]*m[9]*m[15] + m[0]*m[11]*m[13] + m[8]*m[1]*m[15] - m[8]*m[3]*m[13] - m[12]*m[1]*m[11] + m[12]*m[3]*m[9];
    t[13] = m[0]*m[9]*m[14] - m[0]*m[10]*m[13] - m[8]*m[1]*m[14] + m[8]*m[2]*m[13] + m[12]*m[1]*m[10] - m[12]*m[2]*m[9];
    t[2] = m[1]*m[6]*m[15] - m[1]*m[7]*m[14] - m[5]*m[2]*m[15] + m[5]*m[3]*m[14] + m[13]*m[2]*m[7] - m[13]*m[3]*m[6];
    t[6] = -m[0]*m[6]*m[15] + m[0]*m[7]*m[14] + m[4]*m[2]*m[15] - m[4]*m[3]*m[14] - m[12]*m[2]*m[7] + m[12]*m[3]*m[6];
    t[10] = m[0]*m[5]*m[15] - m[0]*m[7]*m[13] - m[4]*m[1]*m[15] + m[4]*m[3]*m[13] + m[12]*m[1]*m[7] - m[12]*m[3]*m[5];
    t[14] = -m[0]*m[5]*m[14] + m[0]*m[6]*m[13] + m[4]*m[1]*m[14] - m[4]*m[2]*m[13] - m[12]*m[1]*m[6] + m[12]*m[2]*m[5];
    t[3] = -m[1]*m[6]*m[11] + m[1]*m[7]*m[10] + m[5]*m[2]*m[11] - m[5]*m[3]*m[10] - m[9]*m[2]*m[7] + m[9]*m[3]*m[6];
    t[7] = m[0]*m[6]*m[11] - m[0]*m[7]*m[10] - m[4]*m[2]*m[11] + m[4]*m[3]*m[10] + m[8]*m[2]*m[7] - m[8]*m[3]*m[6];
    t[11] = -m[0]*m[5]*m[11] + m[0]*m[7]*m[9] + m[4]*m[1]*m[11] - m[4]*m[3]*m[9] - m[8]*m[1]*m[7] + m[8]*m[3]*m[5];
    t[15] = m[0]*m[5]*m[10] - m[0]*m[6]*m[9] - m[4]*m[1]*m[10] + m[4]*m[2]*m[9] + m[8]*m[1]*m[6] - m[8]*m[2]*m[5];
    det = m[0] * t[0] + m[1] * t[4] + m[2] * t[8] + m[3] * t[12];
    if (fabsf(det) < 1e-12f) return 0;
    for (i = 0; i < 16; i++) o[i] = t[i] / det;
    return 1;
}
/* a point of clip space (z 0: the near plane) into the world, row vectors */
static void unproject(const float *ivp, float x, float y, float *o)
{
    float r[4];
    int j;
    for (j = 0; j < 4; j++) r[j] = x * ivp[j] + y * ivp[4 + j] + ivp[12 + j];
    if (fabsf(r[3]) < 1e-9f) r[3] = 1.0f;
    o[0] = r[0] / r[3]; o[1] = r[1] / r[3]; o[2] = r[2] / r[3];
}
static int in_cyl(const Cyl *c, const float *p)
{
    float dx = p[0] - c->x, dz = p[2] - c->z;
    return p[1] > c->y0 && p[1] < c->y1 && sqrtf(dx * dx + dz * dz) < c->r;
}
/* ProcessCylinderOccluderFades (0x14B690(cylinders, n, 0)): the lanterns'
 * and the snowman's */
static void cyl_fades(Cyl *cyl, int n)
{
    float vp[16], ivp[16], src[3][3], bone[2][3], rate = s_cut ? 1.0f : 0.1f;
    int shown[2], i, j, k, s, f;
    for (i = 0; i < 4; i++)
        for (j = 0; j < 4; j++) {
            float t = 0.0f;
            for (k = 0; k < 4; k++) t += d2s_view[i * 4 + k] * d2s_proj[k * 4 + j];
            vp[i * 4 + j] = t;
        }
    memcpy(src[0], d2s_eye, 12);
    if (inv4(vp, ivp)) { unproject(ivp, -1.25f, -1.25f, src[1]); unproject(ivp, 1.25f, 1.25f, src[2]); }
    else { memcpy(src[1], d2s_eye, 12); memcpy(src[2], d2s_eye, 12); }
    for (f = 0; f < 2; f++) { shown[f] = d2s_fighter_shown(f); if (shown[f]) d2s_bone_pos(f, 0, bone[f]); }
    for (i = 0; i < n; i++) {
        Cyl *c = &cyl[i];
        int hid = 0;
        for (s = 0; s < 3 && !hid; s++) {
            const float *p = src[s];
            if (in_cyl(c, p)) { hid = 1; break; }
            for (f = 0; f < 2 && !hid; f++) {
                float d[3], h[3], l, off, a, den, t, q[3];
                if (!shown[f]) continue;
                d[0] = bone[f][0] - p[0]; d[1] = bone[f][1] - p[1]; d[2] = bone[f][2] - p[2];
                l = sqrtf(d[0] * d[0] + d[1] * d[1] + d[2] * d[2]);
                if (l < 1e-6f) continue;
                d[0] /= l; d[1] /= l; d[2] /= l;
                l = sqrtf(d[0] * d[0] + d[2] * d[2]);
                if (l < 1e-6f) continue;
                h[0] = d[0] / l; h[1] = 0.0f; h[2] = d[2] / l;
                off = -(h[0] * c->x + h[2] * c->z);
                a = h[0] * p[0] + h[2] * p[2] + off;
                if ((h[0] * bone[f][0] + h[2] * bone[f][2] + off) * a > 0.0f) continue;
                den = h[0] * d[0] + h[2] * d[2];
                if (fabsf(den) < 1e-9f) continue;
                t = -a / den;
                q[0] = p[0] + d[0] * t; q[1] = p[1] + d[1] * t; q[2] = p[2] + d[2] * t;
                if (in_cyl(c, q)) hid = 1;
            }
        }
        c->hidden = hid;
        c->a += hid ? -rate : rate;
        if (c->a > 1.0f) c->a = 1.0f;
        if (c->a < 0.0f) c->a = 0.0f;
    }
}
/* 0x1EA3A0: the four lanterns, faded by their cylinders, never under 0.2
 * in the courtyard */
static void draw_1ea3a0(void)
{
    const uint8_t *e = xb(X_LANTERNS, 4u * 0x14u);
    uint32_t id = s_area == 1 ? 0x142u : 0x159u;
    float lo = s_area == 1 ? 0.2f : 0.0f;
    int i;
    if (!e) return;
    cyl_fades(s_cyl, 4);
    for (i = 0; i < 4; i++, e += 0x14) {
        float p[3], a = s_cyl[i].a; uint32_t ry;
        memcpy(p, e, 12); memcpy(&ry, e + 0x10, 4);
        at_stage(); d2s_w_translate(p[0], p[1], p[2]); d2s_w_rot_y(ry);
        put(id, a < 1.0f ? (a > lo ? a : lo) : 1.0f);
    }
    at_stage();
}
/* ── breath (the engine's stage particle pool, 0x1A7B70-0x1A83F0) ──────
 * In the courtyard, StageParticles_EmitFighterBreath (0x1A81E0, emitter
 * 0x7525A0) gives each shown fighter free to move a breath: when its wait
 * (0xE298EC) runs out a burst of 24 frames (0xE28A5C) starts, a puff every
 * third frame (9) at bone 1's matrix * (0, 0.05, 0.1) (Bass (0, 0.15,
 * 0.15)), moving along the bone's z 0.005-0.01, and each puff sets the wait
 * to 60-119 frames. DOA2U also starts a 4-frame burst at random (1 in 3 a
 * frame) while the fighter's face state +0x3D is set (panting): DOA3 has no
 * such state, left out. StageParticles_Spawn (0x1A7FC0) into the 150-entry
 * pool (0x38 bytes: {pos, velocity, alpha, alpha factor, angle, spin,
 * scale, growth, s16 life, s16 age, .., kind}); kind 0's update (0x1A7C80):
 * pos += velocity, velocity y += 0.00015, angle += spin, scale *= growth
 * while under 5, alpha *= factor, ends at its life or alpha under 0.05;
 * its draw (0x1A7EF0): the world, the place, StageParticles_Draw's
 * billboard (camera yaw, then pitch), the angle about z, scale (s, s, 1),
 * DrawObjectEx(the slot's object from the resource table 0xE37DA8 by kind,
 * 0x700, alpha ramped over the first and last 10 frames). Koku An's table
 * is never written (BSS): object 0. The pool resets with the area state
 * and at Init (0x1EE850 / 0x1EFA50). Fights only (DOA2U: fight, replay, the
 * win pose), not while paused. */
static int rnd(void);
static float rndf(void);
#define N_BREATH 150
#define X_BREATH 0x7525A0u   /* the emitter: 29 dwords */
#define DOA3_BASS 9          /* Player +1: DOA3's character ids follow DOA2U's FIGHTER_ID */
typedef struct { float p[3], v[3], a, fa, ang, spin, sc, grow; int16_t life, age; int on; } Puff;
static Puff s_puff[N_BREATH];
static int s_burst[2], s_wait[2];
static void breath_reset(void)
{
    memset(s_puff, 0, sizeof s_puff);
    memset(s_burst, 0, sizeof s_burst);
    memset(s_wait, 0, sizeof s_wait);
}
static void breath_emit(void)
{
    const float *e = (const float *)doa2u_xbe_at(X_BREATH, 29u * 4u);
    int f, i;
    if (!e) return;
    for (f = 0; f < 2; f++) {
        uint32_t p = D2S_PLAYERS + (uint32_t)f * 0x68u, m = 0x590850u + (uint32_t)f * 0x5C0u + 0x40u;
        float o[4], d[2][3], M[16];
        int k;
        if (!d2s_fighter_shown(f)) continue;
        if (s_wait[f] < 1) {
            if (s_burst[f] > 0) s_burst[f]--;
            else s_burst[f] = 24;
        } else {
            if (s_burst[f] < 1) { s_wait[f]--; continue; }
            s_burst[f]--;
        }
        if (s_burst[f] % 3) continue;
        memcpy(o, e, 16);
        if (MEM8(p + 1) == DOA3_BASS) { o[1] += 0.1f; o[2] += 0.05f; }
        memcpy(M, (const void *)XBOX_PTR(m), 64);
        for (i = 0; i < N_BREATH && s_puff[i].on; i++) {}
        s_wait[f] = rnd() % 60 + 60;
        if (i == N_BREATH) continue;
        {
            Puff *q = &s_puff[i];
            float rg[3];
            /* the place and its range (0 here), the velocity and its range:
             * the place as a point, the rest as directions of bone 1 */
            for (k = 0; k < 3; k++) {
                q->p[k] = o[0] * M[k] + o[1] * M[4 + k] + o[2] * M[8 + k] + M[12 + k];
                rg[k] = e[4] * M[k] + e[5] * M[4 + k] + e[6] * M[8 + k];
                d[0][k] = e[8] * M[k] + e[9] * M[4 + k] + e[10] * M[8 + k];
                d[1][k] = e[12] * M[k] + e[13] * M[4 + k] + e[14] * M[8 + k];
            }
            for (k = 0; k < 3; k++) q->p[k] += rndf() * rg[k];
            for (k = 0; k < 3; k++) q->v[k] = d[0][k] + rndf() * d[1][k];
            q->ang = rndf() * 360.0f;
            q->spin = e[0x10] + rndf() * e[0x11];
            q->a = e[0x16] + rndf() * e[0x17];
            q->sc = e[0x12] + rndf() * e[0x13];
            q->grow = e[0x14] + rndf() * e[0x15];
            q->fa = e[0x18] + rndf() * e[0x19];
            {
                uint32_t lo, rg;
                memcpy(&lo, e + 0x1A, 4); memcpy(&rg, e + 0x1B, 4);
                q->life = (int16_t)((int16_t)lo + (rg ? rnd() % (int)rg : 0));
            }
            q->age = 0;
            q->on = 1;
        }
    }
}
static void breath_update(void)
{
    int i;
    for (i = 0; i < N_BREATH; i++) {
        Puff *q = &s_puff[i];
        if (!q->on) continue;
        q->p[0] += q->v[0]; q->p[1] += q->v[1]; q->p[2] += q->v[2];
        q->v[1] += 0.00015f;
        q->ang += q->spin;
        if (q->sc < 5.0f) q->sc *= q->grow;
        q->age++;
        q->a *= q->fa;
        if (q->age >= q->life || q->a < 0.05f) q->on = 0;
    }
}
static void breath_draw(void)
{
    int i;
    if (d2s_test()) {   /* testing: what object 0 is */
        static int s_once;
        uint32_t o = d2s_obj_at(0);
        if (o && !s_once) {
            uint32_t nv = MEM32(o + 0x10), vb = MEM32(o + 0x14), d = vb ? MEM32(vb + 4) & 0x03FFFFFFu : 0;
            float mn[3] = { 1e9f, 1e9f, 1e9f }, mx[3] = { -1e9f, -1e9f, -1e9f };
            uint32_t k, j;
            s_once = 1;
            for (k = 0; d && k < nv && k < 4096; k++)
                for (j = 0; j < 3; j++) {
                    float v = MEMF(d + k * 0x20u + j * 4u);
                    if (v < mn[j]) mn[j] = v;
                    if (v > mx[j]) mx[j] = v;
                }
            fprintf(stderr, TAG " breath object 0: %u vertices, box %.3f %.3f %.3f .. %.3f %.3f %.3f\n",
                    nv, mn[0], mn[1], mn[2], mx[0], mx[1], mx[2]);
        }
    }
    for (i = 0; i < N_BREATH; i++) {
        const Puff *q = &s_puff[i];
        float a;
        if (!q->on) continue;
        if (q->age < 10) a = (float)q->age * q->a * 0.1f;
        else if (q->age + 10 <= q->life) a = q->a;
        else a = (float)(q->life - q->age) * q->a * 0.1f;
        d2s_w = d2s_world;
        d2s_w_translate(q->p[0], q->p[1], q->p[2]);
        d2s_w_rot_y(d2s_yaw); d2s_w_rot_x(d2s_pitch);
        d2s_w_rot_z((uint32_t)(int32_t)(q->ang * 182.04445f) & 0xFFFFu);
        d2s_w_scale3(q->sc, q->sc, 1.0f);
        d2s_draw_alpha(0, a);
    }
    at_stage();
}

/* 0x1ED970 (from DrawKokuAnParticles): the glows (object 0x93, 6, at the
 * lower of two fades, facing the camera's yaw) and the halos (object 0x94,
 * moved toward the eye and facing its yaw): the four lanterns' at their
 * cylinders' alpha, 0.6 toward the eye, and outside the courtyard 8 more
 * at 1, 0.3 toward it. The toward-the-eye vector is the world eye less the
 * stage-space place (DOA2U's, kept). */
/* 2026-12-10: drawn from extra effect 3 (nk_fx3, DrawKokuAnParticles
 * 0x1EE7B0: the snow, these, the spray), as DOA2U: DrawObjectEx flags
 * 0x700 there and then (row 7 of 0x7B0288; d2s_draw_now, DOA3's 0x17DF00)
 * for the halos and a full glow, 0x400 (list 4) for a faded glow: drawn
 * there and then too, as DOA3's hook functions draw (d2s.c s_xfx_cur). Before, put() sent alpha 1 through the
 * stage's draw, ahead of the fighters' blended hair (the user: "characters
 * turn bald"), and from the last list, before the snow, the halos' quads
 * hid the flakes behind them. */
static void halo(const float *p, float k, float a)
{
    float v[3] = { d2s_eye[0] - p[0], d2s_eye[1] - p[1], d2s_eye[2] - p[2] };
    float l = sqrtf(v[0] * v[0] + v[1] * v[1] + v[2] * v[2]);
    at_stage(); d2s_w_translate(p[0], p[1], p[2]);
    if (l > 1e-6f) d2s_w_translate(v[0] * k / l, v[1] * k / l, v[2] * k / l);
    d2s_w_rot_y(d2s_yaw);
    d2s_draw_now(0x94, a);   /* DrawObjectEx 0x94, 0x700 */
}
static void draw_lantern_glows(void)
{
    const uint8_t *g = xb(X_GLOWS, 6u * 0x14u), *h = xb(X_HALOS, 4u * 0x14u), *w = xb(X_HALOS_WALK, 8u * 0x14u);
    int i;
    if (g) for (i = 0; i < 6; i++) {
        float p[3]; int16_t f0, f1;
        memcpy(p, g + i * 0x14, 12); memcpy(&f0, g + i * 0x14 + 0x10, 2); memcpy(&f1, g + i * 0x14 + 0x12, 2);
        at_stage(); d2s_w_translate(p[0], p[1], p[2]); d2s_w_rot_y(d2s_yaw);
        d2s_draw_now(0x93, fade2(f0, f1));   /* DOA2U 0x400 when faded (list 4), 0x700 at 1; in a DOA3 hook, there and then */
    }
    if (h) for (i = 0; i < 4; i++) { float p[3]; memcpy(p, h + i * 0x14, 12); halo(p, 0.6f, s_cyl[i].a); }
    if (w && s_state != 2) for (i = 0; i < 8; i++) { float p[3]; memcpy(p, w + i * 0x14, 12); halo(p, 0.3f, 1.0f); }
    at_stage();
}
/* 0x1EA960: three groups {u16 list, count, fade} */
static void draw_1ea960(void)
{
    const uint8_t *g = xb(0x752520u, 3u * 0x18u);
    int i, k;
    at_stage();
    if (!g) return;
    for (i = 0; i < 3; i++, g += 0x18) {
        uint32_t list; int8_t n = (int8_t)g[4], f = (int8_t)g[5];
        const int16_t *e;
        memcpy(&list, g, 4);
        if (n <= 0 || !(e = xs(list, (uint32_t)n))) continue;
        for (k = 0; k < n; k++) put((uint16_t)e[k], fade(f));
    }
}
/* 0x1EB980 */
static void draw_1eb980(void)
{
    const int16_t *g;
    at_stage();
    if (s_state != 2) lights(4);
    if (s_area == 0) { put_m(0x1C7, 1.0f); put_m(0x1C8, 1.0f); put_m(0x1C9, 1.0f); }
    put_m(0x1C6, 1.0f);
    put_m(0x1CA, 1.0f);
    if ((g = xs(0x750688u, 1)) != NULL) put((uint16_t)g[0], 1.0f);
    ids_f(0x75068Cu, 4, 1);
    lights(s_state);
}
/* 0x1EBB70: the buildings */
static void draw_1ebb70(void)
{
    const uint8_t *e;
    uint32_t id;
    int i;
    at_stage();
    if (s_state != 2) lights(4);
    ids(0x750740u, 21, 0);
    ids_f(0x75076Cu, 8, 1);
    ids_ff(0x750790u, 16, 1);
    if (s_area == 1) ids_f(0x7507F0u, 3, 0); else ids_f(0x7507FCu, 2, 0);
    put(s_area == 1 ? 0xB7 : 0x151, 1.0f);
    put(0xB6, 1.0f);
    if (s_area == 1) put(0x1C4, 1.0f);
    /* DOA2U draws these on the walkway only while its draw budget
     * (0xE37D88: 0x116840 at Init, (the fighters' costume weights + 200)
     * * 10) is under 0x1068: always here */
    if (s_area == 0) put(0x15D, 1.0f);
    ids(0x750804u, 9, 0);
    ids(0x750818u, 4, 0);
    if (s_area == 1) { ids_f(0x750820u, 4, 0); ids(0x750830u, 6, 0); }
    else { ids_f(0x75083Cu, 6, 1); ids(0x750854u, 4, 1); }
    id = s_area == 1 ? 0xE1u : 0x153u;
    if ((e = xb(0x75085Cu, 2u * 0x18u)) != NULL)
        for (i = 0; i < 2; i++, e += 0x18) {
            float p[3]; uint32_t ry; int16_t f;
            memcpy(p, e, 12); memcpy(&ry, e + 0x10, 4); memcpy(&f, e + 0x14, 2);
            at_stage(); d2s_w_translate(p[0], p[1], p[2]); d2s_w_rot_y(ry);
            put(id, fade(f));
        }
    at_stage();
    put(0x19B, 1.0f); put(0x19C, 1.0f); put(0x19D, 1.0f); put(0x19E, 1.0f);
    lights(s_state);
}
/* 0x1EC0D0 */
static void draw_1ec0d0(void)
{
    at_stage();
    if (s_state == 0 || s_state == 1) { lights(4); put(0x152, 1.0f); }
    else if (s_state == 2) put(0xB9, 1.0f);
    lights(s_state);
}
/* 0x1EC170 */
static void draw_1ec170(void)
{
    at_stage();
    if (s_state != 2) lights(4);
    ids_f(0x750890u, 24, 1);
    ids_f(0x7508F0u, 2, 0);
    if (s_area == 1) ids_f(0x7508F8u, 4, 0);
    else ids_f(0x750908u, 2, 0);
    lights(s_state);
}
/* ── the props: the snowman (0) and two lantern posts (1, 2) ─────────────
 * Koku An's prop interface (0x750E34: StageProps_Count3 0x22CD60,
 * KokuAn_GetPropCollider 0x1ED8C0, KokuAn_IsPropDisabled 0x1ED950,
 * KokuAn_OnPropImpact 0x1EA540): upright cylinders {x, z, radius x, height,
 * radius z} from 0x750E48 (prop 0's place 0x752614), standing on the
 * ground. Only the snowman reacts: a slam into it (DOA3's prop impact, as
 * DOA2U's) records the fighter in 0xE37D04, and the next courtyard frame
 * ProcessKokuAnPropPieces (0x1F00F0) breaks it (0x1EFCC0): its 66 pieces
 * (0xE348B8, 0x54 bytes: {pos, velocity, x / y / z angles, spin, scale,
 * object, life, shown, moving, callback}) fly from the place of the whole
 * along the hitter's side (the opponent-to-hitter vector, 0.04), 50 bits
 * (45 chunks 0x1FD-0x1FF, 5 powder puffs 0x188) burst out of it, and stage
 * SE record 149 (emitter 205, 0x4001) plays at it; broken, it no longer
 * collides (IsDisabled). A piece falls (gravity 0.00272 a frame) and stops
 * moving on landing (y under -0.8, or -1.1 for 0x87 / 0x88; pieces 0-0x28
 * have no landing and fall until their 300 frames end), staying where it
 * lies until the next reset (a stopped piece's life no longer counts down).
 * A chunk landing turns into a puff (0x1EF5D0 -> 0x1EF4A0 at 0.65); a puff
 * grows by 1.05 a frame and fades by 0.97 (0x1EDF80), facing the camera.
 * Whole, DOA2U fades it and its top pieces (59-65) by the camera:
 * DrawKokuAnProp runs ProcessCylinderOccluderFades (0x14B690) on its
 * cylinder 0xE37DAC (the static initialiser 0x343510: the place 0x752614,
 * y 0 to 1.5, radius 0.5), never under 0.2 (0x3C2C14), and draws them
 * opaque at 1, else DrawObjectEx 0x400 at the alpha. Reset sets the alpha
 * to 1 (0x14A9C0). Until 2026-12-20 this read the cylinder's top as z
 * (a misread decompile) and drew the snowman opaque: it never faded. Init
 * (0x1EFA50) mends it; here every reset. */
#define N_PIECES  66
#define N_BITS    50
#define X_PROP_COLL 0x750E48u   /* props {x, y, z, 0, radius x, height, radius z}, 0x1C each */
#define FPS       60            /* DOA2U's frame rate byte (0x87D48E) */
enum { CB_PIECE, CB_PIECE_111, CB_PIECE_87, CB_CHUNK, CB_PUFF };
typedef struct {
    float p[3], v[3];
    int32_t r[3];        /* x, y, z angles (16-bit units, kept as ints) */
    float spin[3];       /* degrees a frame; a puff's growth x, y and fade */
    float sc[3];         /* scale; a puff's x, y and alpha */
    uint32_t obj;
    int life, shown, moving, cb;
} Piece;
static Piece s_pc[N_PIECES], s_bit[N_BITS];
static Cyl s_prop_cyl;          /* 0xE37DAC */
static float s_prop[4];         /* 0x752614 */
static int s_broken;            /* g_dwKokuAnPropBroken 0xE374C0 */
static int s_hit = 2;           /* 0xE37D04 byte 0: the fighter that hit it; >= 2 none */
static uint32_t s_rng = 0x2F6B1A3u;
static int rnd(void) { s_rng = s_rng * 1103515245u + 12345u; return (int)((s_rng >> 16) & 0x7FFFu); }   /* Core::Math::Random */
static float rndf(void) { return (float)rnd() * (1.0f / 32768.0f); }

/* ResetKokuAnPropPieces (0x1EF390), with Init's place and flags */
static void prop_reset(void)
{
    const float *base = (const float *)doa2u_xbe_at(X_PROP_BASE, 16);
    const uint8_t *pc = xb(X_PROP_PIECES, N_PIECES * 0x1Cu);
    const int16_t *ob = xs(X_PROP_OBJS, N_PIECES);
    const int16_t *bo = xs(0x751D94u, 3);
    int i, k;
    s_broken = 0;
    s_hit = 2;
    memset(s_pc, 0, sizeof s_pc);
    memset(s_bit, 0, sizeof s_bit);
    if (!base || !pc || !ob || !bo) return;
    memcpy(s_prop, base, sizeof s_prop);
    memset(&s_prop_cyl, 0, sizeof s_prop_cyl);   /* 0x343510, then 0x14A9C0: alpha 1 */
    s_prop_cyl.x = s_prop[0]; s_prop_cyl.y0 = s_prop[1]; s_prop_cyl.z = s_prop[2];
    s_prop_cyl.y1 = 1.5f; s_prop_cyl.r = 0.5f; s_prop_cyl.a = 1.0f;
    for (i = 0; i < N_PIECES; i++) {
        Piece *q = &s_pc[i];
        float o[3];
        memcpy(o, pc + i * 0x1C, 12);
        memcpy(q->r, pc + i * 0x1C + 12, 12);
        for (k = 0; k < 3; k++) q->p[k] = o[k] + s_prop[k];
        q->obj = (uint16_t)ob[i];
        q->life = -1;
        q->cb = q->obj == 0x111u ? CB_PIECE_111 : q->obj == 0x87u ? CB_PIECE_87 : CB_PIECE;
    }
    for (i = 0; i < N_BITS; i++) { s_bit[i].life = -1; s_bit[i].obj = (uint16_t)bo[i % 3]; }
}

/* 0x1EF4A0: a powder puff, k its size; d the push (NULL none) */
static void puff_start(Piece *q, float k, const float *d)
{
    float sz;
    q->v[0] = (rndf() - 0.5f) * 0.005f;
    q->v[1] = rndf() * 0.015f;
    q->v[2] = (rndf() - 0.5f) * 0.005f;
    if (d) { q->v[0] += d[0] * 0.01f; q->v[2] += d[2] * 0.01f; }
    sz = (rndf() * 0.25f + 0.25f) * k;
    q->sc[0] = q->sc[1] = sz;
    q->sc[2] = 1.0f;
    q->spin[0] = q->spin[1] = 1.05f;
    q->spin[2] = 0.97f;
    (void)rnd();
    q->obj = 0x188u;   /* 0x751D9C */
    q->cb = CB_PUFF;
    q->life = FPS * 7;
    q->shown = q->moving = 1;
}

/* 0x1EFCC0: the break, f the fighter that hit it */
static void prop_break(int f)
{
    const uint8_t *pc = xb(X_PROP_PIECES, N_PIECES * 0x1Cu);
    const int16_t *bo = xs(0x751D94u, 3);
    float a[3], b[3], d[3], l;
    int i, k;
    if (s_broken || !pc || !bo || f < 0 || f > 1) return;
    s_broken = 1;
    /* StageMath_GetFighterSeparationDir, flattened and normalised */
    memcpy(a, (const void *)XBOX_PTR(D2S_PLAYERS + (uint32_t)f * 0x68u + 4u), 12);
    memcpy(b, (const void *)XBOX_PTR(D2S_PLAYERS + (uint32_t)(f ^ 1) * 0x68u + 4u), 12);
    d[0] = a[0] - b[0]; d[1] = 0.0f; d[2] = a[2] - b[2];
    l = sqrtf(d[0] * d[0] + d[2] * d[2]);
    if (l > 0.0f) { d[0] /= l; d[2] /= l; }
    for (i = 0; i < N_PIECES; i++) {
        Piece *q = &s_pc[i];
        float o[3];
        memcpy(o, pc + i * 0x1C, 12);
        memcpy(q->r, pc + i * 0x1C + 12, 12);
        for (k = 0; k < 3; k++) q->p[k] = o[k] + s_prop[k];
        for (k = 0; k < 3; k++) q->spin[k] = rndf() * 10.0f - 5.0f;
        q->v[0] = (rndf() - 0.5f) * 0.05f;
        q->v[1] = rndf() * 0.025f;
        q->v[0] += d[0] * 0.04f;
        q->v[2] = (rndf() - 0.5f) * 0.05f + d[2] * 0.04f;
        q->sc[0] = q->sc[1] = q->sc[2] = 1.0f;
        q->shown = q->moving = 1;
        q->life = FPS * 5;
        if (q->obj == 0x111u) {
            q->cb = CB_PIECE_111;
            for (k = 0; k < 3; k++) q->spin[k] = rndf() - 0.5f;
            q->v[1] = rndf() * 0.025f;
            q->v[0] = d[0] * 0.04f;
            q->v[2] = d[2] * 0.04f;
        } else if (q->obj == 0x87u) {
            q->v[2] = d[2] * 0.005f; q->v[1] = 0.0f; q->v[0] = d[0] * 0.005f;
            q->spin[0] = 0.0f; q->spin[1] = 0.5f; q->spin[2] = 2.5f;
            q->cb = CB_PIECE_87;
        } else q->cb = q->obj == 0x88u ? CB_PIECE_87 : CB_PIECE;
    }
    for (i = 0; i < N_BITS; i++) {
        Piece *q = &s_bit[i];
        q->p[0] = (rndf() - 0.5f) * 0.5f + s_prop[0];
        q->p[2] = (rndf() - 0.5f) * 0.5f + s_prop[2];
        q->p[1] = rndf() * 1.5f + s_prop[1] - 1.0f;
        if (i < 45) {   /* 0x1EF730: a chunk */
            float sz;
            q->r[0] = rnd() % 0xE38 - 0x71C;
            q->r[1] = rnd() & 0xFFFF;
            for (k = 0; k < 3; k++) q->spin[k] = rndf() * 30.0f - 15.0f;
            q->v[0] = (rndf() - 0.5f) * 0.1f;
            q->v[1] = rndf() * 0.05f;
            q->v[2] = (rndf() - 0.5f) * 0.1f;
            q->v[0] += d[0] * 0.025f;
            q->v[2] += d[2] * 0.025f;
            sz = rndf() * 0.4f + 0.1f;
            q->sc[0] = q->sc[1] = q->sc[2] = sz;
            q->obj = (uint16_t)bo[rnd() % 3];
            q->cb = CB_CHUNK;
            q->life = FPS * 5;
            q->shown = q->moving = 1;
        } else puff_start(q, 1.0f, d);
    }
    d2s_se_trigger(149u, s_prop);   /* GetStageSERecord(0x95) at 0x752614 */
    if (d2s_test()) {
        fprintf(stderr, TAG " snowman broken by P%d (push %.2f %.2f)\n", f + 1, d[0], d[2]);
        fflush(stderr);
    }
}

/* the callbacks (0x1EDC80 / 0x1EDD80 / 0x1EDE70 / 0x1EF5D0 / 0x1EDF80),
 * run while a piece is shown and moving; i its index (0x1EDC80's landing) */
static void piece_move(Piece *q)
{
    int k;
    for (k = 0; k < 3; k++) {
        q->p[k] += q->v[k];
        q->r[k] += (int32_t)(q->spin[k] * 182.04445f);
    }
    q->v[1] += -0.00272f;
}
static void piece_step(Piece *q, int i)
{
    float prev;
    switch (q->cb) {
    case CB_PIECE:
        piece_move(q);
        if (q->v[1] < 0.0f && i > 0x28 && q->p[1] < -0.8f) q->moving = 0;
        break;
    case CB_PIECE_111:
        piece_move(q);
        if (q->v[1] < 0.0f && q->p[1] < -0.8f) q->moving = 0;
        break;
    case CB_PIECE_87:
        piece_move(q);
        if (q->v[1] < 0.0f && q->p[1] < -1.1f) q->moving = 0;
        break;
    case CB_CHUNK:
        piece_move(q);
        if (q->v[1] < 0.0f && q->p[1] < -0.85f) puff_start(q, 0.65f, NULL);
        break;
    case CB_PUFF:
        q->p[0] += q->v[0];
        q->p[2] += q->v[2];
        q->sc[0] *= q->spin[0];
        if (q->p[1] > -1.25f) { q->p[1] += q->v[1]; q->sc[1] *= q->spin[1]; }
        prev = q->sc[2];
        q->sc[2] = q->spin[2] * prev;
        q->v[1] += -0.00125f;
        if (q->v[1] < 0.0f && q->spin[2] * prev < 0.01f) q->shown = q->moving = 0;
        break;
    }
    if (--q->life < 0) q->shown = q->moving = 0;
}

/* ProcessKokuAnPropPieces (0x1F00F0), on the courtyard's live frames */
static void prop_update(void)
{
    int i;
    if (!s_broken) {
        if (s_hit < 2) prop_break(s_hit);
        if (!s_broken) return;
    }
    for (i = 0; i < N_PIECES; i++) if (s_pc[i].shown && s_pc[i].moving) piece_step(&s_pc[i], i);
    for (i = 0; i < N_BITS; i++) if (s_bit[i].shown && s_bit[i].moving) piece_step(&s_bit[i], N_BITS - i);
}

static void at_piece(const Piece *q)
{
    at_stage();
    d2s_w_translate(q->p[0], q->p[1], q->p[2]);
    d2s_w_rot_z((uint32_t)q->r[2]); d2s_w_rot_y((uint32_t)q->r[1]); d2s_w_rot_x((uint32_t)q->r[0]);
}
/* DrawKokuAnProp (0x1EE050) */
static void draw_prop(void)
{
    int i;
    if (!s_pc[0].obj) return;
    if (s_state != 2) lights(4);
    d2s_set_blend(0x302, 0x303);
    if (!s_broken) {
        float a;
        cyl_fades(&s_prop_cyl, 1);
        if (s_prop_cyl.a < 0.2f) s_prop_cyl.a = 0.2f;
        a = s_prop_cyl.a;
        if (d2s_test()) {   /* testing: the snowman's fade, on a change */
            static float s_last = -1.0f;
            if (a != s_last && (a == 1.0f || a == 0.2f || s_last == 1.0f)) {
                fprintf(stderr, TAG " snowman fade %.2f (eye %.1f %.1f %.1f)\n", a, d2s_eye[0], d2s_eye[1], d2s_eye[2]);
                fflush(stderr);
            }
            s_last = a;
        }
        at_stage();
        put(0x8E, a);   /* translated by 0x752614 - 0x751DA0: 0 */
        for (i = 59; i < N_PIECES; i++) { at_piece(&s_pc[i]); put(s_pc[i].obj, a); }
    } else {
        for (i = 0; i < N_PIECES; i++) if (s_pc[i].shown) { at_piece(&s_pc[i]); put(s_pc[i].obj, 1.0f); }
        for (i = 0; i < N_BITS; i++) {
            const Piece *q = &s_bit[i];
            if (!q->shown) continue;
            if (q->cb == CB_PUFF) {   /* facing the camera, scaled, at its alpha */
                at_stage();
                d2s_w_translate(q->p[0], q->p[1], q->p[2]);
                d2s_w_rot_y(d2s_yaw);
                d2s_w_rot_x((uint32_t)-(int32_t)d2s_pitch);
                d2s_w_scale3(q->sc[0], q->sc[1], 1.0f);
                if (q->sc[2] > 0.0f) d2s_draw_alpha(q->obj, q->sc[2] < 1.0f ? q->sc[2] : 1.0f);
            } else {                  /* 0x287DD0's instances, one by one */
                at_piece(q);
                d2s_w_scale3(q->sc[0], q->sc[1], q->sc[2]);
                put(q->obj, 1.0f);
            }
        }
    }
    lights(s_state);
    at_stage();
}

static int nk_prop_count(void) { return d2s_current() == D2S_KOKUAN && s_ready ? 3 : -1; }
static int nk_prop_collider(unsigned i, uint32_t out)
{
    const float *c = (const float *)doa2u_xbe_at(X_PROP_COLL + i * 0x1Cu, 0x1C);
    float x, z;
    if (i >= 3 || !c) return 0;
    x = c[0];   /* prop 0: 0x752614, = 0x750E48's first (0x751DA0) outside cutscene 0x11 */
    z = c[2];
    MEMF(out + 0x00) = x;
    MEMF(out + 0x04) = d2s_ground_height(x, z);
    MEMF(out + 0x08) = z;
    MEMF(out + 0x10) = c[4];
    MEMF(out + 0x14) = c[5];
    MEMF(out + 0x18) = c[6];
    return 1;
}
static int nk_prop_disabled(unsigned i) { return i == 0 && s_broken; }
static void nk_prop_impact(unsigned i, unsigned f)
{
    if (i == 0) s_hit = (int)f;   /* KokuAn_OnPropImpact: 0xE37D04 = {fighter, 0} */
    if (d2s_test()) { fprintf(stderr, TAG " prop %u hit (fighter %u)\n", i, f); fflush(stderr); }
}
const D2SProps nk_props = { nk_prop_count, nk_prop_collider, nk_prop_disabled, nk_prop_impact, 1u };   /* the snowman (prop 0) takes Lost World's prop reaction (user, 2026-12-08) */

/* ── the core's entry points ─────────────────────────────────────────── */
static void refl_alloc(void);   /* the floor's reflection, below */
int nk_boot(void)
{
    if (!tables_load()) {
        fprintf(stderr, TAG " its tables could not be read from DOA2.xbe\n");
        fflush(stderr);
        return 0;
    }
    refl_alloc();   /* the floor's reflection (floor_reflect): without it the walkway has none */
    s_ready = 1;
    return 1;
}

/* StageSurfaceSE_KokuAn (0x1EE500): surface 1 everywhere on the upper
 * walkway (area 0); in the courtyard (area 1) 8 on DOA2U's floor type 6
 * (FUN_0014B400, the floor value at the fighter), 0 elsewhere. */
int nk_surface(float x, float z)
{
    int a = d2s_area(D2S_KOKUAN);
    if (a == 0) return 1;
    return doa2u_stage_floor_type(D2S_KOKUAN, a, x, z) == 6 ? 8 : 0;
}

/* UpdateAndDraw's fog: the walkway's (0x751CD0) for states 0-1, else the
 * courtyard's (0x751CF0) */
const uint32_t *nk_fog(void)
{
    int st = d2s_area(D2S_KOKUAN) + 1;
    return (const uint32_t *)doa2u_xbe_at(st >= 0 && st <= 1 ? X_FOG_UPPER : X_FOG_LOWER, 32);
}

/* ── falling snow (0x1EC380 init, 0x1ED780 a frame, 0x1ED3A0 draw) ─────────
 * 405 flakes (0x38 bytes in DOA2U: position, speed, home, wobble angle,
 * age, type), each drawn as 6 points in each of 4 groups (offsets
 * 0x750AD0: 6 x 4 x {x, y, z, w}), 9720 points of {x, y, z, ARGB} in world
 * space; a group's points are a quarter of the buffer, drawn with its own
 * sprite (stage textures 33, 34, 32, 32) as point sprites. Alpha rises over
 * the first 64 frames of a flake's life. A flake below its type's floor
 * (tests 0x750C84) is put back (0x750C54): types 0-2 high over their home
 * (x / z from lists), 3 around the camera's target, 4-5 at 5-6. Init
 * scatters them: 3 in 10 type 1, 4 type 0, 1 type 4, 2 type 5, at a home
 * from that type's x, y and z lists, speeds from the stage's table of 1024
 * randoms (0x1E75A0). On the walkway (0x1E9C00) half of types 0-1 are left
 * out and flakes sway (sine of age); in the courtyard (0x1EC5F0) a wobble
 * angle turns groups 0 and 2. An area change (0x1ED0A0) swaps types
 * (courtyard: 5 -> 3, 4 -> 2; back: 3 -> 5, 2 -> 4), and a camera cut
 * (target 5 or eye 12.5 in a frame, 0x356D0) moves the type-3 flakes with
 * the target (0x1ECFD0). Replays use 0x1E9920 / 0x1ECAF0 (DOA3 re-runs the
 * fight instead). */
#define N_FLAKES 405
uint32_t xbox_HeapAllocHigh(uint32_t size, uint32_t alignment);
#define N_SNOW   0x25F8      /* 0x750C50: points */
#define X_SNOW_OFFS 0x750AD0u
typedef struct { float p[4], v[3], home[4]; int32_t ang; int16_t age; int8_t type; } Flake;
static Flake s_fl[N_FLAKES];
static float s_snow_rand[1024];
static uint32_t s_snow_buf;          /* guest: the points */
static uint32_t s_snow_n;            /* 0xE37D98: points written */
static float s_cam_t[3], s_cam_e[3];
static int s_cam_ok;
/* {list, its count's address}: x, y, z lists by use */
static const uint32_t k_lists[][6] = {
    { 0x750930u, 0x750964u, 0x750968u, 0x75097Cu, 0x750980u, 0x750990u },   /* 0: type 1 at init */
    { 0x750994u, 0x7509A8u, 0x7509ACu, 0x7509BCu, 0x7509C0u, 0x7509DCu },   /* 1: type 0 */
    { 0x750A30u, 0x750A40u, 0x750A44u, 0x750A54u, 0x750A58u, 0x750A78u },   /* 2: type 4 */
    { 0x750A7Cu, 0x750AB0u, 0x750AB4u, 0x750ABCu, 0x750AC0u, 0x750ACCu },   /* 3: type 5 */
    { 0x7509E0u, 0x7509FCu, 0x750A00u, 0x750A18u, 0x750A1Cu, 0x750A2Cu },   /* 4: type 2 (area change) */
};
static float pick(uint32_t list, uint32_t count_at)
{
    const uint8_t *c = xb(count_at, 4);
    uint32_t n;
    const float *l;
    if (!c) return 0.0f;
    memcpy(&n, c, 4);
    l = n && n < 64 ? (const float *)xb(list, 4u * n) : NULL;
    return l ? l[rnd() % (int)n] : 0.0f;
}
static void home_from(Flake *f, int k)
{
    f->home[0] = pick(k_lists[k][0], k_lists[k][1]);
    f->home[1] = pick(k_lists[k][2], k_lists[k][3]);
    f->home[2] = pick(k_lists[k][4], k_lists[k][5]);
}
/* the floors (0x1E9860, 0x1E98E0, 0x1E9850, 0x1E97C0) */
static float snow_floor(const Flake *f)
{
    float x = f->p[0], y = f->p[1], z = f->p[2];
    switch (f->type) {
    case 0:
        if (y < 4.0f || (-8.5f < x && x < 0.85f && z < -5.5f)) return -2.0f;
        if (-11.0f < x && x < 3.5f && z < -2.75f) return 5.0f;
        return 14.5f;
    case 1:
        return (z >= -20.75f && (x < -8.5f || 0.85f < x)) ? 5.0f : -2.0f;
    case 3:
        if (z >= -20.75f && y >= 4.0f) {
            if (x < -11.0f || 3.5f < x || -2.75f < z) return 14.5f;
            if (x < -8.5f || 0.85f < x || -5.5f < z) return 5.0f;
        }
        return -2.0f;
    default:
        return -2.0f;
    }
}
/* put back (0x1E9EF0, 0x1E9F80, 0x1EA040, 0x1EA110) */
static void snow_respawn(Flake *f)
{
    switch (f->type) {
    case 0:
        f->p[0] = f->home[0]; f->p[2] = f->home[2];
        f->p[1] = rndf() * 1.5f + 7.0f;
        f->ang = (rnd() & 3) ? -1 : 0xC000;
        f->age = 0;
        f->v[2] = rndf() * 0.0005f + 0.002f;
        break;
    case 1: case 2:
        f->p[0] = f->home[0]; f->p[2] = f->home[2];
        f->p[1] = rndf() * 2.0f + 11.0f;
        f->age = 0;
        f->ang = (rnd() % 3 + 1) * 0xFFFF;
        f->v[2] = rndf() * 0.0005f + 0.002f;
        break;
    case 3:
        f->p[0] = f->home[0] + d2s_target[0];
        f->p[1] = f->home[1] + d2s_target[1];
        f->p[2] = f->home[2] + d2s_target[2];
        f->ang = -1; f->age = 0;
        f->v[2] = rndf() * 0.0005f + 0.0015f;
        break;
    default:
        f->p[0] = f->home[0]; f->p[2] = f->home[2];
        f->p[1] = rndf() + 5.0f;
        f->ang = -1; f->age = 0;
        f->v[0] = rndf() * 0.0005f + 0.002f;   /* DOA2U sets x's speed here */
        break;
    }
}
/* 0x1EC380 */
static void snow_init(void)
{
    int i;
    if (!s_snow_buf) s_snow_buf = xbox_HeapAllocHigh(N_SNOW * 16u, 16);
    if (s_snow_buf) memset((void *)XBOX_PTR(s_snow_buf), 0xFF, N_SNOW * 16u);
    for (i = 0; i < 1024; i++) s_snow_rand[i] = rndf();
    for (i = 0; i < N_FLAKES; i++) {
        Flake *f = &s_fl[i];
        int r = rnd() % 0x3FD, k;
        memset(f, 0, sizeof *f);
        switch (r % 10) {
        case 0: case 1: case 2: f->type = 1; k = 0; break;
        case 3: case 4: case 5: case 6: f->type = 0; k = 1; break;
        case 7: f->type = 4; k = 2; break;
        default: f->type = 5; k = 3; break;
        }
        home_from(f, k);
        memcpy(f->p, f->home, 16);
        f->ang = f->type == 1 ? (rnd() % 3 + 1) * 0xFFFF : -1;
        f->v[0] = (s_snow_rand[r] - 0.5f) * 0.003f;
        f->v[1] = s_snow_rand[r + 1] * 0.005f - 0.02f;
        f->v[2] = s_snow_rand[r + 2] * 0.0005f + 0.002f;
        f->age = 0x40;
    }
    s_snow_n = 0;
    s_cam_ok = 0;
}
/* 0x1ED0A0: an area change swaps the flakes' types */
static void snow_area_change(void)
{
    int a4 = 0, a3 = 0, a2 = 0, a5 = 0, i;
    if (s_state == s_state_prev) return;
    if (s_state == 2) { a2 = 1; a5 = 1; }
    else if (s_state == 0 && s_state_prev == 1) a4 = 1;
    else if ((s_state == 0 || s_state == 1) && s_state_prev == 2) { a3 = 1; a4 = 1; }
    else return;
    for (i = 0; i < N_FLAKES; i++) {
        Flake *f = &s_fl[i];
        if (a5 && f->type == 5) {
            uint32_t ang = (uint32_t)(rnd() & 0x7FFF) << 1;
            float r = rndf() * 5.0f, s, c;
            d2s_sincos16(ang, &s, &c);
            f->home[1] = 3.0f; f->home[0] = s * r; f->home[2] = c * r;
            f->type = 3;
            f->p[0] = pick(k_lists[2][0], k_lists[2][1]);
            f->p[1] = pick(k_lists[2][2], k_lists[2][3]);
            f->p[2] = pick(k_lists[2][4], k_lists[2][5]);
            f->ang = -1; f->age = 0x40;
        } else if (a2 && f->type == 4) {
            home_from(f, 4);
            f->type = 2;
            memcpy(f->p, f->home, 16);
            f->ang = (rnd() % 3 + 3) * 0xFFFF; f->age = 0x40;
        } else if (a3 && f->type == 3) {
            home_from(f, 3);
            f->type = 5;
            memcpy(f->p, f->home, 16);
            f->ang = -1; f->age = 0x40;
        } else if (a4 && f->type == 2) {
            home_from(f, 2);
            f->type = 4;
            memcpy(f->p, f->home, 16);
            f->ang = -1; f->age = 0x40;
        }
    }
}
/* 0x1ECFD0: a camera cut moves the type-3 flakes with the target */
static void snow_camera(void)
{
    float dt, de;
    if (s_cam_ok) {
        float a[3] = { d2s_target[0] - s_cam_t[0], d2s_target[1] - s_cam_t[1], d2s_target[2] - s_cam_t[2] };
        float b[3] = { d2s_eye[0] - s_cam_e[0], d2s_eye[1] - s_cam_e[1], d2s_eye[2] - s_cam_e[2] };
        dt = sqrtf(a[0] * a[0] + a[1] * a[1] + a[2] * a[2]);
        de = sqrtf(b[0] * b[0] + b[1] * b[1] + b[2] * b[2]);
        if (dt > 5.0f || de > 12.5f) {
            float gy = d2s_ground_height(d2s_target[0], d2s_target[2]) - d2s_ground_height(s_cam_t[0], s_cam_t[2]);
            int i;
            for (i = 0; i < N_FLAKES; i++)
                if (s_fl[i].type == 3) { s_fl[i].p[0] += a[0]; s_fl[i].p[1] += gy; s_fl[i].p[2] += a[2]; s_fl[i].age = 0; }
        }
    }
    memcpy(s_cam_t, d2s_target, 12); memcpy(s_cam_e, d2s_eye, 12); s_cam_ok = 1;
}
/* 0x1E9C00 (walkway) / 0x1EC5F0 (courtyard): move and write the points */
static void snow_frame(void)
{
    const float *off = (const float *)xb(X_SNOW_OFFS, 0x180);
    float *g[4];
    uint32_t n = 0;
    int i, walk = s_state == 0 || s_state == 1;
    if (!s_snow_buf || !off) return;
    snow_area_change();
    snow_camera();
    for (i = 0; i < 4; i++) g[i] = (float *)XBOX_PTR(s_snow_buf + (uint32_t)i * (N_SNOW / 4) * 16u);
    for (i = 0; i < N_FLAKES; i++) {
        Flake *f = &s_fl[i];
        unsigned left = (unsigned)(N_FLAKES - i);   /* DOA2U's count down */
        uint32_t col;
        float s = 0.0f, c = 1.0f;
        int j, turn = 0;
        if (walk && (left & 1) && (f->type == 0 || f->type == 1)) continue;
        if (f->p[1] < snow_floor(f)) snow_respawn(f);
        col = f->age < 0x40 ? ((uint32_t)f->age << 26) | 0xFFFFFFu : 0xFFFFFFFFu;
        f->age = (int16_t)(f->age + 1);
        f->p[0] += f->v[0];
        if (walk) {
            float w, wc;
            d2s_sincos16((uint32_t)(uint8_t)((uint8_t)f->age + (uint8_t)(left * 4u)) << 8, &w, &wc);
            f->p[1] += f->v[1] - w * 0.003f;
        } else f->p[1] += f->v[1];
        f->p[2] += f->v[2];
        if (!walk && f->ang >= 0) {
            uint32_t a;
            f->ang -= 0x80;
            a = f->ang > 0xFFFF ? 0u : (uint32_t)f->ang;
            d2s_sincos16(a, &s, &c);
            s *= 0.5f;
            turn = 1;
        }
        for (j = 0; j < 6; j++) {
            int k;
            for (k = 0; k < 4; k++) {
                const float *o = off + j * 16 + k * 4;
                float *q = g[k] + (n / 4 + (uint32_t)j) * 4;
                if (turn && (k == 0 || k == 2)) {
                    q[0] = (c * o[0] - o[1] * s) + f->p[0];
                    q[1] = o[1] * c + s * o[0] + f->p[1];
                } else { q[0] = f->p[0] + o[0]; q[1] = o[1] + f->p[1]; }
                q[2] = f->p[2] + o[2];
                memcpy(&q[3], &col, 4);
            }
        }
        n += 24;
    }
    s_snow_n = n;
}
/* 0x1ED3A0: four DrawVerticesUP of the groups, point sprites of size
 * 0.064, 2.5..15 (by 0.62 / fov), scale A 0.5 B 0 C 1, colour from the
 * sprite, its alpha by the point's */
static void snow_draw(void)
{
    static const uint32_t k_tex[4] = { 33, 34, 32, 32 };   /* 0xEAADA4, A8, A0, A0 */
    float f = d2s_point_scale();
    D2SPoints p;
    uint32_t n = s_snow_n / 4u, k;
    if (!s_snow_buf || !n) return;
    p.size = f * 0.064f; p.min = f * 2.5f; p.max = f * 15.0f;
    p.a = 0.5f; p.b = 0.0f; p.c = 1.0f;
    p.src = 0x302; p.dst = 0x303; p.tex_colour = 1;
    d2s_points_begin(&p);
    for (k = 0; k < 4; k++) d2s_points_draw(d2s_tex_at(k_tex[k]), s_snow_buf + k * (N_SNOW / 4) * 16u, n);
    d2s_points_end();
}

/* ── snow spray (the shared system 0x26F290-0x271E00; Koku An's setup
 * 0x1EAA20: 0x2717A0(mode 0, config 0x752590)) ──────────────────────────
 * A ring of 60 groups (0x13C bytes: floor, s16 age, s16 count, 7 particles
 * of 0x2C {pos, size x / y, velocity, alpha, s8 type, callback}).
 * The emit logic (0x270040), a live frame, per fighter not NoMove and per
 * bone line of 0x7ADF48 {3, 9, 0} ({now, previous} of DOA3's bones 3, 9
 * and 0, as the deformable snow) that moved, on snow (floor value 6 or 9:
 * the callback 0x26F8F0) or while that line's kick timer runs:
 *  - feet (3, 9), not while GROUNDED (MountState): by the common move
 *    (DOA2U's numbers on DOA3's +0x2E): runs (3, 0x10, 5) throw back type
 *    block 1; 6 block 2 back; walks (1, 4, 0x41-0x68) block 0 forward;
 *    2 / 0xC / 0xF nothing; 0x15-0x2C near the ground block 3; else a foot
 *    leaving the snow kicks (block 4 along the line, 1-5 emits, the kick
 *    timer 4, 1 when STUNNED_UNHOLDABLE), a foot shuffling on it block 6,
 *    a foot landing block 5;
 *  - the hips (0): a landing (0.35 crossed down) or a ground stomp: a ring
 *    of 8 (block 10) between the hips and bone 2; the wall splat starting
 *    (+0x40 = 1): block 11; sliding while STUNNED_UNHOLDABLE low: a trail
 *    (block 8, len * 50 emits). Left out: the type-7 ring on the first
 *    frame of DOA2U's close-up camera (FUN_000350E0) and the dust of four
 *    DOA2U characters' special moves (FUN_0010BA60, DOA2U move lists).
 * An emit (0x26F920, block P of 0x7AE030 {speed, max, alpha, size, spread
 * degrees, -, on}): 3-5 particles (1 for kind 2) of the kind's type list
 * (0x7AE19C), in a cone round the direction. Motion (0x26FD40): types 0-4
 * fall (0.00272) and end under the group's floor (the ground - 0.15); puffs
 * (5) rise 0.0015, fade * 0.975 and grow * 1.03 (Koku An), ending 0.5
 * under the floor or under alpha 0.05.
 * Draw: types 0-2 the config's objects 509-511 (0x26F350 / 0x26F520: x / z
 * turns by age, scale 0.5 * size; opaque); streaks (3, 4: textures 0x23 /
 * 0x24 at 0.75) and puffs (5+: texture 0x1D at their alpha) are object
 * 0x188 facing the camera (0x26F5C0 / 0x26F680), drawn by 0x2718E0 with a
 * vertex shader lighting each by its distance to two points (0x7AE204,
 * 0x7AE214): ambient 0x7AE1E4 + colour 0x7AE2BC * the sum of
 * clamp((d - 7.5) * -0.1538). Here those are point sprites of the quad's
 * size through DOA3's ember calls, lit the same way per point (their z
 * turn is lost). */
#define N_SPRAY_G   60
#define X_SPRAY_LINES 0x7ADF48u
#define X_SPRAY_CFG   0x752590u
#define X_SPRAY_BLOCKS 0x7AE030u
#define X_SPRAY_KINDS 0x7AE19Cu
#define X_SPRAY_LIGHT 0x7AE1C4u
typedef struct { float p[3], sx, sy, v[3], a; int type; } SprayP;
typedef struct { float floor; int age, n; SprayP q[7]; } SprayG;
static SprayG s_spray[N_SPRAY_G];
static int s_spray_head, s_spray_count;
static float s_spray_t294[2][3], s_spray_t27c[2][3];
static float s_sb_now[2][15][3], s_sb_prev[2][15][3];
static uint8_t s_sp_state[2], s_sp_mount[2], s_sp_splat[2];
static int s_spray_bones_ok;
static uint32_t s_spray_buf;
static float s_spray_w = 1.0f;   /* object 0x188's width */
static unsigned s_spray_emits;

static void spray_reset(void)
{
    memset(s_spray, 0, sizeof s_spray);
    memset(s_spray_t294, 0, sizeof s_spray_t294);
    memset(s_spray_t27c, 0, sizeof s_spray_t27c);
    s_spray_head = s_spray_count = 0;
    s_spray_bones_ok = 0;
}
static float v3len(const float *v) { return sqrtf(v[0] * v[0] + v[1] * v[1] + v[2] * v[2]); }
static void v3setlen(float *v, float l) { float n = v3len(v); if (n > 0.0f) { v[0] *= l / n; v[1] *= l / n; v[2] *= l / n; } }
static void v3cross(const float *a, const float *b, float *o)
{
    o[0] = a[1] * b[2] - a[2] * b[1]; o[1] = a[2] * b[0] - a[0] * b[2]; o[2] = a[0] * b[1] - a[1] * b[0];
}
/* 0x26F920 */
static void spray_emit(int blk, const float *pos, const float *dir, int kind, float scale)
{
    const float *P;
    const uint8_t *bp, *kl;
    uint32_t pa, la;
    SprayG *g;
    float len, maxl, up[3] = { 0.0f, 1.0f, 0.0f }, s1[3], s2[3], u[3], n, fl;
    int i, cnt, nk;
    bp = xb(X_SPRAY_BLOCKS + (uint32_t)blk * 4u, 4);
    if (!bp) return;
    memcpy(&pa, bp, 4);
    P = (const float *)xb(pa, 28);
    if (!P || ((const uint32_t *)P)[6] == 0) return;
    kl = xb(X_SPRAY_KINDS + (uint32_t)kind * 8u, 5);
    if (!kl) return;
    memcpy(&la, kl, 4); nk = (int8_t)kl[4];
    if (nk <= 0 || !xb(la, (uint32_t)nk)) return;
    g = &s_spray[s_spray_head];
    if (++s_spray_count > N_SPRAY_G) s_spray_count = N_SPRAY_G;
    s_spray_head = (s_spray_head + 1) % N_SPRAY_G;
    n = kind == 2 ? (rnd(), 1.0f) : (float)(rnd() % 3 + 3);
    n = (scale + 1.0f) * 0.5f * n;
    if (n >= 7.0f) n = 7.0f;
    cnt = (int)(int8_t)(int)n;
    len = v3len(dir);
    maxl = P[1] * P[0];
    if (maxl < len) len = maxl; else if (len < 0.0f) len = 0.0f;
    v3cross(up, dir, s1); v3setlen(s1, 1.0f);
    v3cross(s1, dir, s2); v3setlen(s2, 1.0f);
    memcpy(u, dir, 12); if (v3len(u) > 0.0f) v3setlen(u, 1.0f); else u[0] = u[1] = u[2] = 0.0f;
    g->age = 0;
    fl = d2s_ground_height(pos[0], pos[2]);
    g->floor = fl - 0.15f - 1.0f;
    g->n = cnt;
    for (i = 0; i < cnt; i++) {
        SprayP *q = &g->q[i];
        int r = rnd(), span = (int)(P[4] * 182.04445f), t;
        float fac, ca, sa, r1, r2, f2, sz;
        uint32_t ang;
        q->a = P[2];
        memcpy(q->p, pos, 12);
        t = (int8_t)xb(la, (uint32_t)nk)[r % nk];
        q->type = t;
        fac = t < 5 ? 1.0f : 0.5f;
        ang = span > 0 ? (uint32_t)((r % span) - (span >> 1)) & 0xFFFFu : 0u;
        d2s_sincos16(ang, &sa, &ca);
        ca *= len;
        r1 = rndf() * sa * len;
        r2 = rndf() * sa * len * 0.75f;
        q->v[0] = u[0] * ca + s1[0] * r1 + r2 * s2[0];
        q->v[1] = s1[1] * r1 + u[1] * ca + r2 * s2[1];
        q->v[2] = s1[2] * r1 + u[2] * ca + r2 * s2[2];
        f2 = (rndf() + 1.0f) * 0.5f * fac;
        q->v[0] *= f2; q->v[1] *= f2 * 0.8f; q->v[2] *= f2;
        sz = (rndf() * 0.7f + 0.3f) * scale * P[3];
        q->sx = sz; q->sy = sz * 0.8f;
    }
    s_spray_emits++;
}
static float sp_h(const float *b) { return b[1] - d2s_ground_height(b[0], b[2]); }
static void sp_at(float *e, const float *b, float dy) { e[0] = b[0]; e[1] = b[1] - 1.0f + dy; e[2] = b[2]; }
static int sp_on_snow(const float *b)
{
    int t = doa2u_stage_floor_type(D2S_KOKUAN, s_area, b[0], b[2]);
    return t == 6 || t == 9;   /* 0x26F8F0 returns 0 there */
}
/* a ring of 8 round the middle of the hips and bone 2 (block 10 / 7) */
static void sp_ring(int f, int blk, int both)
{
    const float *a = s_sb_now[f][0], *b = s_sb_now[f][2];
    float d[3] = { a[0] - b[0], a[1] - b[1], a[2] - b[2] }, m[3], e[3], v[3];
    uint32_t a1 = 0, a2 = 0;
    int k;
    for (k = 0; k < 3; k++) m[k] = d[k] * 0.5f + b[k];
    if (v3len(d) > 0.0f) v3setlen(d, 1.0f);
    e[1] = m[1] - 1.0f - 0.001f;
    for (k = 0; a2 < 0x20000u; k++, a2 += 0x4000u, a1 += 0x2000u) {
        float s1, c1, s2, c2, cx, cz, rr;
        d2s_sincos16(a2 & 0xFFFFu, &s2, &c2);
        d2s_sincos16(a1 & 0xFFFFu, &s1, &c1);
        rr = (c2 * 0.25f + 0.75f) * 0.5f;
        cx = c1 * d[0] - s1 * d[2];
        cz = s1 * d[0] + c1 * d[2];
        e[0] = m[0] + rr * cx; e[2] = m[2] + rr * cz;
        v[0] = -(rr * cx * 0.0001f); v[2] = -(rr * cz * 0.0001f); v[1] = 0.06f;
        if (k & 3) spray_emit(blk, e, v, 1, 1.0f);
        if (both) spray_emit(blk, e, v, 2, 1.0f);
    }
}
/* 0x270040: the emit logic, a live frame */
static void spray_triggers(void)
{
    static const int k_lines[3] = { 3, 9, 0 };   /* 0x7ADF48 */
    int f, j, li;
    for (f = 0; f < 2; f++)
        for (j = 0; j < 15; j++) { memcpy(s_sb_prev[f][j], s_sb_now[f][j], 12); d2s_bone_pos(f, j, s_sb_now[f][j]); }
    if (!s_spray_bones_ok) { memcpy(s_sb_prev, s_sb_now, sizeof s_sb_now); s_spray_bones_ok = 1; }
    for (f = 0; f < 2; f++) {
        uint32_t p = D2S_PLAYERS + (uint32_t)f * 0x68u;
        uint8_t st = MEM8(p + 0x33), mount = MEM8(p + 0x4B), splat = MEM8(p + 0x40);
        uint16_t mv = MEM16(p + 0x2E);
        if (!d2s_fighter_shown(f)) goto next;
        for (li = 0; li < 3; li++) {
            const float *b0 = s_sb_now[f][k_lines[li]], *b1 = s_sb_prev[f][k_lines[li]];
            float d[3] = { b0[0] - b1[0], b0[1] - b1[1], b0[2] - b1[2] }, l = v3len(d), h0, h1, hl, e[3], v[3];
            float *t294 = &s_spray_t294[f][li], *t27c = &s_spray_t27c[f][li];
            if (l < 0.0002f) continue;
            h0 = sp_h(b0); h1 = sp_h(b1);
            hl = sqrtf(d[0] * d[0] + d[2] * d[2]);
            if (!sp_on_snow(b0) && !(*t27c > 0.0f)) continue;
            if (li < 2) {
                if (*t294 <= 0.0f) {
                    if (mount == 1) continue;   /* GROUNDED: DOA2U skips the timers too */
                    sp_at(e, b0, -0.001f);
                    memcpy(v, d, 12);
                    if ((mv == 3 || mv == 0x10 || mv == 5) && hl >= 0.05f) {
                        v[0] = -v[0]; v[2] = -v[2]; v[1] = 0.03f;
                        spray_emit(1, e, v, 2, 1.0f);
                        *t294 = 2.0f;
                    } else if (mv == 6) {
                        v[0] = -v[0]; v[2] = -v[2]; v[1] = 0.025f;
                        spray_emit(2, e, v, 1, 1.0f);
                        *t294 = 3.0f;
                    } else if ((mv == 1 || mv == 4 || (mv >= 0x41 && mv <= 0x68)) && hl >= 0.08f) {
                        e[0] += 0.1f; v[1] = -v[1]; v3setlen(v, 0.045f); v[1] = 0.03f;
                        spray_emit(0, e, v, 1, 1.0f);
                    } else if (mv == 2 || mv == 0xC || mv == 0xF) {
                        continue;
                    } else if (mv >= 0x15 && mv <= 0x2C && h0 < 0.15f && l >= 0.02f) {
                        e[0] += 0.1f; v[1] = -v[1]; v3setlen(v, 0.045f); v[1] = 0.03f;
                        spray_emit(3, e, v, 1, 1.0f);
                        *t294 = 2.0f;
                    } else if ((h0 > 0.25f && h1 <= 0.25f) || *t27c > 0.0f) {   /* a foot leaving the snow: the kick */
                        float step, cntf, t;
                        int kind;
                        v[0] *= 0.75f; v[1] *= 0.75f * 0.5f; v[2] *= 0.75f;
                        if (*t27c <= 0.0f) *t27c = st == 0x09 ? 1.0f : 4.0f;   /* STUNNED_UNHOLDABLE */
                        kind = st == 0x01 ? 1 : ((int)*t27c % 2);   /* JUMPING */
                        if (kind < 0) kind = -kind;
                        step = st == 0x09 ? 0.15f : 0.07f;
                        cntf = floorf(l / step);
                        if (cntf > 5.0f) cntf = 5.0f;
                        for (t = 0.0f; t < cntf; t += 1.0f) {
                            float k = t / cntf;
                            e[0] = k * d[0] + b1[0]; e[1] = (d[1] * k + b1[1]) - 1.0f - 0.001f; e[2] = k * d[2] + b1[2];
                            spray_emit(4, e, v, kind, 1.0f);
                        }
                    } else if (h0 > 0.25f || h1 <= 0.25f || hl <= 0.05f) {
                        if ((mv < 0x15 || mv > 0x2C) && h0 < 0.25f && h1 < 0.25f && hl >= 0.075f) {   /* shuffling */
                            if (l > 0.2f) { v[0] *= 0.2f / l; v[1] *= 0.2f / l; v[2] *= 0.2f / l; }
                            v[1] = -v[1]; v3setlen(v, 0.045f); e[0] += 0.1f; v[1] = 0.03f;
                            spray_emit(6, e, v, 1, 1.0f);
                        }
                    } else {   /* a foot landing */
                        e[1] = b0[1] - 1.0f + 0.005f; v[1] = 0.03f;
                        spray_emit(5, e, v, 1, 1.0f);
                    }
                }
                if (*t294 > 0.0f) *t294 -= 1.0f;
                if (*t294 < 0.0f) *t294 = 0.0f;
                if (*t27c > 0.0f) *t27c -= 1.0f;
                if (*t27c < 0.0f) *t27c = 0.0f;
            } else {   /* the hips */
                if (*t294 <= 0.0f) {
                    sp_at(e, b0, -0.001f);
                    v[0] = d[0]; v[1] = d[1] * 0.1f; v[2] = d[2];
                    if (!(st == 0x09 && s_sp_state[f] == 0x09 && mount != 3 && (s_sp_mount[f] == 2 || s_sp_mount[f] == 0) && h0 < 0.5f && l > 0.05f)) {
                        if ((h0 <= 0.35f && h1 > 0.35f) || (st == 0x0F && s_sp_state[f] != 0x0F)) sp_ring(f, 10, 1);   /* HIT_BY_GROUND_STOMP */
                        else if (splat == 1 && s_sp_splat[f] != 1) spray_emit(11, e, v, 2, 1.0f);
                    } else {   /* sliding low, stunned: a trail */
                        float cntf = floorf(l * 50.0f), t;
                        v[0] *= 0.025f; v[2] *= 0.025f; v[1] = 0.035f;
                        for (t = 0.0f; t < cntf; t += 1.0f) {
                            float k = t / cntf;
                            e[0] = k * d[0] + b0[0]; e[1] = (k * d[1] + b0[1]) - 1.0f - 0.01f; e[2] = k * d[2] + b0[2];
                            spray_emit(8, e, v, 1, 1.0f);
                        }
                        *t294 = 1.0f;
                    }
                }
                if (*t294 > 0.0f) *t294 -= 1.0f;
                if (*t294 < 0.0f) *t294 = 0.0f;
            }
        }
    next:
        s_sp_state[f] = MEM8(p + 0x33); s_sp_mount[f] = MEM8(p + 0x4B); s_sp_splat[f] = MEM8(p + 0x40);
    }
}
/* 0x26FD40: the motion, a live frame */
static void spray_move(void)
{
    int gi, i;
    for (gi = 0; gi < s_spray_count; gi++) {
        SprayG *g = &s_spray[gi];
        int dead = 0;
        if (!g->n || g->age < 0) continue;
        g->age++;
        for (i = 0; i < g->n; i++) {
            SprayP *q = &g->q[i];
            if (q->a <= 0.0f) { dead++; continue; }
            q->p[0] += q->v[0]; q->p[1] += q->v[1]; q->p[2] += q->v[2];
            if (q->type < 5) {
                q->v[1] -= 0.00272f;
                if (q->p[1] < g->floor) { q->a = -1.0f; dead++; }
            } else {
                q->v[1] -= 0.0015f;
                q->a *= 0.975f;
                if (q->p[1] < g->floor - 0.5f || q->a < 0.05f) { q->a = -1.0f; dead++; }
                else { q->sx *= 1.03f; q->sy *= 1.03f; }
            }
        }
        if (dead == g->n) { g->n = 0; g->age = -1; }
    }
}
/* 0x26F350 / 0x26F520: the clumps (types 0-2), opaque */
static void spray_draw_clumps(void)
{
    const int16_t *cfg = xs(X_SPRAY_CFG, 3);
    int gi, i;
    if (!cfg) return;
    for (gi = 0; gi < s_spray_count; gi++) {
        const SprayG *g = &s_spray[gi];
        for (i = 0; i < g->n; i++) {
            const SprayP *q = &g->q[i];
            if (q->a <= 0.0f || q->type > 2) continue;
            at_stage(); d2s_w_translate(q->p[0], q->p[1], q->p[2]);
            d2s_w_rot_x(((uint32_t)g->age * 0x71Cu) & 0xFFFFu);
            d2s_w_rot_z(((uint32_t)g->age * 0x38Eu) & 0xFFFFu);
            d2s_w_scale(0.5f * q->sx);
            d2s_draw_opaque((uint16_t)cfg[q->type]);
        }
    }
    at_stage();
}
/* 0x2718E0 / 0x271540: streaks and puffs, lit by distance, as point sprites */
static uint32_t spray_light(const float *pw, float a)
{
    const float *L = (const float *)xb(X_SPRAY_LIGHT, 0x60);
    float c[3], f1, f2, dx, dy, dz;
    int k;
    if (!L) return 0xFFFFFFFFu;
    /* 0x7AE1C4 offset, 0x7AE1E4 ambient (+0x20), 0x7AE204 / 0x7AE214 points (+0x40 / +0x50), 0x7AE2BC colour, 0x7AE2CC scale */
    {
        const float *amb = L + 8, *p1 = L + 16, *p2 = L + 20;
        const float *col = (const float *)xb(0x7AE2BCu, 16), *sc = (const float *)xb(0x7AE2CCu, 4);
        if (!col || !sc) return 0xFFFFFFFFu;
        dx = pw[0] - p1[0]; dy = pw[1] - p1[1]; dz = pw[2] - p1[2];
        f1 = (sqrtf(dx * dx + dy * dy + dz * dz) - L[0]) * sc[0];
        dx = pw[0] - p2[0]; dy = pw[1] - p2[1]; dz = pw[2] - p2[2];
        f2 = (sqrtf(dx * dx + dy * dy + dz * dz) - L[0]) * sc[0];
        f1 = f1 < 0.0f ? 0.0f : f1 > 1.0f ? 1.0f : f1;
        f2 = f2 < 0.0f ? 0.0f : f2 > 1.0f ? 1.0f : f2;
        for (k = 0; k < 3; k++) {
            c[k] = col[k] * f1 + col[k] * f2 + amb[k];
            c[k] = c[k] < 0.0f ? 0.0f : c[k] > 1.0f ? 1.0f : c[k];
        }
    }
    if (a < 0.0f) a = 0.0f; if (a > 1.0f) a = 1.0f;
    return ((uint32_t)(a * 255.0f) << 24) | ((uint32_t)(c[0] * 255.0f) << 16) | ((uint32_t)(c[1] * 255.0f) << 8) | (uint32_t)(c[2] * 255.0f);
}
static void spray_draw(void)
{
    static const uint32_t k_tex[3] = { 0x23, 0x24, 0x1D };   /* type 3, type 4, puffs */
    float fov = MEMF(0x598B1Cu), per;
    D2SPoints pt;
    int pass, gi, i, n = 0;
    if (!s_spray_buf) s_spray_buf = xbox_HeapAllocHigh(N_SPRAY_G * 7u * 16u, 16);
    if (!s_spray_buf || s_area == 0) return;
    for (gi = 0; gi < s_spray_count; gi++)
        for (i = 0; i < s_spray[gi].n; i++) if (s_spray[gi].q[i].a > 0.0f && s_spray[gi].q[i].type > 2) n++;
    if (!n) return;
    per = fov > 0.01f ? 1.0f / (2.0f * tanf(fov * 0.5f)) : 1.0f;   /* a world width as a point size */
    pt.size = 0.1f; pt.min = 0.0f; pt.max = 512.0f;
    pt.a = 0.0f; pt.b = 0.0f; pt.c = 1.0f;
    pt.src = 0x302; pt.dst = 0x303; pt.tex_colour = 0;
    d2s_points_begin(&pt);
    n = 0;
    for (pass = 0; pass < 3; pass++)
        for (gi = 0; gi < s_spray_count; gi++)
            for (i = 0; i < s_spray[gi].n; i++) {
                const SprayP *q = &s_spray[gi].q[i];
                float w[3], ps[3], size, a;
                uint32_t col, at;
                if (q->a <= 0.0f || q->type <= 2) continue;
                if ((pass == 0 && q->type != 3) || (pass == 1 && q->type != 4) || (pass == 2 && q->type < 5)) continue;
                ps[0] = q->p[0]; ps[1] = q->p[1] + 1.0f; ps[2] = q->p[2];   /* DOA2U's render space (the stage's + 1) */
                d2s_to_world(&s_stage, q->p, w);
                size = (q->type < 5 ? 0.15f * q->sx : 0.5f * (q->sx + q->sy)) * s_spray_w;
                a = q->type < 5 ? 0.75f : q->a;
                col = spray_light(ps, a);
                at = s_spray_buf + (uint32_t)(n % (N_SPRAY_G * 7)) * 16u;
                memcpy((void *)XBOX_PTR(at), w, 12);
                MEM32(at + 12) = col;
                d2s_points_size(size * per);
                d2s_points_draw(d2s_tex_at(k_tex[pass]), at, 1);
                n++;
            }
    d2s_points_end();
}
/* setup (0x1EAA20 at Init; its 0x286480 calls set objects 509-511's colour
 * to 0.85: not done, DOA3's stage lights light them): object 0x188's width */
static void spray_setup(void)
{
    uint32_t o = d2s_obj_at(0x188);
    spray_reset();
    if (o) {
        uint32_t nv = MEM32(o + 0x10), vb = MEM32(o + 0x14), d = vb ? MEM32(vb + 4) & 0x03FFFFFFu : 0, k;
        float mn = 1e9f, mx = -1e9f, mny = 1e9f, mxy = -1e9f;
        for (k = 0; d && k < nv && k < 64; k++) {
            float x = MEMF(d + k * 0x20u), y = MEMF(d + k * 0x20u + 4u);
            if (x < mn) mn = x; if (x > mx) mx = x;
            if (y < mny) mny = y; if (y > mxy) mxy = y;
        }
        if (mx > mn) s_spray_w = 0.5f * ((mx - mn) + (mxy > mny ? mxy - mny : mx - mn));
        if (d2s_test()) {
            fprintf(stderr, TAG " spray: object 0x188 %u vertices, width %.3f (1 when it has none: DOA3's copy of the quad is empty)\n", nv, s_spray_w);
            fflush(stderr);
        }
    }
}

/* ── the walkway floor's reflection ───────────────────────────────────
 * DOA2U (extra effect 0, DrawKokuAnUpperReflection 0x1EF6D0 -> 0x1EE9C0,
 * unless the area state is 2): the camera mirrored about the fighters'
 * mean ground height (0x279D60: each shown fighter's SampleHeight, else 1)
 * renders into a 512 x 256 target (0x1EB030 -> 0x279C00) cleared to 0
 * (0x27A430): the fighters (0x5B9C0, flags 0x900) under their lights, then
 * under the stage's own lights the panels' frames (0x1E9040: object 0x1CB
 * at each whole panel), 0x1E8600 (objects 0x143-0x14F), the 5 objects of
 * 0x74FF50, 0x1EA290 (object 0xFD at 8 places), the 16 of 0x74FEF0 at 1
 * and 0x1EDBA0 (the 8 walkway halos, object 0x94, 0.3 toward the eye,
 * additive). Then the floor's 13 effect objects (0x96 .. 0xA1, stage
 * space) are drawn with it (0x27A760: its own vertex shader 0x7AF4D0 /
 * 0x7AF4E0, oT0 the target through the mirrored camera; colour the
 * target's, alpha its alpha * TFACTOR 0.275, blend SRCALPHA / INVSRCALPHA,
 * no z writes). DOA2U refreshes the target every frame unless its draw
 * budget is high (every 8 or 10): every frame here.
 * The port runs that sequence through d2s_mirror.c (DOA2U's method, the
 * rule for every 2U stage's reflections: guide 14). The shader comes from
 * the player's DOA2.xbe (DOA3 has none like it). The target is ours, 512
 * x 256 as DOA2U's, scaled by the Reflection resolution setting. Before
 * 2026-12-08 the port ran DOA3's water pass 0xE31E0, which mirrors the
 * world under the real view: the scene and the fighters came out black.
 * The host's vertex path divides T0 by q per vertex and D3D11 then
 * interpolated it perspective-correctly, which bent the picture into
 * chevrons over the floor's coarse triangles: marker 0xAF (set by
 * d2s_mirror_floor_begin) has it draw these screen-linear. */
#define X_FLOOR_DECL   0x7AF4D0u   /* DOA2U's floor shader (StageSlot_CreateVertexShader 0x279B30): declaration */
#define X_FLOOR_PROG   0x7AF4E0u   /* and program, 14 instructions */
#define A_LIST_END     0xB58A78u   /* the frame's last render list's end */
#define REFL_LIST_SIZE 0x40000u
#define REFL_OBJ_ROOM  0x400u
#define DBG_NOREFL     0x8000u      /* as yozakura.c's */
#define X_REFL_5       0x74FF50u    /* 5 u16 */
#define X_REFL_16      0x74FEF0u    /* 16 {u16 object, fade} */
void sub_00180730_gen(void);
static const uint16_t k_floor[13] = { 0x96, 0x99, 0x9C, 0x9F, 0xA6, 0xA7, 0xA8, 0xA9, 0x98, 0x9B, 0x9E, 0xA0, 0xA1 };
static D2SMirror s_mir;
static uint32_t s_refl_list, s_refl_vsh;
static int s_refl_ready = -1;

static void refl_alloc(void)
{
    s_refl_list = xbox_HeapAllocHigh(REFL_LIST_SIZE, 16);
    if (!s_refl_list || !d2s_mirror_create(&s_mir, 9, 8)) {   /* 512 x 256, as DOA2U's */
        fprintf(stderr, TAG " could not allocate the floor's reflection: the walkway has none\n");
        fflush(stderr);
        s_refl_list = 0;
    }
}
static int refl_setup(void)
{
    if (s_refl_ready >= 0) return s_refl_ready;
    s_refl_ready = 0;
    if (!s_refl_list) return 0;
    s_refl_vsh = d2s_vsh_create(X_FLOOR_DECL, 16u, X_FLOOR_PROG);
    if (d2s_test()) {
        fprintf(stderr, TAG " floor reflection: target %08X, floor shader %08X\n", s_mir.hdr, s_refl_vsh);
        fflush(stderr);
    }
    if (!s_refl_vsh) return 0;
    s_refl_ready = 1;
    return 1;
}

/* the mirrored scene's objects go to our list (drawn when it runs) */
static void rput(uint32_t id)
{
    if (MEM32(A_LIST_END) + REFL_OBJ_ROOM > s_refl_list + REFL_LIST_SIZE) return;
    d2s_w_apply();
    d2s_draw_object(d2s_obj_at(id), 1.0f);
}
static void refl_scenery(void)
{
    const uint8_t *e = xb(X_PANELS, N_PANELS * 0x1Cu), *w = xb(X_HALOS_WALK, 8u * 0x14u);
    const int16_t *g;
    const float *v;
    int i;
    for (i = 0; e && i < N_PANELS; i++, e += 0x1C) {   /* 0x1E9040 */
        float p[3]; uint32_t ry;
        if (s_pbroken[i] == 1) continue;
        memcpy(p, e, 12); memcpy(&ry, e + 0x10, 4);
        at_stage(); d2s_w_translate(p[0], p[1], p[2]); d2s_w_rot_y(ry);
        rput(0x1CB);
    }
    at_stage();
    for (i = 0; i < 13; i++) rput(0x143u + (uint32_t)i);   /* 0x1E8600 */
    if ((g = xs(X_REFL_5, 5)) != NULL) for (i = 0; i < 5; i++) rput((uint16_t)g[i]);
    if ((v = (const float *)doa2u_xbe_at(0x750D18u, 8u * 16u)) != NULL)   /* 0x1EA290 */
        for (i = 0; i < 8; i++) { at_stage(); d2s_w_translate(v[i * 4], v[i * 4 + 1], v[i * 4 + 2]); rput(0xFD); }
    at_stage();
    if ((g = xs(X_REFL_16, 32)) != NULL) for (i = 0; i < 16; i++) rput((uint16_t)g[i * 2]);
    if (w) {   /* 0x1EDBA0 */
        d2s_set_blend(0x302, 1);
        for (i = 0; i < 8; i++) {
            float p[3], t[3], l;
            memcpy(p, w + i * 0x14, 12);
            t[0] = d2s_eye[0] - p[0]; t[1] = d2s_eye[1] - p[1]; t[2] = d2s_eye[2] - p[2];
            l = sqrtf(t[0] * t[0] + t[1] * t[1] + t[2] * t[2]);
            at_stage(); d2s_w_translate(p[0], p[1], p[2]);
            if (l > 1e-6f) d2s_w_translate(t[0] * 0.3f / l, t[1] * 0.3f / l, t[2] * 0.3f / l);
            d2s_w_rot_y(d2s_yaw);
            rput(0x94);
        }
        d2s_set_blend(0x302, 0x303);
    }
    at_stage();
}

/* 0x1EE9C0 */
static void floor_reflect(void)
{
    uint32_t saved_end, end;
    float h = 0.0f;
    int f, i;
    if ((d2s_dbg() & DBG_NOREFL) || !d2s_objs || !refl_setup() || !d2s_obj_at(k_floor[0])) return;
    for (f = 0; f < 2; f++) {   /* 0x279D60 */
        float p[3];
        uint32_t r = D2S_PLAYERS + (uint32_t)f * 0x68u;
        p[0] = MEMF(r + 4); p[2] = MEMF(r + 0xC);
        h += d2s_fighter_shown(f) ? d2s_ground_height(p[0], p[2]) : 1.0f;
    }
    h *= 0.5f;
    d2s_mirror_begin(&s_mir, h, 0, D2S_MIRROR_FLOOR);
    if (s_mir.on) {
        d2s_mirror_fighters(&s_mir, s_refl_list);   /* 0x5B9C0(0 / 1, 0x900) */
        lights_base();                              /* the stage's lights (0xE37338) */
        d2s_set_blend(0x302, 0x303);
        saved_end = MEM32(A_LIST_END);
        MEM32(A_LIST_END) = s_refl_list;
        refl_scenery();
        end = MEM32(A_LIST_END);
        MEM32(A_LIST_END) = saved_end;
        if (end != s_refl_list) {
            PUSH32(esp, end);
            eax = s_refl_list;
            PUSH32(esp, 0); sub_00180730_gen();
            esp += 4;
        }
    }
    d2s_mirror_end(&s_mir);
    d2s_mirror_floor_begin(&s_mir, s_refl_vsh, &s_stage, 0.275f);
    for (i = 0; i < 13; i++) d2s_mirror_object(d2s_obj_at(k_floor[i]), &s_stage);
    d2s_mirror_floor_end();
    if (d2s_test()) {
        static unsigned s_n;
        if ((s_n++ % 600u) == 0) { fprintf(stderr, TAG " floor reflection: mirror at %.3f\n", h); fflush(stderr); }
    }
}

/* DrawKokuAnParticles (0x1EE7B0, extra effect 3): the falling snow,... */
static int s_late_live;
/* extra effect 0 (DrawKokuAnUpperReflection 0x1EF6D0): DOA3's hook 0xC58A88 */
static void nk_fx0(void)
{
    if (!s_ready) return;
    if (s_state != 2) floor_reflect();
}
/* extra effect 3 (DrawKokuAnParticles 0x1EE7B0): DOA3's hook 0xAD8A70 */
static void nk_fx3(void)
{
    if (!s_ready) return;
    if (s_late_live) snow_frame();   /* 0x1ED780, not while StageAnimFrozen */
    s_late_live = 0;
    snow_draw();
    draw_lantern_glows();   /* 0x1ED970 */
    spray_draw();           /* 0x2718E0 */
    breath_draw();          /* StageParticles_Draw 0x1A7E40 */
}

/* Init (0x1EFA50), what is ported of it */
/* ── the paper panels and the fall to the courtyard ────────────────────
 * The walkway's paper panels (0x74FF90, 0x1C bytes {x, y, z, w, y angle,
 * fade, fade, type, broken, s16 partner}; 0-23 whole, 24-35 the courtyard
 * side's already-broken ones) are DOA2U's fall-over walls (0x14, here
 * DOA3's 0x18). ProcessKokuAnPanelBreaks (0x1EF1A0, both draw lists): on
 * the walkway, the first fighter in the over-the-wall fall (splat state 4)
 * picks the panel nearest {its wall point x, its y, z} among 0-23 and, if
 * it is whole, the next frame BreakKokuAnPanel (0x1EECD0) breaks it and
 * its partner (+0x1A): 14 pieces each (offsets / angles 0x750380, objects
 * 0x750508; not turned by the panel's angle, as DOA2U) thrown along the
 * panel's -z (0.075) with a little random speed and spin (+-5 degrees a
 * frame), falling 0.00272 a frame for 5 s or until under -2 (0x1EB560),
 * drawn opaque (0x1EB7B0); stage SE record 148 at the panel; both pads'
 * rumble pattern 0x2B6 (rumble_start: the shared d2s_fx_rumble);
 * and the wall the panel lies on (0x1EE580: the wall whose ends are most
 * opposite seen from it) becomes 0x16, the open spaces' type (DOA3's
 * pass-through 0xE, as the converter maps them): the broken doorway is
 * open space, whatever broke it (a fall through it or a side hit that
 * leaves the fighter on the walkway). Panels are whole again at Init.
 * The fall: DOA3 gives the over-the-wall fall on the 0x18 walls of the
 * walkway (recomp_manual.c: 0xABAE0 approves stage 0x57 there, and
 * StartWallSplatReactions runs Lorelei's branch with DOA2U's Koku An
 * moves, the knock carrying the fighter on through the paper); the open
 * spaces between doors (DOA2U 0x16) are DOA3's pass-through 0xE
 * (doa2u_stage.c), where the knock carries the fighter on with no splat.
 * Either sets 0x9B26BC (DOA2U's FallingState FALLING); that is not the
 * fall yet. DOA3's transition is DOA2U's and runs as it is: the stage fall
 * starts only once the danger floor is under the whole fighter (Player +0x51
 * = 0xF, DetectStageFall 0xA77B0), and the switch to the courtyard (DOA2U's
 * type 2: same space, SubStageID 1) comes when the faller is down to the
 * walkway's ground (ProcessStageTransition 0xA72A0 -> ApplyStageTierSwitch
 * 0xA8510: nk_tier_switch, d2s_set_area, the side's TransitionID kept,
 * GetNextTransitionID 0x1441B0). Then DOA3's phase 2 predicts the landing,
 * its cameras take the transition state, and the other fighter jumps down
 * as DOA2U's (recomp_manual.c 0xA6F80 / 0xA2AF0: nk_jump_anchor). Later
 * rounds stay in the courtyard (DOA3 keeps its tier). */
#define X_PANEL_PIECES 0x750380u   /* 14 {x, y, z, ?, x / y / z angles}, 0x1C each */
#define X_PANEL_OBJS   0x750508u   /* 14 u16 */
#define A_WALL_POINT   0x9B2694u   /* DOA3: a fighter's wall point {x, ?, z} 0x10 apart (ClassifyWallSplatOnWallHit) */
#define A_TIER_DONE    0xC59862u
typedef struct { float p[3], v[3]; int32_t r[3]; float spin[3]; uint32_t obj; int life, on; } Debris;
static Debris s_deb[2][14];
static int s_pend_f = 2, s_pend_k;   /* 0xE37D04 bytes 2 / 3 */
static int s_edge_f = -1;   /* the fall edges' fighter (fall_edges) */
static int s_trans_id;      /* DOA2U's TransitionID (0x87D570): the side fallen from, 1-3 */
static uint32_t s_wall_mod[8]; static uint8_t s_wall_was[8]; static int s_nwall_mod;

/* The break's rumble: BreakKokuAnPanel 0x1EEF6F calls
 * StartRumbleNoSource(f, 0x2B6, 6, 0, 0) for fighters 0 and 1; the shared
 * rumble (d2s_fx_rumble.c) plays DOA2U's pattern from DOA2.xbe and steps it
 * once a live frame (rollback.490: was a copy of the pattern here). */
static void rumble_start(void)
{
    int f;
    for (f = 0; f < 2; f++) d2s_fx_rumble_start(f, 0x2B6, NULL, 6, 0, 0);
    if (d2s_test()) { fprintf(stderr, TAG " rumble 0x2B6 started, pad 0 option %u\n", MEM8(0x59D0D6u)); fflush(stderr); }
}

static void panels_reset(void)
{
    const uint8_t *e = xb(X_PANELS, N_PANELS * 0x1Cu);
    int i;
    for (i = 0; i < N_PANELS; i++) s_pbroken[i] = e ? e[i * 0x1C + 0x19] : 0;
    memset(s_deb, 0, sizeof s_deb);
    s_pend_f = 2;
    s_edge_f = -1;
    s_trans_id = 0;
    /* the walls a break retyped: the converted dat is kept for the load */
    for (i = 0; i < s_nwall_mod; i++) MEM8(s_wall_mod[i] + 6) = s_wall_was[i];
    s_nwall_mod = 0;
}
static void panel_debris(Debris *d, int k, const float *push)
{
    const uint8_t *e = xb(X_PANELS + (uint32_t)k * 0x1Cu, 0x1C), *pc = xb(X_PANEL_PIECES, 14u * 0x1Cu);
    const int16_t *ob = xs(X_PANEL_OBJS, 14);
    float pp[3]; uint32_t yaw;
    int i, j;
    if (!e || !pc || !ob) return;
    memcpy(pp, e, 12); memcpy(&yaw, e + 0x10, 4);
    for (i = 0; i < 14; i++) {
        float o[3]; int32_t a[3];
        memcpy(o, pc + i * 0x1C, 12); memcpy(a, pc + i * 0x1C + 0x10, 12);
        for (j = 0; j < 3; j++) d[i].p[j] = pp[j] + o[j];
        d[i].r[0] = a[0]; d[i].r[1] = (int32_t)yaw - a[1]; d[i].r[2] = a[2];
        for (j = 0; j < 3; j++) d[i].spin[j] = rndf() * 10.0f - 5.0f;
        d[i].v[0] = (rndf() - 0.5f) * 0.05f + push[0] * 0.1f;
        d[i].v[1] = rndf() * 0.025f;
        d[i].v[2] = (rndf() - 0.5f) * 0.05f + push[2] * 0.1f;
        d[i].obj = (uint16_t)ob[i % 14];
        d[i].life = FPS * 5;
        d[i].on = 1;
    }
}
/* 0x1EE580(pos, 1): the wall the panel lies on, 0x16 (DOA3 0xE: open space,
 * as the spaces between the doors; it was 8, a solid wall with no splat) */
static void panel_wall(const float *pp)
{
    uint32_t n = MEM32(0x9B810Cu), defs = MEM32(0x9B8104u), verts = MEM32(0x9B80F8u), i, best = 0;
    float lo = 1.0f;
    for (i = 0; i < n; i++) {
        uint32_t d = defs + i * 8u, a = MEM16(d), b = MEM16(d + 2);
        float ax = MEMF(verts + a * 8u) - pp[0], az = MEMF(verts + a * 8u + 4u) - pp[2];
        float bx = MEMF(verts + b * 8u) - pp[0], bz = MEMF(verts + b * 8u + 4u) - pp[2];
        float la = sqrtf(ax * ax + az * az), lb = sqrtf(bx * bx + bz * bz), dot;
        if (la < 1e-6f || lb < 1e-6f) continue;
        dot = (ax * bx + az * bz) / (la * lb);
        if (dot < lo) { lo = dot; best = d; if (dot <= -1.0f) break; }
    }
    if (!best) return;
    if (s_nwall_mod < 8) { s_wall_mod[s_nwall_mod] = best; s_wall_was[s_nwall_mod++] = MEM8(best + 6); }
    MEM8(best + 6) = 0x0E;
}
/* BreakKokuAnPanel 0x1EECD0 */
static void panel_break(int k)
{
    const uint8_t *e = xb(X_PANELS + (uint32_t)k * 0x1Cu, 0x1C);
    float pp[4], push[3];
    uint32_t yaw; int16_t partner;
    D2SMat save = d2s_w;
    int j;
    if (!e) return;
    memcpy(pp, e, 16); memcpy(&yaw, e + 0x10, 4); memcpy(&partner, e + 0x1A, 2);
    s_pbroken[k] = 1;
    memset(&d2s_w, 0, sizeof d2s_w);
    d2s_w.m[0] = d2s_w.m[5] = d2s_w.m[10] = d2s_w.m[15] = 1.0f;
    d2s_w_rot_y(yaw);
    for (j = 0; j < 3; j++) push[j] = -0.75f * d2s_w.m[8 + j];
    d2s_w = save;
    panel_debris(s_deb[0], k, push);
    if (partner >= 0 && partner < N_PANELS) { s_pbroken[partner] = 1; panel_debris(s_deb[1], partner, push); }
    d2s_se_trigger(148, pp);
    rumble_start();
    panel_wall(pp);
    if (d2s_test()) {
        fprintf(stderr, TAG " panel %d broken (partner %d) at %.2f %.2f %.2f\n", k, partner, pp[0], pp[1], pp[2]);
        fflush(stderr);
    }
}
/* ProcessKokuAnPanelBreaks 0x1EF1A0 (not while paused) */
static void panels_frame(int live)
{
    int f, g, i;
    if (!live || MEM8(A_PAUSED) == 1) return;
    if (s_pend_f < 2 && !s_pbroken[s_pend_k]) panel_break(s_pend_k);
    s_pend_f = 2;
    for (g = 0; g < 2; g++)
        for (i = 0; i < 14; i++) {   /* 0x1EB560 */
            Debris *d = &s_deb[g][i];
            int j;
            if (!d->on) continue;
            for (j = 0; j < 3; j++) { d->p[j] += d->v[j]; d->r[j] += (int32_t)(d->spin[j] * 182.04445f); }
            d->v[1] -= 0.00272f;
            if (d->v[1] < 0.0f && d->p[1] < -2.0f) d->on = 0;
            if (--d->life < 0) d->on = 0;
        }
    if (s_area != 0) return;
    for (f = 0; f < 2; f++) {
        uint32_t p = D2S_PLAYERS + (uint32_t)f * 0x68u;
        const uint8_t *e = xb(X_PANELS, 24u * 0x1Cu);
        float w[3], best = 500.0f;
        int k = -1;
        if (MEM8(p + 0x40) != 4) continue;
        w[0] = MEMF(A_WALL_POINT + (uint32_t)f * 0x10u); w[1] = MEMF(p + 8); w[2] = MEMF(A_WALL_POINT + (uint32_t)f * 0x10u + 8u);
        for (i = 0; e && i < 24; i++) {
            float q[3], dx, dy, dz, dd;
            memcpy(q, e + i * 0x1C, 12);
            dx = w[0] - q[0]; dy = w[1] - q[1]; dz = w[2] - q[2];
            dd = sqrtf(dx * dx + dy * dy + dz * dz);
            if (dd < best) { best = dd; k = i; }
        }
        if (k >= 0 && !s_pbroken[k]) { s_pend_f = f; s_pend_k = k; }
        break;
    }
}
/* 0x1EB7B0 */
static void draw_debris(void)
{
    int g, i;
    d2s_set_blend(0x302, 0x303);
    for (g = 0; g < 2; g++)
        for (i = 0; i < 14; i++) {
            const Debris *d = &s_deb[g][i];
            if (!d->on) continue;
            at_stage(); d2s_w_translate(d->p[0], d->p[1], d->p[2]);
            d2s_w_rot_z((uint32_t)d->r[2] & 0xFFFFu); d2s_w_rot_y((uint32_t)d->r[1] & 0xFFFFu); d2s_w_rot_x((uint32_t)d->r[0] & 0xFFFFu);
            put(d->obj, 1.0f);
        }
    at_stage();
}
/* The fall edges (QueryStageBoundaryAndDangerWalls 0x105380, Koku An while
 * FALLING on the walkway): two segments at 0x440E28 {x0, z0, x1, z1} tested
 * by FUN_00101500 (a point past a segment, within its length: penetration
 * and the wall angle) through FUN_00101620, wall type 0x19: they keep the
 * faller out of the courtyard's two corners by the walkway. Here the faller
 * is pushed back out of them until its fall ends, and on an air trajectory
 * the part of its air velocity into the edge is reflected at half speed, as
 * DOA2U does (DOA3's air velocity is DOA2U's, at 0x5CE7D8 / 0x5CE764). */
#define X_FALL_EDGES 0x440E28u
#define A_AIR_VX 0x5CE7D8u   /* float a fighter: the air velocity x (DOA2U AirVelocityX 0x8A97E8) */
#define A_AIR_VZ 0x5CE764u   /* ... z (DOA2U AirVelocityZ 0x8A9774) */
static void fall_edges(int live)
{
    const float *e = (const float *)xb(X_FALL_EDGES, 32);
    uint32_t p;
    int i;
    if (s_edge_f < 0 || !live || MEM8(A_PAUSED) == 1 || !e) return;
    p = D2S_PLAYERS + (uint32_t)s_edge_f * 0x68u;
    if (MEM8(0x9B26BCu + (uint32_t)s_edge_f) != 1) { s_edge_f = -1; return; }   /* FALLING */
    for (i = 0; i < 2; i++) {
        const float *s = e + i * 4;
        float dx = s[2] - s[0], dz = s[3] - s[1], len = sqrtf(dx * dx + dz * dz), sn, cs, px, pz, along, pen;
        if (len < 1e-6f) continue;
        sn = dx / len; cs = dz / len;   /* FixedAtan2(dx, dz) */
        px = MEMF(p + 4) - s[0]; pz = MEMF(p + 0xC) - s[1];
        along = sn * px + cs * pz;
        pen = cs * px - sn * pz;
        if (along < 0.0f || along > len || pen <= 0.0f) continue;
        MEMF(p + 4) -= pen * cs;
        MEMF(p + 0xC) += pen * sn;
        /* 0x105380: a fighter on an air trajectory (IsFighterOnAirTrajectory
         * 0xF3080, DOA3 0xA28C0: EDI the fighter, AL) moving into the edge has
         * that part of its air velocity (DOA2U 0x8A97E8 / 0x8A9774, DOA3
         * 0x5CE7D8 / 0x5CE764) reflected at half speed */
        {
            uint32_t sv[4] = { eax, ecx, edx, edi };
            float vx = MEMF(A_AIR_VX + (uint32_t)s_edge_f * 4u), vz = MEMF(A_AIR_VZ + (uint32_t)s_edge_f * 4u);
            float n = cs * vx - sn * vz;   /* into the edge */
            int air;
            edi = (uint32_t)s_edge_f;
            PUSH32(esp, 0); sub_000A28C0();
            air = LO8(eax) != 0;
            eax = sv[0]; ecx = sv[1]; edx = sv[2]; edi = sv[3];
            if (air && n > 0.0f) {
                MEMF(A_AIR_VX + (uint32_t)s_edge_f * 4u) = vx - 1.5f * n * cs;
                MEMF(A_AIR_VZ + (uint32_t)s_edge_f * 4u) = vz + 1.5f * n * sn;
            }
        }
        if (d2s_test()) { fprintf(stderr, TAG " fall edge %d: fighter %d pushed %.2f\n", i, s_edge_f, pen); fflush(stderr); }
    }
}
/* GetNextTransitionID 0x1441B0, Koku An: the side of the courtyard fallen to */
static int trans_side(float x, float z)
{
    if (x >= -3.5f) return z <= x - 7.0f ? 3 : 2;
    return z <= -x - 14.0f ? 1 : 2;
}
/* The fall edges hold the fighter FALLING on the walkway (DOA2U's Koku An
 * case of QueryStageBoundaryAndDangerWalls: falling in SubStageID 0). */
static void fall_frame(int live)
{
    int f;
    fall_edges(live);
    if (!live || MEM8(A_PAUSED) == 1 || s_area != 0 || MEM8(A_TIER_DONE)) return;
    for (f = 0; f < 2 && s_edge_f < 0; f++)
        if (MEM8(0x9B26BCu + (uint32_t)f) == 1) s_edge_f = f;
}
/* ApplyStageTierSwitch (0xA8510) on Koku An's walkway: DOA2U's FUN_00102DC0
 * for Koku An (type 2: the same space, SubStageID 1). The fall itself is
 * DOA3's, which is DOA2U's: a fighter knocked or thrown through a panel or
 * an open space is FALLING (0x9B26BC), but its stage fall starts only once
 * the danger floor is under all of it (DetectStageFall 0xA77B0, DOA2U
 * 0x107FD0: Player +0x51, DOA2U Fighter +0x55, is 0xF: ProcessFighterWall-
 * Contacts 0x93210 / DOA2U CollideWithStages 0xEA080 OR in a bit for each of
 * the nine skeleton probes (bones 2 1 9 3 13 7 14 8 0, bits 8 4 2 1 8 8 4 4 8)
 * over a floor value past the ring, DOA2U's 15, the converted 8, that has a
 * wall by it); landing on the walkway first ends the fall. The faller
 * (0x59301C, DOA2U TransitionState) then falls until it is down to the ground
 * under it plus the stage's drop (Koku An's TransitionDefinitions 0x6A7E98
 * row: 0.0; DOA3's 0x21FC58 has no row, 0.0 too) and ProcessStageTransition
 * (0xA72A0, DOA2U 0x108200) calls this; after it the tier is done, its
 * transition phase 2 predicts the landing (0xA1F00, DOA2U 0xF63F0) and the
 * cameras ask for their state 6 at the tier change (0x244C0, DOA2U
 * StageTransitionPhase 1). 1 = done here. */
static unsigned s_fall_no;   /* falls so far: a fall camera shot belongs to one */
int nk_tier_switch(void)
{
    uint32_t f, p;
    float x, z;
    if (d2s_current() != D2S_KOKUAN || d2s_area(D2S_KOKUAN) != 0) return 0;
    f = MEM8(0x59301Cu) & 1u;
    p = D2S_PLAYERS + f * 0x68u;
    x = MEMF(p + 4); z = MEMF(p + 0xC);
    s_trans_id = trans_side(x, z);   /* GetNextTransitionID 0x1441B0 */
    s_fall_no++;
    MEM8(0x9B273Au) = 0; MEM32(0x9B25ACu) = 0;   /* as 0xA8510 */
    d2s_set_area(D2S_KOKUAN, 1);
    s_area = 1;
    if (d2s_test()) {
        fprintf(stderr, TAG " fall: fighter %u at %.2f %.2f %.2f; the courtyard's ground, transition %d\n",
                f, x, MEMF(p + 8), z, s_trans_id);
        fflush(stderr);
    }
    return 1;
}
int nk_transition_active(void)
{
    return d2s_current() == D2S_KOKUAN && d2s_area(D2S_KOKUAN) != 0 && MEM8(A_TIER_DONE) == 1;
}
/* FUN_0014B010 for Koku An, 0x1E92C0 / 0x1E9210: the jumper's start is the
 * anchor of the side's table (0x750528 8, 0x7505A8 7, 0x750618 7: {x, y, z,
 * w}, just over the courtyard past the panels) nearest the point kept at
 * the fall's start (0x9B26C4, FUN_000AB3D0); 0x9B2832 set has DOA3's
 * 0xA6F80 put the jumper there (and its ground, 0x5CE7F0). DOA2U skips it
 * in cutscenes 0xF / 0x11, which DOA3 does not play. */
void nk_jump_anchor(void)
{
    static const uint32_t tab[3] = { 0x750528u, 0x7505A8u, 0x750618u };
    static const int cnt[3] = { 8, 7, 7 };
    const float *a;
    float x, z, best = 1e6f;
    int t = s_trans_id - 1, i, k = 0;
    if (t < 0 || t > 2 || (a = (const float *)xb(tab[t], (uint32_t)cnt[t] * 16u)) == NULL) { MEM8(0x9B2832u) = 0xFFu; return; }
    if (MEM8(0x9B2832u) != 0xFFu) { x = MEMF(0x9B26C4u); z = MEMF(0x9B26CCu); }
    else { uint32_t p = D2S_PLAYERS + (uint32_t)MEM8(0x59301Cu) % 2u * 0x68u; x = MEMF(p + 4); z = MEMF(p + 0xC); }
    for (i = 0; i < cnt[t]; i++) {
        float dx = a[i * 4] - x, dz = a[i * 4 + 2] - z, d = sqrtf(dx * dx + dz * dz);
        if (d < best) { best = d; k = i; }
    }
    for (i = 0; i < 4; i++) MEMF(0x9B26C4u + (uint32_t)i * 4u) = a[k * 4 + i];
    MEM8(0x9B2832u) = 0;
}
/* The fall's camera. At the tier switch DOA2U asks for camera state 0x1B
 * (SelectCameraStateForBattlePhase 0x3C8D0, when StageTransitionPhase turns 1,
 * which 0x108200 sets with the switch:
 * Koku An is in neither 0x2F120's stages nor 0x2F5E0's table, and outside its
 * cutscenes 0xF / 0x11 0x2F950 says no), ProcessScriptedStageCamera 0x32A90:
 * it picks at random one of the shots of 0x64A560 ({script, keyframes, stage,
 * TransitionID, fighter}, 5 dwords, 0xA8 of them) for stage 0x13 and the
 * TransitionID: two each, 0x649AE0-0x649CC0, one keyframe of 0x5C bytes each:
 * from the faller's landing spot + (4.91, 0.97, -1) (side 1; (0, .97, -4.91)
 * side 2, (-4.91, .97, -1) side 3) at the fighters' middle, or round that
 * middle at 10 degrees, distance 6.09 - 0.02 a frame, turning 0.2 degrees a
 * frame from 20.6 / 100.7 / 190.8; field of view 35.5. It ends when the other
 * fighter jumps down (end condition 5) and the camera returns to its state.
 * The shots write the camera itself (a cut), and the way back is smoothed.
 * DOA3's tier switch puts its camera in its own transition state 6 (0x244C0:
 * 0x23430 and 0x234C0 say no), FUN_00021DD0, whose shots are DOA3's; on Koku
 * An 0x21DD0 runs this instead, with DOA2U's shots read from DOA2.xbe.
 * Keyframe {u8 channel A[4] (kind 0 look-at / 1 position / 2 angles, source,
 * offset mode, every frame), f32 a[3], da[3], u8 B[4], b[3], db[3], u8 mode
 * (UpdatePositionAndRotation 0x34510), u8 roll[4], roll, droll, u8 fov[4],
 * fov, dfov, u8 end[4] (+1 smooth off on leaving), f32 end value}. */
#define X_SHOTS  0x64A560u
#define CAM_SIZE 0xC80u
static struct {
    uint32_t cam;
    int on, kf, n, f;
    uint8_t script[3 * 0x5C];
    float v[2][3], roll, fov, dist;
    int rx, ry;                   /* PositionalData RotationX / Y, CameraDistance */
    unsigned no;                  /* the fall (s_fall_no) */
    uint8_t mode0;                /* the camera's update mode (+0xABD) before the shot */
} s_fc;
static float cam_kf(int i) { float r; memcpy(&r, s_fc.script + s_fc.kf * 0x5C + i * 4, 4); return r; }
static const uint8_t *cam_b(int i) { return s_fc.script + s_fc.kf * 0x5C + i * 4; }
static void cam_load(void)
{
    int i;
    for (i = 0; i < 3; i++) { s_fc.v[0][i] = cam_kf(1 + i); s_fc.v[1][i] = cam_kf(8 + i); }
    s_fc.roll = cam_kf(0x10); s_fc.fov = cam_kf(0x13);
}
static float hip_y(int f) { float b[3]; d2s_bone_pos(f, 0, b); return b[1]; }   /* DOA2U BoneWorldPositions[f][0].y */
/* DOA2U's InStageFall (Fighter +0x54; DOA3 Player +0x50), the flag alone:
 * DetectStageFall sets it on the faller, and on the jumper when its jump
 * takes it over the edge. FallingState (0x9B26BC) is no test: the tier
 * switch sets it on both fighters, and the jump starts only while the
 * jumper's flag is clear (DOA2U 0x1027B0). */
static int in_stage_fall(int f)
{
    return MEM8(D2S_PLAYERS + (uint32_t)f * 0x68u + 0x50u) != 0;
}
static int cam_point(int src, float *o)
{
    int f = s_fc.f, g = f ^ 1;
    uint32_t pf = D2S_PLAYERS + (uint32_t)f * 0x68u, pg = D2S_PLAYERS + (uint32_t)g * 0x68u;
    switch (src) {
    case 2: o[0] = o[1] = o[2] = 0.0f; return 1;
    case 3: o[0] = MEMF(0x5CE8CCu + (uint32_t)f * 0x10u); o[2] = MEMF(0x5CE8D4u + (uint32_t)f * 0x10u);
            o[1] = d2s_ground_height(o[0], o[2]); return 1;   /* AirTargetPositions[faller] (DOA3 0x5CE8CC, 0xA1F00), SampleHeightSimple */
    case 4: o[0] = MEMF(pf + 4); o[1] = hip_y(f); o[2] = MEMF(pf + 0xC); return 1;
    case 5: o[0] = MEMF(pg + 4); o[1] = hip_y(g); o[2] = MEMF(pg + 0xC); return 1;
    case 6: o[0] = (MEMF(pf + 4) + MEMF(pg + 4)) * 0.5f; o[1] = (hip_y(f) + hip_y(g)) * 0.5f;
            o[2] = (MEMF(pf + 0xC) + MEMF(pg + 0xC)) * 0.5f; return 1;
    }
    return 0;
}
static float ang(int a) { return (float)a * (6.2831853f / 65536.0f); }
/* 0x21DD0 (EAX the camera): 1 = this was Koku An's fall camera */
int nk_fall_camera(uint32_t cam)
{
    float pos[3], look[3], o[3], dist;
    int rx, ry, ch, i, first = 0, adv = 0;
    uint8_t mode;
    if (d2s_current() != D2S_KOKUAN) return 0;
    if (s_fc.cam == cam && s_fc.no == s_fall_no && !s_fc.on) {
        /* this fall's shot is over: its way back is pending */
        if (MEM8(cam + 0xAC2u)) {
            uint32_t r[6] = { eax, ecx, edx, ebx, esi, edi };
            ecx = cam; PUSH32(esp, 0); sub_000232F0();
            eax = r[0]; ecx = r[1]; edx = r[2]; ebx = r[3]; esi = r[4]; edi = r[5];
        }
        return 1;
    }
    if (MEM8(cam + 0xAC2u) && s_fc.cam == cam && s_fc.no == s_fall_no && s_fc.on) {
        /* asked again during the shot: it goes on */
        MEM8(cam + 0xABEu) = 0; MEM8(cam + 0xAC4u) = 0;
    } else if (MEM8(cam + 0xAC2u) || s_fc.cam != cam) {   /* ResetCamera: the state's first frame */
        const uint8_t *t = xb(X_SHOTS, 0xA8u * 20u);
        uint32_t pick[3];
        int side, n = 0;
        s_fc.cam = 0; s_fc.on = 0;
        if (!t) return 0;
        s_fc.f = MEM8(0x59301Cu) & 1;   /* the transition's faller (DOA2U TransitionState) */
        side = s_trans_id ? s_trans_id : trans_side(MEMF(D2S_PLAYERS + (uint32_t)s_fc.f * 0x68u + 4),
                                                    MEMF(D2S_PLAYERS + (uint32_t)s_fc.f * 0x68u + 0xC));
        for (i = 0; i < 0xA8 && n < 3; i++) {   /* the first group of matches, as 0x32A90 */
            int32_t e[5], g[5];
            memcpy(e, t + i * 20, 20);
            if (!((e[2] < 0 || e[2] == 0x13) && (e[3] < 0 || e[3] == side) && e[4] < 0)) continue;
            if (n) { memcpy(g, t + pick[0] * 20, 20); if (g[2] != e[2] || g[3] != e[3] || g[4] != e[4]) break; }
            if (e[1] > 0 && e[1] <= 3) pick[n++] = (uint32_t)i;
        }
        if (!n) return 0;
        {
            int32_t e[5];
            const uint8_t *s;
            memcpy(e, t + pick[d2s_live_frames % (unsigned)n] * 20, 20);   /* DOA2U: FUN_000D93F0() % n */
            if (!(s = xb((uint32_t)e[0], (uint32_t)e[1] * 0x5Cu))) return 0;
            memcpy(s_fc.script, s, (size_t)e[1] * 0x5Cu);
            s_fc.n = e[1];
            if (d2s_test()) {
                fprintf(stderr, TAG " fall camera: side %d, faller %d, shot %08X (%d of %d)\n", side, s_fc.f, (unsigned)e[0],
                        (int)(d2s_live_frames % (unsigned)n) + 1, n);
                fflush(stderr);
            }
        }
        s_fc.cam = cam; s_fc.on = 1; s_fc.kf = 0; s_fc.no = s_fall_no;
        s_fc.rx = s_fc.ry = 0; s_fc.dist = 0.0f;
        if (d2s_test()) {
            uint32_t t = 0x5CE8CCu + (uint32_t)s_fc.f * 0x10u;
            fprintf(stderr, TAG " fall camera: the faller's landing %.2f %.2f %.2f (0x5CE8CC)\n", MEMF(t), MEMF(t + 4u), MEMF(t + 8u));
            fflush(stderr);
        }
        cam_load();
        {   /* FUN_00029570 (DOA2U ResetDefaultCamParams), then no smoothing: the shot is the camera */
            uint32_t r[6] = { eax, ecx, edx, ebx, esi, edi };
            eax = cam; PUSH32(esp, 0); sub_00029570();
            eax = r[0]; ecx = r[1]; edx = r[2]; ebx = r[3]; esi = r[4]; edi = r[5];
        }
        s_fc.mode0 = MEM8(cam + 0xABDu);
        MEM8(cam + 0xABEu) = 0; MEM8(cam + 0xAC4u) = 0;   /* InterpolateCamera, IsLocked: the shot is the camera */
        first = 1;
    }
    for (i = 0; i < 3; i++) { pos[i] = MEMF(cam + (uint32_t)i * 4u); look[i] = MEMF(cam + 0x10u + (uint32_t)i * 4u); }
    for (ch = 0; ch < 2; ch++) {
        const uint8_t *c = cam_b(ch * 7);
        float *v = s_fc.v[ch];
        if (c[3] != 1 && !first) continue;
        if (c[0] == 0 || c[0] == 1) {
            float *dst = c[0] == 0 ? look : pos;
            if (!cam_point(c[1], o)) continue;
            if (c[2] == 1) { o[0] += v[0]; o[1] += v[1]; o[2] += v[2]; }   /* 0x2F7F0 mode 1: as it is (Koku An's only mode) */
            dst[0] = o[0]; dst[1] = o[1]; dst[2] = o[2];
        } else if (c[0] == 2) {   /* angles: source 2 as they are, 8 / 9 from P2's or P1's facing */
            int base;
            if (c[1] == 2) base = 0;
            else if (c[1] == 8) base = (int)MEM32(D2S_PLAYERS + ((s_fc.f & 1) ? 0u : 0x68u) + 0x14u);
            else if (c[1] == 9) base = (int)MEM32(D2S_PLAYERS + ((s_fc.f & 1) ? 0x68u : 0u) + 0x14u);
            else continue;        /* 7, the angle between the fighters: not in Koku An's shots */
            s_fc.rx = (int)(v[0] * 182.04445f); s_fc.ry = (int)(v[1] * 182.04445f) + base; s_fc.dist = v[2];
        }
    }
    rx = s_fc.rx; ry = s_fc.ry; dist = s_fc.dist;
    {   /* roll and field of view (kind 2: set) */
        const uint8_t *r = cam_b(0xF), *fv = cam_b(0x12);
        if ((r[1] == 1 || first) && r[0] > 1) MEMF(cam + 0x34u) = s_fc.roll * 0.017453292f;
        if ((fv[1] == 1 || first) && fv[0] > 1) MEMF(cam + 0x30u) = s_fc.fov * 0.017453292f;
    }
    for (i = 0; i < 3; i++) { s_fc.v[0][i] += cam_kf(4 + i); s_fc.v[1][i] += cam_kf(0xB + i); }
    s_fc.fov += cam_kf(0x14); s_fc.roll += cam_kf(0x11);
    mode = cam_b(0xE)[0];
    if (mode == 0) {           /* UpdatePositionAndRotation 0: from the look-at, the angles and the distance */
        float h = cosf(ang(rx)) * dist;
        pos[0] = look[0] + sinf(ang(ry)) * h; pos[1] = look[1] + sinf(ang(rx)) * dist; pos[2] = look[2] + cosf(ang(ry)) * h;
    } else if (mode == 2) {    /* 2: the look-at from the position */
        float h = cosf(ang(rx)) * dist;
        look[1] = pos[1] - sinf(ang(rx)) * dist; look[0] = pos[0] - sinf(ang(ry)) * h; look[2] = pos[2] - cosf(ang(ry)) * h;
    }
    for (i = 0; i < 3; i++) { MEMF(cam + (uint32_t)i * 4u) = pos[i]; MEMF(cam + 0x10u + (uint32_t)i * 4u) = look[i]; }
    {   /* after the state DOA3 runs 0x268D0 (smoothing toward the Desired fields when IsLocked),
         * 0x27100 (update mode 1: the eye kept 3.5 from the target) and 0x26DD0, which calls
         * UpdatePositionAndRotation 0x28170 (EAX the update mode +0xABD, ESI the camera: 0 eye from
         * the angles +0x20 / +0x24 and distance +0x2C, 1 those from eye and target, 2 target from
         * them), as DOA2U's 0x34510: so the shot's mode and angles go into the camera, as DOA2U's
         * state writes them, and the game builds the same pose */
        MEM8(cam + 0xABEu) = 0; MEM8(cam + 0xAC4u) = 0;
        MEM8(cam + 0xABDu) = mode <= 2 ? mode : 1;
        if (mode != 0 && mode != 2) {   /* as 0x28170 mode 1: the angles and distance of eye and target */
            float dx = pos[0] - look[0], dy = pos[1] - look[1], dz = pos[2] - look[2], h = sqrtf(dx * dx + dz * dz);
            ry = (int)(atan2f(dx, dz) * 10430.378f);
            rx = (int)(atan2f(dy, h > 0.0f ? h : 1.0f) * 10430.378f);
            dist = sqrtf(dx * dx + dy * dy + dz * dz);
        }
        MEM32(cam + 0x20u) = (uint32_t)rx; MEM32(cam + 0x24u) = (uint32_t)ry; MEMF(cam + 0x2Cu) = dist;
    }
    {   /* the end condition */
        const uint8_t *e = cam_b(0x15);
        float val = cam_kf(0x16), y;
        switch (e[0]) {
        case 1: case 2: case 3:
            y = e[0] == 1 ? hip_y(s_fc.f) : e[0] == 2 ? hip_y(s_fc.f ^ 1) : (hip_y(0) + hip_y(1)) * 0.5f;
            adv = val > y; break;
        case 4: adv = in_stage_fall(s_fc.f); break;
        case 5: adv = in_stage_fall(s_fc.f ^ 1); break;
        case 6: { uint32_t p = D2S_PLAYERS + (uint32_t)(s_fc.f ^ 1) * 0x68u; adv = MEM8(p + 0x33) == 1 && MEM16(p + 0x2E) == 0x39u; } break;
        }
        if (adv) {
            if (++s_fc.kf < s_fc.n) cam_load();
            else {   /* back to the camera's own state (FUN_000232F0, ECX the camera), smoothed unless the keyframe says */
                uint32_t r[6] = { eax, ecx, edx, ebx, esi, edi };
                s_fc.on = 0;
                MEM8(cam + 0xABEu) = e[1] ? 0 : 1;
                MEM8(cam + 0xABDu) = s_fc.mode0;
                ecx = cam; PUSH32(esp, 0); sub_000232F0();
                eax = r[0]; ecx = r[1]; edx = r[2]; ebx = r[3]; esi = r[4]; edi = r[5];
                if (d2s_test()) { fprintf(stderr, TAG " fall camera: done\n"); fflush(stderr); }
            }
        }
    }
    return 1;
}
int nk_fall_allowed(void)
{
    return d2s_current() == D2S_KOKUAN && d2s_area(D2S_KOKUAN) == 0 && !MEM8(A_TIER_DONE);
}
/* DOA2U's 0x1019F0, from DetectStageFall 0x107FD0 when all nine probes are
 * over the danger floor (Fighter +0x55 = 0xF; here a gen hand edit at DOA3's
 * 0xA7820, Player +0x51): on Koku An's walkway a fighter in the band just
 * inside the courtyard's walls (z > -3.6 between x -10.4 and 2.8: the north
 * side; z < -3.6 past x 2.8 or -10.4: the east and west sides) does not
 * start the stage fall yet. Its facing (DOA2U Fighter +0x70, DOA3 0x5CB738)
 * is the side's (0x4000 / 0x8000 / 0) and its wall type (DOA2U +0x6C, DOA3
 * 0x5CC720) the open spaces' (DOA2U 0x16, DOA3 0xE), so landing there is not
 * a cancelled fall but DOA2U's ledge fall (0x1041B0, DOA3 0xA9420, which reads
 * both). Past the band the fall starts as before. */
#define A_FACING    0x5CB738u   /* int a fighter: the facing (DOA2U Fighter +0x70) */
#define A_WALL_TYPE 0x5CC720u   /* int a fighter: the wall it hit (DOA2U Fighter +0x6C) */
int nk_fall_band(uint32_t f)
{
    uint32_t p;
    int32_t ang;
    float x, z;
    if (f > 1 || !nk_fall_allowed()) return 0;
    p = D2S_PLAYERS + f * 0x68u;
    x = MEMF(p + 4); z = MEMF(p + 0xC);
    if (z < -3.6f && x > 2.8f) ang = 0x8000;
    else if (z < -3.6f && x < -10.4f) ang = 0;
    else if (x < 2.8f && x > -10.4f && z > -3.6f) ang = 0x4000;
    else return 0;
    MEM32(A_FACING + f * 4u) = (uint32_t)ang;
    MEM32(A_WALL_TYPE + f * 4u) = 0x0Eu;
    if (d2s_test()) {
        static unsigned s_n;
        if (s_n++ < 24) { fprintf(stderr, TAG " fall held: fighter %u at %.2f %.2f, near the wall (facing %04X)\n", f, x, z, (unsigned)ang); fflush(stderr); }
    }
    return 1;
}
/* DOA2U's ProcessWallSplatAndSlamEffects 0x107B60 (DOA3 0xA8B10, gen hand
 * edit after the approval 0xABAE0): a fighter in the over-the-wall state (4)
 * on a stage that IsStageFallOverWallAllowed approves keeps it only when it
 * was hit or thrown toward the wall with the impact pending (DOA3 0x9B25BC 2 /
 * 4, 0x9B2568), the hit was within 3.0 of the wall (g_flWallHitDistance; on
 * Koku An's walkway a side hit, 0x9B2890, at any distance), the fighter is not
 * the winner in the win pose (0x596A37 = 4, 0x5A25FE), and the other fighter is
 * neither in state 4 nor FALLING (0x9B26BC); else state 1, an ordinary splat.
 * The companion-stage test passes: Koku An has none (DOA2U 0x695978 + 0x13 =
 * -1). DOA3 keeps state 4 on every stage that 0xABAE0 approves, and keeps
 * DOA2U's terms, with their stage 0x13 tests, only for Lorelei / DOATEC /
 * Azuchi. -1: not the walkway (DOA3's code runs). */
int nk_fall_kept(uint32_t f)
{
    uint32_t o, st, side;
    int keep;
    if (f > 1 || !nk_fall_allowed()) return -1;
    o = f ^ 1u;
    st = MEM8(0x9B25BCu + f);
    side = MEM8(0x9B2890u + f);
    keep = (st == 2 || st == 4) && MEM8(0x9B2568u + f) == 1
        && (MEMF(0x9B2744u + f * 4u) <= 3.0f || side != 0)
        && !(MEM8(0x596A37u) == 4 && f == MEM8(0x5A25FEu))
        && MEM8(D2S_PLAYERS + o * 0x68u + 0x40u) != 4 && MEM8(0x9B26BCu + o) == 0;
    if (d2s_test()) {
        static unsigned s_n;
        if (s_n++ < 24) { fprintf(stderr, TAG " over-the-wall: fighter %u %s (distance %.2f, side %u)\n", f, keep ? "kept" : "a splat", MEMF(0x9B2744u + f * 4u), side); fflush(stderr); }
    }
    return keep;
}
/* DOA2U's AnotherMoveRequirementThing 0x104310 type 0 (DOA3 0xA96A0 case 0):
 * the stage-fall throws (both fighters over a fall wall) are off on Koku An's
 * walkway (stage 0x13, SubStageID 0); DOA3 kept that test under the old id. */
int nk_stage_fall_throw_off(void)
{
    return d2s_current() == D2S_KOKUAN && d2s_area(D2S_KOKUAN) == 0;
}
int nk_fall_reactions(void)
{
    int f;
    if (!nk_fall_allowed()) return 0;
    for (f = 0; f < 2; f++) if (MEM8(D2S_PLAYERS + (uint32_t)f * 0x68u + 0x40u) == 4) return 1;
    return 0;
}

/* testing: DOA3_NK_HIT=n puts the victim (DOA3_NK_HIT_V, 0 = P1, idle, the
 * CPU attacks) with its back 0.57 from the walkway's courtyard wall z = -2.52
 * at x = DOA3_NK_HIT_X (default panel 0's) and the other fighter 1.0 in front
 * on the n-th live walkway frame, held there for 30 frames so that they face
 * each other; then DOA3_NK_PAD (hex: analog bits, + 0x100 * digital) is
 * pressed by P1 4 frames in 8 until P1 throws (state 4) or 80 frames pass
 * (the CPU's strikes beat throws); + 0x10000 holds it every frame instead
 * (10004: P1 guards with Free, so the CPU throws), and this repeats every 150 frames until a fall.
 * DOA3_NK_IDLE=1 makes P2 human (Player.IsHuman) with nobody on pad 2: it stands still
 * starts. Each frame is logged and
 * screenshots are taken, and the game exits. DOA3_NK_HIT_Z=z (testing the
 * snowman, 2026-12-20) runs it in the courtyard instead: the victim at
 * (DOA3_NK_HIT_X, z), the other fighter 1.0 further +z (the snowman stands
 * at -4.8, -10.5, radius 0.5: z -9.6 puts the victim's back to it); the
 * prop bytes (0x9B2458 prop index, 0x9B25BC, 0x9B2568) are logged too;
 * DOA3_NK_REPAIR=1 there rebuilds the snowman 90 frames after each break
 * (each logged as `break:`) and runs 9000 frames; DOA3_NK_HIT_D is the
 * other fighter's z offset (default 1.0; -1.0 puts the thrower's back to the
 * snowman, for throws that land behind the thrower, +0x14 0x8000). */
void d3d8_screenshot_request(void);
static void fall_probe(void)
{
    static int s_at = -1, s_v, s_t = -1, s_yard, s_repair, s_mend = -1;
    static float s_x, s_z = -1.95f, s_d = 1.0f;
    static unsigned s_live, s_pad;
    int f;
    if (s_at < 0) {
        const char *v = getenv("DOA3_NK_HIT");
        s_at = v && *v ? atoi(v) : 0;
        v = getenv("DOA3_NK_HIT_X"); s_x = v && *v ? (float)atof(v) : -4.92f;
        v = getenv("DOA3_NK_HIT_V"); s_v = v && *v ? atoi(v) & 1 : 0;
        v = getenv("DOA3_NK_PAD"); s_pad = v && *v ? (unsigned)strtoul(v, NULL, 16) : 0;
        v = getenv("DOA3_NK_HIT_Z"); if (v && *v) { s_z = (float)atof(v); s_yard = 1; }
        v = getenv("DOA3_NK_REPAIR"); s_repair = v && *v == '1';
        v = getenv("DOA3_NK_HIT_D"); if (v && *v) s_d = (float)atof(v);
    }
    if (s_at <= 0) return;
    if (s_t < 0) {
        if (s_area != s_yard || ++s_live < (unsigned)s_at) return;
        s_t = 0;
        /* DOA3's wall query 0xDD4F0 (as CheckThrownTowardWall 0xA9BD0 calls it) from the
         * victim's spot in four directions */
        {
            static const uint32_t dirs[4] = { 0x8000u, 0x0000u, 0x4000u, 0xC000u };
            uint32_t k, s0 = esp, buf = (esp - 0x100u) & ~0xFu, in = buf, out = buf + 0x40u;
            for (k = 0; k < 4; k++) {
                MEMF(in) = 1.5f; MEM32(in + 4) = 0x1555u; MEM32(in + 8) = 0x1555u;
                MEMF(in + 0xC) = s_x; MEMF(in + 0x10) = s_z; MEM32(in + 0x14) = dirs[k]; MEM32(in + 0x18) = 2;
                MEM32(out) = 0; MEM32(out + 4) = 0; MEM32(out + 8) = 0;
                esp = buf - 0x10u;
                PUSH32(esp, in + 0xC); PUSH32(esp, in); PUSH32(esp, out);
                PUSH32(esp, 0); sub_000DD4F0();
                esp = s0;
                fprintf(stderr, TAG " wall query from %.2f %.2f toward %04X: type %u, dist %.3f angle %04X, %08X\n",
                        s_x, s_z, dirs[k], eax, MEMF(out), MEM32(out + 4) & 0xFFFFu, MEM32(out + 8));
            }
        }
    }
    /* DOA3_NK_REPAIR=1 (the courtyard): a break is logged with both fighters'
     * state, move and wall bytes, and the snowman is rebuilt 90 frames later,
     * so that one run sees many tries */
    if (s_yard && s_repair && s_broken) {
        if (s_mend < 0) {
            s_mend = s_t + 90;
            for (f = 0; f < 2; f++) {
                uint32_t p = D2S_PLAYERS + (uint32_t)f * 0x68u;
                fprintf(stderr, TAG " probe %4d: break: P%d st%02X mv%04X sp%u prop %d imp%u sub%u wt%u wtype %u\n", s_t, f + 1,
                        MEM8(p + 0x33), MEM16(p + 0x2E), MEM8(p + 0x40), (int)MEM32(0x9B2458u + f * 4u), MEM8(0x9B2568u + f),
                        MEM8(0x9B25BCu + f), MEM8(0x9B2898u + f), MEM32(0x5CC720u + f * 4u));
            }
        } else if (s_t >= s_mend) { prop_reset(); s_mend = -1; }
    }
    /* until a fall starts, the fighters are put back every 150 frames */
    static int s_fell = -1;
    if (s_fell < 0 && s_repair && s_yard) { if (s_area != s_yard) s_fell = s_t; }
    else if (s_fell < 0) {
        for (f = 0; f < 2; f++)
            if (MEM8(D2S_PLAYERS + (uint32_t)f * 0x68u + 0x40u) == 4 || MEM8(D2S_PLAYERS + (uint32_t)f * 0x68u + 0x40u) == 3 ||
                MEM8(0x9B26BCu + f) || s_area != s_yard || (s_yard && s_broken && !s_repair)) s_fell = s_t;
    }
    if (s_fell < 0 && s_t % 150 < 30 && (s_t % 150 < 3 || (MEM8(D2S_PLAYERS + 0x33u) != 4u && MEM8(D2S_PLAYERS + 0x33u) != 0xAu &&
        MEM8(D2S_PLAYERS + 0x68u + 0x33u) != 4u && MEM8(D2S_PLAYERS + 0x68u + 0x33u) != 0xAu))) {
        uint32_t pv = D2S_PLAYERS + (uint32_t)s_v * 0x68u, pa = D2S_PLAYERS + (uint32_t)(s_v ^ 1) * 0x68u;
        MEMF(pv + 4) = s_x; MEMF(pv + 0xC) = s_z;
        MEMF(pa + 4) = s_x; MEMF(pa + 0xC) = s_z + s_d;
    }
    d2s_test_analog = 0; d2s_test_buttons = 0;
    {
        static int s_idle = -1;
        if (s_idle < 0) { const char *v = getenv("DOA3_NK_IDLE"); s_idle = v && *v == '1'; }
        if (s_idle) MEM8(D2S_PLAYERS + 0x68u) = 1;   /* Player.IsHuman: P2 reads the empty pad 2 and stands */
    }
    if (s_pad && s_fell < 0 && ((s_pad & 0x10000u) || (s_t % 150 >= 30 && s_t % 150 < 110 && (s_t % 150) % 8 < 4 &&
        MEM8(D2S_PLAYERS + 0x33u) != 4u))) { d2s_test_analog = (unsigned char)s_pad; d2s_test_buttons = (unsigned short)(s_pad >> 8); }
    {
        char line[640]; int n = 0;
        n += snprintf(line + n, sizeof line - n, TAG " probe %4d: phase %02X done %u tier %02X area %d faller %u |",
                      s_t, MEM8(0x9B243Eu), MEM8(0xC59862u), MEM8(0xC59863u), s_area, MEM8(0x59301Cu));
        for (f = 0; f < 2; f++) {
            uint32_t p = D2S_PLAYERS + (uint32_t)f * 0x68u;
            n += snprintf(line + n, sizeof line - n, " P%d %6.2f %5.2f %6.2f r%04X sp%u st%02X mv%04X an%04X ft%u 50:%u 51:%02X 4B:%u fl%u pt%u tw%u imp%u side%u sub%u j%u wt%u ht%02X |",
                          f + 1, MEMF(p + 4), MEMF(p + 8), MEMF(p + 0xC), MEM32(p + 0x14) & 0xFFFFu, MEM8(p + 0x40), MEM8(p + 0x33),
                          MEM16(p + 0x2E), MEM16(p + 0x2C), MEM8(0x9B2730u + f), MEM8(p + 0x50), MEM8(p + 0x51), MEM8(p + 0x4B),
                          MEM8(0x9B26BCu + f), MEM8(0x9B285Cu + f), MEM8(0x9B26F0u + f), MEM8(0x9B2568u + f), MEM8(0x9B2890u + f),
                          MEM8(0x9B25BCu + f), MEM8(0x9B2730u + f), MEM8(0x9B2898u + f), MEM8(0x9B2894u + f));
            if (s_yard) n += snprintf(line + n, sizeof line - n, " prop %d wtype %u wd %.2f |", (int)MEM32(0x9B2458u + f * 4u),
                                      MEM32(0x5CC720u + f * 4u), MEMF(0x9B2744u + f * 4u));
        }
        if (s_yard) n += snprintf(line + n, sizeof line - n, " snowman %s hit %d", s_broken ? "broken" : "whole", s_hit);
        {   /* camera 0 (Cameras 0x4DAE90): state, position > target, field of view */
            const uint32_t c = 0x4DAE90u;
            n += snprintf(line + n, sizeof line - n, " cam %02X %.2f %.2f %.2f > %.2f %.2f %.2f fov %.1f",
                          MEM8(c + 0xABFu), MEMF(c), MEMF(c + 4), MEMF(c + 8), MEMF(c + 0x10), MEMF(c + 0x14), MEMF(c + 0x18),
                          MEMF(c + 0x30) * 57.29578f);
        }
        fprintf(stderr, "%s\n", line);
        /* a throw's first frame: the victim's grab info (0xAE110, EAX = fighter) as
         * CheckThrownTowardWall reads it: +0xC airborne splat, +0xD wall check, +0x10 reach, +0x14 angle */
        for (f = 0; f < 2; f++) {
            static uint8_t s_prev[2];
            uint8_t st = MEM8(D2S_PLAYERS + (uint32_t)f * 0x68u + 0x33u);
            if (st == 0xAu && s_prev[f] != 0xAu) {
                uint32_t s[6] = { eax, ecx, edx, ebx, esi, edi }, g;
                eax = (uint32_t)f; PUSH32(esp, 0); sub_000AE110(); g = eax;
                eax = s[0]; ecx = s[1]; edx = s[2]; ebx = s[3]; esi = s[4]; edi = s[5];
                fprintf(stderr, TAG " probe: P%d thrown, move %04X by %04X: grab info %08X: +C %u +D %u +10 %.3f +14 %04X\n",
                        f + 1, MEM16(D2S_PLAYERS + (uint32_t)f * 0x68u + 0x2Eu), MEM16(D2S_PLAYERS + (uint32_t)(f ^ 1) * 0x68u + 0x2Eu),
                        g, MEM8(g + 0xCu), MEM8(g + 0xDu), MEMF(g + 0x10u), MEM32(g + 0x14u) & 0xFFFFu);
            }
            s_prev[f] = st;
        }
        fflush(stderr);
    }
    if (s_fell >= 0 && s_t - s_fell < 160 && (s_t - s_fell) % 6 == 0) d3d8_screenshot_request();
    ++s_t;
    if ((s_fell >= 0 && s_t - s_fell >= 240) || s_t >= (s_repair ? 9000 : 3000)) { fprintf(stderr, TAG " probe done; exiting\n"); d2s_test_exit(); }
}

/* The render flags DOA2U's Init and load hook set (SetXPRObjectRenderFlags,
 * d2s_fx_render_flags): Init (0x1EFA50) 0x93 / 0x94 (the lanterns' glows and
 * halos), 0x1E8A80 the 16 window shafts (0x74FEF0) at (1, 1): no depth
 * writes and the sorted list, so the sheets of a shaft do not cover each
 * other (2026-12-20, the user: "the light shafts override each other"),
 * and 0xF5-0xFC, 0x13-0x19, 0x10-0x12; the load hook (0x1EAB80) objects 0
 * and 0x188. Until 2026-12-20 none of them was set: each drew with its
 * file's depth writes. */
static void render_flags_init(void)
{
    static const uint16_t k_init[] = { 0xF5, 0xF6, 0xF7, 0xF8, 0xF9, 0xFA, 0xFB, 0xFC,
                                       0x13, 0x14, 0x15, 0x16, 0x17, 0x18, 0x19, 0x10, 0x11, 0x12 };
    const int16_t *e = xs(0x74FEF0u, 16u * 2u);
    unsigned i;
    d2s_fx_render_flags(d2s_obj_at(0), 1, 0);
    d2s_fx_render_flags(d2s_obj_at(0x188), 1, 0);
    d2s_fx_render_flags(d2s_obj_at(0x93), 1, 0);
    d2s_fx_render_flags(d2s_obj_at(0x94), 1, 0);
    if (e) for (i = 0; i < 16; i++) d2s_fx_render_flags(d2s_obj_at((uint16_t)e[i * 2]), 1, 1);
    for (i = 0; i < sizeof k_init / sizeof k_init[0]; i++) d2s_fx_render_flags(d2s_obj_at(k_init[i]), 1, 0);
}
static void stage_init(void)
{
    int i;
    render_flags_init();
    for (i = 0; i < N_FADES; i++) { s_fade[i].a = 1.0f; s_fade[i].clear = 1; }
    s_state = s_state_prev = 3;
    s_first = 1;
    prop_reset();
    cyl_init();           /* 0x1EA2F0 */
    panels_reset();       /* the panels whole, as Init */
    breath_reset();       /* StageParticles_ResetPool, _ResetAuxState */
    spray_setup();        /* 0x1EAA20 */
    snow_init();          /* 0x1EC380 */
    d2s_deform_reset();   /* 0x273C40 */
}

/* KokuAn_UpdateAndDraw (0x1F01B0). */
void nk_draw(int live)
{
    uint32_t slot = MEM8(A_STAGE_BANK_INDEX), xpr = MEM32(A_SLOT_FILES + slot * 12u);
    static uint32_t s_last_xpr;
    const uint32_t *fog;
    int cut;
    if (!xpr || !s_ready) return;
    if (d2s_take_load(D2S_KOKUAN)) s_last_xpr = 0;   /* rollback.490: loaded again at the same address */
    /* the load hook 0x1EAB80 (0x272FB0); rollback.491: again once another stage took the shared ground */
    if (xpr != s_last_xpr || !d2s_deform_mine(X_DEFORM)) d2s_deform_setup(X_DEFORM);
    if (d2s_take_reset(D2S_KOKUAN) || xpr != s_last_xpr) { s_last_xpr = xpr; stage_init(); }
    s_area = d2s_area(D2S_KOKUAN);
    { void yoz_test_camera(void); yoz_test_camera(); }   /* DOA3_YOZTEST_CAM (testing) */
    d2s_camera_update();
    d2s_push_matrix();
    d2s_m_copy_from_guest(&d2s_world, A_WORLD_MATRIX);
    d2s_w = d2s_world;
    d2s_w_translate(0.0f, 1.0f, 0.0f);
    s_stage = d2s_w;
    /* 0x1EE850 */
    if (live || s_state > 2) { s_state_prev = s_state; s_state = s_area != 0 ? 2 : 1; }
    if (s_state != s_state_prev) { breath_reset(); s_spray_bones_ok = 0; }   /* 0x1EE850: the pool and its timers */
    s_late_live = live;
    camera_region();
    cut = camera_cut();
    s_cut = cut;
    /* 0x1EA710 (cutscene 0x12 and the menu flyby: set 3; not ported) */
    if (s_state == 1) lights_base(); else lights(s_state);
    if ((fog = nk_fog()) != NULL) d2s_apply_fog(fog);
    if (s_state < 0 || s_state > 1) {   /* the courtyard */
        update_fades(cut, live);
        panels_frame(live);   /* 0x1EF1A0 */
        draw_1ec170();
        if (live && MEM8(A_PAUSED) != 1) d2s_deform_update();   /* 0x273CB0: the snow pressed */
        draw_1ec0d0();
        draw_panels();
        draw_debris();   /* 0x1EB7B0 */
        draw_1e9370();
        draw_1e8730();
        draw_1e8900();
        draw_1e7be0();
        if (live && MEM8(A_PAUSED) != 1) prop_update();
        draw_prop();
        draw_1e7b10();
        draw_1ebb70();
        draw_1ea960();
        if (live && MEM8(A_PAUSED) != 1) { spray_triggers(); spray_move(); }   /* 0x2718D0 */
        draw_1ea1d0();
        draw_1ea3a0();
        draw_1e9540();
        draw_1e9740();
        draw_1e8100();
        draw_1e8b70();
        draw_1e7900();
        draw_1eb980();
        spray_draw_clumps();   /* 0x26F350 */
        if (live && MEM8(A_PAUSED) != 1) { breath_emit(); breath_update(); }   /* 0x1A81E0, 0x1A7C10 */
    } else {                            /* the walkway */
        draw_1e7850();
        update_fades(cut, live);
        panels_frame(live);   /* 0x1EF1A0 */
        draw_panels();
        draw_debris();   /* 0x1EB7B0 */
        draw_1e7be0();
        draw_1e7d60();
        draw_1e7ea0();
        draw_1e7900();
        draw_1e8900();
        draw_1e8c60();
        draw_1e8b70();
        draw_1e9540();
        draw_1e8730();
        draw_1e9370();
        draw_1ec170();
        draw_1ec0d0();
        draw_1ea290();
        draw_1ebb70();
        draw_1ea1d0();
        draw_1ea3a0();
        draw_1e7b10();
        draw_1eb980();
        draw_prop();
        draw_1e8ad0();
        lights_base();   /* 0x1EE9C0 puts the frame's first lights back */
    }
    /* KokuAn_UpdateAndDraw: SetExtraEffectFunc(0, DrawKokuAnUpperReflection),
     * (3, DrawKokuAnParticles: the snow, the glows and halos, the spray, the
     * breath), run in DOA3's flush after the fighters */
    d2s_extra_effect(0, nk_fx0);
    d2s_extra_effect(3, nk_fx3);
    /* ApplyKokuAnAreaReverb (0x1EACB0): the area's room, 0x74F060[area]
     * (47 on the walkway, 48 in the courtyard). DOA2U uses area 0's in camera
     * state 0x1B, the fall's transition camera: not ported, the courtyard's is used. */
    fall_frame(live);   /* the fall edges; the transition itself is DOA3's (nk_tier_switch) */
    if (live) d2s_area_room(s_area);
    if (d2s_test() && live) {   /* testing: DOA3_NK_BREAK=n, P1 hits the snowman on the n-th live frame */
        static int s_at = -1;
        static unsigned s_live;
        if (s_at < 0) { const char *v = getenv("DOA3_NK_BREAK"); s_at = v && *v ? atoi(v) : 0; }
        if (s_at > 0 && ++s_live == (unsigned)s_at) nk_prop_impact(0, 0);
    }
    if (d2s_test() && live && s_area == 0) {   /* testing: DOA3_NK_FALL=n, P2 put against panel 0 in the fall on the n-th live walkway frame;
                                                * the host's side only: the break, the rumble, the courtyard 45 frames on */
        static int s_at = -1;
        static unsigned s_live;
        const uint8_t *e = xb(X_PANELS, 0x1C);
        if (s_at < 0) { const char *v = getenv("DOA3_NK_FALL"); s_at = v && *v ? atoi(v) : 0; }
        if (s_at > 0 && ++s_live == (unsigned)s_at + 45u) { MEM8(0x59301Cu) = 1; nk_tier_switch(); }
        if (s_at > 0 && s_live >= (unsigned)s_at && s_live < (unsigned)s_at + 4u && e) {   /* held 4 frames */
            uint32_t p = D2S_PLAYERS + 0x68u;
            float q[3];
            memcpy(q, e, 12);
            MEMF(p + 4) = q[0]; MEMF(p + 0xC) = q[2] + 0.4f;
            MEMF(A_WALL_POINT + 0x10u) = q[0]; MEMF(A_WALL_POINT + 0x18u) = q[2];
            MEM8(p + 0x40) = 4;
            if (s_live == (unsigned)s_at) { s_pend_f = 1; s_pend_k = 0; }
            fprintf(stderr, TAG " test: P2 at panel 0 (%.2f %.2f %.2f) in the fall; P2 state %02X\n", q[0], q[1], q[2], MEM8(p + 0x33));
            fflush(stderr);
        }
    }
    if (d2s_test() && live) fall_probe();
    if (d2s_test()) {
        static unsigned s_n;
        if (s_n++ % 600 == 0) {
            float deep;
            int moved = d2s_deform_stats(&deep), nb = 0, j;
            for (j = 0; j < N_BREATH; j++) nb += s_puff[j].on;
            fprintf(stderr, TAG " frame: area %d state %d, eye %.1f %.1f %.1f, camera region %02X; snow: %d points moved, deepest %.3f; breath %d; lanterns %.2f %.2f %.2f %.2f\n",
                    s_area, s_state, d2s_eye[0], d2s_eye[1], d2s_eye[2], s_cam, moved, deep, nb,
                    s_cyl[0].a, s_cyl[1].a, s_cyl[2].a, s_cyl[3].a);
            { int gi, np = 0; for (gi = 0; gi < s_spray_count; gi++) np += s_spray[gi].n;
              fprintf(stderr, TAG "   spray: %u emits so far, %d particles now\n", s_spray_emits, np); }
            fflush(stderr);
        }
    }
    d2s_pop_matrix();
    s_first = 0;
}
