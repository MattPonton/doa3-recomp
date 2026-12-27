/* DOA2 Ultimate's Demon's Church as a DOA3 tier pair: the upper tier (the
 * belfry, DOA2U 0x0C) as DOA3 0x60 and the lower (the nave, DOA2U 0x0D) as
 * 0x61. A port of DOA2.xbe's DemonsChurchUpper (0x229700-0x22CBEF: Init
 * 0x22C4B0, UpdateAndDraw 0x22C6D0, Lifecycle 0x22C130) and
 * DemonsChurchLower (0x22CBF0-0x23702A: Init 0x236190, UpdateAndDraw
 * 0x236BE0, Lifecycle 0x236B50). Every table, constant and draw list is
 * read from the player's DOA2.xbe at run time (guide 0); nothing of DOA2U's
 * data is in this source. docs/DEMONSCHURCH_PORT.md, docs/STAGE_IMPORT_GUIDE.md.
 *
 * Spaces: DOA2U's fighter space is DOA3's world; the stage objects are drawn
 * through s_stage (the world, then y + 1: DOA2U's E3C5C0 / E3D910). DOA2U's
 * static tables that its code writes (the ropes, bells, clock hands, flyers,
 * candelabras ...) are host copies here, filled from DOA2.xbe at boot.
 *
 * The fall: the clock wall (DOA2U 0x14) is DOA3's 0x18; DOA3's own
 * transition runs through the shared tier core (d2s_tiers.c) with this
 * file's D2STiers: the upper's one transition (TID 0, DOA2U's
 * GetNextTransitionID gives 0) switches at once into the lower (DOA2U
 * 0x108200 case 0 / 1 for 0xC), the lower has DOA2U's fall damage 60 and
 * scripted fall shots (0x64A560 rows 147 / 148). The two tiers share s_tier
 * (the clock's time, the arrival, the faller). */
#define RECOMP_GENERATED_CODE
#include "recomp_types.h"
#include "gen/recomp_funcs.h"
#include "xbe_layout.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>
#include <time.h>
#include "../doa2u_stage.h"
#include "../doa2u_xbe.h"
#include "d2s_fx.h"
#include "demonschurch.h"

uint32_t xbox_HeapAllocHigh(uint32_t size, uint32_t alignment);

#define TAG  "[DEMONSCHURCH]"
#define S_UP D2S_DEMONSCHURCH
#define S_LO D2S_DEMONSCHURCH_LOWER

#define A_STAGE_BANK_INDEX D2S_VA(0xC59865u)   /* StageBankIndex: the slot being drawn */
#define A_SLOT_FILES       D2S_VA(0x5A0D70u)   /* per slot {xpr, dat, ?} */
#define A_WORLD_MATRIX     D2S_VA(0x5964B0u)
#define A_PAUSED           D2S_VA(0x5A27A0u)   /* 1 in the pause */
#define A_TIER_DONE        D2S_VA(0xC59862u)   /* 1 once a tier switch ran (until the round's reset) */
#define A_FALLER           D2S_VA(0x59301Cu)   /* the transition's faller */
#define A_PHASE            D2S_VA(0x596A37u)   /* DOA3's fight phase: 3 the KO replay, 4 the win pose */
#define P_REC(f)           (D2S_PLAYERS + (uint32_t)(f) * 0x68u)

/* ── DOA2.xbe: the upper's tables ──────────────────────────────────────── */
#define XU_FADES      0x7806B0u   /* 8 {u16 occluder, -, alpha, min, clear}, 0x10 each */
#define XU_OBJ_702    0x780674u   /* u16: drawn with 0x702 (0x288C00) */
#define XU_OBJ17      0x780678u   /* 17 u16 */
#define XU_OBJ7       0x78069Cu   /* 7 u16 (0x702) */
#define XU_SUNS       0x780730u   /* the lens flare's sun */
#define XU_FLARE      0x780780u   /* its elements */
#define XU_SPIN       0x7808E8u   /* 8 {pos, x angle, y angle, speed, u16 object}, 0x20 each */
#define XU_BELLS      0x7809E8u   /* 2 bells, 0x48 each */
#define XU_CLOCK      0x780A78u   /* 2 hands + 7 gears {pos, -, u16 obj, s16 fade, target / speed, angle}, 0x1C each */
#define XU_LIST       0x780B74u   /* 13 {u16 obj, s16 fade} */
#define XU_LIST_ADD   0x780BA8u   /* 9, additive */
#define XU_LIST_B     0x780BCCu   /* 4 */
#define XU_LIST_ADD2  0x780BDCu   /* 6, additive */
#define XU_LIGHTS_SP  0x780D58u   /* the spinning objects' lights (4 x 0x58) */
#define XU_LIGHTS_BL  0x780EB8u   /* the bells' */
#define XU_ROPE_K     0x781018u   /* {sway scale, damping, spring, coupling, jostle} */
#define XU_ROPES      0x781030u   /* 19 ropes, 0x30 each */
#define XU_PATHS      0x7813C0u   /* 5 flyer paths {centre, -, radius, u32 y angle, s32 speed}, 0x1C each */
#define XU_FLYER_OBJS 0x78144Cu   /* 5 u16 */
#define XU_WING_ANIMS 0x78145Cu   /* 4 {frames, callback, -}, 0x0C each */
#define XU_BELL_COLL  0x781498u   /* g_flDemonsChurchBellCollider {x, y, z, -, rx, h, rz} */
#define XU_FLOCKS     0x7814B8u   /* 2 flock configs, 0x58 each */
#define XU_FLOCK_OBJS 0x781568u   /* 15 u16: the flap frames */
#define X_WING_SIN6   0x20E7C0u   /* the wing callbacks: sin(t 6 deg) 0.15 */
#define X_WING_SIN12  0x20E800u   /*                     sin(t 12 deg) */

#define N_FADES   8
#define N_ROPES   19
#define N_FLYERS  5
#define N_BIRDS   64

/* ── DOA2.xbe access ───────────────────────────────────────────────────── */
static const void *xa(uint32_t va, uint32_t n) { return doa2u_xbe_at(va, n); }
static uint8_t  xu8(uint32_t va)  { const uint8_t *p = (const uint8_t *)xa(va, 1); return p ? p[0] : 0; }
static uint16_t xu16(uint32_t va) { const uint8_t *p = (const uint8_t *)xa(va, 2); return p ? (uint16_t)(p[0] | p[1] << 8) : 0xFFFFu; }
static int16_t  xs16(uint32_t va) { return (int16_t)xu16(va); }
static uint32_t xu32(uint32_t va) { return doa2u_xbe_u32(va); }
static float    xf(uint32_t va)   { return doa2u_xbe_f32(va); }

/* ── maths ─────────────────────────────────────────────────────────────── */
static float sin16(int32_t a) { return d2s_fx_sin16(a & 0xFFFF); }
static float cos16(int32_t a) { return d2s_fx_cos16(a & 0xFFFF); }
static float frnd(void) { return (float)(int)d2s_fx_rand() * 3.0517578e-05f; }   /* Core::Math::Random() / 32768 */
/* Core::Math::Trig::FixedAtan2(y, x): a 16-bit angle */
static int32_t atan16(float y, float x) { return (int32_t)(atan2((double)y, (double)x) * (32768.0 / 3.14159265358979)) & 0xFFFF; }
static float dist3(const float *a, const float *b)
{
    float x = a[0] - b[0], y = a[1] - b[1], z = a[2] - b[2];
    return sqrtf(x * x + y * y + z * z);
}
static void cross3(const float *a, const float *b, float *o)
{
    float t[3] = { a[1] * b[2] - a[2] * b[1], a[2] * b[0] - a[0] * b[2], a[0] * b[1] - a[1] * b[0] };
    memcpy(o, t, 12);
}
static void norm3(float *v)
{
    float l = sqrtf(v[0] * v[0] + v[1] * v[1] + v[2] * v[2]);
    if (l > 0.0f) { v[0] /= l; v[1] /= l; v[2] /= l; }
}
static float dot3(const float *a, const float *b) { return a[0] * b[0] + a[1] * b[1] + a[2] * b[2]; }
static void m_ident(D2SMat *m) { memset(m, 0, sizeof *m); m->m[0] = m->m[5] = m->m[10] = m->m[15] = 1.0f; }
static void mmul(const D2SMat *a, const D2SMat *b, D2SMat *o)   /* o = a * b (row vectors) */
{
    D2SMat t;
    int i, j;
    for (i = 0; i < 4; i++)
        for (j = 0; j < 4; j++)
            t.m[i * 4 + j] = a->m[i * 4] * b->m[j] + a->m[i * 4 + 1] * b->m[4 + j] + a->m[i * 4 + 2] * b->m[8 + j] + a->m[i * 4 + 3] * b->m[12 + j];
    *o = t;
}
static void w_rh(const D2SMat *m) { mmul(m, &d2s_w, &d2s_w); }   /* MultiplyWorkMatrixRH 0x285240 */
static void xform(const D2SMat *m, const float *v, float *o)     /* TransformPoint */
{
    float t[3];
    int k;
    for (k = 0; k < 3; k++) t[k] = v[0] * m->m[k] + v[1] * m->m[4 + k] + v[2] * m->m[8 + k] + m->m[12 + k];
    memcpy(o, t, 12);
}
/* Core::Math::DampAngle 0x2ED80 */
static void damp_angle(int32_t *v, int32_t t, int thr, float d, int mn)
{
    int step = (int)((uint32_t)(t - *v) & 0xFFFFu), s;
    if (d == 0.0f) return;
    if (step != 0 && thr < step && step < 0x10000 - thr) {
        if (step < 0x8001) { s = (int)((float)(step - thr) / d); if (s < 0) s = 0; if (s > mn) s = mn; *v += s; }
        else { s = (int)((float)((0x10000 - step) - thr) / d); if (s < 0) s = 0; if (s > mn) s = mn; *v -= s; }
    }
    *v &= 0xFFFF;
}
/* FUN_0002DAA0: Lagrange through (0, y0), (a, y1), (b, y2), (1, y3) at t */
static float lagr(const float *y, float a, float b, float t)
{
    const float x[4] = { 0.0f, a, b, 1.0f };
    float r = 0.0f;
    int i, j;
    for (i = 0; i < 4; i++) {
        float num = 1.0f, den = 1.0f;
        for (j = 0; j < 4; j++) if (j != i) { num *= t - x[j]; den *= x[i] - x[j]; }
        if (den != 0.0f) r += y[i] * num / den;
    }
    return r;
}
/* FUN_0002DC70: the curve through P0..P3 (knots 0, 0.33, 0.67, 1) in n
 * pieces, the callback for each (a, b) */
typedef void (*SegFn)(const float *a, const float *b, void *user);
static void curve(const float P[4][3], int n, SegFn fn, void *user)
{
    const float t1 = d2s_u2f(0x3EA8F5C3u), t2 = d2s_u2f(0x3F2B851Fu);
    float a[3], b[3];
    int i, k;
    if (n < 1) n = 1;
    memcpy(a, P[0], 12);
    for (i = 1; i < n; i++) {
        float t = (float)i / (float)n;
        for (k = 0; k < 3; k++) { float y[4] = { P[0][k], P[1][k], P[2][k], P[3][k] }; b[k] = lagr(y, t1, t2, t); }
        fn(a, b, user);
        memcpy(a, b, 12);
    }
    fn(a, P[3], user);
}

/* ── drawing ───────────────────────────────────────────────────────────── */
static D2SMat s_stage;   /* the drawn tier's stage matrix (E3C5C0 / E3D910) */
static void at_stage(void) { d2s_w = s_stage; }
static void put(uint32_t id, float a)   /* DrawOpaqueObject / DrawObjectEx(0x400, a) */
{
    if (id >= 0x280u) return;
    if (a >= 1.0f) d2s_draw_opaque(id);
    else d2s_draw_alpha(id, a);
}
static void dc_sky(void);
static void dc2_fx1(void);
static void ex700(uint32_t id, float a) { if (id < 0x280u) d2s_draw_ex(id, 0x700, a); }   /* DrawObjectEx(.., 0x700, a) */
static void additive_on(void) { d2s_set_blend(0x302, 1); }
static void additive_off(void) { d2s_set_blend(0x302, 0x303); }
static void lights_set(uint32_t va)
{
    const uint32_t *src = (const uint32_t *)xa(va, 4u * 0x58u);
    if (src) d2s_apply_lights(src, 1);
}
static void lights_base(int s)   /* the saved lights put back (RestoreLights) */
{
    const D2SStageTables *t = d2s_tables(s);
    if (t) d2s_apply_lights(t->lights, 0);
}
static void stage_matrix(void)
{
    d2s_m_copy_from_guest(&d2s_world, A_WORLD_MATRIX);
    d2s_w = d2s_world;
    d2s_w_translate(0.0f, 1.0f, 0.0f);
    s_stage = d2s_w;
}
/* the Stage Select reel (IsStageSelectFlybyRunning 0x35D70): the stage
 * drawn outside a fight and its replay */
static int reel(int live) { return !live && !d2s_live_fight() && !d2s_replay(); }
static int frozen(int live) { return !live || MEM8(A_PAUSED) == 1; }   /* StageAnimFrozen */

/* ── the shared tier state ─────────────────────────────────────────────── */
static struct {
    int h, m, sec;     /* the clock (DOA2U's E3C190 / E3C192 / E3C194: SYSTEMTIME's hour, minute, second) */
    int pending;       /* the upper's transition asked (its next_area ran) */
    int faller;
    int last;          /* the tier drawn last: 0 upper, 1 lower, -1 none */
} s_tier = { 0, 0, 0, 0, 0, -1 };
/* FUN_002B8EFF (KeQuerySystemTime into SYSTEMTIME): the host's local time,
 * as the Xbox shows it with its time zone */
static void clock_read(void)
{
    time_t t = time(NULL);
    struct tm *lt = localtime(&t);
    if (!lt) return;
    s_tier.h = lt->tm_hour; s_tier.m = lt->tm_min; s_tier.sec = lt->tm_sec;
}
/* DemonsChurch_GetClockHandAngle 0x229BB0: 0 hour, 1 minute, 2 second */
static int32_t hand_angle(int k)
{
    if (k == 0) return (int32_t)((0.0f - ((float)s_tier.m * 0.5f + (float)s_tier.h * 30.0f)) * 182.04445f);
    return (int32_t)((float)(k == 1 ? s_tier.m : s_tier.sec) * 0.016666668f * -360.0f * 182.04445f);
}

/* ══ the upper tier ═══════════════════════════════════════════════════════ */
typedef struct { float a, min; uint8_t clear; int16_t occ; } Fade;
typedef struct { float pos[3], ax, ay, speed; uint16_t obj; } Spin;
typedef struct {   /* 0x48 at 0x7809E8 */
    float pos[3], f3, ax, ay, az, f7, f8, v, f10, f11, f12, f13, f14, f15;
    uint16_t obj; int16_t dur, t;
} Bell;
typedef struct { float pos[3]; uint16_t obj; int16_t fade; int32_t target, angle; } Hand;   /* the hands' target is a gear's speed */
typedef struct {   /* 0x30 at 0x781030 */
    float p0[3], p3[3];
    int16_t fa, fb;
    uint8_t segs, hidden;
    float a, b, va, vb;
} Rope;
typedef struct {   /* E3C19C + i * 0x80 (F[-1..30]) */
    float pos[4], ahead[3], vel[4], pvel[4], centre[3];
    int32_t ph0, ph1, sp0, sp1;
    float radius, scale;
    int32_t ry;
    uint32_t obj;
    float w;
    int32_t state, left;
    uint32_t cb;
} Flyer;
typedef struct { int cfg; int32_t angle; float rf, yf, speed; int frame; float bob; int32_t bob_a, bob_s; } Bird;

static struct {
    int ready;
    uint32_t last_xpr;
    Fade fade[N_FADES];
    Spin spin[8];
    Bell bell[2];
    Hand hand[9];
    Rope rope[N_ROPES];
    float rope_k[5];
    Flyer fly[N_FLYERS];
    D2SFxMorph morph[N_FLYERS];
    uint32_t copy_buf, copy_size;
    uint8_t flock_cfg[2][0x58];
    int nbirds[2];
    Bird bird[2][N_BIRDS];
    uint16_t flock_obj[15];
    D2SFxFlare flare;
    int flare_ok;
    float coll[7];             /* the bell's collider (system B) */
    /* E3BA60..E3BA63, E3BA74 */
    uint8_t bell_hit, bell_count, rail, rail2, bell_seen;
    int thrown[2];             /* a throw picked the bell for fighter f (system B, host) */
    int live;
} s_up;

static float up_fade(int i) { return i < 0 || i >= N_FADES ? 1.0f : s_up.fade[i].a; }

/* the tables from DOA2.xbe */
static int up_tables(void)
{
    int i, k;
    const uint8_t *b;
    if (!xa(XU_FLOCK_OBJS, 30) || !xa(XU_FADES, 0x80) || !xa(XU_ROPES, N_ROPES * 0x30u)) return 0;
    for (i = 0; i < N_FADES; i++) {
        s_up.fade[i].occ = xs16(XU_FADES + (uint32_t)i * 16u);
        s_up.fade[i].min = xf(XU_FADES + (uint32_t)i * 16u + 8u);
        s_up.fade[i].a = 1.0f;
    }
    for (i = 0; i < 8; i++) {
        uint32_t e = XU_SPIN + (uint32_t)i * 0x20u;
        for (k = 0; k < 3; k++) s_up.spin[i].pos[k] = xf(e + (uint32_t)k * 4u);
        s_up.spin[i].ax = xf(e + 0x10u); s_up.spin[i].ay = xf(e + 0x14u); s_up.spin[i].speed = xf(e + 0x18u);
        s_up.spin[i].obj = xu16(e + 0x1Cu);
    }
    for (i = 0; i < 2; i++) {
        uint32_t e = XU_BELLS + (uint32_t)i * 0x48u;
        Bell *l = &s_up.bell[i];
        float *f = &l->pos[0];
        for (k = 0; k < 16; k++) f[k] = xf(e + (uint32_t)k * 4u);
        l->obj = xu16(e + 0x40u); l->dur = xs16(e + 0x42u); l->t = 0;
    }
    for (i = 0; i < 9; i++) {
        uint32_t e = XU_CLOCK + (uint32_t)i * 0x1Cu;
        for (k = 0; k < 3; k++) s_up.hand[i].pos[k] = xf(e + (uint32_t)k * 4u);
        s_up.hand[i].obj = xu16(e + 0x10u); s_up.hand[i].fade = xs16(e + 0x12u);
        s_up.hand[i].target = (int32_t)xu32(e + 0x14u); s_up.hand[i].angle = (int32_t)xu32(e + 0x18u);
    }
    for (i = 0; i < N_ROPES; i++) {
        uint32_t e = XU_ROPES + (uint32_t)i * 0x30u;
        Rope *r = &s_up.rope[i];
        for (k = 0; k < 3; k++) { r->p0[k] = xf(e + (uint32_t)k * 4u); r->p3[k] = xf(e + 0xCu + (uint32_t)k * 4u); }
        r->fa = xs16(e + 0x18u); r->fb = xs16(e + 0x1Au); r->segs = xu8(e + 0x1Cu); r->hidden = xu8(e + 0x1Du);
    }
    for (k = 0; k < 5; k++) s_up.rope_k[k] = xf(XU_ROPE_K + (uint32_t)k * 4u);
    for (i = 0; i < 2; i++) if ((b = (const uint8_t *)xa(XU_FLOCKS + (uint32_t)i * 0x58u, 0x58)) != NULL) memcpy(s_up.flock_cfg[i], b, 0x58);
    for (i = 0; i < 15; i++) s_up.flock_obj[i] = xu16(XU_FLOCK_OBJS + (uint32_t)i * 2u);
    for (k = 0; k < 7; k++) s_up.coll[k] = xf(XU_BELL_COLL + (uint32_t)k * 4u);
    return 1;
}

/* ── the occlusion fades (DemonsChurchUpper_UpdateOcclusionFades 0x22B300) ─
 * Each fade's PVX occluder (the dat's section 1) clear of the shown
 * fighters and of the near plane brings it in, else out: 0.1 a frame, 1 on
 * a camera cut; 1 in the Stage Select reel. A fighter over the outside
 * (floor over 14) behind the walls is left out. */
static void up_fades(int live)
{
    uint32_t sec = d2s_fx_dat_section(1), n;
    float rate = d2s_camera_cut() ? 1.0f : 0.1f, fp[2][3];
    int use[2], p, i;
    if (reel(live)) { for (i = 0; i < N_FADES; i++) s_up.fade[i].a = 1.0f; return; }
    if (!live || !sec) return;
    n = MEM32(sec + 0x10u);
    for (p = 0; p < 2; p++) {
        d2s_bone_pos(p, 0, fp[p]);   /* the hips (DOA2U's bone 0) */
        use[p] = d2s_fighter_shown(p) && doa2u_stage_floor_type(S_UP, 0, fp[p][0], fp[p][2]) <= 14;
    }
    for (i = 0; i < N_FADES; i++) {
        Fade *f = &s_up.fade[i];
        float a;
        if (f->occ < 0 || (uint32_t)f->occ >= n) { f->a = 1.0f; continue; }
        f->clear = (uint8_t)d2s_occluder_clear(sec + MEM32(sec + 0x14u + (uint32_t)f->occ * 4u), &s_stage, fp, use);
        a = f->a + (f->clear ? rate : -rate);
        if (a > 1.0f) a = 1.0f;
        if (a < f->min) a = f->min;
        f->a = a;
    }
}

/* ── the draw lists ────────────────────────────────────────────────────── */
static void up_list(uint32_t va, int n)   /* {u16 object, s16 fade} */
{
    int i;
    for (i = 0; i < n; i++) put(xu16(va + (uint32_t)i * 4u), up_fade(xs16(va + (uint32_t)i * 4u + 2u)));
}
/* DemonsChurchUpper_DrawObjectList 0x22A0C0 */
static void up_draw_list(void)
{
    at_stage();
    put(0x79, 1.0f);
    up_list(XU_LIST, 13);
    additive_on(); up_list(XU_LIST_ADD, 9); additive_off();
}
/* _DrawAdditiveList 0x22A250 */
static void up_draw_additive(void) { additive_on(); at_stage(); up_list(XU_LIST_ADD2, 6); additive_off(); }
/* _DrawStencilObject 0x229700: object 0x3C under the fighters' stencil mask
 * (SetFighterStencilMask 1; DOA3 has no such mask: drawn plain) */
static void up_draw_stencil(void)
{
    at_stage();
    ex700(0x3C, 1.0f);
    put(0x72, 1.0f); put(0x51, 1.0f); put(0x78, 1.0f);
}
static void up_draw_list_b(void) { at_stage(); up_list(XU_LIST_B, 4); }   /* 0x22A1D0 */

/* ── the bells (0x229AC0, 0x22B5D0, 0x22C160, 0x229B10) ────────────────── */
static void bells_reset(void)
{
    int i;
    for (i = 0; i < 2; i++) {
        Bell *b = &s_up.bell[i];
        b->ax = b->ay = b->az = 0.0f; b->f7 = b->f8 = b->v = 0.0f; b->t = 0;
    }
    s_up.bell_seen = s_up.bell_count;
}
static void bells_ring(void)
{
    int i;
    for (i = 0; i < 2; i++) { Bell *b = &s_up.bell[i]; b->az = b->ay = b->ax = 0.0f; b->t = b->dur; }
    d2s_se_trigger(0x5F, NULL);
    d2s_se_trigger(0x60, NULL);
}
static void bells_update(int live)
{
    int i;
    if (frozen(live)) return;
    if (s_up.bell_seen < s_up.bell_count) bells_ring();
    for (i = 0; i < 2; i++) {
        Bell *b = &s_up.bell[i];
        float step = d2s_time_step(), t, k;
        if (b->t <= 0) continue;
        b->az += b->v * step;   /* both from +0x14, as 0x22C22D does */
        b->ax += b->v * step;
        t = (float)b->t;
        k = b->dur ? t / (float)b->dur : 0.0f;
        b->v = cos16((int32_t)((t / b->f15) * 360.0f * 182.04445f)) * b->f12 * k;
        b->f7 = cos16((int32_t)((t / b->f13) * 360.0f * 182.04445f)) * b->f10 * k;
        b->t = (int16_t)(b->t - (int16_t)(int)step);
        if (b->t < 1) b->t = 0;
    }
    s_up.bell_seen = s_up.bell_count;
}
static void bells_draw(void)
{
    int i;
    additive_off();
    for (i = 0; i < 2; i++) {
        Bell *b = &s_up.bell[i];
        at_stage();
        d2s_w_translate(b->pos[0], b->pos[1], b->pos[2]);
        d2s_w_rot_z((uint32_t)(int32_t)(b->az * 182.04445f) & 0xFFFFu);
        d2s_w_rot_y((uint32_t)(int32_t)(b->ay * 182.04445f) & 0xFFFFu);
        d2s_w_rot_x((uint32_t)(int32_t)(b->ax * 182.04445f) & 0xFFFFu);
        put(b->obj, 1.0f);
    }
    at_stage();
}

/* ── the spinning objects (0x229760 / 0x229860) ───────────────────────── */
static void spin_update(int live)
{
    int i;
    if (frozen(live)) return;
    for (i = 0; i < 8; i++) s_up.spin[i].ax += s_up.spin[i].speed * d2s_time_step();
}
static void spin_draw(void)
{
    int g, i;
    for (g = 0; g < 2; g++) {
        float a = up_fade(g ? 0 : 6);
        for (i = g * 4; i < g * 4 + 4; i++) {
            Spin *p = &s_up.spin[i];
            at_stage();
            d2s_w_translate(p->pos[0], p->pos[1], p->pos[2]);
            d2s_w_rot_y((uint32_t)(int32_t)(p->ay * 182.04445f) & 0xFFFFu);
            d2s_w_rot_x((uint32_t)(int32_t)(p->ax * 182.04445f) & 0xFFFFu);
            put(p->obj, a);
        }
        at_stage();
        put(g ? 0x75 : 0x76, a);
    }
}

/* ── the clock (0x229C30, 0x22B770, 0x229D40, 0x229F00) ────────────────── */
static void clock_init(void)
{
    int i;
    for (i = 0; i < 2; i++) s_up.hand[i].target = s_up.hand[i].angle = hand_angle(i);
    for (i = 2; i < 9; i++) s_up.hand[i].angle = hand_angle(2);
    d2s_fx_render_flags(d2s_obj_at(0x3F), 1, 0);
}
static void clock_update(int live)
{
    int i;
    if (!live) return;
    for (i = 0; i < 2; i++) {
        int32_t a = hand_angle(i);
        if (s_up.hand[i].target != a) {
            s_up.hand[i].target = a;
            if (i == 1) d2s_se_trigger(0x5E, NULL);   /* each minute */
        }
        damp_angle(&s_up.hand[i].angle, s_up.hand[i].target, 0xF, 8.0f, 0xFFFF);
    }
    for (i = 2; i < 9; i++) s_up.hand[i].angle += s_up.hand[i].target;   /* the gears: + their speed */
}
static void clock_face(void)
{
    float alpha = up_fade(7), a = alpha;
    int i;
    if (alpha >= 1.0f) d2s_draw_opaque(0x40);
    for (i = 0; i < 2; i++) {
        Hand *h = &s_up.hand[i];
        at_stage();
        d2s_w_translate(h->pos[0], h->pos[1], h->pos[2]);
        d2s_w_rot_z((uint32_t)h->angle & 0xFFFFu);
        put(h->obj, alpha);
    }
    for (i = 2; i < 9; i++) {
        Hand *h = &s_up.hand[i];
        at_stage();
        d2s_w_translate(h->pos[0], h->pos[1], h->pos[2]);
        d2s_w_rot_z((uint32_t)h->angle & 0xFFFFu);
        a = h->fade < 0 ? alpha : up_fade(h->fade);
        if (alpha <= a) a = alpha;
        put(h->obj, a);
    }
    at_stage();
    if (up_fade(7) <= a) a = up_fade(7);
    put(0x43, a);
}
static void clock_objects(void)
{
    float a = up_fade(7);
    at_stage();
    put(0x3E, a);
    if (a >= 1.0f) { ex700(0x41, 1.0f); ex700(0x3F, 1.0f); ex700(0x42, 1.0f); return; }
    put(0x41, a); put(0x40, a); put(0x3F, a); put(0x42, a);
}

/* ── the sky (0x229FF0, extra effects 1 and 3) ────────────────────────── */
static int s_up_reel;
static void sky_draw(void)
{
    float a = up_fade(7), b;
    at_stage();
    additive_on();
    if (!s_up_reel) {
        ex700(0x54, a);
        b = up_fade(6); if (up_fade(0) < b) b = up_fade(0);
        ex700(0x55, b * a);
        ex700(0x56, a);
    } else ex700(0x57, a);
    additive_off();
}

/* ── the ropes (0x22B990, 0x22BC70, 0x22A5A0, 0x22A350) ───────────────── */
static void ropes_reset(void)
{
    int i;
    for (i = 0; i < N_ROPES; i++) { Rope *r = &s_up.rope[i]; r->a = r->b = r->va = r->vb = 0.0f; r->hidden = 0; }
}
/* _JostleRopes: a fighter in splat state 1 / 4 pushes the ropes near its
 * bone 0 (the nearer the harder); one rope at random sways a little */
static void ropes_jostle(int live)
{
    int f, i;
    unsigned u;
    if (!live || d2s_replay() || MEM8(A_PAUSED) == 1) return;
    for (f = 0; f < 2; f++) {
        uint8_t st = MEM8(P_REC(f) + 0x40u);
        float bp[3];
        if (!d2s_fighter_shown(f) || (st != 1 && st != 4)) continue;
        d2s_bone_pos(f, 0, bp);
        if (st != 1) continue;
        for (i = 0; i < N_ROPES; i++) {
            Rope *r = &s_up.rope[i];
            float a[3] = { r->p0[0], r->p0[1] + 1.0f, r->p0[2] }, b[3] = { r->p3[0], r->p3[1] + 1.0f, r->p3[2] };
            float len = dist3(a, b), d = dist3(a, bp) + dist3(b, bp);
            if (r->hidden) continue;
            if (d < len * 4.0f) {
                float k = 1.0f - d / (len * 4.0f);
                r->a += (frnd() - 0.5f) * k;
                r->b += (frnd() - 0.5f) * k;
            }
        }
    }
    u = d2s_fx_rand() % 0x26u;
    if (u < N_ROPES && !s_up.rope[u].hidden) {
        s_up.rope[u].a += (frnd() - 0.5f) * 0.05f;
        s_up.rope[u].b += (frnd() - 0.5f) * 0.05f;
    }
}
/* _MoveRopes: two coupled damped springs (the random push is * dot(.., 0) = 0) */
static void ropes_move(int live)
{
    const float *k = s_up.rope_k;
    int i;
    if (frozen(live)) return;
    for (i = 0; i < N_ROPES; i++) {
        Rope *r = &s_up.rope[i];
        float ts = d2s_time_step();
        if (r->hidden) continue;
        r->va = (r->b - r->a) * k[3] + r->a * k[2] + r->va * k[1];
        r->vb = (r->a - r->b) * k[3] + r->b * k[2] + r->vb * k[1];
        r->a += r->va * ts;
        r->b += r->vb * ts;
    }
}
typedef struct { const D2SMat *m; uint32_t obj; float alpha; int n; float k; } RopeDraw;
/* _DrawRopeSegment 0x22A350 (ESI b, EDI a): the object stretched from a to
 * b, its side axes flipped on every other piece */
static void rope_seg(const float *a, const float *b, void *user)
{
    RopeDraw *rd = (RopeDraw *)user;
    float d[3], up[3] = { 0.0f, 1.0f, 0.0f }, s[3], u[3];
    const float *r1, *r2;
    float nu[3];
    D2SMat m;
    int k;
    for (k = 0; k < 3; k++) d[k] = (b[k] - a[k]) * rd->k;
    cross3(d, up, s);
    cross3(d, s, u);
    norm3(u); norm3(s);
    if ((rd->n & 1) == 0) { nu[0] = -u[0]; nu[1] = -u[1]; nu[2] = -u[2]; r1 = s; r2 = nu; }
    else { r1 = u; r2 = s; }
    m_ident(&m);
    for (k = 0; k < 3; k++) { m.m[k] = d[k] * 0.5f; m.m[4 + k] = r1[k]; m.m[8 + k] = r2[k]; }
    d2s_w = *rd->m;
    d2s_w_translate((a[0] + b[0]) * 0.5f, (a[1] + b[1]) * 0.5f, (a[2] + b[2]) * 0.5f);
    w_rh(&m);
    d2s_w_rot_z(0x4000);
    if (rd->alpha == 1.0f) d2s_draw_opaque(rd->obj);
    else d2s_draw_alpha(rd->obj, rd->alpha);
    rd->n++;
}
static void ropes_draw(void)
{
    RopeDraw rd;
    int i, k;
    rd.m = &s_stage; rd.obj = 9; rd.k = 10.683761f; rd.alpha = 1.0f;
    for (i = 0; i < N_ROPES; i++) {
        Rope *r = &s_up.rope[i];
        float P[4][3], d[3], sa, ca, sb;
        if (r->hidden) continue;
        rd.alpha = r->fa < 0 ? 1.0f : up_fade(r->fa);
        if (r->fb >= 0 && up_fade(r->fb) < rd.alpha) rd.alpha = up_fade(r->fb);
        for (k = 0; k < 3; k++) {
            d[k] = (r->p3[k] - r->p0[k]) * 0.33f;
            P[0][k] = r->p0[k]; P[3][k] = r->p3[k];
            P[1][k] = r->p0[k] + d[k]; P[2][k] = r->p3[k] - d[k];
        }
        sa = sin16((int32_t)(s_up.rope_k[0] * r->a * 182.04445f));
        ca = cos16((int32_t)(s_up.rope_k[0] * r->a * 182.04445f));
        P[1][0] -= sa * 0.2f; P[1][1] -= ca * 0.2f; P[1][2] += sa * 0.2f;
        sb = sin16((int32_t)(s_up.rope_k[0] * r->b * 182.04445f));
        P[2][0] -= sb * 0.2f; P[2][1] -= cos16((int32_t)(s_up.rope_k[0] * r->b * 182.04445f)) * 0.2f; P[2][2] += sb * 0.2f;
        rd.n = 0;
        curve((const float (*)[3])P, (int)(int8_t)r->segs, rope_seg, &rd);
    }
}

/* ── the flyers (0x22C310, 0x22A930, 0x22BE20, 0x22A9A0) ──────────────── */
/* the wing animations' callbacks (0x78145C: {frames, callback, -}) */
static float wing_weight(const Flyer *f)
{
    if (f->cb == X_WING_SIN6) return sin16((int32_t)((float)f->left * 6.0f * 182.04445f)) * 0.15f;
    if (f->cb == X_WING_SIN12) return sin16((int32_t)((float)f->left * 12.0f * 182.04445f));
    return 0.0f;
}
static void wing_pick(Flyer *f, int k)
{
    f->state = k;
    f->left = (int32_t)xu32(XU_WING_ANIMS + (uint32_t)k * 12u);
    f->cb = xu32(XU_WING_ANIMS + (uint32_t)k * 12u + 4u);
}
/* _SetupMorphData (Lifecycle 1): DOA2U copies section 2's block twice
 * (0x5DA10: its header and destination lists) for flyers 1 and 2 */
static uint32_t s_blk_copy[2];
static void flyers_load(void)
{
    uint32_t sec = d2s_fx_dat_section(2), blk, need, at;
    int c, i;
    s_blk_copy[0] = s_blk_copy[1] = 0;
    if (!sec || MEM32(sec) != 0x767061u) return;   /* "apv" */
    blk = sec + MEM32(sec + 8u);
    need = 2u * (0x1Cu + (MEM32(blk + 8u) + MEM32(blk + 0xCu)) * 4u);
    if (need > 0x40000u) return;
    if (!s_up.copy_buf || s_up.copy_size < need) { s_up.copy_buf = xbox_HeapAllocHigh(need, 16); s_up.copy_size = need; }
    if (!s_up.copy_buf || s_up.copy_buf < sec) {   /* the copies' lists must sit above the section (D2SFxMorph.rel) */
        fprintf(stderr, TAG " flyers: no room for the block copies (flyers 1 / 2 keep their wings)\n");
        return;
    }
    at = s_up.copy_buf;
    for (c = 0; c < 2; c++) {
        uint32_t d = at;
        at += 0x1Cu;
        MEM32(d) = MEM32(blk); MEM32(d + 4u) = MEM32(blk + 4u); MEM32(d + 0x10u) = MEM32(blk + 0x10u);
        for (i = 0; i < 2; i++) {
            uint32_t src = MEM32(blk + 0x14u + (uint32_t)i * 4u), n = MEM32(blk + 8u + (uint32_t)i * 4u), j;
            MEM32(d + 8u + (uint32_t)i * 4u) = 0; MEM32(d + 0x14u + (uint32_t)i * 4u) = 0;
            if (!src) continue;
            if (src < sec) src += sec;
            MEM32(d + 8u + (uint32_t)i * 4u) = n;
            MEM32(d + 0x14u + (uint32_t)i * 4u) = at;
            for (j = 0; j < n; j++, at += 4u) MEM32(at) = MEM32(src + j * 4u);
        }
        s_blk_copy[c] = d;
    }
}
static void flyers_move(int live);
static void flyers_init(void)
{
    uint32_t sec = d2s_fx_dat_section(2);
    int i, k;
    memset(s_up.morph, 0, sizeof s_up.morph);
    if (sec && MEM32(sec) == 0x767061u)
        d2s_fx_morph_prepare(&s_up.morph[0], sec + MEM32(sec + 8u), d2s_obj_at(xu16(XU_FLYER_OBJS)), 0, sec);
    for (i = 1; i < N_FLYERS; i++) {   /* blocks E3C600 + (i - 1) * 0x1C: DOA2U made two */
        uint32_t blk = i <= 2 ? s_blk_copy[i - 1] : 0;
        d2s_fx_morph_prepare(&s_up.morph[i], blk, d2s_obj_at(xu16(XU_FLYER_OBJS + (uint32_t)i * 2u)), 0, sec);
    }
    for (i = 0; i < N_FLYERS; i++) {
        Flyer *f = &s_up.fly[i];
        uint32_t e = XU_PATHS + (uint32_t)i * 0x1Cu;
        memset(f, 0, sizeof *f);
        for (k = 0; k < 3; k++) f->centre[k] = xf(e + (uint32_t)k * 4u);
        f->ry = (int32_t)xu32(e + 0x14u);
        f->ph0 = 0; f->ph1 = 0;
        f->sp0 = (i & 1) ? 0x20 : -0x20;
        f->sp1 = (int32_t)xu32(e + 0x18u);
        f->radius = xf(e + 0x10u);
        f->scale = 1.0f;
        f->pos[0] = cos16(0) * f->radius; f->pos[1] = 0.0f; f->pos[2] = sin16(f->ph1) * f->radius;
        f->obj = xu16(XU_FLYER_OBJS + (uint32_t)i * 2u);
        wing_pick(f, (int)(d2s_fx_rand() & 3u));
    }
    flyers_move(1);
    flyers_move(1);
}
static void flyers_move(int live)
{
    int i, k;
    if (frozen(live)) return;
    for (i = 0; i < N_FLYERS; i++) {
        Flyer *f = &s_up.fly[i];
        D2SFxMorph *m = &s_up.morph[i];
        float w;
        memcpy(f->pvel, f->vel, 16);
        memcpy(f->vel, f->pos, 16);
        f->pos[0] = sin16(f->ph1) * f->radius + sin16(f->ph1) * f->radius;
        f->pos[1] = cos16(f->ph0);
        f->pos[2] = sin16(f->ph1 * 2) * f->radius;
        f->ahead[0] = sin16(f->sp1 * 0xB4 + f->ph1) * f->radius * 2.0f;
        f->ahead[1] = cos16(f->sp0 * 0xB4 + f->ph0) * 15.0f;
        f->ahead[2] = sin16((f->sp1 * 0xB4 + f->ph1) * 2) * f->radius;
        for (k = 0; k < 4; k++) f->vel[k] = f->pos[k] - f->vel[k];
        f->ph1 = (f->sp1 + f->ph1) & 0xFFFF;
        f->ph0 = (f->sp0 + f->ph0) & 0xFFFF;
        if (--f->left < 1) wing_pick(f, f->state < 2 ? (int)(d2s_fx_rand() & 3u) : (int)(d2s_fx_rand() & 1u));
        w = wing_weight(f);
        f->w = w;
        if (!m->block) continue;
        m->key_a = d2s_fx_morph_key(m, 0); m->key_b = d2s_fx_morph_key(m, 1); m->key_0 = d2s_fx_morph_key(m, 2);
        m->w_a = 1.0f - fabsf(w);
        m->w_b = w < 0.0f ? -w : 0.0f;
        m->w_0 = w < 0.0f ? 0.0f : w;
        m->model = d2s_obj_at(f->obj);
        m->dirty = 1;
        d2s_fx_morph_apply(m);
    }
}
static void flyers_draw(void)
{
    const float up[3] = { 0.0f, 1.0f, 0.0f };
    int i;
    for (i = 0; i < N_FLYERS; i++) {
        Flyer *f = &s_up.fly[i];
        float h, ph, side[3];
        int32_t bank;
        at_stage();
        d2s_w_translate(f->centre[0], f->centre[1], f->centre[2]);
        d2s_w_rot_y((uint32_t)f->ry & 0xFFFFu);
        d2s_w_translate(f->pos[0], f->pos[1], f->pos[2]);
        if (f->vel[2] == 0.0f) d2s_w_rot_y(f->vel[0] <= 0.0f ? 0xC000u : 0x4000u);
        else d2s_w_rot_y((uint32_t)atan16(f->vel[0], f->vel[2]));
        h = sqrtf(f->vel[0] * f->vel[0] + f->vel[2] * f->vel[2]);
        ph = sqrtf(f->pvel[0] * f->pvel[0] + f->pvel[2] * f->pvel[2]);
        d2s_w_rot_x((uint32_t)atan16(0.0f - f->vel[1], h));
        cross3(f->pvel, up, side);
        norm3(side);
        {   /* FUN_00283650: acos * 0x8000 / pi */
            float c = h > 0.0f ? ph / h : 1.0f;
            int32_t ac;
            if (c > 1.0f) c = 1.0f;
            if (c < -1.0f) c = -1.0f;
            ac = (int32_t)(acosf(c) * 10430.378f);
            bank = (dot3(side, f->vel) <= 0.0f ? -1 : 1) * (ac & 0x7FFF) * 5;
        }
        d2s_w_rot_z((uint32_t)bank & 0xFFFFu);
        d2s_w_scale3(f->scale, f->scale, f->scale);
        ex700(f->obj, 1.0f);
    }
    at_stage();
}

/* ── the flocks (0x22AC50, 0x22ADA0, 0x22AE40) ────────────────────────── */
static float cfg_f(int g, int off) { float v; memcpy(&v, s_up.flock_cfg[g] + off, 4); return v; }
static int32_t cfg_i(int g, int off) { int32_t v; memcpy(&v, s_up.flock_cfg[g] + off, 4); return v; }
static void flocks_init(void)
{
    int g, i;
    for (g = 0; g < 2; g++) {
        int16_t n;
        memcpy(&n, s_up.flock_cfg[g], 2);
        s_up.nbirds[g] = n < 0 ? 0 : n > N_BIRDS ? N_BIRDS : n;
        for (i = 0; i < s_up.nbirds[g]; i++) {
            Bird *b = &s_up.bird[g][i];
            b->cfg = g;
            b->frame = i % 15;
            b->rf = frnd(); b->yf = frnd(); b->speed = frnd() + 0.5f;
            b->angle = (int32_t)(d2s_fx_rand() >> 1) & 0xFFFF;
            b->bob = frnd();
            b->bob_a = (int32_t)((d2s_fx_rand() & 0x7FFFu) << 1);
            b->bob_s = (int32_t)(d2s_fx_rand() % 0xB6u);
        }
    }
}
static int32_t bird_next(const Bird *b)
{
    int g = b->cfg;
    return (int32_t)(((cos16(b->angle << 1) + 1.0f) * 0.5f * cfg_f(g, 0x1C) + cfg_f(g, 0x20)) * (float)cfg_i(g, 0x34) * b->speed + (float)b->angle);
}
static void flocks_move(int live)
{
    int g, i;
    if (!live || MEM8(A_PAUSED) == 1) return;
    for (g = 0; g < 2; g++)
        for (i = 0; i < s_up.nbirds[g]; i++) {
            Bird *b = &s_up.bird[g][i];
            b->frame = (b->frame + 1) % 15;
            b->angle = bird_next(b);
            b->bob_a += b->bob_s;
        }
}
static void bird_point(const Bird *b, int32_t ang, float r, float y, float *o)
{
    int g = b->cfg;
    float x = sin16(ang) * r, z = cfg_f(g, 0x14) * cos16(ang) * r, s, c;
    d2s_sincos16((uint32_t)cfg_i(g, 0x18) & 0xFFFFu, &s, &c);   /* RotateWorkMatrixY on (x, 0, z) */
    o[0] = x * c - z * s + cfg_f(g, 4);
    o[1] = y;
    o[2] = x * s + z * c + cfg_f(g, 0xC);
}
static void flocks_draw(void)
{
    int g, i;
    for (g = 0; g < 2; g++)
        for (i = 0; i < s_up.nbirds[g]; i++) {
            const Bird *b = &s_up.bird[g][i];
            float r = (cfg_f(g, 0x28) - cfg_f(g, 0x24)) * b->rf + cfg_f(g, 0x24);
            float y = cfg_f(g, 0x2C) + sin16(b->bob_a) * b->bob + (cfg_f(g, 0x30) - cfg_f(g, 0x2C)) * b->yf;
            float p[3], q[3];
            bird_point(b, b->angle, r, y, p);
            bird_point(b, bird_next(b), r, y, q);
            at_stage();
            d2s_w_translate(p[0], p[1], p[2]);
            d2s_w_rot_y((uint32_t)atan16(p[2] - q[2], q[0] - p[0]));
            ex700(s_up.flock_obj[b->frame % 15], 1.0f);
        }
    at_stage();
}

/* ── the rail-hit sound (0x22AC30 -> 0x22C000) ────────────────────────── */
static void up_wall_hit_se(void)
{
    float bp[4] = { 0, 0, 0, 0 };
    if (s_up.rail < 2) {
        d2s_bone_pos(s_up.rail, 0, bp);
        d2s_se_trigger(bp[1] >= 5.0f ? 0x62u : 0x61u, bp);
    }
    s_up.rail = 2;
}

/* ── system B: a throw into the bell (DOA2U 0x106AA0 -> 0x145FD0) ───────
 * DOA3 has no throw-into-prop rule. The host runs DOA2U's pick when a
 * fighter becomes thrown (Player +0x33 0xA): the prop in the thrown
 * fighter's throw direction (its rotation + 0x4000) within 2.0 of its
 * ellipse and +-(0x1555 + (rx + rz) / 2 / gap * 7281); the thrown fighter's
 * slam / splat before the throw ends is the prop's impact (DOA2U's
 * GroundSlamType 3 -> NotifyStagePropImpact 0x14A350). */
static int prop_pick(const float (*coll)[7], const uint8_t *off, int n, float x, float z, int32_t dir)
{
    int i, best = -1;
    int32_t best_d = 0;
    for (i = 0; i < n; i++) {
        const float *c = coll[i];
        float dx, dz, d, rx, rz, gap;
        int32_t ang, da;
        if (off && off[i]) continue;
        dx = c[0] - x; dz = c[2] - z;
        ang = atan16(dx, dz);
        d = sqrtf(dx * dx + dz * dz);
        rx = sin16(ang) * c[4]; rz = cos16(ang) * c[6];
        gap = d - sqrtf(rx * rx + rz * rz);
        if (gap > 2.0f) continue;
        if (gap < 0.0f) gap = 1e-05f;
        da = (int32_t)(((uint32_t)(ang - dir) - 0x8000u) & 0xFFFFu) - 0x8000;
        if (da < 0) da = -da;
        if ((float)da > ((c[6] + c[4]) * 0.5f / gap) * 7281.0f + (float)0x1555) continue;
        if (best >= 0 && best_d <= da) continue;
        best = i; best_d = da;
    }
    return best;
}
/* per fighter: the thrown state's start picks; 1 frame's state kept */
static int thrown_pick(int f, const float (*coll)[7], const uint8_t *off, int n, uint8_t *last33, int *pick)
{
    uint8_t st = MEM8(P_REC(f) + 0x33u);
    int started = st == 0xA && last33[f] != 0xA;
    if (st != 0xA) pick[f] = -1;
    last33[f] = st;
    if (started) {
        int32_t dir = (int32_t)(MEM16(P_REC(f) + 0x14u) + 0x4000u) & 0xFFFF;
        pick[f] = prop_pick(coll, off, n, MEMF(P_REC(f) + 4u), MEMF(P_REC(f) + 0xCu), dir);
        if (d2s_test() && pick[f] >= 0) { fprintf(stderr, TAG " throw: fighter %d toward prop %d\n", f, pick[f]); fflush(stderr); }
    }
    return pick[f];
}
static uint8_t s_up_last33[2];

/* DemonsChurchUpper_OnBellImpact 0x22AC00 */
static void bell_impact(int f)
{
    (void)f;
    s_up.bell_count++;
    s_up.bell_hit = 2;
    if (s_up.bell_count == 0) { s_up.bell_count = 1; s_up.bell_seen = 0; }
}

/* the stage's event (GuestStage.event): DOA2U's 0x14A380 on a splat into a
 * 0x1F / 0x20 wall (the rail hit); the throw's slam / splat into the bell */
void dc_event(int f, int kind, int wall2u)
{
    if (f < 0 || f > 1) return;
    if (kind == D2S_EV_SPLAT && (wall2u == 0x1F || wall2u == 0x20)) { s_up.rail = (uint8_t)f; s_up.rail2 = (uint8_t)f; }
    if ((kind & 0xFF) == D2S_EV_SLAM_GROUND || kind == D2S_EV_SLAM_WALL || kind == D2S_EV_SPLAT) {
        if (s_up.thrown[f] >= 0) { bell_impact(f); s_up.thrown[f] = -1; }
    }
}

/* ── load / round ──────────────────────────────────────────────────────── */
static void up_load(void)
{
    static const uint32_t k_flags[] = { 0x3D, 0x54, 0x55, 0x56, 0x57, 0x73 };
    unsigned i;
    for (i = 0; i < sizeof k_flags / sizeof k_flags[0]; i++) d2s_fx_render_flags(d2s_obj_at(k_flags[i]), 1, 0);
    flyers_load();
}
/* DemonsChurchUpper_Init 0x22C4B0 */
static void up_round(void)
{
    static const int k_fades[] = { 0, 2, 3, 4, 6, 7 };
    unsigned i;
    s_up.bell_hit = 2; s_up.bell_count = 0; s_up.rail = 2; s_up.rail2 = 2;
    s_up.thrown[0] = s_up.thrown[1] = -1;
    s_up_last33[0] = s_up_last33[1] = 0;
    clock_read();
    for (i = 0; i < sizeof k_fades / sizeof k_fades[0]; i++) s_up.fade[k_fades[i]].a = 1.0f;
    flocks_init();
    clock_init();
    bells_reset();
    if (s_up.flare_ok) d2s_fx_flare_reset(&s_up.flare);
    ropes_reset();
    flyers_init();
}

/* the upper's D2STiers: one transition (TID 0) into the lower, at once */
static int up_next_area(int f, float x, float z, int area, int *tid)
{
    (void)x; (void)z; (void)area;
    *tid = 0;
    s_tier.pending = 1;
    s_tier.faller = f > 1 ? (int)(MEM8(A_FALLER) & 1u) : f;
    return 0;
}
static const D2STiers k_up_tiers = {
    NULL, up_next_area, { 0 }, 0, 1u /* TID 0 at once (0x108200 cases 0 / 1 on 0xC) */,
    NULL, 0, { { 0, 0 } }, { { 0, 0, 0 } }, { { 0, 0, 0, 0 } }, 0, NULL
};

int dc_boot(void)
{
    float c[1][3];
    if (!up_tables()) return 0;
    s_up.flare_ok = d2s_fx_flare_init(&s_up.flare, XU_SUNS, XU_FLARE, 0);
    d2s_tiers_set(S_UP, &k_up_tiers);
    /* the bell as a move-boundary circle (DOA2U 0x1016A0: rx + 0.5, type 0x11) */
    c[0][0] = s_up.coll[0]; c[0][1] = s_up.coll[2]; c[0][2] = s_up.coll[4] + 0.5f;
    d2s_move_bounds_circles(S_UP, 0, (const float (*)[3])c, 1);
    s_up.ready = 1;
    if (d2s_test()) {
        fprintf(stderr, TAG " upper boot: flare %d, bell (%.2f, %.2f) r %.2f, ropes %d\n", s_up.flare_ok, c[0][0], c[0][1], c[0][2], N_ROPES);
        fflush(stderr);
    }
    return 1;
}

/* DemonsChurchUpper_UpdateAndDraw 0x22C6D0 */
void dc_draw(int live)
{
    uint32_t slot = MEM8(A_STAGE_BANK_INDEX), xpr = MEM32(A_SLOT_FILES + slot * 12u);
    int f, fight = d2s_live_fight(), rs;
    if (!xpr || !s_up.ready) return;
    if (d2s_take_load(S_UP)) s_up.last_xpr = 0;   /* rollback.490: loaded again at the same address */
    rs = d2s_take_reset(S_UP);
    if (xpr != s_up.last_xpr) { s_up.last_xpr = xpr; up_load(); up_round(); s_tier.pending = 0; }
    else if (rs && !d2s_replay()) {
        /* a round on the upper after a fall: DOA2U's bell reset stops the
         * lower's sounds (0x22C160) */
        if (s_tier.last == 1) d2s_se_stop_all();
        up_round();
        s_tier.pending = 0;
    }
    s_up.live = live;
    s_up_reel = reel(live);
    if (live && fight && !d2s_replay())
        for (f = 0; f < 2; f++) s_up.thrown[f] = thrown_pick(f, (const float (*)[7])&s_up.coll, NULL, 1, s_up_last33, s_up.thrown);
    d2s_camera_update();
    d2s_push_matrix();
    if (live) clock_read();
    stage_matrix();
    lights_base(S_UP);
    if (s_up.flare_ok) d2s_fx_flare_occlusion(&s_up.flare);   /* TestLensFlareSuns(0x780730) */
    up_fades(live);
    up_draw_list();
    up_draw_additive();
    up_draw_stencil();
    up_draw_list_b();
    bells_update(live);
    lights_set(XU_LIGHTS_BL);
    at_stage();
    bells_draw();
    lights_base(S_UP);
    at_stage();
    put(xu16(XU_OBJ_702), 1.0f);
    spin_update(live);
    lights_set(XU_LIGHTS_SP);
    spin_draw();
    lights_base(S_UP);
    ropes_jostle(live);
    ropes_move(live);
    at_stage();
    clock_update(live);
    clock_face();
    at_stage();
    ex700(0x2C, 1.0f);
    for (f = 0; f < 7; f++) put(xu16(XU_OBJ7 + (uint32_t)f * 2u), 1.0f);
    ex700(0x71, 1.0f); ex700(0x73, 1.0f);
    for (f = 0; f < 17; f++) ex700(xu16(XU_OBJ17 + (uint32_t)f * 2u), 1.0f);
    at_stage();
    d2s_w_rot_y(0);   /* E3C7B8: never written (0) */
    ex700(0x53, 1.0f); ex700(0x52, 1.0f);
    if (!frozen(live)) {
        d2s_fx_uv_scroll(d2s_obj_at(0x5C), 0.0f, d2s_time_step() * -0.0015f);
        d2s_fx_uv_scroll(d2s_obj_at(0x5D), 0.0f, d2s_time_step() * -0.001f);
    }
    at_stage();   /* _DrawScrollObjects 0x229A40 */
    ex700(0x5D, 1.0f); ex700(0x5C, 1.0f);
    additive_on(); ex700(0x5E, 1.0f); additive_off();
    flyers_move(live);
    flyers_draw();
    flocks_move(live);
    flocks_draw();
    clock_objects();
    at_stage();
    ex700(0x3D, 1.0f);   /* under the fighters' stencil mask in DOA2U */
    additive_on(); ex700(0x6E, 1.0f); additive_off();
    at_stage();
    put(0x70, up_fade(6));
    put(0x6F, up_fade(0));
    ropes_draw();
    d2s_extra_effect(1, dc_sky);
    d2s_extra_effect(3, dc_sky);
    if (live) up_wall_hit_se();
    d2s_pop_matrix();
    s_tier.last = 0;
}

/* extra effects 1 / 3 (the sky twice, d2s_extra_effect; until 2026-12-23
 * queued by dc_late, after the last list had run: never drawn), the glow
 * (ApplyStageGlow(1) with Init's target {4, 4, 0.3, 0.75}) and 5 (the lens
 * flare) */
static void dc_sky(void) { d2s_push_matrix(); stage_matrix(); sky_draw(); d2s_pop_matrix(); }
void dc_late(void)
{
    if (!s_up.ready || d2s_current() != S_UP) return;
    d2s_push_matrix();
    stage_matrix();
    d2s_fx_glow(0.3f, 0.75f, 4u);
    if (s_up.flare_ok) {
        at_stage();
        s_up.flare.paused = MEM8(A_PAUSED) == 1;
        d2s_fx_flare_draw(&s_up.flare, 1.0f);
    }
    d2s_pop_matrix();
}

/* GetStageSurfaceType 0x14A4C0: 4 everywhere on the upper */
int dc_surface(float x, float z) { (void)x; (void)z; return 4; }

/* the replay (DOA2U's record +0x44 / +0x45 / +0x46 on the upper, the
 * 0x22B640 sync): the bell's count and fighter, the rail-hit fighter */
void dc_replay(uint8_t *bytes, int play)
{
    if (!play) {
        bytes[0] = s_up.bell_hit; bytes[1] = s_up.bell_count; bytes[2] = s_up.rail2;
        s_up.rail2 = 2;
        return;
    }
    if (bytes[1] < s_up.bell_count) { s_up.bell_count = bytes[1]; bells_reset(); }
    s_up.bell_hit = bytes[0] & 0xFu;
    s_up.bell_count = bytes[1];
    s_up.rail = bytes[2] < 2 ? bytes[2] : 2;
}

/* DOA2U 0x107B60's keep rule for state 4 on 0xC (docs/DEMONSCHURCH_PORT.md
 * 7.1): hit or thrown toward the wall with the impact pending, within 3.0 of
 * it (or its side), no fighter in the win pose at all, the other fighter
 * not in state 4 and not falling; -1 not this stage */
int dc_fall_kept(int f)
{
    uint32_t o, st, side;
    if (f < 0 || f > 1 || d2s_current() != S_UP) return -1;
    o = (uint32_t)f ^ 1u;
    st = MEM8(D2S_VA(0x9B25BCu) + (uint32_t)f);
    side = MEM8(D2S_VA(0x9B2890u) + (uint32_t)f);
    return (st == 2 || st == 4) && MEM8(D2S_VA(0x9B2568u) + (uint32_t)f) == 1
        && (MEMF(D2S_VA(0x9B2744u) + (uint32_t)f * 4u) <= 3.0f || side != 0)
        && MEM8(A_PHASE) != 4
        && MEM8(D2S_PLAYERS + o * 0x68u + 0x40u) != 4 && MEM8(D2S_VA(0x9B26BCu) + o) == 0;
}

/* ══ the lower tier ═══════════════════════════════════════════════════════ */
#define XL_OBJ2       0x781594u   /* 2 u16, opaque */
#define XL_FADES      0x781598u   /* 19 {u16 occluder, -, alpha, min, clear}, 0x10 each */
#define XL_LIGHTS0    0x7816C8u   /* DemonsChurch_ApplyLightSet 0 / 1 / 2 (4 x 0x58 each) */
#define XL_LIGHTS1    0x781828u
#define XL_LIGHTS2    0x781988u
#define XL_FALL_LIGHTS 0x781AE8u  /* the fighters' lights while one is above 17 */
#define XL_FOG        0x781C48u   /* the floor's / late objects' fog */
#define XL_PEW_COLL   0x781C78u   /* g_flDemonsChurchPewColliders: 4 x {x, y, z, -, rx, h, rz} */
#define XL_CAND_COLL  0x781CF8u   /* g_flDemonsChurchCandelabraColliders: 3 */
#define XL_CYLS       0x781D50u   /* 7 fade cylinders (ProcessCylinderOccluderFades), 0x20 each */
#define XL_CANDLES    0x781E30u   /* 12 wall candles {pos, -, flicker, s16 fade}, 0x18 each */
#define XL_FLAMES     0x781F50u   /* 3 x 10 {s16 candle, -, flicker} */
#define XL_CANDELABRA 0x782040u   /* 3 {pos, -, u8 flames, s8 cylinder, down, hidden}, 0x14 each */
#define XL_CAND_CANDLES 0x782080u /* 16 {pos, -, y angle}, 0x14 each */
#define XL_STRUCT8    0x782790u   /* 8 {u16 obj, s16 fade} */
#define XL_INST9      0x7827B0u   /* 4 {pos, -, y angle, s16 fade}, 0x1C: object 9 */
#define XL_INST28     0x782820u   /* 3 {pos, .., s16 fade at +0x18}, 0x1C: object 0x28 */
#define XL_INST2B     0x782878u   /* 3: object 0x2B */
#define XL_INSTC      0x7828CCu   /* 2 {pos, -, y angle, s16 fade}: object 0xC */
#define XL_COLUMNS    0x782908u   /* 13 {pos, -, s16 fade}, 0x14 each */
#define XL_FADED3     0x782A0Cu   /* 3 {obj, fade} */
#define XL_OCC14      0x782A18u   /* 14 {obj, fade} */
#define XL_OCC11      0x782A50u   /* 11 {obj, fade}: drawn while faded */
#define XL_LATE9      0x782A7Cu   /* 9 u16 (the look-up view) */
#define XL_LATE2      0x782A90u   /* 2 u16 (eye z < 17.5) */
#define XL_PEWS       0x782BB0u   /* 4 {pos, -, y angle, s16 cylinder, u8 light set, broken}, 0x18 each */
#define XL_ALTAR6     0x78876Cu   /* 6 {obj, fade} + {obj, fade} (0x702) */
#define XL_ROPE_K     0x788788u   /* {sway scale, damping, spring, coupling, jostle} */
#define XL_ROPES      0x7887A0u   /* 11 ropes, 0x30 each */
#define XL_SHAFTS     0x789360u   /* 4 {pos, -, y angle, s16 fade}, 0x18 each */
#define XL_SHAFT_TRIS 0x789420u   /* 4 x 3 vec4: the shafts' triangles (eye distance) */
#define X_SCONCE_X    0x231BD6u   /* DemonsChurchLower_DrawWallCandles' PUSH immediates: */
#define X_SCONCE_Y    0x231BD1u   /*   the two sconces (object 0x34) at (x, y, z0 / z1) */
#define X_SCONCE_Z0   0x231BCCu
#define X_SCONCE_Z1   0x231C29u
#define X_RUMBLE_MAP  0x4649F2u   /* ResolveRumblePatternId: ids 0x427-0x88F through u16 [id] */
#define X_RUMBLE_TAB  0x7BE278u   /* RumblePatternTable: {u16 frames x5, left, right}.. */

#define N_LFADES 19
#define N_LROPES 11

/* ── a pad rumble (StartRumbleNoSource 0x292BC0 -> 0x292AC0 / UpdateRumble
 * 0x292FE0): DOA2U's pattern from DOA2.xbe ({duration in 1/5 frames,
 * left, right} until 0 / -1), held a frame at a time through DOA3's
 * request 0xBB440 (AL fighter, ESI / EDX the motors), which DOA3's rumble
 * task applies when that pad's vibration option is on. Not in replays. */
static struct { uint32_t p; int32_t left; } s_rumble[2];
static void rumble_start(int f, uint32_t id)
{
    uint32_t r = id;
    if (f < 0 || f > 1 || d2s_replay()) return;
    if (id >= 0x890u) r = 0x426u;
    else if (id >= 0x427u) r = (uint32_t)(int32_t)xs16(X_RUMBLE_MAP + id * 2u);
    if (r >= 0x427u) r = 0x426u;
    s_rumble[f].p = xu32(X_RUMBLE_TAB + r * 4u);
    s_rumble[f].left = s_rumble[f].p ? xs16(s_rumble[f].p) : 0;
    if (s_rumble[f].left <= 0) s_rumble[f].p = 0;
}
static void rumble_frame(void)
{
    uint32_t se = eax, ss = esi, sd = edx;
    int f;
    if (d2s_replay() || MEM8(A_PAUSED) == 1) return;
    for (f = 0; f < 2; f++) {
        uint32_t p = s_rumble[f].p;
        if (!p) continue;
        SET_LO8(eax, (uint8_t)f); esi = xu16(p + 2u); edx = xu16(p + 4u);
        PUSH32(esp, 0); sub_000BB440();
        s_rumble[f].left -= 5;
        while (s_rumble[f].p && s_rumble[f].left <= 0) {
            int16_t d;
            s_rumble[f].p += 6u;
            d = xs16(s_rumble[f].p);
            if (d <= 0) s_rumble[f].p = 0;   /* the end (a loop: none of these) */
            else s_rumble[f].left += d;
        }
    }
    eax = se; esi = ss; edx = sd;
}

typedef struct { float pos[3]; float flick; int16_t fade; } Candle;
typedef struct { float pos[3]; uint8_t flames; int8_t cyl; uint8_t down, hidden; } Candelabra;
typedef struct { float pos[3]; uint32_t ry; int16_t cyl; uint8_t light, broken; } Pew;

static struct {
    int ready;
    uint32_t last_xpr;
    Fade fade[N_LFADES];
    D2SFxCyl cyl[7];
    Candle candle[12];
    Candelabra cand[3];
    float flame_flick[3][10];
    int16_t flame_candle[3][10];
    float cand_candle[16][4]; uint32_t cand_candle_ry[16];
    D2SMat cand_m[3];
    Pew pew[4];
    float pew_coll[4][7], cand_coll[3][7];
    Rope rope[N_LROPES];
    float rope_k[5];
    float sconce[4];
    int lookup;            /* E42594: the look-up view */
    int trans;             /* DOA2U's StageTransitionPhase != 0: a tier switch ran this round */
    int arrive_t;          /* E3CB58: the arrival's frame (-1 none) */
    int arriving;          /* E3CB5C */
    int landed;            /* E3CCCC */
    int land_t;            /* E3CCC8 */
    /* E3D900..E3D904 */
    uint8_t pew_f, pew_i, cand_f, cand_i, rail, rail2;
    int thrown[2];
    uint8_t last33[2];
    int live;
} s_lo;

static float lo_fade(int i) { return i < 0 || i >= N_LFADES ? 1.0f : s_lo.fade[i].a; }
static float min2(float a, float b) { return a < b ? a : b; }
static float cyl_a(int i) { return i < 0 || i >= 7 ? 1.0f : s_lo.cyl[i].a; }

static void rope_load(Rope *r, uint32_t e)
{
    int k;
    for (k = 0; k < 3; k++) { r->p0[k] = xf(e + (uint32_t)k * 4u); r->p3[k] = xf(e + 0xCu + (uint32_t)k * 4u); }
    r->fa = xs16(e + 0x18u); r->fb = xs16(e + 0x1Au); r->segs = xu8(e + 0x1Cu); r->hidden = xu8(e + 0x1Eu);
}
static int lo_tables(void)
{
    int i, k;
    if (!xa(XL_SHAFT_TRIS, 0xC0) || !xa(XL_FADES, N_LFADES * 16u) || !xa(XL_PEWS, 0x60)) return 0;
    for (i = 0; i < N_LFADES; i++) {
        s_lo.fade[i].occ = xs16(XL_FADES + (uint32_t)i * 16u);
        s_lo.fade[i].min = xf(XL_FADES + (uint32_t)i * 16u + 8u);
        s_lo.fade[i].a = 1.0f;
    }
    for (i = 0; i < 12; i++) {
        uint32_t e = XL_CANDLES + (uint32_t)i * 0x18u;
        for (k = 0; k < 3; k++) s_lo.candle[i].pos[k] = xf(e + (uint32_t)k * 4u);
        s_lo.candle[i].fade = xs16(e + 0x14u);
    }
    for (i = 0; i < 3; i++) {
        uint32_t e = XL_CANDELABRA + (uint32_t)i * 0x14u;
        for (k = 0; k < 3; k++) s_lo.cand[i].pos[k] = xf(e + (uint32_t)k * 4u);
        s_lo.cand[i].flames = xu8(e + 0x10u); s_lo.cand[i].cyl = (int8_t)xu8(e + 0x11u);
        for (k = 0; k < 10; k++) s_lo.flame_candle[i][k] = xs16(XL_FLAMES + (uint32_t)i * 0x50u + (uint32_t)k * 8u);
        for (k = 0; k < 7; k++) s_lo.cand_coll[i][k] = xf(XL_CAND_COLL + (uint32_t)i * 0x1Cu + (uint32_t)k * 4u);
    }
    for (i = 0; i < 16; i++) {
        uint32_t e = XL_CAND_CANDLES + (uint32_t)i * 0x14u;
        for (k = 0; k < 3; k++) s_lo.cand_candle[i][k] = xf(e + (uint32_t)k * 4u);
        s_lo.cand_candle_ry[i] = xu32(e + 0x10u);
    }
    for (i = 0; i < 4; i++) {
        uint32_t e = XL_PEWS + (uint32_t)i * 0x18u;
        for (k = 0; k < 3; k++) s_lo.pew[i].pos[k] = xf(e + (uint32_t)k * 4u);
        s_lo.pew[i].ry = xu32(e + 0x10u); s_lo.pew[i].cyl = xs16(e + 0x14u); s_lo.pew[i].light = xu8(e + 0x16u);
    }
    for (i = 0; i < N_LROPES; i++) rope_load(&s_lo.rope[i], XL_ROPES + (uint32_t)i * 0x30u);
    for (k = 0; k < 5; k++) s_lo.rope_k[k] = xf(XL_ROPE_K + (uint32_t)k * 4u);
    s_lo.sconce[0] = xf(X_SCONCE_X); s_lo.sconce[1] = xf(X_SCONCE_Y);
    s_lo.sconce[2] = xf(X_SCONCE_Z0); s_lo.sconce[3] = xf(X_SCONCE_Z1);
    return 1;
}
static void lo_cyls_reset(void)   /* FUN_0014A9C0(0x781D50, 7): the cylinders from DOA2.xbe, alpha 1 */
{
    int i;
    const D2SFxCyl *c = (const D2SFxCyl *)xa(XL_CYLS, 7u * sizeof(D2SFxCyl));
    if (c) memcpy(s_lo.cyl, c, sizeof s_lo.cyl);
    for (i = 0; i < 7; i++) { s_lo.cyl[i].a = 1.0f; s_lo.cyl[i].hidden = 0; }
}
static void lo_pews_reset(void)
{
    int i, k;
    for (i = 0; i < 4; i++) {
        s_lo.pew[i].broken = 0;
        for (k = 0; k < 7; k++) s_lo.pew_coll[i][k] = xf(XL_PEW_COLL + (uint32_t)i * 0x1Cu + (uint32_t)k * 4u);
    }
}
static void lo_cands_reset(void)   /* DemonsChurchLower_InitCandelabras 0x22CFB0 */
{
    int i, k;
    for (i = 0; i < 3; i++) {
        s_lo.cand[i].down = 0;
        for (k = 0; k < 10; k++) s_lo.flame_flick[i][k] = frnd() * 0.2f;
    }
    d2s_fx_render_flags(d2s_obj_at(0xB3), 1, 0);
    d2s_fx_render_flags(d2s_obj_at(0xE2), 1, 0);
}

/* ── the lights (DemonsChurch_ApplyLightSet 0x22CCC0 / _RestoreLights 0x22CC60) */
static void lo_light_set(int k)
{
    if (k == 0) lights_set(XL_LIGHTS0);
    else if (k == 1) lights_set(XL_LIGHTS1);
    else if (k == 2) lights_set(XL_LIGHTS2);
    else lights_base(S_LO);
}
static void lo_fog(int on)
{
    const uint32_t *f = on ? (const uint32_t *)xa(XL_FOG, 32) : NULL;
    const D2SStageTables *t = d2s_tables(S_LO);
    if (f) d2s_apply_fog(f);
    else if (t) d2s_apply_fog(t->fog);
}

/* ── the fades: 19 wall fades (0x2317F0, as the upper's) and 7 cylinders
 * (0x22CDF0: ProcessCylinderOccluderFades(0x781D50, 7, 1)). DOA2U also
 * fades the first 4 cylinders back in while a fighter plays its anims
 * 0x22D5-0x22D8 (DOA2U's own ids; DOA3 has no such anims). */
static void lo_fades(int live)
{
    uint32_t sec = d2s_fx_dat_section(1), n;
    int cut = d2s_camera_cut();
    float rate = cut ? 1.0f : 0.1f, fp[2][3];
    int use[2], p, i;
    if (reel(live)) { for (i = 0; i < N_LFADES; i++) s_lo.fade[i].a = 1.0f; return; }
    if (!live) return;
    d2s_fx_cyl_fades(s_lo.cyl, 7, 1, cut);
    if (!sec) return;
    n = MEM32(sec + 0x10u);
    for (p = 0; p < 2; p++) {
        d2s_bone_pos(p, 0, fp[p]);   /* the hips (DOA2U's bone 0) */
        use[p] = d2s_fighter_shown(p) && doa2u_stage_floor_type(S_LO, 0, fp[p][0], fp[p][2]) <= 14;
    }
    for (i = 0; i < N_LFADES; i++) {
        Fade *f = &s_lo.fade[i];
        float a;
        if (f->occ < 0 || (uint32_t)f->occ >= n) { f->a = 1.0f; continue; }
        f->clear = (uint8_t)d2s_occluder_clear(sec + MEM32(sec + 0x14u + (uint32_t)f->occ * 4u), &s_stage, fp, use);
        a = f->a + (f->clear ? rate : -rate);
        if (a > 1.0f) a = 1.0f;
        if (a < f->min) a = f->min;
        f->a = a;
    }
}

/* ── the scenery ───────────────────────────────────────────────────────── */
static void lo_list(uint32_t va, int n)
{
    int i;
    for (i = 0; i < n; i++) put(xu16(va + (uint32_t)i * 4u), lo_fade(xs16(va + (uint32_t)i * 4u + 2u)));
}
static void lo_inst(uint32_t va, int n, uint32_t obj, int rot)   /* {pos, -, y angle, s16 fade at +0x18}, 0x1C */
{
    int i;
    for (i = 0; i < n; i++) {
        uint32_t e = va + (uint32_t)i * 0x1Cu;
        at_stage();
        d2s_w_translate(xf(e), xf(e + 4u), xf(e + 8u));
        if (rot) d2s_w_rot_y(xu32(e + 0x10u) & 0xFFFFu);
        put(obj, lo_fade(xs16(e + 0x18u)));
    }
}
/* DemonsChurchLower_DrawFadedStructure 0x22D690 */
static void lo_structure(void)
{
    at_stage();
    lo_list(XL_STRUCT8, 8);
    put(0x1A0, min2(lo_fade(10), lo_fade(12)));
    put(0x145, 1.0f);
    put(0x146, min2(lo_fade(10), lo_fade(12)));
    put(0x147, min2(lo_fade(11), lo_fade(12)));
    lo_inst(XL_INST9, 4, 9, 1);
    lo_inst(XL_INST28, 3, 0x28, 0);
    lo_inst(XL_INST2B, 3, 0x2B, 0);
    lo_inst(XL_INSTC, 2, 0xC, 1);
    at_stage();
    put(0x6C, min2(lo_fade(1), lo_fade(17)));
    put(0x6D, min2(lo_fade(1), lo_fade(16)));
}
/* _DrawColumns 0x22DFB0: pass 1 the reflected one (object 0x30) */
static void lo_columns(int refl)
{
    int i;
    for (i = 0; i < 13; i++) {
        uint32_t e = XL_COLUMNS + (uint32_t)i * 0x14u;
        at_stage();
        d2s_w_translate(xf(e), xf(e + 4u), xf(e + 8u));
        if (refl) { ex700(0x30, 1.0f); continue; }
        put(0x2E, 1.0f);
        put(0x2F, lo_fade(xs16(e + 0x10u)));
    }
    at_stage();
}
/* _DrawPews 0x22E370: whole 2 / broken 4 (reflected: 3 / 1) over object 0,
 * each under its light set, faded by its cylinder */
static void lo_pews_draw(int refl)
{
    int i, set = -1;
    for (i = 0; i < 4; i++) {
        Pew *p = &s_lo.pew[i];
        at_stage();
        if (set != p->light) { set = p->light; lo_light_set(set); }
        at_stage();
        d2s_w_translate(p->pos[0], p->pos[1], p->pos[2]);
        d2s_w_rot_y(p->ry & 0xFFFFu);
        if (refl) { ex700(p->broken ? 1u : 3u, 1.0f); continue; }
        put(0, 1.0f);
        put(p->broken ? 4u : 2u, cyl_a(p->cyl));
    }
    at_stage();
    lights_base(S_LO);
}
/* _DrawAltar 0x230AE0 */
static void lo_altar(void)
{
    at_stage();
    put(0xDD, 1.0f); put(0xDF, 1.0f);
    lo_list(XL_ALTAR6, 6);
    put(xu16(XL_ALTAR6 + 0x18u), lo_fade(xs16(XL_ALTAR6 + 0x1Au)));
    put(0xEC, 1.0f);
}
/* _DrawFadedObjects 0x22DEE0 */
static void lo_faded(void)
{
    at_stage();
    put(0x136, lo_fade(6)); put(0x137, lo_fade(6));
    lo_list(XL_FADED3, 3);
}
/* _DrawWallCandles 0x231B70: the sconces, 12 flames (flicker) and their
 * halos, half a metre toward the eye, additive */
static void lo_candles(int live)
{
    float a = lo_fade(11);
    int i, z;
    if (!frozen(live)) for (i = 0; i < 12; i++) s_lo.candle[i].flick = frnd() * 0.2f;
    for (z = 0; z < 2; z++) {
        at_stage();
        d2s_w_translate(s_lo.sconce[0], s_lo.sconce[1], s_lo.sconce[2 + z]);
        put(0x34, a);
    }
    for (i = 0; i < 12; i++) {
        Candle *c = &s_lo.candle[i];
        at_stage();
        d2s_w_translate(c->pos[0], c->pos[1], c->pos[2]);
        d2s_w_rot_y(d2s_yaw & 0xFFFFu);
        d2s_w_scale3(1.0f, c->flick + 1.0f, 1.0f);
        put(0xB2, lo_fade(c->fade));
    }
    additive_on();
    for (i = 0; i < 12; i++) {
        Candle *c = &s_lo.candle[i];
        float v[3];
        at_stage();
        d2s_w_translate(c->pos[0], c->pos[1] + 0.1f, c->pos[2]);
        v[0] = d2s_eye[0] - d2s_w.m[12]; v[1] = d2s_eye[1] - d2s_w.m[13]; v[2] = d2s_eye[2] - d2s_w.m[14];
        norm3(v);
        d2s_w_translate(v[0] * 0.5f, v[1] * 0.5f, v[2] * 0.5f);
        d2s_w_rot_y(d2s_yaw & 0xFFFFu);
        d2s_w_scale3(c->flick + 1.0f, c->flick + 1.0f, 1.0f);
        d2s_draw_alpha(0xE3, lo_fade(c->fade));   /* DrawObjectIfVisible / DrawObjectEx(0x400) */
    }
    additive_off();
    at_stage();
}
/* _DrawCandelabras 0x22D040: standing (0xE, its cylinder's fade) or
 * knocked over (0xF); a standing one's 16 candles and their flames */
static void lo_candelabras(int live)
{
    int i, c, k;
    if (!frozen(live)) for (i = 0; i < 3; i++) for (k = 0; k < 10; k++) s_lo.flame_flick[i][k] = frnd() * 0.2f;
    for (i = 0; i < 3; i++) {
        Candelabra *b = &s_lo.cand[i];
        float sp[3] = { b->pos[0], b->pos[1] + 0.5f, b->pos[2] };
        at_stage();
        xform(&s_stage, sp, sp);   /* TestSphereVisibility in the stage's space, radius 1 (its w) */
        b->hidden = (uint8_t)!d2s_sphere_visible(sp, 1.0f);
        if (b->hidden) continue;
        d2s_w_translate(b->pos[0], b->pos[1], b->pos[2]);
        if (!b->down) { s_lo.cand_m[i] = d2s_w; put(0xE, cyl_a(b->cyl)); }
        else put(0xF, 1.0f);
    }
    for (i = 0; i < 3; i++) {
        Candelabra *b = &s_lo.cand[i];
        float a = cyl_a(b->cyl);
        int fl = 0;
        if (b->hidden || b->down) continue;
        for (c = 0; c < 16; c++) {
            d2s_w = s_lo.cand_m[i];
            d2s_w_translate(s_lo.cand_candle[c][0], s_lo.cand_candle[c][1] - 0.25f, s_lo.cand_candle[c][2]);
            d2s_w_rot_y(s_lo.cand_candle_ry[c] & 0xFFFFu);
            put(0x34, a);
            if (fl < 10 && s_lo.flame_candle[b->flames % 3][fl] == c) {
                D2SMat m;
                float k2 = s_lo.flame_flick[b->flames % 3][fl] + 1.0f;
                additive_on();
                d2s_w_rot_y((d2s_yaw - s_lo.cand_candle_ry[c]) & 0xFFFFu);
                m = d2s_w;
                d2s_w_translate(0.0f, 0.2967f, 0.0f);
                d2s_w_scale3(1.0f, k2, 1.0f);
                put(0xB3, a);
                d2s_w = m;
                d2s_w_translate(0.0f, 0.3384f, 0.0f);
                d2s_w_scale3(k2, k2, 1.0f);
                put(0xE2, a);
                additive_off();
                fl++;
            }
        }
    }
    at_stage();
}

/* ── the ropes (0x234770, 0x234A10, 0x230E30, 0x230BE0) ───────────────── */
static void lo_ropes_reset(void)
{
    int i;
    for (i = 0; i < N_LROPES; i++) { Rope *r = &s_lo.rope[i]; r->a = r->b = r->va = r->vb = 0.0f; r->hidden = 0; }
}
/* a fighter in splat state 1 pushes the ropes near its bone 0; the
 * nearest within 4 plays record 0x65 at its middle. Not in replays. */
static void lo_ropes_jostle(int live)
{
    int f, i;
    if (!live || d2s_replay() || MEM8(A_PAUSED) == 1) return;
    for (f = 0; f < 2; f++) {
        float bp[3], best = 10000.0f;
        int near = -1;
        if (!d2s_fighter_shown(f) || MEM8(P_REC(f) + 0x40u) != 1) continue;
        d2s_bone_pos(f, 0, bp);
        for (i = 0; i < N_LROPES; i++) {
            Rope *r = &s_lo.rope[i];
            float a[3] = { r->p0[0], r->p0[1] + 1.0f, r->p0[2] }, b[3] = { r->p3[0], r->p3[1] + 1.0f, r->p3[2] };
            float len = dist3(a, b), d = dist3(a, bp) + dist3(b, bp);
            if (r->hidden) continue;
            if (d < best) { best = d; near = i; }
            if (d < len * 4.0f) {
                float k = 1.0f - d / (len * 4.0f);
                r->a += (frnd() + 0.5f) * k;
                r->b += (frnd() + 0.5f) * k;
            }
        }
        if (near >= 0 && best < 4.0f) {
            Rope *r = &s_lo.rope[near];
            float p[4] = { (r->p3[0] + r->p0[0]) * 0.5f, (r->p3[1] + r->p0[1]) * 0.5f + 1.0f, (r->p3[2] + r->p0[2]) * 0.5f, 0.0f };
            d2s_se_trigger(0x65, p);
        }
    }
}
static void lo_ropes_sway(int live)
{
    const float *k = s_lo.rope_k;
    int i;
    if (frozen(live)) return;
    for (i = 0; i < N_LROPES; i++) {
        Rope *r = &s_lo.rope[i];
        float ts = d2s_time_step();
        if (r->hidden) continue;
        r->va = (r->b - r->a) * k[3] + r->a * k[2] + r->va * k[1];
        r->vb = (r->a - r->b) * k[3] + r->b * k[2] + r->vb * k[1];
        r->a += r->va * ts;
        r->b += r->vb * ts;
    }
}
/* StageFx_DrawStretchedBetweenPoints 0x230BE0: as the upper's piece, no
 * quarter turn */
static void lo_rope_seg(const float *a, const float *b, void *user)
{
    RopeDraw *rd = (RopeDraw *)user;
    float d[3], up[3] = { 0.0f, 1.0f, 0.0f }, s[3], u[3], nu[3];
    const float *r1, *r2;
    D2SMat m;
    int k;
    for (k = 0; k < 3; k++) d[k] = (b[k] - a[k]) * rd->k;
    cross3(d, up, s);
    cross3(d, s, u);
    norm3(u); norm3(s);
    if ((rd->n & 1) == 0) { nu[0] = -u[0]; nu[1] = -u[1]; nu[2] = -u[2]; r1 = s; r2 = nu; }
    else { r1 = u; r2 = s; }
    m_ident(&m);
    for (k = 0; k < 3; k++) { m.m[k] = d[k] * 0.5f; m.m[4 + k] = r1[k]; m.m[8 + k] = r2[k]; }
    d2s_w = *rd->m;
    d2s_w_translate((a[0] + b[0]) * 0.5f, (a[1] + b[1]) * 0.5f, (a[2] + b[2]) * 0.5f);
    w_rh(&m);
    if (rd->alpha == 1.0f) d2s_draw_opaque(rd->obj);
    else d2s_draw_alpha(rd->obj, rd->alpha);
    rd->n++;
}
static void lo_ropes_draw(void)
{
    RopeDraw rd;
    int i, k;
    rd.m = &s_stage; rd.obj = 0xD; rd.k = 10.683761f;
    for (i = 0; i < N_LROPES; i++) {
        Rope *r = &s_lo.rope[i];
        float P[4][3], d[3], s0, s1, sc = s_lo.rope_k[0] * 182.04445f;
        if (r->hidden) continue;
        rd.alpha = r->fa < 0 ? 1.0f : lo_fade(r->fa);
        for (k = 0; k < 3; k++) {
            d[k] = (r->p3[k] - r->p0[k]) * 0.33f;
            P[0][k] = r->p0[k]; P[3][k] = r->p3[k];
            P[1][k] = r->p0[k] + d[k]; P[2][k] = r->p3[k] - d[k];
        }
        norm3(d);
        s0 = sin16((int32_t)(r->a * sc)); s1 = sin16((int32_t)(r->b * sc));
        P[1][0] -= s0 * 0.2f * d[2]; P[1][2] += s0 * 0.2f * d[0]; P[1][1] -= cos16((int32_t)(r->a * sc)) * 0.2f;
        P[2][0] -= s1 * 0.2f * d[2]; P[2][2] += s1 * 0.2f * d[0]; P[2][1] -= cos16((int32_t)(r->b * sc)) * 0.2f;
        rd.n = 0;
        curve((const float (*)[3])P, (int)(int8_t)r->segs, lo_rope_seg, &rd);
    }
}

/* ── the pews (system A: DOA3's 0xE8DC0 family through D2SProps) ──────── */
static int pew_count(void) { return d2s_current() == S_LO ? 4 : -1; }
/* DemonsChurchLower_GetPewCollider 0x231AB0 */
static int pew_collider(unsigned i, uint32_t out)
{
    const float *c;
    if (i >= 4) return 0;
    c = s_lo.pew_coll[i];
    MEMF(out + 0x00) = c[0];
    MEMF(out + 0x08) = c[2];
    MEMF(out + 0x04) = d2s_ground_height(c[0], c[2]);
    MEMF(out + 0x10) = c[4];
    MEMF(out + 0x14) = c[5];
    MEMF(out + 0x18) = c[6];
    MEMF(out + 0x30) = 0.0f;
    return 1;
}
/* _OnPewImpact 0x22CD40 */
static void pew_impact(unsigned i, unsigned f)
{
    if (i >= 4 || f > 1) return;
    s_lo.pew_f = (uint8_t)f; s_lo.pew_i = (uint8_t)i;
}
const D2SProps dc2_props = { pew_count, pew_collider, NULL, pew_impact, 0u };
/* _UpdatePews 0x2369E0 -> _BreakPew 0x2364A0: a pending impact breaks the
 * pew once (its collider's +0x14 to 1.25), record 0x67 at the pew. The
 * pieces (_ShatterPewPieces, the movers) are not ported (see the doc). */
static void lo_pews_update(int live)
{
    if (!live || MEM8(A_PAUSED) == 1) return;
    if (s_lo.pew_f < 2 && s_lo.pew_i < 4 && !s_lo.pew[s_lo.pew_i].broken) {
        Pew *p = &s_lo.pew[s_lo.pew_i];
        float pos[4] = { p->pos[0], p->pos[1], p->pos[2], 0.0f };
        p->broken = 1;
        s_lo.pew_coll[s_lo.pew_i][5] = 1.25f;
        d2s_se_trigger(0x67, pos);
        if (d2s_test()) { fprintf(stderr, TAG " pew %u broken by fighter %u\n", s_lo.pew_i, s_lo.pew_f); fflush(stderr); }
    }
    s_lo.pew_f = 2;
}

/* ── the candelabras (system B: the host pick, as the upper's bell) ────── */
/* _OnCandelabraImpact 0x22CDD0 */
static void cand_impact(int i, int f) { s_lo.cand_f = (uint8_t)f; s_lo.cand_i = (uint8_t)i; }
/* _KnockCandelabra 0x231E50: down (it stops being a prop), record 0x6B.
 * Its falling body and candles (the movers 0x7821C0) are not ported. */
static void lo_cand_knock(void)
{
    Candelabra *b;
    float pos[4];
    if (s_lo.cand_f >= 2 || s_lo.cand_i >= 3 || s_lo.cand[s_lo.cand_i].down) return;
    b = &s_lo.cand[s_lo.cand_i];
    b->down = 1;
    pos[0] = b->pos[0]; pos[1] = b->pos[1]; pos[2] = b->pos[2]; pos[3] = 0.0f;
    d2s_se_trigger(0x6B, pos);
    if (d2s_test()) { fprintf(stderr, TAG " candelabra %u knocked over by fighter %u\n", s_lo.cand_i, s_lo.cand_f); fflush(stderr); }
    s_lo.cand_f = 2;
}

/* ── the reflected scene (0x233670): DOA2U's pre-mirrored meshes ────────
 * (the polished floor is drawn from mirrored copies, no render target) */
static void lo_reflected(void)
{
    static const uint16_t k_a[] = { 0xE5, 0xE6, 0xE7, 0xE8 };
    static const uint16_t k_b[] = { 0xE4, 0xE9, 0xEA, 0xEB, 0xED };
    unsigned i;
    at_stage();
    for (i = 0; i < 4; i++) ex700(k_a[i], 1.0f);
    lo_light_set(2);
    lo_pews_draw(1);   /* its lights, then the saved ones back (_RestoreLights) */
    lo_columns(1);
    ex700(0xF1, 1.0f);
    lo_fog(1);
    at_stage();
    ex700(0xDC, 1.0f); ex700(0xDB, 1.0f);
    lo_fog(0);
    at_stage();
    ex700(0xF0, 1.0f); ex700(0xEF, 1.0f); ex700(0xEE, 1.0f);
    lights_base(S_LO);
    for (i = 0; i < 5; i++) ex700(k_b[i], 1.0f);
    additive_on(); ex700(0xF2, 1.0f); additive_off();
    at_stage();
}

/* ── the fall: arrival, landing ───────────────────────────────────────── */
/* the faller's arrival (DemonsChurchLower_Init with StageTransitionPhase
 * != 0): the upper's ambience stops; _RunArrivalDebrisTimeline 0x233B60
 * plays record 0x68 on frame 1 and the rumble 0x2B6 on both pads. The 38
 * debris groups (the clock's pieces) are not ported (see the doc). */
static void lo_arrival(void)
{
    d2s_se_stop_all();   /* the upper's (the previous frame's stage): StopSoundEffectById 0x4000 / 0x4001 */
    s_lo.arriving = 1;
    s_lo.arrive_t = 0;
    rumble_start(0, 0x2B6u);
    rumble_start(1, 0x2B6u);
}
static void lo_arrival_frame(int live)
{
    int f;
    if (frozen(live) || !s_lo.arriving) return;
    if (++s_lo.arrive_t == 1) d2s_se_trigger(0x68, NULL);
    f = (int)(MEM8(A_FALLER) & 1u);
    if (MEMF(P_REC(f) + 8u) < 10.0f) { s_lo.arriving = 0; s_lo.arrive_t = -1; }   /* _UpdateArrivalDebris: ends below 10 */
}
/* _UpdateLanding 0x233DE0: the lower fighter passing y 17 lands (rubble,
 * dust, rumble 0x889 on it; the broken floor), record 0x66 a frame later;
 * a replay rewound above 17 puts it back */
static void lo_landing(int live)
{
    if (frozen(live)) return;
    if (s_lo.trans) {
        float y0 = MEMF(P_REC(0) + 8u), y1 = MEMF(P_REC(1) + 8u);
        int f = y1 <= y0;
        float y = f ? y1 : y0;
        if (!s_lo.landed) {
            if (y > 17.0f) return;
            s_lo.landed = 1;
            s_lo.land_t = -1;
            rumble_start(f, 0x889u);
            if (d2s_test()) { fprintf(stderr, TAG " landing: fighter %d at y %.2f\n", f, y); fflush(stderr); }
        } else if (d2s_replay() && y > 17.0f) s_lo.landed = 0;
    }
    if (s_lo.landed && s_lo.land_t < 60 * 60) {
        if (++s_lo.land_t == 0) d2s_se_trigger(0x66, NULL);
    }
}
/* _DrawLandingRubble 0x22FEB0: the nave's floor, whole (0x19D) or broken
 * (0x19E), under light set 0 and the floor fog. The 8 rubble groups are
 * not ported (see the doc). */
static void lo_floor(void)
{
    lo_light_set(0);
    lo_fog(1);
    at_stage();
    ex700(s_lo.landed ? 0x19Eu : 0x19Du, 1.0f);
    lights_base(S_LO);
    lo_fog(0);
    at_stage();
}

/* ── the late objects and windows ─────────────────────────────────────── */
static void lo_occluders(void)   /* _DrawFadeOccluders 0x22E190 */
{
    int i, any = 0;
    for (i = 0; i < N_LFADES; i++) if (s_lo.fade[i].a != 1.0f) any = 1;
    if (!any) return;
    at_stage();
    lo_list(XL_OCC14, 14);
    put(0x118, min2(lo_fade(10), lo_fade(12)));
    for (i = 0; i < 11; i++) {
        int16_t fi = xs16(XL_OCC11 + (uint32_t)i * 4u + 2u);
        if (0.0f < 1.0f - (fi < 0 ? 1.0f : lo_fade(fi))) put(xu16(XL_OCC11 + (uint32_t)i * 4u), 1.0f);
    }
    at_stage();
}
static void lo_late_objects(void)   /* _DrawLateObjects 0x2335D0 */
{
    int i;
    at_stage();
    if (s_lo.lookup) {
        put(0x89, 1.0f); put(0xC2, 1.0f); put(0xD3, 1.0f); put(0xD6, 1.0f);
        for (i = 0; i < 9; i++) put(xu16(XL_LATE9 + (uint32_t)i * 2u), 1.0f);
    }
    if (d2s_eye[2] < 17.5f) for (i = 0; i < 2; i++) put(xu16(XL_LATE2 + (uint32_t)i * 2u), 1.0f);
}
static void lo_windows(void)   /* _DrawWindows 0x22E2C0 */
{
    at_stage();
    put(0x131, 1.0f); put(0x133, 1.0f);
    additive_on(); put(0x135, 1.0f); additive_off();
    if (s_lo.lookup) {
        put(0x130, 1.0f); put(0x132, 1.0f);
        additive_on(); put(0x134, 1.0f); additive_off();
    }
}
/* _DrawWindowGlows 0x2316E0 (extra effect 1) */
static void lo_window_glows(void)
{
    float z = d2s_eye[2], a;
    at_stage();
    additive_on();
    a = z <= 10.0f ? 1.0f : z <= 12.5f ? (12.5f - z) * 0.4f : 0.0f;
    ex700(0x13D, min2(a, lo_fade(5)));
    a = z <= 8.0f ? 1.0f : z <= 9.0f ? 9.0f - z : 0.0f;
    ex700(0x13E, min2(a, lo_fade(1)));
    additive_off();
}
/* FUN_0002E640: the distance from p to the triangle abc (its plane inside,
 * else the nearest edge) */
static float tri_dist(const float *p, const float *a, const float *b, const float *c)
{
    const float *v[3] = { a, b, c };
    float e0[3], e1[3], n[3], best = 1e6f;
    int i, k, inside = 1;
    for (k = 0; k < 3; k++) { e0[k] = b[k] - a[k]; e1[k] = c[k] - a[k]; }
    cross3(e0, e1, n);
    for (i = 0; i < 3; i++) {
        const float *s = v[i], *t = v[(i + 1) % 3], *o = v[(i + 2) % 3];
        float d[3], q[3], w[3], l2, u, dd;
        for (k = 0; k < 3; k++) d[k] = t[k] - s[k];
        l2 = dot3(d, d);
        if (l2 == 0.0f) return 1e6f;
        for (k = 0; k < 3; k++) w[k] = p[k] - s[k];
        u = dot3(w, d) / l2;
        for (k = 0; k < 3; k++) q[k] = s[k] + d[k] * u;
        {   /* the side of the edge p is on, against the third vertex */
            float to[3], tp[3];
            for (k = 0; k < 3; k++) { to[k] = o[k] - q[k]; tp[k] = p[k] - q[k]; }
            if (dot3(to, tp) < 0.0f) inside = 0;
        }
        if (u < 0.0f) u = 0.0f;
        if (u > 1.0f) u = 1.0f;
        for (k = 0; k < 3; k++) q[k] = s[k] + d[k] * u;
        dd = dist3(p, q);
        if (dd < best) best = dd;
    }
    if (inside) {
        float l = sqrtf(dot3(n, n)), w[3];
        if (l > 0.0f) {
            for (k = 0; k < 3; k++) w[k] = p[k] - a[k];
            best = fabsf(dot3(w, n)) / l;
        }
    }
    return best;
}
/* _DrawLightShafts 0x235EA0 (extra effect 1): 4 additive shafts (object
 * 0x12E) faded by the eye's distance to their triangles, its distance on
 * the ground and the angle to them; object 0x12F's UV scroll */
static void lo_shafts(int live)
{
    int i, k;
    additive_on();
    for (i = 0; i < 4; i++) {
        uint32_t e = XL_SHAFTS + (uint32_t)i * 0x18u, t = XL_SHAFT_TRIS + (uint32_t)i * 0x30u;
        float v[3][3], d, fd, fe, fa, dir[3], ex[3], l;
        int16_t fi;
        for (k = 0; k < 3; k++) xform(&s_stage, (const float *)xa(t + (uint32_t)k * 16u, 12), v[k]);
        d = tri_dist(d2s_eye, v[0], v[1], v[2]);
        if (d < 3.5f) continue;
        fd = d >= 5.0f ? 1.0f : 1.0f - (5.0f - d) * 0.6666667f;
        at_stage();
        d2s_w_translate(xf(e), xf(e + 4u), xf(e + 8u));
        d2s_w_rot_y(xu32(e + 0x10u) & 0xFFFFu);
        for (k = 0; k < 3; k++) dir[k] = -d2s_w.m[k];   /* ScaleMatrix((-1, 0, 0)) */
        ex[0] = d2s_eye[0] - xf(e); ex[1] = 0.0f; ex[2] = d2s_eye[2] - xf(e + 8u);
        l = sqrtf(ex[0] * ex[0] + ex[2] * ex[2]);
        if (l < 1.5f) fe = 0.25f;
        else fe = l >= 3.0f ? 1.0f : 1.0f - (3.0f - l) * 0.5f;
        if (l > 0.0f) { ex[0] /= l; ex[2] /= l; }
        l = dot3(dir, ex);
        fa = l > 0.975f ? 0.25f : l > 0.95f ? 1.0f - (l - 0.95f) * 30.0f : 1.0f;
        fi = xs16(e + 0x14u);
        ex700(0x12E, fa * fe * fd * (fi < 0 ? 1.0f : lo_fade(fi)));
    }
    if (!frozen(live)) d2s_fx_uv_scroll(d2s_obj_at(0x12F), 0.0f, 0.0035f);
    additive_off();
    at_stage();
}

/* the stage's event: DOA2U's 0x14A380 -> _OnRailHit 0x2317E0 (a splat into
 * a 0x1F / 0x20 wall); a throw's slam / splat into a candelabra */
void dc2_event(int f, int kind, int wall2u)
{
    if (f < 0 || f > 1) return;
    if (kind == D2S_EV_SPLAT && (wall2u == 0x1F || wall2u == 0x20)) { s_lo.rail = (uint8_t)f; s_lo.rail2 = (uint8_t)f; }
    if ((kind & 0xFF) == D2S_EV_SLAM_GROUND || kind == D2S_EV_SLAM_WALL || kind == D2S_EV_SPLAT) {
        if (s_lo.thrown[f] >= 0 && s_lo.thrown[f] < 3 && !s_lo.cand[s_lo.thrown[f]].down) cand_impact(s_lo.thrown[f], f);
        s_lo.thrown[f] = -1;
    }
}
/* _UpdateSounds 0x235D00: the rail hit's record 0x6D at the bone */
static void lo_sounds(void)
{
    float bp[4] = { 0, 0, 0, 0 };
    if (s_lo.rail < 2) { d2s_bone_pos(s_lo.rail, 0, bp); d2s_se_trigger(0x6D, bp); }
    s_lo.rail = 2;
}
/* DOA2U's reverb on the lower during a transition: 41 falling, 40 landed
 * (ApplyStageReverbRoom from _UpdateSounds), 0 otherwise: for the core */
int dc_room(void)
{
    if (d2s_current() != S_LO || !s_lo.trans) return 0;
    return s_lo.landed ? 40 : 41;
}

/* ── load / round ──────────────────────────────────────────────────────── */
static void lo_load(void)
{
    static const uint32_t k_flags[] = { 0xF2, 0x12E, 0x12F, 0x13D, 0x13E, 0x19E, 0xB2 };
    unsigned i;
    for (i = 0; i < sizeof k_flags / sizeof k_flags[0]; i++) d2s_fx_render_flags(d2s_obj_at(k_flags[i]), 1, 0);
    d2s_fx_render_flags(d2s_obj_at(0xE3), 1, 1);   /* the halos: _InitWallCandles' (1, 1) */
}
/* DemonsChurchLower_Init 0x236190 */
static void lo_round(int arrival)
{
    int i;
    s_lo.pew_f = 2; s_lo.cand_f = 2; s_lo.rail = 2; s_lo.rail2 = 2;
    s_lo.pew_i = 0; s_lo.cand_i = 0;
    s_lo.thrown[0] = s_lo.thrown[1] = -1;
    s_lo.last33[0] = s_lo.last33[1] = 0;
    memset(s_rumble, 0, sizeof s_rumble);
    for (i = 0; i < N_LFADES; i++) s_lo.fade[i].a = 1.0f;
    s_lo.arriving = 0; s_lo.arrive_t = -1;
    s_lo.landed = 0; s_lo.land_t = -1;
    lo_cyls_reset();
    lo_cands_reset();
    for (i = 0; i < 12; i++) s_lo.candle[i].flick = frnd() * 0.2f;
    lo_ropes_reset();
    lo_pews_reset();
    if (arrival) lo_arrival();
}

/* the lower's D2STiers: tier byte 1, no transitions of its own, DOA2U's
 * fall damage 60 (FUN_00101EC0 on 0xD) for TID 0, the scripted fall shots
 * (0x64A560 rows 147 / 148: stage 0xD, TID 0) */
static const uint8_t k_lo_tier[D2S_AREAS] = { 1 };
static int lo_next_area(int f, float x, float z, int area, int *tid) { (void)f; (void)x; (void)z; (void)area; *tid = 0; return -1; }
static const D2STiers k_lo_tiers = {
    k_lo_tier, lo_next_area, { 60 }, 0, 0, NULL, 1, { { 0, 0 } }, { { 0, 0, 0 } }, { { 0, 0, 0, 0 } }, 0, NULL
};

int dc2_boot(void)
{
    float c[3][3];
    int i;
    if (!lo_tables()) return 0;
    d2s_tiers_set(S_LO, &k_lo_tiers);
    /* the candelabras as move-boundary circles (0x1016A0: rx + 0.5); the
     * polyline set 0x4409C8 comes from move_bounds_src (core) */
    for (i = 0; i < 3; i++) { c[i][0] = s_lo.cand_coll[i][0]; c[i][1] = s_lo.cand_coll[i][2]; c[i][2] = s_lo.cand_coll[i][4] + 0.5f; }
    d2s_move_bounds_circles(S_LO, 0, (const float (*)[3])c, 3);
    lo_pews_reset();
    s_lo.ready = 1;
    if (d2s_test()) {
        fprintf(stderr, TAG " lower boot: sconces (%.3f, %.3f, %.3f / %.3f), candelabra 0 (%.2f, %.2f)\n",
                s_lo.sconce[0], s_lo.sconce[1], s_lo.sconce[2], s_lo.sconce[3], c[0][0], c[0][1]);
        fflush(stderr);
    }
    return 1;
}

/* DemonsChurchLower_UpdateAndDraw 0x236BE0 */
void dc2_draw(int live)
{
    uint32_t slot = MEM8(A_STAGE_BANK_INDEX), xpr = MEM32(A_SLOT_FILES + slot * 12u);
    int f, fight = d2s_live_fight(), rs;
    if (!xpr || !s_lo.ready) return;
    if (d2s_take_load(S_LO)) s_lo.last_xpr = 0;   /* rollback.490: loaded again at the same address */
    rs = d2s_take_reset(S_LO);
    if (xpr != s_lo.last_xpr) {
        int arrival = s_tier.pending || MEM8(A_TIER_DONE) == 1;
        s_lo.last_xpr = xpr;
        lo_load();
        lo_round(arrival);
        s_tier.pending = 0;
        if (d2s_test()) { fprintf(stderr, TAG " lower load: %s\n", arrival ? "arrival from the belfry" : "round start"); fflush(stderr); }
    } else if (rs) {
        int arrival = s_tier.pending || MEM8(A_TIER_DONE) == 1;
        if (!d2s_replay() || arrival) {
            lo_round(arrival);
            s_tier.pending = 0;
            if (d2s_test()) { fprintf(stderr, TAG " lower: %s\n", arrival ? "arrival from the belfry" : "round start"); fflush(stderr); }
        } else {
            memset(s_rumble, 0, sizeof s_rumble);
        }
    }
    s_lo.live = live;
    s_lo.trans = MEM8(A_TIER_DONE) == 1;
    if (live && fight && !d2s_replay())
        for (f = 0; f < 2; f++) s_lo.thrown[f] = thrown_pick(f, (const float (*)[7])s_lo.cand_coll, NULL, 3, s_lo.last33, s_lo.thrown);
    for (f = 0; f < 2 && live; f++) if (s_lo.thrown[f] >= 0 && s_lo.cand[s_lo.thrown[f]].down) s_lo.thrown[f] = -1;
    d2s_camera_update();
    d2s_push_matrix();
    stage_matrix();
    lights_base(S_LO);
    s_lo.lookup = d2s_eye[1] > 10.0f || d2s_target[1] > 10.0f || s_lo.trans;
    lo_fades(live);
    lo_structure();
    lo_landing(live);
    lo_arrival_frame(live);
    if (live) rumble_frame();
    at_stage();
    put(xu16(XL_OBJ2), 1.0f); put(xu16(XL_OBJ2 + 2u), 1.0f);
    lo_altar();
    lo_candles(live);
    lo_faded();
    lo_columns(0);
    lo_pews_draw(0);
    lo_candelabras(live);
    if (live) lo_cand_knock();
    lo_ropes_jostle(live);
    lo_ropes_sway(live);
    lo_ropes_draw();
    lo_pews_update(live);
    lo_reflected();
    at_stage();
    ex700(0x1A8, 1.0f); ex700(0x1AA, 1.0f); ex700(0x1AB, 1.0f); ex700(0x1AC, 1.0f);
    lo_light_set(0);
    lo_fog(1);
    lo_occluders();
    lo_late_objects();
    if (!frozen(live) && s_lo.lookup) {
        d2s_fx_uv_scroll(d2s_obj_at(0x130), 0.0f, -0.0015f);
        d2s_fx_uv_scroll(d2s_obj_at(0x132), 0.0f, -0.001f);
        d2s_fx_uv_scroll(d2s_obj_at(0x131), 0.0f, -0.0015f);
        d2s_fx_uv_scroll(d2s_obj_at(0x133), 0.0f, -0.001f);
    }
    lo_windows();
    lights_base(S_LO);
    lo_fog(0);
    lo_floor();
    d2s_extra_effect(1, dc2_fx1);
    if (live) lo_sounds();
    d2s_pop_matrix();
    s_tier.last = 1;
}

/* extra effect 1 (window glows, light shafts), before the fighters' hair
 * (d2s_extra_effect; until 2026-12-23 queued after the last list had run:
 * never drawn); 3 (the dust) and 5 (the glow scene, 0x2768A0) wait on the
 * core (see the doc) */
static void dc2_fx1(void)
{
    d2s_push_matrix();
    stage_matrix();
    lo_window_glows();
    lo_shafts(s_lo.live);
    d2s_pop_matrix();
}

/* DOA2U's GetStageSurfaceType: 0 on the lower */
int dc2_surface(float x, float z) { (void)x; (void)z; return 0; }

/* the fighters' lights while the lower fighter is still above 17
 * (DemonsChurch_SetFallFighterLights 0x22CBF0); NULL: the stage's rows */
const uint32_t *dc2_fighter_lights(int win)
{
    float y0 = MEMF(P_REC(0) + 8u), y1 = MEMF(P_REC(1) + 8u);
    (void)win;
    if (d2s_current() != S_LO || min2(y0, y1) < 17.0f) return NULL;
    return (const uint32_t *)xa(XL_FALL_LIGHTS, 4u * 0x58u);
}

/* the replay (DOA2U's record +0x44..+0x48 on the lower: _SyncPews,
 * _SyncCandelabras, _UpdateSounds; _UpdateLanding's rewind): the hits, the
 * pews broken, the candelabras down, the landing */
void dc2_replay(uint8_t *bytes, int play)
{
    int i;
    if (!play) {
        bytes[0] = (uint8_t)(s_lo.pew_f | s_lo.pew_i << 4);
        bytes[1] = (uint8_t)(s_lo.pew[0].broken | s_lo.pew[1].broken << 1 | s_lo.pew[2].broken << 2 | s_lo.pew[3].broken << 3);
        bytes[2] = (uint8_t)(s_lo.cand_f | s_lo.cand_i << 4);
        bytes[3] = (uint8_t)(s_lo.cand[0].down | s_lo.cand[1].down << 1 | s_lo.cand[2].down << 2);
        bytes[4] = s_lo.rail2;
        bytes[5] = (uint8_t)s_lo.landed;
        s_lo.rail2 = 2;
        return;
    }
    for (i = 0; i < 4; i++) {
        int b = bytes[1] >> i & 1;
        if (!b && s_lo.pew[i].broken) { s_lo.pew[i].broken = 0; s_lo.pew_coll[i][5] = xf(XL_PEW_COLL + (uint32_t)i * 0x1Cu + 0x14u); }
        else if (b && !s_lo.pew[i].broken) { s_lo.pew[i].broken = 1; s_lo.pew_coll[i][5] = 1.25f; }
    }
    for (i = 0; i < 3; i++) s_lo.cand[i].down = (uint8_t)(bytes[3] >> i & 1);
    s_lo.pew_f = 2; s_lo.cand_f = 2;
    s_lo.rail = bytes[4] < 2 ? bytes[4] : 2;
    s_lo.landed = bytes[5] != 0;
}
