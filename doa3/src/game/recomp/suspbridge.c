/* DOA2 Ultimate's Suspension Bridge (DOA2U stage 0x39) as DOA3 stage 0x5D.
 *
 * DOA2.xbe's Suspension Bridge code (UpdateAndDraw 0x223790, Init 0x2234C0,
 * Lifecycle 0x220990; the SuspensionBridge_* functions of the Ghidra project)
 * and the shared bridge physics (0x13D760-0x13EEA0) hand ported onto DOA3's
 * stage engine. What every imported stage shares (files, Stage Select, the
 * ground, lights, fog, sounds, footsteps, the draw hook, the areas) is the
 * core's (d2s.c, d2s_tiers.c). Research and status:
 * docs/SUSPENSIONBRIDGE_PORT.md; the method: docs/STAGE_IMPORT_GUIDE.md.
 * Offline only.
 *
 * Every table is read from the player's DOA2.xbe (doa2u_xbe_at), never
 * pasted here; DOA2U's code immediates are written as constants with the
 * address they come from.
 *
 * The five areas (DOA2U's SubStageIDs): 0 the bridge, 1 the ledge, 2 the
 * slope, 3 the riverbank, 4 the riverbed (cutscene T9 only). DOA3's own
 * transition runs them (guide 23, D2STiers below).
 *
 * The bridge (0x13D760-0x13EEA0): a 60-segment beam from (-15, 0.5, 0) to
 * (15, 0.5, 0) (config 0x6E26DC / 0x6E270C) loaded by the fighters (their
 * weights 0x6E2728): a sag curve (piecewise quartic with the fighters'
 * point loads and a slow swing), a twist curve, and a damped spring on top.
 * Every frame in area 0 it rewrites the ground (0x13DB00: height scale 1000,
 * ref y y0 - 5) and gives the 60 plank matrices (0x13EC00) and the ropes'
 * vertex heights (0x13E660). Here the ground is DOA3's guest grid of the
 * converted area 0 (d2s_ground_grid), its height step g_d2s_hscale and
 * G_REF_Y; sb_height (the 0xDBE20 hook) keeps them DOA2U's whenever DOA3
 * samples the ground.
 *
 * DOA2U draw calls: DrawOpaqueObject and FUN_00288C00(.., 0x702) ->
 * d2s_draw_opaque; DrawObjectEx(.., 0x400, a) -> d2s_draw_alpha;
 * FUN_00287F10 (the object at each of N matrices) -> d2s_draw_opaque at
 * each. */
#define RECOMP_GENERATED_CODE
#include "recomp_types.h"
#include "gen/recomp_funcs.h"
#include "xbe_layout.h"
#include <stdio.h>
#include <string.h>
#include <math.h>
#include "../doa2u_stage.h"
#include "../doa2u_xbe.h"
#include "d2s.h"
#include "d2s_fx.h"
#include "suspbridge.h"

#define TAG "[SUSPBRIDGE]"
#define ST  D2S_SUSPBRIDGE

/* ── DOA3 ─────────────────────────────────────────────────────────────── */
#define A_STAGE_BANK_INDEX   D2S_VA(0xC59865u)   /* the slot being drawn */
#define A_SLOT_FILES         D2S_VA(0x5A0D70u)   /* per slot {xpr, dat, ?} */
#define A_WORLD_MATRIX       D2S_VA(0x5964B0u)
#define A_PAUSED             D2S_VA(0x5A27A0u)
#define A_PHASE              D2S_VA(0x596A37u)   /* round phase: 1 fight, 2 KO, 3 the KO replay, 4 win pose */
#define A_TIER_DONE          D2S_VA(0xC59862u)   /* a transition was applied (DetectStageFall waits) */
#define A_FALLING            D2S_VA(0x9B26BCu)   /* byte a fighter: 1 FALLING */
#define A_FALLER             D2S_VA(0x59301Cu)   /* the transition's faller */
#define A_THROW_TBL          D2S_VA(0x2D3CD8u)   /* DOA3's stage-fall throw moves: 6 rows of 24 bytes {u16 char, u16 throw, u16 moves at +4 / +6 / +8} */
#define N_THROW_TBL          6
#define P_CHAR  0x01u
#define P_X     0x04u
#define P_Y     0x08u
#define P_Z     0x0Cu
#define P_ROT   0x14u
#define P_MOVE  0x2Eu
#define P_STATE 0x33u   /* 1 JUMPING, 4 THROWING, 6 HOLDING, 0xA / 0xB thrown / held */
#define G_MIN_X   D2S_VA(0x9B80E0u)
#define G_CELL    D2S_VA(0x9B80E8u)
#define G_REF_Y   D2S_VA(0x9B80ECu)
#define G_COUNT_X D2S_VA(0x9B80F4u)
#define G_MIN_Z   D2S_VA(0x9B80FCu)
#define G_COUNT_Z D2S_VA(0x9B8100u)

/* ── DOA2.xbe ─────────────────────────────────────────────────────────── */
#define X_BR_CFG      0x6E26DCu   /* {from xyz, to xyz, width, s32 segments, segment, sag factor} */
#define X_BR_CFG2     0x6E270Cu   /* {1.0, s32 period, swing, load to sag, -, load to twist} */
#define X_BR_WEIGHTS  0x6E2728u   /* u8 by FighterId */
#define X_BR_SPRING   0x6E2748u   /* {damping 0.008, stiffness 0.1, push 0.002} */
#define X_FADES       0x77BBD0u   /* 17 x {s16 occluder, -, alpha, min, s8 area, mode, hidden, -} */
#define N_FADES       17
#define X_CYLS        0x77BA50u   /* 12 cylinders (ProcessCylinderOccluderFades) */
#define N_CYLS        12
#define X_SUNS        0x77B808u
#define X_FLARE_EL    0x77B858u
#define X_LIST_A      0x77B7A0u   /* u16 x 22, FUN_00288C00 */
#define X_LIST_B      0x77B7CCu   /* u16 x 28, not in area 3 */
#define X_OPQ_A       0x77B76Cu   /* u16 x 17 */
#define X_OPQ_B       0x77B790u   /* u16 x 8, not in area 3 */
#define X_BE_OPQ      0x77C7FCu   /* 0x21BE50: u16 x 6 */
#define X_BE_PAIRS    0x77C808u   /* {obj, fade} x 16 */
#define X_BE_TRI      0x77C848u   /* {obj, fade, fade} x 12 */
#define X_BE_LAST     0x77C890u   /* u16 */
#define X_PC_PAIRS    0x77BCE0u   /* 0x2174C0: {obj, fade} x 16 */
#define X_PC_PAIRS2   0x77BD20u   /* {obj, fade} x 35 */
#define X_INST_E1     0x77C4F0u   /* 15 x {xyz, rx, ry, rz, s16 fade} (28 bytes) */
#define X_POSTS_A     0x77C1A8u   /* 14 x {xyz, rx, ry, rz, s16 cyl, cyl, fade, set index} (32) */
#define X_POSTS_B     0x77C368u   /* 14 x {xyz, rx, ry, rz, s16 fade, set index} (28) */
#define X_SET_0       0x77C698u   /* 14 x {s16 obj, -, s16 group, -} */
#define X_SET_1       0x77C708u
#define X_SET_2       0x77C778u
#define X_LAMPS_A     0x77BDB0u   /* 17 x {xyz, rx, ry, rz, s16 fade, s16 kind} */
#define X_LAMPS_B     0x77BF90u   /* 13 */
#define X_LAMPS_C     0x77C100u   /* 6 */
#define X_PLANK_OBJ   0x77C7E8u   /* u16 x 10 */
#define X_LEDGE_EDGES 0x440DF8u   /* g_flSuspensionBridgeLedgeFallEdges: 3 segments */
#define X_LAND_RIVER  0x77D228u   /* 9 x {x, y, z, w} */
#define X_LAND_LEDGE  0x77D2B8u   /* 9 x {x, y, z, w} */
#define X_FL_BRIDGE   0x77D348u   /* fighter lights, 4 x 20 dwords (0x219A70) */
#define X_FL_BRIDGE_W 0x77D488u   /* ... win pose / menu */
#define X_FL_LOWER    0x77D5C8u
#define X_FL_LOWER_W  0x77D708u
#define X_PROPS       0x77B9D0u   /* 2 x 0x30 {x, y, z, -, r, h, r, extra, ..} */
#define X_WALL_PTS    0x77BA30u   /* 2 x {x, y, z, w} */

/* objects (DOA2U ids: the offsets in the code / 4) */
#define O_STATIC_BRIDGE 0xA2   /* 0x288 */
#define O_ROPE_A        0xA4   /* 0x290 */
#define O_ROPE_B        0xA5   /* 0x294 */
#define O_E1            0xE1   /* 900 */
#define O_POST_EXTRA    0x2E   /* 0xB8: with post object 0x65 */
#define O_104           0x104  /* 0x410 */
#define O_B5            0xB5   /* 0x2D4 */
#define O_B6            0xB6   /* 0x2D8 */
#define O_B7            0xB7   /* 0x2DC */
#define O_109           0x109  /* 0x424 */
#define O_B9            0xB9   /* 0x2E4 */
#define O_114           0x114  /* 0x450 */
#define O_DUST_A        0x10A  /* 0x428 */
#define O_DUST_B        0x10B
#define O_DUST_C        0x10C

/* DOA2U's stage SE records */
#define SE_BRIDGE_HIT   0x1F5u
#define SE_JUMP         0x202u
#define SE_IMPACT       0x205u

#define FX_BUDGET 300u

static int s_ready, s_inited, s_area;
static D2SMat s_stage;                  /* 0xE3B730: world + (0, 1, 0) */
static unsigned s_budget;
static unsigned s_rp_loaded = ~0u;      /* d2s_live_frames of the last played record */

static const uint8_t *s_x_cfg, *s_x_cfg2, *s_x_w, *s_x_spring;
static const uint8_t *s_x_lists, *s_x_be, *s_x_pc, *s_x_inst, *s_x_posts_a, *s_x_posts_b, *s_x_sets;
static const uint8_t *s_x_lamps, *s_x_planks, *s_x_land, *s_x_fl, *s_x_props, *s_x_wall;

static const void *xb(uint32_t va, uint32_t n) { return doa2u_xbe_at(va, n); }
static float rf(const uint8_t *p, uint32_t o) { float f; memcpy(&f, p + o, 4); return f; }
static int32_t ri(const uint8_t *p, uint32_t o) { int32_t v; memcpy(&v, p + o, 4); return v; }
static int16_t rs(const uint8_t *p, uint32_t o) { int16_t v; memcpy(&v, p + o, 2); return v; }
static int obj_ok(uint32_t id) { return id < 0x280u && d2s_obj_at(id) != 0; }
static uint32_t pl(int f) { return D2S_PLAYERS + (uint32_t)f * 0x68u; }
static int in_trans(void) { return MEM8(A_TIER_DONE) == 1; }
static int fight(void) { return MEM8(A_PHASE) == 1; }
/* DOA2U's TransitionID now: in the KO replay the area is the record's, so on
 * the bridge it is 0 whatever the round's last transition was */
static int tid_now(void) { return d2s_replay() && d2s_area(ST) == 0 ? 0 : d2s_tid(ST); }

static void opq(uint32_t id) { if (obj_ok(id)) d2s_draw_opaque(id); }
static void alp(uint32_t id, float a)
{
    if (!(a > 0.0f) || !s_budget || !obj_ok(id)) return;
    s_budget--;
    d2s_draw_alpha(id, a > 1.0f ? 1.0f : a);
}
/* DrawObjectEx(.., 0x400, a) or the opaque draw at a >= 1 */
static void faded(uint32_t id, float a) { if (a < 1.0f) alp(id, a); else opq(id); }
/* the work matrix: the stage's, then Translate, RotZ, RotY, RotX (DOA2U's order) */
static void at_trzyx(const uint8_t *e)
{
    d2s_w = s_stage;
    d2s_w_translate(rf(e, 0), rf(e, 4), rf(e, 8));
    d2s_w_rot_z((uint32_t)ri(e, 0x14) & 0xFFFFu);
    d2s_w_rot_y((uint32_t)ri(e, 0x10) & 0xFFFFu);
    d2s_w_rot_x((uint32_t)ri(e, 0xC) & 0xFFFFu);
}

/* ── the fades (0x77BBD4) and the cylinders (0x77BA50) ─────────────────── */
typedef struct { int16_t occ; float a, min; int8_t area; uint8_t mode, hidden; } Fade;
static Fade s_fade[N_FADES];
static D2SFxCyl s_cyl[N_CYLS];
static float fade_a(int i) { return i >= 0 && i < N_FADES ? s_fade[i].a : 1.0f; }
static float cyl_a(int i) { return i >= 0 && i < N_CYLS ? s_cyl[i].a : 1.0f; }
static void fades_reset(void)
{
    const uint8_t *p = (const uint8_t *)xb(X_FADES, N_FADES * 16u);
    int i;
    for (i = 0; i < N_FADES && p; i++) {
        const uint8_t *e = p + i * 16;
        s_fade[i].occ = rs(e, 0);
        s_fade[i].a = 1.0f;   /* Init: every alpha 1 */
        s_fade[i].min = rf(e, 8);
        s_fade[i].area = (int8_t)e[0xC];
        s_fade[i].mode = e[0xD];
        s_fade[i].hidden = 0;
    }
    /* FUN_0014A9C0(0x77BA50, 12) */
    if (doa2u_xbe_read(X_CYLS, s_cyl, sizeof s_cyl))
        for (i = 0; i < N_CYLS; i++) { s_cyl[i].a = 1.0f; s_cyl[i].hidden = 0; }
}
/* FUN_00217450: the fall camera is on (DOA2U: camera state 0x1B, or 3 in a
 * transition / stage-fall throw). Here: DOA3's transition. */
static int cam_fall(void) { return in_trans() || MEM8(A_FALLING) == 1 || MEM8(A_FALLING + 1u) == 1; }
/* SuspensionBridge_ProcessOccluderFades 0x21BBA0 */
static void occluder_fades(void)
{
    uint32_t sec = d2s_fx_dat_section(5), n;
    float rate = d2s_camera_cut() ? 1.0f : 0.1f, fp[2][3];
    int cam = cam_fall(), i, f, use[2];
    if (!sec || memcmp((const void *)XBOX_PTR(sec), "PVX", 3)) return;
    n = MEM32(sec + 0x10);
    for (f = 0; f < 2; f++) {
        use[f] = d2s_fighter_shown(f);
        if (use[f]) d2s_bone_pos(f, 0, fp[f]);
        else { fp[f][0] = 0.0f; fp[f][1] = 1.0f; fp[f][2] = 0.0f; }
    }
    for (i = 0; i < N_FADES; i++) {
        Fade *e = &s_fade[i];
        float a;
        e->hidden = 1;
        if ((!cam && e->mode == 1) || (cam && e->mode == 2)) { e->a = 1.0f; continue; }
        if ((e->area >= 0 && e->area != s_area) || e->occ < 0 || (uint32_t)e->occ >= n) { e->a = 1.0f; continue; }
        e->hidden = (uint8_t)d2s_occluder_clear(sec + MEM32(sec + 0x14u + (uint32_t)e->occ * 4u), &s_stage, (const float (*)[3])fp, use);
        a = e->a + (e->hidden ? rate : -rate);
        e->a = a > 1.0f ? 1.0f : (a < e->min ? e->min : a);
    }
}

/* ── the bridge (0x13D760-0x13EEA0) ───────────────────────────────────── */
#define BR_MAX 128
typedef struct {
    float x0, y0, z0, x1, y1, z1, ang, len, width, inv_hw;   /* +8 .. +0x2C */
    int nseg;                                                /* +0x30 */
    float seglen, invseg, sagk, k40, k44;                    /* +0x34 .. +0x44 */
    int32_t phase;                                           /* +0x48 */
    float osc, load_k, twist_k;                              /* +0x4C, +0x54, +0x68 */
    float sag[BR_MAX + 1], pos[BR_MAX + 1], vel[BR_MAX + 1], tw[BR_MAX + 1];   /* +0x50, +0x5C, +0x60, +0x64 */
} Bridge;
/* the fighters' loads (0xE0D580 + f * 0x40) */
typedef struct { int mode; float a, tgt, sx, sz, tx, tz, ratio, load, x, z; int seg; float p, pd, q, qd; } Load;
static Bridge s_br;
static Load s_ld[2];
static int s_first;                 /* 0xE0D614 */
static int s_br_ok, s_br_reset;     /* 0xE0D600 */
static float s_k_damp, s_k_stiff, s_k_push;
static uint16_t s_rec_phase;        /* ReplayData +0x62 */
static int s_rp_phase_ok;
static uint16_t s_rp_phase;
static D2SMat s_plank[BR_MAX];
static int16_t s_plank_obj[60];     /* 0xE3B180 (0x217DA0) */
static uint32_t s_grid_written, s_grid_xpr;
static unsigned s_grid_epoch;
static float s_rope_x[4096], s_rope_y[4096];   /* 0x13E520's copy (stage data +0x30000): x, y */
static uint32_t s_rope_n, s_rope_xpr;
static unsigned s_rope_epoch;

typedef struct { float a, b, c, d; int n; } Piece;
/* FUN_0013D9B0: the pieces' quartics (((a t + b) t + c) t + d) t, t on by step */
static void pieces_eval(float *out, const Piece *p, int np, float step, int max)
{
    float t = 0.0f;
    int k = 0, i, j;
    for (i = 0; i < np; i++)
        for (j = 0; j < p[i].n && k < max; j++) {
            out[k++] = (((p[i].a * t + p[i].b) * t + p[i].c) * t + p[i].d) * t;
            t += step;
        }
}
/* FUN_0013D830 */
static void loads_clear(void)
{
    memset(s_ld, 0, sizeof s_ld);
    s_ld[0].mode = s_ld[1].mode = 2;
    s_ld[0].a = s_ld[1].a = s_ld[0].tgt = s_ld[1].tgt = 1.0f;
}
/* FUN_0013E760 (+ 0x13D940 outside cutscene 0x90: the spring at rest) */
static int br_setup(void)
{
    Bridge *b = &s_br;
    float dx, dz, k;
    Piece p;
    if (!s_x_cfg || !s_x_cfg2) return 0;
    memset(b, 0, sizeof *b);
    b->x0 = rf(s_x_cfg, 0); b->y0 = rf(s_x_cfg, 4); b->z0 = rf(s_x_cfg, 8);
    b->x1 = rf(s_x_cfg, 0xC); b->y1 = rf(s_x_cfg, 0x10); b->z1 = rf(s_x_cfg, 0x14);
    dx = b->x1 - b->x0; dz = b->z1 - b->z0;
    b->ang = atan2f(0.0f - dz, dx);
    b->len = sqrtf(dz * dz + dx * dx);
    b->width = rf(s_x_cfg, 0x18);
    b->inv_hw = 1.0f / (b->width * 0.5f);
    b->nseg = ri(s_x_cfg, 0x1C);
    b->seglen = rf(s_x_cfg, 0x20);
    b->sagk = rf(s_x_cfg, 0x24);
    if (b->nseg <= 0 || b->nseg > BR_MAX || !(b->seglen > 0.0f) || !(b->len > 0.0f)) return 0;
    b->invseg = 1.0f / b->seglen;
    b->k40 = b->k44 = 76.8f / (b->len * b->len * b->len * b->len);   /* 0x13E760's 76.8 */
    k = b->k40 * b->sagk * 0.041666668f;
    p.a = 0.0f - k;
    p.b = 0.0f - b->len * k * -2.0f;
    p.c = 0.0f;
    p.d = 0.0f - b->len * b->len * b->len * k;
    p.n = b->nseg + 1;
    pieces_eval(b->sag, &p, 1, b->seglen, b->nseg + 1);
    return 1;
}
static int area0_ground(void) { return s_area == 0 && tid_now() == 0; }
/* FUN_0013DB00: the area-0 ground from the bridge (height scale 1000, ref y
 * y0 - 1 - 4); outside the beam the ends' values (DOA2U reads past its
 * arrays there) */
static void ground_write(void)
{
    const Bridge *b = &s_br;
    uint32_t grid = d2s_ground_grid(), cx, cz, ix, iz;
    float cell, fx, fz0, dfx, dfz;
    if (!grid || !s_br_ok) return;
    cx = MEM32(G_COUNT_X); cz = MEM32(G_COUNT_Z); cell = MEMF(G_CELL);
    if (!cx || !cz || cx > 4096 || cz > 4096) return;
    fz0 = (MEMF(G_MIN_Z) - b->z0) * b->inv_hw;
    fx = (MEMF(G_MIN_X) - b->x0) * b->invseg;
    dfx = b->invseg * cell;
    dfz = b->inv_hw * cell;
    for (ix = 0; ix < cx; ix++, fx += dfx) {
        int k = (int)fx;
        float fr = fx - (float)k, s0, s1, t0, t1, fz = fz0;
        if (k < 0) { k = 0; fr = 0.0f; }
        if (k > b->nseg - 1) { k = b->nseg - 1; fr = 1.0f; }
        s0 = b->sag[k]; s1 = b->sag[k + 1]; t0 = b->tw[k]; t1 = b->tw[k + 1];
        for (iz = 0; iz < cz; iz++, fz += dfz) {
            uint32_t at = grid + (ix * cz + iz) * 2u;
            float c = fz < -1.5f ? -1.5f : (fz > 1.5f ? 1.5f : fz);
            int h = (int)(((t1 - t0) * fr + t0) * 1000.0f * c + ((s1 - s0) * fr + s0 + 4.0f) * 1000.0f);
            if (h < 0) h = 0; else if (h > 0xFFF) h = 0xFFF;
            MEM16(at) = (uint16_t)((MEM16(at) & 0xF000u) | (uint32_t)h);
        }
    }
    s_grid_written = grid;
    MEMF(G_REF_Y) = (b->y0 - 1.0f) - 4.0f;
    g_d2s_hscale = 1.0f / 1000.0f;   /* HeightScaleFactor 1000 */
}
/* FUN_0013DCA0: fighter f's load */
static void br_load(int f)
{
    Load *l = &s_ld[f];
    uint32_t p = pl(f);
    uint8_t st = MEM8(p + P_STATE), c0 = MEM8(pl(0) + P_CHAR), c1 = MEM8(pl(1) + P_CHAR);
    unsigned w0 = s_x_w && c0 < 32 ? s_x_w[c0] : 4u, w1 = s_x_w && c1 < 32 ? s_x_w[c1] : 4u;
    int throwing = st == 4 || st == 6 || st == 0xA || st == 0xB;   /* ThrowStageCollision is not DOA3's: as clear */
    float tgt;
    l->ratio = (float)(int)(f ? w1 : w0) / (float)(w0 + w1 ? w0 + w1 : 1u);
    if (MEM8(A_PHASE) == 4) { l->mode = 1; l->a = 1.0f; tgt = 1.0f; }
    else if (!d2s_fighter_shown(f)) { l->mode = 1; tgt = 0.0f; }
    else if (st == 1 && !throwing) { l->mode = 1; tgt = 0.0f; }   /* MOUNT_STATE_HIGH_JUMP: DOA3's JUMPING */
    else if (l->mode != 1 || l->a <= 0.1f) {
        float x = MEMF(p + P_X), z = MEMF(p + P_Z), y = MEMF(p + P_Y), deck;
        int k = (int)((x - s_br.x0) * s_br.invseg);
        l->tx = x; l->tz = z;
        if (k < 0) k = 0;
        if (k > s_br.nseg) k = s_br.nseg;
        deck = s_br.y0 + s_br.sag[k];
        if (y - deck < 0.1f) { tgt = 0.9f; l->mode = 3; }   /* GROUNDED (DOA3 has no MountState: on the deck) */
        else { tgt = 1.0f; l->mode = 2; }
    } else tgt = 0.0f;
    l->tgt = tgt;
    if (s_area != 0) l->tgt = 0.0f;
    if (l->mode != 0) {
        if (l->a > 0.1f) {
            float dx = (l->tx - l->sx) * 0.5f, dz = (l->tz - l->sz) * 0.5f;
            dx = dx > 0.1f ? 0.1f : (dx < -0.1f ? -0.1f : dx);
            dz = dz > 0.1f ? 0.1f : (dz < -0.1f ? -0.1f : dz);
            l->sx += dx; l->sz += dz;
        } else { l->sx = l->tx; l->sz = l->tz; }
        l->a = l->tgt * 0.25f + l->a * 0.75f;
    }
    l->x = l->sx; l->z = l->sz;
    l->load = l->a * l->ratio;
}
/* FUN_0013D870: the swing's phase (only in FIGHT; 0 after a transition) */
static void br_phase(void)
{
    Bridge *b = &s_br;
    int32_t period = fight() ? ri(s_x_cfg2, 4) : 0, inc = 0;
    b->osc = rf(s_x_cfg2, 8);
    b->load_k = rf(s_x_cfg2, 0xC);
    b->twist_k = rf(s_x_cfg2, 0x14);
    if (period > 0 && MEM8(A_PAUSED) != 1) inc = 0x10000 / period;
    if (tid_now() == 0) b->phase += inc;
    else b->phase = 0;
}
/* FUN_0013DED0: the loads' segments and terms */
static void br_segments(void)
{
    Bridge *b = &s_br;
    int f;
    for (f = 0; f < 2; f++) {
        Load *l = &s_ld[f];
        float zz = (l->z - b->z0) * b->inv_hw, dx = l->x - b->x0, w = l->load * b->k44;
        zz = zz > 1.0f ? 1.0f : (zz < -1.0f ? -1.0f : zz);
        l->seg = tid_now() == 0 ? (int)(b->invseg * dx) : -1;
        if (l->seg < 0 || l->seg >= b->nseg) { l->seg = 0; l->p = l->pd = l->q = l->qd = 0.0f; continue; }
        l->p = b->load_k * w;
        l->pd = l->p * dx;
        l->q = b->twist_k * w * zz;
        l->qd = l->q * dx;
    }
    s_first = s_ld[1].seg <= s_ld[0].seg;
}
/* FUN_0013DFD0 (sag, with the swing) and FUN_0013E3C0 (twist, without) */
static void br_curve(float *out, int sag)
{
    Bridge *b = &s_br;
    const Load *F = &s_ld[s_first], *O = &s_ld[s_first ^ 1];
    float L = b->len, q = 0.0f, a = 0.0f, S0, S1, bb, d;
    Piece p[3];
    if (sag) {
        q = b->k40 * (b->sagk - d2s_fx_cos16(b->phase) * b->osc);
        a = q * -0.041666668f;
        S0 = s_ld[1].p + s_ld[0].p; S1 = s_ld[1].pd + s_ld[0].pd;
        bb = ((q * L * 0.5f + S0) - S1 / L) * 0.16666667f;
        d = 0.0f - (((S0 * 0.5f + bb + a * L) * L + S1 * -0.5f) * L);
        p[1].b = F->p * 0.5f + bb; p[1].c = F->pd * -0.5f;
        p[2].b = O->p * 0.5f + p[1].b; p[2].c = p[1].c - O->pd * 0.5f;
    } else {
        S0 = s_ld[1].q + s_ld[0].q; S1 = s_ld[1].qd + s_ld[0].qd;
        bb = ((L * 0.0f + S0) - S1 / L) * 0.16666667f;
        d = 0.0f - (((S0 * 0.5f + bb + L * 0.0f) * L + S1 * -0.5f) * L);
        p[1].b = F->q * 0.5f + bb; p[1].c = F->qd * -0.5f;
        p[2].b = O->q * 0.5f + p[1].b; p[2].c = p[1].c - O->qd * 0.5f;
    }
    p[0].a = p[1].a = p[2].a = a;
    p[0].b = bb; p[0].c = 0.0f;
    p[0].d = p[1].d = p[2].d = d;
    p[0].n = F->seg;
    p[1].n = O->seg - F->seg;
    p[2].n = ((b->nseg - p[1].n) - F->seg) + 1;
    pieces_eval(out, p, 3, b->seglen, b->nseg + 1);
}
/* FUN_0013E170: the spring */
static void br_spring(void)
{
    Bridge *b = &s_br;
    int f, i, n = b->nseg;
    for (f = 0; f < 2; f++) {
        int s = s_ld[f].seg;
        if (s > 0 && s < n) {
            float imp = s_ld[f].p > 0.0f ? 0.0f - s_k_push : 0.0f;
            b->pos[s - 1] -= imp; b->pos[s] -= imp; b->pos[s + 1] -= imp;
        }
    }
    for (i = 1; i < n; i++) {
        float v = (((b->pos[i + 1] + b->pos[i - 1]) - b->pos[i] * 2.0f) * s_k_stiff - b->vel[i] * s_k_damp) + b->vel[i];
        b->vel[i] = v > 0.1f ? 0.1f : (v < -0.1f ? -0.1f : v);
    }
    for (i = 1; i < n; i++) {
        float v = b->vel[i], q;
        v = v > 0.02f ? 0.02f : (v < -0.02f ? -0.02f : v);
        q = b->pos[i] + v;
        b->pos[i] = q > 0.04f ? 0.04f : (q < -0.04f ? -0.04f : q);
    }
    b->pos[0] = b->vel[0] = b->pos[n] = b->vel[n] = 0.0f;
}
/* FUN_0013EAE0: a step (in the replay the phase is the record's) */
static void br_step(void)
{
    if (d2s_replay() && s_rp_phase_ok) s_br.phase = s_rp_phase;
    br_phase();
    br_segments();
    br_curve(s_br.sag, 1);
    br_spring();
    br_curve(s_br.tw, 0);
    if (!d2s_replay() && MEM8(A_PHASE) != 4) s_rec_phase = (uint16_t)s_br.phase;
}
/* FUN_0013EB70: a frame */
static void br_frame(void)
{
    if (!s_br_ok) return;
    if (s_br_reset) { loads_clear(); s_br_reset = 0; }
    else if (MEM8(A_PAUSED) == 1) return;
    br_load(0);
    br_load(1);
    br_step();
    if (area0_ground()) ground_write();
}
/* FUN_0013EE40 -> 0x13EDB0: a new round's bridge (the ground at once) */
static void br_init(void)
{
    s_br_ok = br_setup();
    s_br_reset = 1;
    if (s_br_ok && area0_ground()) ground_write();
    br_frame();
}
/* FaceTowards 0x285840 (from (0, 1, 0) to n) */
static void face_up(D2SMat *m, const float *n)
{
    static const float a[3] = { 0.0f, 1.0f, 0.0f };   /* 0x7AFE10 */
    float vx = n[2] * a[1] - n[1] * a[2], vy = a[2] * n[0] - n[2] * a[0], vz = n[1] * a[0] - a[1] * n[0];
    float c = a[0] * n[0] + n[2] * a[2] + n[1] * a[1], h;
    memset(m, 0, sizeof *m);
    if (c + 1.0f <= 1e-15f) { m->m[0] = m->m[5] = m->m[10] = m->m[15] = 1.0f; return; }
    h = 1.0f / (c + 1.0f);
    m->m[0] = h * vx * vx + c; m->m[1] = h * vy * vx + vz; m->m[2] = h * vz * vx - vy;
    m->m[4] = h * vy * vx - vz; m->m[5] = h * vy * vy + c; m->m[6] = h * vz * vy + vx;
    m->m[8] = h * vz * vx + vy; m->m[9] = h * vz * vy - vx; m->m[10] = h * vz * vz + c;
    m->m[15] = 1.0f;
}
static void m_mul(D2SMat *o, const D2SMat *l, const D2SMat *r)
{
    D2SMat t;
    int x, y, z;
    for (x = 0; x < 4; x++)
        for (y = 0; y < 4; y++) {
            float s = 0.0f;
            for (z = 0; z < 4; z++) s += l->m[x * 4 + z] * r->m[z * 4 + y];
            t.m[x * 4 + y] = s;
        }
    *o = t;
}
/* FUN_0013EC00: the plank matrices (I, Translate(from), TurnByRadiansY) */
static void br_planks(void)
{
    const Bridge *b = &s_br;
    D2SMat w;
    float s = sinf(b->ang), c = cosf(b->ang), x = b->seglen * 0.5f;
    int i, k;
    memset(&w, 0, sizeof w);
    w.m[0] = w.m[5] = w.m[10] = w.m[15] = 1.0f;
    w.m[12] = b->x0; w.m[13] = b->y0; w.m[14] = b->z0;
    for (k = 0; k < 4; k++) {   /* rows 3 and 1 (0x285450) */
        float r1 = w.m[k], r3 = w.m[8 + k];
        w.m[8 + k] = c * r3 + s * r1;
        w.m[k] = c * r1 - s * r3;
    }
    for (i = 0; i < b->nseg; i++, x += b->seglen) {
        float up[3], dv[3], n[3], l;
        up[0] = 0.0f; up[1] = (b->tw[i] + b->tw[i + 1]) * 0.5f; up[2] = 1.0f;
        dv[0] = b->seglen; dv[1] = (b->sag[i + 1] + b->pos[i + 1]) - (b->pos[i] + b->sag[i]); dv[2] = 0.0f;
        n[0] = up[1] * dv[2] - up[2] * dv[1];
        n[1] = up[2] * dv[0] - up[0] * dv[2];
        n[2] = up[0] * dv[1] - up[1] * dv[0];
        l = sqrtf(n[0] * n[0] + n[1] * n[1] + n[2] * n[2]);
        if (l > 0.0f) { n[0] /= l; n[1] /= l; n[2] /= l; }
        face_up(&s_plank[i], n);
        s_plank[i].m[12] = x;
        s_plank[i].m[13] = (b->sag[i + 1] + b->pos[i + 1] + b->pos[i] + b->sag[i]) * 0.5f;
        s_plank[i].m[14] = 0.0f;
        s_plank[i].m[15] = 1.0f;
        m_mul(&s_plank[i], &s_plank[i], &w);
    }
}
/* FUN_0013E520: the rope's vertices as loaded (object 0xA4's first stream) */
static uint32_t rope_vb(uint32_t id, uint32_t *data, uint32_t *stride)
{
    int32_t lay[4][3];
    uint32_t vb = 0, nv;
    unsigned k;
    if (!obj_ok(id) || !doa2u_xbe_read(0x7AFF68u, lay, sizeof lay)) return 0;
    for (k = 0; k < 2; k++) {   /* the first stream with vertices (DOA2U streams 0, 1 are DOA3's 0, 2) */
        nv = d2s_fx_stream_vb(d2s_obj_at(id), k, &vb);
        if (nv && vb) break;
    }
    if (k == 2 || !nv || nv > 4096u) return 0;
    *data = MEM32(vb + 4u) & 0x03FFFFFFu;
    *stride = (uint32_t)(lay[k][0] + lay[k][1] + lay[k][2]) * 4u;
    if (!*data || *stride < 12u || *stride > 0x100u) return 0;
    return nv;
}
static void ropes_copy(uint32_t xpr)
{
    uint32_t data, stride, nv = rope_vb(O_ROPE_A, &data, &stride), i;
    s_rope_n = 0;
    if (!nv) return;
    for (i = 0; i < nv; i++) { s_rope_x[i] = MEMF(data + i * stride); s_rope_y[i] = MEMF(data + i * stride + 4u); }
    s_rope_n = nv;
    s_rope_xpr = xpr;
    s_rope_epoch = d2s_slot_epoch(MEM8(A_STAGE_BANK_INDEX));
}
/* FUN_0013E660: a rope's vertex heights (both ropes from 0xA4's copy) */
static void rope_update(uint32_t id, float off)
{
    const Bridge *b = &s_br;
    uint32_t data, stride, nv = rope_vb(id, &data, &stride), i;
    if (nv > s_rope_n) nv = s_rope_n;
    for (i = 0; i < nv; i++) {
        float t = (s_rope_x[i] - b->x0) * b->invseg, y0, y1;
        int k = (int)t;
        if (k < 0 || k >= b->nseg) continue;
        y0 = off * b->tw[k] + b->sag[k];
        y1 = b->tw[k + 1] * off + b->sag[k + 1];
        MEMF(data + i * stride + 4u) = ((y1 - y0) * (t - (float)k) + y0 + s_rope_y[i]) - b->y0;
    }
}
/* FUN_00217DA0: the planks' objects */
static void planks_table(void)
{
    int i;
    for (i = 0; i < 60; i++) {
        int16_t o = s_x_planks ? rs(s_x_planks, (uint32_t)(i % 10) * 2u) : -1;
        switch (i) {   /* 0x217DA0's code immediates: the broken planks */
        case 5: o = 0x31; break;
        case 6: case 0x33: o = -1; break;
        case 7: o = 0x32; break;
        case 8: o = 0x33; break;
        case 9: o = 0x34; break;
        case 10: o = 0x35; break;
        case 0x31: o = 0x36; break;
        case 0x32: o = 0x37; break;
        case 0x34: o = 0x38; break;
        case 0x35: o = 0x39; break;
        default: break;
        }
        s_plank_obj[i] = o;
    }
}
/* SuspensionBridge_ProcessBridgePlanks 0x217F00 */
static void planks_draw(int live)
{
    int i;
    if (s_area != 0 && (!in_trans() || d2s_prev_area(ST) != 0)) {
        d2s_w = s_stage;
        opq(O_STATIC_BRIDGE);
        return;
    }
    if (live) br_frame();
    if (!s_br_ok) return;
    br_planks();
    if (live) { rope_update(O_ROPE_A, 1.25f); rope_update(O_ROPE_B, -1.25f); }
    for (i = 0; i < 60 && i < s_br.nseg; i++) {
        if (s_plank_obj[i] < 0) continue;
        m_mul(&d2s_w, &s_plank[i], &d2s_world);
        opq((uint32_t)s_plank_obj[i]);
    }
    d2s_w = s_stage;
}
/* SuspensionBridge_DrawLights 0x2209B0's ropes (slot 0) */
static void ropes_draw(void)
{
    if (!(s_area == 0 || (in_trans() && d2s_prev_area(ST) == 0))) return;
    d2s_w = s_stage; d2s_w_translate(0.0f, 0.0f, 1.25f); opq(O_ROPE_A);
    d2s_w = s_stage; d2s_w_translate(0.0f, 0.0f, -1.25f); opq(O_ROPE_B);
    d2s_w = s_stage;
}

/* ── the scenery ──────────────────────────────────────────────────────── */
static void list_u16(uint32_t va, int n, int faded288)
{
    const uint8_t *p = (const uint8_t *)xb(va, (uint32_t)n * 2u);
    int i;
    (void)faded288;
    d2s_w = s_stage;
    for (i = 0; p && i < n; i++) opq((uint16_t)rs(p, (uint32_t)i * 2u));
}
/* FUN_0021BE50 */
static void draw_21be50(void)
{
    const uint8_t *p;
    int i;
    float a, b;
    d2s_w = s_stage;
    list_u16(X_BE_OPQ, 6, 0);
    if ((p = (const uint8_t *)xb(X_BE_PAIRS, 16u * 4u)) != NULL)
        for (i = 0; i < 16; i++) {
            int16_t o = rs(p, (uint32_t)i * 4u), f = rs(p, (uint32_t)i * 4u + 2u);
            if (f < 0 || fade_a(f) >= 1.0f) opq((uint16_t)o); else alp((uint16_t)o, fade_a(f));
        }
    if ((p = (const uint8_t *)xb(X_BE_TRI, 12u * 6u)) != NULL)
        for (i = 0; i < 12; i++) {
            int16_t o = rs(p, (uint32_t)i * 6u), f1 = rs(p, (uint32_t)i * 6u + 2u), f2 = rs(p, (uint32_t)i * 6u + 4u);
            a = f1 < 0 ? 1.0f : fade_a(f1);
            b = f2 < 0 ? 1.0f : fade_a(f2);
            if (a == b && a == 1.0f) continue;   /* shown only while one fades */
            if (a <= b) a = b;
            faded((uint16_t)o, a);
        }
    a = fade_a(16); b = fade_a(6);
    if (a != 1.0f || b != 1.0f || fade_a(13) != 1.0f) {   /* 0x77BCD4 / 0x77BC34 / 0x77BCA4 */
        if (a <= b) a = b;
        if (fade_a(13) > a) a = fade_a(13);
        faded(O_104, a);
    }
    if ((p = (const uint8_t *)xb(X_BE_LAST, 2u)) != NULL) opq((uint16_t)rs(p, 0));   /* 0xE3B434 0 / 3: no bridge-end fall running */
}
/* FUN_002174C0 */
static void draw_2174c0(void)
{
    const uint8_t *p;
    int i;
    d2s_w = s_stage;
    if ((p = (const uint8_t *)xb(X_PC_PAIRS, 16u * 4u)) != NULL)
        for (i = 0; i < 16; i++) {
            int16_t o = rs(p, (uint32_t)i * 4u), f = rs(p, (uint32_t)i * 4u + 2u);
            if (f < 0 || fade_a(f) >= 1.0f) opq((uint16_t)o); else alp((uint16_t)o, fade_a(f));
        }
    if ((p = (const uint8_t *)xb(X_PC_PAIRS2, 35u * 4u)) != NULL)
        for (i = 0; i < 35; i++) {
            int16_t o = rs(p, (uint32_t)i * 4u), f = rs(p, (uint32_t)i * 4u + 2u);
            if (f < 0 || fade_a(f) >= 1.0f) opq((uint16_t)o); else alp((uint16_t)o, fade_a(f));
        }
}
/* SuspensionBridge_DrawBridgeObjects 0x217590 */
static void bridge_objects(void)
{
    static const uint16_t k_g0[4] = { 0x9E, 0x9F, 0x9C, 0x9D }, k_g1[2] = { 0xC2, 0xC1 };   /* 0x278 / 0x27C / 0x270 / 0x274, 0x308 / 0x304 */
    static D2SMat pal[2][32];
    const uint8_t *p, *set;
    int n[2] = { 0, 0 }, i, j, cam = cam_fall(), tid = tid_now(), on;
    uint32_t set_va;
    if ((p = (const uint8_t *)xb(X_INST_E1, 15u * 28u)) != NULL)
        for (i = 0; i < 15; i++) {
            const uint8_t *e = p + i * 28;
            int16_t f = rs(e, 0x18);
            at_trzyx(e);
            faded(O_E1, f < 0 ? 1.0f : fade_a(f));
        }
    if (s_area == 0) set_va = X_SET_0;
    else if (s_area == 1) set_va = cam ? X_SET_0 : X_SET_1;
    else if (cam) set_va = d2s_prev_area(ST) != 0 ? X_SET_1 : X_SET_0;
    else set_va = X_SET_2;
    set = (const uint8_t *)xb(set_va, 14u * 8u);
    if (set && (p = (const uint8_t *)xb(X_POSTS_A, 14u * 32u)) != NULL)
        for (i = 0; i < 14; i++) {
            const uint8_t *e = p + i * 32;
            int16_t c1 = rs(e, 0x18), c2 = rs(e, 0x1A), fd = rs(e, 0x1C), ix = rs(e, 0x1E);
            float a = c1 < 0 ? 1.0f : cyl_a(c1), b = c2 < 0 ? 1.0f : cyl_a(c2), fa = fd < 0 ? 1.0f : fade_a(fd);
            uint16_t o;
            int g;
            if (ix < 0 || ix >= 14) continue;
            o = (uint16_t)rs(set, (uint32_t)ix * 8u); g = rs(set, (uint32_t)ix * 8u + 4u) != 0;
            at_trzyx(e);
            if (b <= a) a = b;
            if (fa <= a) a = fa;
            if (a < 1.0f) {
                if (o == 0x65) faded(O_POST_EXTRA, fa < 1.0f ? a : 1.0f);
                alp(o, a);
                if (!g) for (j = 0; j < 4; j++) alp(k_g0[j], a);
                else for (j = 0; j < 2; j++) alp(k_g1[j], a);
            } else {
                opq(o);
                if (o == 0x65) opq(O_POST_EXTRA);
                if (n[g] < 32) pal[g][n[g]++] = d2s_w;
            }
        }
    if (set && (p = (const uint8_t *)xb(X_POSTS_B, 14u * 28u)) != NULL)
        for (i = 0; i < 14; i++) {
            const uint8_t *e = p + i * 28;
            int16_t fd = rs(e, 0x18), ix = rs(e, 0x1A);
            float a = fd < 0 ? 1.0f : fade_a(fd);
            uint16_t o;
            int g;
            if (ix < 0 || ix >= 14) continue;
            o = (uint16_t)rs(set, (uint32_t)ix * 8u); g = rs(set, (uint32_t)ix * 8u + 4u) != 0;
            at_trzyx(e);
            if (a >= 1.0f) {
                opq(o);
                if (o == 0x65) opq(O_POST_EXTRA);
                if (n[g] < 32) pal[g][n[g]++] = d2s_w;
            } else {
                if (o == 0x65) opq(O_POST_EXTRA);
                alp(o, a);
                if (!g) for (j = 0; j < 4; j++) alp(k_g0[j], a);
                else for (j = 0; j < 2; j++) alp(k_g1[j], a);
            }
        }
    /* FUN_00287F10: the rope ends at every post's matrix */
    for (j = 0; j < 4; j++) for (i = 0; i < n[0]; i++) { d2s_w = pal[0][i]; opq(k_g0[j]); }
    for (j = 0; j < 2; j++) for (i = 0; i < n[1]; i++) { d2s_w = pal[1][i]; opq(k_g1[j]); }
    /* the lamps: lit while the bridge stands (TID 0) or a fall from it is filmed */
    on = tid == 0 || ((tid == 1 || tid == 4 || tid == 5 || tid == 6 || tid == 7 || tid == 8) && cam);
    if ((p = (const uint8_t *)xb(X_LAMPS_A, 17u * 28u)) != NULL)
        for (i = 0; i < 17; i++) {
            const uint8_t *e = p + i * 28;
            int16_t fd = rs(e, 0x18), kind = rs(e, 0x1A);
            at_trzyx(e);
            faded((on ? kind == 1 : kind == 2) ? 0xBE : 0x2B, fd < 0 ? 1.0f : fade_a(fd));   /* 0x2F8 / 0xAC */
        }
    if ((p = (const uint8_t *)xb(X_LAMPS_B, 13u * 28u)) != NULL)
        for (i = 0; i < 13; i++) {
            const uint8_t *e = p + i * 28;
            int16_t fd = rs(e, 0x18), kind = rs(e, 0x1A);
            at_trzyx(e);
            faded(((kind == 1 && on) || (kind == 2 && !on)) ? 0xBF : 0x2C, fd < 0 ? 1.0f : fade_a(fd));   /* 0x2FC / 0xB0 */
        }
    if ((p = (const uint8_t *)xb(X_LAMPS_C, 6u * 28u)) != NULL)
        for (i = 0; i < 6; i++) {
            const uint8_t *e = p + i * 28;
            int16_t fd = rs(e, 0x18), kind = rs(e, 0x1A);
            at_trzyx(e);
            faded((kind == 0 || !on) ? 0x2D : 0xC0, fd < 0 ? 1.0f : fade_a(fd));   /* 0xB4 / 0x300 */
        }
    d2s_w = s_stage;
    (void)k_g1;
}

/* ── the lens flare (0x77B808), the ground dust ───────────────────────── */
static D2SFxFlare s_flare;
static int s_flare_ok, s_dust_ok;

/* ── the fighter lights (0x219A70: 20-dword rows made descs) ──────────── */
const uint32_t *sb_fighter_lights(int win)
{
    static uint32_t out[4 * 22];
    uint32_t va = d2s_area(ST) == 0 ? (win ? X_FL_BRIDGE_W : X_FL_BRIDGE) : (win ? X_FL_LOWER_W : X_FL_LOWER);
    const uint32_t *src = (const uint32_t *)xb(va, 80u * 4u);
    int k;
    if (!src) return NULL;
    for (k = 0; k < 4; k++) {
        const uint32_t *e = src + k * 20;
        uint32_t *d = out + k * 22;
        d[0] = e[0]; d[1] = 0; d[2] = e[1]; d[3] = e[2]; d[4] = e[3]; d[5] = 0;
        memcpy(d + 6, e + 4, 16u * 4u);
    }
    return out;
}

/* ── the transitions (D2STiers) ───────────────────────────────────────── */
/* FUN_001020D0: fighter f is in one of the stage-fall throws. DOA3 has the
 * same table (0x2D3CD8, DOA3's move ids), so DOA3's is read. */
static int throw_check(int f)
{
    uint32_t p = pl(f);
    uint8_t st = MEM8(p + P_STATE);
    uint16_t mv = MEM16(p + P_MOVE), ch = MEM8(p + P_CHAR);
    int r;
    if (st != 4 && st != 6) return 0;
    for (r = 0; r < N_THROW_TBL; r++) {
        uint32_t e = A_THROW_TBL + (uint32_t)r * 24u;
        if (MEM16(e) != ch) continue;
        if (MEM16(e + 4) == mv || MEM16(e + 6) == mv || MEM16(e + 8) == mv) return 1;
    }
    return 0;
}
/* SetupSubStage 0x144660: the area of a TransitionID */
static int area_of_tid(int t)
{
    switch (t) {
    case 1: case 6: case 8: return 1;
    case 2: return 2;
    case 3: case 4: case 5: case 7: return 3;
    case 9: return 4;
    default: return 0;
    }
}
/* GetNextTransitionID 0x1441B0, the Suspension Bridge case (its code immediates) */
static int sb_next_area(int f, float x, float z, int area, int *tid)
{
    int t = 0;
    if (area != 0) t = (area != 1) + 2;
    else {
        if (f > 1 || !throw_check(f)) {
            if (x > 4.5f) t = z <= 0.0f ? 6 : 5;
            else if (x < -3.0f) t = z > 0.0f ? 7 : 8;
        }
        if (!t) t = z > 0.0f ? 4 : 1;
    }
    *tid = t;
    return area_of_tid(t);
}
/* SuspensionBridge_GetNearestTransitionPoint 0x21F4F0 (its code immediates):
 * DOA2U's mode 2 (the target only) */
static int sb_landing(int f, float *wp, float *xyz)
{
    int tid = tid_now(), i, k = 0;
    const uint8_t *pts;
    float x, z, best = 100000.0f;
    (void)wp;
    if (f < 0 || f > 1 || (tid != 1 && tid != 4)) return 0;
    x = MEMF(pl(f) + P_X); z = MEMF(pl(f) + P_Z);
    if (throw_check(f)) {
        if (tid == 4 && (x > 2.5f || x < -2.0f)) { xyz[0] = x > 2.5f ? 2.5f : -2.0f; xyz[1] = -25.0f; xyz[2] = 9.5f; return 2; }
        if (tid == 1 && (x > 2.5f || x < -3.0f)) { xyz[0] = x > 2.5f ? 2.5f : -2.0f; xyz[1] = -18.5f; xyz[2] = -8.0f; return 2; }
    }
    pts = (const uint8_t *)xb(tid == 4 ? X_LAND_RIVER : X_LAND_LEDGE, 9u * 16u);
    if (!pts) return 0;
    for (i = 0; i < 9; i++) {
        float dx = rf(pts, (uint32_t)i * 16u) - x, dz = rf(pts, (uint32_t)i * 16u + 8u) - z, d = sqrtf(dx * dx + dz * dz);
        if (d < best) { best = d; k = i; }
    }
    xyz[0] = rf(pts, (uint32_t)k * 16u); xyz[1] = rf(pts, (uint32_t)k * 16u + 4u); xyz[2] = rf(pts, (uint32_t)k * 16u + 8u);
    return 2;
}
/* FUN_00107030: T5-T8's scripted placement of the faller (its code
 * immediates). D2STiers.place is not called by the core yet (see the doc's
 * "Core changes needed"); the ledge-fall reaction FUN_00104090(f, 2) has no
 * DOA3 mapping here and is left to the core's wiring. */
static int sb_place(int tid)
{
    static const struct { float x, z, y; uint16_t rot; } k_p[4] = {
        { 6.0f, 3.0f, 1.3f, 0x6000 }, { 6.0f, -3.0f, 1.3f, 0xA000 }, { -6.0f, 3.0f, 1.4f, 0x2000 }, { -6.0f, -3.0f, 1.4f, 0xE000 } };
    uint32_t p;
    int f = MEM8(A_FALLER);
    if (tid < 5 || tid > 8 || f < 0 || f > 1 || throw_check(f)) return 0;
    p = pl(f);
    MEMF(p + P_X) = k_p[tid - 5].x;
    MEMF(p + P_Z) = k_p[tid - 5].z;
    MEMF(p + P_Y) = k_p[tid - 5].y;
    MEM16(p + P_ROT) = k_p[tid - 5].rot;
    return 1;
}
/* DOA2U 0x13D760 (SuspensionBridge static deck height at x): quartic curve
 * from X_BR_CFG (0x6E26DC) and X_BR_CFG2 (0x6E270C), used by 0x1027B0 when
 * placing the assailant on the bridge deck before jumping down. */
static float sb_static_deck_height(float x)
{
    float x0, y0, x1, sag, L, q, a, b, d, t;
    if (!s_x_cfg || !s_x_cfg2) return 0.5f;
    x0 = rf(s_x_cfg, 0); y0 = rf(s_x_cfg, 4); x1 = rf(s_x_cfg, 0xC);
    sag = rf(s_x_cfg, 0x24) - rf(s_x_cfg2, 8);
    L = x1 - x0;
    if (!(L > 0.0f)) return y0;
    q = (sag / (L * L * L * L)) * 76.8f;
    a = q * -0.041666668f;
    b = q * L * 0.5f * 0.16666667f;
    d = -((a * L + b) * L * L);
    t = x - x0;
    return (((a * t + b) * t * t) + d) * t + y0;
}
/* DOA2U StartStageTransitionJump 0x1027B0 (0x102C2E..0x102C80): when jumping
 * off the bridge deck (PreviousTransitionID == 0), clamp z to -0.25 (if the
 * fall started on +z) or +0.25 (if <= 0) and sample the bridge deck height. */
static int sb_jump_anchor(int j, float *xyzw)
{
    float x, z;
    if (d2s_prev_tid(ST) != 0 || j < 0 || j > 1) return 0;
    if (MEM8(D2S_VA(0x9B2832u)) != 0xFFu) { x = MEMF(D2S_VA(0x9B26C4u)); z = MEMF(D2S_VA(0x9B26CCu)); }
    else { x = MEMF(pl(j) + P_X); z = MEMF(pl(j) + P_Z); }
    z = z > 0.0f ? -0.25f : 0.25f;
    xyzw[0] = x;
    xyzw[1] = sb_static_deck_height(x);
    xyzw[2] = z;
    xyzw[3] = 0.0f;
    return 1;
}
static D2STiers s_tiers;
static void tiers_fill(void)
{
    memset(&s_tiers, 0, sizeof s_tiers);
    s_tiers.next_area = sb_next_area;
    /* FUN_00101EC0's Suspension Bridge values: T1 / T4 0x32, T5-T8 0x1E (T2 and
     * the rest DOA2U's default 0x14 = DOA3's 20) */
    s_tiers.fall_damage[1] = s_tiers.fall_damage[4] = 0x32;
    s_tiers.fall_damage[5] = s_tiers.fall_damage[6] = s_tiers.fall_damage[7] = s_tiers.fall_damage[8] = 0x1E;
    s_tiers.stair_tids = 1u << 2;   /* IsStairTransition 0x101D60: SB T2 */
    s_tiers.landing = sb_landing;
    s_tiers.fall_shots = 1;
    s_tiers.edges[1].va = X_LEDGE_EDGES; s_tiers.edges[1].n = 3; s_tiers.edges[1].kind = 0;
    s_tiers.place = sb_place;
    s_tiers.jump_anchor = sb_jump_anchor;
}

/* ── props, events, SEs ───────────────────────────────────────────────── */
static int s_ev_f = 2, s_ev_code;     /* 0xE3B8E0 / 0xE3B8E1: prop | 4, wall point | 8 */
static int s_rp_hit = -1, s_rp_ev, s_rp_jump = -1;   /* this frame's SE choices (ReplayData +0x4B / +0x4A) */
static int s_hit_pending = -1;   /* the event's bridge impact, for the next draw */
static uint8_t s_prev_state[2];
static int sb_prop_count(void) { return d2s_current() == ST && d2s_area(ST) != 0 && s_x_props ? 2 : -1; }
/* SuspensionBridge_GetPropCollider 0x21B960 */
static int sb_prop_collider(unsigned i, uint32_t out)
{
    const uint8_t *e;
    if (i > 1 || !s_x_props) return 0;
    e = s_x_props + i * 0x30u;
    MEMF(out + 0x00) = rf(e, 0);
    MEMF(out + 0x04) = d2s_ground_height(rf(e, 0), rf(e, 8));
    MEMF(out + 0x08) = rf(e, 8);
    MEMF(out + 0x10) = rf(e, 0x10);
    MEMF(out + 0x14) = rf(e, 0x14);
    MEMF(out + 0x18) = rf(e, 0x18);
    return 1;
}
/* SuspensionBridge_OnPropImpact 0x2174A0 */
static void sb_prop_impact(unsigned i, unsigned f) { s_ev_f = (int)f; s_ev_code = (int)(i & 3u) | 4; }
const D2SProps sb_props = { sb_prop_count, sb_prop_collider, NULL, sb_prop_impact, 0u };
/* the SE at fighter f's bone b */
static void se_at(uint32_t rec, int f, int b)
{
    float p[3];
    if (f < 0 || f > 1) return;
    d2s_bone_pos(f, b, p);
    d2s_se_trigger(rec, p);
}
/* DOA2U's stage event FUN_0014A380 -> SuspensionBridge_HandleWallSplatEvent
 * 0x21BA00 (lower areas: the nearer of the two tree points); and the bridge
 * impact of 0x21B1F0 (area 0: record 0x1F5 when a downed fighter hits the
 * deck; DOA2U keys it to the camera shake starting, here to DOA3's ground
 * slam) */
void sb_event(int f, int kind, int wall2u)
{
    int area = d2s_area(ST);
    (void)wall2u;
    if (!s_inited || f < 0 || f > 1) return;
    if (area != 0 && (kind == D2S_EV_SPLAT || kind == D2S_EV_SLAM_WALL)) {
        const uint8_t *pts = s_x_wall;
        float x = MEMF(pl(f) + P_X), z = MEMF(pl(f) + P_Z), best = 10000.0f;
        int i, k = 0;
        for (i = 0; pts && i < 2; i++) {
            float dx = rf(pts, (uint32_t)i * 16u) - x, dz = rf(pts, (uint32_t)i * 16u + 8u) - z, d = sqrtf(dx * dx + dz * dz);
            if (d < best) { best = d; k = i; }
        }
        s_ev_f = f; s_ev_code = k | 8;
    }
    if (area == 0 && (kind & 0xFF) == D2S_EV_SLAM_GROUND) {
        float b[3];
        d2s_bone_pos(f, 1, b);
        if (b[1] - d2s_ground_height(b[0], b[2]) < 0.5f) s_hit_pending = f;
    }
}
/* SuspensionBridge_ProcessImpactEvent 0x21BAC0: the SE 0x205 at the fighter
 * (the leaf burst of radius 3 at the prop / point: see the doc) */
static void impact_event(void)
{
    if (!s_ev_code) return;
    se_at(SE_IMPACT, s_ev_f, 1);
    s_rp_ev = s_ev_code | (s_ev_f & 1) << 4;
    s_ev_f = 2; s_ev_code = 0;
}
/* SuspensionBridge_ProcessStageSE 0x21B1F0: the bridge impact (0x1F5) and
 * the jump after the faller (0x202, a fall from the bridge) */
static void stage_se(int live)
{
    int f;
    if (!live) return;
    if (!d2s_replay()) {
        int faller = MEM8(A_FALLER) & 1, j = faller ^ 1;
        int from_bridge = (in_trans() && d2s_prev_area(ST) == 0) || (s_area == 0 && MEM8(A_FALLING + (uint32_t)faller) == 1);
        uint8_t st = MEM8(pl(j) + P_STATE);
        if (from_bridge && st == 1 && s_prev_state[j] != 1) s_rp_jump = j;
    }
    if (s_rp_hit >= 0) se_at(SE_BRIDGE_HIT, s_rp_hit, 0);
    if (s_rp_jump >= 0) se_at(SE_JUMP, s_rp_jump, 0);
    for (f = 0; f < 2; f++) s_prev_state[f] = MEM8(pl(f) + P_STATE);
}

/* ── replays ──────────────────────────────────────────────────────────── */
/* bytes: [0..1] the bridge phase (DOA2U ReplayData +0x62), [2] the bridge
 * impact's fighter (+0x4B), [3] the impact event (0x21BAC0), [4] the jump
 * SE's fighter (+0x4A); the spring and the loads re-run from the replayed
 * fighters, as DOA2U's */
void sb_replay(uint8_t *b, int play)
{
    if (!s_inited || !b) return;
    if (!play) {
        memcpy(b, &s_rec_phase, 2);
        b[2] = (uint8_t)(int8_t)s_rp_hit;
        b[3] = (uint8_t)s_rp_ev;
        b[4] = (uint8_t)(int8_t)s_rp_jump;
        return;
    }
    memcpy(&s_rp_phase, b, 2);
    s_rp_phase_ok = 1;
    s_rp_hit = (int8_t)b[2];
    s_rp_jump = (int8_t)b[4];
    if (b[3]) { s_ev_code = b[3] & 0xF; s_ev_f = (b[3] >> 4) & 1; }
    s_rp_loaded = d2s_live_frames;
}

/* ── the core's hooks ─────────────────────────────────────────────────── */
/* SampleHeight (0xDBE20): the bridge's ground keeps DOA2U's step (1000) and
 * ref y (0x13DB00) whatever SetupFloorAndWalls put; DOA3's sampler reads it */
int sb_height(float x, float z, float *y)
{
    uint32_t slot, grid, xpr;
    unsigned ep;
    (void)x; (void)z; (void)y;
    if (!s_ready || d2s_area(ST) != 0 || tid_now() != 0) return 0;
    grid = d2s_ground_grid();
    slot = MEM8(A_STAGE_BANK_INDEX);
    xpr = MEM32(A_SLOT_FILES + slot * 12u);
    ep = d2s_slot_epoch(slot);
    if (!grid) return 0;
    if (!s_br_ok || grid != s_grid_written || xpr != s_grid_xpr || ep != s_grid_epoch) {   /* a new load: the cells are the converter's */
        s_area = 0;
        if (!s_br_ok) br_init();
        else ground_write();
        s_grid_xpr = xpr;
        s_grid_epoch = ep;
        if (grid != s_grid_written) return 0;
    }
    MEMF(G_REF_Y) = (s_br.y0 - 1.0f) - 4.0f;
    g_d2s_hscale = 1.0f / 1000.0f;
    return 0;
}
/* StageSurfaceSE_SuspensionBridge 0x219A60: 0xC on the bridge, else 5 */
int sb_surface(float x, float z) { (void)x; (void)z; return d2s_area(ST) == 0 ? 0xC : 5; }

static int tables_load(void)
{
    s_x_cfg = (const uint8_t *)xb(X_BR_CFG, 0x28u);
    s_x_cfg2 = (const uint8_t *)xb(X_BR_CFG2, 0x18u);
    s_x_w = (const uint8_t *)xb(X_BR_WEIGHTS, 32u);
    s_x_spring = (const uint8_t *)xb(X_BR_SPRING, 12u);
    s_x_planks = (const uint8_t *)xb(X_PLANK_OBJ, 20u);
    s_x_props = (const uint8_t *)xb(X_PROPS, 2u * 0x30u);
    s_x_wall = (const uint8_t *)xb(X_WALL_PTS, 2u * 16u);
    s_x_lists = (const uint8_t *)xb(X_OPQ_A, (17u + 8u + 22u + 28u) * 2u);
    s_x_be = (const uint8_t *)xb(X_BE_OPQ, 0x96u);
    s_x_pc = (const uint8_t *)xb(X_PC_PAIRS, 51u * 4u);
    s_x_inst = (const uint8_t *)xb(X_INST_E1, 15u * 28u);
    s_x_posts_a = (const uint8_t *)xb(X_POSTS_A, 14u * 32u);
    s_x_posts_b = (const uint8_t *)xb(X_POSTS_B, 14u * 28u);
    s_x_sets = (const uint8_t *)xb(X_SET_0, 3u * 0x70u);
    s_x_lamps = (const uint8_t *)xb(X_LAMPS_A, 17u * 28u);
    s_x_land = (const uint8_t *)xb(X_LAND_RIVER, 18u * 16u);
    s_x_fl = (const uint8_t *)xb(X_FL_BRIDGE, 80u * 4u);
    if (!s_x_cfg || !s_x_cfg2 || !s_x_w || !s_x_spring || !s_x_planks || !s_x_props || !s_x_wall || !s_x_lists ||
        !s_x_be || !s_x_pc || !s_x_inst || !s_x_posts_a || !s_x_posts_b || !s_x_sets || !s_x_lamps || !s_x_land ||
        !s_x_fl || !xb(X_FADES, N_FADES * 16u) || !xb(X_CYLS, N_CYLS * 32u) || !xb(X_LEDGE_EDGES, 3u * 16u))
        return 0;
    s_k_damp = rf(s_x_spring, 0);
    s_k_stiff = rf(s_x_spring, 4);
    s_k_push = rf(s_x_spring, 8);
    return br_setup();
}
int sb_boot(void)
{
    if (!tables_load()) {
        fprintf(stderr, TAG " its tables could not be read from DOA2.xbe\n");
        fflush(stderr);
        return 0;
    }
    planks_table();
    tiers_fill();
    d2s_tiers_set(ST, &s_tiers);
    s_ready = 1;
    return 1;
}

/* the stage matrix (world + (0, 1, 0)) */
static void frame_matrices(void)
{
    d2s_m_copy_from_guest(&d2s_world, A_WORLD_MATRIX);
    d2s_w = d2s_world;
    d2s_w_translate(0.0f, 1.0f, 0.0f);
    s_stage = d2s_w;
}
/* SuspensionBridge_Init 0x2234C0 (the parts ported) */
static void stage_init(uint32_t xpr)
{
    static const uint16_t k_nodepth[3] = { O_109, O_B9, O_114 };   /* SetXPRObjectRenderFlags(.., 1, 0): 0x424, 0x2E4, 0x450 */
    unsigned i;
    s_area = d2s_area(ST);
    s_ev_f = 2; s_ev_code = 0;
    fades_reset();
    br_init();
    if (xpr != s_rope_xpr || d2s_slot_epoch(MEM8(A_STAGE_BANK_INDEX)) != s_rope_epoch) ropes_copy(xpr);
    for (i = 0; i < 3; i++) if (obj_ok(k_nodepth[i])) d2s_fx_render_flags(d2s_obj_at(k_nodepth[i]), 1, 0);
    if (!s_flare_ok) s_flare_ok = d2s_fx_flare_init(&s_flare, X_SUNS, X_FLARE_EL, 0) > 0;
    else d2s_fx_flare_reset(&s_flare);
    if (obj_ok(O_DUST_A) && obj_ok(O_DUST_B) && obj_ok(O_DUST_C)) {   /* PrepareGroundDustPool */
        d2s_fx_emit_set_filter(NULL);
        d2s_fx_emit_set_spawner(NULL);
        d2s_fx_emit_init(O_DUST_A, O_DUST_B, O_DUST_C, 1.0f);
        s_dust_ok = 1;
    }
    s_prev_state[0] = MEM8(pl(0) + P_STATE);
    s_prev_state[1] = MEM8(pl(1) + P_STATE);
    s_inited = 1;
    if (d2s_test()) {
        fprintf(stderr, TAG " init: area %d, bridge %s (%d segments, length %.1f), rope vertices %u, flare %d\n",
                s_area, s_br_ok ? "ok" : "MISSING", s_br.nseg, s_br.len, s_rope_n, s_flare_ok);
        fflush(stderr);
    }
}

/* SuspensionBridge_UpdateAndDraw 0x223790 */
void sb_draw(int live)
{
    static uint32_t s_last_xpr;
    uint32_t slot = MEM8(A_STAGE_BANK_INDEX), xpr = MEM32(A_SLOT_FILES + slot * 12u);
    int rs, did_init = 0;
    if (!xpr || !s_ready) return;
    if (d2s_take_load(ST)) { s_last_xpr = 0; s_rope_xpr = 0; s_grid_epoch = 0; }   /* rollback.490: loaded again at the same address */
    rs = d2s_take_reset(ST);
    if (xpr != s_last_xpr || (rs && !d2s_replay())) { s_last_xpr = xpr; stage_init(xpr); did_init = 1; }
    else if (rs) { s_ev_f = 2; s_ev_code = 0; if (s_dust_ok) d2s_fx_emit_reset(); }
    if (s_dust_ok && !d2s_fx_emit_mine(O_DUST_A)) {
        d2s_fx_emit_set_filter(NULL);
        d2s_fx_emit_set_spawner(NULL);
        d2s_fx_emit_init(O_DUST_A, O_DUST_B, O_DUST_C, 1.0f);
    }
    s_area = d2s_area(ST);
    s_budget = FX_BUDGET;
    if (!(d2s_replay() && s_rp_loaded == d2s_live_frames)) { s_rp_hit = s_hit_pending; s_rp_ev = 0; s_rp_jump = -1; }
    s_hit_pending = -1;
    if (!d2s_replay()) s_rp_phase_ok = 0;
    d2s_camera_update();
    d2s_push_matrix();
    frame_matrices();
    if (s_flare_ok) { d2s_w = s_stage; d2s_fx_flare_occlusion(&s_flare); }   /* TestLensFlareSuns(0x77B808) */
    if (live) impact_event();
    list_u16(X_LIST_A, 22, 1);
    if (s_area != 3) list_u16(X_LIST_B, 28, 1);
    d2s_fx_cyl_fades(s_cyl, N_CYLS, 1, d2s_camera_cut());
    occluder_fades();
    if (s_area != 0 && s_dust_ok) {   /* the ground dust, lower areas */
        if (did_init) d2s_fx_emit_reset();
        if (live) { d2s_fx_emit_ground(); d2s_fx_emit_update(); }
        d2s_fx_emit_draw();
    }
    draw_21be50();
    draw_2174c0();
    bridge_objects();
    planks_draw(live && !did_init);
    list_u16(X_OPQ_A, 17, 0);
    if (s_area != 3) list_u16(X_OPQ_B, 8, 0);
    d2s_w = s_stage;
    opq(O_B5);
    opq(O_B7);
    faded(O_B6, fade_a(7));   /* 0x77BC44 */
    stage_se(live);
    ropes_draw();   /* slot 0 (SuspensionBridge_DrawLights): opaque, so drawn with the scene */
    d2s_set_blend(0x302, 0x303);
    d2s_pop_matrix();
}
/* slot 5 (0x21B1A0): the lens flare, after the fighters */
void sb_late(void)
{
    if (!s_inited || !s_flare_ok || d2s_drawn != ST + 1) return;
    d2s_push_matrix();
    d2s_w = s_stage;
    s_flare.paused = MEM8(A_PAUSED) == 1;
    d2s_fx_flare_draw(&s_flare, 1.0f);
    d2s_pop_matrix();
}
