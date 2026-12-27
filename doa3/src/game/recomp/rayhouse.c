/* DOA2 Ultimate's Ray House (DOA2U stage 0x33) as DOA3 stage 0x56.
 *
 * DOA2.xbe's Ray House code (0x1CA740-0x1D3B7F: Init 0x1D3870,
 * UpdateAndDraw 0x1D3A60, Lifecycle 0x1D3990) hand ported onto DOA3's
 * stage engine. What every imported stage shares (files, Stage Select, the
 * ground, lights, fog, sounds, footsteps, the draw hook) is d2s.c's.
 * Research and status: docs/RAYHOUSE_PORT.md; the method:
 * docs/STAGE_IMPORT_GUIDE.md section 22. Offline only.
 *
 * The stage is a club: a light show run by a script interpreter (8
 * threads, 0x11 opcodes, scripts at DOA2.xbe 0x742C70) drives 8 moving
 * spotlights (beams projected through DOA2U's own vertex shader, glares,
 * halos, a mirror ball and its sparkles), 4 floor colour pools, 24 floor
 * glows, 10 wall fixtures, 8 fixture glare sets, a rotating lift and the
 * fog colour. Fighters thrown into the walls break the fixtures (debris,
 * sparks, a shockwave) and wobble the panels; two hinged rigs swing.
 *
 * Every table is read from the player's DOA2.xbe (doa2u_xbe_at) at boot;
 * the mutable ones are copied host side and keep DOA2U's offsets in their
 * comments. Matrices DOA2U keeps in its work block are host D2SMat. */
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
#include "rayhouse.h"

uint32_t xbox_HeapAllocHigh(uint32_t size, uint32_t alignment);

#define TAG "[rayhouse]"
#define A_STAGE_BANK_INDEX D2S_VA(0xC59865u)   /* StageBankIndex: the slot being drawn */
#define A_SLOT_FILES       D2S_VA(0x5A0D70u)   /* per slot {xpr, dat, ?} */
#define A_WORLD_MATRIX     D2S_VA(0x5964B0u)
#define A_PAUSED           D2S_VA(0x5A27A0u)
#define A_GAME_MODE        D2S_VA(0x5A2858u)   /* 0 attract, 1 menus (the Stage Select reel), 2 Story, 7 / 11 Sparring */
#define A_PHASE            D2S_VA(0x596A37u)   /* round phase: 1 fight, 2 KO, 3 the KO replay, 4 the round result */
#define A_ROUNDS_NEED      D2S_VA(0x588837u)   /* rounds to win */
#define A_PROJ             D2S_VA(0x5A2680u)   /* DOA3's projection (d2s_mirror.c) */
#define P_WINS             0x60u       /* Player record: rounds won */

/* DOA3's D3D state caches (d2s_mirror.c / cyclotron.c): DOA2U's sit 0x16A2F0 above */
#define A_DIRTY       D2S_VA(0x1EAD68u)
#define TSS(st, i)    (D2S_VA(0x1EAD70u) + (uint32_t)(st) * 0x80u + (uint32_t)(i) * 4u)
#define TSS_ADDRU 0
#define TSS_ADDRV 1
#define TSS_ADDRW 2
#define TSS_AKILL 11
#define TSS_COP   12
#define TSS_CA1   14
#define TSS_CA2   15
#define TSS_AOP   16
#define TSS_AA1   18
#define TSS_AA2   19
#define TSS_TTF   21
#define RS_FOG        D2S_VA(0x1EB0B8u)
#define RS_LIGHTING   D2S_VA(0x1EB0E0u)
#define RS_TFACTOR    D2S_VA(0x1EB174u)
#define RS_ZENABLE    D2S_VA(0x1EB160u)
#define RS_STENCIL_ON D2S_VA(0x1EB164u)
#define RS_CULL       D2S_VA(0x1EB170u)
#define RS_ZWRITE     D2S_VA(0x1EB070u)   /* 0x4035C (DOA2U 0x355360) */
#define RS_BLEND_ON   D2S_VA(0x1EB05Cu)   /* 0x40304 (DOA2U 0x35534C) */
#define RS_ATEST_ON   D2S_VA(0x1EB060u)   /* 0x40300 */
#define RS_TCI0       D2S_VA(0x1EADE0u)

/* ── DOA2.xbe ─────────────────────────────────────────────────────────── */
#define X_PALETTE     0x73CF28u   /* g_abRayHouseColourPalette: 11 x {r, g, b, a} (0..1) */
#define X_OPAQUE3     0x73D064u   /* 3 x u16: objects always drawn opaque */
#define X_SCENERY     0x73D070u   /* 34 x 0x38: camera-fade scenery */
#define X_LIFT_PRE    0x73D7E0u   /* 4 x 6 floats: the lift presets (row 1 at Init) */
#define X_RIGS        0x73D840u   /* 4 x 0x24: the light rigs */
#define X_RIG_SUBS    0x73D8D0u   /* 4 x 0x20: the rigs' lamps (pos, angle at +0x14) */
#define X_SPOT_POS    0x73D950u   /* 41 x 16: the spotlights' positions */
#define X_SPOTS       0x73DBE0u   /* 8 x 0x58: the spotlights' defaults */
#define X_FOG_COLS    0x73DEA4u   /* 6 x 16: fog colours (0..255 floats) */
#define X_LFADES      0x73DF00u   /* 4 x 0x20: the light fades */
#define X_VS_PROG     0x73DF80u   /* the beams' vertex shader program (0x2078 header) */
#define X_VS_DECL     0x1D3391u   /* Lifecycle's code: the declaration's 5 dwords as mov [esp+n], imm32 */
#define X_SWAPS       0x73E1F0u   /* 4 x 0x1C: texture swaps */
#define X_SWAP_SETS   0x73E310u   /* 15 x {unlock flag ptr, u16 list ptr, count} */
#define X_HINGED      0x73E3C8u   /* 2 x 0x60: the hinged rigs */
#define X_CHILDREN    0x73E488u   /* 10 x 0x3C: the rigs' children (panels) */
#define X_FIX_PARTS   0x73E6E0u   /* 20 x 0x18: a fixture's parts */
#define X_FIXTURES    0x73E8C0u   /* 10 x 0x4C: the wall fixtures */
#define X_RING        0x73EBB8u   /* 24 x 0x18: object 0x92's ring */
#define X_DEBRIS      0x73EDF8u   /* 18 x 0x14: a broken fixture's pieces */
#define X_WALLPTS     0x73EF60u   /* 20 x 0x24: g_abRayHouseWallPoints */
#define X_FIXMODES    0x73F230u   /* 8 x 0x94: fixture glare sets (centres) */
#define X_SCRIPTS     0x742C70u   /* g_apRayHouseScripts, 0-terminated */

#define N_SCEN 34
#define N_SPOT 8
#define N_FIX 10
#define N_GLOW 24
#define N_SWAP 4
#define N_SETS 15
#define N_CHILD 10
#define N_WALL 20
#define N_FMODE 8
#define N_THR 8
#define N_PART 512
#define MAX_SCRIPTS 32

static const void *xa(uint32_t va, uint32_t n) { return doa2u_xbe_at(va, n); }
static float xf(uint32_t va) { const float *p = (const float *)xa(va, 4); return p ? *p : 0.0f; }
static uint32_t xu(uint32_t va) { const uint32_t *p = (const uint32_t *)xa(va, 4); return p ? *p : 0u; }
static uint16_t xh(uint32_t va) { const uint16_t *p = (const uint16_t *)xa(va, 2); return p ? *p : 0u; }

static float clampf(float v, float lo, float hi) { return v < lo ? lo : v > hi ? hi : v; }
static float clamp01(float v) { return v > 1.0f ? 1.0f : v < 0.0f ? 0.0f : v; }
static uint32_t deg(float d) { return (uint32_t)(int32_t)(d * 182.04445f); }
static uint32_t ftol8(float v) { return (uint32_t)(int64_t)v & 0xFFu; }   /* __ftol2(v) & 0xFF */

/* ── vectors and matrices ─────────────────────────────────────────────── */
static float dot3(const float *a, const float *b) { return a[0] * b[0] + a[1] * b[1] + a[2] * b[2]; }
static void sub3(float *o, const float *a, const float *b) { o[0] = a[0] - b[0]; o[1] = a[1] - b[1]; o[2] = a[2] - b[2]; }
static void cross3(const float *a, const float *b, float *o)   /* CrossProduct(a, b, out) */
{
    float t[3] = { a[1] * b[2] - a[2] * b[1], a[2] * b[0] - a[0] * b[2], a[0] * b[1] - a[1] * b[0] };
    o[0] = t[0]; o[1] = t[1]; o[2] = t[2];
}
static void setlen3(float *v, float l)   /* Core::Math::SetVectorLength */
{
    float m = sqrtf(dot3(v, v));
    if (m > 0.0f) { m = l / m; v[0] *= m; v[1] *= m; v[2] *= m; }
}
static void norm3(float *v) { setlen3(v, 1.0f); }
static float dist3(const float *a, const float *b) { float d[3]; sub3(d, a, b); return sqrtf(dot3(d, d)); }
static int16_t fixed_atan2(float y, float x) { return (int16_t)(int)(atan2f(y, x) * (32768.0f / 3.14159265f)); }

static void m_ident(D2SMat *m) { memset(m, 0, sizeof *m); m->m[0] = m->m[5] = m->m[10] = m->m[15] = 1.0f; }
static void m_mul(D2SMat *r, const D2SMat *a, const D2SMat *b)   /* r = a * b (row vectors: a first) */
{
    D2SMat t; int i, j;
    for (i = 0; i < 4; i++)
        for (j = 0; j < 4; j++)
            t.m[i * 4 + j] = a->m[i * 4] * b->m[j] + a->m[i * 4 + 1] * b->m[4 + j] + a->m[i * 4 + 2] * b->m[8 + j] + a->m[i * 4 + 3] * b->m[12 + j];
    *r = t;
}
static void w_ident(void) { m_ident(&d2s_w); }
static void w_mul_rh(const D2SMat *m) { m_mul(&d2s_w, m, &d2s_w); }   /* MultiplyWorkMatrixRH: m on the object's own axes */
static void w_point(const float *v, float *o)
{
    int k;
    for (k = 0; k < 3; k++) o[k] = v[0] * d2s_w.m[k] + v[1] * d2s_w.m[4 + k] + v[2] * d2s_w.m[8 + k] + d2s_w.m[12 + k];
}
static void w_dir(float *v)   /* TransformDir4 */
{
    float x = v[0], y = v[1], z = v[2];
    int k;
    for (k = 0; k < 3; k++) v[k] = x * d2s_w.m[k] + y * d2s_w.m[4 + k] + z * d2s_w.m[8 + k];
}
/* a matrix from rows 0-2 and the last row */
static void m_rows(D2SMat *m, const float *r0, const float *r1, const float *r2, const float *t)
{
    m_ident(m);
    memcpy(&m->m[0], r0, 12); memcpy(&m->m[4], r1, 12); memcpy(&m->m[8], r2, 12); memcpy(&m->m[12], t, 12);
}

/* Core::Math::Random (DOA2U 0x283A50's LCG): the stage's own, so the KO
 * replay can carry its state */
static uint32_t s_rng = 1;
static unsigned rnd(void) { s_rng = s_rng * 0x343FDu + 0x269EC3u; return (s_rng >> 16) & 0x7FFFu; }
static float rndf(void) { return (float)rnd() * 3.0517578e-05f; }

/* ── tables (boot) ────────────────────────────────────────────────────── */
static float s_pal[11][4];
static uint16_t s_opaque3[3];
static float s_spot_pos[41][4];
static float s_fogcol[6][4];
static float s_lift_pre[4][6];
static uint8_t s_scen_t[N_SCEN][0x38], s_spot_t[N_SPOT][0x58], s_lfade_t[4][0x20], s_swap_t[N_SWAP][0x1C];
static uint8_t s_hinged_t[2][0x60], s_child_t[N_CHILD][0x3C], s_parts[20][0x18], s_fix_t[N_FIX][0x4C];
static uint8_t s_ring[24][0x18], s_debris[18][0x14], s_wall[N_WALL][0x24], s_fixmode_t[N_FMODE][0x94];
static uint8_t s_rigs[4][0x24], s_rig_subs[4][0x20];
static uint32_t s_scripts[MAX_SCRIPTS];
static int s_nscripts;
typedef struct { uint16_t tex[16]; uint32_t n; } SwapSet;
static SwapSet s_sets[N_SETS];
static int s_nsets;
static uint32_t s_vs_decl[5];

#define RF(p, o)  (*(const float *)((const uint8_t *)(p) + (o)))
#define RU32(p, o) (*(const uint32_t *)((const uint8_t *)(p) + (o)))
#define RU16(p, o) (*(const uint16_t *)((const uint8_t *)(p) + (o)))
#define RU8(p, o)  (*((const uint8_t *)(p) + (o)))

/* ── state: DOA2U's work block (0xE311A0[slot]) ───────────────────────── */
static int s_ready, s_inited;
static D2SMat s_base;             /* +0x00: World * T(0, 1, 0) */
static int s_cam_idx = -1;        /* +0x48 */
static float s_fade = 1.0f;       /* +0x4C: the fighters' fade (pools, glare sets) */
static float s_camrate = 1.0f;    /* +0x54 */
static float s_glare_v;           /* +0x58: the glare's texture scroll */
static int s_frozen;              /* StageAnimFrozen */
static int s_ff;                  /* a seek's fast-forward: no particles, sounds or random swaps */
static unsigned s_sframe;         /* the light show's frame (the replay's script position) */

/* +0x60: camera-fade scenery */
typedef struct { float pos[3], ry, fp[3], n[3], a; uint16_t obj; uint8_t high; } Scen;
static Scen s_scen[N_SCEN];

/* +0x74: the spotlights (0x58) */
typedef struct {
    float o[4];          /* +0x00 origin (spots 0-3 from the rigs) */
    float t[3], w;       /* +0x20 target, +0x2C the beam's scale */
    float c[3], k;       /* +0x30 colour, +0x3C intensity */
    int32_t rz;          /* +0x40 the gobo's roll */
    uint16_t tex, mode, idx, x4a, frame, dur, col;   /* +0x44 .. +0x50 */
    int ap;              /* +0x54 the scenery entry whose alpha it takes, -1 none */
} Spot;
static Spot s_spot[N_SPOT];

/* +0x78: fog colour blend */
static struct { uint8_t from, to; float t, rate; } s_fogb;
static uint32_t s_fog[8];

/* +0x7C: light fades (the floor pools) */
typedef struct { uint32_t ang; float c[3], a; uint8_t from, to; float t, rate; } LFade;
static LFade s_lf[4];

/* +0x80: the lift */
static struct { float y0, y1, t, rate, s0, s1, t2, rate2; int32_t ang; float a; } s_lift;

/* +0x84: mirror ball sparkles */
typedef struct { float p[4]; int32_t n, dur; uint32_t col; float size; } Sparkle;
static Sparkle s_spk[4];

/* +0x88: wall fixtures */
typedef struct { float pos[3], ry, fp[3], n[3], c[3], a; int8_t state; uint8_t from, to; float t, rate; } Fix;
static Fix s_fix[N_FIX];

/* +0x8C: floor glows */
typedef struct { uint32_t ang; uint16_t obj; uint8_t from, to; float a0, a1, t, rate; } Glow;
static Glow s_glow[N_GLOW];

/* +0x90: texture swaps */
typedef struct { float pos[3]; uint16_t a, b; float t; int16_t timer; uint32_t btex; } Swap;
static Swap s_swap[N_SWAP];
static unsigned s_scroll_n;       /* 0xE311BC */

/* +0x94: fixture glare sets */
typedef struct { float c[3], p[6][3], rgb[3], a; uint16_t mode, frame, dur, col; int32_t base; uint16_t count; int32_t phase; } FMode;
static FMode s_fm[N_FMODE];

/* +0x98: the script threads */
typedef struct { int32_t counter; uint32_t ptr, loop, ret; int32_t ls_frame, l_frame, wait, state; } Thr;
static Thr s_thr[N_THR];
static int s_script_id;

/* +0x68 / +0x64: the hinged rigs and their children */
typedef struct { float pos[3], ry, fp[3], n[3], piv[3], pyaw; uint16_t obj, frame; float a, swing, vel; } Hinge;
static Hinge s_hinge[2];
typedef struct { float off[3], fp[3], n[3]; uint16_t oa, ob; float a; uint8_t hinge; uint8_t count; } Child;
static Child s_child[N_CHILD];
static uint32_t s_curve[7];       /* dat sections 1..6 (guest), [0] unused */

/* the particle pool (0x60 each) */
typedef struct {
    float p[3], v[3], acc[3];
    uint16_t a24, a26, a28; int16_t s2a, s2c, s2e;
    float scale0, scale, alpha, dist;
    uint16_t age, life, delay;
    uint8_t billboard, eyerel, flicker, sjit, bounce, additive, alive;
    uint32_t obj;   /* the object's id */
} Part;
static Part s_part[N_PART];

/* the beams' vertex shader and the guest scratch */
static uint32_t s_vsh, s_g;
#define G_MAT   0x00u   /* 64 bytes: a matrix for SetTransform / constants */
#define G_VEC   0x40u   /* 16 bytes: a constant */
#define G_SIZE  0x80u

/* fixture parts drawn with TFACTOR (late) */
typedef struct { D2SMat m; uint16_t id; uint8_t add; uint32_t tf; } TfDraw;
static TfDraw s_tfq[N_FIX * 20];
static int s_ntfq;

/* the wall breaks: per fighter, the paths this frame (bit 0: the splat 4 /
 * over-the-wall / wall-throw path, bit 1: slam 2) and the replay's bits */
static uint8_t s_pend[2], s_trig_rec;

/* ── colours ──────────────────────────────────────────────────────────── */
static void pal_lerp(float *o, int from, int to, float t)
{
    int a = from < 0 ? 0 : from > 10 ? 10 : from, b = to < 0 ? 0 : to > 10 ? 10 : to, k;
    for (k = 0; k < 3; k++) o[k] = (s_pal[b][k] - s_pal[a][k]) * t + s_pal[a][k];
}

/* ── the lift (+0x80) ─────────────────────────────────────────────────── */
static float lift_y(void) { return (s_lift.y1 - s_lift.y0) * s_lift.t + s_lift.y0; }
/* RayHouse_SetFogPreset 0x1CC6F0 (the lift's preset, this = the row) */
static void lift_preset(int idx, float seek)
{
    const float *p;
    if (idx < 0) idx = 0;
    if (idx > 3) idx = 3;
    p = s_lift_pre[idx];
    s_lift.y0 = p[0]; s_lift.y1 = p[1]; s_lift.rate = p[2]; s_lift.t = clamp01(seek * p[2]);
    s_lift.s0 = p[3]; s_lift.s1 = p[4]; s_lift.rate2 = p[5]; s_lift.t2 = clamp01(seek * p[5]);
}
/* RayHouse_UpdateFogBlend 0x1CC7B0 (the lift's step) */
static void lift_step(void)
{
    float sp;
    s_lift.t = clamp01(s_lift.t + s_lift.rate);
    s_lift.t2 = clamp01(s_lift.t2 + s_lift.rate2);
    sp = (s_lift.s1 - s_lift.s0) * s_lift.t2 + s_lift.s0;
    s_lift.ang += (int32_t)(sp * 182.04445f);
}

/* ── resets (Init 0x1D3870) ───────────────────────────────────────────── */
static void spots_reset(void)   /* RayHouse_ResetSpotlights 0x1CA9D0 */
{
    static const int k_ap[N_SPOT] = { -1, -1, -1, -1, 3, 0, 1, 2 };
    int i;
    for (i = 0; i < N_SPOT; i++) {
        const uint8_t *e = s_spot_t[i];
        Spot *s = &s_spot[i];
        memcpy(s->o, e, 16);
        memcpy(s->t, e + 0x20, 12); s->w = RF(e, 0x2C);
        memcpy(s->c, e + 0x30, 12); s->k = RF(e, 0x3C);
        s->rz = (int32_t)RU32(e, 0x40);
        s->tex = RU16(e, 0x44); s->mode = RU16(e, 0x46); s->idx = RU16(e, 0x48); s->x4a = RU16(e, 0x4A);
        s->frame = RU16(e, 0x4C); s->dur = RU16(e, 0x4E); s->col = RU16(e, 0x50);
        s->ap = k_ap[i];
    }
}
static void lfades_reset(void)   /* RayHouse_ResetLightFades 0x1CDA00 */
{
    static const uint8_t k_from[4] = { 10, 10, 10, 10 }, k_to[4] = { 1, 10, 0, 10 };
    static const float k_rate[4] = { 1.0f / 240.0f, 1.0f / 120.0f, 1.0f / 240.0f, 1.0f / 120.0f };
    int i;
    for (i = 0; i < 4; i++) {
        LFade *l = &s_lf[i];
        l->ang = RU32(s_lfade_t[i], 0);
        memcpy(l->c, s_lfade_t[i] + 4, 12);
        l->a = 1.0f; l->from = k_from[i]; l->to = k_to[i]; l->t = 0.0f; l->rate = k_rate[i];
    }
}
static void hinged_reset(void)   /* RayHouse_ResetHingedObjects 0x1CB290 */
{
    int i;
    for (i = 0; i < N_CHILD; i++) s_child[i].count = 0;
    for (i = 0; i < 2; i++) { s_hinge[i].swing = s_hinge[i].vel = 0.0f; s_hinge[i].frame = 0; s_hinge[i].a = 0.0f; }
}
static void fixtures_reset(void)   /* 0x1CE9E0 (no Ghidra function) */
{
    int i;
    for (i = 0; i < N_FIX; i++) {
        Fix *f = &s_fix[i];
        f->a = 1.0f; f->state = 0; f->from = 10; f->to = 6; f->rate = xf(0x4433E4u); f->t = 0.0f;
        memcpy(f->c, s_pal[10], 12);
    }
}
static void fmodes_reset(void)   /* RayHouse_ResetFixtures 0x1CC000 */
{
    int i, k;
    for (i = 0; i < N_FMODE; i++) {
        FMode *m = &s_fm[i];
        m->mode = 0; m->col = 6; m->frame = 0; m->dur = 1; m->base = 0; m->phase = 0;
        m->rgb[0] = m->rgb[1] = m->rgb[2] = m->a = 0.0f;
        for (k = 0; k < 6; k++) { m->p[k][0] = m->c[0]; m->p[k][1] = m->c[1] + 1.0f; m->p[k][2] = m->c[2]; }
        m->count = 1;
    }
}
static void glows_reset(void)   /* RayHouse_ResetFloorGlows 0x1CB2E0 */
{
    int i;
    for (i = 0; i < N_GLOW; i++) {
        Glow *g = &s_glow[i];
        g->ang = (uint32_t)i * 0x1555u; g->obj = (uint16_t)((i > 11) + 8);
        g->from = g->to = 10; g->a0 = g->a1 = 0.0f; g->t = 0.0f; g->rate = 0.0f;
    }
}
static void particles_reset(void) { memset(s_part, 0, sizeof s_part); }   /* RayHouse_ParticlePool_Reset 0x1CBC50 */

/* ── the scripts (+0x98) ──────────────────────────────────────────────── */
static uint32_t script_at(int id) { return id >= 0 && id < s_nscripts ? s_scripts[id] : 0u; }
static void thr_clear(Thr *t) { memset(t, 0, sizeof *t); t->ls_frame = t->l_frame = -1; }
/* RayHouse_SelectScript 0x1CC320: the Stage Select reel 0xE, Sparring
 * (and DOA2U's attract demo) 0x11, a fight 0x10. Cutscene scripts 0xE /
 * 0xF are DOA2U's Story intros: DOA3 runs its own. */
static int script_choice(void)
{
    unsigned mode = MEM8(A_GAME_MODE);
    if (mode == 1) return 0xE;
    if (mode == 7 || mode == 11 || mode == 0) return 0x11;
    return 0x10;
}
static void script_select(int id)
{
    int i;
    for (i = 0; i < N_THR; i++) thr_clear(&s_thr[i]);
    s_script_id = id;
    s_thr[0].ptr = script_at(id);
    s_thr[0].state = 2;
}
/* ScriptOp_SetSpot 0x1CC220 */
static void op_spot(uint32_t p)
{
    uint16_t i = (uint16_t)xu(p + 4u), mode = (uint16_t)xu(p + 8u), col = (uint16_t)xu(p + 0x14u);
    if (i < N_SPOT && mode < 0xE && col < 0xB) {
        Spot *s = &s_spot[i];
        s->mode = mode; s->idx = (uint16_t)xu(p + 0xCu); s->x4a = 0; s->frame = 0;
        s->dur = (uint16_t)xu(p + 0x18u); s->col = col; s->tex = (uint16_t)xu(p + 0x10u);
    }
}
/* ScriptOp_SetFixture 0x1CC2A0 */
static void op_fixture(uint32_t p)
{
    uint16_t i = (uint16_t)xu(p + 4u), mode = (uint16_t)xu(p + 8u), col = (uint16_t)xu(p + 0x10u);
    if (i < N_FMODE && mode < 6 && col < 0xB) {
        FMode *m = &s_fm[i];
        m->mode = mode; m->base = (int32_t)(uint16_t)xu(p + 0xCu); m->frame = 0;
        m->dur = (uint16_t)xu(p + 0x14u); m->col = col;
    }
}
/* RayHouse_RunScripts 0x1D1630 (the seek of SeekScripts 0x1D1BB0 is a
 * fast-forward here: script_seek) */
static void scripts_run(void)
{
    int i, n;
    for (i = 0; i < N_THR; i++) {
        Thr *t = &s_thr[i];
        if (t->state == 1) { t->counter = 0; t->state = 2; }
        else if (t->state == 3) t->state = 2;
    }
    for (i = 0; i < N_THR; i++) {
        Thr *t = &s_thr[i];
        for (n = 0; t->state == 2 && n < 4096; n++) {
            uint32_t p = t->ptr, w, op, len;
            int32_t p1;
            if (t->wait > 0) { t->wait--; break; }
            if (!p) { t->state = 4; break; }
            w = xu(p); op = w & 0xFFFFu; len = w >> 16;
            p1 = (int32_t)xu(p + 4u);
            if (op == 0 || op >= 0x12u) {   /* return */
                if (!t->ret) t->state = 0;
                else { t->ptr = t->ret; t->ret = 0; }
                continue;
            }
            switch (op) {
            default:   /* 1, 4 */
                break;
            case 2:
                t->wait = p1; t->state = 3;
                if (p1 > 0) t->wait = p1 - 1;
                break;
            case 3:
                if (t->counter < p1) { t->wait = p1 - t->counter; t->state = 3; }
                break;
            case 5: {
                const Thr *o = p1 >= 0 && p1 < N_THR ? &s_thr[p1] : t;
                if (o != t && o->state != 0 && o->state != 4) { t->state = 3; continue; }
                break;
            }
            case 6:
                t->ptr = p + len * 4u; t->loop = t->ptr; t->ls_frame = t->counter;
                continue;
            case 7:
                if (!t->loop) t->state = 4;
                else { t->ptr = t->loop; t->l_frame = t->counter; }
                continue;
            case 8: {
                Thr *o = p1 >= 0 && p1 < N_THR ? &s_thr[p1] : t;
                o->ptr = script_at((int)xu(p + 8u)); o->state = 1;
                o->counter = 0; o->wait = 0; o->loop = 0; o->ret = 0; o->ls_frame = o->l_frame = -1;
                if (o == t) continue;
                break;
            }
            case 9:
                t->ret = p + len * 4u; t->ptr = script_at(p1);
                continue;
            case 0xA:
                lift_preset(p1, 0.0f);
                break;
            case 0xB: {
                int8_t k = (int8_t)p1;
                int32_t fr = (int32_t)xu(p + 0x10u);
                if (k >= 0 && k < 4) {
                    LFade *l = &s_lf[k];
                    l->from = (uint8_t)xu(p + 8u); l->to = (uint8_t)xu(p + 0xCu);
                    if ((float)fr <= 0.0f) l->rate = l->t = 0.0f;
                    else { l->rate = 1.0f / (float)fr; l->t = 0.0f; }
                }
                break;
            }
            case 0xC: {
                int32_t fr = (int32_t)xu(p + 0xCu);
                s_fogb.from = (uint8_t)p1; s_fogb.to = (uint8_t)xu(p + 8u);
                if (0.0f < (float)fr) { s_fogb.rate = 1.0f / (float)fr; s_fogb.t = 0.0f; }
                else s_fogb.rate = s_fogb.t = 0.0f;
                break;
            }
            case 0xD: {
                int8_t k = (int8_t)p1;
                int32_t fr = (int32_t)xu(p + 0x10u);
                if (k >= 0 && k < N_FIX) {
                    Fix *f = &s_fix[k];
                    f->from = (uint8_t)xu(p + 8u); f->to = (uint8_t)xu(p + 0xCu);
                    if ((float)fr <= 0.0f) f->rate = f->t = 0.0f;
                    else { f->rate = 1.0f / (float)fr; f->t = 0.0f; }
                }
                break;
            }
            case 0xE:
                op_spot(p);
                break;
            case 0xF: {
                int8_t k = (int8_t)p1;
                int32_t fr = (int32_t)xu(p + 0x18u);
                if (k >= 0 && k < N_GLOW) {
                    Glow *g = &s_glow[k];
                    g->a0 = (float)(int32_t)xu(p + 0xCu) * 0.001f; g->from = (uint8_t)xu(p + 8u);
                    g->to = (uint8_t)xu(p + 0x10u); g->a1 = (float)(int32_t)xu(p + 0x14u) * 0.001f;
                    if ((float)fr <= 0.0f) g->rate = g->t = 0.0f;
                    else { g->rate = 1.0f / (float)fr; g->t = 0.0f; }
                }
                break;
            }
            case 0x10:
                op_fixture(p);
                break;
            case 0x11: {
                int32_t v = p1 < 0 ? 0 : p1 > 0x3FFF ? 0x3FFF : p1;
                s_hinge[0].frame = s_hinge[1].frame = (uint16_t)v;
                break;
            }
            }
            if (t->state == 2 || t->state == 3) t->ptr = p + len * 4u;   /* skip */
            if (t->state == 3) break;
        }
        if (t->state == 2 || t->state == 3 || t->state == 0) t->counter++;
    }
}

/* ── the spotlights (+0x74) ───────────────────────────────────────────── */
static void rig_matrix(int i)   /* base * T(pos) * RotY(+0x14) * RotX(+0x10) * RotX(+0x20) */
{
    const uint8_t *r = s_rigs[i];
    d2s_w = s_base;
    d2s_w_translate(RF(r, 0), RF(r, 4), RF(r, 8));
    d2s_w_rot_y(deg(RF(r, 0x14)));
    d2s_w_rot_x(deg(RF(r, 0x10)));
    d2s_w_rot_x(deg(RF(r, 0x20)));
}
static float spot_t(const Spot *s) { return s->dur ? clamp01((float)s->frame / (float)s->dur) : 1.0f; }
static const float *spot_pos(unsigned i) { return s_spot_pos[i < 41 ? i : 0]; }
/* the modes' common end (C, D, F-J): the palette colour and the
 * intensity ramp; a colour index past the palette leaves both */
static void spot_ramp(Spot *s)
{
    float t;
    if (s->col >= 11) return;
    memcpy(s->c, s_pal[s->col], 12);
    if (s->dur == 0) { s->k = 1.0f; return; }
    t = (float)s->frame / (float)s->dur;
    if (t > 1.0f) s->k = 0.0f;
    else if (t < 0.0f) s->k = 0.0f;
    else if (t < 0.25f) s->k = t * 4.0f;
    else if (t > 0.75f) s->k = (1.0f - t) * 4.0f;
    else s->k = 1.0f;
}
static void spot_circle(Spot *s, int dir)   /* SpotMotion_F / _G */
{
    unsigned i = s->idx & 0xFFu;
    if (i > 0x18 && i < 0x29) {
        float r = i < 0x21 ? 2.5f : 4.5f;
        int32_t a = (int32_t)((i < 0x21 ? i - 0x19 : i - 0x21) * 0x2000u);
        a += (int32_t)(spot_t(s) * 360.0f * (float)dir * 182.04445f);
        s->t[0] = d2s_fx_cos16(a) * r;
        s->t[1] = 1.0f;
        s->t[2] = -(d2s_fx_sin16(a) * r);
    }
    spot_ramp(s);
}
/* RayHouse_UpdateSpotlights 0x1CD650 */
static void spots_step(void)
{
    static const float k_lamp[3] = { 0.0f, 0.0f, 3.8755f };
    int i, k;
    for (i = 0; i < 4; i++) { rig_matrix(i); w_point(k_lamp, s_spot[i].o); }
    for (i = 0; i < N_SPOT; i++) {
        Spot *s = &s_spot[i];
        unsigned lo = s->idx & 0xFFu;
        switch (s->mode) {
        case 0:   /* A */
            if (s->idx < 0x29) memcpy(s->t, spot_pos(s->idx), 12);
            if (s->col < 11) { memcpy(s->c, s_pal[s->col], 12); s->k = 0.0f; }
            break;
        case 1:   /* B */
            if (lo < 0x29) {
                const float *p = spot_pos(lo);
                if (s->frame < s->dur) {
                    float f = 1.0f / ((float)s->dur - (float)s->frame);
                    for (k = 0; k < 3; k++) s->t[k] += (p[k] - s->t[k]) * f;
                } else memcpy(s->t, p, 12);
            }
            if (s->col < 11) { memcpy(s->c, s_pal[s->col], 12); s->k = 0.0f; }
            break;
        case 2:   /* C: from P through the centre to -P, eased */
            if (lo < 0x29) {
                const float *p = spot_pos(lo);
                if (s->dur == 0) memcpy(s->t, p, 12);
                else {
                    float f = (cosf((spot_t(s) + 1.0f) * 3.1415927f) + 1.0f) * 0.5f * -2.0f;
                    for (k = 0; k < 3; k++) s->t[k] = f * p[k] + p[k];
                }
            }
            spot_ramp(s);
            break;
        case 3:   /* D: P * (1 - t) */
            if (lo < 0x29) {
                const float *p = spot_pos(lo);
                if (s->dur == 0) memcpy(s->t, p, 12);
                else { float f = 1.0f - spot_t(s); for (k = 0; k < 3; k++) s->t[k] = p[k] * f; }
            }
            spot_ramp(s);
            break;
        case 4: {   /* E: P * t */
            float kk = 1.0f;
            if (lo < 0x29) {
                const float *p = spot_pos(lo);
                if (s->dur == 0) memcpy(s->t, p, 12);
                else { float f = spot_t(s); for (k = 0; k < 3; k++) s->t[k] = p[k] * f; }
            }
            if (s->col < 11) {
                memcpy(s->c, s_pal[s->col], 12);
                if (s->dur) { float t = (float)s->frame / (float)s->dur; if (0.75f < t) kk = (1.0f - t) * 4.0f; }
                s->k = kk;
            }
            break;
        }
        case 5: spot_circle(s, -1); break;   /* F */
        case 6: spot_circle(s, 1); break;    /* G */
        case 0xB:   /* H */
            if (lo < 0x29) memcpy(s->t, spot_pos(lo), 12);
            spot_ramp(s);
            break;
        case 0xC: {   /* I: from P[lo] to P[hi] */
            unsigned hi = s->idx >> 8;
            if (lo < 0x29 && hi < 0x29) {
                if (s->dur == 0) memcpy(s->t, spot_pos(hi), 12);
                else {
                    float f = spot_t(s);
                    const float *a = spot_pos(lo), *b = spot_pos(hi);
                    for (k = 0; k < 3; k++) s->t[k] = (b[k] - a[k]) * f + a[k];
                }
            }
            spot_ramp(s);
            break;
        }
        case 0xD:   /* J: the mirror ball */
            s->t[0] = 0.0f; s->t[1] = lift_y() + 8.0f; s->t[2] = 0.0f;
            spot_ramp(s);
            break;
        default:
            break;
        }
        s->frame++;
    }
}
/* RayHouse_UpdateMirrorBallSparkles 0x1CB730 */
static void sparkles_step(void)
{
    float ly = lift_y();
    int i, j;
    for (j = 0; j < 4; j++) if (s_spk[j].n > -1) s_spk[j].n--;
    for (i = 0; i < N_SPOT; i++) {
        const Spot *s = &s_spot[i];
        if (s->mode != 0xD || s->frame >= s->dur || !(0.8f < s->k) || (int)rnd() % 30 != 0) continue;
        for (j = 0; j < 4; j++) {
            Sparkle *p = &s_spk[j];
            int32_t a;
            float r;
            if (p->n >= 0) continue;
            p->n = p->dur = 8;
            p->col = (ftol8(s->c[0] * 63.0f + 192.0f) << 16) | (ftol8(s->c[1] * 63.0f + 192.0f) << 8) | ftol8(s->c[2] * 63.0f + 192.0f);
            a = (int32_t)(rnd() << 1);
            (void)rnd();
            r = d2s_fx_cos16(a) * 0.81824994f;
            p->p[1] = d2s_fx_sin16(a) * 0.81824994f + ly + 8.3591f;
            p->p[0] = d2s_fx_cos16(a) * r;
            p->p[2] = d2s_fx_sin16(a) * r;
            p->p[3] = 1.0f;
            p->size = rndf() + 0.5f;
        }
    }
}

/* ── light fades, fixtures, glows, glare sets ─────────────────────────── */
static void lfades_step(void)   /* RayHouse_UpdateLightFades 0x1CDA90 */
{
    int i;
    for (i = 0; i < 4; i++) {
        LFade *l = &s_lf[i];
        l->t = clamp01(l->t + l->rate);
        pal_lerp(l->c, l->from, l->to, l->t);
    }
}
static void fix_colours_step(void)   /* RayHouse_UpdateFixtureColours 0x1CEA60 */
{
    int i;
    for (i = 0; i < N_FIX; i++) {
        Fix *f = &s_fix[i];
        float t = clamp01(f->t + f->rate);
        if (t != f->t || f->rate == 0.0f) { f->t = t; pal_lerp(f->c, f->from, f->to, t); }
    }
}
static void glows_step(void)   /* RayHouse_UpdateFloorGlows 0x1CF050 */
{
    int i;
    for (i = 0; i < N_GLOW; i++) s_glow[i].t = clamp01(s_glow[i].t + s_glow[i].rate);
}
/* RayHouse_UpdateFixtureModes 0x1D1330 (modes A-D 0x1D0C30 / 0x1D0DD0 / 0x1D0F70 / 0x1D1150) */
static void fmodes_step(void)
{
    int i, k;
    for (i = 0; i < N_FMODE; i++) {
        FMode *m = &s_fm[i];
        if (m->mode == 0) {
            m->count = 0;
            if (m->col < 11) { memcpy(m->rgb, s_pal[m->col], 12); m->a = 0.0f; }
        } else if (m->mode >= 1 && m->mode <= 4) {
            float t = m->dur ? clamp01((float)m->frame / (float)m->dur) : 0.0f, loc;
            int32_t ang = m->base + (int32_t)(t * 1440.0f * 182.04445f), tilt, step;
            int down = m->mode == 2 || m->mode == 4;
            if (m->mode <= 2) { m->count = 6; tilt = 0x2000; step = down ? -0x4E38 : 0x4E38; }
            else {
                m->count = 5;
                tilt = (int32_t)(int64_t)((d2s_fx_sin16((int32_t)(t * 360.0f * 182.04445f)) * 45.0f + 90.0f) * 182.04445f);
                step = down ? -0x1555 : 0x1555;
            }
            for (k = 0; k < m->count; k++) {
                float ct = d2s_fx_cos16(tilt);
                m->p[k][1] = d2s_fx_sin16(tilt) + m->c[1];
                m->p[k][0] = ct * d2s_fx_cos16(ang) + m->c[0];
                m->p[k][2] = down ? m->c[2] - ct * d2s_fx_sin16(ang) : ct * d2s_fx_sin16(ang) + m->c[2];
                ang += step;
            }
            if (m->col < 11) memcpy(m->rgb, s_pal[m->col], 12);
            loc = t < 0.05f ? t * 20.0f : t > 0.95f ? (1.0f - t) * 20.0f : 1.0f;
            m->phase += 0x4000;
            m->a = (d2s_fx_cos16(m->phase) + 1.0f) * loc * 0.5f;
        }
        m->frame++;
    }
}

/* ── texture swaps (+0x90): RayHouse_RandomTextureSwaps 0x1CDF30 ────────── */
static uint32_t obj_tex(uint32_t obj)   /* the first material's first stage texture */
{
    uint32_t m = obj + 0x60u;
    if (!obj || !MEM32(m) || !MEM32(m + 4u)) return 0;
    return MEM32(m + 0x68u) ? MEM32(m + 0x6Cu) : 0u;
}
static void swaps_step(void)
{
    int i;
    for (i = 0; i < N_SWAP; i++) {
        Swap *w = &s_swap[i];
        if (--w->timer < 1) {
            const SwapSet *set;
            w->timer = (int16_t)((int)rnd() % 0xF0 + 0x78);
            d2s_fx_set_texture(d2s_obj_at(w->a), 1, w->btex);   /* A takes B's */
            /* the 15 sets' unlock flags (Bayman, Hitomi, Tengu) are 0 in
             * DOA2.xbe's table: every set is open, as with everything unlocked */
            set = s_nsets ? &s_sets[(int)rnd() % s_nsets] : NULL;
            if (set && set->n) {
                w->btex = d2s_tex_at(set->tex[rnd() % set->n]);
                d2s_fx_set_texture(d2s_obj_at(w->b), 1, w->btex);
            } else (void)rnd();
            w->t = 0.0f;
        }
        w->t = clamp01(w->t + 0.0625f);
    }
    d2s_fx_uv_scroll(d2s_obj_at(0x29), 0.0f, 0.00390625f);
    if ((++s_scroll_n & 0xFFu) == 0) d2s_fx_uv_scroll(d2s_obj_at(0x29), 0.0f, -1.0f);
}

/* ── the hinged rigs: RayHouse_WinposeSequence 0x1CE210 ───────────────── */
static int match_decided(void)
{
    unsigned need = MEM8(A_ROUNDS_NEED), w0 = MEM8(D2S_PLAYERS + P_WINS), w1 = MEM8(D2S_PLAYERS + 0x68u + P_WINS);
    return need != 0 && (w0 >= need || w1 >= need);
}
/* StartRumbleNoSource(f, id, 7, 0, 1) for f 0-3 (RayHouse_WinposeSequence) */
static void rumble_all(uint16_t id)
{
    int f;
    for (f = 0; f < 4; f++) d2s_fx_rumble_start(f, id, NULL, 7, 0, 1);
}
static void winpose_step(void)
{
    int i, se_down = 0, se_up = 0;
    int win = MEM8(A_PHASE) == 4 && MEM8(A_GAME_MODE) != 1;
    int menu = MEM8(A_GAME_MODE) == 1 && (d2s_fighter_shown(0) || d2s_fighter_shown(1));
    for (i = 0; i < 2; i++) {
        Hinge *h = &s_hinge[i];
        float x = h->swing + h->vel;
        h->swing = x;
        h->vel = (h->vel - x * 0.00125f) * 0.995f;
        if (h->swing > 1.0f) { h->swing = 1.0f; h->vel = 0.0f; }
        if (h->swing < -1.0f) { h->swing = -1.0f; h->vel = 0.0f; }
        if ((win && match_decided()) || (!win && menu)) {
            /* counting down: the rig rises back; on its first frame DOA2U
             * rumbles 0x864 on the four pads (StartRumbleNoSource(f, 0x864,
             * 7, 0, 1), 0x1CE444) */
            unsigned f = h->frame;
            if (f > 300u) f = 300u;
            if (f == 300u) { se_down = 1; if (!s_ff) rumble_all(0x864); }
            h->frame = (uint16_t)((int)f - 1 < 0 ? 0 : (int)f - 1 > 299 ? 299 : (int)f - 1);
        } else if (h->frame < 0x3FFF) {
            /* counting up: the rig comes down; at 0x11E DOA2U shakes the
             * camera (SetShake(current, 4), 0x1CE334: d2s_fx_shake, rollback.488)
             * and, out of replays, rumbles 0x863 on the four pads (0x1CE360) */
            if (h->frame == 1) se_up = 1;
            if (h->frame == 0x11E && !s_ff) { d2s_fx_shake_set(4); if (!d2s_replay()) rumble_all(0x863); }
            h->frame++;
        }
    }
    if (s_ff) return;
    if (se_down) d2s_se_trigger(0x14F, NULL);
    if (se_up) d2s_se_trigger(0x14E, NULL);
}

/* ── particles: RayHouse_ParticlePool_* (0x1CB920-0x1D0BC0) ───────────── */
static Part *part_new(void)
{
    int i;
    for (i = 0; i < N_PART; i++) if (!s_part[i].alive) { memset(&s_part[i], 0, sizeof s_part[i]); s_part[i].alive = 1; return &s_part[i]; }
    return NULL;
}
/* _SpawnA 0x1CBD00 (init 0x1CB920): sparks, falling and bouncing */
static void spawn_a(uint32_t obj, const float *p, const float *v, float scale, uint16_t life)
{
    Part *q = part_new();
    if (!q) return;
    memcpy(q->p, p, 12); memcpy(q->v, v, 12);
    q->acc[0] = 0.0f; q->acc[1] = -0.002f; q->acc[2] = 0.0f;
    q->life = life; q->scale0 = q->scale = scale;
    q->billboard = q->flicker = q->sjit = q->additive = q->bounce = 1;
    q->obj = obj;
}
/* _SpawnRandomSpin 0x1CBDF0 (init 0x1CB9C0): the shockwave */
static void spawn_spin(uint32_t obj, const float *p, float scale, uint16_t life)
{
    Part *q = part_new();
    if (!q) return;
    memcpy(q->p, p, 12);
    q->a28 = (uint16_t)(rnd() << 1);
    q->scale0 = q->scale = scale; q->life = life; q->dist = 0.5f;
    q->billboard = q->eyerel = q->flicker = 1;
    q->obj = obj;
}
/* _SpawnFull 0x1CBEB0 (init 0x1CBA70): debris */
static void spawn_full(uint32_t obj, const float *p, const float *v, uint16_t a24, uint16_t a26, int16_t s2a, int16_t s2c,
                       uint16_t delay, uint16_t life)
{
    Part *q = part_new();
    if (!q) return;
    memcpy(q->p, p, 12); memcpy(q->v, v, 12);
    q->acc[0] = 0.0f; q->acc[1] = d2s_u2f(0xBB23D70Au); q->acc[2] = 0.0f;
    q->a24 = a24; q->a26 = a26; q->s2a = s2a; q->s2c = s2c;
    q->delay = delay; q->life = life; q->scale0 = q->scale = 1.0f; q->dist = 1.0f;
    q->obj = obj;
}
/* _Update 0x1D0A90 / RayHouse_MoveParticle 0x1D07D0 */
static void particles_step(void)
{
    int i;
    for (i = 0; i < N_PART; i++) {
        Part *q = &s_part[i];
        float q3;
        if (!q->alive) continue;
        if (q->delay > 0) { q->delay--; continue; }
        q->p[0] += q->v[0]; q->p[1] += q->v[1]; q->p[2] += q->v[2];
        q->v[0] += q->acc[0]; q->v[2] += q->acc[2]; q->v[1] += q->acc[1];
        if (q->bounce && q->v[1] < 0.0f && q->p[1] < 1.0f) q->v[1] *= -0.5f;
        q->a24 = (uint16_t)(q->a24 + q->s2a); q->a26 = (uint16_t)(q->a26 + q->s2c); q->a28 = (uint16_t)(q->a28 + q->s2e);
        q->age++;
        q3 = (float)q->life * 0.75f;
        q->alpha = (float)q->age < q3 ? 1.0f : clamp01(1.0f - ((float)q->age - q3) / ((float)q->life * 0.25f));
        if (q->flicker) q->alpha *= rndf() * 0.45f + 0.5f;
        q->scale = q->sjit ? (rndf() * 0.8f + 0.6f) * q->scale0 : q->scale0;
        if (q->age >= q->life) q->alive = 0;
    }
}
/* _Draw 0x1CBFB0 / RayHouse_DrawParticle 0x1CBB30 (world space) */
static void particles_draw(void)
{
    int i;
    for (i = 0; i < N_PART; i++) {
        const Part *q = &s_part[i];
        if (!q->alive || q->delay > 0 || !(q->alpha > 0.0f)) continue;
        w_ident();
        if (q->eyerel) {
            float d[3];
            sub3(d, q->p, d2s_eye); setlen3(d, q->dist);
            d2s_w_translate(d2s_eye[0] + d[0], d2s_eye[1] + d[1], d2s_eye[2] + d[2]);
            d2s_danger_ko();   /* 0x1CBBAC: DOA2U's 0x87D22C = 2 */
        } else d2s_w_translate(q->p[0], q->p[1], q->p[2]);
        if (q->billboard) { d2s_w_rot_y(d2s_yaw); d2s_w_rot_x((uint32_t)-(int32_t)d2s_pitch); }
        else { d2s_w_rot_y(q->a26); d2s_w_rot_x(q->a24); }
        d2s_w_rot_z(q->a28);
        d2s_w_scale(q->scale);
        d2s_set_blend(0x302, q->additive ? 1u : 0x303u);
        d2s_draw_alpha(q->obj, q->alpha);
    }
    d2s_set_blend(0x302, 0x303);
}

/* ── the wall breaks: RayHouse_ProcessWallBreaks 0x1D0200 ─────────────── */
static const uint8_t *wall_pt(int i) { return s_wall[i]; }
/* RayHouse_SpawnFixtureDebris 0x1CFF80 */
static void fixture_debris(int fx)
{
    const uint8_t *f = s_fix_t[fx];
    float ry = RF(f, 0xC);
    int i;
    d2s_w = s_base;
    d2s_w_translate(RF(f, 0), RF(f, 4), RF(f, 8));
    d2s_w_rot_y(deg(ry));
    for (i = 0; i < 18; i++) {
        const uint8_t *e = s_debris[i];
        float p[3], v[3] = { 0, 0, 0 };
        unsigned r1, r2, r3;
        w_point((const float *)e, p);
        r1 = rnd(); r2 = rnd(); r3 = rnd();
        spawn_full(RU16(e, 0x10), p, v, (uint16_t)(int32_t)(RF(e, 0xC) * 182.04445f), (uint16_t)(int32_t)(ry * 182.04445f),
                   (int16_t)((r3 & 0x3F) - 0x20), (int16_t)((r2 & 0x3F) - 0x20), (uint16_t)(r1 & 0x1F), 0x50);
    }
    for (i = 0; i < 64; i++) {
        float l[3], p[3], v[3];
        unsigned r1, r2;
        l[0] = 0.55f;
        l[1] = ((rndf() - 0.5f) + 1.0f) * 2.0f;
        l[2] = rndf() - 0.5f;
        w_point(l, p);
        v[0] = (rndf() - 0.5f) * 0.1f; v[1] = 0.0f; v[2] = (rndf() - 0.5f) * 0.01f;
        w_dir(v);
        r1 = rnd(); r2 = rnd();
        spawn_full(0xA, p, v, 0x4000, 0x4000, (int16_t)((r2 & 0x3FF) - 0x200), (int16_t)((r1 & 0x3FF) - 0x200), 0, 0x3C);
    }
}
/* one fighter's break: path 1 (WallSplatState 4 / over the wall / wall
 * throw), path 2 (GroundSlamType 2) */
static void wall_break(int f, int path)
{
    float pos[3], best = 10000.0f, sp[3], n[3], up[3] = { 0, 1, 0 }, side[3];
    const uint8_t *w = NULL;
    int i, kind, idx;
    memcpy(pos, (const void *)XBOX_PTR(D2S_PLAYERS + (uint32_t)f * 0x68u + 4u), 12);
    for (i = 0; i < N_WALL; i++) {
        float d = dist3(pos, (const float *)s_wall[i]);
        if (d < best) { best = d; w = s_wall[i]; }
    }
    if (!w) return;
    kind = RU8(w, 0x20); idx = (int8_t)RU8(w, 0x21);
    if (idx < 0 || idx >= N_FIX) return;
    if (path & 1) {
        if (kind == 0) {
            Fix *fx = &s_fix[idx];
            int8_t s = fx->state;
            if (s < 3) fx->state = (int8_t)(s + 1);
            if (s != fx->state && !s_ff) {
                if (s == 0) { d2s_se_emitter_pos(0x2A6, (const float *)w); d2s_se_trigger(0x14B, NULL); }   /* rollback.492: emitter 0x2A6, as 0x1D0200 */
                else if (s == 1) { fixture_debris(idx); d2s_se_emitter_pos(0x2A7, (const float *)w); d2s_se_trigger(0x14C, NULL); }
            }
        } else if (kind == 1) {
            if (s_child[idx].count < 15) s_child[idx].count++;
        }
    } else {
        if (kind == 0) {
            Fix *fx = &s_fix[idx];
            if (fx->state == 0) { fx->state = 1; if (!s_ff) { d2s_se_emitter_pos(0x2A6, (const float *)w); d2s_se_trigger(0x14B, NULL); } }
        }
        if (kind == 1) {
            if (s_child[idx].count == 0) s_child[idx].count = 1;
            s_hinge[s_child[idx].hinge & 1].vel = 0.05f;   /* the wobble (0x73E4C0) */
        }
    }
    if (s_ff) return;
    /* the shockwave, 192 sparks and SE 0x14D */
    sp[0] = RF(w, 0); sp[2] = RF(w, 8);
    if (kind == 0) { float b[3]; d2s_bone_pos(f, 0, b); sp[1] = b[1]; } else sp[1] = 2.3f;
    memcpy(n, w + 0x10, 12);
    cross3(n, up, side); norm3(side);
    spawn_spin(0x88, sp, 3.0f, 0x18);
    for (i = 0; i < 0xC0; i++) {
        float p[3], v[3], sc, s13;
        uint32_t obj;
        unsigned r;
        p[0] = sp[0]; p[1] = sp[1]; p[2] = sp[2];
        p[1] = (rndf() - 0.5f) + p[1];
        s13 = rndf() - 0.5f;
        p[0] = side[0] * s13 + p[0];
        p[2] = side[2] * s13 + p[2];
        v[0] = (rndf() - 0.5f) + n[0];
        v[1] = (rndf() - 0.5f) * 1.5f + n[1];
        v[2] = (rndf() - 0.5f) + n[2];
        setlen3(v, rndf() * 0.07f + 0.005f);
        r = rnd() & 3u;
        obj = r == 1 ? 0x86u : r == 2 ? 0x87u : 0x85u;
        sc = rndf() * 0.75f + 0.5f;
        if (obj == 0x85u) sc *= 0.5f;
        spawn_a(obj, p, v, sc, (uint16_t)((rnd() & 0x1F) + 0x18));
    }
    d2s_se_trigger(0x14D, NULL);
}
static void breaks_step(void)
{
    int f;
    for (f = 0; f < 2; f++) {
        uint8_t p = s_pend[f];
        s_pend[f] = 0;
        if (!p) continue;
        if (p & 1) wall_break(f, 1);
        else wall_break(f, 2);
        s_trig_rec |= (uint8_t)(p << (f * 2));
    }
}

/* ── the frame's logic: RayHouse_Tick 0x1D35B0 ────────────────────────── */
static void logic_step(void)
{
    scripts_run();
    breaks_step();
    lift_step();
    lfades_step();
    spots_step();
    s_fogb.t = clamp01(s_fogb.t + s_fogb.rate);
    s_glare_v -= 0.006f;
    if (s_glare_v < -1.0f) s_glare_v += 1.0f;
    if (!s_ff) sparkles_step();
    fmodes_step();
    if (!s_ff) swaps_step();
    winpose_step();
    fix_colours_step();
    if (!s_ff) particles_step();
    glows_step();
    s_sframe++;
}

/* Init (0x1D3870): every round (StageWorkReset), the light show from its start */
static void stage_reset(int id)
{
    int i;
    s_cam_idx = -1;
    spots_reset();
    s_fogb.rate = 1.0f / 120.0f; s_fogb.from = s_fogb.to = 0; s_fogb.t = 0.0f;
    s_lift.ang = 0; s_lift.a = 1.0f; lift_preset(1, 0.0f);   /* RayHouse_ApplyFog 0x1D37A0 */
    lfades_reset();
    hinged_reset();
    fixtures_reset();
    for (i = 0; i < 4; i++) s_spk[i].n = -1;
    fmodes_reset();
    glows_reset();
    particles_reset();
    script_select(id);
    s_fade = 1.0f;
    s_glare_v = 0.0f;
    s_sframe = 0;
    s_pend[0] = s_pend[1] = 0;
    s_trig_rec = 0;
    s_ntfq = 0;
}
/* The frame logic's state (all that logic_step changes but the particles,
 * the texture swaps and their UV scroll): the seek's checkpoint, and the
 * live state kept aside while the KO replay plays (2026-12-22). */
typedef struct {
    Spot spot[N_SPOT];
    LFade lf[4];
    Sparkle spk[4];
    Fix fix[N_FIX];
    Glow glow[N_GLOW];
    FMode fm[N_FMODE];
    Thr thr[N_THR];
    Hinge hinge[2];
    Child child[N_CHILD];
    uint8_t fogb[sizeof s_fogb], lift[sizeof s_lift];
    int script_id;
    unsigned sframe;
    float glare_v;
    uint32_t rng;
} Snap;
static void snap_take(Snap *n)
{
    memcpy(n->spot, s_spot, sizeof s_spot); memcpy(n->lf, s_lf, sizeof s_lf); memcpy(n->spk, s_spk, sizeof s_spk);
    memcpy(n->fix, s_fix, sizeof s_fix); memcpy(n->glow, s_glow, sizeof s_glow); memcpy(n->fm, s_fm, sizeof s_fm);
    memcpy(n->thr, s_thr, sizeof s_thr); memcpy(n->hinge, s_hinge, sizeof s_hinge); memcpy(n->child, s_child, sizeof s_child);
    memcpy(n->fogb, &s_fogb, sizeof s_fogb); memcpy(n->lift, &s_lift, sizeof s_lift);
    n->script_id = s_script_id; n->sframe = s_sframe; n->glare_v = s_glare_v; n->rng = s_rng;
}
static void snap_put(const Snap *n)
{
    memcpy(s_spot, n->spot, sizeof s_spot); memcpy(s_lf, n->lf, sizeof s_lf); memcpy(s_spk, n->spk, sizeof s_spk);
    memcpy(s_fix, n->fix, sizeof s_fix); memcpy(s_glow, n->glow, sizeof s_glow); memcpy(s_fm, n->fm, sizeof s_fm);
    memcpy(s_thr, n->thr, sizeof s_thr); memcpy(s_hinge, n->hinge, sizeof s_hinge); memcpy(s_child, n->child, sizeof s_child);
    memcpy(&s_fogb, n->fogb, sizeof s_fogb); memcpy(&s_lift, n->lift, sizeof s_lift);
    s_script_id = n->script_id; s_sframe = n->sframe; s_glare_v = n->glare_v; s_rng = n->rng;
    s_pend[0] = s_pend[1] = 0;
    s_trig_rec = 0;
}
/* the seek's checkpoint: the light show CK_BACK frames before the last
 * seek's target, so a rewind (a seek every played frame) fast-forwards
 * from there, not from the round's start. Valid for one round (round_reset). */
#define CK_BACK 600u
static Snap s_ck;
static int s_ck_ok;
static void round_reset(int id) { stage_reset(id); s_ck_ok = 0; }

/* SeekScripts 0x1D1BB0 replaces the threads' state with frame `fr`'s by
 * replaying the script with each op's elapsed frames; here the logic runs
 * from the round's start (or the checkpoint) to `fr` (no particles,
 * sounds or random swaps). The light show is deterministic (no Random
 * outside the sparkles, swaps and break effects, which a seek leaves out). */
static void script_seek(int id, unsigned fr)
{
    unsigned i, from = 0, at;
    int32_t ang = s_lift.ang;
    uint8_t st[N_FIX], cnt[N_CHILD];
    for (i = 0; i < N_FIX; i++) st[i] = (uint8_t)s_fix[i].state;
    for (i = 0; i < N_CHILD; i++) cnt[i] = s_child[i].count;
    if (fr > 30000u) fr = 30000u;
    at = fr > CK_BACK ? fr - CK_BACK : 0u;
    if (s_ck_ok && s_ck.script_id == id && s_ck.sframe <= fr) {
        snap_put(&s_ck);
        from = s_ck.sframe;
        particles_reset();
        for (i = 0; i < 4; i++) s_spk[i].n = -1;
        if (at > from + CK_BACK) s_ck_ok = 0;   /* far ahead: a nearer checkpoint */
    } else {
        stage_reset(id);
        s_ck_ok = 0;
    }
    s_ff = 1;
    for (i = from; ; i++) {
        if (!s_ck_ok && i == at) { snap_take(&s_ck); s_ck_ok = 1; }
        if (i >= fr) break;
        logic_step();
    }
    s_ff = 0;
    for (i = 0; i < N_FIX; i++) s_fix[i].state = (int8_t)st[i];
    for (i = 0; i < N_CHILD; i++) s_child[i].count = cnt[i];
    s_lift.ang = ang;
}

/* ── load: RayHouse_CopyTablesAndFlags 0x1D3200 (Lifecycle 1) ─────────── */
static void scale_spheres(uint32_t obj, float s)   /* object 1's spheres x20 */
{
    uint32_t m;
    if (!obj) return;
    MEMF(obj + 0x5Cu) = MEMF(obj + 0x5Cu) * s;
    for (m = obj + 0x60u; MEM32(m) != 0 && MEM32(m + 4u); m = m + MEM32(m + 4u) * 4u) MEMF(m + 0x1Cu) = MEMF(m + 0x1Cu) * s;
}
static void fight_state(void);
static unsigned s_scaled_epoch[2];
static void stage_load(void)
{
    static const uint8_t k_a0[] = { 0x85, 0x86, 0x87, 0x88, 0x89, 3, 0x8A, 0x22, 0x92, 1, 8, 9, 4, 5 };
    static const uint8_t k_a1[] = { 0x98, 0x9B, 0x96, 0x97 };
    unsigned i, sl = MEM8(A_STAGE_BANK_INDEX) & 1u, ep = d2s_slot_epoch(sl);
    for (i = 0; i < sizeof k_a0; i++) d2s_fx_render_flags(d2s_obj_at(k_a0[i]), 1, 0);
    for (i = 0; i < sizeof k_a1; i++) d2s_fx_render_flags(d2s_obj_at(k_a1[i]), 1, 1);
    if (s_scaled_epoch[sl] != ep) {
        s_scaled_epoch[sl] = ep;
        scale_spheres(d2s_obj_at(1), 20.0f);
    }
    /* RayHouse_LoadDatCurves 0x1CE110: sections 1 (floats), 2-6 (u16) */
    for (i = 1; i <= 6; i++) s_curve[i] = d2s_fx_dat_section(i);
    fight_state();
}
/* the state DOA2U gives at a stage's load, so once a fight: the swapping
 * panels and the scenery's fades. DOA3 starts a fight on the copy its Stage
 * Select or its last fight loaded (d2s_take_fight_start), and they went on
 * from there until 2026-12-23 */
static void fight_state(void)
{
    unsigned i;
    for (i = 0; i < N_SWAP; i++) {
        Swap *w = &s_swap[i];
        const uint8_t *e = s_swap_t[i];
        memcpy(w->pos, e, 12);
        w->a = RU16(e, 0x10); w->b = RU16(e, 0x12);
        w->t = 1.0f;
        w->timer = (int16_t)((int)rnd() % 0xF0 + 0x78);
        w->btex = obj_tex(d2s_obj_at(w->b));
    }
    for (i = 0; i < N_SCEN; i++) s_scen[i].a = RF(s_scen_t[i], 0x30);
}

/* ── drawing ──────────────────────────────────────────────────────────── */
static void put(uint32_t id, float a)   /* DrawObjectEx(0x400, a) below 1, DrawOpaqueObject at 1 */
{
    if (id >= 0x280u) return;
    if (a < 1.0f) d2s_draw_alpha(id, a); else d2s_draw_opaque(id);
}
static void put_ex(uint32_t id, float a) { if (id < 0x280u) d2s_draw_alpha(id, a); }   /* DrawObjectEx(0x400, a), DrawObjectIfVisible */
static void put_first(uint32_t id, float a) { if (id < 0x280u) d2s_draw_ex(id, 0x100, a); }   /* DrawObjectEx(0x100, a): before the fighters' hair */
/* alpha +-= the camera rate as the eye is in front of (fp, n) */
static float cam_fade(float a, const float *fp, const float *n, int force_up)
{
    float d[3];
    sub3(d, d2s_eye, fp);
    a = (0.0f < dot3(d, n) || force_up) ? a + s_camrate : a - s_camrate;
    return clamp01(a);
}
/* RayHouse_DrawCameraFadeScenery 0x1CC520 */
static void draw_scenery(void)
{
    int i;
    d2s_w = s_base;
    for (i = 0; i < 3; i++) d2s_draw_opaque(s_opaque3[i]);
    for (i = 0; i < N_SCEN; i++) {
        Scen *s = &s_scen[i];
        int hi = s->high && d2s_eye[1] > 1.9f && d2s_target[1] > 1.9f;
        s->a = cam_fade(s->a, s->fp, s->n, hi);
        if (!(0.0f < s->a)) continue;
        d2s_w = d2s_world;
        d2s_w_translate(s->pos[0], s->pos[1] + 1.0f, s->pos[2]);
        d2s_w_rot_y(deg(s->ry));
        put(s->obj, s->a);
    }
}
/* RayHouse_DrawLightRigs 0x1CA740 */
static void draw_rigs(void)
{
    int i, j;
    for (i = 0; i < 4; i++) {
        D2SMat r;
        rig_matrix(i);
        r = d2s_w;
        d2s_draw_opaque(0x24);
        for (j = 0; j < 4; j++) {
            const uint8_t *e = s_rig_subs[j];
            d2s_w = r;
            d2s_w_translate(RF(e, 0), RF(e, 4), RF(e, 8));
            d2s_w_rot_y(deg(RF(e, 0x14)));
            d2s_draw_opaque(0x93);
        }
    }
}
/* RayHouse_DrawFadeObject94 0x1CAA50: the spot heads, aimed */
static void draw_heads(void)
{
    int i;
    for (i = 0; i < N_SPOT; i++) {
        const Spot *s = &s_spot[i];
        float r0[3] = { 1, 0, 0 }, r1[3], r2[3];
        D2SMat m;
        sub3(r1, s->o, s->t);
        cross3(r0, r1, r2);
        cross3(r1, r2, r0);
        norm3(r0); norm3(r1); norm3(r2);
        m_rows(&m, r0, r1, r2, s->o);
        d2s_w = m;
        if (s->ap < 0) d2s_draw_opaque(0x94);
        else {
            float a = s_scen[s->ap].a;
            if (a < 1.0f) { if (0.0f < a) d2s_draw_alpha(0x94, a); }
            else d2s_draw_opaque(0x94);
        }
    }
}
/* RayHouse_DrawLift 0x1CC850 */
static void draw_lift(void)
{
    s_lift.a = clamp01(9.0f <= d2s_eye[1] ? s_lift.a - s_camrate : s_lift.a + s_camrate);
    d2s_w = s_base;
    d2s_w_translate(0.0f, lift_y(), 0.0f);
    d2s_w_rot_y((uint32_t)s_lift.ang);
    put(0x25, s_lift.a);
}
/* RayHouse_DrawFadeObjects20_29 0x1CB1B0 */
static void draw_swaps(void)
{
    int i;
    for (i = 0; i < N_SWAP; i++) {
        const Swap *w = &s_swap[i];
        d2s_w = s_base;
        d2s_w_translate(w->pos[0], w->pos[1], w->pos[2]);
        if (0.0f < 1.0f - w->t) put_first(w->a, 1.0f - w->t);
        if (0.0f < w->t) put_first(w->b, w->t);
    }
    d2s_w = s_base; put_first(0x20, 1.0f);
    d2s_w = s_base; put_first(0x29, 0.5f);
}
/* the hinge's swing about its pivot */
static void swing_matrix(const Hinge *h, D2SMat *o)
{
    w_ident();
    d2s_w_translate(h->piv[0], h->piv[1], h->piv[2]);
    d2s_w_rot_y(deg(h->pyaw));
    d2s_w_rot_x(deg(h->swing * 0.6f));
    d2s_w_rot_y(deg(-h->pyaw));
    d2s_w_translate(-h->piv[0], -h->piv[1], -h->piv[2]);
    *o = d2s_w;
}
static float curve_f(unsigned frame) { return s_curve[1] && frame < 300u ? MEMF(s_curve[1] + frame * 4u) : 0.0f; }
static uint16_t curve_h(unsigned sec, unsigned frame) { return sec <= 6 && s_curve[sec] && frame < 300u ? MEM16(s_curve[sec] + frame * 2u) : 0u; }
/* RayHouse_UpdateHingedObjects 0x1CE490 */
static void draw_hinged(void)
{
    D2SMat sw, base2;
    int i;
    for (i = 0; i < 2; i++) {
        Hinge *h = &s_hinge[i];
        swing_matrix(h, &sw);
        d2s_w = s_base;
        w_mul_rh(&sw);
        if (h->frame < 300) d2s_w_translate(0.0f, curve_f(h->frame), 0.0f);
        h->a = cam_fade(h->a, h->fp, h->n, 0);
        if (0.0f < h->a) {
            d2s_w_translate(h->pos[0], h->pos[1], h->pos[2]);
            d2s_w_rot_y(deg(h->ry));
            put(h->obj, h->a);
        }
    }
    d2s_w = s_base;
    d2s_w_translate(0.0f, -0.13f, 0.0f);
    base2 = d2s_w;
    for (i = 0; i < N_CHILD; i++) {
        Child *c = &s_child[i];
        const Hinge *h = &s_hinge[c->hinge & 1];
        c->a = cam_fade(c->a, c->fp, c->n, 0);
        swing_matrix(h, &sw);
        d2s_w = base2;
        w_mul_rh(&sw);
        d2s_w_translate(c->off[0], c->off[1], c->off[2]);
        if (h->frame <= 299) {
            d2s_w_rot_y(deg(-h->pyaw));
            d2s_w_rot_x(curve_h((unsigned)(i % 5) + 2u, h->frame));
            d2s_w_rot_y(deg(h->pyaw));
            d2s_w.m[13] += curve_f(h->frame);
        }
        if (c->a < 1.0f) { put_ex(c->oa, c->a); put_ex(c->ob, c->a); }
        else { d2s_draw_opaque(c->oa); d2s_draw_opaque(c->ob); }
    }
}
/* RayHouse_DrawFixtures 0x1CEBF0: the parts by break state; the TFACTOR
 * parts are drawn after the scene (late) */
static int part_on(uint8_t cond, int8_t state)
{
    uint8_t hi = cond & 0xF0u, n = cond & 3u;
    if (cond == 0xFF) return 1;
    if (hi == 0x10) return state >= (int8_t)n;
    if (hi == 0x20) return state <= (int8_t)n;
    if (hi == 0) return (uint8_t)state == n;
    return 1;
}
static void draw_fixtures(void)
{
    int i, j;
    s_ntfq = 0;
    for (i = 0; i < N_FIX; i++) {
        Fix *f = &s_fix[i];
        D2SMat fm;
        f->a = cam_fade(f->a, f->fp, f->n, 0);
        d2s_w = s_base;
        d2s_w_translate(f->pos[0], f->pos[1], f->pos[2]);
        d2s_w_rot_y(deg(f->ry));
        fm = d2s_w;
        for (j = 0; j < 20; j++) {
            const uint8_t *e = s_parts[j];
            uint16_t id = (uint16_t)(int16_t)RU16(e, 0x10);
            if (!part_on(RU8(e, 0x13), f->state)) continue;
            d2s_w = fm;
            d2s_w_translate(RF(e, 0), RF(e, 4), RF(e, 8));
            if (RU8(e, 0x14) == 1) {
                TfDraw *q = &s_tfq[s_ntfq++];
                q->m = d2s_w; q->id = id; q->add = RU8(e, 0x12) == 1;
                q->tf = (ftol8(clamp01(f->a) * 255.0f) << 24) | (ftol8(clamp01(f->c[0]) * 255.0f) << 16)
                      | (ftol8(clamp01(f->c[1]) * 255.0f) << 8) | ftol8(clamp01(f->c[2]) * 255.0f);
                continue;
            }
            d2s_set_blend(0x302, RU8(e, 0x12) == 1 ? 1u : 0x303u);
            if (f->a < 1.0f) d2s_draw_alpha(id, f->a);
            else if (RU8(e, 0x12) != 2) d2s_draw_opaque(id);
            else d2s_draw_ex(id, 0x700, 1.0f);
        }
    }
    d2s_set_blend(0x302, 0x303);
}
/* RayHouse_DrawObject92Ring 0x1CB360 */
static void draw_ring(void)
{
    int i;
    for (i = 0; i < 24; i++) {
        const uint8_t *e = s_ring[i];
        d2s_w = s_base;
        d2s_w_translate(RF(e, 0), RF(e, 4), RF(e, 8));
        d2s_w_rot_y(RU32(e, 0x14));
        d2s_w_rot_x(RU32(e, 0x10));
        put_ex(0x92, 1.0f);
    }
}
/* RayHouse_BlendFogColour 0x1CD7D0: the fog's colour between two of 0x73DEA4 */
static void fog_colour(void)
{
    const D2SStageTables *tb = d2s_tables(D2S_RAYHOUSE);
    int a = s_fogb.from > 5 ? 5 : s_fogb.from, b = s_fogb.to > 5 ? 5 : s_fogb.to, k;
    if (tb) memcpy(s_fog, tb->fog, sizeof s_fog);
    for (k = 0; k < 3; k++) s_fog[2 + k] = d2s_f2u((s_fogcol[b][k] - s_fogcol[a][k]) * s_fogb.t + s_fogcol[a][k]);
}

/* ── the immediate draws (after the scene): DOA3's calls ──────────────── */
static void g_texture(uint32_t st, uint32_t tex) { PUSH32(esp, tex); PUSH32(esp, st); PUSH32(esp, 0); sub_001DD670(); }
static void g_rs(uint32_t state, uint32_t cache, uint32_t v) { d2s_set_rs(state, v); if (cache) MEM32(cache) = v; }
static void g_cull(uint32_t v) { PUSH32(esp, v); PUSH32(esp, 0); sub_001DE150(); }
static void g_zenable(uint32_t v) { PUSH32(esp, v); PUSH32(esp, 0); sub_001DEC40(); }
static void g_stencil(uint32_t v) { PUSH32(esp, v); PUSH32(esp, 0); sub_001DECE0(); }
static void g_tfactor(uint32_t v) { PUSH32(esp, v); PUSH32(esp, 0); sub_001DE240(); }
static void g_tci(uint32_t st, uint32_t v) { PUSH32(esp, v); PUSH32(esp, st); PUSH32(esp, 0); sub_001DE5E0(); }
static void g_vsh(uint32_t v) { PUSH32(esp, v); PUSH32(esp, 0); sub_001E0310(); }
static void g_psh0(void) { PUSH32(esp, 0); PUSH32(esp, 0); sub_001E1680(); }
static void g_commit(void) { PUSH32(esp, 0); sub_0017D530(); }
static void g_tex_transform(const float *m)   /* SetTransform(D3DTS_TEXTURE0 = 2) */
{
    memcpy((void *)XBOX_PTR(s_g + G_MAT), m, 64);
    PUSH32(esp, s_g + G_MAT); PUSH32(esp, 2); PUSH32(esp, 0); sub_001DC3F0();
}
static void g_ttf(uint32_t v) { MEM32(TSS(0, TSS_TTF)) = v; MEM32(A_DIRTY) |= 0x400u; }
static void vs_vec(uint32_t reg, float x, float y, float z, float w)
{
    MEMF(s_g + G_VEC) = x; MEMF(s_g + G_VEC + 4) = y; MEMF(s_g + G_VEC + 8) = z; MEMF(s_g + G_VEC + 12) = w;
    PUSH32(esp, 1u); PUSH32(esp, s_g + G_VEC); PUSH32(esp, reg); PUSH32(esp, 0); sub_001E0470();
}
static void vs_rows(uint32_t reg, const float *a, int transpose)   /* 4 constants from a (rows), or a^T */
{
    int r, c;
    for (r = 0; r < 4; r++) for (c = 0; c < 4; c++) MEMF(s_g + G_MAT + (uint32_t)(r * 16 + c * 4)) = transpose ? a[c * 4 + r] : a[r * 4 + c];
    PUSH32(esp, 4u); PUSH32(esp, s_g + G_MAT); PUSH32(esp, reg); PUSH32(esp, 0); sub_001E0470();
}
static struct { uint32_t zen, sten, zw, cull, blend, atest, tf, fog, light, tci0, ttf, au, av, aw, akill; } s_sv;
static void save_states(void)
{
    s_sv.zen = MEM32(RS_ZENABLE); s_sv.sten = MEM32(RS_STENCIL_ON); s_sv.zw = MEM32(RS_ZWRITE);
    s_sv.cull = MEM32(RS_CULL); s_sv.blend = MEM32(RS_BLEND_ON); s_sv.atest = MEM32(RS_ATEST_ON);
    s_sv.tf = MEM32(RS_TFACTOR); s_sv.fog = MEM32(RS_FOG); s_sv.light = MEM32(RS_LIGHTING);
    s_sv.tci0 = MEM32(RS_TCI0); s_sv.ttf = MEM32(TSS(0, TSS_TTF));
    s_sv.au = MEM32(TSS(0, TSS_ADDRU)); s_sv.av = MEM32(TSS(0, TSS_ADDRV)); s_sv.aw = MEM32(TSS(0, TSS_ADDRW));
    s_sv.akill = MEM32(TSS(0, TSS_AKILL));
}
static void restore_states(void)
{
    static const float k_id[16] = { 1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1 };
    int st;
    g_tex_transform(k_id);
    g_zenable(s_sv.zen);
    g_stencil(s_sv.sten);
    g_rs(0x4035C, RS_ZWRITE, s_sv.zw);
    g_cull(s_sv.cull);
    g_rs(0x40304, RS_BLEND_ON, s_sv.blend);
    g_rs(0x40300, RS_ATEST_ON, s_sv.atest);
    g_tfactor(s_sv.tf);
    MEM32(RS_FOG) = s_sv.fog; MEM32(RS_LIGHTING) = s_sv.light; MEM32(A_DIRTY) |= 0x3200u;
    g_tci(0, s_sv.tci0);
    g_ttf(s_sv.ttf);
    for (st = 0; st < 4; st++) g_texture((uint32_t)st, 0);
    MEM32(A_DIRTY) |= 0xC01u | 0x800u;
    for (st = 0; st < 4; st++) { MEM32(TSS(st, TSS_COP)) = 1; MEM32(TSS(st, TSS_AOP)) = 1; }
    MEM32(TSS(0, TSS_ADDRU)) = s_sv.au; MEM32(TSS(0, TSS_ADDRV)) = s_sv.av; MEM32(TSS(0, TSS_ADDRW)) = s_sv.aw;
    MEM32(TSS(0, TSS_AKILL)) = s_sv.akill;
    d2s_set_blend(0x302, 0x303);
    g_commit();
}
/* stage 0: colour texture x a2 (3 TFACTOR, 0 DIFFUSE), alpha `aop` (4
 * MODULATE, 3 SELECTARG2) of texture and aa2; stages 1-3 off; address
 * mode `addr` (1 WRAP, 3 CLAMP); alpha kill */
static void stage0(uint32_t tex, uint32_t ca2, uint32_t aop, uint32_t aa2, uint32_t addr, int akill)
{
    int st;
    g_texture(0, tex);
    for (st = 1; st < 4; st++) g_texture((uint32_t)st, 0);
    MEM32(TSS(0, TSS_COP)) = 4; MEM32(TSS(0, TSS_CA1)) = 2; MEM32(TSS(0, TSS_CA2)) = ca2;
    MEM32(TSS(0, TSS_AOP)) = aop; MEM32(TSS(0, TSS_AA1)) = 2; MEM32(TSS(0, TSS_AA2)) = aa2;
    for (st = 1; st < 4; st++) { MEM32(TSS(st, TSS_COP)) = 1; MEM32(TSS(st, TSS_AOP)) = 1; }
    MEM32(TSS(0, TSS_ADDRU)) = addr; MEM32(TSS(0, TSS_ADDRV)) = addr; MEM32(TSS(0, TSS_ADDRW)) = addr;
    MEM32(TSS(0, TSS_AKILL)) = akill ? 4u : 0u;
    MEM32(A_DIRTY) |= 0x801u | 1u;
}
/* InitRenderState(1) for the additive draws: no fog or lighting, no depth
 * writes, the stage's FVF, no pixel shader, blend on */
static void fx_begin(void)
{
    save_states();
    MEM32(RS_LIGHTING) = 0; MEM32(RS_FOG) = 0; MEM32(A_DIRTY) |= 0x3200u;
    g_rs(0x4035C, RS_ZWRITE, 0);
    g_rs(0x40304, RS_BLEND_ON, 1);
    g_vsh(0x112);
    g_psh0();
    g_tci(0, 0); g_ttf(0);
}
static void imm(uint32_t id, const D2SMat *m)   /* DrawStageObjects_(obj, 0x700, ..): under the current states */
{
    uint32_t o = id < 0x280u ? d2s_obj_at(id) : 0u;
    if (!o) return;
    g_commit();
    d2s_mirror_object(o, m);
}
/* the fixtures' TFACTOR parts */
static void late_fixture_parts(void)
{
    int i;
    for (i = 0; i < s_ntfq; i++) {
        const TfDraw *q = &s_tfq[i];
        uint32_t o = d2s_obj_at(q->id);
        if (!o) continue;
        d2s_set_blend(0x302, q->add ? 1u : 0x303u);
        stage0(obj_tex(o), 3, 4, 3, 1, 1);
        g_tfactor(q->tf);
        imm(q->id, &q->m);
    }
}
/* MaterialAmbient: DOA2U's 0x286480 writes (r, g, b, a) at +0x30 of each of
 * the object's materials, its D3DMATERIAL8 Ambient; DOA3's converted
 * material keeps D3DMATERIAL8 at +0x24, Ambient at +0x34 (dangerzone.c's
 * obj_ambient) */
static void obj_ambient(uint32_t obj, float r, float g, float b, float a)
{
    uint32_t m;
    if (!obj) return;
    for (m = obj + 0x60u; MEM32(m) && MEM32(m + 4); m += MEM32(m + 4) * 4u) {
        MEMF(m + 0x34) = r; MEMF(m + 0x38) = g; MEMF(m + 0x3C) = b; MEMF(m + 0x40) = a;
    }
}
/* RayHouse_DrawFloorGlows 0x1CF210: each glow's colour goes into its
 * object's material Ambient (0x286480, a = 1), then DrawObjectEx(obj,
 * 0x700, alpha) under SetBlendFunc(0x302, 1), in the stage pass: the
 * colour is lit, by the room's ambient light. Drawn there and then
 * (d2s_draw_now: the two objects are shared by the 24 glows, so a queued
 * draw would take the last glow's colour), before fx_begin turns lighting
 * off. (2026-12-20: the port drew them as texture x TFACTOR, unlit: full
 * palette colours, the floor blown out white where the glows overlap.) */
static void late_floor_glows(void)
{
    D2SMat saved = d2s_w;
    int i;
    d2s_set_blend(0x302, 1);
    for (i = 0; i < N_GLOW; i++) {
        Glow *g = &s_glow[i];
        float a, c[3];
        if (g->from > 10) g->from = 10;
        if (g->to > 10) g->to = 10;
        if (0.0f < g->t) {
            if (g->t < 1.0f) { a = (g->a1 - g->a0) * g->t + g->a0; pal_lerp(c, g->from, g->to, g->t); }
            else { a = g->a1; memcpy(c, s_pal[g->to], 12); }
        } else { a = g->a0; memcpy(c, s_pal[g->from], 12); }
        if (!(0.0f < a) || !(0.0f < c[0] || 0.0f < c[1] || 0.0f < c[2])) continue;
        obj_ambient(d2s_obj_at(g->obj), c[0], c[1], c[2], 1.0f);
        d2s_w = s_base;
        d2s_w_translate(0.0f, 0.12f, 0.0f);
        d2s_w_rot_y(g->ang);
        d2s_draw_now(g->obj, a);
    }
    d2s_set_blend(0x302, 0x303);
    d2s_w = saved;
}
/* RayHouse_DrawMirrorBall 0x1CFA00 */
static void late_mirror_ball(void)
{
    float ctr[3] = { 0.0f, lift_y() + 8.3591f, 0.0f }, ep[3], d[3];
    D2SMat bb;
    int i;
    sub3(d, d2s_eye, ctr); setlen3(d, 10.0f);
    ep[0] = ctr[0] + d[0]; ep[1] = ctr[1] + d[1]; ep[2] = ctr[2] + d[2];
    w_ident(); d2s_w_rot_y(d2s_yaw); d2s_w_rot_x((uint32_t)-(int32_t)d2s_pitch); bb = d2s_w;
    d2s_set_blend(0x302, 1);
    stage0(d2s_tex_at(1), 3, 4, 3, 1, 0);
    for (i = 0; i < N_SPOT; i++) {
        const Spot *s = &s_spot[i];
        float pt[3], mid[3], p[3], h;
        int32_t yaw, pitch;
        D2SMat m;
        if (s->mode != 0xD || s->frame >= s->dur || !(0.0f < s->k)) continue;
        sub3(pt, s->o, ctr); setlen3(pt, 11.0f);
        pt[0] += ctr[0]; pt[1] += ctr[1]; pt[2] += ctr[2];
        mid[0] = (pt[0] + ep[0]) * 0.5f; mid[1] = (pt[1] + ep[1]) * 0.5f; mid[2] = (pt[2] + ep[2]) * 0.5f;
        sub3(p, mid, ctr); setlen3(p, 1.091f);
        p[0] += ctr[0]; p[1] += ctr[1]; p[2] += ctr[2];
        yaw = fixed_atan2(p[2], p[0]);
        h = sqrtf(p[2] * p[2] + p[0] * p[0]);
        pitch = fixed_atan2(p[1] - ctr[1], h);
        w_ident();
        d2s_w_rot_y((uint32_t)(0x4000 - yaw) & 0xFFFFu);
        d2s_w_rot_x((uint32_t)(-pitch) & 0xFFFFu);
        d2s_w.m[12] = ctr[0]; d2s_w.m[13] = ctr[1]; d2s_w.m[14] = ctr[2]; d2s_w.m[15] = 1.0f;
        m = d2s_w;
        g_tfactor((ftol8(s->k * 255.0f) << 24) | (ftol8(s->c[0] * 63.0f + 192.0f) << 16) | (ftol8(s->c[1] * 63.0f + 192.0f) << 8)
                  | ftol8(s->c[2] * 63.0f + 192.0f));
        imm(4, &m);
    }
    stage0(d2s_tex_at(2), 3, 4, 3, 1, 0);
    for (i = 0; i < 4; i++) {
        const Sparkle *p = &s_spk[i];
        float k, sc, q[3];
        D2SMat m;
        if (p->n <= 0 || p->dur <= 0) continue;
        k = (float)p->n / (float)p->dur - 0.5f;
        if (k < 0.0f) k = -k;
        k = clamp01((0.5f - k) * 2.0f);
        sc = k * p->size + 0.5f;
        d2s_w = bb;
        d2s_w_scale(sc);
        sub3(d, ep, p->p); setlen3(d, 2.182f);
        q[0] = p->p[0] + d[0]; q[1] = p->p[1] + d[1]; q[2] = p->p[2] + d[2];
        d2s_w.m[12] = q[0]; d2s_w.m[13] = q[1]; d2s_w.m[14] = q[2]; d2s_w.m[15] = 1.0f;
        m = d2s_w;
        g_tfactor((ftol8(k * 255.0f) << 24) | (p->col & 0xFFFFFFu));
        imm(5, &m);
    }
}
/* RayHouse_DrawFloorPools 0x1CDC10: object 3 by the light fades, its u
 * scrolled by the lift's turn */
static void late_floor_pools(void)
{
    float tm[16] = { 1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1 };
    uint32_t o3 = d2s_obj_at(3);
    int i;
    d2s_set_blend(0x302, 1);
    tm[8] = (float)s_lift.ang * 1.5258789e-05f * -9.0f;
    g_tex_transform(tm);
    g_tci(0, 0);
    g_ttf(2);
    stage0(obj_tex(o3), 3, 4, 0, 1, 1);
    for (i = 0; i < 4; i++) {
        LFade *l = &s_lf[i];
        uint32_t tf;
        D2SMat m;
        l->a = clamp01(s_fade);
        if (!(0.0f < l->a)) continue;
        d2s_w = s_base;
        d2s_w_rot_y(l->ang);
        m = d2s_w;
        tf = 0xFF000000u | (ftol8(clamp01(l->c[0] * l->a) * 255.0f) << 16) | (ftol8(clamp01(l->c[1] * l->a) * 255.0f) << 8)
           | ftol8(clamp01(l->c[2] * l->a) * 255.0f);
        if (tf == 0xFF000000u) continue;
        g_tfactor(tf);
        imm(3, &m);
    }
    {
        static const float k_id[16] = { 1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1 };
        g_tex_transform(k_id);
        g_ttf(0);
    }
}
/* RayHouse_DrawBeamsAndGobos 0x1CAB90: object 0x8A through DOA2U's shader */
static void late_beams(void)
{
    float vp[16], c8[16];
    const float *proj = (const float *)XBOX_PTR(A_PROJ);
    uint32_t o = d2s_obj_at(0x8A);
    int i, r, c, k;
    if (!s_vsh || !o) return;
    for (r = 0; r < 4; r++) for (c = 0; c < 4; c++) {
        float s = 0.0f;
        for (k = 0; k < 4; k++) s += d2s_view[r * 4 + k] * proj[k * 4 + c];
        vp[r * 4 + c] = s;
    }
    d2s_set_blend(0x302, 1);
    g_tfactor(0xFFFFFFFFu);
    stage0(0, 0, 4, 0, 3, 1);
    g_tci(0, 0); g_ttf(0);
    g_vsh(s_vsh);
    vs_vec(13, 1, 1, 1, 1);
    vs_vec(14, 0.5f, 0.5f, 0.5f, 0.0f);
    vs_vec(15, 0, 0, 0, 0);
    vs_vec(16, 1, 1, 1, 1);
    vs_rows(4, vp, 1);
    /* the program's o[0].w is w (instruction 9; xyz-only epilogue at 14 / 16), not
     * DOA3's 1/w: marker 0xAF bit 1 (nv2a_pgraph_state.h) */
    d2s_set_rs(0x40100, 0xAF000002u);
    for (i = 0; i < N_SPOT; i++) {
        const Spot *s = &s_spot[i];
        float r0[3] = { 1, 0, 0 }, r1[3] = { 0, 1, 0 }, r2[3], inv;
        D2SMat b;
        if (!(0.0f < s->k)) continue;
        g_texture(0, d2s_tex_at(s->tex));
        MEM32(A_DIRTY) |= 0x801u;
        vs_vec(12, s->c[0], s->c[1], s->c[2], s->k);
        sub3(r2, s->t, s->o);
        if (r2[0] == 0.0f && r2[2] == 0.0f) { cross3(r2, r0, r1); cross3(r1, r2, r0); }
        else { cross3(r1, r2, r0); cross3(r2, r0, r1); }
        inv = s->w != 0.0f ? 1.0f / s->w : 1.0f;
        setlen3(r0, inv); setlen3(r1, inv); setlen3(r2, inv);
        m_rows(&b, r0, r1, r2, s->o);
        b.m[12] = b.m[13] = b.m[14] = 0.0f;
        d2s_w = b; d2s_w_rot_z((uint32_t)s->rz); b = d2s_w;
        for (k = 0; k < 16; k++) c8[k] = b.m[k];
        c8[3] = -(c8[2] * s->o[2] + c8[1] * s->o[1] + c8[0] * s->o[0]);
        c8[7] = -(c8[6] * s->o[2] + c8[5] * s->o[1] + c8[4] * s->o[0]);
        c8[11] = -(c8[10] * s->o[2] + c8[9] * s->o[1] + c8[8] * s->o[0]);
        c8[12] = c8[13] = c8[14] = 0.0f; c8[15] = 1.0f;
        vs_rows(8, c8, 0);
        vs_rows(0, s_base.m, 1);
        imm(0x8A, &s_base);
    }
    d2s_set_rs(0x40100, 0xAF000000u);
    g_vsh(0x112);
}
/* RayHouse_DrawGlareAndHalo 0x1CF400 (+ 0x1CB3D0 glare, 0x1CB5D0 halo) */
static float glare_k(float d, float lo, float hi, float k)
{
    if (d < 0.0f) d = -d;
    if (d < lo) return 1.0f;
    if (hi <= d) return 0.0f;
    return 1.0f - (d - lo) * k;
}
static void late_glare(void)
{
    float view[3], tm[16];
    int i, r, c;
    sub3(view, d2s_target, d2s_eye); norm3(view);
    /* the glare's texture matrix: camera space back to world (MirrorMatrixTranslation), x 0.5, v scrolled */
    for (r = 0; r < 3; r++) for (c = 0; c < 3; c++) tm[r * 4 + c] = d2s_view[c * 4 + r];
    tm[3] = d2s_view[3]; tm[7] = d2s_view[7]; tm[11] = d2s_view[11];
    for (c = 0; c < 3; c++) tm[12 + c] = -(d2s_view[12] * d2s_view[c * 4] + d2s_view[13] * d2s_view[c * 4 + 1] + d2s_view[14] * d2s_view[c * 4 + 2]);
    tm[15] = 1.0f;
    for (r = 0; r < 4; r++) { tm[r * 4] *= 0.5f; tm[r * 4 + 1] *= 0.5f; tm[r * 4 + 2] *= 0.5f; }
    tm[13] += s_glare_v;
    d2s_set_blend(0x302, 1);
    for (i = 0; i < N_SPOT; i++) {
        const Spot *s = &s_spot[i];
        float te[3], r0[3], r1[3], r2[3], t[3], d, a, b, k, kk;
        D2SMat m;
        if (!(0.0f < s->k)) continue;
        sub3(te, d2s_eye, s->o); norm3(te);
        sub3(r1, s->o, s->t); norm3(r1);
        cross3(r1, te, r0); cross3(r0, r1, r2); norm3(r0); norm3(r2);
        t[0] = s->o[0] - r1[0] * 0.3f; t[1] = s->o[1] - r1[1] * 0.3f; t[2] = s->o[2] - r1[2] * 0.3f;
        d = dot3(r1, te);
        a = glare_k(d, 0.8660254f, 0.9659258f, 10.009968f);
        k = dot3(r1, view);
        b = k < 0.0f ? glare_k(k, 0.8660254f, 0.9659258f, 10.009968f) : 1.0f;
        kk = clamp01(s->k * 2.0f) * b * a;
        if (0.0f < kk) {
            m_rows(&m, r0, r1, r2, t);
            g_tci(0, 0x20000u); g_ttf(3);
            g_tex_transform(tm);
            stage0(d2s_tex_at(0x9F), 3, 4, 0, 1, 0);
            g_tfactor(0xFF000000u | (ftol8((s->c[0] * 127.0f + 128.0f) * kk) << 16) | (ftol8((s->c[1] * 127.0f + 128.0f) * kk) << 8)
                      | ftol8((s->c[2] * 127.0f + 128.0f) * kk));
            imm(0x22, &m);
            g_tci(0, 0); g_ttf(0);
        }
        if (0.70710677f <= (d < 0.0f ? -d : d)) {
            float a2 = glare_k(d, 0.70710677f, 0.9659258f, 3.8637033f), up[3] = { 0, 1, 0 }, f;
            if (1.0f <= a2) continue;
            sub3(r2, s->t, s->o); norm3(r2);
            t[0] = s->o[0] + r2[0] * 0.5f; t[1] = s->o[1] + r2[1] * 0.5f; t[2] = s->o[2] + r2[2] * 0.5f;
            cross3(up, r2, r0); cross3(r2, r0, r1);
            setlen3(r0, 2.0f); setlen3(r1, 2.0f); setlen3(r2, 2.0f);
            m_rows(&m, r0, r1, r2, t);
            f = clamp01(s->k * 2.0f) * (1.0f - a2);
            stage0(d2s_tex_at(0x1B), 3, 4, 3, 1, 0);
            g_tfactor(0xFF000000u | (ftol8((s->c[0] * 127.0f + 128.0f) * f) << 16) | (ftol8((s->c[1] * 127.0f + 128.0f) * f) << 8)
                      | ftol8((s->c[2] * 127.0f + 128.0f) * f));
            imm(0x92, &m);
        }
    }
}
/* RayHouse_DrawGlareExtra 0x1D13F0 via RayHouse_DrawAdditiveObject 0x1CC0A0 */
static void late_glare_sets(void)
{
    int i, k;
    if (!(0.0f < s_fade)) return;
    d2s_set_blend(0x302, 1);
    stage0(d2s_tex_at(0xD), 3, 3, 3, 1, 0);
    for (i = 0; i < N_FMODE; i++) {
        FMode *m = &s_fm[i];
        if (m->count > 6) m->count = 6;
        for (k = 0; k < m->count; k++) {
            float r0[3], r1[3], r2[3];
            D2SMat mt;
            sub3(r1, m->c, m->p[k]);
            sub3(r2, d2s_eye, m->c);
            cross3(r1, r2, r0);
            cross3(r0, r1, r2);
            setlen3(r0, 0.5f); setlen3(r1, 20.0f); setlen3(r2, 1.0f);
            if (!((0.0f < m->rgb[0] || 0.0f < m->rgb[1] || 0.0f < m->rgb[2]) && 0.0f < m->a)) continue;
            m_rows(&mt, r0, r1, r2, m->c);
            g_tfactor((ftol8(s_fade * m->a * 255.0f) << 24) | (ftol8(m->rgb[0] * 255.0f) << 16) | (ftol8(m->rgb[1] * 255.0f) << 8)
                      | ftol8(m->rgb[2] * 255.0f));
            imm(1, &mt);
        }
    }
}

/* ── the replay (D2S_REPLAY_BYTES) ────────────────────────────────────── */
static struct { int fed; uint32_t sframe, rng; int32_t ang; uint8_t id, trig, st[N_FIX], cnt[N_CHILD]; uint16_t hf[2]; } s_rp;
void rh_replay(uint8_t *b, int play)
{
    uint32_t bits = 0;
    int i;
    if (!s_ready || !s_inited) return;
    if (!play) {
        memset(b, 0, D2S_REPLAY_BYTES);
        memcpy(b, &s_sframe, 4);
        b[4] = (uint8_t)s_script_id;
        for (i = 0; i < N_FIX; i++) bits |= ((uint32_t)s_fix[i].state & 3u) << (i * 2);
        b[5] = (uint8_t)bits; b[6] = (uint8_t)(bits >> 8); b[7] = (uint8_t)(bits >> 16);
        memcpy(b + 8, &s_rng, 4);
        b[12] = s_trig_rec;
        memcpy(b + 13, &s_hinge[0].frame, 2); memcpy(b + 15, &s_hinge[1].frame, 2);
        for (i = 0; i < N_CHILD; i++) b[17 + i / 2] |= (uint8_t)((s_child[i].count & 0xFu) << ((i & 1) * 4));
        memcpy(b + 22, &s_lift.ang, 4);
        s_trig_rec = 0;
        return;
    }
    memcpy(&s_rp.sframe, b, 4);
    s_rp.id = b[4];
    bits = (uint32_t)b[5] | (uint32_t)b[6] << 8 | (uint32_t)b[7] << 16;
    for (i = 0; i < N_FIX; i++) s_rp.st[i] = (uint8_t)((bits >> (i * 2)) & 3u);
    memcpy(&s_rp.rng, b + 8, 4);
    s_rp.trig = b[12];
    memcpy(&s_rp.hf[0], b + 13, 2); memcpy(&s_rp.hf[1], b + 15, 2);
    for (i = 0; i < N_CHILD; i++) s_rp.cnt[i] = (uint8_t)((b[17 + i / 2] >> ((i & 1) * 4)) & 0xFu);
    memcpy(&s_rp.ang, b + 22, 4);
    s_rp.fed = s_rp.id < (uint8_t)s_nscripts;
}
/* a played frame (RayHouse_ReplaySyncStageState 0x1D2B60's playback half):
 * the light show to the recorded frame, the recorded breaks set off on the
 * step that reaches it, then the recorded state. Records repeat in the
 * replay's slow motion (no step: nothing set off twice); a jump of more
 * than 8 frames, or back, seeks (DOA2U: SeekScripts on 0x8A7ED5 / 0x8A7ED4 /
 * 0x8A7BE1, and its pool reset 0x1D0BC0 when playing backwards) and leaves
 * the record's breaks out: their effects started before the frame shown.
 * The record's RNG is the state after its frame, so it is put back after
 * the step: the next record's sparkles, swaps and break sparks draw the
 * fight's numbers (the particles' flicker, drawn last, may differ). */
static void replay_frame(void)
{
    int i, steps = 0;
    if ((int)s_rp.id != s_script_id || s_rp.sframe < s_sframe || s_rp.sframe > s_sframe + 8u) {
        script_seek(s_rp.id, s_rp.sframe);
        particles_reset();
    } else steps = (int)(s_rp.sframe - s_sframe);
    for (i = 0; i < steps; i++) {
        if (i == steps - 1) {
            s_pend[0] = (uint8_t)(s_rp.trig & 3u);
            s_pend[1] = (uint8_t)((s_rp.trig >> 2) & 3u);
        }
        logic_step();
    }
    for (i = 0; i < N_FIX; i++) s_fix[i].state = (int8_t)s_rp.st[i];
    for (i = 0; i < N_CHILD; i++) s_child[i].count = s_rp.cnt[i];
    s_hinge[0].frame = s_rp.hf[0]; s_hinge[1].frame = s_rp.hf[1];
    s_lift.ang = s_rp.ang;
    s_rng = s_rp.rng;
    s_pend[0] = s_pend[1] = 0;
    s_trig_rec = 0;
}

/* ── the core's entry points ──────────────────────────────────────────── */
static int load_tables(void)
{
    int i, j;
    uint32_t va;
    const uint8_t *hdr;
#define CP(dst, va_, n) do { const void *p_ = xa((va_), (n)); if (!p_) return 0; memcpy((dst), p_, (n)); } while (0)
    CP(s_scen_t, X_SCENERY, sizeof s_scen_t);
    CP(s_spot_t, X_SPOTS, sizeof s_spot_t);
    CP(s_lfade_t, X_LFADES, sizeof s_lfade_t);
    CP(s_swap_t, X_SWAPS, sizeof s_swap_t);
    CP(s_hinged_t, X_HINGED, sizeof s_hinged_t);
    CP(s_child_t, X_CHILDREN, sizeof s_child_t);
    CP(s_parts, X_FIX_PARTS, sizeof s_parts);
    CP(s_fix_t, X_FIXTURES, sizeof s_fix_t);
    CP(s_ring, X_RING, sizeof s_ring);
    CP(s_debris, X_DEBRIS, sizeof s_debris);
    CP(s_wall, X_WALLPTS, sizeof s_wall);
    CP(s_fixmode_t, X_FIXMODES, sizeof s_fixmode_t);
    CP(s_rigs, X_RIGS, sizeof s_rigs);
    CP(s_rig_subs, X_RIG_SUBS, sizeof s_rig_subs);
    CP(s_pal, X_PALETTE, sizeof s_pal);
    CP(s_spot_pos, X_SPOT_POS, sizeof s_spot_pos);
    CP(s_fogcol, X_FOG_COLS, sizeof s_fogcol);
    CP(s_lift_pre, X_LIFT_PRE, sizeof s_lift_pre);
#undef CP
    for (i = 0; i < 3; i++) s_opaque3[i] = xh(X_OPAQUE3 + (uint32_t)i * 2u);
    for (s_nscripts = 0; s_nscripts < MAX_SCRIPTS && (va = xu(X_SCRIPTS + (uint32_t)s_nscripts * 4u)) != 0; s_nscripts++) s_scripts[s_nscripts] = va;
    if (s_nscripts <= 0x11) return 0;
    for (s_nsets = 0, i = 0; i < N_SETS; i++) {
        uint32_t e = X_SWAP_SETS + (uint32_t)i * 12u, list = xu(e + 4u), n = xu(e + 8u);
        if (!list || !n || n > 16) continue;
        for (j = 0; j < (int)n; j++) s_sets[s_nsets].tex[j] = xh(list + (uint32_t)j * 2u);
        s_sets[s_nsets++].n = n;
    }
    /* the mutable records' constant parts */
    for (i = 0; i < N_SCEN; i++) {
        const uint8_t *e = s_scen_t[i];
        Scen *s = &s_scen[i];
        memcpy(s->pos, e, 12); s->ry = RF(e, 0xC); memcpy(s->fp, e + 0x10, 12); memcpy(s->n, e + 0x20, 12);
        s->a = RF(e, 0x30); s->obj = RU16(e, 0x34); s->high = RU8(e, 0x36);
    }
    for (i = 0; i < N_FIX; i++) {
        const uint8_t *e = s_fix_t[i];
        Fix *f = &s_fix[i];
        memcpy(f->pos, e, 12); f->ry = RF(e, 0xC); memcpy(f->fp, e + 0x10, 12); memcpy(f->n, e + 0x20, 12);
    }
    for (i = 0; i < 2; i++) {
        const uint8_t *e = s_hinged_t[i];
        Hinge *h = &s_hinge[i];
        memcpy(h->pos, e, 12); h->ry = RF(e, 0xC); memcpy(h->fp, e + 0x10, 12); memcpy(h->n, e + 0x20, 12);
        memcpy(h->piv, e + 0x30, 12); h->pyaw = RF(e, 0x44); h->obj = RU16(e, 0x50);
    }
    for (i = 0; i < N_CHILD; i++) {
        const uint8_t *e = s_child_t[i];
        Child *c = &s_child[i];
        memcpy(c->off, e, 12); memcpy(c->fp, e + 0x10, 12); memcpy(c->n, e + 0x20, 12);
        c->oa = RU16(e, 0x30); c->ob = RU16(e, 0x32); c->a = RF(e, 0x34); c->hinge = RU8(e, 0x38);
    }
    for (i = 0; i < N_FMODE; i++) memcpy(s_fm[i].c, s_fixmode_t[i], 12);
    /* the beams' declaration: Lifecycle's 5 x `mov dword [esp + n], imm32` */
    for (i = 0; i < 5; i++) {
        const uint8_t *c = (const uint8_t *)xa(X_VS_DECL + (uint32_t)i * 8u, 8);
        if (!c || c[0] != 0xC7 || c[1] != 0x44 || c[2] != 0x24) return 0;
        memcpy(&s_vs_decl[i], c + 4, 4);
    }
    hdr = (const uint8_t *)xa(X_VS_PROG, 4);
    if (!hdr || (hdr[0] | (uint32_t)hdr[1] << 8) != 0x2078u) return 0;
    return 1;
}
/* CreateVertexShader(decl, program, &handle, 0) on DOA2U's program, the
 * declaration copied from its code bytes (d2s_vsh_create wants one in data) */
static uint32_t vsh_create(void)
{
    const uint8_t *hdr = (const uint8_t *)xa(X_VS_PROG, 4);
    const void *prog;
    uint32_t n, size, g;
    if (!hdr) return 0;
    n = (uint32_t)hdr[2] | (uint32_t)hdr[3] << 8;
    size = 4u + n * 16u;
    if (n == 0 || n > 136 || !(prog = xa(X_VS_PROG, size))) return 0;
    g = xbox_HeapAllocHigh(4u + sizeof s_vs_decl + size, 16);
    if (!g) return 0;
    memcpy((void *)XBOX_PTR(g + 4u), s_vs_decl, sizeof s_vs_decl);
    memcpy((void *)XBOX_PTR(g + 4u + sizeof s_vs_decl), prog, size);
    MEM32(g) = 0;
    PUSH32(esp, 0); PUSH32(esp, g); PUSH32(esp, g + 4u + (uint32_t)sizeof s_vs_decl); PUSH32(esp, g + 4u);
    PUSH32(esp, 0); sub_001DFDF0();
    return MEM32(g);
}
int rh_boot(void)
{
    s_ready = 0;
    if (!load_tables()) {
        fprintf(stderr, TAG " boot: DOA2.xbe's Ray House tables not found: off\n");
        fflush(stderr);
        return 0;
    }
    if (!s_g) s_g = xbox_HeapAllocHigh(G_SIZE, 16);
    s_ready = s_g != 0;
    fprintf(stderr, TAG " boot: %s (scripts %d, swap sets %d)\n", s_ready ? "ready" : "no guest scratch: off", s_nscripts, s_nsets);
    fflush(stderr);
    return s_ready;
}

/* the fog with the blend's colour (k_g fog) */
const uint32_t *rh_fog(void) { return s_ready && s_inited && s_fog[0] ? s_fog : NULL; }

/* RayHouse_FighterLightHook 0x1D2EF0: DOA2U lights each fighter (lights 1
 * and 2) from its two nearest wall points. The core's proxy table serves
 * both fighters, so light 1 + f is fighter f's nearest point here. */
static uint32_t s_fl[2][88];
const uint32_t *rh_fighter_lights(int win)
{
    static const uint8_t k_dw[20] = { 0, 2, 3, 4, 6, 7, 8, 9, 10, 11, 12, 13, 14, 15, 16, 17, 18, 19, 20, 21 };
    const D2SStageTables *t = d2s_tables(D2S_RAYHOUSE);
    uint32_t *d = s_fl[win ? 1 : 0];
    int i, k, f;
    if (!s_ready || !s_inited || !t) return NULL;
    memset(d, 0, 88 * 4);
    for (i = 0; i < 4; i++) for (k = 0; k < 20; k++) d[i * 22 + k_dw[k]] = (win ? t->fighter_lights_win : t->fighter_lights)[i * 20 + k];
    for (f = 0; f < 2; f++) {
        float b[3], best = 10000.0f, k1, k2, n[3], up[3] = { 0, 1, 0 }, side[3], rel[3], s;
        const uint8_t *w = NULL;
        uint32_t *l = d + (f + 1) * 22;
        if (!d2s_fighter_shown(f)) continue;
        d2s_bone_pos(f, 0, b);
        for (i = 0; i < N_WALL; i++) {
            float p[3] = { b[0], RF(s_wall[i], 4), b[2] }, dd = dist3(p, (const float *)s_wall[i]);
            if (dd < best) { best = dd; w = s_wall[i]; }
        }
        if (!w) continue;
        k1 = best <= 3.0f ? (1.0f < best ? 1.0f - (best - 1.0f) * 0.5f : 1.0f) : 0.0f;
        memcpy(n, w + 0x10, 12);
        cross3(n, up, side);
        rel[0] = b[0] - RF(w, 0); rel[1] = 0.0f; rel[2] = b[2] - RF(w, 8);
        s = dot3(rel, side);
        if (s < 0.0f) s = -s;
        k2 = s <= 1.5f ? (1.0f < s ? 1.0f - (s - 1.0f) * 2.0f : 1.0f) : 0.0f;
        if (k2 < k1) k1 = k2;
        k1 *= 0.5f;
        l[0] = 1;
        l[6] = d2s_f2u(k1 * 0.62f); l[7] = d2s_f2u(k1); l[8] = d2s_f2u(k1 * 1.55f);
        l[9] = RU8(w, 0x20) == 0 ? 0xF000u : (uint32_t)(int32_t)fixed_atan2(2.2f - b[1], best);
        l[10] = (uint32_t)(int32_t)fixed_atan2(RF(w, 0) - b[0], RF(w, 8) - b[2]);
    }
    return d;
}

/* DOA3's wall events standing in for DOA2U's per-frame test (0x1D0200) of
 * WallSplatState 4, the wall-throw flag and GroundSlamType 2.
 * 2026-12-20 (the user: some wall hits had no sound, some that should not
 * had it): the ring walls (DOA2U 0x14) are DOA3's danger wall 0xC now (the
 * converter's danger-group rule), so a triggered splat on them is DOA3's own
 * state 4 (D2S_EV_OVER_WALL), as DOA2U's 0x103E30 gives it. Before, a plain
 * splat counted when the DOA2U wall nearest the fighter within 1.5 was 0x14:
 * a splat into a fixture wall beside a ring wall broke it, a splat whose
 * nearest point was further did not. A slam into a wall counts only where
 * DOA2U keeps it (0x105030: the nearest wall a fall-over one); the core's
 * event is every wall's. */
void rh_event(int f, int kind, int wall2u)
{
    uint8_t was;
    /* the replay's breaks come from its records (replay_frame), never from the replayed fighters */
    if (!s_ready || !s_inited || f < 0 || f > 1 || d2s_replay()) return;
    was = s_pend[f];
    switch (kind & 0xFF) {
    case D2S_EV_OVER_WALL:
    case D2S_EV_WALL_THROW: s_pend[f] |= 1u; break;
    case D2S_EV_SLAM_WALL: if (d2s_slam_wall_kept2u(f)) s_pend[f] |= 2u; break;
    default: break;
    }
    if (d2s_test() && (kind & 0xFF) != D2S_EV_SLAM_GROUND) {
        fprintf(stderr, "[RAYHOUSE] wall event f%d kind %d (DOA2U wall %02X): %s\n", f, kind & 0xFF, wall2u & 0xFF,
                s_pend[f] != was ? "break" : "no break");
        fflush(stderr);
    }
}

/* extra effects 1 (the mirror ball, the floor pools, the beams: before the
 * fighters' hair), 3 (the glare) and 5 (the post glow, rh_late), in DOA3's
 * flush (d2s_extra_effect). The fixtures' TFACTOR parts, drawn by DOA2U in
 * the stage pass, open slot 1; the floor glows are in the stage pass
 * (rh_draw). 2026-12-23: all of it ran after the last list, so the beams and
 * pools were missing round the hair */
static unsigned rh_off(void)
{
    static int s_off = -1;   /* DOA3_RH_OFF (test, hex): leaves out 1 fixture parts, 2 floor glows, 4 mirror ball, 8 floor pools, 0x10 beams, 0x20 glare, 0x40 glare sets */
    if (s_off < 0) { const char *v = getenv("DOA3_RH_OFF"); s_off = v && *v ? (int)strtol(v, NULL, 16) : 0; }
    return (unsigned)s_off;
}
static void rh_fx1(void)
{
    d2s_push_matrix();
    fx_begin();
    if (!(rh_off() & 1)) late_fixture_parts();
    if (!(rh_off() & 4)) late_mirror_ball();
    if (!(rh_off() & 8)) late_floor_pools();
    if (!(rh_off() & 0x10)) late_beams();
    restore_states();
    d2s_w = s_base;
    d2s_draw_now(0x27, 1.0f);   /* the floor pools' second half (0x1CDC10) */
    d2s_draw_now(7, 1.0f);
    d2s_pop_matrix();
}
static void rh_fx3(void)
{
    d2s_push_matrix();
    fx_begin();
    if (!(rh_off() & 0x20)) late_glare();
    if (!(rh_off() & 0x40)) late_glare_sets();
    restore_states();
    d2s_pop_matrix();
}
void rh_late(void)
{
    if (!s_ready || !s_inited || d2s_drawn != D2S_RAYHOUSE + 1) return;
    d2s_fx_glow(0.0f, 1.0f, 4u);   /* StageSlot_InitDownsampleTarget {4, 4, 0, 1.0} */
}

/* RayHouse_UpdateAndDraw 0x1D3A60 */
void rh_draw(int live)
{
    uint32_t slot = MEM8(A_STAGE_BANK_INDEX), xpr = MEM32(A_SLOT_FILES + slot * 12u);
    static uint32_t s_last_xpr;
    static int s_was_rep, s_end_ok, s_vsh_tried;
    static Snap s_end;   /* the fight's last frame, while the KO replay plays */
    int rep = d2s_replay(), play = rep && s_rp.fed, ci;
    if (!xpr || !s_ready) return;
    if (d2s_take_load(D2S_RAYHOUSE)) s_last_xpr = 0;   /* rollback.490: loaded again at the same address */
    if (xpr != s_last_xpr) {
        s_last_xpr = xpr;
        d2s_take_reset(D2S_RAYHOUSE);
        d2s_take_fight_start(D2S_RAYHOUSE);
        if (!s_vsh && !s_vsh_tried) { s_vsh_tried = 1; s_vsh = vsh_create(); }
        stage_load();
        round_reset(script_choice());
        s_inited = 1;
        s_end_ok = 0;
    } else {
        /* 2026-12-22: the replay's start raises the round reset (DOA2U's
         * +0x87 at REPLAY, ResetStageFrameFlags 0x14C280) and its records
         * then give each frame's state; the fight's last frame is kept
         * aside first and put back when the replay ends, so the result /
         * win pose goes on from the fight's end whatever the replay showed
         * (skipped, rewound, records missing). The hinged rigs' frames are
         * the fight's then: the deciding win pose rises them once (0x864,
         * SE 0x14F), a round's result does not bring them down again (SE
         * 0x14E, shake 4 and 0x863 at 0x11E). */
        if (rep && !s_was_rep && s_inited) { snap_take(&s_end); s_end_ok = 1; }
        if (!rep && s_was_rep && s_end_ok) {
            snap_put(&s_end);
            s_end_ok = 0;
            if (d2s_test()) { fprintf(stderr, TAG " the replay ended: the fight's end state back (script %d at %u, rigs %u %u)\n", s_script_id, s_sframe, s_hinge[0].frame, s_hinge[1].frame); fflush(stderr); }
        }
        if (d2s_take_fight_start(D2S_RAYHOUSE)) fight_state();
        if (d2s_take_reset(D2S_RAYHOUSE)) round_reset(script_choice());
    }
    s_was_rep = rep;
    d2s_camera_update();
    s_camrate = d2s_camera_cut() ? 1.0f : 0.1f;
    ci = d2s_camera_index();
    if (ci != s_cam_idx) { s_camrate = 1.0f; s_cam_idx = ci; }
    /* +0x4C: DOA2U dims while a Tag partner's entry plays (0x8A8C7C); DOA3
     * has no such flag here, so the fade only rises */
    s_fade = clamp01(s_fade + 0.05f);
    d2s_push_matrix();
    d2s_m_copy_from_guest(&d2s_world, A_WORLD_MATRIX);
    d2s_w = d2s_world; d2s_w_translate(0.0f, 1.0f, 0.0f); s_base = d2s_w;
    s_frozen = !live || MEM8(A_PAUSED) == 1;
    if (rep) {
        if (play && !s_frozen) { replay_frame(); s_rp.fed = 0; }
    } else {
        s_rp.fed = 0;
        if (!s_frozen) logic_step();
    }
    /* the callbacks (RayHouse_RegisterCallbacks 0x1D39D0) */
    fog_colour();
    d2s_fog_override(s_fog);
    draw_scenery();
    draw_rigs();
    draw_heads();
    draw_lift();
    draw_swaps();
    draw_hinged();
    draw_fixtures();
    draw_ring();
    particles_draw();
    if (!(rh_off() & 2)) late_floor_glows();
    d2s_extra_effect(1, rh_fx1);
    d2s_extra_effect(3, rh_fx3);
    d2s_pop_matrix();
    if (d2s_test()) {
        static unsigned s_n;
        if ((s_n++ % 120u) == 0) {
            fprintf(stderr, TAG " frame %u: script %d at %u, lift y %.2f ang %d, fog %u>%u %.2f, fix %d%d%d%d%d%d%d%d%d%d, spots",
                    s_n, s_script_id, s_sframe, lift_y(), s_lift.ang, s_fogb.from, s_fogb.to, s_fogb.t,
                    s_fix[0].state, s_fix[1].state, s_fix[2].state, s_fix[3].state, s_fix[4].state,
                    s_fix[5].state, s_fix[6].state, s_fix[7].state, s_fix[8].state, s_fix[9].state);
            for (ci = 0; ci < N_SPOT; ci++) fprintf(stderr, " %u:%.2f", s_spot[ci].mode, s_spot[ci].k);
            fputc('\n', stderr);
            fflush(stderr);
        }
    }
}

/* GetStageSurfaceType 0x14A4C0 returns 0 for Ray House (ReturnZero) */
int rh_surface(float x, float z)
{
    (void)x; (void)z;
    return 0;
}
