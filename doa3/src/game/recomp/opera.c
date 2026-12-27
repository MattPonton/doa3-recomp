/* DOA2 Ultimate's Opera: Burning Opera (DOA2U 0x0A, DOA3 0x66) and Opera
 * (DOA2U 0x0B, DOA3 0x67), hand ported onto DOA3's stage engine.
 *
 * DOA2.xbe's code: 0x1F03E0-0x1FBB1F (Burning Opera's UpdateAndDraw
 * 0x1F8990, Init 0x1F87D0; Opera's 0x1FBA80, Init 0x1FB8C0), every helper
 * named in the Ghidra project. Research and status: docs/OPERA_PORT.md; the
 * method: docs/STAGE_IMPORT_GUIDE.md. Every table is read from the player's
 * DOA2.xbe (doa2u_xbe_at), never pasted here.
 *
 * Both stages share (op_* helpers on one state, the loaded stage's):
 *   the stage state block (0xE381C0 / 0xE38520, 0x14 dwords) and its 7-byte
 *   replay record (Opera_PackStateBits 0x1F03E0 / Opera_UnpackStateBits);
 *   the wall-splat stage event (*_HandleWallSplatEvent: 6 points, a radius);
 *   the stage-fall-throw SEs (*_ProcessFallThrowSE) on DOA3's own stage-fall
 *   throw flag (Player +0x50, set by 0xA96A0 in DetectStageFall 0xA77B0);
 *   the occlusion fades (46 tested entries, the derived ones by hand as
 *   DOA2U's) from dat section 4's occluders;
 *   the scenery list (rows {obj, vis[4], fade, matrix, type, texswap[4]})
 *   chosen by TransitionID and the fall camera;
 *   the blended objects (rows {obj, vis[4], fade, matrix, mode, zbias});
 *   the banners' poles and cloths in their rest pose (the cloth simulation
 *   is not ported: OPERA_PORT.md);
 *   the areas (D2STiers: DOA2U's GetNextTransitionID 0x1441B0 on DOA3's
 *   own falls; area 3 is the debris ground only, sampled here).
 * Burning Opera adds the fire: the light and fog flicker (0x1F5680, the
 * fighters' too), the flare director (0x1F6F10) feeding 7 fire emitters
 * (0x1F6330 / 0x1F6920), 3 particle systems (0x1F7900 x2, debris 0x1F7ED0
 * bouncing on area 3), the collapse events (0x1F2ED0) with their animated
 * scenery (0x1F22F0 / 0x1F20D0 on dat section 5's curves), SE cues and
 * camera shakes (0x1F6130), and the 61 flame sprites (0x1F59A0).
 * Opera adds the stage floor's reflection (0x1FAAF0, d2s_mirror.c: DOA2U's
 * method), the 20 lamp glows (0x1FA100) and the glow pass (0x1FB4E0).
 *
 * DOA2U draws: DrawOpaqueObject -> d2s_draw_opaque; DrawObjectEx(.., a < 1)
 * and every blended effect -> d2s_draw_alpha (into the frame's last list,
 * or the stage's own effect list in the late pass); FUN_00288690 /
 * DrawObjectsComplex (an object at n matrices with a colour each) -> one
 * d2s_draw_alpha a matrix with the colour's alpha (the RGB is lost: core
 * note in OPERA_PORT.md). DOA2U's absolute matrices (its world matrix is
 * the identity in a fight) are put under DOA3's world matrix. */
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
#include "opera.h"

uint32_t xbox_HeapAllocHigh(uint32_t size, uint32_t alignment);

#define TAG "[OPERA]"
#define A_STAGE_BANK_INDEX   D2S_VA(0xC59865u)   /* StageBankIndex: the slot being drawn */
#define A_SLOT_FILES         D2S_VA(0x5A0D70u)   /* per slot {xpr, dat, ?} buffers */
#define A_WORLD_MATRIX       D2S_VA(0x5964B0u)
#define A_PAUSED             D2S_VA(0x5A27A0u)   /* 1 in the pause */
#define A_TIER_DONE          D2S_VA(0xC59862u)   /* a transition ran this round */
#define A_FALLING            D2S_VA(0x9B26BCu)   /* byte a fighter: FALLING */
#define A_WALL_POINT         D2S_VA(0x9B2694u)   /* DOA3: a fighter's wall point {x, ?, z} 0x10 apart (DOA2U 0xDF3BC8) */
#define P_FALL_THROW         0x50u       /* Player +0x50: in a stage-fall throw (0xA96A0's answer in 0xA77B0) */

/* ── DOA2.xbe (DOA2U addresses) ─────────────────────────────────────── */
/* per stage: [0] Burning Opera 0x0A, [1] Opera 0x0B */
typedef struct OpDef {
    int s;                       /* D2S index */
    const char *name;
    uint32_t fades;              /* fade entries (0x20 bytes: s16 occluder, alpha, min[4], speed) */
    int nfade;                   /* the entries Init sets to 1 */
    uint32_t list_idx;           /* the list by {TransitionID * 2 + fall camera} */
    uint32_t rows; int nrows;    /* the scenery list (12 dwords a row) */
    uint32_t mats; int nmats;    /* the scenery matrices (0x40 each) */
    uint32_t blend_rows; int nblend;   /* the blended objects (9 dwords a row) */
    uint32_t cloth, cloth_lights;      /* 7 banners (0xB4 each), their lights (4 x 22 dwords) */
    uint32_t splat_pts, splat_r;       /* 6 points (16 bytes), the squared radius */
    uint32_t rec_stairs, rec_floor;    /* the stage-fall-throw SE records: area 1, area 2 */
} OpDef;
static const OpDef k_def[2] = {
    { D2S_OPERA_BURNING, "BURNING OPERA", 0x752878u, 0x41, 0x75267Cu, 0x753420u, 0x49, 0x7530A0u, 12,
      0x7541D0u, 22, 0x7548F8u, 0x754E78u, 0x752800u, 0x752860u, 0x51, 0x50 },
    { D2S_OPERA_PLAIN, "OPERA", 0x759A70u, 0x3B, 0x7599DCu, 0x75A3D0u, 0x48, 0x75A1D0u, 6,
      0x75B150u, 19, 0x75B8C0u, 0x75BE40u, 0x759A08u, 0x759A68u, 0x59, 0x58 },
};
#define N_FADE_MAX  0x41
#define N_TESTED    0x2E     /* fades 0..45 are tested; 0x2E means "no fade" in the rows */
#define N_MATS_MAX  16
/* Burning Opera only */
#define X_EVENTS     0x757EB0u   /* 6 collapse events, 0x3C bytes */
#define X_ZONES      0x7526A8u   /* 6 zones, 0x38 bytes {point[4], box[4], dot, active, count, in, flag, dot now} */
#define X_ZONE_THR   0x7527F8u   /* u32: 32-frame ticks a zone must hold */
#define X_ZONE_CHANCE 0x7527FCu  /* float */
#define X_SPLAT_ROWS 0x7575D0u   /* 6 spawn rows (9 dwords) */
#define X_SPLAT_CUES 0x7576A8u   /* 2 SE cues (8 dwords) */
#define X_PSYS       0x757540u   /* 3 particle systems (0x30-byte headers) */
#define X_FIRE       0x758FE0u   /* 7 fire emitters (0x30-byte headers) */
#define X_FIRE_DAMP  0x758018u   /* the fire's velocity damping */
#define X_CATS       0x759860u   /* 5 flare categories, 0x38 bytes */
#define X_FLAMES     0x7556E8u   /* 61 flame sprites, 0x58 bytes */
#define N_FLAMES     61
#define X_FLAME_K    0x7599B0u   /* the flicker's {damp, damp range, v kick, spring, spring range} */
#define X_FLICK_FOG  0x755458u   /* 3 x {a, b}: the fog's flicker */
#define X_FLICK_PH   0x755470u   /* the fog's 3 phases (+ 0x7555C0 speeds) */
#define X_FLICK_FOG_SPD 0x7555C0u
#define X_FLICK_L    0x755484u   /* 8 x 0x28: {a0, b0, a1, b1, a2, b2, phase[3], -}: the stage's 4 lights, then the fighters' 4 */
#define X_FLICK_SPD  0x7555CCu   /* 4 states x 3 phase speeds */
#define X_ANIM_SCALE 0x759978u   /* the scaled events' {rot x, y, z, x, y, z} factors */
#define X_OBJ_POLE   0x108u      /* object 0x42: an event's base (object list +0x108) */
/* Opera only */
#define X_LAMPS      0x75B490u   /* 20 x {x, y, z, w}: object 0x15's glows */
#define X_FLOOR_DECL 0x7AF4D0u   /* DOA2U's floor shader (StageSlot_CreateVertexShader 0x279B30) */
#define X_FLOOR_PROG 0x7AF4E0u

/* ── small helpers ─────────────────────────────────────────────────── */
static float xf(uint32_t va) { return doa2u_xbe_f32(va); }
static uint32_t xu(uint32_t va) { return doa2u_xbe_u32(va); }
static float frnd(void) { return (float)(int)d2s_fx_rand() * 3.0517578e-05f; }
static float rr(float base, float range) { return frnd() * range + base; }
static float clampf(float v, float lo, float hi) { return v < lo ? lo : v > hi ? hi : v; }
static uint32_t rad16(float r) { return (uint32_t)(int32_t)(r * 10430.378f) & 0xFFFFu; }
static void m_mul(D2SMat *o, const D2SMat *a, const D2SMat *b)
{
    D2SMat t;
    int x, y, z;
    for (x = 0; x < 4; x++)
        for (y = 0; y < 4; y++) {
            float v = 0.0f;
            for (z = 0; z < 4; z++) v += a->m[x * 4 + z] * b->m[z * 4 + y];
            t.m[x * 4 + y] = v;
        }
    *o = t;
}
static void m_ident(D2SMat *m) { memset(m, 0, sizeof *m); m->m[0] = m->m[5] = m->m[10] = m->m[15] = 1.0f; }
static void xform(const D2SMat *m, const float *v, float *o) { d2s_to_world(m, v, o); }
/* a DOA2U absolute matrix under DOA3's world matrix, as the work matrix */
static void w_abs(const D2SMat *m) { m_mul(&d2s_w, m, &d2s_world); }
static int obj_ok(uint32_t id) { return id < 0x280u && d2s_objs && d2s_obj_at(id) != 0; }
static void hide(uint32_t id) { if (obj_ok(id)) d2s_fx_render_flags(d2s_obj_at(id), 1, 0); }

/* ── the state ─────────────────────────────────────────────────────── */
static const OpDef *s_d;           /* the loaded stage's (NULL none) */
static int s_ready[2];
static int s_anim;                 /* !StageAnimFrozen */
static int s_reset87;              /* the stage work's +0x87: a reset frame (Init) */
static float s_step;               /* g_flStageFrameStep */
static D2SMat s_stage;             /* world + (0, 1, 0) */
static D2SMat s_mats[2][N_MATS_MAX];   /* the scenery matrices as loaded */
static D2SMat s_m[N_MATS_MAX];     /* ... now (the events write them) */
static int16_t s_occ[2][N_FADE_MAX];
static float s_fmin[2][N_FADE_MAX][4], s_fspeed[2][N_FADE_MAX];
static float s_fa[N_FADE_MAX];     /* the fades' alphas now */
static uint32_t s_blk[0x14];       /* the state block (0xE381C0 / 0xE38520) */
static int s_ft[4];                /* the fall-throw flags (0xE38200: area 1 f0 f1, area 2 f0 f1) */
static uint32_t s_se_last[2];      /* 0xE380A0: the fall-throw SE each fighter plays */
static int s_list;                 /* the scenery list index this frame */
static int s_rp_have;              /* a replay frame was given back (op_replay) */
static int s_tick;                 /* 0xE38218: the 32-frame tick */
static D2SFxList s_fxl;            /* the late effects' own list */
static unsigned s_frame_seen;

#define B_MARK_F(f)  s_blk[0 + (f)]   /* +0x00: the fighter of a mark (outside z -4..9) */
#define B_MARK_T(f)  s_blk[2 + (f)]   /* +0x08: its timer (0..15) */
#define B_SPL_P(f)   s_blk[4 + (f)]   /* +0x10: the splat point index */
#define B_SPL_T(f)   s_blk[6 + (f)]   /* +0x18: its timer (0..255) */
#define B_USED(e)    s_blk[8 + (e)]   /* +0x20: the collapse events used */
#define B_EV_IDX     s_blk[14]        /* +0x38: g_dwBurningOperaEventIndex 0xE381F8 */
#define B_EV_FRAME   s_blk[15]        /* +0x3C: g_dwBurningOperaEventFrame 0xE381FC */

static int burning(void) { return s_d == &k_def[0]; }

/* ── the replay record (Opera_PackStateBits 0x1F03E0 / Unpack) ──────── */
static void pack(uint8_t *b)
{
    const uint8_t *e = (const uint8_t *)s_blk;
    int k;
    memset(b, 0, 7);
    b[0] = (uint8_t)((e[0] & 1) | (e[4] & 1) << 1);
    for (k = 0; k < 6; k++) b[0] |= (uint8_t)((e[0x20 + k * 4] & 1) << (2 + k));
    b[1] = (uint8_t)(e[0x38] & 0xF);
    for (k = 0; k < 4; k++) b[1] |= (uint8_t)((e[0x40 + k * 4] & 1) << (4 + k));
    b[2] = (uint8_t)((e[0x10] & 0xF) | e[0x14] << 4);
    b[3] = (uint8_t)((e[0x08] & 0xF) | e[0x0C] << 4);
    b[4] = e[0x18];
    b[5] = e[0x1C];
    b[6] = e[0x3C];
}
static void unpack(const uint8_t *b)
{
    int k;
    s_blk[0] = b[0] & 1; s_blk[1] = b[0] >> 1 & 1;
    for (k = 0; k < 6; k++) s_blk[8 + k] = b[0] >> (2 + k) & 1;
    s_blk[14] = b[1] & 0xF;
    for (k = 0; k < 4; k++) s_blk[16 + k] = b[1] >> (4 + k) & 1;
    s_blk[4] = b[2] & 0xF; s_blk[5] = b[2] >> 4;
    s_blk[2] = b[3] & 0xF; s_blk[3] = b[3] >> 4;
    s_blk[6] = b[4]; s_blk[7] = b[5];
    s_blk[15] = b[6];
}
static void replay_hook(int s, uint8_t *bytes, int play)
{
    if (!s_d || s_d->s != s) return;
    if (!play) {
        pack(bytes);
        bytes[7] = (uint8_t)d2s_area(s);
        return;
    }
    unpack(bytes);
    s_rp_have = 1;
    /* DOA3's tier byte is 1 for both lower areas: the area as recorded */
    if (bytes[7] < 3 && (int)bytes[7] != d2s_area(s) && bytes[7] > 0) d2s_set_area(s, bytes[7]);
}
void op_replay(uint8_t *bytes, int play) { replay_hook(D2S_OPERA_BURNING, bytes, play); }
void op2_replay(uint8_t *bytes, int play) { replay_hook(D2S_OPERA_PLAIN, bytes, play); }

/* ── the wall-splat stage event (*_HandleWallSplatEvent 0x1F05F0 / 0x1F8CF0) ── */
static int pick_slot(int base)
{
    /* the first free of the two, else the oldest (the larger timer) */
    uint32_t best = 0;
    int i, k = 0;
    for (i = 0; i < 2; i++) {
        uint32_t t = s_blk[base + i];
        if (t == 0) return i;
        if (best <= t) { best = t; k = i; }
    }
    return k;
}
static void splat(int f)
{
    uint32_t p = D2S_PLAYERS + (uint32_t)f * 0x68u;
    float z = MEMF(p + 0xCu), best = 10000.0f, r2 = xf(s_d->splat_r);
    int i, k = 0;
    if (z < -4.0f || z > 9.0f) {
        i = pick_slot(2);
        B_MARK_T(i) = 1; B_MARK_F(i) = (uint32_t)f;
        return;
    }
    for (i = 0; i < 6; i++) {
        float dx = MEMF(A_WALL_POINT + (uint32_t)f * 0x10u) - xf(s_d->splat_pts + (uint32_t)i * 16u);
        float dz = MEMF(A_WALL_POINT + (uint32_t)f * 0x10u + 8u) - xf(s_d->splat_pts + (uint32_t)i * 16u + 8u);
        if (dx * dx + dz * dz < best) { best = dx * dx + dz * dz; k = i; }
    }
    if (best <= r2) {
        i = pick_slot(6);
        B_SPL_P(i) = (uint32_t)k; B_SPL_T(i) = 1;
    }
    if (d2s_test()) { fprintf(stderr, TAG " splat: fighter %d, point %d (d2 %.2f)\n", f, k, best); fflush(stderr); }
}
static void ev_hook(int s, int f, int kind, int wall2u)
{
    (void)wall2u;
    if (!s_d || s_d->s != s || f < 0 || f > 1) return;
    if ((kind & 0xFF) == D2S_EV_SPLAT || (kind & 0xFF) == D2S_EV_WALL_THROW) splat(f);
}
void op_event(int f, int kind, int wall2u) { ev_hook(D2S_OPERA_BURNING, f, kind, wall2u); }
void op2_event(int f, int kind, int wall2u) { ev_hook(D2S_OPERA_PLAIN, f, kind, wall2u); }

/* ── the stage-fall throws (*_DetectFallThrows) and their SEs ──────── */
static void detect_fall_throws(void)
{
    int f, a = d2s_area(s_d->s);
    if (!s_anim) return;
    memset(s_ft, 0, sizeof s_ft);
    for (f = 0; f < 2; f++) {
        uint32_t p = D2S_PLAYERS + (uint32_t)f * 0x68u;
        if (!MEM8(p + P_FALL_THROW)) continue;
        /* DOA2U: FUN_0010BA60 (the stage-fall throw rows); area 1 a thrower
         * low on the stairs (y < 1, z > -12), area 2 the throw itself */
        if (a == 1 && MEMF(p + 8u) < 1.0f && MEMF(p + 0xCu) > -12.0f) s_ft[f] = 1;
        else if (a == 2) s_ft[2 + f] = 1;
    }
}
static void fall_throw_se(void)
{
    int f, a = d2s_area(s_d->s);
    if (MEM8(A_PAUSED) == 1) return;
    if (s_reset87) s_se_last[0] = s_se_last[1] = 0;
    for (f = 0; f < 2; f++) if (!s_ft[f] && !s_ft[2 + f]) s_se_last[f] = 0;
    if (a == 0) { s_se_last[0] = s_se_last[1] = 0; return; }
    for (f = 0; f < 2; f++) {
        uint32_t p = D2S_PLAYERS + (uint32_t)f * 0x68u;
        float pos[4] = { 0, 0, 0, 1 };
        if (a == 1 && s_ft[f]) {   /* the record at the fighter (its emitters 0x6D / 0x6E, Opera 0x78 / 0x79) */
            pos[0] = MEMF(p + 4u); pos[1] = MEMF(p + 8u); pos[2] = MEMF(p + 0xCu);
            d2s_se_trigger(s_d->rec_stairs, pos);
            s_se_last[f] = s_d->rec_stairs;
        } else if (a == 2 && s_ft[2 + f]) {   /* at bone 0 (emitter 0x6C, Opera 0x77) */
            d2s_bone_pos(f, 0, pos);
            pos[3] = 1.0f;
            if (s_se_last[f] != s_d->rec_floor) d2s_se_trigger(s_d->rec_floor, pos);
            else d2s_se_move(s_d->rec_floor, pos);
            s_se_last[f] = s_d->rec_floor;
        }
    }
}

/* ── the stage state step (*_ProcessStageState 0x1F74D0 / 0x1F9720) ─── */
static void collapse_select(void);
static void state_step(void)
{
    int f;
    if (d2s_replay()) { s_rp_have = 0; return; }   /* the record's (op_replay) */
    detect_fall_throws();
    if (!s_anim) return;
    for (f = 0; f < 2; f++) {
        if (B_MARK_T(f) && ++B_MARK_T(f) > 0xFu) B_MARK_T(f) = 0;
        if (B_SPL_T(f) && ++B_SPL_T(f) > 0xFFu) B_SPL_T(f) = 0;
    }
    if (burning()) collapse_select();
}

/* ── the fades (*_ProcessOcclusionFades 0x1F33E0 / 0x1F9910) ───────── */
static int fall_camera(void)
{
    /* DOA2U's camera states 6 / 0x1B (the fall): DOA3's transition state 6
     * while a faller is still falling */
    if (!d2s_replay()) return d2s_fall_shot();
    return MEM8(A_TIER_DONE) && (MEM8(A_FALLING) == 1 || MEM8(A_FALLING + 1u) == 1);
}
static int list_index(void)
{
    int tid = d2s_tid(s_d->s);
    if (tid < 0 || tid > 4) tid = 0;
    return (int)(xu(s_d->list_idx + (uint32_t)(tid * 2 + fall_camera()) * 4u) & 3u);
}
static void fades_update(void)
{
    int k = s_d == &k_def[1], i, f, use[2], cut = d2s_camera_cut(), a = d2s_area(s_d->s);
    uint32_t sec = d2s_fx_dat_section(4), n = sec ? MEM32(sec + 0x10u) : 0;
    float fp[2][3], ey = d2s_eye[1], ez = d2s_eye[2];
    for (f = 0; f < 2; f++) {
        d2s_bone_pos(f, 0, fp[f]);   /* the hips (DOA2U's bone 0), as 0x1F33E0 */
        /* DOA2U leaves out a fighter outside the ground (floor over 14) behind
         * a wall, outside the fall camera; outside the ground is enough here */
        use[f] = d2s_fighter_shown(f) && (fall_camera() || doa2u_stage_floor_type(s_d->s, a, fp[f][0], fp[f][2]) <= 14);
    }
    for (i = 0; i < N_TESTED; i++) {
        float mn = s_fmin[k][i][s_list], sp = cut ? 1.0f : s_fspeed[k][i], v;
        int clear;
        if (!(mn < 1.0f) || !sec || s_occ[k][i] < 0 || (uint32_t)s_occ[k][i] >= n) { s_fa[i] = 1.0f; continue; }
        clear = d2s_occluder_clear(sec + MEM32(sec + 0x14u + (uint32_t)s_occ[k][i] * 4u), &s_stage, (const float (*)[3])fp, use);
        v = s_fa[i] + (clear ? sp : -sp);
        s_fa[i] = v > 1.0f ? 1.0f : v < mn ? mn : v;
    }
    /* the derived entries (as written in DOA2U's code) */
    s_fa[47] = s_fa[42] * s_fa[38];
    s_fa[48] = s_fa[43] * s_fa[39];
    s_fa[49] = s_fa[4] * s_fa[3];
    s_fa[51] = (ez < 8.0f || s_fa[42] < 1.0f) ? s_fa[42] : 0.0f;
    s_fa[52] = (ez < 8.0f || s_fa[43] < 1.0f) ? s_fa[43] : 0.0f;
    s_fa[50] = 1.0f;
    if (s_fmin[k][50][s_list] < 1.0f && ey > 1.0f && ey * 19.0f - ez * 6.0f - 49.0f < 0.0f) s_fa[50] = 0.0f;
    s_fa[53] = ey <= 1.0f ? 0.0f : s_fa[18] * s_fa[17] * s_fa[7] * s_fa[6] * s_fa[5];
    s_fa[54] = s_fa[37] * s_fa[36];
    s_fa[55] = s_fa[44] * s_fa[45] * s_fa[16];
    if (!k) {   /* Burning Opera: the collapsed pieces' intact twins out */
        s_fa[56] = B_USED(0) ? 0.0f : s_fa[19];
        s_fa[57] = B_USED(3) ? 0.0f : s_fa[20];
        s_fa[58] = B_USED(1) ? 0.0f : s_fa[21];
        s_fa[59] = B_USED(4) ? 0.0f : s_fa[22];
        s_fa[60] = B_USED(2) ? 0.0f : s_fa[23];
        s_fa[61] = B_USED(5) ? 0.0f : s_fa[24];
        /* 62: out while the eye is behind the stage front (z < -6) */
        if (s_fmin[k][62][s_list] < 1.0f) {
            float sp = cut ? 1.0f : s_fspeed[k][62], v = s_fa[62] + (ez < -6.0f ? sp : -sp);
            s_fa[62] = v > 1.0f ? 1.0f : v < s_fmin[k][62][s_list] ? s_fmin[k][62][s_list] : v;
        } else s_fa[62] = 1.0f;
    } else {    /* Opera: 62 is the floor reflection's strength (list 0 only) */
        if (s_list == 0) {
            float c = clampf((15.0f - ez) * 0.25f, 0.0f, 1.0f), y = clampf(0.8f - d2s_fx_cos16((int32_t)d2s_yaw), 0.0f, 1.0f);
            s_fa[62] = clampf(y + c, 0.0f, 1.0f);
        } else s_fa[62] = 0.0f;
    }
    s_fa[63] = s_fa[40] * s_fa[38];
    s_fa[64] = s_fa[41] * s_fa[39];
}
static float fade(int i) { return i == N_TESTED || i < 0 || i >= N_FADE_MAX ? 1.0f : s_fa[i]; }

/* ── the scenery (*_DrawSceneryList 0x1F0800 / 0x1F8EE0) ─────────────── */
static void scenery(void)
{
    int i;
    for (i = 0; i < s_d->nrows; i++) {
        const uint32_t *r = (const uint32_t *)doa2u_xbe_at(s_d->rows + (uint32_t)i * 48u, 48);
        float a;
        if (!r || !r[1 + s_list] || !obj_ok(r[0]) || r[6] >= N_MATS_MAX) continue;
        a = fade((int)r[5]);
        w_abs(&s_m[r[6]]);
        /* r[8 + list]: FUN_0014B0D0's per-material bits (left: OPERA_PORT.md) */
        if (a < 1.0f) d2s_draw_alpha(r[0], a);
        else d2s_draw_opaque(r[0]);
    }
}
/* the blended objects (FUN_001F3A90 / FUN_001F9F20, extra effect 3) */
static void blended(void)
{
    int i;
    for (i = 0; i < s_d->nblend; i++) {
        const uint32_t *r = (const uint32_t *)doa2u_xbe_at(s_d->blend_rows + (uint32_t)i * 36u, 36);
        if (!r || !r[1 + s_list] || !obj_ok(r[0]) || r[6] >= N_MATS_MAX || fade((int)r[5]) < 1.0f) continue;
        switch (r[7]) {   /* the blend op (0x8006 / 0x800B / 0xF005) and z bias are the draw's own (lost) */
        case 1: d2s_set_blend(0x302, 1); break;
        case 3: d2s_set_blend(1, 1); break;
        default: d2s_set_blend(0x302, 0x303); break;
        }
        w_abs(&s_m[r[6]]);
        d2s_draw_alpha(r[0], 1.0f);
    }
    d2s_set_blend(0x302, 0x303);
}
/* the banners: poles and cloths at rest (FUN_001F0950 / 0x1F0C40, Opera
 * 0x1F9050 / 0x1F9340); faded 0: the opaque pass, 1: the faded one */
static uint32_t s_base_l[4 * 22], s_flick_l[4 * 22];
static void cloth(int faded)
{
    int i;
    if (!faded) d2s_apply_lights((const uint32_t *)doa2u_xbe_at(s_d->cloth_lights, 4u * 0x58u), 1);
    for (i = 0; i < 7; i++) {
        uint32_t r = s_d->cloth + (uint32_t)i * 0xB4u, fi = xu(r + 0x14u), pole = xu(r + 0x18u), mi = xu(r + 0x1Cu);
        uint32_t cl = xu(xu(r + 0x20u));
        float a = fade((int)fi);
        if (faded ? !(a < 1.0f) : a < 1.0f) continue;
        if (mi < N_MATS_MAX && obj_ok(pole)) {
            w_abs(&s_m[mi]);
            if (faded) d2s_draw_alpha(pole, a); else d2s_draw_opaque(pole);
        }
        if (obj_ok(cl)) {
            D2SMat t;
            m_ident(&d2s_w);
            d2s_w_translate(xf(r), xf(r + 4u), xf(r + 8u));
            d2s_w_rot_y((uint32_t)(int32_t)(xf(r + 0x10u) * 182.04445f) & 0xFFFFu);
            t = d2s_w;
            w_abs(&t);
            if (faded) d2s_draw_alpha(cl, a); else d2s_draw_opaque(cl);
        }
    }
    if (!faded) d2s_apply_lights(burning() ? s_flick_l : s_base_l, 1);
}

/* ── the lights (DOA2U's 4 descs, 22 dwords) ────────────────────────── */
static const uint8_t k_ldw[20] = { 0, 2, 3, 4, 6, 7, 8, 9, 10, 11, 12, 13, 14, 15, 16, 17, 18, 19, 20, 21 };
static void descs_from_table(uint32_t *d, const uint32_t *t20)
{
    int i, k;
    memset(d, 0, 4 * 22 * 4);
    for (i = 0; i < 4; i++) for (k = 0; k < 20; k++) d[i * 22 + k_ldw[k]] = t20[i * 20 + k];
}
/* Burning Opera's flicker (BurningOpera_ApplyFireLightFlicker 0x1F5680) */
static int s_fstate[4];            /* 0xE3821C */
static int32_t s_fog_ph[3];        /* 0x755470 */
static int32_t s_lph[8][3];        /* 0x75549C + 0x28 i */
static float s_lk[8][6];           /* their {a0, b0, a1, b1, a2, b2} */
static float s_fogk[6];
static int32_t s_fog_spd[3], s_spd[4][3];
static uint32_t s_fog_now[8];
static int s_fog_on;
static uint32_t s_fl_now[2][4 * 22];
static float lfac(const float *k, const int32_t *ph)
{
    return (d2s_fx_sin16(ph[2]) * k[4] + k[5]) * (d2s_fx_sin16(ph[1]) * k[2] + k[3]) * (d2s_fx_sin16(ph[0]) * k[0] + k[1]);
}
static void flicker(void)
{
    const D2SStageTables *tb = d2s_tables(s_d->s);
    int i, j;
    float f;
    if (s_anim) {
        for (i = 0; i < 4; i++) if (frnd() < 0.02f) s_fstate[i] = (int)(d2s_fx_rand() & 3u);
        for (j = 0; j < 3; j++) s_fog_ph[j] = (s_fog_ph[j] + (int32_t)((float)s_fog_spd[j] * s_step)) & 0xFFFF;
        for (i = 0; i < 8; i++)
            for (j = 0; j < 3; j++) s_lph[i][j] = (s_lph[i][j] + (int32_t)((float)s_spd[s_fstate[i & 3]][j] * s_step)) & 0xFFFF;
    }
    /* the fog: colour * the product of three waves */
    f = (d2s_fx_sin16(s_fog_ph[2]) * s_fogk[4] + s_fogk[5]) * (d2s_fx_sin16(s_fog_ph[0]) * s_fogk[0] + s_fogk[1]) *
        (d2s_fx_sin16(s_fog_ph[1]) * s_fogk[2] + s_fogk[3]);
    if (tb) {
        memcpy(s_fog_now, tb->fog, sizeof s_fog_now);
        for (j = 2; j <= 4; j++) s_fog_now[j] = d2s_f2u(d2s_u2f(tb->fog[j]) * f);
        s_fog_on = 1;
    }
    /* the stage's lights */
    memcpy(s_flick_l, s_base_l, sizeof s_flick_l);
    for (i = 0; i < 4; i++) {
        float k = lfac(s_lk[i], s_lph[i]);
        for (j = 6; j <= 8; j++) s_flick_l[i * 22 + j] = d2s_f2u(d2s_u2f(s_base_l[i * 22 + j]) * k);
    }
    /* the fighters' (LAB_001F16B0, their draw hook): set 2 over their rows */
    if (tb) {
        int w;
        for (w = 0; w < 2; w++) {
            descs_from_table(s_fl_now[w], w ? tb->fighter_lights_win : tb->fighter_lights);
            for (i = 0; i < 4; i++) {
                float k = lfac(s_lk[4 + i], s_lph[4 + i]);
                for (j = 6; j <= 8; j++) s_fl_now[w][i * 22 + j] = d2s_f2u(d2s_u2f(s_fl_now[w][i * 22 + j]) * k);
            }
        }
    }
}
const uint32_t *op_fog(void) { return s_d == &k_def[0] && s_fog_on ? s_fog_now : NULL; }
const uint32_t *op_fighter_lights(int win) { return s_d == &k_def[0] && s_fog_on ? s_fl_now[win ? 1 : 0] : NULL; }

/* ── Burning Opera: the particle systems ───────────────────────────── */
/* kinds: 0 fire (0x1F6330), 1 fire B (0x1F6920), 2 system (0x1F7900),
 * 3 debris (0x1F7ED0). Headers {particles, count, stride, config, entries,
 * matrices, colours, drawn, object, -, reset, spawn}; configs as DOA2U's
 * (host copies: the events write their rates and positions). */
typedef struct { D2SMat m; float a; } Inst;
typedef struct PSys {
    int kind, n, ncfg, cstride, obj;
    uint32_t cfg_va;
    uint8_t *cfg;
    float *p;          /* n particles of 24 (16 debris) floats */
    Inst *inst;
    int nd;
} PSys;
static PSys s_ps[10];   /* 0-6 fire emitters (0x758FE0..), 7-9 systems (0x757540..) */
static float s_fire_damp;
#define CF(sys, i, off) (*(float *)((sys)->cfg + (size_t)(i) * (size_t)(sys)->cstride + (off)))
#define CU(sys, i, off) (*(uint32_t *)((sys)->cfg + (size_t)(i) * (size_t)(sys)->cstride + (off)))

static int psys_load(PSys *q, uint32_t hdr, int kind)
{
    int pn = kind == 3 ? 16 : 24;
    q->kind = kind;
    q->n = (int)xu(hdr + 4u);
    q->cfg_va = xu(hdr + 12u);
    q->ncfg = (int)xu(hdr + 16u);
    q->obj = (int)xu(hdr + 32u);
    q->cstride = kind <= 1 ? 0xC0 : kind == 2 ? 0xCC : 0x88;
    if (q->n <= 0 || q->n > 0x100 || q->ncfg <= 0 || q->ncfg > 16 || !doa2u_xbe_at(q->cfg_va, (uint32_t)(q->ncfg * q->cstride))) return 0;
    if (!q->cfg) q->cfg = (uint8_t *)malloc((size_t)(q->ncfg * q->cstride));
    if (!q->p) q->p = (float *)calloc((size_t)q->n, sizeof(float) * (size_t)pn);
    if (!q->inst) q->inst = (Inst *)calloc((size_t)q->n, sizeof(Inst));
    return q->cfg && q->p && q->inst;
}
static void psys_reset(PSys *q)   /* FUN_001F23F0 / 0x1F1800 / 0x1F1AC0 */
{
    int pn = q->kind == 3 ? 16 : 24, i;
    if (!q->cfg) return;
    doa2u_xbe_read(q->cfg_va, q->cfg, (uint32_t)(q->ncfg * q->cstride));
    memset(q->p, 0, sizeof(float) * (size_t)(q->n * pn));
    for (i = 0; i < q->ncfg; i++) {
        uint32_t o = q->kind <= 1 ? 0x3Cu : q->kind == 2 ? 0x40u : 0x1Cu;
        CF(q, i, o) = 0.0f; CF(q, i, o + 4u) = 0.0f; CF(q, i, o + 8u) = 0.0f;
    }
    q->nd = 0;
}
/* the spawn callbacks (+0x2C): fire 0x1F2450 (a rate, b range, x, y, z);
 * systems 0x1F1860 / debris 0x1F1B20 (+ the event a and its object row b) */
static void fire_set(int e, int i, const float *f5)
{
    PSys *q = &s_ps[e];
    if (!q->cfg || i < 0 || i >= q->ncfg) return;
    memcpy(&CF(q, i, 0x40u), f5, 20);
}
static void psys_set(int sys, int i, uint32_t a, uint32_t b, const float *f5)
{
    PSys *q = &s_ps[7 + sys];
    if (!q->cfg || i < 0 || i >= q->ncfg) return;
    if (q->kind == 3) { memcpy(&CF(q, i, 0x20u), f5, 20); CU(q, i, 0x80u) = a; CU(q, i, 0x84u) = b; }
    else { memcpy(&CF(q, i, 0x44u), f5, 20); CU(q, i, 0xC4u) = a; CU(q, i, 0xC8u) = b; }
}

/* ── the collapse events' transforms (FUN_001F20D0) ────────────────── */
typedef struct {
    uint32_t mtx; float rot, frames; uint32_t maxf, scaled, used, alpha;
    uint32_t rows, nrows, spawn, nspawn, se, nse, shake, nshake;
} Ev;
static Ev s_ev[6];
static float s_scale6[6];
static int ev_load(void)
{
    int e;
    for (e = 0; e < 6; e++) {
        const uint32_t *r = (const uint32_t *)doa2u_xbe_at(X_EVENTS + (uint32_t)e * 0x3Cu, 0x3C);
        Ev *v = &s_ev[e];
        if (!r) return 0;
        v->mtx = r[0]; v->rot = d2s_u2f(r[1]); v->frames = d2s_u2f(r[2]); v->maxf = r[3]; v->scaled = r[4];
        v->used = r[5]; v->alpha = r[6]; v->rows = r[7]; v->nrows = r[8]; v->spawn = r[9]; v->nspawn = r[10];
        v->se = r[11]; v->nse = r[12]; v->shake = r[13]; v->nshake = r[14];
        if (v->mtx >= N_MATS_MAX || v->used > 5 || v->nrows > 8 || !(v->frames > 0.0f)) return 0;
    }
    return doa2u_xbe_read(X_ANIM_SCALE, s_scale6, sizeof s_scale6);
}
static float curve(uint32_t sec, uint32_t k, uint32_t frame)
{
    return MEMF(sec + MEM32(sec + k * 4u) + frame * 4u);
}
/* event e's object row `row`: its matrix (DOA2U absolute) */
static int anim_xf(uint32_t e, uint32_t row, D2SMat *out)
{
    const Ev *v;
    const uint32_t *r;
    uint32_t sec = d2s_fx_dat_section(5), fr;
    float t, c[6];
    int k;
    if (e > 5 || !sec) return 0;
    v = &s_ev[e];
    if (row >= v->nrows || !(r = (const uint32_t *)doa2u_xbe_at(v->rows + row * 0x1Cu, 0x1C))) return 0;
    if (!B_USED(v->used)) fr = 1;
    else if (B_EV_FRAME == 0 || B_EV_IDX != v->used) fr = v->maxf;
    else fr = B_EV_FRAME;
    if (fr > v->maxf) fr = v->maxf;
    if (!fr) fr = 1;
    t = (float)fr / v->frames;
    if (t > 1.0f) t = 1.0f;
    for (k = 0; k < 6; k++) c[k] = curve(sec, r[k], fr);   /* x, y, z, rot x, y, z */
    d2s_w = s_m[v->mtx];
    d2s_w_rot_y(rad16(v->rot * t));
    if (v->scaled) {
        d2s_w_translate(s_scale6[3] * c[0], s_scale6[4] * c[1], s_scale6[5] * c[2]);
        d2s_w_rot_z(rad16(s_scale6[2] * c[5]));
        d2s_w_rot_y(rad16(s_scale6[1] * c[4]));
        d2s_w_rot_x(rad16(s_scale6[0] * c[3]));
    }
    d2s_w_translate(c[0], c[1], c[2]);
    d2s_w_rot_z(rad16(c[5]));
    d2s_w_rot_y(rad16(c[4]));
    d2s_w_rot_x(rad16(c[3]));
    *out = d2s_w;
    return 1;
}
static int anim_point(uint32_t e, uint32_t row, const float *v, float *o)
{
    D2SMat m;
    if (!anim_xf(e, row, &m)) { memcpy(o, v, 12); return 0; }
    xform(&m, v, o);
    return 1;
}

/* the area-3 debris ground (FUN_00144850(3) / FUN_00145240): its DOA3 grid
 * in the converted dat, height and normal */
static float debris_ground(float x, float z, float *nrm)
{
    const D2SGround *g = doa2u_stage_ground(s_d->s);
    int sec = doa2u_stage_area_section(s_d->s, 3);
    uint32_t base = sec >= 0 ? d2s_fx_dat_section((unsigned)sec) : 0, grid;
    float hs, fx, fz, h[4];
    int ix, iz, k;
    nrm[0] = 0.0f; nrm[1] = 1.0f; nrm[2] = 0.0f;
    if (!g || !base) return -1000.0f;
    g += 3;
    grid = base + MEM32(base);
    hs = g->hscale > 0.0f ? 1.0f / g->hscale : 1.0f / 1024.0f;
    fx = (x - g->min_x) / g->cell; fz = (z - g->min_z) / g->cell;
    ix = (int)floorf(fx); iz = (int)floorf(fz);
    if (ix < 0 || iz < 0 || ix + 1 >= (int)g->count_x || iz + 1 >= (int)g->count_z) return -1000.0f;
    for (k = 0; k < 4; k++) {
        uint32_t c = MEM16(grid + ((uint32_t)(ix + (k & 1)) * g->count_z + (uint32_t)(iz + (k >> 1))) * 2u);
        h[k] = (float)(c & 0xFFFu) * hs + g->ref_y + 1.0f;
    }
    fx -= (float)ix; fz -= (float)iz;
    {
        float dx = ((h[1] - h[0]) * (1.0f - fz) + (h[3] - h[2]) * fz) / g->cell;
        float dz = ((h[2] - h[0]) * (1.0f - fx) + (h[3] - h[1]) * fx) / g->cell;
        float l = sqrtf(dx * dx + 1.0f + dz * dz);
        nrm[0] = -dx / l; nrm[1] = 1.0f / l; nrm[2] = -dz / l;
    }
    return (h[0] * (1.0f - fx) + h[1] * fx) * (1.0f - fz) + (h[2] * (1.0f - fx) + h[3] * fx) * fz;
}

/* spawns (FUN_001F2900 fire, 0x1F5C40 system, 0x1F5F30 debris) */
static void spawn(PSys *q, int ci, float *p)
{
    uint8_t *c = q->cfg + (size_t)ci * (size_t)q->cstride;
#define C(o) (*(float *)(c + (o)))
    if (q->kind <= 1) {
        float l = rr(C(0xC), C(0x10)), r, g, b;
        p[21] = p[20] = l;
        p[8] = rr(C(0x78), C(0x84)); p[9] = rr(C(0x7C), C(0x88)); p[10] = rr(C(0x80), C(0x8C));
        p[0] = rr(C(0x48), C(0x54)); p[1] = rr(C(0x4C), C(0x58)); p[2] = rr(C(0x50), C(0x5C)); p[3] = 1.0f;
        p[4] = rr(C(0x60), C(0x6C)); p[5] = rr(C(0x64), C(0x70)); p[6] = rr(C(0x68), C(0x74)); p[7] = 0.0f; p[11] = 0.0f;
        p[12] = rr(C(0x90), C(0x94)); p[13] = rr(C(0x98), C(0x9C)); p[14] = frnd() * 6.2831855f; p[15] = rr(C(0xA0), C(0xA4));
        p[16] = rr(C(0x14), C(0x18));
        r = rr(C(0x24), C(0x30)) * 255.0f; g = rr(C(0x28), C(0x34)) * 255.0f; b = rr(C(0x2C), C(0x38)) * 255.0f;
        p[18] = (float)(((uint32_t)(int)r & 0xFFu) << 16 | ((uint32_t)(int)g & 0xFFu) << 8 | ((uint32_t)(int)b & 0xFFu));
        p[22] = (float)ci;
    } else if (q->kind == 2) {
        float l = rr(C(0xC), C(0x10)), v[3], o[3], grey;
        p[21] = p[20] = l;
        p[8] = rr(C(0x7C), C(0x88)); p[9] = rr(C(0x80), C(0x8C)); p[10] = rr(C(0x84), C(0x90));
        v[0] = rr(C(0x4C), C(0x58)); v[1] = rr(C(0x50), C(0x5C)); v[2] = rr(C(0x54), C(0x60));
        p[4] = rr(C(0x64), C(0x70)); p[5] = rr(C(0x68), C(0x74)); p[6] = rr(C(0x6C), C(0x78));
        anim_point(*(uint32_t *)(c + 0xC4), *(uint32_t *)(c + 0xC8), v, o);
        p[0] = o[0]; p[1] = o[1]; p[2] = o[2]; p[3] = 1.0f; p[7] = 0.0f; p[11] = 0.0f;
        p[12] = rr(C(0x94), C(0x98)); p[13] = rr(C(0x9C), C(0xA0)); p[14] = frnd() * 6.2831855f; p[15] = rr(C(0xA4), C(0xA8));
        p[16] = rr(C(0x18), C(0x1C));
        grey = rr(C(0x28), C(0x34)) * 255.0f;
        p[18] = (float)(((uint32_t)(int)grey & 0xFFu) * 0x010101u);
        p[22] = (float)ci;
    } else {
        float l = rr(C(0x8), C(0xC)), v[3], o[3];
        p[12] = p[11] = l;
        v[0] = rr(C(0x28), C(0x34)); v[1] = rr(C(0x2C), C(0x38)); v[2] = rr(C(0x30), C(0x3C));
        p[3] = rr(C(0x40), C(0x4C)); p[4] = rr(C(0x44), C(0x50)); p[5] = rr(C(0x48), C(0x54));
        anim_point(*(uint32_t *)(c + 0x80), *(uint32_t *)(c + 0x84), v, o);
        p[0] = o[0]; p[1] = o[1]; p[2] = o[2];
        p[6] = rr(C(0x58), C(0x5C));
        p[7] = rr(C(0x60), C(0x68)); p[8] = rr(C(0x64), C(0x6C));
        p[9] = rr(C(0x70), C(0x78)); p[10] = rr(C(0x74), C(0x7C));
        p[14] = (float)ci;
    }
#undef C
}
/* the acceleration's re-rolls: live (0x1F2500 / 0x1F2700 / 0x1F18C0) and
 * rewinding (0x1F2590 / 0x1F27F0 / 0x1F19B0) */
static void reroll(PSys *q, float *p, int rewind)
{
    int ci = (int)p[22];
    uint8_t *c = q->cfg + (size_t)ci * (size_t)q->cstride;
#define C(o) (*(float *)(c + (o)))
    float ax, ay, az;
    if (q->kind <= 1) {
        uint32_t b = !rewind || C(0) < p[21] - p[20] ? 0xA8u : 0x78u;
        ax = rr(C(b), C(b + 0xC)); ay = rr(C(b + 4), C(b + 0x10)); az = rr(C(b + 8), C(b + 0x14));
        if (q->kind == 0 && rewind) {
            if ((p[0] - (C(0x54) * 0.5f + C(0x48))) * ax < 0.0f) ax = -ax;
            if ((p[2] - (C(0x5C) * 0.5f + C(0x48))) * az < 0.0f) az = -az;
        } else if (q->kind == 1 && !rewind) {
            if ((p[0] - (C(0x54) * 0.5f + C(0x48))) * ax > 0.0f) ax = -ax;
            if ((p[2] - (C(0x5C) * 0.5f + C(0x48))) * az > 0.0f) az = -az;
        }
    } else {
        uint32_t b = !rewind || C(0) < p[21] - p[20] ? 0xACu : 0x7Cu;
        ax = rr(C(b), C(b + 0xC)); ay = rr(C(b + 4), C(b + 0x10)); az = rr(C(b + 8), C(b + 0x14));
        if (!rewind) {
            if ((p[0] - (C(0x58) * 0.5f + C(0x4C))) * ax > 0.0f) ax = -ax;
            if ((p[2] - (C(0x60) * 0.5f + C(0x4C))) * az > 0.0f) az = -az;
        }
    }
    p[8] = ax; p[9] = ay; p[10] = az;
#undef C
}
static void debris_bounce(PSys *q, float *p)
{
    float n[3], g = debris_ground(p[0], p[2], n);
    int ci = (int)p[14];
    float fr = CF(q, ci, 0x10u), rs = CF(q, ci, 0x14u), rad = CF(q, ci, 0x18u);
    if (p[1] <= p[6] * rad + g) {
        float d = n[0] * p[3] + n[1] * p[4] + n[2] * p[5], k = -(n[0] * n[0] + n[1] * n[1] + n[2] * n[2]) * d;
        float nv[3] = { n[0] * k, n[1] * k, n[2] * k }, hv;
        p[1] = p[6] * rad + g;
        p[3] = fr * (p[3] + nv[0]) + nv[0] * rs;
        p[4] = fr * (p[4] + nv[1]) + nv[1] * rs;
        p[5] = fr * (p[5] + nv[2]) + nv[2] * rs;
        hv = sqrtf(p[5] * p[5] + p[3] * p[3]);
        { float denom = p[6] * rad; if (fabsf(denom) > 1e-6f) p[9] = (hv / denom + p[9]) * 0.5f; }
        p[10] *= rs;
        p[8] = atan2f(0.0f - p[5], p[3]) + 1.5707964f;
    }
}
static void psys_update(PSys *q)
{
    int pn = q->kind == 3 ? 16 : 24, L = q->kind == 3 ? 11 : 20, M = q->kind == 3 ? 12 : 21;
    uint32_t acc = q->kind <= 1 ? 0x3Cu : q->kind == 2 ? 0x40u : 0x1Cu;
    int i, cur = 0;
    float st = s_step;
    if (!q->cfg) return;
    if (s_anim && st <= 5.0f && st >= -5.0f && !s_reset87) {
        if (st <= 0.0f) {   /* rewinding */
            for (i = 0; i < q->n; i++) {
                float *p = q->p + i * pn;
                if (!(p[L] > 0.0f)) continue;
                if (q->kind == 3) {
                    p[0] += p[3] * st; p[1] += p[4] * st; p[2] += p[5] * st;
                    p[4] -= st * 0.005f;
                    p[7] += p[9] * st; p[8] += p[10] * st;
                    debris_bounce(q, p);
                } else {
                    float dmp = q->kind <= 1 ? s_fire_damp : CF(q, (int)p[22], 0x14u);
                    p[0] += p[4] * st; p[1] += p[5] * st; p[2] += p[6] * st;
                    p[4] += p[8] * st; p[5] += p[9] * st; p[6] += p[10] * st;
                    p[4] *= dmp; p[5] *= dmp; p[6] *= dmp;
                    if (fmodf(p[20], CF(q, (int)p[22], 0)) <= st) reroll(q, p, 1);
                }
                p[L] -= st;
                if (p[M] < p[L]) p[L] = 0.0f;
            }
        } else {
            CF(q, 0, acc) += rr(CF(q, 0, acc + 4u), CF(q, 0, acc + 8u)) * st;
            for (i = 0; i < q->n; i++) {
                float *p = q->p + i * pn;
                if (!(p[L] > 0.0f)) {
                    if (CF(q, cur, acc) < 1.0f) {
                        if (cur + 1 < q->ncfg) { cur++; CF(q, cur, acc) += rr(CF(q, cur, acc + 4u), CF(q, cur, acc + 8u)) * st; }
                    } else {
                        spawn(q, cur, p);
                        CF(q, cur, acc) -= 1.0f;
                    }
                    continue;
                }
                if (q->kind == 3) {
                    p[0] += p[3] * st; p[1] += p[4] * st; p[2] += p[5] * st;
                    p[4] -= st * 0.005f;
                    p[7] += p[9] * st; p[8] += p[10] * st;
                    debris_bounce(q, p);
                } else {
                    float dmp = q->kind <= 1 ? s_fire_damp : CF(q, (int)p[22], 0x14u);
                    p[0] += p[4] * st; p[1] += p[5] * st; p[2] += p[6] * st;
                    p[4] += p[8] * st; p[5] += p[9] * st; p[6] += p[10] * st;
                    p[4] *= dmp; p[5] *= dmp; p[6] *= dmp;
                    if (fmodf(p[20], CF(q, (int)p[22], 0)) <= st) reroll(q, p, 0);
                }
                p[L] -= st;
            }
        }
    }
    /* the instances: billboards (fire, systems: scale by age, a Z turn) or
     * tumbling debris; alpha by the entry's fade-in / fade-out */
    q->nd = 0;
    for (i = 0; i < q->n; i++) {
        float *p = q->p + i * pn, l = p[L], ml = p[M], fi, fo, a;
        Inst *o;
        int ci;
        if (!(l > 0.0f)) continue;
        ci = (int)(q->kind == 3 ? p[14] : p[22]);
        fi = CF(q, ci, q->kind == 3 ? 0u : 4u); fo = CF(q, ci, q->kind == 3 ? 4u : 8u);
        if (l <= ml - fi) { float lo = ml - fo; a = lo <= l ? 1.0f : l / lo; }
        else a = (ml - l) / fi;
        o = &q->inst[q->nd++];
        m_ident(&d2s_w);
        d2s_w_translate(p[0], p[1], p[2]);
        if (q->kind == 3) {
            d2s_w_rot_y(rad16(p[8]));
            d2s_w_rot_x(rad16(p[7]));
            d2s_w_scale(p[6]);
            o->a = a;
        } else {
            float t = l / ml, s;
            t *= t;
            s = (1.0f - t) * p[13] + p[12];
            d2s_w_rot_y(d2s_yaw);
            d2s_w_rot_x((0x10000u - d2s_pitch) & 0xFFFFu);
            d2s_w_rot_z(rad16(p[15] * t + p[14]));
            d2s_w_scale3(s, s, 1.0f);
            o->a = (float)((int)(a * p[16] * 255.0f) & 0xFF) / 255.0f;
        }
        o->m = d2s_w;
    }
}
static void psys_draw(PSys *q)
{
    int i;
    if (!obj_ok((uint32_t)q->obj)) return;
    for (i = 0; i < q->nd && d2s_fx_list_room(&s_fxl); i++) {
        w_abs(&q->inst[i].m);
        d2s_draw_alpha((uint32_t)q->obj, q->inst[i].a > 1.0f ? 1.0f : q->inst[i].a);
    }
}

/* ── the flare director (BurningOpera_ProcessStageSE 0x1F6F10) ─────── */
typedef struct { int on, cat, row; float t; } Slot;
static Slot s_slot[8];         /* 0xE380E8 */
static uint32_t s_cat_toggle[5];
static void flares_reset(void) { memset(s_slot, 0, sizeof s_slot); memset(s_cat_toggle, 0, sizeof s_cat_toggle); }
static uint32_t cat_u(int c, uint32_t o) { return xu(X_CATS + (uint32_t)c * 0x38u + o); }
static float cat_f(int c, uint32_t o) { return xf(X_CATS + (uint32_t)c * 0x38u + o); }
static void flares(void)
{
    int i, j, c;
    int used = 0;
    if (s_step > 5.0f || s_step < -5.0f || s_reset87) flares_reset();
    for (i = 0; i < 7; i++)   /* the active slots first */
        if (!s_slot[i].on)
            for (j = i + 1; j < 8; j++) if (s_slot[j].on) { s_slot[i] = s_slot[j]; s_slot[j].on = 0; break; }
    if (d2s_live_fight() || d2s_replay()) {
        float mz = (MEMF(D2S_PLAYERS + 0xCu) + MEMF(D2S_PLAYERS + 0x68u + 0xCu)) * 0.5f;
        used = mz > 1.0f ? 0x708 : mz > -6.0f ? 1000 : 0;
    }
    for (i = 0; i < 8; i++) if (s_slot[i].on) used += (int)xu(cat_u(s_slot[i].cat, 0xC) + (uint32_t)s_slot[i].row * 0x10u + 0xCu);
    if (s_step > 0.0f && s_anim)
        for (c = 0; c < 5; c++) {
            uint32_t nrows = cat_u(c, 0x10), mx = cat_u(c, 8), cnt = 0, row, w;
            if (!(frnd() < cat_f(c, 4)) || !nrows) continue;
            row = d2s_fx_rand() % nrows;
            w = xu(cat_u(c, 0xC) + row * 0x10u + 0xCu);
            if (w + (uint32_t)used >= 0x7D1u) continue;
            for (i = 0; i < 8; i++)
                if (s_slot[i].on && s_slot[i].cat == c) cnt = s_slot[i].row == (int)row ? mx : cnt + 1;
            if (cnt >= mx) continue;
            for (i = 0; i < 8; i++)
                if (!s_slot[i].on) { s_slot[i].on = 1; s_slot[i].t = 0.0f; s_slot[i].cat = c; s_slot[i].row = (int)row; used += (int)w; break; }
        }
    for (i = 0; i < 7; i++) {   /* DOA2U runs the first 7 */
        Slot *sl = &s_slot[i];
        uint32_t rowp, ev, nev, k;
        int t;
        float pos[3];
        if (!sl->on) continue;
        t = (int)sl->t;
        rowp = cat_u(sl->cat, 0xC) + (uint32_t)sl->row * 0x10u;
        pos[0] = xf(rowp); pos[1] = xf(rowp + 4u); pos[2] = xf(rowp + 8u);
        ev = cat_u(sl->cat, 0x14); nev = cat_u(sl->cat, 0x18);
        for (k = 0; k < nev && k < 32; k++) {
            const uint32_t *e = (const uint32_t *)doa2u_xbe_at(ev + k * 32u, 32);
            float f5[5] = { 0, 0, 0, 0, 0 };
            if (!e || !((int)e[2] < t) || e[0] > 6) continue;
            if (s_step > 0.0f) {
                f5[0] = d2s_u2f(e[3]); f5[1] = d2s_u2f(e[4]);
                f5[2] = d2s_u2f(e[5]) + pos[0]; f5[3] = d2s_u2f(e[6]) + pos[1]; f5[4] = d2s_u2f(e[7]) + pos[2];
            }
            fire_set((int)e[0], (int)e[1], f5);
        }
        if (s_step > 0.0f && (uint32_t)t == cat_u(sl->cat, 0x24)) {
            float sp[4];
            s_cat_toggle[sl->cat] ^= 1u;
            sp[0] = cat_f(sl->cat, 0x28) + pos[0]; sp[1] = cat_f(sl->cat, 0x2C) + pos[1]; sp[2] = cat_f(sl->cat, 0x30) + pos[2]; sp[3] = 1.0f;
            d2s_se_trigger(cat_u(sl->cat, 0x1C + s_cat_toggle[sl->cat] * 4u), sp);
        }
        sl->t += s_step;
        if (sl->t < 0.0f || sl->t > cat_f(sl->cat, 0)) sl->on = 0;
    }
}

/* ── the collapse events (BurningOpera_SelectCollapseEvent 0x1F2ED0) ── */
typedef struct { int active, count; } Zone;
static Zone s_zone[6];
static void collapse_select(void)
{
    uint32_t thr = xu(X_ZONE_THR);
    int z, n = 0;
    if (B_EV_FRAME && ++B_EV_FRAME > 0xFFu) B_EV_FRAME = 0;
    s_tick = (s_tick + 1) & 0x1F;
    if (s_tick || d2s_area(s_d->s) != 2 || !d2s_live_fight()) return;
    for (z = 0; z < 6; z++) {
        uint32_t zr = X_ZONES + (uint32_t)z * 0x38u;
        float mx, mz, d[3], q[3], ld, lq;
        s_zone[z].active = 0;
        if (B_USED(z) || B_EV_FRAME) continue;
        mx = (MEMF(D2S_PLAYERS + 4u) + MEMF(D2S_PLAYERS + 0x68u + 4u)) * 0.5f;
        mz = (MEMF(D2S_PLAYERS + 0xCu) + MEMF(D2S_PLAYERS + 0x68u + 0xCu)) * 0.5f;
        if (mx < xf(zr + 0x10u) || mx > xf(zr + 0x18u) || mz < xf(zr + 0x14u) || mz > xf(zr + 0x1Cu)) continue;
        d[0] = d2s_target[0] - d2s_eye[0]; d[1] = d2s_target[1] - d2s_eye[1]; d[2] = d2s_target[2] - d2s_eye[2];
        q[0] = xf(zr) - d2s_eye[0]; q[1] = xf(zr + 4u) - d2s_eye[1]; q[2] = xf(zr + 8u) - d2s_eye[2];
        ld = sqrtf(d[0] * d[0] + d[1] * d[1] + d[2] * d[2]); lq = sqrtf(q[0] * q[0] + q[1] * q[1] + q[2] * q[2]);
        if (ld > 0.0f && lq > 0.0f && (d[0] * q[0] + d[1] * q[1] + d[2] * q[2]) / (ld * lq) >= xf(zr + 0x20u)) s_zone[z].active = 1;
    }
    /* a used event's neighbours are out (as DOA2U's code) */
    if (B_USED(0) == 1 || B_USED(4) == 1) { s_zone[1].active = 0; s_zone[3].active = 0; }
    if (B_USED(1) == 1 || B_USED(3) == 1) { s_zone[0].active = 0; s_zone[4].active = 0; }
    for (z = 0; z < 6; z++) {
        if (s_zone[z].active) { if ((uint32_t)++s_zone[z].count >= thr) n++; }
        else s_zone[z].count = 0;
    }
    if (n && frnd() <= xf(X_ZONE_CHANCE)) {
        int pick = (int)(d2s_fx_rand() % (unsigned)n), e = 0;
        for (z = 0; z < 6; z++)
            if ((uint32_t)s_zone[z].count >= thr) { e = z; if (pick-- == 0) break; }
        B_USED(e) = 1; B_EV_IDX = (uint32_t)e; B_EV_FRAME = 1;
        fprintf(stderr, TAG " collapse event %d\n", e); fflush(stderr);
    }
}
/* the events' and splats' particle spawns (FUN_001F1D70 / 0x1F1F00):
 * rows {system, entry, object row, after frame, rate, range, x, y, z} */
static void spawn_rows(uint32_t rows, int n, uint32_t timer, uint32_t a, int entry_add)
{
    int k;
    for (k = 0; k < n; k++) {
        const uint32_t *r = (const uint32_t *)doa2u_xbe_at(rows + (uint32_t)k * 36u, 36);
        float f5[5] = { 0, 0, 0, 0, 0 };
        if (!r || !(r[3] < timer) || r[0] > 2) continue;
        if (s_step > 0.0f) memcpy(f5, r + 4, 20);
        psys_set((int)r[0], (int)r[1] + entry_add, s_step > 0.0f ? a : 0u, s_step > 0.0f ? r[2] : 0u, f5);
    }
}
static void event_spawns(void)
{
    int f;
    if (!s_anim) return;
    if (s_step > 5.0f || s_step < -5.0f || s_reset87) return;   /* the systems reset there */
    if (B_EV_FRAME && B_EV_IDX < 6) spawn_rows(s_ev[B_EV_IDX].spawn, (int)s_ev[B_EV_IDX].nspawn, B_EV_FRAME, B_EV_IDX, 0);
    for (f = 0; f < 2; f++) if (B_SPL_T(f)) spawn_rows(X_SPLAT_ROWS, 6, B_SPL_T(f), B_SPL_P(f), f);
}

/* ── the camera shake (StartCameraShakeEvent 0x35120, UpdateCameraShake
 * 0x38E80, 0x39170): DOA3 has none. Kept here; op_shake gives the frame's
 * offsets to the camera setter (core: OPERA_PORT.md "Core changes") ── */
typedef struct { int period, duration, phase, elapsed, on; float amp, a0, a1, rnd, prev, scale; } Shake;
static Shake s_shk[6];
static void shake_start(const uint32_t *ev)   /* {mask, period, amplitude, duration, start, end, randomness} */
{
    float r = -1.0f;
    int ch;
    for (ch = 0; ch < 6; ch++) {
        Shake *c = &s_shk[ch];
        float sc;
        if (!(ev[0] >> ch & 1u)) continue;
        c->period = (int)ev[1] > 0 ? (int)ev[1] : 1;
        c->duration = (int)ev[3];
        c->amp = d2s_u2f(ev[2]); c->a0 = d2s_u2f(ev[4]); c->a1 = d2s_u2f(ev[5]); c->rnd = d2s_u2f(ev[6]);
        c->elapsed = 0;
        if (r < 0.0f) r = c->rnd == 0.0f ? 0.5f : frnd();
        sc = c->rnd * r + (1.0f - c->rnd);
        c->scale = sc;
        if (!c->on) { c->phase = 0; c->prev = sc; } else c->prev = 1.0f;
        c->on = 1;
    }
}
static void shake_step(void)
{
    float r = -1.0f;
    int ch;
    for (ch = 0; ch < 6; ch++) {
        Shake *c = &s_shk[ch];
        if (!c->on) continue;
        if (++c->elapsed > c->duration) { c->on = 0; continue; }
        c->phase += (int)((1.0f / (float)c->period) * 360.0f * 182.04445f);
        if (c->phase > 0xFFFF) {
            c->phase &= 0xFFFF;
            c->prev = c->scale;
            c->rnd = clampf(c->rnd, 0.0f, 1.0f);
            if (c->rnd == 0.0f) c->scale = 1.0f;
            else { if (r < 0.0f) r = frnd(); c->scale = c->rnd * r + (1.0f - c->rnd); }
        }
    }
}
int op_shake(float eye[3], float look[3], float *roll, float *fov)
{
    int ch, any = 0;
    float cy = d2s_fx_cos16((int32_t)d2s_yaw), sy = d2s_fx_sin16((int32_t)d2s_yaw);
    if (s_d != &k_def[0]) return 0;
    for (ch = 0; ch < 6; ch++) {
        const Shake *c = &s_shk[ch];
        float t, v;
        if (!c->on || c->duration <= 0) continue;
        t = (float)c->phase / 65536.0f;
        v = ((c->scale - c->prev) * t + c->prev) * d2s_fx_sin16(c->phase) * c->amp *
            (c->a0 + (c->a1 - c->a0) * (float)c->elapsed / (float)c->duration);
        switch (ch) {
        case 0: look[1] += v; break;
        case 1: look[0] += cy * v; look[2] -= sy * v; break;
        case 2: eye[1] += v; break;
        case 3: eye[0] += cy * v; eye[2] -= sy * v; break;
        case 4: *roll += v * 9.58738e-05f; break;
        default: *fov += v * 9.58738e-05f; break;
        }
        any = 1;
    }
    return any;
}
/* BurningOpera_PlayCollapseEventCues (0x1F6130): SEs at the event's moving
 * points and its shakes on their frames; the splats' two SE cues */
static void cues(void)
{
    uint32_t k;
    int f;
    if (!(s_step > 0.0f) || !(d2s_live_fight() || d2s_replay())) return;
    if (B_EV_FRAME && B_EV_IDX < 6) {
        const Ev *v = &s_ev[B_EV_IDX];
        for (k = 0; k < v->nse && k < 16; k++) {
            const uint32_t *r = (const uint32_t *)doa2u_xbe_at(v->se + k * 32u, 32);
            float p[4];
            if (!r || r[4] != B_EV_FRAME) continue;
            anim_point(B_EV_IDX, r[5], (const float *)r, p);
            p[3] = 1.0f;
            d2s_se_trigger(r[6], p);
        }
        if (s_anim)
            for (k = 0; k < v->nshake && k < 16; k++) {
                const uint32_t *r = (const uint32_t *)doa2u_xbe_at(v->shake + k * 32u, 32);
                if (r && r[0] == B_EV_FRAME) { shake_start(r + 1); d2s_fx_shake_start(v->shake + k * 32u + 4u); }
            }
    }
    for (f = 0; f < 2; f++) {
        const uint32_t *r = (const uint32_t *)doa2u_xbe_at(X_SPLAT_CUES + (uint32_t)f * 32u, 32);
        float p[4];
        if (!r || !B_SPL_T(f) || B_SPL_T(f) != r[4]) continue;
        anim_point(B_SPL_P(f), r[5], (const float *)r, p);
        p[3] = 1.0f;
        d2s_se_trigger(r[6], p);
    }
}
/* BurningOpera_DrawAnimatedObjects (0x1F22F0) */
static void animated(void)
{
    int e;
    uint32_t k;
    for (e = 0; e < 6; e++) {
        const Ev *v = &s_ev[e];
        float a;
        if (!B_USED(v->used)) continue;
        a = fade((int)v->alpha);
        for (k = 0; k < v->nrows; k++) {
            D2SMat m;
            uint32_t obj = xu(v->rows + k * 0x1Cu + 0x18u);
            if (!obj_ok(obj) || !anim_xf((uint32_t)e, k, &m)) continue;
            w_abs(&m);
            if (a == 1.0f) d2s_draw_opaque(obj); else d2s_draw_alpha(obj, a);
        }
        if (obj_ok(X_OBJ_POLE / 4u)) { w_abs(&s_m[v->mtx]); d2s_draw_opaque(X_OBJ_POLE / 4u); }
    }
}

/* ── the flame sprites (FUN_001F59A0; init FUN_001F1750) ──────────── */
typedef struct { float pos[3], scl[3], rot[3], t, dur; uint32_t obj, texl, period, bill, flick, fade; float h, v, spring, damp; } Flame;
static Flame s_fl[N_FLAMES];
static float s_flk[5];
static void flames_init(void)
{
    int i;
    for (i = 0; i < N_FLAMES; i++) {
        uint32_t b = X_FLAMES + (uint32_t)i * 0x58u;
        Flame *q = &s_fl[i];
        doa2u_xbe_read(b, q->pos, 12); doa2u_xbe_read(b + 0xCu, q->scl, 12); doa2u_xbe_read(b + 0x1Cu, q->rot, 12);
        q->dur = xf(b + 0x2Cu); q->obj = xu(b + 0x30u); q->texl = xu(b + 0x34u); q->period = xu(b + 0x38u);
        q->bill = xu(b + 0x3Cu); q->flick = xu(b + 0x40u); q->fade = xu(b + 0x44u);
        q->h = 0.0f; q->v = 0.1f; q->spring = 0.01f; q->damp = 1.0f;
        q->t = (float)q->period * frnd() * q->dur;
        hide(q->obj);
    }
}
static void flames(void)
{
    int i;
    if (s_anim)
        for (i = 0; i < N_FLAMES; i++) {
            Flame *q = &s_fl[i];
            float len = (float)q->period * q->dur, t, h;
            if (!(len > 0.0f)) continue;
            t = fmodf(s_step + q->t, len);
            if (t < 0.0f) t += len;
            q->t = t;
            if (q->flick) {
                if (frnd() < 0.1f) {
                    q->spring = rr(s_flk[3], s_flk[4]);
                    q->v = q->v + s_flk[2];   /* + rnd * 0xE3822C (0 in DOA2U) */
                    q->damp = rr(s_flk[0], s_flk[1]);
                }
                h = q->h;
                q->h = h + q->v;
                q->v = (q->v - q->spring * (h + q->v)) * q->damp;
            }
            if (obj_ok(q->obj) && q->dur > 0.0f && q->period > 0u) {
                int idx = (int)(q->t / q->dur);
                if (idx < 0 || (uint32_t)idx >= q->period) idx = 0;
                d2s_fx_set_texture(d2s_obj_at(q->obj), 1, d2s_tex_at(xu(q->texl + (uint32_t)idx * 4u)));
            }
        }
    d2s_set_blend(0x302, 1);
    for (i = 0; i < N_FLAMES && d2s_fx_list_room(&s_fxl); i++) {
        Flame *q = &s_fl[i];
        D2SMat m;
        if (!obj_ok(q->obj)) continue;
        m_ident(&d2s_w);
        d2s_w_translate(q->pos[0], q->pos[1], q->pos[2]);
        if (q->bill) d2s_w_rot_y(d2s_yaw);
        d2s_w_rot_z(rad16(q->rot[2]));
        d2s_w_rot_y(rad16(q->rot[1]));
        d2s_w_rot_x(rad16(q->rot[0]));
        d2s_w_scale3(q->scl[0], (q->h + 1.0f) * q->scl[1], q->scl[2]);
        m = d2s_w;
        w_abs(&m);
        d2s_draw_alpha(q->obj, fade((int)q->fade));
    }
    d2s_set_blend(0x302, 0x303);
}

/* ── Init (BurningOpera_Init 0x1F87D0 / Opera_Init 0x1FB8C0) ────────── */
static int s_k;   /* 0 Burning Opera, 1 Opera */
static void stage_init(void)
{
    int i;
    memset(s_blk, 0, sizeof s_blk);
    memset(s_ft, 0, sizeof s_ft);
    s_se_last[0] = s_se_last[1] = 0;
    for (i = 0; i < N_FADE_MAX; i++) s_fa[i] = 1.0f;
    memcpy(s_m, s_mats[s_k], sizeof s_m);
    s_tick = 0;
    s_rp_have = 0;
    s_fog_on = 0;
    s_reset87 = 1;
    if (burning()) {
        static const uint16_t k_hide[] = { 76, 80, 197, 198, 209, 208, 219, 178, 0, 1, 2, 3, 4, 6, 98 };
        const D2SStageTables *tb = d2s_tables(s_d->s);
        for (i = 0; i < (int)(sizeof k_hide / sizeof k_hide[0]); i++) hide(k_hide[i]);
        memset(s_fstate, 0, sizeof s_fstate);
        doa2u_xbe_read(X_FLICK_PH, s_fog_ph, sizeof s_fog_ph);
        for (i = 0; i < 8; i++) doa2u_xbe_read(X_FLICK_L + (uint32_t)i * 0x28u + 0x18u, s_lph[i], 12);
        for (i = 0; i < 10; i++) psys_reset(&s_ps[i]);
        flares_reset();
        flames_init();
        memset(s_zone, 0, sizeof s_zone);
        memset(s_shk, 0, sizeof s_shk);
        if (tb) descs_from_table(s_base_l, tb->lights);
        memcpy(s_flick_l, s_base_l, sizeof s_flick_l);
    } else {
        const D2SStageTables *tb = d2s_tables(s_d->s);
        hide(0x15);
        if (tb) descs_from_table(s_base_l, tb->lights);
    }
}

/* ── the late pass: DOA2U's extra effects (after the fighters) ──────── */
static void late_begin(void) { d2s_push_matrix(); d2s_m_copy_from_guest(&d2s_world, A_WORLD_MATRIX); d2s_fx_list_begin(&s_fxl); }
static void late_end(void) { d2s_fx_list_end(&s_fxl); d2s_fx_list_run(&s_fxl); d2s_set_blend(0x302, 0x303); d2s_pop_matrix(); }
void op_late(void)
{
    static const int k_fire_order[7] = { 1, 4, 5, 0, 6, 3, 2 };   /* FUN_001F2DD0 */
    int i;
    if (s_d != &k_def[0] || !s_ready[0] || s_frame_seen != d2s_live_frames) return;
    late_begin();
    /* extra effect 3 (FUN_001F88F0): the faded banners, the blended objects,
     * the flames, the particle systems (debris, 0 added, 1 blended) */
    cloth(1);
    blended();
    flames();
    d2s_set_blend(0x302, 0x303);
    psys_draw(&s_ps[9]);
    d2s_set_blend(0x302, 1);
    psys_draw(&s_ps[7]);
    d2s_set_blend(0x302, 0x303);
    psys_draw(&s_ps[8]);
    /* extra effect 5 (FUN_001F74C0): the fire (the first blended, the rest added) */
    for (i = 0; i < 7; i++) {
        d2s_set_blend(0x302, i == 0 ? 0x303u : 1u);
        psys_draw(&s_ps[k_fire_order[i]]);
    }
    late_end();
}

/* ── Burning Opera: BurningOpera_UpdateAndDraw (0x1F8990) ───────────── */
static int frame_begin(int k, int live)
{
    uint32_t slot = MEM8(A_STAGE_BANK_INDEX), xpr = MEM32(A_SLOT_FILES + slot * 12u);
    static uint32_t s_last_xpr;
    static int s_last_k = -1;
    int rs;
    if (!xpr || !s_ready[k]) return 0;
    s_d = &k_def[k];
    s_k = k;
    if (d2s_take_load(s_d->s)) s_last_xpr = 0;   /* rollback.490: loaded again at the same address */
    rs = d2s_take_reset(s_d->s);
    if (xpr != s_last_xpr || s_last_k != k || (rs && !d2s_replay())) { s_last_xpr = xpr; s_last_k = k; stage_init(); }
    else if (rs) { s_reset87 = 1; memset(s_shk, 0, sizeof s_shk); }
    s_anim = live && MEM8(A_PAUSED) != 1;
    s_step = d2s_fx_time_step();
    s_frame_seen = d2s_live_frames;
    d2s_camera_update();
    d2s_push_matrix();
    d2s_m_copy_from_guest(&d2s_world, A_WORLD_MATRIX);
    d2s_w = d2s_world;
    d2s_w_translate(0.0f, 1.0f, 0.0f);
    s_stage = d2s_w;
    s_list = list_index();
    return 1;
}
void op_draw(int live)
{
    int i;
    if (!frame_begin(0, live)) return;
    if (s_anim && (s_step > 5.0f || s_step < -5.0f)) for (i = 0; i < 10; i++) psys_reset(&s_ps[i]);   /* FUN_001F1D20 / 0x1F2CA0 */
    state_step();
    event_spawns();
    flares();
    flicker();
    d2s_apply_lights(s_flick_l, 1);
    if (s_fog_on) d2s_fog_override(s_fog_now);
    fall_throw_se();
    fades_update();
    scenery();
    cloth(0);
    for (i = 0; i < 7; i++) psys_update(&s_ps[i]);
    cues();
    if (s_anim) shake_step();
    for (i = 7; i < 10; i++) psys_update(&s_ps[i]);
    animated();
    d2s_apply_lights(s_base_l, 1);   /* LoadActiveLights(0xE37F40) */
    s_reset87 = 0;
    d2s_pop_matrix();
}
int op_surface(float x, float z) { (void)x; (void)z; return 0; }   /* FUN_0014AF60: 0 */

/* ── Opera: Opera_UpdateAndDraw (0x1FBA80) ──────────────────────────── */
static D2SMirror s_mir;
static uint32_t s_refl_list, s_refl_vsh;
static int s_refl_ok = -1;
/* FUN_001FA100: object 0x15 at the 20 lamps, a unit toward the eye, facing it, added */
static void lamps(void)
{
    int i;
    if (!obj_ok(0x15)) return;
    d2s_set_blend(0x302, 1);
    for (i = 0; i < 20; i++) {
        float p[3], d[3], l;
        D2SMat m;
        doa2u_xbe_read(X_LAMPS + (uint32_t)i * 16u, p, 12);
        d[0] = d2s_eye[0] - p[0]; d[1] = d2s_eye[1] - p[1]; d[2] = d2s_eye[2] - p[2];
        l = sqrtf(d[0] * d[0] + d[1] * d[1] + d[2] * d[2]);
        if (l > 0.0f) { d[0] /= l; d[1] /= l; d[2] /= l; }
        m_ident(&d2s_w);
        d2s_w_translate(p[0] + d[0], p[1] + d[1], p[2] + d[2]);
        d2s_w_rot_y(d2s_yaw);
        d2s_w_rot_x((0x10000u - d2s_pitch) & 0xFFFFu);
        m = d2s_w;
        w_abs(&m);
        d2s_draw_alpha(0x15, 1.0f);
    }
    d2s_set_blend(0x302, 0x303);
}
/* Opera_DrawStageReflection (0x1FAAF0, extra effect 1): the fighters in
 * the mirrored view into our target, then the floor (object 0x1B) with it
 * at fade 62's strength; the stage front (0x17, 0x19) at fade 53's. The
 * stencil-masked glow of object 0x2F is left out (OPERA_PORT.md). */
static void reflection_draw(void)
{
    float h = 0.0f, a = fade(62), a53 = fade(53);
    int f;
    if (s_refl_ok < 0) {
        s_refl_ok = 0;
        s_refl_list = xbox_HeapAllocHigh(0x40000u, 16);
        if (s_refl_list && d2s_mirror_create(&s_mir, 8, 8)) {   /* "refstage" 0x100 x 0x100 */
            s_refl_vsh = d2s_vsh_create(X_FLOOR_DECL, 16u, X_FLOOR_PROG);
            if (s_refl_vsh) s_refl_ok = 1;
        }
    }
    if (s_refl_ok && s_refl_vsh && a > 0.0f && obj_ok(0x1B)) {
        for (f = 0; f < 2; f++) {   /* ComputeStageMirrorCamera 0x279D60 */
            uint32_t r = D2S_PLAYERS + (uint32_t)f * 0x68u;
            h += d2s_fighter_shown(f) ? d2s_ground_height(MEMF(r + 4u), MEMF(r + 0xCu)) : 1.0f;
        }
        h *= 0.5f;
        d2s_mirror_begin(&s_mir, h, 0, D2S_MIRROR_FLOOR);
        if (s_mir.on) {
            d2s_mirror_fighters(&s_mir, s_refl_list);
            d2s_mirror_end(&s_mir);
            d2s_apply_lights(s_base_l, 1);
            d2s_mirror_floor_begin(&s_mir, s_refl_vsh, &s_stage, a);
            d2s_mirror_object(d2s_obj_at(0x1B), &s_stage);
            d2s_mirror_floor_end();
        } else {
            d2s_mirror_end(&s_mir);
        }
    }
    d2s_set_blend(0x302, 0x303);
    if (obj_ok(0x17)) { d2s_w = s_stage; d2s_draw_alpha(0x17, a53); }
    if (obj_ok(0x19)) { w_abs(&s_m[0]); d2s_draw_alpha(0x19, a53); }
}
static void reflection(void)   /* extra effect 1, in DOA3's hook: queued from op2_late, the stage front was never drawn */
{
    d2s_push_matrix();
    d2s_m_copy_from_guest(&d2s_world, A_WORLD_MATRIX);
    reflection_draw();
    d2s_pop_matrix();
}
void op2_late(void)
{
    if (s_d != &k_def[1] || !s_ready[1] || s_frame_seen != d2s_live_frames) return;
    late_begin();
    cloth(1);              /* extra effect 3 (FUN_001FB4D0): FUN_001F9340, FUN_001F9F20 */
    blended();
    late_end();
    /* extra effect 5 (Opera_DrawGlowPass 0x1FB4E0): ApplyStageGlow(1, NULL)
     * with Opera_Init's target {3, 3, 0, 0.43}; Opera_DrawLightShafts runs
     * in cutscenes 0x3B / 0x3C only (left out) */
    d2s_fx_glow(0.0f, 0.43f, 3);
}
void op2_draw(int live)
{
    if (!frame_begin(1, live)) return;
    state_step();
    fall_throw_se();
    fades_update();
    scenery();
    lamps();
    cloth(0);
    d2s_extra_effect(1, reflection);
    s_reset87 = 0;
    d2s_pop_matrix();
}
int op2_surface(float x, float z) { (void)x; (void)z; return 0; }

/* ── the areas (D2STiers; OPERA_PORT.md 4) ──────────────────────────── */
/* GetNextTransitionID (0x1441B0), Opera's case, and SetupSubStage
 * (0x144660) {0, 1, 1, 2, 2}: from TID 0 without a stage-fall throw
 * x < -6 -> 1, x > 6 -> 2, else 3; with one x >= 0 -> 2, else 1; from 1 / 2
 * -> 4. DOA3's stage-fall throw flag (Player +0x50) stands for
 * FUN_0010BA60. */
static int next_area(int f, float x, float z, int area, int *tid)
{
    static const int k_sub[5] = { 0, 1, 1, 2, 2 };
    int t, thr;
    (void)f; (void)z;
    thr = MEM8(D2S_PLAYERS + P_FALL_THROW) || MEM8(D2S_PLAYERS + 0x68u + P_FALL_THROW);
    if (area == 0) t = thr ? (x >= 0.0f ? 2 : 1) : (x < -6.0f ? 1 : x > 6.0f ? 2 : 3);
    else if (area == 1) t = 4;
    else return -1;
    *tid = t;
    return k_sub[t];
}
static const uint8_t k_tier_of_area[4] = { 0, 1, 1, 1 };
static D2STiers s_tiers;

/* ── boot ───────────────────────────────────────────────────────────── */
static int tables_load(int k)
{
    const OpDef *d = &k_def[k];
    int i;
    if (!doa2u_xbe_at(d->rows, (uint32_t)d->nrows * 48u) || !doa2u_xbe_at(d->blend_rows, (uint32_t)d->nblend * 36u) ||
        !doa2u_xbe_at(d->cloth, 7u * 0xB4u) || !doa2u_xbe_at(d->cloth_lights, 4u * 0x58u) ||
        !doa2u_xbe_at(d->splat_pts, 6u * 16u) || !doa2u_xbe_at(d->list_idx, 10u * 4u)) return 0;
    for (i = 0; i < N_MATS_MAX; i++) {
        if (i < d->nmats) { if (!doa2u_xbe_read(d->mats + (uint32_t)i * 0x40u, s_mats[k][i].m, 0x40)) return 0; }
        else m_ident(&s_mats[k][i]);
    }
    for (i = 0; i < N_FADE_MAX; i++) {
        uint32_t e = d->fades + (uint32_t)i * 0x20u;
        int16_t o = -1;
        if (i < d->nfade) {
            doa2u_xbe_read(e, &o, 2);
            doa2u_xbe_read(e + 8u, s_fmin[k][i], 16);
            s_fspeed[k][i] = xf(e + 0x18u);
        } else { int j; for (j = 0; j < 4; j++) s_fmin[k][i][j] = 1.0f; }
        s_occ[k][i] = o;
    }
    if (k == 0) {
        if (!ev_load()) return 0;
        for (i = 0; i < 7; i++) if (!psys_load(&s_ps[i], X_FIRE + (uint32_t)i * 0x30u, (i == 5 || i == 6) ? 1 : 0)) return 0;
        for (i = 0; i < 3; i++) if (!psys_load(&s_ps[7 + i], X_PSYS + (uint32_t)i * 0x30u, i == 2 ? 3 : 2)) return 0;
        s_fire_damp = xf(X_FIRE_DAMP);
        if (!doa2u_xbe_read(X_FLICK_FOG, s_fogk, sizeof s_fogk) || !doa2u_xbe_read(X_FLAME_K, s_flk, sizeof s_flk) ||
            !doa2u_xbe_read(X_FLICK_FOG_SPD, s_fog_spd, sizeof s_fog_spd) || !doa2u_xbe_read(X_FLICK_SPD, s_spd, sizeof s_spd)) return 0;
        for (i = 0; i < 8; i++) if (!doa2u_xbe_read(X_FLICK_L + (uint32_t)i * 0x28u, s_lk[i], 24)) return 0;
        if (!doa2u_xbe_at(X_CATS, 5u * 0x38u) || !doa2u_xbe_at(X_FLAMES, N_FLAMES * 0x58u) || !doa2u_xbe_at(X_ZONES, 6u * 0x38u + 8u)) return 0;
    }
    return 1;
}
static void tiers_boot(int s)
{
    memset(&s_tiers, 0, sizeof s_tiers);
    s_tiers.tier_of_area = k_tier_of_area;
    s_tiers.next_area = next_area;
    s_tiers.fall_damage[3] = 30;                          /* FUN_00101EC0: 30 on TID 3, else DOA3's 20 */
    s_tiers.stair_tids = (uint16_t)(1u << 1 | 1u << 2);   /* IsStairTransition 0x101D60: TIDs 1, 2 */
    s_tiers.fall_shots = 1;                               /* 0x64A560: shot 0x649D20 for TID 3 */
    d2s_tiers_set(s, &s_tiers);
}
static int boot(int k)
{
    if (!tables_load(k)) {
        fprintf(stderr, TAG " DOA2.xbe's %s tables unreadable: the stage is off\n", k_def[k].name);
        fflush(stderr);
        return 0;
    }
    if (!s_fxl.base && !d2s_fx_list_create(&s_fxl, 1280u)) {
        fprintf(stderr, TAG " no room for the effects list: the stage is off\n");
        fflush(stderr);
        return 0;
    }
    tiers_boot(k_def[k].s);
    s_ready[k] = 1;
    fprintf(stderr, TAG " %s ready: %d scenery rows, %d fades\n", k_def[k].name, k_def[k].nrows, k_def[k].nfade);
    fflush(stderr);
    return 1;
}
int op_boot(void)
{
    /* DOA2U's Time Attack group {0x0A, 0x0B} (0x693370): the variants */
    static const uint8_t k_ids[2] = { 0x66, 0x67 };
    if (!boot(0)) return 0;
    d2s_variants_set(D2S_OPERA_BURNING, k_ids, 2);
    return 1;
}
int op2_boot(void) { return boot(1); }
