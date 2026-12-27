/* DOA2 Ultimate's Danger Zone (DOA2U stage 0x09) as DOA3 stage 0x52.
 *
 * DOA2.xbe's Danger Zone code (0x17CD00-0x18D9A0: Init 0x18D020,
 * UpdateAndDraw 0x18D310, Lifecycle 0x18A870) hand ported onto DOA3's
 * stage engine. What every imported stage shares (files, Stage Select, the
 * ground, lights, fog, sounds, footsteps, the draw hook) is d2s.c's; the
 * shared effect engines (curves, lens flare, cylinders, wind) d2s_fx's.
 * Research and status: docs/DANGERZONE_PORT.md; the method:
 * docs/STAGE_IMPORT_GUIDE.md. Offline only.
 *
 * The stage is a ring on a lift that descends through a shaft: a stage
 * clock (DOA2U 0xE223D0, frames) drives everything. 330 at a fight's start;
 * the ring falls (motion curves of dat section 1, the lift's 3 curves at
 * 0x6F8790) past floors of 4 kinds (sequence 0x6F6A10 {4, 5, 6, 7}); at 3754
 * it wraps to 2094 and the next floor comes. Parts A-D (dat sections 3-9:
 * 0xB4 / 0x270 / 0xBC / 0x1F0-byte records holding their own curves) move
 * the ring's machinery. The explosive walls (DOA3's danger walls, gameplay
 * DOA3's) light their panels and blow up with DOA2U's particles, darkening
 * the stage for 150 frames.
 *
 * Tables are read from the player's DOA2.xbe (doa2u_xbe_at); the mutable
 * ones are copied here at boot. The parts' records are DOA3's converted dat
 * in guest memory (its sections 3-9 are DOA2U's as they are) and are
 * written in place as DOA2U writes them. Matrices DOA2U keeps in its work
 * areas (0xE21710 ...) are host D2SMat here. */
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
#include "d2s_fx.h"
#include "dangerzone.h"

uint32_t xbox_HeapAllocHigh(uint32_t size, uint32_t alignment);

#define TAG "[dangerzone]"
#define A_STAGE_BANK_INDEX D2S_VA(0xC59865u)
#define A_SLOT_FILES       D2S_VA(0x5A0D70u)
#define A_WORLD_MATRIX     D2S_VA(0x5964B0u)
#define A_PAUSED           D2S_VA(0x5A27A0u)

/* ── DOA2.xbe ─────────────────────────────────────────────────────────── */
#define X_FADES      0x6F2EE8u   /* 24 occluder fades {u16 occ, -, alpha, min, u8 group, u8 clear} (16 bytes) */
#define X_LIGHTSETS  0x6F3068u   /* 0x3C8 dwords: the light sets ProcessFighterLights blends */
#define X_FLSRC      0x6F3F88u   /* 12 fighter light sources */
#define X_BOXES      0x6F4158u   /* 16 fade boxes (0x54 bytes) */
#define X_SUNS       0x6F46F0u   /* lens flare suns */
#define X_FLARE_EL   0x6F47B8u   /* lens flare elements */
#define X_FLOORSEQ   0x6F6A10u   /* u8 floor kinds, count at 0x6F6A14 */
#define X_PANELS     0x6F7954u   /* 20 panel templates (0x20 bytes, pos at -0x14) */
#define X_CYLS       0x6F7E00u   /* 4 cylinder occluders (0x20 bytes) */
#define X_FLARE_TAB  0x6F8524u   /* 4 {flare entries, u16 count, u16 visibility flag} */
#define X_CURVEOBJ   0x6F8790u   /* 2 lift curve objects (0x6C bytes) */
#define X_SHAKE      0x6F88A8u   /* the wobble's camera shake */

#define N_SRC 0x5B
#define N_FADES 24
#define N_BOXES 16
#define N_PANELS 20

static const void *xa(uint32_t va, uint32_t n) { return doa2u_xbe_at(va, n); }
static float xf(uint32_t va) { const float *p = (const float *)xa(va, 4); return p ? *p : 0.0f; }
static uint32_t xu(uint32_t va) { const uint32_t *p = (const uint32_t *)xa(va, 4); return p ? *p : 0u; }
static uint16_t xh(uint32_t va) { const uint16_t *p = (const uint16_t *)xa(va, 2); return p ? *p : 0u; }
static uint8_t xc(uint32_t va) { const uint8_t *p = (const uint8_t *)xa(va, 1); return p ? *p : 0u; }

/* ── state ────────────────────────────────────────────────────────────── */
static int s_ready;              /* boot read the tables */
static int s_inited;             /* Init ran for the loaded stage */
static int s_live;               /* this frame moves the stage on (not StageAnimFrozen) */
static int s_resync;             /* DOA2U stage work +0x87: re-sync to the clock this frame */
static int s_round;              /* stage work +0x75: not the load's first round */
static D2SFxCurveSrc s_src[N_SRC];   /* 0xE21DF8: dat section 1's curves */

static float s_clock;            /* 0xE223D0 */
static int s_frame;              /* 0xE22688: floor(clock) */
static float s_frac;             /* 0xE220A8 */
static int s_cycle;              /* 0xE22600: rounds of the floor sequence */
static int s_floor;              /* 0xE22604 */
static int s_phase = -1, s_phase_prev = -1;   /* 0xE22608 / 0xE2260C */
static float s_t2;               /* 0xE22610: the lift's time left */
static float s_replay_clock;     /* 0xE22614 */
static float s_left[2];          /* 0xE21E00 */
static int s_vis[16];            /* 0xE22460 + 4 i: visibility flags (pairs) */
static uint8_t s_seq[16];        /* 0x6F6A10 */
static int s_nseq;

static D2SMat s_ring;            /* 0xE22740: World * T(0, 1, 0) */
static D2SMat s_m[10];           /* 0xE21E10 + 0x40 k: ring, wobbled, lift 1, prev / cur / next floor, floor kinds 4-7 */
static D2SMat s_cm[2];           /* 0xE2271C: the lift curves' matrices */
static int s_mgroup[8] = { 0, 1, 1, 1, 6, 7, 8, 9 };   /* 0xE226DC: a visibility group's matrix */

/* the ring's wobble */
static uint32_t s_wob_a;         /* 0xE22920 */
static uint32_t s_wob_d = 0x8000;/* 0xE22664 */
static float s_wob_e;            /* 0xE2265C */
static int s_wob_axis;           /* 0xE22660 */

/* lift curve objects 0x6F8790 */
typedef struct { int16_t idx[3]; uint8_t active; float time; D2SFxCurve c[3]; } CurveObj;
static CurveObj s_co[2];

/* fades and lighting levels */
static float s_side_dim[4] = { 1, 1, 1, 1 };   /* 0xE22694 */
static float s_scen_a = 1.0f;    /* 0xE22804 */
static float s_glow_a = 1.0f;    /* 0xE22430 */
static int s_boom_t;             /* 0xE22730: the explosion's darkening timer */
static int s_boom_side = -1;     /* 0xE223D4 */
static int s_boom_side2 = -1;    /* 0xE220D4 */
static int s_explo_t = -1;       /* stage block +0x4AB8: the explosion's frame, -1 none */

static float clampf(float v, float lo, float hi) { return v < lo ? lo : v > hi ? hi : v; }

/* ── matrices ─────────────────────────────────────────────────────────── */
static void m_ident(D2SMat *m) { memset(m, 0, sizeof *m); m->m[0] = m->m[5] = m->m[10] = m->m[15] = 1.0f; }
/* r = a * b (row vectors: a applied first) */
static void m_mul(D2SMat *r, const D2SMat *a, const D2SMat *b)
{
    D2SMat t; int i, j;
    for (i = 0; i < 4; i++)
        for (j = 0; j < 4; j++)
            t.m[i * 4 + j] = a->m[i * 4] * b->m[j] + a->m[i * 4 + 1] * b->m[4 + j] + a->m[i * 4 + 2] * b->m[8 + j] + a->m[i * 4 + 3] * b->m[12 + j];
    *r = t;
}
/* MultiplyWorkMatrixRH (2U 0x284E30): M on the object's own axes */
static void w_mul(const D2SMat *m) { m_mul(&d2s_w, m, &d2s_w); }
static void w_ident(void) { m_ident(&d2s_w); }
/* TransformDir4 on the work matrix */
static void w_dir(float *v)
{
    float x = v[0], y = v[1], z = v[2];
    int k;
    for (k = 0; k < 3; k++) v[k] = x * d2s_w.m[k] + y * d2s_w.m[4 + k] + z * d2s_w.m[8 + k];
}
static void w_point(const float *v, float *o)
{
    int k;
    for (k = 0; k < 3; k++) o[k] = v[0] * d2s_w.m[k] + v[1] * d2s_w.m[4 + k] + v[2] * d2s_w.m[8 + k] + d2s_w.m[12 + k];
}
/* TestSphereVisibility (2U 0x286880): a sphere in the work matrix's space */
static int w_sphere(const float *c, float r) { float w[3]; w_point(c, w); return d2s_sphere_visible(w, r); }
static uint32_t deg(float d) { return (uint32_t)(int32_t)(d * 182.04445f); }
/* a rotation alone into m */
static void rot_x(D2SMat *m, float d) { w_ident(); d2s_w_rot_x(deg(d)); *m = d2s_w; }
static void rot_y(D2SMat *m, float d) { w_ident(); d2s_w_rot_y(deg(d)); *m = d2s_w; }
static void rot_z(D2SMat *m, float d) { w_ident(); d2s_w_rot_z(deg(d)); *m = d2s_w; }
/* RotY(a) * (0, y, z) */
static void dir_y(float *o, uint32_t a, float y, float z) { w_ident(); d2s_w_rot_y(a); o[0] = 0; o[1] = y; o[2] = z; o[3] = 0; w_dir(o); }

/* ── curves ───────────────────────────────────────────────────────────── */
#define CV(a) ((D2SFxCurve *)XBOX_PTR(a))
#define VAL(a) MEMF(a)   /* a curve's value (its first float) */
static const D2SFxCurveSrc *src_of(int i) { return i < 0 || i > 0x5A ? NULL : &s_src[i]; }
static void c_reset(D2SFxCurve *c, int i) { d2s_fx_curve_init(c, src_of(i)); }
static void c_start(D2SFxCurve *c, int i, float t) { const D2SFxCurveSrc *s = src_of(i); if (s && s->n > 1) d2s_fx_curve_start(c, s, t); else { c->active = 0; } }
static int c_step(D2SFxCurve *c) { return d2s_fx_curve_step(c, d2s_fx_time_step()); }

/* a part's curve groups: n source indices (s16) at idx, n curves (0x20) at cur */
typedef struct { uint16_t idx, cur, n; } CGroup;
static void g_reset(uint32_t p, const CGroup *g, int ng, int with_src)
{
    int i, k;
    for (i = 0; i < ng; i++)
        for (k = 0; k < g[i].n; k++)
            c_reset(CV(p + g[i].cur + 0x20u * k), with_src ? (int16_t)MEM16(p + g[i].idx + 2u * k) : -1);
}
static void g_start(uint32_t p, const CGroup *g, int ng, float t)
{
    int i, k;
    for (i = 0; i < ng; i++)
        for (k = 0; k < g[i].n; k++)
            c_start(CV(p + g[i].cur + 0x20u * k), (int16_t)MEM16(p + g[i].idx + 2u * k), t);
}
static int g_step(uint32_t p, const CGroup *g, int ng)
{
    int i, k, r = 1;
    for (i = 0; i < ng; i++)
        for (k = 0; k < g[i].n; k++)
            r &= c_step(CV(p + g[i].cur + 0x20u * k));
    return r;
}

/* ── the lift (0x6F8790; 0x1824D0, 0x189240, 0x189450) ───────────────── */
static void em_stop(uint32_t em, int frames);
static void lift_reset(void)   /* 0x1824D0 */
{
    int i, k;
    for (i = 0; i < 2; i++) {
        s_co[i].active = 0;
        s_co[i].time = 0.0f;
        for (k = 0; k < 3; k++) if (s_co[i].idx[k] >= 0) d2s_fx_curve_init(&s_co[i].c[k], NULL);
        m_ident(&s_cm[i]);
        s_left[i] = -1.0f;
    }
}
static void lift_matrix(int i)
{
    w_ident();
    d2s_w_translate(s_co[i].c[0].value, s_co[i].c[1].value, s_co[i].c[2].value);
    s_cm[i] = d2s_w;
}
/* 0x189240: the lift's curves a frame; entry 0 also fades the descent's
 * sounds out (clock 1174-1189) and keeps record 0x41 going */
static void lift_step(void)
{
    int i, k;
    D2SMat save = d2s_w;
    if (!s_live) return;
    for (i = 0; i < 2; i++) {
        CurveObj *o = &s_co[i];
        if (!o->active) continue;
        o->time += d2s_fx_time_step();
        for (k = 0; k < 3; k++) if (o->idx[k] >= 0) c_step(&o->c[k]);
        lift_matrix(i);
        if (i == 1) {
            float p[3] = { o->c[0].value, o->c[1].value, o->c[2].value };
            d2s_se_move(0x3F, p);
            d2s_se_move(0x40, p);
        } else {
            float f = (s_clock - 1174.0f) * 0.06666667f;
            /* SetSoundEffectVolume ramps of emitters 0x43 / 0x44 to -100
             * over these 15 frames, then the stop: the core's fade-out */
            if (f >= 0.0f && f < 1.0f && (int)(s_clock - 1174.0f) == 0) { em_stop(0x43, 15); em_stop(0x44, 15); }
            if (s_frame > 0x334 && s_frame < 0x514) d2s_se_trigger(0x41, NULL);
        }
    }
    d2s_w = save;
}
/* 0x189450 (EDI 0: UpdateAndDraw seeks the lift only) */
static void lift_seek(int i, float t)
{
    int k;
    D2SMat save = d2s_w;
    s_co[i].active = 1;
    s_co[i].time = t;
    for (k = 0; k < 3; k++) if (s_co[i].idx[k] >= 0) c_start(&s_co[i].c[k], s_co[i].idx[k], t);
    lift_matrix(i);
    d2s_w = save;
    s_left[i] = d2s_fx_curve_left(&s_co[i].c[0]);
    if (i == 1) { d2s_se_trigger(0x3F, NULL); d2s_se_trigger(0x40, NULL); }
}
/* 0x1895B0: the descent's timed sounds */
static void lift_sounds(void)
{
    int f = s_frame - 0x14A;
    if (!s_live || d2s_replay()) return;
    if (f == 0x3AB) d2s_se_trigger(0x3A, NULL);
    else if (f == 0x1D4) d2s_se_trigger(0x37, NULL);
    else if (f == 0x297) d2s_se_trigger(0x38, NULL);
    else if (f == 0x347) d2s_se_trigger(0x39, NULL);
    else if (s_frame == 0x565) d2s_se_trigger(0x3B, NULL);
    else if (s_frame == 0x5D7) d2s_se_trigger(0x3C, NULL);
    else if (s_frame == 0x69A) d2s_se_trigger(0x3D, NULL);
}

/* ── parts A: 4 of 0xB4 bytes, dat section 3 (0x18CC40, 0x1896E0, 0x18B2E0, 0x18B360) */
static const CGroup k_ga[] = { { 0x00, 0x08, 3 }, { 0x68, 0x6C, 1 }, { 0x8C, 0x90, 1 } };
static uint32_t s_pa;                       /* 0xE22090 */
static float s_a_v[4][4], s_a_v2[4][4];     /* 0xE22728, 0xE22648 */
static D2SMat s_a_r[4], s_a_r2[4];          /* 0xE21710, 0xE220A0 */
static void parts_a0(int i)
{
    uint32_t p;
    D2SMat save = d2s_w;
    if (!s_pa) return;
    p = s_pa + (uint32_t)i * 0xB4u;
    if (MEM8(p + 6) == 1) {
        s_a_v[i][0] = VAL(p + 8); s_a_v[i][1] = VAL(p + 0x28); s_a_v[i][2] = 0;
        rot_z(&s_a_r[i], VAL(p + 0x48));
    } else {
        s_a_v[i][0] = 0; s_a_v[i][1] = VAL(p + 0x28); s_a_v[i][2] = VAL(p + 0x48);
        rot_x(&s_a_r[i], VAL(p + 8));
    }
    if (MEM8(p + 0x6A) == 1) rot_z(&s_a_r2[i], VAL(p + 0x6C)); else rot_x(&s_a_r2[i], VAL(p + 0x6C));
    s_a_v2[i][0] = 0; s_a_v2[i][1] = VAL(p + 0x90); s_a_v2[i][2] = 0;
    d2s_w = save;
}
static void parts_a2(int i)
{
    uint32_t p;
    if (!s_pa) return;
    p = s_pa + (uint32_t)i * 0xB4u;
    MEM8(p + 0xB0) = 1;
    g_start(p, k_ga, 3, s_clock);
    parts_a0(i);
}
static void parts_a1(void)
{
    int i;
    if (!s_live || !s_pa) return;
    for (i = 0; i < 4; i++) {
        uint32_t p = s_pa + (uint32_t)i * 0xB4u;
        if (!MEM8(p + 0xB0)) continue;
        g_step(p, k_ga, 3);
        parts_a0(i);
    }
}
static void parts_a_init(void)
{
    int i;
    s_pa = d2s_fx_dat_section(3);
    if (!s_pa) return;
    for (i = 0; i < 4; i++) {
        uint32_t p = s_pa + (uint32_t)i * 0xB4u;
        MEM8(p + 0xB0) = 0;
        g_reset(p, k_ga, 3, 1);
        parts_a0(i);
    }
    for (i = 0; i < 4; i++) parts_a2(i);
}

/* ── parts B: 4 groups of 5 (0x270 bytes), dat section 4 (0x18CD70,
 * 0x189860, 0x18B480, 0x18B650, 0x18B930, 0x18BCF0) */
static const CGroup k_gb[] = { { 0x00, 0x04, 1 }, { 0x24, 0x28, 2 }, { 0x68, 0x70, 3 }, { 0xD0, 0xD8, 3 },
                               { 0x138, 0x13C, 2 }, { 0x17C, 0x188, 5 }, { 0x228, 0x22C, 2 } };
static const uint32_t k_side_ang[4] = { 0x8000, 0, 0x4000, 0xC000 };
static const float k_side_off[4] = { 75.0f, 25.0f, 0.0f, 50.0f };
static uint32_t s_pb[4];                    /* 0xE220C4 */
static float s_bg_t[4];                     /* 0xE226FC (pairs) */
static int s_bg_on[4];                      /* 0xE22700 */
static D2SMat s_b_rx[4][5], s_b_ry1[4][5], s_b_ry2[4][5], s_b_rzyx[4][5];   /* 0xE22410, 0xE216F0, 0xE227C0, 0xE223D8 */
static float s_b_v1[4][5][4], s_b_v2[4][5][4], s_b_v3[4][5][4], s_b_v4[4][5][4], s_b_v5[4][5][4], s_b_v6[4][5][4];
                                            /* 0xE2243C, 0xE227A0, 0xE22668, 0xE227E0, 0xE226AC, 0xE21BE0 */
#define PB(g, i) (s_pb[g] + (uint32_t)(i) * 0x270u)
static void parts_b0(int g, int i)
{
    uint32_t p = PB(g, i), a = k_side_ang[g];
    D2SMat save = d2s_w;
    rot_x(&s_b_rx[g][i], VAL(p + 4));
    dir_y(s_b_v1[g][i], a, VAL(p + 0x28), VAL(p + 0x48));
    dir_y(s_b_v2[g][i], a, VAL(p + 0x90), VAL(p + 0xB0));
    rot_y(&s_b_ry1[g][i], VAL(p + 0x70));
    dir_y(s_b_v3[g][i], a, VAL(p + 0xF8), VAL(p + 0x118));
    rot_y(&s_b_ry2[g][i], VAL(p + 0xD8));
    dir_y(s_b_v4[g][i], a, VAL(p + 0x13C), VAL(p + 0x15C));
    dir_y(s_b_v5[g][i], a, VAL(p + 0x1E8), VAL(p + 0x208));
    w_ident();
    d2s_w_rot_z(deg(VAL(p + 0x1C8)));
    d2s_w_rot_y(deg(VAL(p + 0x1A8)));
    d2s_w_rot_x(deg(VAL(p + 0x188)));
    s_b_rzyx[g][i] = d2s_w;
    dir_y(s_b_v6[g][i], a, VAL(p + 0x22C), VAL(p + 0x24C));
    d2s_w = save;
}
static void parts_b2(int g)   /* a group stopped */
{
    int i;
    s_bg_on[g] = 0;
    s_bg_t[g] = -1.0f;
    for (i = 0; i < 5; i++) {
        uint32_t p = PB(g, i);
        MEM32(p + 0x26C) = 0;
        g_reset(p, k_gb, 5, 0);
        g_reset(p, k_gb + 5, 2, 1);
        parts_b0(g, i);
        m_ident(&s_b_rx[g][i]); m_ident(&s_b_ry1[g][i]); m_ident(&s_b_ry2[g][i]);
        memset(s_b_v1[g][i], 0, 16); memset(s_b_v2[g][i], 0, 16); memset(s_b_v3[g][i], 0, 16); memset(s_b_v4[g][i], 0, 16);
    }
}
static void parts_b1(void)
{
    int g, i;
    if (!s_live) return;
    for (g = 0; g < 4; g++) {
        if (!s_bg_on[g]) continue;
        for (i = 0; i < 5; i++) {
            uint32_t p = PB(g, i);
            if (!MEM32(p + 0x26C)) continue;
            g_step(p, k_gb, 7);
            parts_b0(g, i);
        }
        s_bg_t[g] += d2s_fx_time_step();
    }
}
static void parts_b_start(int g, int i, float t)
{
    uint32_t p = PB(g, i);
    if (t < 0.0f) { MEM32(p + 0x26C) = 0; t = 0.0f; } else MEM32(p + 0x26C) = 1;
    g_start(p, k_gb, 7, t);
    parts_b0(g, i);
}
/* 0x18B930: a group's parts start in turn (2, 4, 0, 3, 1 every 35 frames) */
static void parts_b3(void)
{
    int g;
    if (!s_live) return;
    for (g = 0; g < 4; g++) {
        float t; int i;
        if (!s_bg_on[g]) {
            float f = s_clock - k_side_off[g];
            if (f < 0.0f) continue;
            s_bg_on[g] = 1;
            s_bg_t[g] = f;
        }
        t = s_bg_t[g];
        if (t >= 140.0f) { t -= 140.0f; i = 1; }
        else if (t >= 105.0f) { t -= 105.0f; i = 3; }
        else if (t >= 70.0f) { t -= 70.0f; i = 0; }
        else if (t >= 35.0f) { t -= 35.0f; i = 4; }
        else if (t >= 0.0f) i = 2;
        else continue;
        if (!MEM32(PB(g, i) + 0x26C)) parts_b_start(g, i, t);
    }
}
/* 0x18BCF0: every group put where the clock has it */
static void parts_b4(void)
{
    static const int k_order[4] = { 2, 1, 3, 0 };
    int k, g;
    if (!s_live) return;
    for (k = 0; k < 4; k++) {
        g = k_order[k];
        if (s_clock < k_side_off[g]) parts_b2(g);
        else { s_bg_t[g] = s_clock - k_side_off[g]; s_bg_on[g] = 1; }
    }
    for (g = 0; g < 4; g++) {
        float t, tt[5];
        int i;
        if (!s_bg_on[g]) continue;
        t = s_bg_t[g];
        for (i = 0; i < 5; i++) tt[i] = -1.0f;
        if (t >= 0.0f) tt[2] = t;
        if (t >= 35.0f) tt[4] = t - 35.0f;
        if (t >= 70.0f) tt[0] = t - 70.0f;
        if (t >= 105.0f) tt[3] = t - 105.0f;
        if (t >= 140.0f) tt[1] = t - 140.0f;
        for (i = 0; i < 5; i++) parts_b_start(g, i, tt[i]);
    }
}
static void parts_b_init(void)
{
    uint32_t sec = d2s_fx_dat_section(4);
    int g;
    if (!sec) { memset(s_pb, 0, sizeof s_pb); return; }
    for (g = 0; g < 4; g++) s_pb[g] = sec + (uint32_t)g * 0xC30u;
    for (g = 0; g < 4; g++) parts_b2(g);
    { int l = s_live; s_live = 1; parts_b4(); s_live = l; }
}

/* ── parts C: 4 of 0xBC bytes, dat section 5 (0x18CA90, 0x1827E0, 0x189F50,
 * 0x18A090, 0x18A220) */
static const CGroup k_gc[] = { { 0x00, 0x04, 1 }, { 0x24, 0x28, 1 }, { 0x48, 0x4C, 1 }, { 0x6C, 0x74, 2 } };
static const uint32_t k_c_ang[4] = { 0x6000, 0x2000, 0xE000, 0xA000 };
static uint32_t s_pc;                       /* 0xE22800 */
static float s_c_v1[4][4], s_c_v2[4][4];    /* 0xE2280C, 0xE22434 */
static D2SMat s_c_rx1[4], s_c_rx2[4];       /* 0xE22400, 0xE22798 */
#define PC(i) (s_pc + (uint32_t)(i) * 0xBCu)
static void parts_c0(int i)
{
    uint32_t p = PC(i);
    D2SMat save = d2s_w;
    dir_y(s_c_v1[i], k_c_ang[i], 0.0f, 0.0f);
    w_ident(); d2s_w_rot_y(k_c_ang[i]);
    s_c_v1[i][0] = 0; s_c_v1[i][1] = 0; s_c_v1[i][2] = VAL(p + 4); w_dir(s_c_v1[i]);
    rot_x(&s_c_rx1[i], VAL(p + 0x28));
    rot_x(&s_c_rx2[i], VAL(p + 0x4C));
    dir_y(s_c_v2[i], k_c_ang[i], VAL(p + 0x74), VAL(p + 0x94));
    d2s_w = save;
}
static void parts_c1(void)
{
    int i;
    if (!s_live || !s_pc || s_frame >= 0x9C5) return;
    for (i = 0; i < 4; i++) {
        uint32_t p = PC(i);
        int r;
        if (!MEM32(p + 0xB4)) continue;
        r = g_step(p, k_gc, 4);
        parts_c0(i);
        MEMF(p + 0xB8) += d2s_fx_time_step();
        MEM32(p + 0xB4) = (uint32_t)r;
    }
}
static void parts_c2(void)
{
    int i;
    if (!s_live || !s_pc || s_frame >= 0x9C5) return;
    for (i = 0; i < 4; i++) {
        uint32_t p = PC(i);
        float f = s_clock - 750.0f;
        if (MEM32(p + 0xB4) || f < 0.0f) continue;
        MEM32(p + 0xB4) = 1;
        MEMF(p + 0xB8) = f;
        g_start(p, k_gc, 4, f);
        parts_c0(i);
    }
}
static void parts_c3(void)
{
    int i;
    float t = s_clock < 750.0f ? -1.0f : s_clock - 750.0f;
    if (!s_pc) return;
    for (i = 0; i < 4; i++) { MEM32(PC(i) + 0xB4) = t >= 0.0f; MEMF(PC(i) + 0xB8) = t; }
    for (i = 0; i < 4; i++) {
        if (!MEM32(PC(i) + 0xB4)) continue;
        g_start(PC(i), k_gc, 4, MEMF(PC(i) + 0xB8));
        parts_c0(i);
    }
}
static void parts_c_init(void)
{
    int i;
    s_pc = d2s_fx_dat_section(5);
    if (!s_pc) return;
    for (i = 0; i < 4; i++) {
        MEM32(PC(i) + 0xB4) = 0; MEM32(PC(i) + 0xB8) = 0;
        g_reset(PC(i), k_gc, 4, 1);
        parts_c0(i);
    }
    parts_c3();
}

/* ── parts D: one per side (0x1F0 bytes), dat sections 6-9 (0x18CDE0,
 * 0x189C30, 0x18C130, 0x18C380, 0x18C540, 0x18C7C0) */
static const CGroup k_gd[] = { { 0x00, 0x04, 1 }, { 0x24, 0x2C, 3 }, { 0x8C, 0x90, 1 }, { 0xB0, 0xB8, 3 },
                               { 0x118, 0x120, 3 }, { 0x180, 0x188, 3 } };
static uint32_t s_pd[4];                    /* 0xE21DE0 */
static D2SMat s_d_rx0[4], s_d_rx1[4], s_d_rx2[4], s_d_rx3[4], s_d_rx4[4], s_d_rx5[4];
                                            /* 0xE22924, 0xE22408, 0xE22780, 0xE220F4, 0xE22650, 0xE21DF0 */
static float s_d_v1[4][4], s_d_v2[4][4], s_d_v3[4][4], s_d_v4[4][4];   /* 0xE226CC, 0xE220EC, 0xE22640, 0xE223F8 */
static uint32_t s_d_se[4][4];               /* 0x6F8868 / 0x6F8878 / 0x6F8888 / 0x6F8898: SE records by side */
static void parts_d0(int s)
{
    uint32_t p = s_pd[s], a = k_side_ang[s];
    D2SMat save = d2s_w;
    rot_x(&s_d_rx0[s], VAL(p + 4));
    rot_x(&s_d_rx1[s], VAL(p + 0x2C));
    dir_y(s_d_v1[s], a, VAL(p + 0x4C), VAL(p + 0x6C));
    rot_x(&s_d_rx2[s], VAL(p + 0x90));
    rot_x(&s_d_rx3[s], VAL(p + 0xB8));
    dir_y(s_d_v2[s], a, VAL(p + 0xD8), VAL(p + 0xF8));
    rot_x(&s_d_rx4[s], VAL(p + 0x120));
    dir_y(s_d_v3[s], a, VAL(p + 0x140), VAL(p + 0x160));
    rot_x(&s_d_rx5[s], VAL(p + 0x188));
    dir_y(s_d_v4[s], a, VAL(p + 0x1A8), VAL(p + 0x1C8));
    d2s_w = save;
}
static void parts_d2(int s)
{
    if (!s_pd[s]) return;
    MEM32(s_pd[s] + 0x1E8) = 0;
    MEMF(s_pd[s] + 0x1EC) = -1.0f;
    g_reset(s_pd[s], k_gd, 6, 1);
    parts_d0(s);
}
static void parts_d1(void)
{
    static const int k_off[4] = { 0x4B, 0x19, 0, 0x32 };
    int s;
    if (!s_live || s_frame >= 0x4B1) return;
    if (!d2s_replay())
        for (s = 0; s < 4; s++) {
            int f = s_frame - k_off[s], f5 = f - 0x14A;
            if (f5 == 0xE2) d2s_se_trigger(s_d_se[2][s], NULL);
            else if (f == 0x14B) d2s_se_trigger(s_d_se[0][s], NULL);
            else if (f5 == 0x6E) d2s_se_trigger(s_d_se[1][s], NULL);
            else if (f5 == 0x14A) d2s_se_trigger(s_d_se[3][s], NULL);
        }
    for (s = 0; s < 4; s++) {
        uint32_t p = s_pd[s];
        int r;
        if (!p || !MEM32(p + 0x1E8)) continue;
        r = g_step(p, k_gd, 6);
        parts_d0(s);
        MEM32(p + 0x1E8) = (uint32_t)r;
        MEMF(p + 0x1EC) += d2s_fx_time_step();
    }
}
static void parts_d3(void)
{
    int s;
    if (!s_live || s_frame >= 0x4B1) return;
    for (s = 0; s < 4; s++) {
        uint32_t p = s_pd[s];
        float f = s_clock - k_side_off[s];
        if (!p || MEM32(p + 0x1E8) || f < 0.0f) continue;
        MEMF(p + 0x1EC) = f;
        MEM32(p + 0x1E8) = 1;
        g_start(p, k_gd, 6, f);
        parts_d0(s);
    }
}
static void parts_d4(void)
{
    static const int k_order[4] = { 2, 1, 3, 0 };
    int k, s;
    for (k = 0; k < 4; k++) {
        s = k_order[k];
        if (!s_pd[s]) continue;
        if (s_clock < k_side_off[s]) parts_d2(s);
        else { MEMF(s_pd[s] + 0x1EC) = s_clock - k_side_off[s]; MEM32(s_pd[s] + 0x1E8) = 1; }
    }
    for (s = 0; s < 4; s++) {
        if (!s_pd[s] || !MEM32(s_pd[s] + 0x1E8)) continue;
        g_start(s_pd[s], k_gd, 6, MEMF(s_pd[s] + 0x1EC));
        parts_d0(s);
    }
}
static void parts_d_init(void)
{
    int s;
    for (s = 0; s < 4; s++) {
        s_pd[s] = d2s_fx_dat_section(6u + (unsigned)s);
        if (!s_pd[s]) continue;
        MEM32(s_pd[s] + 0x1E8) = 0; MEM32(s_pd[s] + 0x1EC) = 0;
        g_reset(s_pd[s], k_gd, 6, 1);
        parts_d0(s);
    }
    parts_d4();
}

/* ── the clock (0x17FA30, 0x17FC30) ───────────────────────────────────── */
/* 330 at a fight's start; 2094 (the whole cycle) where DOA2U shows the
 * stage outside a fight (the Stage Select flyby, training, the menus); a
 * later round goes on from where the last one was (stage work +0x75) */
static void clock_reset(void)
{
    if (!d2s_live_fight() && !d2s_replay()) { s_clock = 2094.0f; s_frame = 0x82E; }
    else if (s_round) { if (s_frame < 0x14B) s_frame = 0x14A; s_clock = (float)s_frame; }
    else { s_clock = 330.0f; s_frame = 0x14A; }
    s_frac = 0.0f;
}
static void clock_advance(void)   /* 0x17FC30 */
{
    if (!s_live || d2s_replay()) return;
    s_clock += d2s_fx_time_step();
    if (s_clock >= 3754.0f) {
        s_clock -= 1660.0f;
        if (++s_cycle > 0xD) s_cycle = 1;
    }
    s_frame = (int)floorf(s_clock);
    s_frac = s_clock - floorf(s_clock);
}

/* ── the ring's wobble (0x17CE10, 0x17CF20) ───────────────────────────── */
/* a wall hit or a slam into a wall rocks the ring about its edge nearest
 * the fighter (and shakes DOA2U's camera: StartCameraShakeEvent 0x6F88A8,
 * which DOA3's camera has no equivalent of here) */
static int s_play, s_rp_fwd, s_rp_back;   /* the KO replay plays a record this draw / one on / backwards (dz_draw) */
static int s_rp_fired;                     /* the played record's wobble started (or held) that frame */
static int s_wob_fired;                    /* a live frame's wobble started (the record's) */
static void wobble_start(void)
{
    int f;
    if (s_play) {   /* the KO replay: the record has the wobble (rp_apply); its shake on the frames it started */
        if (s_rp_fwd && s_rp_fired) d2s_fx_shake_start(X_SHAKE);
        return;
    }
    s_wob_fired = 0;
    if (!s_live || s_phase <= 3 || !d2s_live_fight()) return;
    for (f = 0; f < 2; f++) {
        uint32_t pl = D2S_PLAYERS + (uint32_t)f * 0x68u;
        float x = MEMF(pl + 4), z = MEMF(pl + 0xC);
        if (MEM8(pl + 0x40) != 4 && MEM8(pl + 0x62) != 2) continue;
        s_wob_a = 0; s_wob_d = 0;
        if (x < -5.0f) { s_wob_e = 6.0f; s_wob_axis = 1; }
        else if (x > 5.0f) { s_wob_axis = 1; s_wob_e = -6.0f; }
        else { s_wob_axis = 0; s_wob_e = z < -5.0f ? 6.0f : -6.0f; }
        s_wob_fired = 1;
        d2s_fx_shake_start(X_SHAKE);   /* rollback.488: StartCameraShakeEvent(current, 0x6F88A8), each matching frame as DOA2U */
    }
    if (s_wob_d < 0x8000) { s_wob_d += 0x222; s_wob_a = (s_wob_a + 0xAAA) & 0xFFFF; }
}
static void wobble_apply(void)
{
    float c = d2s_fx_cos16((int32_t)s_wob_d), s = d2s_fx_sin16((int32_t)s_wob_a);
    float a = s * s * (c + 1.0f) * 0.5f;
    if (s_wob_axis) {
        d2s_w_translate(s_wob_e, 1.0f, 0.0f);
        d2s_w_rot_z(deg(a * 10.0f));
        d2s_w_translate(0.0f - s_wob_e, -1.0f, 0.0f);
    } else {
        d2s_w_translate(0.0f, 1.0f, s_wob_e);
        d2s_w_rot_x(deg(a * 10.0f));
        d2s_w_translate(0.0f, -1.0f, 0.0f - s_wob_e);
    }
}

/* ── the matrices and what is shown (0x183090) ─────────────────────────── */
static int seq_at(int i) { int n = s_nseq > 0 ? s_nseq : 1; i %= n; if (i < 0) i += n; return s_seq[i]; }
static int prev_kind(void)   /* -1: none (the first floor of the first cycle) */
{
    int i;
    if (s_floor == 0 && s_cycle == 0) return -1;
    i = (s_nseq - 1 + s_floor) % s_nseq;
    return i < 0 ? -1 : (int8_t)s_seq[i];
}
static int sphere_in(int k, float y)
{
    float v[4] = { 0.0f, y, 0.0f, 20.0f };
    int r;
    D2SMat save = d2s_w;
    d2s_w = s_m[k];
    r = w_sphere(v, 20.0f);
    d2s_w = save;
    return r;
}
static void build_matrices(void)
{
    D2SMat save = d2s_w;
    int prev, cur, next, t;
    s_t2 = s_left[0] >= 0.0f ? s_left[0] : 0.0f;
    s_phase_prev = s_phase;
    if (s_t2 < 140.0f) s_phase = 1;
    else if (s_t2 < 410.0f) s_phase = 2;
    else if (s_t2 < 915.0f) s_phase = 3;
    else s_phase = seq_at(s_floor);
    s_m[0] = s_ring;
    d2s_w = s_ring; wobble_apply(); w_mul(&s_cm[0]); s_m[1] = d2s_w;
    d2s_w = s_ring; w_mul(&s_cm[1]); s_m[2] = d2s_w;
    d2s_w = s_m[1];
    prev = prev_kind();
    if (prev < 0) d2s_w_translate(0.0f, 50.72f, -108.76f);
    s_m[3] = d2s_w;
    d2s_w_translate(0.0f, -50.72f, 108.76f); s_m[4] = d2s_w;
    d2s_w_translate(0.0f, -50.72f, 108.76f); s_m[5] = d2s_w;
    if (prev >= 0) s_m[2 + prev] = s_m[3];
    cur = seq_at(s_floor); next = seq_at(s_floor + 1);
    s_m[2 + cur] = s_m[4];
    s_m[2 + next] = s_m[5];
    d2s_w = save;

    memset(s_vis, 0, sizeof s_vis);
    s_vis[0] = 1;
    if (s_t2 <= 410.0f) s_vis[2] = sphere_in(1, 5.0f);
    if (s_t2 <= 915.0f) s_vis[4] = s_t2 > 410.0f ? sphere_in(1, -35.0f) : 1;
    if (s_cycle == 0 && s_floor == 0) s_vis[6] = s_t2 < 410.0f ? sphere_in(1, -62.5f) : 1;
    if (s_t2 < 410.0f) return;
    for (t = 4; t <= 7; t++) {
        int *a = &s_vis[8 + (t - 4) * 2];
        if (prev == t) a[0] = s_t2 < 1551.0f;
        else a[0] = cur == t || (next == t && (s_t2 < 1344.0f || s_t2 >= 1551.0f));
        a[1] = prev == t || cur == t || (next == t && s_t2 < 1344.0f && s_t2 >= 1137.0f);
    }
}

/* ── drawing ──────────────────────────────────────────────────────────── */
/* DrawObjectEx(obj, 0x400, a) below 1, DrawOpaqueObject at 1 */
static void put(uint32_t id, float a)
{
    if (id >= 0x280u) return;
    if (a < 1.0f) d2s_draw_alpha(id, a); else d2s_draw_opaque(id);
}
/* under an additive blend (SetBlendFunc(0x302, 1)), 0x700 / 0x100: before the fighters' hair, but there and then in a slot (d2s_draw_ex) */
static void put_add(uint32_t id, float a) { if (id < 0x280u) d2s_draw_ex(id, 0x100, a); }
static void blend_add(void) { d2s_set_blend(0x302, 1); }
static void blend_norm(void) { d2s_set_blend(0x302, 0x303); }

/* the fade boxes (0x6F4158, alpha +0x50) and occluder fades (0x6F2EEC) */
typedef struct { float lo[3], hi[3]; float top, depth; uint8_t side, minmode, group; float plane[4]; float a; } Box;
static Box s_box[N_BOXES];
typedef struct { int16_t occ; float a, min; uint8_t group, clear; } Fade;
static Fade s_fade[N_FADES];
static float box_a(int i)
{
    if (i < 0) return 1.0f;
    if (i < N_BOXES) return s_box[i].a;
    return xf(X_BOXES + 0x50u + (uint32_t)i * 0x54u);   /* past the 16: DOA2U reads its data as it is */
}
static float occ_a(int i) { return i < 0 ? 1.0f : i < N_FADES ? s_fade[i].a : 1.0f; }
static D2SFxCyl s_cyl[4];

/* the frame's lights: the stage's row (what DOA2U's frame starts with;
 * 0x17D020 puts them back after a set's own) */
static uint32_t s_sets[0x3C8];   /* 0xE22930: the light sets (0x6F3068 copied at Init), 4 descs of 22 dwords a set */
static void lights_frame(void)
{
    const D2SStageTables *t = d2s_tables(D2S_DANGERZONE);
    if (t) d2s_apply_lights(t->lights, 0);
}
static void lights_set(int k) { d2s_apply_lights(s_sets + k * 88, 1); }   /* 0x17D250(0): set 0 on the ring */

/* u16 object lists ({obj}, {obj, box}, {obj, box, box}, {obj, occ}) */
static void list_objs(uint32_t va, int n, float a)
{
    const int16_t *p = (const int16_t *)xa(va, (uint32_t)n * 2u);
    int i;
    if (p) for (i = 0; i < n; i++) put((uint16_t)p[i], a);
}
static void list_box(uint32_t va, int n)
{
    const int16_t *p = (const int16_t *)xa(va, (uint32_t)n * 4u);
    int i;
    if (p) for (i = 0; i < n; i++) put((uint16_t)p[i * 2], s_scen_a * box_a(p[i * 2 + 1]));
}
static void list_box2(uint32_t va, int n)
{
    const int16_t *p = (const int16_t *)xa(va, (uint32_t)n * 6u);
    int i;
    if (p) for (i = 0; i < n; i++) {
        float a = box_a(p[i * 3 + 1]), b = box_a(p[i * 3 + 2]);
        put((uint16_t)p[i * 3], s_scen_a * (a < b ? a : b));
    }
}
static void list_occ(uint32_t va, int n)
{
    const int16_t *p = (const int16_t *)xa(va, (uint32_t)n * 4u);
    int i;
    if (p) for (i = 0; i < n; i++) put((uint16_t)p[i * 2], s_scen_a * occ_a(p[i * 2 + 1]));
}
/* additive {obj, occ} until `end` (entries with obj < 0 skipped): 0x6F6AB0.. */
static void list_occ_add(uint32_t va, uint32_t end)
{
    const int16_t *p = (const int16_t *)xa(va, end - va);
    int i, n = (int)(end - va) / 4;
    if (!p) return;
    blend_add();
    for (i = 0; i < n; i++) if (p[i * 2] >= 0) put_add((uint16_t)p[i * 2], s_scen_a * occ_a(p[i * 2 + 1]));
    blend_norm();
}
/* additive {obj, box} with the 0x700 / 0x100 flags at alpha 1 */
static void list_box_add(uint32_t va, int n, int occ)
{
    const int16_t *p = (const int16_t *)xa(va, (uint32_t)n * 4u);
    int i;
    if (!p) return;
    for (i = 0; i < n; i++) put_add((uint16_t)p[i * 2], s_scen_a * (occ ? occ_a(p[i * 2 + 1]) : box_a(p[i * 2 + 1])));
}

/* instances {pos (16 bytes), angles...}: the translations at va (16 bytes
 * apart) from the saved matrix */
static void at(const D2SMat *base, uint32_t va) { const float *v = (const float *)xa(va, 12); d2s_w = *base; if (v) d2s_w_translate(v[0], v[1], v[2]); }

/* 0x17F500 / 0x17F5B0: {pos, u32 y angle, u32 cylinder 4-7} (0x18 bytes) */
static void cyl_insts(uint32_t va, int n, uint32_t obj, float k)
{
    D2SMat base = d2s_w;
    int i;
    for (i = 0; i < n; i++) {
        uint32_t e = va + (uint32_t)i * 0x18u;
        int c = (int)xu(e + 0x14) - 4;
        at(&base, e);
        d2s_w_rot_y(xu(e + 0x10));
        put(obj, (c >= 0 && c < 4 ? s_cyl[c].a : 1.0f) * k);
    }
    d2s_w = base;
}

/* 0x1870D0: the side rails, parts D: {pos, u32 y angle, u8 side} (0x18) */
#define X_SIDE_BOX 0x6F7490u   /* s32 a side's fade box */
static void rails(uint32_t va, uint32_t obj, const D2SMat *rx, const float (*v)[4])
{
    D2SMat base = d2s_w;
    int i;
    for (i = 0; i < 4; i++) {
        uint32_t e = va + (uint32_t)i * 0x18u;
        int s = xc(e + 0x14) & 3;
        int32_t b = (int32_t)xu(X_SIDE_BOX + (uint32_t)s * 4u);
        at(&base, e);
        if (v) d2s_w_translate(v[s][0], v[s][1], v[s][2]);
        d2s_w_rot_y(xu(e + 0x10));
        w_mul(&rx[s]);
        put(obj, s_scen_a * box_a(b));
    }
    d2s_w = base;
}
static void draw_rails(void)
{
    rails(0x6F7EE0u, 0x0C, s_d_rx0, NULL);
    rails(0x6F7F40u, 0x0D, s_d_rx1, (const float (*)[4])s_d_v1);
    rails(0x6F7FA0u, 0x0E, s_d_rx2, NULL);
    rails(0x6F8000u, 0x0F, s_d_rx3, (const float (*)[4])s_d_v2);
    rails(0x6F8060u, 0x11, s_d_rx4, (const float (*)[4])s_d_v3);
    rails(0x6F80C0u, 0x10, s_d_rx5, (const float (*)[4])s_d_v4);
}

/* 0x184C50: the lift's machinery {pos, ax, ay, az, s16 group, s16 part}
 * (0x20 bytes), parts B. In a fight only object 0x07; the whole of it in
 * the flyby (here the Stage Select reel) */
static int s_flyby;
static void machinery(uint32_t va, int n, uint32_t obj, float (*v)[5][4], D2SMat (*m1)[5], D2SMat (*m2)[5], int rz)
{
    D2SMat base = d2s_w;
    int i;
    for (i = 0; i < n; i++) {
        uint32_t e = va + (uint32_t)i * 0x20u;
        int g = (int16_t)xh(e + 0x1C) & 3, p = (int16_t)xh(e + 0x1E);
        if (p < 0 || p > 4) p = 0;
        at(&base, e);
        if (v) d2s_w_translate(v[g][p][0], v[g][p][1], v[g][p][2]);
        if (rz) d2s_w_rot_z(xu(e + 0x18));
        d2s_w_rot_y(xu(e + 0x14));
        d2s_w_rot_x(xu(e + 0x10));
        if (m1) w_mul(&m1[g][p]);
        if (m2) w_mul(&m2[g][p]);
        put(obj, s_scen_a);
    }
    d2s_w = base;
}
static void draw_machinery(void)
{
    D2SMat base = d2s_w;
    int i;
    for (i = 0; i < 4; i++) {
        uint32_t e = 0x6F4920u + (uint32_t)i * 0x20u;
        at(&base, e);
        d2s_w_rot_y(xu(e + 0x14));
        d2s_w_rot_x(xu(e + 0x10));
        put(s_flyby ? 0x19 : 0x07, s_scen_a);
    }
    d2s_w = base;
    if (!s_flyby) return;
    for (i = 0; i < 20; i++) {   /* {pos, -, -, u32 y angle} 0x18 apart at 0x6F6020 */
        uint32_t e = 0x6F6020u + (uint32_t)i * 0x18u;
        at(&base, e);
        d2s_w_rot_y(xu(e + 0x14));
        put(0x12, s_scen_a);
    }
    d2s_w = base;
    machinery(0x6F49A0u, 20, 0x13, s_b_v1, NULL, NULL, 0);
    machinery(0x6F4C20u, 20, 0x14, s_b_v1, s_b_ry2, NULL, 0);
    machinery(0x6F4EA0u, 20, 0x16, s_b_v2, s_b_ry1, NULL, 0);
    machinery(0x6F5120u, 20, 0x17, s_b_v3, s_b_ry2, NULL, 0);
    machinery(0x6F53A0u, 20, 0x18, s_b_v4, NULL, NULL, 0);
    machinery(0x6F5620u, 80, 0x15, s_b_v2, s_b_ry1, s_b_rx, 1);
}

/* 0x185380 / 0x1851C0: the lamp cones, turned to the camera's line
 * {pos, ax, ay, az, fade box} (0x20 bytes) */
static void cones_lamp(uint32_t va, int n, uint32_t obj, float lo, float k, float off, float ga)
{
    D2SMat base = d2s_w;
    float d[3] = { d2s_target[0] - d2s_eye[0], d2s_target[1] - d2s_eye[1], d2s_target[2] - d2s_eye[2] };
    float l = sqrtf(d[0] * d[0] + d[1] * d[1] + d[2] * d[2]);
    int i;
    if (l > 0.0f) { d[0] /= l; d[1] /= l; d[2] /= l; }
    blend_add();
    for (i = 0; i < n; i++) {
        uint32_t e = va + (uint32_t)i * 0x20u;
        float u[4] = { 0.0f, -1.0f, 0.0f, 1.0f }, c, f;
        at(&base, e);
        d2s_w_rot_z(xu(e + 0x18));
        d2s_w_rot_y(xu(e + 0x14));
        d2s_w_rot_x(xu(e + 0x10));
        w_dir(u);
        c = -(d[0] * u[0] + d[1] * u[1] + d[2] * u[2]);
        c = c > 1.0f ? 1.0f : c < lo ? lo : c;
        d2s_w_rot_y(deg((c - lo) * k - off));
        f = box_a((int32_t)xu(e + 0x1C));
        put_add(obj, ga * f);
    }
    blend_norm();
    d2s_w = base;
}

/* 0x187A40 / 0x187DA0 / 0x1880E0 / 0x1884B0: the light cones (obj 0xA9
 * twice, crossed) and their glows (0xA8) at the flare entries (0x40 bytes:
 * pos, dir +0x10, y angle +0x20, s16 fade +0x24, s16 matrix +0x26, cone
 * alpha +0x28, x scale +0x2C, spin +0x30, |dot| +0x34, glow scale +0x38,
 * flicker +0x3C) */
typedef struct { float pos[4], dir[4]; uint32_t ang; int16_t fade, mat; float cone, sx; uint32_t spin; float dot, gs; uint32_t ph; } Flare;
typedef struct { uint32_t va; int n; int vis; Flare e[8]; } FlareTab;
static FlareTab s_ft[4];   /* 0x6F8520: {0x6F8120, 6}, {0x6F82A0, 3}, {0x6F8460, 3}, {0x6F8360, 4} */
static void cones(FlareTab *t, int occ)
{
    int i;
    for (i = 0; i < t->n; i++) {
        Flare *e = &t->e[i];
        float a = s_scen_a * (occ ? occ_a(e->fade) : box_a(e->fade)), g, v[3];
        D2SMat l;
        int k = e->mat >= 0 && e->mat < 10 ? e->mat : 1;
        d2s_w = s_m[k];
        d2s_w_translate(e->pos[0], e->pos[1], e->pos[2]);
        d2s_w_rot_y(e->ang);
        l = d2s_w; (void)l;
        d2s_w_rot_y(e->spin);
        blend_add();
        d2s_w_translate(0.0f, 0.1f, 0.0f);
        d2s_w_scale3(e->sx, 1.0f, 1.0f);
        put_add(0xA9, a < 1.0f ? e->cone * a : e->cone);
        d2s_w_translate(0.0f, 0.1f, 0.0f);
        d2s_w_rot_y(0x8000);
        d2s_w_scale3(e->sx, 1.0f, 1.0f);
        put_add(0xA9, a < 1.0f ? e->cone * a : e->cone);
        d2s_w = s_m[k];
        d2s_w_translate(e->pos[0], e->pos[1], e->pos[2]);
        v[0] = d2s_eye[0] - d2s_w.m[12]; v[1] = (d2s_eye[1] - d2s_w.m[13]) * 0.5f; v[2] = d2s_eye[2] - d2s_w.m[14];
        g = sqrtf(v[0] * v[0] + v[1] * v[1] + v[2] * v[2]);
        if (g > 0.0f) { v[0] /= g; v[1] /= g; v[2] /= g; }
        d2s_w_translate(v[0], v[1], v[2]);
        d2s_w_rot_y(e->ang);
        d2s_w_scale3(e->gs, e->gs, 1.0f);
        g = clampf(d2s_fx_sin16((int32_t)e->ph) * 0.05f + e->dot, 0.0f, 1.0f);
        put_add(0xA8, a < 1.0f ? g * a : g);
        blend_norm();
    }
}
/* 0x187540: the cones turn (spin -0x555 a frame), face the camera's side
 * and flicker; the shafts' textures scroll */
static void flares_step(void)
{
    int t, i;
    if (!s_live) return;
    for (t = 0; t < 4; t++) {
        FlareTab *ft = &s_ft[t];
        int v = ft->vis, on = v < 4 ? s_vis[v * 2] : (s_vis[v * 2] || s_vis[v * 2 + 1]);
        if (!on) continue;
        for (i = 0; i < ft->n; i++) {
            Flare *e = &ft->e[i];
            float d[3], l, dt, a;
            e->spin = (e->spin - 0x555u) & 0xFFFFu;
            d[0] = d2s_eye[0] - e->pos[0]; d[1] = 0.0f; d[2] = d2s_eye[2] - e->pos[2];
            l = sqrtf(d[0] * d[0] + d[2] * d[2]);
            if (l > 0.0f) { d[0] /= l; d[2] /= l; }
            w_ident(); d2s_w_rot_y(e->ang); d2s_w_rot_y(e->spin);
            e->dir[0] = 1.0f; e->dir[1] = 0.0f; e->dir[2] = 0.0f; w_dir(e->dir);
            dt = e->dir[0] * d[0] + e->dir[1] * d[1] + e->dir[2] * d[2];
            a = dt <= 0.0f ? -dt : dt;
            e->sx = 1.0f - a * 0.5f;
            e->cone = clampf(1.0f - a, 0.0f, 1.0f);
            e->gs = dt * dt * dt * dt * 0.6f + 0.2f;
            if (e->gs <= 0.2f) e->gs = 0.2f;
            e->dot = a;
            e->ph = (d2s_fx_rand() % 0x238Eu + 0x1C71u + e->ph) & 0xFFFFu;
        }
    }
    if (s_vis[4]) for (i = 0x2F; i <= 0x44; i++) d2s_fx_uv_scroll(d2s_obj_at((uint32_t)i), 0.04125f, 0.0f);
    if (s_vis[6]) for (i = 0x55; i <= 0x57; i++) d2s_fx_uv_scroll(d2s_obj_at((uint32_t)i), 0.04125f, 0.0f);
    if (s_vis[12] || s_vis[13]) for (i = 0x98; i <= 0x9A; i++) d2s_fx_uv_scroll(d2s_obj_at((uint32_t)i), 0.04125f, 0.0f);
    if (s_vis[14] || s_vis[15]) for (i = 0x94; i <= 0x97; i++) d2s_fx_uv_scroll(d2s_obj_at((uint32_t)i), 0.04125f, 0.0f);
}
static void flares_reset(void)   /* 0x17F6D0 */
{
    int t, i;
    for (t = 0; t < 4; t++)
        for (i = 0; i < s_ft[t].n; i++) {
            Flare *e = &s_ft[t].e[i];
            e->cone = 1.0f; e->sx = 1.0f; e->spin = 0; e->dot = 1.0f; e->ph = 0; e->gs = 1.0f;
            w_ident(); d2s_w_rot_y(e->ang); d2s_w_rot_y(0);
            e->dir[0] = 1.0f; e->dir[1] = 0.0f; e->dir[2] = 0.0f; w_dir(e->dir);
        }
    d2s_fx_render_flags(d2s_obj_at(0xA8), 1, 0);
    d2s_fx_render_flags(d2s_obj_at(0xA9), 1, 0);
    for (i = 0x2F; i <= 0x44; i++) d2s_fx_render_flags(d2s_obj_at((uint32_t)i), 1, 0);
    for (i = 0x55; i <= 0x57; i++) d2s_fx_render_flags(d2s_obj_at((uint32_t)i), 1, 0);
    for (i = 0x94; i <= 0x9A; i++) d2s_fx_render_flags(d2s_obj_at((uint32_t)i), 1, 0);
}

/* 0x17DC70: a floor's lamps (u = 0 / 1: its two halves) */
static void floor_lamps(int u)
{
    D2SMat base = d2s_w;
    uint32_t a = u ? 0x6F6B68u : 0x6F6B28u;
    int i;
    for (i = 0; i < 4; i++) { at(&base, a + 0x10u * i); put(0x9C, s_scen_a); }
    for (i = 0; i < 4; i++) { at(&base, a + 0x80u + 0x10u * i); put(0x9B, s_scen_a); }
    blend_add();
    for (i = 0; i < 4; i++) { at(&base, a + 0x100u + 0x10u * i); put_add(0x9E, s_scen_a); }
    blend_norm();
    d2s_w = base;
}
/* 0x17DEE0 / 0x17E130 / 0x17E3A0 / 0x17E680: a floor's props {translation, object} */
typedef struct { uint32_t va; uint16_t obj; } Prop;
static const Prop k_props[4][2][8] = {
    { { { 0x6F6D28, 0x9F }, { 0x6F6D38, 0xA0 }, { 0x6F6D48, 0xA1 }, { 0x6F6D58, 0xA1 }, { 0x6F6D68, 0xA1 }, { 0x6F6D88, 0xA2 }, { 0x6F6D98, 0xA5 }, { 0x6F6DA8, 0xA7 } },
      { { 0x6F6D78, 0xA1 }, { 0x6F6D98, 0xA6 } } },
    { { { 0x6F6DB8, 0xA1 }, { 0x6F6DC8, 0xA1 }, { 0x6F6DD8, 0xA1 }, { 0x6F6E08, 0xA2 }, { 0x6F6E28, 0xA3 }, { 0x6F6E38, 0xA7 } },
      { { 0x6F6DE8, 0xA1 }, { 0x6F6DF8, 0xA1 }, { 0x6F6E18, 0xA2 }, { 0x6F6E28, 0xA4 }, { 0x6F6E48, 0xA7 } } },
    { { { 0x6F6E68, 0xA0 }, { 0x6F6E78, 0xA1 }, { 0x6F6EA8, 0xA2 }, { 0x6F6EC8, 0xA3 }, { 0x6F6ED8, 0xA5 } },
      { { 0x6F6E58, 0x9F }, { 0x6F6E88, 0xA1 }, { 0x6F6E98, 0xA1 }, { 0x6F6EB8, 0xA2 }, { 0x6F6EC8, 0xA4 }, { 0x6F6ED8, 0xA6 } } },
    { { { 0x6F6EE8, 0xA2 }, { 0x6F6EF8, 0xA2 } },
      { { 0x6F6F08, 0xA2 } } },
};
static void floor_props(int kind, int u)
{
    D2SMat base = d2s_w;
    const Prop *p = k_props[kind - 4][u];
    int i;
    for (i = 0; i < 8 && p[i].va; i++) { at(&base, p[i].va); put(p[i].obj, s_scen_a); }
    d2s_w = base;
}
/* 0x17D760 / 0x17D7F0 / 0x17D880: {obj, occ} (1 entry for the first half, 3 for the second) */
static void floor_occ(int kind, int u)
{
    static const uint32_t k_va[3] = { 0x6F6AE0u, 0x6F6AF0u, 0x6F6B00u };
    if (kind < 7) { list_occ(k_va[kind - 4] + (u ? 4u : 0u), u ? 3 : 1); return; }
    {   /* 0x17D910: kind 7, the occluders 18-21 together */
        float f6 = occ_a(18), f8 = occ_a(19), f3 = occ_a(20), f9 = occ_a(21), m;
        m = f6 > f8 ? f6 : f8; m = m > f3 ? m : f3; m = m > f9 ? m : f9;
        if (!u) {
            list_occ(0x6F6B10u, 3);
            put(0x83, s_scen_a * m);
            put(0x85, s_scen_a * (f8 < f6 ? f6 : f8));
            put(0x84, (1.0f - f6) * s_scen_a);
        } else {
            list_occ(0x6F6B1Cu, 3);
            put(0x7B, s_scen_a * m);
            put(0x7E, (1.0f - f9) * s_scen_a);
            put(0x7C, s_scen_a * (f3 < f8 ? f8 : f3));
            put(0x7D, s_scen_a * (f9 < f3 ? f3 : f9));
        }
    }
}
/* 0x1858C0 / 0x185A60 / 0x18ADF0 / 0x18AFB0: a floor of kind 4-7 on d2s_w */
static void floor_draw(int kind)
{
    static const uint32_t k_a[4] = { 0x6F6A18u, 0x6F6A34u, 0x6F6A50u, 0x6F6A6Cu }, k_b[4] = { 0x6F6A28u, 0x6F6A44u, 0x6F6A60u, 0x6F6A74u };
    static const int k_na[4] = { 7, 7, 7, 3 }, k_nb[4] = { 6, 6, 6, 3 };
    static const uint32_t k_add[3] = { 0x6F6AB0u, 0x6F6AC0u, 0x6F6AD0u };
    int i = kind - 4, shown = 0;
    if (i < 0 || i > 3) return;
    if (s_vis[8 + i * 2]) {
        list_objs(k_a[i], k_na[i], s_scen_a);
        floor_props(kind, 0); floor_occ(kind, 0); floor_lamps(0);
        shown = 1;
    }
    if (s_vis[9 + i * 2]) {
        list_objs(k_b[i], k_nb[i], s_scen_a);
        floor_props(kind, 1); floor_occ(kind, 1); floor_lamps(1);
        if (i < 3) list_occ_add(k_add[i], k_add[i] + 0x10u);
        shown = 1;
    }
    if (!shown || i < 2) return;
    /* 0x1880E0 / 0x1884B0: the cones, then the additive glows on the kind's own matrix */
    cones(&s_ft[i], i == 3);
    blend_add();
    d2s_w = s_m[2 + kind];
    if (i == 2) {
        if (s_vis[12]) list_box_add(0x6F85A4u, 1, 0);
        if (s_vis[13]) list_box_add(0x6F85A8u, 2, 0);
    } else {
        if (s_vis[14]) list_box_add(0x6F85B0u, 2, 1);
        if (s_vis[15]) list_box_add(0x6F85B8u, 2, 1);
    }
    blend_norm();
}
/* 0x17D530: the lift's car and the floors going past */
static void draw_floors(void)
{
    int prev;
    if (s_t2 < 300.0f) return;
    if (s_t2 > 720.0f) d2s_w = s_m[0]; else { d2s_w = s_m[1]; d2s_w_translate(0.0f, -70.0f, 0.0f); }
    put(0x86, s_scen_a);
    prev = prev_kind();
    if (s_t2 >= 500.0f && prev >= 0) { d2s_w = s_m[3]; floor_draw(prev); }
    if (s_t2 >= 410.0f) {
        d2s_w = s_m[4]; floor_draw(seq_at(s_floor));
        d2s_w = s_m[5]; floor_draw(seq_at(s_floor + 1));
    }
    if (s_t2 > 720.0f) d2s_w = s_m[0]; else { d2s_w = s_m[1]; d2s_w_translate(0.0f, -70.0f, 0.0f); }
    d2s_draw_opaque(0x93); d2s_draw_opaque(0x91); d2s_draw_opaque(0x92);
    d2s_w = s_ring;
    lights_frame();
}

/* 0x185540: the gates, parts C {pos, ax, ay, az, u8 part + 4} (0x20) on the wobbling ring */
static void gates(uint32_t va, uint32_t obj, const float (*v)[4], const D2SMat *m, int rzx)
{
    D2SMat base = d2s_w;
    int i;
    for (i = 0; i < 4; i++) {
        uint32_t e = va + (uint32_t)i * 0x20u;
        int k = xc(e + 0x1C), p = (k - 4) & 3;
        int16_t o = (int16_t)xh(0x6F69F0u + (uint32_t)k * 2u);
        at(&base, e);
        d2s_w_translate(v[p][0], v[p][1], v[p][2]);
        if (rzx) d2s_w_rot_z(xu(e + 0x18));
        d2s_w_rot_y(xu(e + 0x14));
        if (rzx) d2s_w_rot_x(xu(e + 0x10));
        if (m) w_mul(&m[p]);
        put(obj, s_scen_a * occ_a(o));
    }
    d2s_w = base;
}

/* 0x18A8B0: the ring's scenery (shown while the lift is up) */
static void draw_set0(void)
{
    if (!s_vis[2]) return;
    d2s_w = s_m[1];   /* 0x17D250 with EAX 2 here: no light set */
    list_box(0x6F46B4u, 9);
    list_box2(0x6F46D8u, 4);
    draw_rails();
    cyl_insts(0x6F7BC0u, 4, 0xAA, 1.0f);
    draw_machinery();
    list_box(0x6F632Cu, 4);
    list_objs(0x6F46A8u, 6, s_glow_a);
    cones_lamp(0x6F63C0u, 17, 0xAF, 0.5f, 180.0f, 45.0f, s_glow_a);
    cones_lamp(0x6F6340u, 4, 0xB0, 0.35f, 184.61539f, 60.0f, s_glow_a);
    d2s_w = s_ring;
    lights_frame();
}
/* 0x18AAB0: the walls going up past the ring */
static void draw_set1(void)
{
    const int16_t *p;
    int i;
    if (!s_vis[4]) return;
    d2s_w = s_m[1];
    cyl_insts(0x6F7C20u, 8, 0xAA, s_scen_a);
    cyl_insts(0x6F7CE0u, 12, 0x45, s_scen_a);
    if ((p = (const int16_t *)xa(0x6F65E0u, 16)) != NULL)
        for (i = 0; i < 4; i++) {
            float a = s_scen_a * box_a(p[i * 2 + 1]);
            if (a < 1.0f) d2s_draw_alpha((uint16_t)p[i * 2], a); else d2s_draw_opaque((uint16_t)p[i * 2]);
        }
    cones(&s_ft[0], 0);
    {   /* 0x187A40's second half: 22 additive {obj, fade} (fade 4-7: a cylinder's) */
        const int16_t *q = (const int16_t *)xa(0x6F8540u, 88);
        d2s_w = s_m[1];
        blend_add();
        if (q) for (i = 0; i < 22; i++) {
            int f = q[i * 2 + 1];
            float a = f >= 4 && f <= 7 ? s_cyl[f - 4].a : box_a(f);
            put_add((uint16_t)q[i * 2], s_scen_a * a);
        }
        blend_norm();
    }
    d2s_w = s_ring;
    lights_frame();
}
/* 0x18ABC0: the shaft below the ring (the first floor of the first cycle) */
static void draw_shaft(void)
{
    if (!s_vis[6]) return;
    d2s_w = s_m[1];
    put(xh(0x6F67C8u), s_scen_a * box_a((int16_t)xh(0x6F67CAu)));
    list_box2(0x6F67CCu, 4);
    list_occ(0x6F67E4u, 5);
    list_objs(0x6F67C0u, 4, s_scen_a);
    gates(0x6F67F8u, 0x4F, (const float (*)[4])s_c_v1, NULL, 0);
    gates(0x6F6878u, 0x4C, (const float (*)[4])s_c_v1, s_c_rx1, 0);
    gates(0x6F68F8u, 0x4D, (const float (*)[4])s_c_v1, s_c_rx2, 1);
    gates(0x6F6978u, 0x4E, (const float (*)[4])s_c_v2, s_c_rx2, 1);
    cones(&s_ft[1], 0);
    d2s_w = s_m[1];
    blend_add();
    list_box_add(0x6F8598u, 3, 0);
    blend_norm();
    d2s_w = s_ring;
    lights_frame();
}

/* ── the panels and lamps on the ring ─────────────────────────────────── */
/* panel templates 0x6F7940 (0x20 bytes): pos, y angle +0x10, side +0x14,
 * index +0x15, lit +0x16 / state +0x17 (the side's first panel holds the
 * side's), timer +0x18, alpha +0x1C. Written by the warning lights. */
typedef struct { float pos[4]; uint32_t ang; uint8_t side, idx, lit; int8_t state; float timer, a; } PanelT;
static PanelT s_pt[N_PANELS];
/* the panels' live state 0xE21C00 (0x18 bytes): pos, 1.0, u16 timer +0x10,
 * u8 +0x12 broken, +0x13 side, +0x14 template byte, +0x15 hit flag */
typedef struct { float pos[4]; int timer; uint8_t broken, side, tmpl, hit, state; } Panel;
static Panel s_pan[N_PANELS];
static int side_lit(int s) { return s_pt[(s & 3) * 5].lit; }
static int side_state(int s) { return s_pt[(s & 3) * 5].state; }
static float side_box(int s) { return box_a((int32_t)xu(X_SIDE_BOX + (uint32_t)(s & 3) * 4u)); }

/* 0x185E10: the wall panels (parts A move them); the broken lamps' matrices go to 0xE22820 */
static D2SMat s_lamp_m[4];   /* 0xE22820 */
static float s_lamp_a[4];    /* 0xE220DC */
static int s_nlamp;          /* 0xE23854 */
static void draw_panels(void)
{
    D2SMat base = d2s_w;
    int i, n = 0, k = 0;
    for (i = 0; i < 20; i++) {   /* 0x6F74A0: {pos, y angle, u8 side, u8 index} (0x18) */
        uint32_t e = 0x6F74A0u + (uint32_t)i * 0x18u;
        int s = xc(e + 0x14) & 3, p = xc(e + 0x15) % 5;
        uint32_t obj;
        at(&base, e);
        d2s_w_translate(s_a_v[s][0], s_a_v[s][1], s_a_v[s][2]);
        w_mul(&s_a_r[s]);
        d2s_w_rot_y(xu(e + 0x10));
        obj = s_pan[s * 5 + p].broken ? 0xD9 : side_lit(s) ? 0xB2 : 0xDB;
        put(obj, side_box(s));
    }
    for (i = 0; i < 4; i++) {    /* 0x6F7860: {list, s16 count, s16 side}, the list {pos, y angle, u8 side} (0x18) */
        uint32_t t = 0x6F7860u + (uint32_t)i * 8u, l = xu(t);
        int c = (int16_t)xh(t + 4), j;
        if (side_lit((int16_t)xh(t + 6))) continue;
        for (j = 0; j < c; j++) {
            uint32_t e = l + (uint32_t)j * 0x18u;
            int s = xc(e + 0x14) & 3;
            at(&base, e);
            d2s_w_translate(s_a_v2[s][0], s_a_v2[s][1], s_a_v2[s][2]);
            d2s_w_rot_y(xu(e + 0x10));
            put(0xD8, side_box(s));
        }
    }
    for (i = 0; i < 20; i++) {
        uint32_t e = 0x6F74A0u + (uint32_t)i * 0x18u;
        int s = xc(e + 0x14) & 3, p = xc(e + 0x15) % 5;
        if (side_lit(s)) continue;
        at(&base, e);
        d2s_w_translate(s_b_v6[s][p][0], s_b_v6[s][p][1], s_b_v6[s][p][2]);
        w_mul(&s_a_r[s]);
        d2s_w_rot_y(xu(e + 0x10));
        put(0xDA, side_box(s));
    }
    for (i = 0; i < 4; i++) {    /* 0x6F7880 */
        uint32_t e = 0x6F7880u + (uint32_t)i * 0x18u;
        int s = xc(e + 0x14) & 3;
        at(&base, e);
        if (!side_lit(s)) {
            d2s_w_translate(s_a_v[s][0], s_a_v[s][1], s_a_v[s][2]);
            w_mul(&s_a_r2[s]);
            d2s_w_rot_y(xu(e + 0x10));
            put(0xDD, side_box(s));
        } else {
            d2s_w_rot_y(xu(e + 0x10));
            s_lamp_m[n] = d2s_w;
            s_lamp_a[n++] = side_box(s);
        }
    }
    s_nlamp = n;
    for (i = 0; i < 4; i++) {    /* 0x6F78E0 */
        uint32_t e = 0x6F78E0u + (uint32_t)i * 0x18u;
        int s = xc(e + 0x14) & 3;
        if (!side_lit(s)) {
            at(&base, e);
            d2s_w_translate(s_a_v[s][0], s_a_v[s][1], s_a_v[s][2]);
            w_mul(&s_a_r[s]);
            d2s_w_rot_y(xu(e + 0x10));
            put(0xDC, side_box(s));
        } else if (k < n) {
            d2s_w = s_lamp_m[k];
            put(0xE0, s_lamp_a[k]);
            k++;
        }
    }
    d2s_w = base;
}
/* 0x186370: the panels' lights (parts B carry them) */
static void draw_panel_lights(void)
{
    D2SMat base = d2s_w;
    int i;
    for (i = 0; i < 20; i++) {
        const PanelT *t = &s_pt[i];
        int s = t->side & 3, p = t->idx % 5;
        float f = side_box(s), a = t->a * 0.6f + 0.4f;
        uint32_t obj = 0xFFFF, o2;
        d2s_w = base;
        d2s_w_translate(t->pos[0], t->pos[1], t->pos[2]);
        d2s_w_translate(s_b_v5[s][p][0], s_b_v5[s][p][1], s_b_v5[s][p][2]);
        d2s_w_rot_y(t->ang);
        w_mul(&s_b_rzyx[s][p]);
        if (s_pan[s * 5 + p].broken) o2 = 0xE3;
        else if (side_lit(s)) o2 = 0xB4;
        else { obj = 0xE5; o2 = side_state(s) < 2 ? 0xE6 : 0xE7; }
        if (f < 1.0f) { if (obj != 0xFFFF) d2s_draw_alpha(obj, f); a *= f; }
        else if (obj != 0xFFFF) d2s_draw_opaque(obj);
        d2s_draw_alpha(o2, a);
    }
    d2s_w = base;
}
/* 0x185C00: the panels' frames, the lamps (0xF0 + additive 0xF1) and their posts */
static void draw_frames(void)
{
    D2SMat base = d2s_w;
    int i;
    for (i = 0; i < 20; i++) {
        uint32_t e = 0x6F7120u + (uint32_t)i * 0x18u, q = 0x6F6F90u + (uint32_t)i * 0x14u;
        int b = (int16_t)xh(e + 0x14);
        if (side_lit(b)) continue;
        at(&base, q); d2s_w_rot_y(xu(q + 0x10)); d2s_draw_opaque(0xDE);
        at(&base, e); d2s_w_rot_y(xu(e + 0x10)); put(0xB3, box_a(b));
    }
    for (i = 0; i < 4; i++) {
        uint32_t e = 0x6F6F30u + (uint32_t)i * 0x18u;
        float f = s_glow_a * box_a((int16_t)xh(e + 0x14));
        at(&base, e); d2s_w_rot_y(xu(e + 0x10));
        put(0xF0, f);
        blend_add(); put_add(0xF1, f); blend_norm();
    }
    for (i = 0; i < 4; i++) {
        uint32_t e = 0x6F7300u + (uint32_t)i * 0x14u;
        at(&base, e); d2s_w_rot_y(xu(e + 0x10)); d2s_draw_opaque(0xF2);
    }
    d2s_w = base;
}

/* 0x17E8B0: the ring lamps' pulse and colours (0x6F7350, 0x40 bytes: pos +
 * radius, y angle +0x10, s16 box +0x14, u16 timer +0x16, s32 v +0x18,
 * target rgb +0x1C, colour +0x28, chase position +0x34, speed +0x38, light +0x3C) */
typedef struct { float sph[4]; uint32_t ang; int16_t box; uint16_t timer; int v; float tgt[3], col[3], pos, speed, lit; } Lamp;
static Lamp s_lamp[4];
static float s_pulse[4];     /* 0xE22618 (pairs) */
static int s_pulse_t[4];     /* 0xE2261C */
static void lamps_step(void)
{
    int i, c = (int)xu(0x6F88C4u), t2 = (int)s_t2;
    if (!s_live) return;
    for (i = 0; i < 4; i++) {
        s_pulse[i] = d2s_fx_cos16((int32_t)(s_pulse_t[i] * 2.4f * 182.04445f)) * 0.25f + 0.75f;
        s_pulse_t[i] = (s_pulse_t[i] + 1) % 0x96;
    }
    for (i = 0; i < 4; i++) {
        Lamp *l = &s_lamp[i];
        int v = s_floor + s_cycle == 0 ? s_frame : 2500, T = -1;
        float *g = l->tgt;
        l->v = v;
        l->lit = v < 0x1FE ? 0.0f : v < 0x21C ? (float)(v - 0x1FE) * 0.033333335f : 1.0f;
        switch (s_phase) {
        case 1: T = 0xF0; g[0] = 1; g[1] = 1; g[2] = 1; break;
        case 2: g[1] = 0; g[0] = 0; T = 0x28A; g[2] = 1; break;
        case 3: g[0] = 0; T = 0x483; g[1] = 1; g[2] = 1; break;
        case 4: g[1] = 1; if (t2 > 0x653) { g[0] = 1; T = 0x690; g[2] = 1; } else { g[0] = 0.25f; g[2] = 0.25f; T = 0x630; } break;
        case 5: g[0] = 1; if (t2 > 0x653) { T = 0x690; g[1] = 1; g[2] = 1; } else { g[1] = 0.5f; g[2] = 0.25f; T = 0x630; } break;
        case 6: g[0] = 1; if (t2 > 0x653) { T = 0x690; g[1] = 1; g[2] = 1; } else { g[1] = 0.25f; g[2] = 0.25f; T = 0x630; } break;
        case 7: if (t2 > 0x653) { T = 0x690; g[0] = 1; g[1] = 1; g[2] = 1; } else { g[0] = 0.25f; g[1] = 0.25f; T = 0x630; g[2] = 1; } break;
        default: break;
        }
        if (T >= 0) l->timer = (uint16_t)(T - t2 < 1 ? 0 : T - t2);
        if (l->timer) {
            float n = (float)(int16_t)l->timer;
            int k;
            for (k = 0; k < 3; k++) l->col[k] += (g[k] - l->col[k]) / n;
            l->timer--;
        }
        if (v < 0x1FE) l->speed = 0.0f;
        else if (v < c) l->speed = d2s_fx_sin16((int32_t)((1.0f - (float)(c - v) / ((float)c - 510.0f)) * 90.0f * 182.04445f)) * 0.5f;
        else l->speed = 0.5f;
        l->pos += d2s_fx_time_step() * l->speed;
        if (l->pos < 0.0f) l->pos += 16.0f;
        if (l->pos >= 16.0f) l->pos -= 16.0f;
    }
}
/* MaterialAmbient (2U 0x286480 writes +0x30 of each material: DOA3's
 * converted material keeps D3DMATERIAL8 at +0x24, Ambient at +0x34)
 * TODO d2s_fx: move to shared */
static void obj_ambient(uint32_t id, float r, float g, float b, float a)
{
    uint32_t obj = d2s_obj_at(id), m;
    if (!obj) return;
    for (m = obj + 0x60u; MEM32(m) && MEM32(m + 4); m += MEM32(m + 4) * 4u) {
        MEMF(m + 0x34) = r; MEMF(m + 0x38) = g; MEMF(m + 0x3C) = b; MEMF(m + 0x40) = a;
    }
}
/* 0x17EBF0 (glow 0: the scene; 0x17F030, glow 1: into the glow target): the
 * lamps' glows and the 16-light chasers around each lamp */
static void draw_lamps(int glow)
{
    D2SMat base = d2s_w;
    uint32_t tab = glow ? 0x6F7470u : 0x6F7450u;
    float k = glow ? xf(0x6F88D8u) : xf(0x6F88C8u), lo = glow ? xf(0x6F88E0u) : xf(0x6F88D0u), q = glow ? xf(0x6F88E4u) : xf(0x6F88D4u);
    int nmax = (int)xu(glow ? 0x6F88DCu : 0x6F88CCu);
    int i, j, u;
    blend_add();
    for (i = 0; i < 4; i++) {
        uint32_t e = 0x6F6F30u + (uint32_t)i * 0x18u;
        float f = s_glow_a * box_a((int16_t)xh(e + 0x14));
        at(&base, e); d2s_w_rot_y(xu(e + 0x10));
        put_add(0xF1, f < 1.0f ? s_pulse[i] * f : s_pulse[i]);
    }
    for (i = 0; i < 4; i++) {
        Lamp *l = &s_lamp[i];
        float f, c[3], fi = l->lit;
        int idx[2];
        d2s_w = base;
        if (!w_sphere(l->sph, l->sph[3])) continue;
        d2s_w_rot_y(l->ang);
        f = s_glow_a * box_a(l->box);
        for (j = 0; j < 3; j++) c[j] = glow ? (l->col[j] * 0.35f + 0.65f) * 2.0f : l->col[j] * 2.0f * fi;
        idx[0] = (int)floorf(l->pos) & 15;
        idx[1] = (idx[0] + 8) & 15;
        for (j = 0; j < 16; j++) {
            uint32_t obj = (uint16_t)xh(tab + 2u * (uint32_t)j);
            obj_ambient(obj, 0.5f, 0.5f, 0.5f, 1.0f);
            for (u = 0; u < 2; u++) {
                float s = l->speed;
                int n;
                if (idx[u] == j) obj_ambient(obj, c[0] + 0.5f, c[1] + 0.5f, c[2] + 0.5f, 1.0f);
                if (!(lo < s / q)) continue;
                for (n = 1; n < nmax; n++) {
                    if (((idx[u] - n + 16) & 15) == j) {
                        float m = (fi > 1.0f ? 1.0f : fi) / ((float)(n - 1) * k + 0.8f) * s;
                        obj_ambient(obj, m * c[0] + 0.5f, m * c[1] + 0.5f, m * c[2] + 0.5f, 1.0f);
                    }
                    s *= 1.0f / q;
                    if (!(lo < s / q)) break;
                }
            }
            put_add(obj, glow ? fi * f : f);
        }
    }
    blend_norm();
    d2s_w = base;
}

/* 0x17F470: the broken panels' lamps (0xDF) at 0x185E10's matrices */
static void draw_broken_lamps(void)
{
    int i;
    for (i = 0; i < s_nlamp; i++) { d2s_w = s_lamp_m[i]; put_add(0xDF, s_lamp_a[i]); }
}
/* 0x18B0B0: the ring's lights (DrawRingLights) */
static void draw_ring_lights(void)
{
    d2s_w = s_ring;
    lights_set(0);
    draw_panels();
    draw_panel_lights();
    if (s_glow_a >= 1.0f) { draw_frames(); draw_lamps(0); }
    d2s_w = s_ring;
    d2s_draw_opaque(xh(0x6F6F18u));
    put(xh(0x6F6F18u), s_glow_a);
    lights_frame();
}
/* 0x18B1B0: the ring itself */
static void draw_ring(void)
{
    d2s_w = s_ring;
    lights_set(0);
    draw_broken_lamps();
    d2s_draw_opaque(xh(0x6F6F1Cu));
    {
        const int16_t *p = (const int16_t *)xa(0x6F6F20u, 16);
        int i;
        if (p) for (i = 0; i < 4; i++) put((uint16_t)p[i * 2], s_glow_a * box_a(p[i * 2 + 1]));
    }
    if (s_glow_a < 1.0f) { draw_frames(); draw_lamps(0); }
    d2s_w = s_ring;
    lights_frame();
}

/* ── fades (0x183B90, 0x1847C0, 0x14B690) ─────────────────────────────── */
static float s_rate;   /* 0xE22808 */
static int group_on(int g) { g &= 7; return g < 4 ? s_vis[g * 2] : (s_vis[g * 2] || s_vis[g * 2 + 1]); }
/* 0x183B90: dat section 2's occluders against the camera-fighter lines */
static void fades_occ(int cut)
{
    uint32_t sec = d2s_fx_dat_section(2);
    float fp[2][3];
    int use[2], f, i;
    s_rate = cut ? 1.0f : 0.1f;
    for (f = 0; f < 2; f++) {
        use[f] = d2s_fighter_shown(f);
        if (use[f]) d2s_bone_pos(f, 0, fp[f]); else { fp[f][0] = 0.0f; fp[f][1] = 1.0f; fp[f][2] = 0.0f; }
    }
    if (!sec) return;
    {
        uint32_t noc = MEM32(sec + 0x10u);
        for (i = 0; i < N_FADES; i++) {
            Fade *e = &s_fade[i];
            uint32_t occ;
            if (!group_on(e->group)) { e->a = 0.0f; continue; }
            if (e->occ < 0 || (uint32_t)e->occ >= noc) continue;
            occ = sec + MEM32(sec + 0x14u + (uint32_t)e->occ * 4u);
            e->clear = (uint8_t)d2s_occluder_clear(occ, &s_m[s_mgroup[e->group & 7]], (const float (*)[3])fp, use);
            e->a += e->clear ? s_rate : -s_rate;
            if (e->a > 1.0f) e->a = 1.0f;
            if (e->a < e->min) e->a = e->min;
        }
    }
}
/* 4x4 inverse (row vectors), for 0x284E10's inverse view-projection */
static int m_inv(float *o, const float *m)
{
    float inv[16], det;
    int i;
    inv[0] = m[5]*m[10]*m[15]-m[5]*m[11]*m[14]-m[9]*m[6]*m[15]+m[9]*m[7]*m[14]+m[13]*m[6]*m[11]-m[13]*m[7]*m[10];
    inv[4] = -m[4]*m[10]*m[15]+m[4]*m[11]*m[14]+m[8]*m[6]*m[15]-m[8]*m[7]*m[14]-m[12]*m[6]*m[11]+m[12]*m[7]*m[10];
    inv[8] = m[4]*m[9]*m[15]-m[4]*m[11]*m[13]-m[8]*m[5]*m[15]+m[8]*m[7]*m[13]+m[12]*m[5]*m[11]-m[12]*m[7]*m[9];
    inv[12] = -m[4]*m[9]*m[14]+m[4]*m[10]*m[13]+m[8]*m[5]*m[14]-m[8]*m[6]*m[13]-m[12]*m[5]*m[10]+m[12]*m[6]*m[9];
    inv[1] = -m[1]*m[10]*m[15]+m[1]*m[11]*m[14]+m[9]*m[2]*m[15]-m[9]*m[3]*m[14]-m[13]*m[2]*m[11]+m[13]*m[3]*m[10];
    inv[5] = m[0]*m[10]*m[15]-m[0]*m[11]*m[14]-m[8]*m[2]*m[15]+m[8]*m[3]*m[14]+m[12]*m[2]*m[11]-m[12]*m[3]*m[10];
    inv[9] = -m[0]*m[9]*m[15]+m[0]*m[11]*m[13]+m[8]*m[1]*m[15]-m[8]*m[3]*m[13]-m[12]*m[1]*m[11]+m[12]*m[3]*m[9];
    inv[13] = m[0]*m[9]*m[14]-m[0]*m[10]*m[13]-m[8]*m[1]*m[14]+m[8]*m[2]*m[13]+m[12]*m[1]*m[10]-m[12]*m[2]*m[9];
    inv[2] = m[1]*m[6]*m[15]-m[1]*m[7]*m[14]-m[5]*m[2]*m[15]+m[5]*m[3]*m[14]+m[13]*m[2]*m[7]-m[13]*m[3]*m[6];
    inv[6] = -m[0]*m[6]*m[15]+m[0]*m[7]*m[14]+m[4]*m[2]*m[15]-m[4]*m[3]*m[14]-m[12]*m[2]*m[7]+m[12]*m[3]*m[6];
    inv[10] = m[0]*m[5]*m[15]-m[0]*m[7]*m[13]-m[4]*m[1]*m[15]+m[4]*m[3]*m[13]+m[12]*m[1]*m[7]-m[12]*m[3]*m[5];
    inv[14] = -m[0]*m[5]*m[14]+m[0]*m[6]*m[13]+m[4]*m[1]*m[14]-m[4]*m[2]*m[13]-m[12]*m[1]*m[6]+m[12]*m[2]*m[5];
    inv[3] = -m[1]*m[6]*m[11]+m[1]*m[7]*m[10]+m[5]*m[2]*m[11]-m[5]*m[3]*m[10]-m[9]*m[2]*m[7]+m[9]*m[3]*m[6];
    inv[7] = m[0]*m[6]*m[11]-m[0]*m[7]*m[10]-m[4]*m[2]*m[11]+m[4]*m[3]*m[10]+m[8]*m[2]*m[7]-m[8]*m[3]*m[6];
    inv[11] = -m[0]*m[5]*m[11]+m[0]*m[7]*m[9]+m[4]*m[1]*m[11]-m[4]*m[3]*m[9]-m[8]*m[1]*m[7]+m[8]*m[3]*m[5];
    inv[15] = m[0]*m[5]*m[10]-m[0]*m[6]*m[9]-m[4]*m[1]*m[10]+m[4]*m[2]*m[9]+m[8]*m[1]*m[6]-m[8]*m[2]*m[5];
    det = m[0] * inv[0] + m[1] * inv[4] + m[2] * inv[8] + m[3] * inv[12];
    if (det == 0.0f) return 0;
    for (i = 0; i < 16; i++) o[i] = inv[i] / det;
    return 1;
}
static float dot3(const float *a, const float *b) { return a[0] * b[0] + a[1] * b[1] + a[2] * b[2]; }
/* 0x17D380: the point inside the box (x, z open, y in (top - depth, top]) */
static int box_in(const Box *b, const float *p)
{
    return b->lo[0] < p[0] && p[0] < b->hi[0] && b->lo[2] < p[2] && p[2] < b->hi[2] && p[1] <= b->top && b->top - b->depth < p[1];
}
/* 0x1847C0: the 16 boxes: three near-plane corners' lines to each fighter
 * through the box's plane; a crossing inside the box fades it */
static void fades_boxes(int cut)
{
    static const float k_c[3][2] = { { 1.25f, -1.25f }, { -1.25f, -1.25f }, { 1.25f, 1.25f } };
    D2SMat vp, a, b;
    float inv[16], corner[3][3], bone[2][3];
    int shown[2], i, j, f;
    float rate = cut ? 1.0f : 0.1f;
    memcpy(a.m, d2s_view, 64); memcpy(b.m, d2s_proj, 64);
    m_mul(&vp, &a, &b);
    if (!m_inv(inv, vp.m)) return;
    for (j = 0; j < 3; j++) {
        float v[4] = { k_c[j][0], k_c[j][1], 0.0f, 1.0f }, o[4];
        int k;
        for (k = 0; k < 4; k++) o[k] = v[0] * inv[k] + v[1] * inv[4 + k] + v[2] * inv[8 + k] + v[3] * inv[12 + k];
        if (fabsf(o[3]) < 1e-9f) o[3] = 1.0f;
        for (k = 0; k < 3; k++) corner[j][k] = o[k] / o[3];
    }
    for (f = 0; f < 2; f++) { shown[f] = d2s_fighter_shown(f); if (shown[f]) d2s_bone_pos(f, 0, bone[f]); }
    for (i = 0; i < N_BOXES; i++) {
        Box *bx = &s_box[i];
        if (group_on(bx->group)) {
            for (f = 0; f < 2; f++) {
                if (!shown[f]) continue;
                for (j = 0; j < 3; j++) {
                    float d[3], p[3], e[3], g[3], den, t;
                    int k;
                    for (k = 0; k < 3; k++) d[k] = bone[f][k] - corner[j][k];
                    den = dot3(bx->plane, d);
                    if (den == 0.0f) continue;
                    t = -(dot3(bx->plane, corner[j]) + bx->plane[3]) / den;   /* 0x14A9F0 */
                    for (k = 0; k < 3; k++) { p[k] = corner[j][k] + t * d[k]; e[k] = corner[j][k] - p[k]; g[k] = bone[f][k] - p[k]; }
                    if (dot3(e, g) > 0.0f) continue;
                    if ((bx->side & 3) == 1 && dot3(g, bx->plane) < 0.0f) continue;
                    if ((bx->side & 3) == 2 && dot3(g, bx->plane) > 0.0f) continue;
                    if (box_in(bx, p)) bx->a -= rate;
                }
            }
            bx->a += rate;
        }
        if (bx->minmode == 0) bx->a = clampf(bx->a, 0.0f, 1.0f);
        else if (bx->minmode == 1) bx->a = clampf(bx->a, 0.25f, 1.0f);
        bx->a *= i < 4 ? s_side_dim[i] : 1.0f;
    }
}
static void boxes_init(void)   /* 0x17D310 */
{
    int i;
    for (i = 0; i < N_BOXES; i++) {
        uint32_t e = X_BOXES + (uint32_t)i * 0x54u;
        const float *p = (const float *)xa(e, 0x54);
        Box *b = &s_box[i];
        float p1[3], p2[3], p3[3], u[3], v[3], l;
        if (!p) continue;
        b->lo[0] = p[0x24 / 4]; b->hi[0] = p[0x28 / 4]; b->lo[2] = p[0x2C / 4]; b->hi[2] = p[0x30 / 4];
        b->top = p[2]; b->depth = p[0x34 / 4];
        b->side = ((const uint8_t *)p)[0x3C]; b->minmode = ((const uint8_t *)p)[0x3D]; b->group = ((const uint8_t *)p)[0x3E];
        b->a = 1.0f;
        p1[0] = p[1]; p1[1] = p[2]; p1[2] = p[3];
        p2[0] = p[5]; p2[1] = p[6]; p2[2] = p[7];
        p3[0] = p[1]; p3[1] = p[2] - p[0x34 / 4]; p3[2] = p[3];
        u[0] = p2[0] - p1[0]; u[1] = p2[1] - p1[1]; u[2] = p2[2] - p1[2];
        v[0] = p3[0] - p1[0]; v[1] = p3[1] - p1[1]; v[2] = p3[2] - p1[2];
        b->plane[0] = u[1] * v[2] - u[2] * v[1]; b->plane[1] = u[2] * v[0] - u[0] * v[2]; b->plane[2] = u[0] * v[1] - u[1] * v[0];
        l = sqrtf(dot3(b->plane, b->plane));
        if (l > 0.0f) { b->plane[0] /= l; b->plane[1] /= l; b->plane[2] /= l; }
        b->plane[3] = -dot3(p1, b->plane);   /* 0x14BB90 */
    }
}

/* ── fog (0x184500) ───────────────────────────────────────────────────── */
static uint32_t s_fog_a[8], s_fog_b[8], s_fog[8];   /* 0x6F40F8, 0x6F4118 */
static int boom_on(void);
static void fog_step(void)
{
    float f, *o = (float *)s_fog;
    const float *a = (const float *)s_fog_a, *b = (const float *)s_fog_b;
    int k;
    if (s_t2 < 820.0f) memcpy(s_fog, s_fog_a, 32);
    else if (s_t2 >= 1060.0f) memcpy(s_fog, s_fog_b, 32);
    else {
        f = (s_t2 - 820.0f) * 0.004166667f;
        for (k = 1; k < 8; k++) o[k] = (b[k] - a[k]) * f + a[k];
        s_fog[0] = 3;
    }
    if (!boom_on()) return;
    if (s_boom_t >= 0x8D) { f = (float)(s_boom_t - 0x8C) * 0.1f; if (f >= 1.0f) return; }
    else if (s_boom_t >= 0x6A) f = 0.0f;
    else if (s_boom_t >= 0x4C) { f = 1.0f - (float)(s_boom_t - 0x4B) * 0.033333335f; if (f >= 1.0f) return; }
    else return;
    f = 1.0f - f;
    o[2] = (0.0f - o[2]) * f + o[2];
    o[4] = (0.0f - o[4]) * f + o[4];
    o[5] = (xf(0x6F8918u) - o[5]) * f + o[5];
    o[3] = (0.0f - o[3]) * f + o[3];
    o[6] = (xf(0x6F8914u) - o[6]) * f + o[6];
}
const uint32_t *dz_fog(void) { return s_ready && s_inited ? s_fog : NULL; }

/* ── the fighters' lights and the light sets (0x183E30) ──────────────── */
static uint32_t s_fl[88], s_fl_src[2][22];   /* DOA2U's fighter light descs 0xDF4820; 0xE229E0 / 0xE22A38 */
static void damp(float *v, float t, float thr, float d, float mn)   /* Core::Math::Damp 0x2ECE0 */
{
    float diff, st;
    if (d == 0.0f || *v == t) return;
    diff = t - *v;
    if (diff <= thr) {
        if (-thr <= diff) return;
        st = (diff + thr) / d;
        if (st > 0.0f) return;
        if (st < -mn) st = -mn;
    } else {
        st = (diff - thr) / d;
        if (st < 0.0f) return;
        if (st > mn) st = mn;
    }
    *v += st;
}
static void damp_angle(uint32_t *v, uint32_t t, int thr, float d, int mn)   /* DampAngle 0x2ED80 */
{
    int step = (int)((t - *v) & 0xFFFFu), s;
    if (d == 0.0f) return;
    if (step != 0 && thr < step && step < 0x10000 - thr) {
        if (step < 0x8001) { s = (int)((float)(step - thr) / d); if (s < 0) s = 0; if (s > mn) s = mn; *v += (uint32_t)s; }
        else { s = (int)((float)((0x10000 - step) - thr) / d); if (s < 0) s = 0; if (s > mn) s = mn; *v -= (uint32_t)s; }
    }
    *v &= 0xFFFFu;
}
static void damp_set(uint32_t *dst, const uint32_t *src, float rate)   /* 0x17D080 */
{
    static const uint8_t k_f[13] = { 2, 3, 4, 6, 7, 8, 11, 12, 13, 14, 15, 16, 17 };
    int i, k;
    rate /= d2s_fx_time_step();
    for (i = 0; i < 4; i++, dst += 22, src += 22) {
        if (!src[0]) continue;
        for (k = 0; k < 13; k++) damp((float *)&dst[k_f[k]], d2s_u2f(src[k_f[k]]), 0.01f, rate, 1000.0f);
        damp_angle(&dst[9], src[9], 0xF, rate, 0xFFFF);
        damp_angle(&dst[10], src[10], 0xF, rate, 0xFFFF);
    }
}
static const uint32_t *xset(int k) { return (const uint32_t *)xa(X_LIGHTSETS + (uint32_t)k * 0x160u, 0x160); }
static int16_t fixed_atan2(float y, float x) { return (int16_t)(int)(atan2f(y, x) * (32768.0f / 3.14159265f)); }
static const Flare *flare_at(int i)
{
    if (i < 6) return &s_ft[0].e[i];
    if (i < 9) return &s_ft[1].e[i - 6];
    if (i < 13) return &s_ft[3].e[i - 9];
    return &s_ft[2].e[(i - 13) & 7];
}
static void fighter_lights_step(void)
{
    float best[2] = { 1e6f, 100000.0f }, w[3] = { 0, 0, 0 }, dir[3] = { 0, 0, 0 };
    int idx[2] = { -1, -1 }, i, k;
    const uint8_t *src = (const uint8_t *)xa(X_FLSRC, 12u * 12u);
    const D2SStageTables *t = d2s_tables(D2S_DANGERZONE);
    if (!src) return;
    if (t) for (i = 0; i < 4; i++) for (k = 0; k < 20; k++) {
        static const uint8_t k_dw[20] = { 0, 2, 3, 4, 6, 7, 8, 9, 10, 11, 12, 13, 14, 15, 16, 17, 18, 19, 20, 21 };
        s_fl[i * 22 + k_dw[k]] = t->fighter_lights[i * 20 + k];
    }
    for (i = 0; i < 12; i++) {
        const uint8_t *e = src + i * 12;
        const Flare *fl;
        float l;
        if (!group_on(e[2])) continue;
        fl = flare_at(*(const int16_t *)e);
        d2s_w = s_m[e[3] < 10 ? e[3] : 1];
        w_point(fl->pos, w);
        memcpy(dir, fl->dir, 12);
        l = sqrtf(dot3(w, w));
        if (l <= *(const float *)(e + 4) && l < best[0]) {
            if (best[1] <= l) { best[0] = l; idx[0] = i; }
            else { best[0] = best[1]; idx[0] = idx[1]; best[1] = l; idx[1] = i; }
        }
    }
    for (i = 0; i < 2; i++) {
        uint32_t *d = s_fl_src[i];
        if (idx[i] < 0) { d[0] = 0; s_fl[i * 22] = 0; continue; }
        {
            const uint8_t *e = src + idx[i] * 12;
            float l = best[i], v[3], h, kk, s, n[3], yaw;
            if (l <= 1e-6f) { d[0] = 0; s_fl[i * 22] = 0; continue; }
            v[0] = -w[0] / l; v[1] = -w[1] / l; v[2] = -w[2] / l;
            h = sqrtf(v[2] * v[2] + v[0] * v[0]);
            if (dir[2] > 0.0f) yaw = (float)(fixed_atan2(dir[0], dir[2]) + 0x10000);
            else if (dir[2] == 0.0f) yaw = dir[0] > 0.0f ? 0x4000 : 0xC000;
            else yaw = (float)(fixed_atan2(-dir[0], -dir[2]) + 0x8000);
            memcpy(d, s_fl + i * 22, 88);
            d[9] = (uint32_t)(int32_t)fixed_atan2(-v[1], h);
            kk = clampf(1.0f - (l - *(const float *)(e + 8)) / (*(const float *)(e + 4) - *(const float *)(e + 8)), 0.0f, 1.0f);
            d[10] = (uint32_t)(int)yaw;
            n[0] = v[0]; n[1] = 0.0f; n[2] = v[2];
            h = sqrtf(dot3(n, n));
            if (h > 0.0f) { n[0] /= h; n[2] /= h; }
            s = d2s_fx_sin16((int32_t)(dot3(n, dir) * 90.0f * 182.04445f));
            if (s < 0.0f) s = -s;
            s *= kk * 0.5f;
            d[7] = d[6] = d2s_f2u(s);
            d[8] = 0;
            d[0] = 1;
            memcpy(s_fl + i * 22, d, 88);
            for (k = 6; k <= 8; k++) s_fl[i * 22 + k] = d2s_f2u(d2s_u2f(s_fl[i * 22 + k]) * 0.5f);
        }
    }
}
const uint32_t *dz_fighter_lights(int win) { (void)win; return s_ready && s_inited ? s_fl : NULL; }
/* the light sets' blends by the lift's time, and the explosion's darkening */
static void light_sets_step(void)
{
    const uint32_t *src = NULL;
    uint32_t *dst = s_sets;
    int i;
    if (!s_live) return;
    if (s_t2 > 200.0f && s_t2 <= 300.0f) { src = xset(1); if (src) damp_set(s_sets, src, 100.0f); }
    else if (s_t2 > 430.0f && s_t2 <= 530.0f) {
        const uint32_t *s0 = xset(0);
        if (s0) damp_set(s_sets, s0, 64.0f);
        src = xset(4); dst = s_sets + 3 * 88;
        if (src) damp_set(dst, src, 64.0f);
    } else src = xset(0);
    if (s_resync && src) memcpy(dst, src, 88 * 4);
    (void)i;
}
static int boom_on(void) { return s_boom_t >= 0 && s_explo_t >= 0; }
static void darken_step(void)
{
    int i;
    if (s_boom_t != 0 && s_explo_t >= 0) {
        float f = s_boom_t < 0x88 ? (s_boom_t < 0x79 ? 1.0f : 0.0f) : (float)(s_boom_t - 0x87) * 0.06666667f;
        s_glow_a = s_scen_a = f;
        for (i = 0; i < 4; i++) s_side_dim[i] = (i == s_boom_side || i == s_boom_side2) ? 1.0f : f;
        return;
    }
    s_scen_a = 1.0f; s_glow_a = 1.0f;
    for (i = 0; i < 4; i++) s_side_dim[i] = 1.0f;
}

/* ── the explosions (0x17FD00, 0x188D90; particles 0x180600-0x182070) ──── */
/* DOA3's danger walls do the gameplay; this is DOA2U's show: the panel
 * nearest the fighter thrown into the wall (WallSplatState 4 or a slam into
 * it) blows up. Random numbers: d2s_fx_rand (the stage engines' own
 * generator, not the fight's). */
static float s_rnd[1024];        /* 0xE22638: Random() / 32768 */
static float r01(void) { return (float)d2s_fx_rand() * 3.0517578e-05f; }
static float s_drift[3];         /* 0xE22094: the wind's push on the smoke */
static int s_hit_fighter = -1;   /* 0xE220C0 */
static float s_hit_bone[3];      /* 0xE220B0 */
static int s_trig = -1;          /* the panel triggered this frame (the replay's +0x60) */
typedef struct { float pos[3], vel[3]; uint32_t ang, rot; float scale, a; int16_t life, age; } Puff;      /* +0x00, 0x30 x 8 */
typedef struct { float pos[3]; uint32_t ang; float scale, grow, a; int16_t age, life; } Ring;              /* +0x19C, 0x24 x 8 */
typedef struct { float pos[3]; uint32_t ang; float scale, grow, a; int16_t kind, age, life; } Smoke;        /* +0x2BC, 0x28 x 10 */
typedef struct { float pos[3], vel[3], size, a; int16_t age, life; } Spark;                                /* +0x44C, 0x24 x 250 */
typedef struct { float pos[3], vel[3]; uint32_t ay, az, sy, sz; float scale; int16_t t, kind; } Chunk;     /* 0xE21730, 0x3C x 20 */
typedef struct { float p0[3], p1[3], vel[3], len, a, rate; int n; } Streak;                                /* 0xE22100, 0x34 x 7 */
static Puff s_puff[8];
static Ring s_ring_fx[8];
static Smoke s_smoke[10];
static Spark s_spark[250];
static int s_nspark = 250;       /* 0x6F85C0 */
static Chunk s_chunk[20];
static Streak s_streak[7];
static struct { float scale, a; int16_t life, age; } s_flash;   /* +0x190 */
static float s_ex_pos[3], s_ex_off[3];   /* +0x4A9C, +0x4AAC (0.75 toward the eye) */
static int s_ex_side;            /* +0x4AC4 */
static int s_ex_panel = -1;      /* the panel the explosion is at (its position and side) */
static uint16_t s_ex_seed;       /* the explosion's random numbers: each of its frames re-seeds
                                  * d2s_fx_rand from this and the frame (DOA2U draws Core::Math::
                                  * Random unseeded), so the KO replay rebuilds the same pieces */
static uint32_t s_points;        /* 0xE2268C: the sparks' point buffer (guest) */

static void particles_clear(void)
{
    int i;
    for (i = 0; i < 8; i++) { s_puff[i].life = -1; s_ring_fx[i].age = -1; }
    s_flash.life = -1;
    for (i = 0; i < 10; i++) s_smoke[i].age = -1;
    s_nspark = 0xFA;
    for (i = 0; i < 250; i++) s_spark[i].age = -1;
}
static void explosions_reset(void)   /* 0x188C60 */
{
    int i;
    s_explo_t = -1; s_ex_side = -1;
    particles_clear();
    for (i = 0; i < 20; i++) s_chunk[i].t = 0;
    for (i = 0; i < 7; i++) s_streak[i].n = 0;   /* 0x181CC0 */
    d2s_fx_render_flags(d2s_obj_at(0x102), 1, 0);
}
static void puff_spawn(const float *p)   /* 0x180CA0 */
{
    int i, n = (int)xu(0x6F865Cu), k;
    Puff *e;
    for (i = 0; i < 8 && s_puff[i].life >= 0; i++) {}
    if (i > 7 || n <= 0) return;
    e = &s_puff[i];
    k = i % n;
    {
        uint32_t a = xu(0x6F8624u + (uint32_t)k * 8u), a2 = xu(0x6F8628u + (uint32_t)k * 8u);
        e->pos[0] = d2s_fx_cos16((int32_t)a) * xf(0x6F85D0u + (uint32_t)k * 12u) * 0.5f + p[0];
        e->pos[1] = d2s_fx_cos16((int32_t)a2) * xf(0x6F85D4u + (uint32_t)k * 12u) * 0.5f + p[1] - 0.5f;
        e->pos[2] = d2s_fx_sin16((int32_t)a) * xf(0x6F85D8u + (uint32_t)k * 12u) * 0.5f + p[2];
    }
    e->vel[0] = e->vel[1] = e->vel[2] = 0.0f;
    switch (s_ex_side) {
    case 0: e->vel[2] = (float)d2s_fx_rand() * 3.0517578e-05f * 0.005f; break;
    case 1: e->vel[2] = (float)d2s_fx_rand() * 3.0517578e-05f * -0.005f; break;
    case 2: e->vel[0] = (float)d2s_fx_rand() * 3.0517578e-05f * -0.005f; break;
    case 3: e->vel[0] = (float)d2s_fx_rand() * 3.0517578e-05f * 0.005f; break;
    }
    e->ang = (d2s_fx_rand() & 0x7FFFu) << 1;
    e->scale = 0.25f; e->a = 1.0f; e->age = 0;
    e->life = (int16_t)(d2s_fx_rand() % 0x14u + 0x28u);
}
static void ring_spawn(const float *p)   /* 0x1810E0: every free ring */
{
    int i, n = (int)xu(0x6F8684u);
    for (i = 0; i < 8; i++) {
        Ring *e = &s_ring_fx[i];
        if (e->age >= 0) continue;
        memcpy(e->pos, p, 12);
        e->ang = xu(0x6F8660u + (uint32_t)(n > 0 ? i % n : 0) * 4u) & 0xFFFFu;
        e->scale = 1.5f;
        e->grow = (r01() - 0.5f) * 0.5f + 4.0f;
        e->a = 1.0f; e->age = 0;
        e->life = (int16_t)(d2s_fx_rand() % 0xFu + 0x1Eu);
    }
}
static void smoke_spawn(const float *p, int kind)   /* 0x1813A0: every free cloud */
{
    int i, n = (int)xu(0x6F86D0u);
    for (i = 0; i < 10; i++) {
        Smoke *e = &s_smoke[i];
        int k;
        uint32_t a;
        if (e->age >= 0) continue;
        k = n > 0 ? i % n : 0;
        a = xu(0x6F86D4u + (uint32_t)k * 4u);
        e->pos[0] = d2s_fx_cos16((int32_t)a) * xf(0x6F8688u + (uint32_t)k * 12u) + p[0];
        e->pos[1] = (xf(0x6F868Cu + (uint32_t)k * 12u) + 1.0f) * 0.5f;
        e->pos[2] = d2s_fx_sin16((int32_t)a) * xf(0x6F8690u + (uint32_t)k * 12u) + p[2];
        e->ang = (d2s_fx_rand() & 0x7FFFu) << 1;
        e->scale = 1.0f;
        e->grow = (r01() - 0.5f) * 0.25f + 1.5f;
        e->a = 0.0f; e->kind = (int16_t)kind; e->age = 0;
        e->life = (int16_t)(d2s_fx_rand() % 0xFu + 0x78u);
    }
}
static void sparks_spawn(const float *p, int half)   /* 0x181750 */
{
    int i = s_nspark * half / 2, end = (half + 1) * s_nspark / 2;
    float k = xf(0x6F88F0u);
    for (; i < end && i < 250; i++) {
        Spark *e = &s_spark[i];
        int r = (int)(d2s_fx_rand() % 0x3FCu);
        uint32_t a = (d2s_fx_rand() & 0x7FFFu) << 1;
        memcpy(e->pos, p, 12);
        e->vel[0] = d2s_fx_cos16((int32_t)a) * s_rnd[r] * k;
        e->vel[1] = d2s_fx_cos16((int32_t)((d2s_fx_rand() & 0x7FFFu) << 1)) * s_rnd[r + 1] * 0.15f;
        e->vel[2] = d2s_fx_sin16((int32_t)a) * s_rnd[r + 2] * k;
        e->size = s_rnd[r + 3] * 3.5f + 0.5f;
        e->a = 1.0f; e->age = 0;
        e->life = (int16_t)(d2s_fx_rand() % 0x4Bu + 0xFu);
    }
}
static void chunks_spawn(const float *p, int side)   /* 0x181890 */
{
    int i;
    for (i = 0; i < 20; i++) {
        Chunk *e = &s_chunk[i];
        e->pos[0] = (r01() - 0.5f) * 0.2f + p[0];
        e->pos[1] = (r01() - 0.5f) * 1.5f + p[1];
        e->pos[2] = (r01() - 0.5f) * 0.2f + p[2];
        e->scale = (r01() + 1.0f) * 0.5f;
        switch (side) {
        case 0: e->vel[0] = (r01() - 0.5f) * 0.3f; e->vel[1] = (r01() - 0.5f) * 0.3f; e->vel[2] = r01() * 0.2f + 0.1f; break;
        case 1: e->vel[0] = (r01() - 0.5f) * 0.3f; e->vel[1] = (r01() - 0.5f) * 0.3f; e->vel[2] = -0.1f - r01() * 0.2f; break;
        case 2: e->vel[0] = -0.1f - r01() * 0.2f; e->vel[1] = (r01() - 0.5f) * 0.3f; e->vel[2] = (r01() - 0.5f) * 0.3f; break;
        case 3: e->vel[0] = r01() * 0.2f + 0.1f; e->vel[1] = (r01() - 0.5f) * 0.3f; e->vel[2] = (r01() - 0.5f) * 0.3f; break;
        }
        e->ay = d2s_fx_rand(); e->az = d2s_fx_rand();
        e->sy = d2s_fx_rand() % 0x1FFu;
        e->sz = d2s_fx_rand() % 0x1FFu;
        e->t = (int16_t)(d2s_fx_rand() % 0x1Eu + 0x28u);
        e->kind = (int16_t)(d2s_fx_rand() % 3u);
    }
}
static void streaks_spawn(const float *p, int side)   /* 0x181D00 */
{
    int i;
    for (i = 0; i < 7; i++) {
        Streak *e = &s_streak[i];
        float c, f;
        switch (side) {
        case 0: case 1:
            c = (r01() - 0.5f) * 2.0f; f = (r01() - 0.5f) * 1.5f;
            e->p0[0] = c * 0.2f + p[0]; e->p0[1] = f * (side ? 0.7f : 0.35f) + p[1]; e->p0[2] = p[2];
            e->p1[0] = p[0] + c; e->p1[1] = p[1] + f; e->p1[2] = p[2] + (side ? -1.0f : 1.0f);
            e->vel[0] = c * 0.03f; e->vel[1] = f * 0.03f; e->vel[2] = 0.0f;
            break;
        case 2: case 3:
            c = (r01() - 0.5f) * 1.5f; f = (r01() - 0.5f) * 2.0f;
            e->p0[0] = p[0]; e->p0[1] = c * 0.7f + p[1]; e->p0[2] = f * 0.2f + p[2];
            e->p1[0] = p[0] + (side == 2 ? -1.0f : 1.0f); e->p1[1] = p[1] + c; e->p1[2] = f + p[2];
            e->vel[0] = 0.0f; e->vel[1] = c * 0.03f; e->vel[2] = f * 0.03f;
            break;
        default: break;
        }
        e->len = r01() * 0.5f;
        e->a = 0.5f;
        e->rate = r01() * 0.01f + 0.0075f;
        e->n = 75;
    }
}
/* 0x1806E0 / 0x180F00 / 0x1811B0 / 0x1814E0 */
static void particles_step(void)
{
    int i;
    for (i = 0; i < 8; i++) {
        Puff *e = &s_puff[i];
        float t;
        uint32_t a;
        if (e->life < 0) continue;
        e->pos[0] += e->vel[0]; e->pos[1] += e->vel[1]; e->pos[2] += e->vel[2];
        t = (float)e->age / (float)e->life;
        a = (uint32_t)(int)(t * 90.0f * 182.04445f);
        e->rot += 0x30;
        e->scale = d2s_fx_sin16((int32_t)a) * 1.75f + 0.25f;
        e->a = d2s_fx_cos16((int32_t)a);
        if (e->age < 3) e->a = (float)e->age * e->a * 0.33333334f;
        if (e->life < ++e->age) e->life = -1;
    }
    if (s_flash.life >= 0) {
        float t = (float)s_flash.age / (float)s_flash.life;
        if (s_flash.life < ++s_flash.age) { s_flash.a = 0.0f; s_flash.life = -1; }
        else {
            s_flash.a = d2s_fx_cos16((int32_t)(t * 90.0f * 182.04445f));
            s_flash.a += d2s_fx_sin16((int32_t)((uint32_t)(int)(t * 720.0f * 182.04445f) & 0xFFFFu)) * 0.1f;
            s_flash.scale = (d2s_fx_cos16((int32_t)((t * 30.0f - 15.0f) * 182.04445f)) + 0.5f) * 3.0f;
        }
    }
    for (i = 0; i < 8; i++) {
        Ring *e = &s_ring_fx[i];
        float t;
        if (e->age < 0) continue;
        t = (float)e->age / (float)e->life;
        if (e->life < ++e->age) { e->age = -1; continue; }
        e->a = 1.0f - (t >= 0.5f ? (t - 0.5f) * 2.0f : 0.0f);
        e->scale = d2s_fx_sin16((int32_t)(t * 90.0f * 182.04445f)) * e->grow + 1.5f;
    }
    for (i = 0; i < 10; i++) {
        Smoke *e = &s_smoke[i];
        float t;
        if (e->age < 0) continue;
        e->pos[0] += s_drift[0]; e->pos[1] += s_drift[1] + 0.0015f; e->pos[2] += s_drift[2];
        t = (float)e->age / (float)e->life;
        if (e->life < ++e->age) e->age = -1;
        e->scale = e->grow * t + 1.0f;
        e->ang += 0x20;
        e->a = d2s_fx_sin16((int32_t)(sqrtf(t) * 180.0f * 182.04445f));
    }
    s_nspark = 0xFA;
    for (i = 0; i < s_nspark && i < 250; i++) {
        Spark *e = &s_spark[i];
        float d = xf(0x6F88ECu);
        if (e->age < 0) continue;
        e->pos[0] += e->vel[0]; e->pos[1] += e->vel[1]; e->pos[2] += e->vel[2];
        e->vel[0] *= d; e->vel[1] *= d; e->vel[2] *= d;
        e->a = s_rnd[d2s_fx_rand() & 0x3FFu] * 0.75f + 0.25f;
        if (e->life < ++e->age) e->age = -1;
    }
}
static void explosion_frame(void)   /* 0x188D90's particle half */
{
    int t = s_explo_t, k = -1;
    if (!s_live || t < 0) return;
    d2s_fx_srand((uint32_t)s_ex_seed * 0x10001u + (uint32_t)t * 0x9E3779B9u);   /* this and particles_step's draws */
    if (t < 8 && d2s_fx_rand() % 3u == 0) puff_spawn(s_ex_pos);
    if (t < 10 && d2s_fx_rand() % 3u == 0) ring_spawn(s_ex_pos);
    switch (t) { case 3: case 10: k = 0; break; case 0xD: case 0x14: k = 1; break; case 0x17: case 0x1E: k = 2; break; }
    if (k >= 0) smoke_spawn(s_ex_pos, k);
    if (t == 0) {
        chunks_spawn(s_ex_pos, s_ex_side);
        s_flash.age = 0; s_flash.life = (int16_t)(d2s_fx_rand() % 5u + 0x1Eu);   /* 0x180EA0 */
        sparks_spawn(s_ex_pos, 0);
    }
    if (t == 10) sparks_spawn(s_ex_pos, 1);
    if (t == 7) streaks_spawn(s_ex_pos, s_ex_side);
    if (++s_explo_t > 0x96) { s_explo_t = -1; particles_clear(); }
}
/* 0x17FD00: the trigger (fight frames) */
static void explosion_trigger(void)
{
    int f, side = 0, idx = 2, i;
    float p[3], best = 10000.0f;
    if (!d2s_live_fight()) return;
    for (f = 0; f < 2; f++) {
        uint32_t pl = D2S_PLAYERS + (uint32_t)f * 0x68u;
        if (MEM8(pl + 0x40) == 4 || MEM8(pl + 0x62) == 2) break;
    }
    if (f == 2) return;
    {
        uint32_t pl = D2S_PLAYERS + (uint32_t)f * 0x68u;
        p[0] = MEMF(pl + 4); p[1] = MEMF(pl + 8); p[2] = MEMF(pl + 0xC);
        d2s_bone_pos(f, 0, s_hit_bone);
        s_hit_bone[1] = 1.7f;
        s_hit_fighter = f;
    }
    for (i = 0; i < 4; i++) {
        const float *q = s_pan[i * 5 + 2].pos;
        float d = (p[0] - q[0]) * (p[0] - q[0]) + (p[1] - q[1]) * (p[1] - q[1]) + (p[2] - q[2]) * (p[2] - q[2]);
        if (d < best) { best = d; side = i; }
    }
    for (i = 0; i < 5; i++) {
        const float *q = s_pan[side * 5 + i].pos;
        float d;
        if (i == 2) continue;
        d = (p[0] - q[0]) * (p[0] - q[0]) + (p[1] - q[1]) * (p[1] - q[1]) + (p[2] - q[2]) * (p[2] - q[2]);
        if (d < best) { best = d; idx = i; }
    }
    if (s_pan[side * 5 + idx].state == 0) { s_pan[side * 5 + idx].state = 1; s_trig = side * 5 + idx; }
}
/* the explosion at panel i: its position, side and random numbers (the
 * seed from the panel and the frame, so a replay of the frame gets it too) */
static void explo_at(int i, uint16_t seed)
{
    memcpy(s_ex_pos, s_pan[i].pos, 12);
    s_ex_side = s_pan[i].tmpl & 3;
    s_ex_panel = i;
    s_ex_seed = seed;
}
static uint16_t explo_seed(int i) { return (uint16_t)((uint32_t)i * 0x9E37u ^ (uint32_t)s_frame * 0x2545u ^ (uint32_t)s_cycle * 0x6F4Bu); }
/* 0x188D90: the panels' states and the darkening. In the KO replay this
 * runs from the played record's start-of-frame state (rp_apply), so it
 * steps as in the fight: DOA2U's replay leaves 0xE220D4 and the timer's
 * count to the live frames and reads +0x4A / +0x5F back each frame, the
 * same values one frame apart. */
static void explosions_step(void)
{
    int i;
    for (i = 0; i < N_PANELS; i++) {
        Panel *q = &s_pan[i];
        if (q->state == 1) {
            q->timer = 90; q->state = 3;
            s_boom_side2 = q->side;
            s_boom_t = 150;
            d2s_danger_ko();   /* 0x188E8E */
            d2s_se_move(0x3E, q->pos);
            d2s_se_trigger(0x3E, q->pos);
        } else if (q->state == 3 && s_live) {
            --q->timer;
            if (q->timer > 0x3C) d2s_danger_ko();   /* 0x188E5A */
            if (q->timer == 0) { q->state = 4; s_hit_fighter = -1; if (s_explo_t >= 0) continue; }
            else if (q->timer < 0x58 && s_explo_t >= 0) continue;
            explo_at(i, explo_seed(i));
            s_explo_t = 0;
            q->broken = 1;
        } else if (q->state == 3 && q->timer > 0x3C) {
            d2s_danger_ko();   /* frozen: no count, the flag still up */
        }
    }
    if (s_live && s_boom_t != 0) {
        s_boom_side = s_boom_t < 0x6F ? -1 : s_boom_side2;
        if (--s_boom_t == 0x5A) s_boom_side = -1;
    }
    explosion_frame();
}
static void panels_reset(void)   /* 0x17FA30's panel half */
{
    int i;
    s_boom_side = -1;
    for (i = 0; i < N_PANELS; i++) {
        const PanelT *t = &s_pt[i];
        Panel *q = &s_pan[i];
        float kx = t->side > 1 ? 0.95f : 1.0f, kz = t->side > 1 ? 1.0f : 0.95f;
        q->pos[0] = t->pos[0] * kx; q->pos[1] = t->pos[1]; q->pos[2] = kz * t->pos[2]; q->pos[3] = 1.0f;
        q->timer = 0; q->broken = 0; q->side = (uint8_t)(i / 5); q->tmpl = t->side; q->state = 0;
    }
}

/* the explosion's draws (0x1891C0, DOA2U's extra effect 5: after the scene) */
/* the chunks' and streaks' moves (0x181B60 / 0x182070 move them as they
 * draw them; apart here so a replay's rebuild can run them undrawn). A
 * streak's last frame (alpha at 0 by then) is not drawn. */
static void debris_step(void)
{
    int i;
    for (i = 0; i < 20; i++) {
        Chunk *e = &s_chunk[i];
        if (!e->t) continue;
        if (e->t < 0x32) {
            e->pos[0] += e->vel[0]; e->pos[1] += e->vel[1]; e->pos[2] += e->vel[2];
            e->vel[1] -= 0.01f;
            if (s_ex_side < 2) e->vel[2] *= 0.8f; else e->vel[0] *= 0.8f;
            e->ay += e->sy; e->az += e->sz;
        }
        e->t--;
    }
    for (i = 0; i < 7; i++) {
        Streak *e = &s_streak[i];
        if (!e->n) continue;
        e->p1[0] += e->vel[0]; e->p1[1] += e->vel[1]; e->p1[2] += e->vel[2];
        e->len += 0.5f;
        if (e->len > 2.0f) { e->len = 2.0f; if (e->a > 0.0f) e->a -= e->rate; }
        e->n--;
    }
}
static void billboard(D2SMat *b) { w_ident(); d2s_w_rot_y(d2s_yaw); d2s_w_rot_x((uint32_t)(-(int32_t)d2s_pitch)); *b = d2s_w; }
static void explosion_draw(void)
{
    D2SMat bb;
    int i;
    float d[3], l;
    if (s_explo_t < 0) return;
    d[0] = d2s_eye[0] - s_ex_pos[0]; d[1] = d2s_eye[1] - s_ex_pos[1]; d[2] = d2s_eye[2] - s_ex_pos[2];
    l = sqrtf(dot3(d, d));
    for (i = 0; i < 3; i++) s_ex_off[i] = l > 0.0f ? d[i] / l * 0.75f : 0.0f;
    if (s_live) debris_step();
    /* 0x181B60: the chunks */
    for (i = 0; i < 20; i++) {
        Chunk *e = &s_chunk[i];
        if (e->t && e->t < 0x32) {
            d2s_w = s_ring;
            d2s_w_translate(e->pos[0], e->pos[1], e->pos[2]);
            d2s_w_rot_y(e->ay); d2s_w_rot_z(e->az);
            d2s_w_scale3(e->scale, e->scale, 1.0f);
            d2s_draw_opaque(xh(0x6F8708u + (uint32_t)(e->kind % 3) * 2u));
        }
    }
    /* 0x182070: the streaks */
    blend_add();
    for (i = 0; i < 7; i++) {
        Streak *e = &s_streak[i];
        float v[3], u[3], s[3], n;
        D2SMat m;
        if (!e->n) continue;
        v[0] = d2s_eye[0] - e->p0[0]; v[1] = d2s_eye[1] - e->p0[1]; v[2] = d2s_eye[2] - e->p0[2];
        u[0] = e->p1[0] - e->p0[0]; u[1] = e->p1[1] - e->p0[1]; u[2] = e->p1[2] - e->p0[2];
        s[0] = v[1] * u[2] - v[2] * u[1]; s[1] = v[2] * u[0] - v[0] * u[2]; s[2] = v[0] * u[1] - v[1] * u[0];
        n = sqrtf(dot3(s, s)); if (n > 0.0f) { s[0] /= n; s[1] /= n; s[2] /= n; }
        n = sqrtf(dot3(u, u)); if (n > 0.0f) { u[0] /= n; u[1] /= n; u[2] /= n; }
        m_ident(&m);
        m.m[0] = s[0]; m.m[1] = s[1]; m.m[2] = s[2];
        m.m[8] = u[0]; m.m[9] = u[1]; m.m[10] = u[2];
        d2s_w = s_ring;
        d2s_w_translate(e->p0[0], e->p0[1], e->p0[2]);
        w_mul(&m);
        d2s_w_scale3(e->a * 0.1f, 1.0f, e->len);
        put_add(0x102, e->a);
    }
    blend_norm();
    /* 0x1815D0: the sparks, point sprites (stage textures 55 normal, 56 additive) */
    if (s_points) {
        uint32_t n = 0;
        for (i = 0; i < s_nspark && i < 250; i++) {
            Spark *e = &s_spark[i];
            uint32_t o = s_points + n * 16u;
            if (e->age < 0) continue;
            MEMF(o) = e->pos[0]; MEMF(o + 4) = e->pos[1] + 1.0f; MEMF(o + 8) = e->pos[2];
            MEM32(o + 12) = 0x00FFFFFFu | ((uint32_t)(int)((1.0f - (float)e->age / (float)e->life) * e->a * 255.0f) << 24);
            n++;
        }
        if (n) {
            const float *pp = (const float *)xa(0x6F86ECu, 28);
            D2SPoints pt;
            if (pp) {
                pt.size = pp[0]; pt.min = pp[1]; pt.max = pp[2]; pt.a = pp[3]; pt.b = pp[4]; pt.c = pp[5];
                pt.tex_colour = ((const uint8_t *)pp)[24];
                pt.src = 0x302; pt.dst = 0x303;
                d2s_w = s_ring;
                d2s_points_begin(&pt);
                d2s_points_draw(d2s_tex_at(55), s_points, n);
                d2s_points_end();
                pt.dst = 1;
                d2s_points_begin(&pt);
                d2s_points_draw(d2s_tex_at(56), s_points, n);
                d2s_points_end();
            }
        }
    }
    billboard(&bb);
    /* 0x1808D0: the smoke puffs (0xFA, then 0xF9 additive) */
    for (i = 0; i < 8; i++) {
        Puff *e = &s_puff[i];
        D2SMat l;
        float a;
        if (e->life < 0) continue;
        d2s_w = s_ring;
        d2s_w_translate(e->pos[0], e->pos[1], e->pos[2]);
        d2s_w_translate(s_ex_off[0], s_ex_off[1], s_ex_off[2]);
        w_mul(&bb);
        d2s_w_rot_z(e->rot + e->ang);
        l = d2s_w;
        d2s_w_scale3(e->scale, e->scale, 1.0f);
        a = i < 1 ? e->a : e->a * box_a(s_boom_side);
        d2s_draw_alpha(0xFA, a);
        blend_add();
        d2s_w = l;
        d2s_w_scale3(e->scale * 0.9f, e->scale * 0.9f, 1.0f);
        put_add(0xF9, a);
        blend_norm();
    }
    /* 0x180FC0: the shock rings */
    blend_add();
    for (i = 0; i < 8; i++) {
        Ring *e = &s_ring_fx[i];
        if (e->age < 0) continue;
        d2s_w = s_ring;
        d2s_w_translate(e->pos[0], e->pos[1], e->pos[2]);
        d2s_w_translate(s_ex_off[0], s_ex_off[1], s_ex_off[2]);
        w_mul(&bb);
        d2s_w_rot_z(e->ang);
        d2s_w_scale3(e->scale * 0.5f, e->scale, 1.0f);
        put_add(0xFB, e->a);
    }
    blend_norm();
    /* 0x1812A0: the debris smoke */
    for (i = 0; i < 10; i++) {
        Smoke *e = &s_smoke[i];
        if (e->age < 0) continue;
        d2s_w = s_ring;
        d2s_w_translate(e->pos[0], e->pos[1], e->pos[2]);
        d2s_w_translate(s_ex_off[0], s_ex_off[1], s_ex_off[2]);
        w_mul(&bb);
        d2s_w_rot_z(e->ang);
        d2s_w_scale3(e->scale, e->scale, 1.0f);
        d2s_draw_alpha(xh(0x6F85C4u + (uint32_t)(e->kind % 3) * 2u), e->a);
    }
    /* 0x180AB0: the flash, just in front of the eye */
    if (s_flash.life >= 0) {
        float v[3], s, n;
        v[0] = s_ex_pos[0] - d2s_eye[0]; v[1] = s_ex_pos[1] - d2s_eye[1] + 1.0f; v[2] = s_ex_pos[2] - d2s_eye[2];
        n = sqrtf(dot3(v, v));
        if (n > 0.0f) { v[0] = v[0] / n * 0.35f; v[1] = v[1] / n * 0.35f; v[2] = v[2] / n * 0.35f; }
        s = 1.0f / sqrtf(1.0f + d2s_proj[5] * d2s_proj[5]);   /* sin(fov / 2) */
        billboard(&bb);
        d2s_w_scale3(s, s, 1.0f);
        bb = d2s_w;
        w_ident();
        d2s_w_translate(d2s_eye[0], d2s_eye[1], d2s_eye[2]);
        d2s_w_translate(v[0], v[1], v[2]);
        w_mul(&bb);
        d2s_w_scale3(xf(0x6F88E8u) + s_flash.scale, xf(0x6F88E8u) + s_flash.scale, 1.0f);
        blend_add();
        put_add(0xFF, s_flash.a);
        blend_norm();
    }
}

/* ── stage SEs (0x183830; the emitter calls) ──────────────────────────── */
/* DOA2U's StopStageSE(1, emitter) and the 0x26A800 volume ramps act on
 * emitters; the core's calls take records: an emitter's records are those
 * whose scripts select it (opcodes 9 / 10, as d2s.c's se_rec_em).
 * TODO d2s_fx: move to shared (d2s_se_em_stop) */
#define X_SE_STAGE_ROWS 0x7AD248u
#define X_SE_REC_FIRST  0x7AD138u
#define X_SE_SCRIPTS    0x79A658u
#define DOA2U_ID        9u
static uint32_t s_se_r0, s_se_n;
static uint64_t s_em_recs[0x60];
static void se_map(void)
{
    const int32_t *row = (const int32_t *)xa(X_SE_STAGE_ROWS + DOA2U_ID * 12u, 12);
    uint32_t r, r1;
    if (!row || row[0] < 0) return;
    s_se_r0 = xu(X_SE_REC_FIRST + (uint32_t)row[1] * 4u);
    r1 = xu(X_SE_REC_FIRST + (uint32_t)row[1] * 4u + 4u);
    if (r1 <= s_se_r0 || r1 - s_se_r0 > 64u) return;
    s_se_n = r1 - s_se_r0;
    for (r = 0; r < s_se_n; r++) {
        uint32_t va = xu(X_SE_SCRIPTS + (s_se_r0 + r) * 4u), n = 0;
        while (va && n < 256u) {
            uint32_t w = xu(va + n * 4u), op = w & 0xFFFFu, len = w >> 16, em = 0xFFFFFFFFu;
            if (op >= 0x16u || !len) break;
            if (op == 9u) em = xu(va + n * 4u + 4u);
            else if (op == 10u) em = xu(va + n * 4u + 8u);
            if (em < 0x60u) s_em_recs[em] |= 1ull << r;
            n += len;
        }
    }
}
static void em_stop(uint32_t em, int frames)
{
    uint32_t k;
    if (em >= 0x60u) return;
    for (k = 0; k < s_se_n; k++) if ((s_em_recs[em] >> k) & 1u) d2s_se_fade_stop(s_se_r0 + k, frames);
}
/* 0x183830: on a re-sync every emitter of the stage stops, the ambience
 * records restart and the descent's long sounds come back where the clock
 * is. (DOA2U's Story-intro and Team-battle exceptions and the training
 * ambience 0x401A are not kept: DOA3 runs its own intros.) */
static void stage_se(void)
{
    static const uint8_t k_restart[] = { 0x2B, 0x2C, 0x2D, 0x2E, 0x3B, 0x41 };
    int f = s_frame - 0x14A;
    uint32_t e;
    unsigned i;
    if (!s_resync || d2s_replay()) return;
    for (e = 0x29; e <= 0x56; e++) if (e != 0x2E && e != 0x30 && e != 0x32 && e != 0x34) em_stop(e, 0);
    for (i = 0; i < sizeof k_restart; i++) d2s_se_restart(k_restart[i]);
    if (f > 0x296 && f < 0x347) d2s_se_trigger(0x38, NULL);
    if (f > 0x54F) d2s_se_trigger(0x3D, NULL);
}

/* ── the wind (0x1822B0): the smoke's drift and the wind block by the lift's phase */
static int s_wind_id = -1;   /* 0x6F878C */
static void wind_step(void)
{
    int id;
    switch (s_phase) {
    case 1: s_drift[2] = 0.0f; if (s_t2 >= 60.0f) { id = 1; s_drift[1] = 0.0025f; } else { id = 0; s_drift[1] = 0.0f; } break;
    case 2: s_drift[1] = 0.01f; id = 2; s_drift[2] = 0.0f; break;
    case 3:
        if (s_t2 < 500.0f) { s_drift[1] = 0.005f; id = 3; }
        if (s_t2 >= 750.0f) { s_drift[1] = 0.0025f; id = 5; s_drift[2] = -0.0025f; }
        else { id = 4; s_drift[1] = 0.0f; s_drift[2] = 0.0f; }   /* DOA2U's second test overrides the first */
        break;
    case 4: case 5: case 6: case 7: s_drift[1] = 0.005f; id = 6; s_drift[2] = -0.005f; break;
    default: return;
    }
    s_drift[0] = 0.0f;
    if (id == s_wind_id && d2s_fx_wind_mine(9)) return;
    s_wind_id = id;
    /* LoadWindBlock: 0 / 4 none; 1 / 3 0x6F8724 and 5 0x6F8758 with dwords
     * 0 and 2 changed (0 / 0.0075): the engine takes DOA2.xbe blocks only,
     * so those use the block as it is */
    switch (id) {
    case 0: case 4: d2s_fx_wind_set_block(0); break;
    case 1: case 2: case 3: d2s_fx_wind_set_block(0x6F8724u); break;
    default: d2s_fx_wind_set_block(0x6F8758u); break;
    }
}

/* ── the warning lights (0x1865B0, 0x186A40, 0x1867D0) ────────────────── */
/* each side's panels light at its frame (535 / 485 / 460 / 510): 60 frames
 * fading in (state 2), then a 150-frame pulse (state 3, lit) */
static const float k_warn_at[4] = { 535.0f, 485.0f, 460.0f, 510.0f };
static void warn_side(int side, float t)
{
    int8_t st = 2;
    int i;
    if (t >= 60.0f) { st = 3; for (t -= 60.0f; t >= 150.0f; t -= 150.0f) {} }
    for (i = 0; i < N_PANELS; i++) if (s_pt[i].side == side) { s_pt[i].timer = t; s_pt[i].state = st; }
}
static void warn_reset(void)   /* 0x1865B0 */
{
    int i, s;
    for (i = 0; i < N_PANELS; i++) { s_pt[i].timer = s_clock; s_pt[i].a = 0.0f; s_pt[i].state = 1; s_pt[i].lit = 0; }
    for (s = 0; s < 4; s++) if (s_frame >= (int)k_warn_at[s]) warn_side(s, s_clock - k_warn_at[s]);
}
static void warn_step(void)    /* 0x186A40 */
{
    int i, s, hold = s_rp_back;   /* DOA2U: no new side lit while the replay goes backwards (0x8A7ED4) */
    float dt = d2s_fx_time_step();
    if (!s_live) return;
    if (s_resync)
        for (s = 0; s < 4; s++) {
            float t = s_clock - k_warn_at[s];
            if (s_frame >= (int)k_warn_at[s]) { warn_side(s, t); continue; }
            for (; t >= 150.0f; t -= 150.0f) {}
            for (i = 0; i < N_PANELS; i++) if (s_pt[i].side == s) { s_pt[i].timer = t; s_pt[i].state = 0; }
        }
    for (i = 0; i < N_PANELS; i++) {
        PanelT *p = &s_pt[i];
        int side = p->side & 3, again = 0;
        float t;
    redo:
        switch (p->state) {
        case 0:
            p->a = 0.0f;
            t = (float)s_frame - k_warn_at[side];
            if (!hold && t >= 0.0f && !again++) { warn_side(p->side, t); goto redo; }
            p->lit = 0;
            break;
        case 1: {
            float thr = k_side_off[side] + 305.0f;
            p->timer += dt;
            p->a = p->timer > thr ? (p->timer > thr + 100.0f ? 0.0f : 0.5f - (p->timer - thr) * 0.005f) : 0.5f;
            t = (float)s_frame - k_warn_at[side];
            if (!hold && t >= 0.0f && !again++) { warn_side(p->side, t); goto redo; }
            p->lit = 0;
            break;
        }
        case 2:
            p->a = p->timer * 0.016666668f;
            p->timer += dt;
            if (p->timer > 60.0f) { p->timer -= 60.0f; p->state = 3; }
            else if (p->timer <= 0.0f) { p->timer = 0.0f; p->state = 0; }
            p->lit = 0;
            break;
        case 3:
            p->a = d2s_fx_cos16((int32_t)(p->timer * 2.4f * 182.04445f)) * 0.25f + 0.75f;
            p->timer += dt;
            if (p->timer <= 0.0f) { p->timer += 60.0f; p->state--; }
            p->lit = !s_flyby;   /* not in DOA2U's reel / its intro cutscenes */
            break;
        default: break;
        }
    }
}
/* 0x1867D0 (extra effect 3, after the scene): the panels' lights, additive */
static void draw_panel_lights_add(void)
{
    int i;
    blend_add();
    for (i = 0; i < N_PANELS; i++) {
        const PanelT *t = &s_pt[i];
        int s = t->side & 3, p = t->idx % 5;
        float a = t->a * side_box(s);
        d2s_w = s_ring;
        d2s_w_translate(t->pos[0], t->pos[1], t->pos[2]);
        d2s_w_translate(s_b_v5[s][p][0], s_b_v5[s][p][1], s_b_v5[s][p][2]);
        d2s_w_rot_y(t->ang);
        w_mul(&s_b_rzyx[s][p]);
        if (s_pan[s * 5 + p].broken) { put_add(0xE4, a); continue; }
        if (!s_flyby) { put_add(0xB5, a); put_add(0xB6, a); }
        else if (side_state(s) < 2) { put_add(0xE8, a); put_add(0xE9, a); }
        else { put_add(0xEA, a); put_add(0xEB, a); }
    }
    blend_norm();
}

/* ── the lamps' reset (0x17E760) and the render flags (0x184BE0) ──────── */
static void lamps_reset(void)
{
    int i;
    for (i = 0; i < 4; i++) {
        Lamp *l = &s_lamp[i];
        s_pulse[i] = 1.0f; s_pulse_t[i] = 0;
        l->timer = 0; l->v = s_frame; l->lit = 0.0f; l->pos = 0.0f; l->speed = 0.0f;
        memset(l->tgt, 0, sizeof l->tgt); memset(l->col, 0, sizeof l->col);
    }
    d2s_fx_render_flags(d2s_obj_at(0xF1), 1, 0);
    for (i = 0; i < 16; i++) {
        uint32_t a = xh(0x6F7450u + (uint32_t)i * 2u), b = xh(0x6F7470u + (uint32_t)i * 2u);
        d2s_fx_set_tex_type(d2s_obj_at(a), 1, 9);   /* FUN_00286540: stage 0 MODULATE(texture, current) */
        obj_ambient(a, 0.0f, 0.0f, 0.0f, 1.0f);
        d2s_fx_set_tex_type(d2s_obj_at(b), 1, 9);
        d2s_fx_render_flags(d2s_obj_at(b), 1, 0);
        obj_ambient(b, 0.0f, 0.0f, 0.0f, 1.0f);
    }
}
static D2SFxFlare s_flare;
static int s_flare_ok;
static void render_flags(void)
{
    uint32_t i;
    for (i = 0; i < 0x150u; i += 0x18u) d2s_fx_render_flags(d2s_obj_at(xu(X_FLARE_EL + i)), 1, 0);
    if (s_flare_ok) d2s_fx_flare_reset(&s_flare);
    for (i = 0x1E; i <= 0x22; i++) d2s_fx_render_flags(d2s_obj_at(i), 2, 0);
}

/* ── Init (0x18D020), the re-sync (0x188D50) ──────────────────────────── */
static void resync_explosions(void)
{
    int i;
    for (i = 0; i < N_PANELS; i++) if (s_pan[i].state == 1) s_pan[i].state = 0;
    s_boom_side = -1;
    explosions_reset();
    s_boom_t = 0;
}
static void stage_init(void)
{
    const D2SStageTables *t = d2s_tables(D2S_DANGERZONE);
    const uint32_t *sets = (const uint32_t *)xa(X_LIGHTSETS, 0x3C8u * 4u);
    int i;
    s_boom_t = 0;
    for (i = 0; i < 4; i++) s_side_dim[i] = 1.0f;
    s_scen_a = s_glow_a = 1.0f;
    d2s_fx_render_flags(d2s_obj_at(0xB0), 1, 0);
    d2s_fx_render_flags(d2s_obj_at(0xAF), 1, 0);
    /* DangerZone_InitMatrices 0x17CD60 */
    d2s_m_copy_from_guest(&d2s_world, A_WORLD_MATRIX);
    d2s_w = d2s_world; d2s_w_translate(0.0f, 1.0f, 0.0f); s_ring = d2s_w;
    s_phase = s_phase_prev = -1;
    s_floor = 0; s_cycle = 0; s_t2 = 0.0f; s_replay_clock = 0.0f;
    s_wob_d = 0x8000; s_wob_a = 0; s_wob_axis = 0;
    clock_reset();
    panels_reset();
    memset(s_drift, 0, sizeof s_drift);
    s_hit_fighter = -1; s_trig = -1;
    if (sets) memcpy(s_sets, sets, sizeof s_sets);
    /* the fog: A the stage's, B the shaft's {.., 100, 0, 0, 0, 30, 118, ..} */
    if (t) memcpy(s_fog_a, t->fog, sizeof s_fog_a);
    memcpy(s_fog_b, s_fog_a, sizeof s_fog_b);
    s_fog_b[1] = 0x42C80000u; s_fog_b[2] = s_fog_b[3] = s_fog_b[4] = 0; s_fog_b[5] = 0x41F00000u; s_fog_b[6] = 0x42EC0000u;
    memcpy(s_fog, s_fog_a, sizeof s_fog);
    for (i = 0; i < N_FADES; i++) s_fade[i].a = 1.0f;
    boxes_init();
    d2s_fx_curves_load(s_src, N_SRC, 1);
    lift_reset();
    parts_a_init();
    parts_d_init();
    parts_c_init();
    parts_b_init();
    for (i = 0; i < 4; i++) {   /* FUN_0014A9C0 */
        const D2SFxCyl *c = (const D2SFxCyl *)xa(X_CYLS + (uint32_t)i * 0x20u, 0x20);
        if (c) s_cyl[i] = *c;
        s_cyl[i].a = 1.0f; s_cyl[i].hidden = 0;
    }
    explosions_reset();
    warn_reset();
    flares_reset();
    render_flags();
    d2s_fx_render_flags(d2s_obj_at(0x9E), 1, 0);
    d2s_fx_render_flags(d2s_obj_at(0x8A), 1, 0);
    d2s_fx_render_flags(d2s_obj_at(0x8B), 1, 0);
    lamps_reset();
    d2s_fx_wind_reset(9);
    s_wind_id = -1;
    s_inited = 1;
    s_resync = 1;   /* the first frame re-syncs everything to the clock */
}

/* ── the core's entry points ──────────────────────────────────────────── */
int dz_boot(void)
{
    int i, j;
    if (!xa(X_FADES, N_FADES * 16u) || !xa(X_LIGHTSETS, 0x3C8u * 4u) || !xa(X_PANELS - 0x14u, N_PANELS * 0x20u)) return 0;
    s_nseq = xc(X_FLOORSEQ + 4u);
    if (s_nseq < 1 || s_nseq > 16) s_nseq = 4;
    for (i = 0; i < s_nseq; i++) s_seq[i] = xc(X_FLOORSEQ + (uint32_t)i);
    for (i = 0; i < 3; i++) {
        s_co[0].idx[i] = (int16_t)xh(X_CURVEOBJ + (uint32_t)i * 2u);
        s_co[1].idx[i] = (int16_t)xh(X_CURVEOBJ + 0x6Cu + (uint32_t)i * 2u);
    }
    for (i = 0; i < N_PANELS; i++) {
        uint32_t e = X_PANELS - 0x14u + (uint32_t)i * 0x20u;
        PanelT *p = &s_pt[i];
        memcpy(p->pos, xa(e, 16), 16);
        p->ang = xu(e + 0x10); p->side = xc(e + 0x14); p->idx = xc(e + 0x15);
        p->lit = xc(e + 0x16); p->state = (int8_t)xc(e + 0x17); p->timer = xf(e + 0x18); p->a = xf(e + 0x1C);
    }
    for (i = 0; i < 4; i++) {
        uint32_t e = 0x6F7350u + (uint32_t)i * 0x40u;
        const float *p = (const float *)xa(e, 16);
        memset(&s_lamp[i], 0, sizeof s_lamp[i]);
        if (p) memcpy(s_lamp[i].sph, p, 16);
        s_lamp[i].ang = xu(e + 0x10); s_lamp[i].box = (int16_t)xh(e + 0x14);
    }
    for (i = 0; i < 4; i++) {
        FlareTab *t = &s_ft[i];
        uint32_t e = 0x6F8520u + (uint32_t)i * 8u;
        t->va = xu(e); t->n = (int16_t)xh(e + 4u); t->vis = (int16_t)xh(e + 6u);
        if (t->n < 0) t->n = 0;
        if (t->n > 8) t->n = 8;
        if (t->vis < 0 || t->vis > 7) t->vis = 0;
        for (j = 0; j < t->n; j++) {
            uint32_t f = t->va + (uint32_t)j * 0x40u;
            Flare *fl = &t->e[j];
            const float *p = (const float *)xa(f, 16);
            memset(fl, 0, sizeof *fl);
            if (p) memcpy(fl->pos, p, 16);
            fl->ang = xu(f + 0x20); fl->fade = (int16_t)xh(f + 0x24); fl->mat = (int16_t)xh(f + 0x26);
        }
    }
    for (i = 0; i < N_FADES; i++) {
        uint32_t e = X_FADES + (uint32_t)i * 16u;
        s_fade[i].occ = (int16_t)xh(e); s_fade[i].a = xf(e + 4u); s_fade[i].min = xf(e + 8u);
        s_fade[i].group = xc(e + 0xCu); s_fade[i].clear = xc(e + 0xDu);
    }
    for (i = 0; i < 4; i++) for (j = 0; j < 4; j++) s_d_se[i][j] = xu(0x6F8868u + (uint32_t)i * 16u + (uint32_t)j * 4u);
    for (i = 0; i < 1024; i++) s_rnd[i] = r01();   /* DangerZone_CreateRandomTable 0x17CD00 */
    if (!s_points) s_points = xbox_HeapAllocHigh(250u * 16u, 16);
    s_flare_ok = d2s_fx_flare_init(&s_flare, X_SUNS, X_FLARE_EL, 0) > 0;
    se_map();
    s_ready = s_points != 0;
    fprintf(stderr, TAG " boot: %s (floors %d, flare %d, SE records %u from %u)\n", s_ready ? "ready" : "no point buffer: off",
            s_nseq, s_flare_ok, s_se_n, s_se_r0);
    fflush(stderr);
    return s_ready;
}

/* extra effects 3 and 5 (0x18A8A0, 0x18D290): after the scene. DOA2U's
 * glow pass of effect 5 (SetStageGlowParams {4, 4, 0, 0xE22430} with the
 * lamps' cones, the panel lights and the lamps drawn into the glow target,
 * 0x2768A0) needs a draw-into-target glow the core does not have: not drawn. */
static void dz_fx3(void)
{
    d2s_push_matrix();
    d2s_apply_fog(s_fog);
    lights_frame();
    draw_panel_lights_add();
    d2s_pop_matrix();
}
static void dz_fx5(void)   /* in DOA3's hooks: queued from dz_late, after the last list had run, neither was drawn (until 2026-12-23) */
{
    d2s_push_matrix();
    d2s_apply_fog(s_fog);
    lights_frame();
    d2s_w = s_ring;
    explosion_draw();
    if (s_flare_ok && s_vis[2]) {   /* 0x17D420 */
        d2s_w = s_m[1];
        s_flare.paused = MEM8(A_PAUSED) == 1;
        d2s_fx_flare_draw(&s_flare, 1.0f);
    }
    d2s_pop_matrix();
}

/* ── the KO replay (rule 10) ──────────────────────────────────────────── */
/* DOA2U (0x17FD00 records at a frame's start, 0x180470 plays back at the
 * same place): the clock, frame and darkening timer (+0x44 / +0x48 / +0x4A),
 * the lit side +0x5F, the panel a fighter is splatted into (+0x60 / +0x61),
 * the cycle +0x62 (0x18D310) and the broken bits +0x4B; everything else
 * runs in the replay as in the fight from those (the curves and parts on
 * GetStageTimeStep, skipped while the replay holds still, 0x8A7EFE), and the
 * stage work's +0x87 at the replay's start (0x14C280) re-syncs the stage to
 * the clock (0x188D50, the seek, parts A2 / B4 / C3 / D4, the light sets,
 * the warning lights), with no Init.
 *
 * Here (D2S_REPLAY_BYTES a record, saved after the frame's update): the
 * frame's start, captured before its update (rp_capture), and what came
 * into it (the panel set off, the wobble). A played record re-runs the
 * stage's update from that state, once a record: a record played again
 * (the replay's 0.5 speed) holds the stage still, the next one steps it as
 * the fight did; any other (the first, a rewind) re-syncs to the clock and
 * puts the panels and the explosion back from the record (the explosion's
 * pieces rebuilt from its seed and frame). The live state at the replay's
 * start is kept and put back when it ends.
 *
 *   0 clock (f32)      4 darkening timer 0xE22730 (s16)   6 lit side 0xE223D4
 *   7 cycle            8 broken bits (20)                 12 panel set off (0xFF none)
 *  13 explosion frame (0xFF none)   14 sequence (u16)      16 explosion's panel
 *  17 wobble: 1 axis, 2 edge -6, 4 started   18 / 20 wobble 0xE22664 / 0xE22920 (u16, after its start)
 *  22 explosion seed  24 three exploding panels {index, timer}   30 side 0xE220D4   31 0xD2 */
typedef struct {
    float clock; int cycle, boom_t, boom_side, boom_side2;
    uint32_t broken;
    int act[3], act_t[3];
    int explo, ex_panel; uint16_t seed, seq;
    uint32_t wob_a, wob_d; int wob_axis; float wob_e;
    int trig, fired;
} DzRec;
#define DZ_REC_MAGIC 0xD2u
static DzRec s_pre;            /* this live frame's start, saved after its update */
static int s_pre_ok;
static uint16_t s_rp_n;        /* records saved: the next one's sequence */
static DzRec s_rp;             /* the played record (dz_replay, before the draw) */
static int s_rp_have;
static int s_rp_seq = -1;      /* the record last played in this replay, -1 none */
static struct { int ok; DzRec r; Panel pan[N_PANELS]; } s_snap;   /* the live state at the replay's start */

static void rp_capture(DzRec *r)
{
    int i, n = 0;
    memset(r, 0, sizeof *r);
    r->clock = s_clock; r->cycle = s_cycle;
    r->boom_t = s_boom_t; r->boom_side = s_boom_side; r->boom_side2 = s_boom_side2;
    for (i = 0; i < 3; i++) r->act[i] = -1;
    for (i = 0; i < N_PANELS; i++) {
        if (s_pan[i].broken) r->broken |= 1u << i;
        if (s_pan[i].state == 3 && n < 3) { r->act[n] = i; r->act_t[n] = s_pan[i].timer < 0 ? 0 : s_pan[i].timer > 255 ? 255 : s_pan[i].timer; n++; }
    }
    r->explo = s_explo_t; r->ex_panel = s_explo_t >= 0 ? s_ex_panel : -1; r->seed = s_ex_seed;
    r->wob_a = s_wob_a; r->wob_d = s_wob_d; r->wob_axis = s_wob_axis; r->wob_e = s_wob_e;
    r->trig = -1;
}
static void rp_pack(uint8_t *b, const DzRec *r)
{
    int16_t bt = (int16_t)r->boom_t;
    uint16_t u;
    int i;
    memset(b, 0, D2S_REPLAY_BYTES);
    memcpy(b, &r->clock, 4);
    memcpy(b + 4, &bt, 2);
    b[6] = (uint8_t)(int8_t)r->boom_side;
    b[7] = (uint8_t)r->cycle;
    memcpy(b + 8, &r->broken, 4);
    b[12] = r->trig < 0 || r->trig >= N_PANELS ? 0xFF : (uint8_t)r->trig;
    b[13] = r->explo < 0 ? 0xFF : (uint8_t)r->explo;
    memcpy(b + 14, &r->seq, 2);
    b[16] = r->ex_panel < 0 ? 0xFF : (uint8_t)r->ex_panel;
    b[17] = (uint8_t)((r->wob_axis ? 1 : 0) | (r->wob_e < 0.0f ? 2 : 0) | (r->fired ? 4 : 0));
    u = (uint16_t)r->wob_d; memcpy(b + 18, &u, 2);
    u = (uint16_t)r->wob_a; memcpy(b + 20, &u, 2);
    memcpy(b + 22, &r->seed, 2);
    for (i = 0; i < 3; i++) { b[24 + i * 2] = r->act[i] < 0 ? 0xFF : (uint8_t)r->act[i]; b[25 + i * 2] = (uint8_t)r->act_t[i]; }
    b[30] = (uint8_t)(int8_t)r->boom_side2;
    b[31] = DZ_REC_MAGIC;
}
static int rp_unpack(DzRec *r, const uint8_t *b)
{
    int16_t bt;
    uint16_t u;
    int i;
    if (b[31] != DZ_REC_MAGIC) return 0;   /* not a record of this stage's (the core zeroes it) */
    memset(r, 0, sizeof *r);
    memcpy(&r->clock, b, 4);
    if (!(r->clock >= 0.0f && r->clock < 4000.0f)) return 0;
    memcpy(&bt, b + 4, 2); r->boom_t = bt;
    r->boom_side = (int8_t)b[6];
    r->cycle = b[7];
    memcpy(&r->broken, b + 8, 4);
    r->trig = b[12] < N_PANELS ? b[12] : -1;
    r->explo = b[13] <= 0x96 ? b[13] : -1;
    memcpy(&r->seq, b + 14, 2);
    r->ex_panel = b[16] < N_PANELS ? b[16] : -1;
    r->wob_axis = b[17] & 1; r->wob_e = (b[17] & 2) ? -6.0f : 6.0f; r->fired = (b[17] & 4) != 0;
    memcpy(&u, b + 18, 2); r->wob_d = u;
    memcpy(&u, b + 20, 2); r->wob_a = u;
    memcpy(&r->seed, b + 22, 2);
    for (i = 0; i < 3; i++) { r->act[i] = b[24 + i * 2] < N_PANELS ? b[24 + i * 2] : -1; r->act_t[i] = b[25 + i * 2]; }
    r->boom_side2 = (int8_t)b[30];
    return 1;
}
/* the explosion e frames in at panel p: its pieces run again from the
 * start, undrawn (explosion_frame re-seeds each frame from the seed) */
static void explo_rebuild(int e, int p, uint16_t seed)
{
    int l = s_live, t;
    explosions_reset();
    if (e < 1 || e > 0x96 || p < 0 || p >= N_PANELS) return;
    explo_at(p, seed);
    s_live = 1;
    for (t = 0; t < e; t++) {
        s_explo_t = t;
        explosion_frame();
        particles_step();
        if (s_explo_t >= 0) debris_step();
    }
    s_live = l;
}
/* a record's (or the kept) frame start into the stage; panels: the panels
 * from the record too (a re-sync); explo 1: the explosion rebuilt, 0: only
 * when it is not where the record has it */
static void rp_apply(const DzRec *r, int panels, int explo)
{
    int i;
    s_replay_clock = r->clock;
    s_clock = r->clock;
    s_frame = (int)floorf(s_clock);
    s_frac = s_clock - floorf(s_clock);
    s_cycle = r->cycle;
    s_boom_t = r->boom_t; s_boom_side = r->boom_side; s_boom_side2 = r->boom_side2;
    s_wob_a = r->wob_a; s_wob_d = r->wob_d; s_wob_axis = r->wob_axis; s_wob_e = r->wob_e;
    if (panels) {
        for (i = 0; i < N_PANELS; i++) {
            Panel *q = &s_pan[i];
            q->broken = (uint8_t)((r->broken >> i) & 1u);
            q->state = q->broken ? 4 : 0;
            q->timer = 0;
        }
        for (i = 0; i < 3; i++) if (r->act[i] >= 0) { s_pan[r->act[i]].state = 3; s_pan[r->act[i]].timer = r->act_t[i]; }
    }
    if (explo || panels || s_explo_t != r->explo || (s_explo_t >= 0 ? s_ex_panel : -1) != r->ex_panel)
        explo_rebuild(r->explo, r->ex_panel, r->seed);
}
void dz_replay(uint8_t *b, int play)
{
    if (!s_ready || !s_inited) return;
    if (!play) {   /* after a live frame's update */
        if (!s_pre_ok) return;   /* no update this frame: no record */
        s_pre.trig = s_trig;
        s_pre.fired = s_wob_fired;
        s_pre.wob_a = s_wob_a; s_pre.wob_d = s_wob_d; s_pre.wob_axis = s_wob_axis; s_pre.wob_e = s_wob_e;
        s_pre.seq = ++s_rp_n;
        rp_pack(b, &s_pre);
        s_pre_ok = 0;
        return;
    }
    s_rp_have = rp_unpack(&s_rp, b);   /* applied in the draw, where DOA2U plays its record back */
}

/* DangerZone_UpdateAndDraw 0x18D310 */
void dz_draw(int live)
{
    uint32_t slot = MEM8(A_STAGE_BANK_INDEX), xpr = MEM32(A_SLOT_FILES + slot * 12u);
    static uint32_t s_last_xpr;
    static int s_was_replay;
    int rep = d2s_replay(), restore = 0, jump = 0, prev, i, cut;
    if (!xpr || !s_ready) { s_rp_have = 0; return; }
    s_resync = 0;
    s_pre_ok = 0;
    if (rep && !s_was_replay) {   /* the KO replay starts: keep the fight's state for after it */
        rp_capture(&s_snap.r);
        memcpy(s_snap.pan, s_pan, sizeof s_pan);
        s_snap.ok = 1;
        s_rp_seq = -1;
        s_resync = 1;
    }
    if (!rep && s_was_replay && s_snap.ok) {   /* back from it: the fight's state, before a round's reset takes it */
        memcpy(s_pan, s_snap.pan, sizeof s_pan);
        rp_apply(&s_snap.r, 0, 1);
        s_snap.ok = 0;
        restore = 1;
        s_resync = 1;
    }
    s_was_replay = rep;
    if (d2s_take_load(D2S_DANGERZONE)) s_last_xpr = 0;   /* rollback.490: loaded again at the same address */
    {   /* rollback.491: +0x75 is "not the fight's first round" (DOA2U loads a stage a fight): a fight on
         * the Stage Select reel's copy, or a rematch, started on the last clock */
        int first = d2s_take_fight_start(D2S_DANGERZONE);
        if (xpr != s_last_xpr) { s_last_xpr = xpr; s_round = 0; d2s_take_reset(D2S_DANGERZONE); stage_init(); restore = 0; }
        else if (d2s_take_reset(D2S_DANGERZONE)) {
            if (rep) s_resync = 1;   /* the KO replay's start: DOA2U's +0x87 (0x14C280 at REPLAY) re-syncs, no Init */
            else { s_round = !first; stage_init(); restore = 0; }
        }
    }
    /* in the KO replay the stage moves once a record, from the record */
    s_play = s_rp_fwd = s_rp_back = 0;
    if (rep && s_rp_have && live) {
        int d = s_rp_seq < 0 ? 0x7FFF : (int16_t)(uint16_t)(s_rp.seq - (uint16_t)s_rp_seq);
        if (d != 0) {
            s_play = 1;
            s_rp_fwd = d == 1;
            s_rp_back = d < 0;
            jump = !s_rp_fwd;
            s_rp_fired = s_rp.fired;
            s_rp_seq = s_rp.seq;
        }
    }
    s_live = live && (!rep || s_play);
    s_flyby = !d2s_live_fight() && !rep;
    if (jump) s_resync = 1;
    if (s_resync && !restore) resync_explosions();
    if (s_play) rp_apply(&s_rp, jump, 0);
    if (d2s_test() && (jump || restore)) {
        fprintf(stderr, TAG " replay: %s, clock %.1f cycle %d explo %d boom %d\n", restore ? "over, the fight's state back" :
                s_rp_back ? "backwards: re-sync" : "re-sync to the record", s_clock, s_cycle, s_explo_t, s_boom_t);
        fflush(stderr);
    }
    d2s_camera_update();
    d2s_push_matrix();
    d2s_m_copy_from_guest(&d2s_world, A_WORLD_MATRIX);
    d2s_w = d2s_world; d2s_w_translate(0.0f, 1.0f, 0.0f); s_ring = d2s_w;
    lights_frame();
    if (!rep) {   /* the frame's start, for its record (dz_replay) */
        s_trig = -1;
        rp_capture(&s_pre);
        s_pre_ok = 1;
        explosion_trigger();
    } else if (s_play && s_rp.trig >= 0 && s_pan[s_rp.trig].state == 0) s_pan[s_rp.trig].state = 1;   /* 0x180470 */
    /* DangerZone_ProcessMotionCurves 0x189690 */
    lift_step(); lift_sounds();
    for (i = 0; i < 2; i++) s_left[i] = d2s_fx_curve_left(&s_co[i].c[0]);
    /* the floor and the lift's seek */
    prev = s_floor;
    s_floor = s_frame < 0x82F ? (s_frame < 0x690 ? 0 : (s_frame - 0x68F) / 0x19F) : (s_frame - 0x82E) / 0x19F + 1;
    if (s_resync || (s_clock > 750.0f && !s_co[0].c[0].active && !s_co[0].c[1].active && !s_co[0].c[2].active)) prev = -1;
    if (prev != s_floor) {
        float t;
        if (prev < 0) { t = s_clock - 750.0f; if (s_floor > 0) t -= (float)(s_floor * 0x19F - 0x19F); }
        else if (s_rp_back) t = s_floor + s_cycle * 4 < 1 ? s_clock - 750.0f : ((s_clock - 2509.0f) - (float)(s_floor * 0x19F - 0x19F)) + 1759.0f;
        else t = fmodf(s_clock - 2094.0f, 415.0f) + 1344.0f;
        lift_seek(0, t);
    }
    /* the parts (each steps on s_live: not while the replay holds a record) */
    parts_a1();
    if (s_resync) for (i = 0; i < 4; i++) parts_a2(i);
    if (s_frame < 1000) { parts_b1(); parts_b3(); }
    if (s_resync) parts_b4();
    parts_d1();
    if (!s_resync) parts_d3(); else parts_d4();
    parts_c1();
    if (!s_resync) parts_c2(); else parts_c3();
    wobble_start();
    build_matrices();
    if (s_flare_ok && s_vis[2]) { d2s_w = s_m[1]; d2s_fx_flare_occlusion(&s_flare); }   /* TestLensFlareSuns */
    wind_step();
    if (s_live) d2s_fx_wind_step(0, 0);
    fog_step();
    d2s_fog_override(s_fog);   /* the stage's and the fighters' fog this frame */
    cut = d2s_camera_cut();
    fades_occ(cut);
    fades_boxes(cut);
    d2s_fx_cyl_fades(s_cyl, 4, 0, cut);
    explosions_step();
    if (s_live) particles_step();
    fighter_lights_step();
    light_sets_step();
    darken_step();
    warn_step();
    lamps_step();
    draw_ring_lights();
    flares_step();
    draw_set0();
    draw_set1();
    draw_shaft();
    draw_floors();
    draw_ring();
    stage_se();
    clock_advance();
    d2s_extra_effect(3, dz_fx3);
    d2s_extra_effect(5, dz_fx5);
    lights_frame();
    d2s_pop_matrix();
    s_rp_have = 0;
    if (d2s_test()) {
        static unsigned s_n;
        if ((s_n++ % 120u) == 0) {
            fprintf(stderr, TAG " frame %u: clock %.1f floor %d cycle %d phase %d t2 %.1f vis %d%d%d%d%d%d%d%d explo %d boom %d\n",
                    s_n, s_clock, s_floor, s_cycle, s_phase, s_t2, s_vis[0], s_vis[2], s_vis[4], s_vis[6], s_vis[8], s_vis[10], s_vis[12], s_vis[14],
                    s_explo_t, s_boom_t);
            fprintf(stderr, TAG "   ring y %.2f, m1 %.2f %.2f %.2f, eye %.2f %.2f %.2f, lift %.2f %.2f %.2f, fades", s_ring.m[13],
                    s_m[1].m[12], s_m[1].m[13], s_m[1].m[14], d2s_eye[0], d2s_eye[1], d2s_eye[2], s_co[0].c[0].value, s_co[0].c[1].value, s_co[0].c[2].value);
            for (i = 0; i < N_FADES; i++) fprintf(stderr, " %.1f", s_fade[i].a);
            fprintf(stderr, ", boxes");
            for (i = 0; i < N_BOXES; i++) fprintf(stderr, " %.1f", s_box[i].a);
            fprintf(stderr, "\n");
            fflush(stderr);
        }
    }
}

/* StageSurfaceSE_DangerZone: the ring's metal floor everywhere */
int dz_surface(float x, float z) { (void)x; (void)z; return 4; }
