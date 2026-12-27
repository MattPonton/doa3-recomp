/* DOA2 Ultimate's Safari (DOA2U stage 0x34) as DOA3 stage 0x5A: the stage's
 * own code, a port of DOA2.xbe's Safari block (0x23F4C0-0x251C00: the
 * update / draw Safari_UpdateAndDraw 0x251340, Safari_Init 0x2510A0,
 * Safari_HandleLoad 0x24AF50, the extra effect slots 1 (0x24ACB0) and 5
 * (Safari_DrawExtraEffects 0x245F00)). Every table and draw list is read from
 * the player's DOA2.xbe at run time (guide 0); nothing of DOA2U's data is in
 * this source. The animals are safari_actors.c. docs/STAGE_IMPORT_GUIDE.md section 22, docs/SAFARI_PORT.md.
 *
 * Four areas (DOA2U's SubStageID): 0 the rock outcrop, 1 the path down to
 * the bank, 2 the river east, 3 the river west. The falls between them are
 * DOA3's own (DetectStageFall 0xA77B0 -> ProcessStageTransition 0xA72A0),
 * fed DOA2U's rule through the shared tier core (d2s_tiers.c, D2STiers):
 * GetNextTransitionID 0x1441B0's Safari case, the stair TransitionID 1,
 * fall damage 20 / 30 (FUN_00101EC0), the west landing points
 * (Safari_SelectFallLandingPoint 0x245DF0).
 *
 * Spaces: DOA2U's fighter space is DOA3's world (the identity); the stage's
 * objects are drawn through s_stage (the world, then y + 1: DOA2U's
 * 0xE45CC0). */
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
#include "safari.h"

uint32_t xbox_HeapAllocHigh(uint32_t size, uint32_t alignment);

#define TAG "[SAFARI]"

/* ── DOA3 ──────────────────────────────────────────────────────────────── */
#define A_STAGE_BANK_INDEX D2S_VA(0xC59865u)   /* StageBankIndex: the slot being drawn */
#define A_SLOT_FILES       D2S_VA(0x5A0D70u)   /* per slot {xpr, dat, ?} */
#define A_WORLD_MATRIX     D2S_VA(0x5964B0u)
#define A_PHASE            D2S_VA(0x596A37u)   /* 1 fight, 2 KO, 3 the replay, then the end */
#define A_SPLAT_ROW10      D2S_VA(0x2D3C98u)   /* g_awWallSplatMoves row 10 (a prop's): 4 u16 */
#define A_WALL_THROW       D2S_VA(0x9B2898u)   /* byte a fighter: the wall-throw splat trigger */
#define A_PAUSED           D2S_VA(0x5A27A0u)   /* 1 in the pause */
#define A_GAME_MODE        D2S_VA(0x5A2858u)   /* 0 attract, 1 menus (the Stage Select reel), 2+ modes */
#define A_RS_STENCIL       D2S_VA(0x1EB164u)   /* D3D__RenderState[STENCILENABLE] */
#define A_LIST_END         D2S_VA(0xB58A78u)   /* the frame's last render list's end */
#define A_RINGS            D2S_VA(0x9BB908u)   /* DOA3's water module: 12 bone-height rings, 0xF8 each */
#define A_FALL_THROW_REQ   0xA96A0u    /* CheckStageFallThrowRequirement (cdecl fighter, kind) */
#define P_IN_FALL          0x50u       /* Player +0x50: InStageFall */
#define A_TIER_DONE        D2S_VA(0xC59862u)   /* a transition ran this round */
#define A_GROUND_REF_Y     D2S_VA(0x9B80ECu)   /* the ground's reference y */
#define P_MOVE             0x2Eu
#define P_STATE            0x33u       /* 0xA thrown, 0xB held */

/* ── DOA2.xbe ──────────────────────────────────────────────────────────── */
#define X_LIST_A0       0x78A428u   /* 36 u16: area 0's opaque objects */
#define X_LIST_A12      0x78A470u   /* 7: areas 1 / 2 */
#define X_LIST_A12_F    0x78A480u   /* 2: while fade 4 < 1 */
#define X_LIST_A12_G    0x78A484u   /* 1: else while fade 14 < 1 */
#define X_LIST_A3       0x78A488u   /* 11: area 3 */
#define X_LIST_A3_F     0x78A4A0u   /* 3: while fade 11 < 1 */
#define X_VIS_A0        0x78A4A8u   /* 6 DrawObjectIfVisible (detail) */
#define X_VIS_A0_LO     0x78A4B4u   /* 3 (over DOA2U's draw budget) */
#define X_VIS_A12       0x78A4BCu   /* 2 */
#define X_VIS_A3        0x78A4C0u   /* 2 */
#define X_CUT_A0        0x78A4C4u   /* 12 cutouts (0x288C00, 0x702): area 0 */
#define X_CUT_ALL       0x78A4DCu   /* 12: the others and the flyby */
#define X_FLARE_ELEMS   0x78A508u   /* the lens flare's 14 elements, 0x18 each */
#define X_REFL_A12      0x78D1A0u   /* 3 u16: the reflection's objects, areas 1 / 2 */
#define X_REFL_A3       0x78D1A8u   /* 1 u16: area 3 */
#define X_SHIMMER_ITEM  0x78D1B0u   /* g_abSafariShimmerItem */
#define X_SHIMMER_PARAMS 0x78D1F0u
#define X_DROP_PTS      0x78D210u   /* the droplets' point sprite params */
#define X_SPLASH_BONES  0x78D22Cu   /* 6 bytes: the splash bone lines (as DOA3's ring bones) */
#define X_DROP_OBJS     0x78D23Cu   /* 2 u16: droplet billboards by type */
#define X_DROP_TEX      0x78D240u   /* 2 u16: droplet point textures by type */
#define X_FADES         0x78D248u   /* 35 x {s16 occluder, -, float alpha, float min, s8 area, u8 mode, u8 clear, -} */
#define X_FADE_A0       0x78D478u   /* {s16 object, s16 fade}: area 0, 4 */
#define X_FADE_A0_CUT   0x78D488u   /* 2 cutouts */
#define X_FADE_A12      0x78D490u   /* 20 */
#define X_FADE_A12_CUT  0x78D4E0u   /* 2 */
#define X_FADE_A3       0x78D4E8u   /* 20 */
#define X_PROP0         0x78D678u   /* prop 0's collider: {x, y, z, -, rx, h, rz, type, -, axis x, y, z, -} */
#define X_PROP_C14      0x78D6BCu   /* props 1 / 2: {rx, h, rz}, 0x34 apart */
#define X_DEB_OBJS      0x78D538u   /* the broken branches: 5 u16 objects by type */
#define X_DEB_FROM      0x78D56Cu   /* 3 {x, y, z, w}: where they fall from, by the faller's place */
#define X_DEB_TO        0x78D59Cu
#define X_DEB_SE        0x78D5CCu   /* 7 u32: their splashes' records */
#define X_LANDING       0x78D720u   /* g_flSafariFallLandingPoints: 10 {x, y, z, w} */
#define X_SUNS          0x78D7C0u   /* the flare's sun (2800, 1473, -2754) */
#define X_WATER_H_FN    0x240C10u   /* Safari's water height callback: fld [imm32]; ret */
#define X_WATER_DECL    0x7AF0D8u   /* 0x278720's water shader (as Yozakura's) */
#define X_WATER_PROG    0x7AF0F0u

#define N_FADES   35
#define N_BB      300
#define N_DROP    200
#define SIM_MAX   2048
#define REFL_LIST_SIZE 0xC0000u      /* the herds: up to ~300 parts */
#define REFL_OBJ_ROOM  0x400u
#define BB_DRAW_MAX    240u         /* DOA3's last list holds ~760 objects: a frame's billboards at most */

static const void *xa(uint32_t va, uint32_t n) { return doa2u_xbe_at(va, n); }
static uint16_t xu16(uint32_t va) { const uint8_t *p = (const uint8_t *)xa(va, 2); return p ? (uint16_t)(p[0] | p[1] << 8) : 0xFFFFu; }
static uint8_t xu8(uint32_t va) { const uint8_t *p = (const uint8_t *)xa(va, 1); return p ? p[0] : 0; }
static uint32_t xu32(uint32_t va) { return doa2u_xbe_u32(va); }
static float xf(uint32_t va) { return doa2u_xbe_f32(va); }

/* ── state ─────────────────────────────────────────────────────────────── */
static int s_ready;
static int s_area;               /* SubStageID this frame */
static int s_flyby;              /* DAT_00E45D04: the Stage Select reel draws every area */
static int s_live;
static D2SMat s_stage;           /* 0xE45CC0 */
static D2SMat s_bb;              /* the camera billboard (yaw, -pitch) */
static float s_plane;            /* the water plane, -2.52 (Safari's water height callback's constant) */
static unsigned s_frames;        /* DAT_00E45DC0: frames since Init */
static float s_scroll;           /* DAT_00E45C88: the river's texture counter */
static uint32_t s_wcb_h;         /* the water height callback (guest) */
static uint32_t s_pts_buf;       /* guest: point sprites (2000 x 16 bytes) */
static D2SFxList s_list1, s_list5;   /* extra effect slots 1 / 5: drawn after the fighters (sf_late) */
static int s_drawn;              /* sf_draw ran this frame */

/* ── matrices, draws ───────────────────────────────────────────────────── */
static void mmul(const D2SMat *a, const D2SMat *b, D2SMat *o)   /* o = a * b (row vectors: a first) */
{
    D2SMat t;
    int i, j;
    for (i = 0; i < 4; i++)
        for (j = 0; j < 4; j++)
            t.m[i * 4 + j] = a->m[i * 4] * b->m[j] + a->m[i * 4 + 1] * b->m[4 + j] + a->m[i * 4 + 2] * b->m[8 + j] + a->m[i * 4 + 3] * b->m[12 + j];
    *o = t;
}
static void w_rh(const D2SMat *m) { mmul(m, &d2s_w, &d2s_w); }   /* MultiplyWorkMatrixRH 0x285240 */
static void m_ident(D2SMat *m) { memset(m, 0, sizeof *m); m->m[0] = m->m[5] = m->m[10] = m->m[15] = 1.0f; }
static void at_stage(void) { d2s_w = s_stage; }
static float sin16(int32_t a) { return d2s_fx_sin16(a); }
static float cos16(int32_t a) { return d2s_fx_cos16(a); }
static unsigned rnd(void) { return d2s_fx_rand(); }
static float rndf(void) { return (float)(int)rnd() * 3.0517578e-05f; }
static float v3len(const float *v) { return sqrtf(v[0] * v[0] + v[1] * v[1] + v[2] * v[2]); }

/* DOA2U's four calls, by where its routing (0x7B0288) puts a blended part:
 * put: DrawOpaqueObject (queued behind the solid stage), or below 1
 * DrawObjectEx(.., 0x400, a); put_now: DrawObjectEx(.., 0x700, a) and the
 * cutouts 0x288C00(.., 0x702), drawn there and then: the far ground must be
 * down before the near ground's soft edges (2026-12-24: queued too, they
 * blended over the black background); put_seen: DrawObjectIfVisible, all of
 * it in the last list. */
static void put_now(uint32_t id, float a) { if (id != 0xFFFFu && a > 0.0f) d2s_draw_ex(id, 0x700, a); }
static void put_seen(uint32_t va, int n);
static void put(uint32_t id, float a)
{
    if (id == 0xFFFFu || a <= 0.0f) return;
    if (a >= 1.0f) d2s_draw_opaque(id); else d2s_draw_alpha(id, a);
}
static void put_list(uint32_t va, int n)
{
    int i;
    for (i = 0; i < n; i++) put(xu16(va + (uint32_t)i * 2u), 1.0f);
}
static void put_now_list(uint32_t va, int n)
{
    int i;
    for (i = 0; i < n; i++) put_now(xu16(va + (uint32_t)i * 2u), 1.0f);
}
static void put_seen(uint32_t va, int n)
{
    int i;
    for (i = 0; i < n; i++) { uint32_t id = xu16(va + (uint32_t)i * 2u); if (id != 0xFFFFu) d2s_draw_alpha(id, 1.0f); }
}
/* SetFighterStencilMask(0 / 1) */
static uint32_t s_stencil_saved;
static void stencil_off(void) { s_stencil_saved = MEM32(A_RS_STENCIL); d2s_set_stencil_enable(0); }
static void stencil_back(void) { d2s_set_stencil_enable(s_stencil_saved); }

static void lights_base(void)
{
    const D2SStageTables *t = d2s_tables(D2S_SAFARI);
    if (t) d2s_apply_lights(t->lights, 0);
}
static void fog_stage(void)
{
    const D2SStageTables *t = d2s_tables(D2S_SAFARI);
    if (t) d2s_apply_fog(t->fog);
}
static int flyby(void) { return MEM8(A_GAME_MODE) == 1; }
static int floor2u(float x, float z) { return doa2u_stage_floor_type(D2S_SAFARI, s_area, x, z); }
static int wet(int t) { return t == 5 || t == 6 || t == 9; }

/* the fighters' bone lines (DOA2U g_abFighterBoneLines {now, previous}):
 * DOA3's bones now and a frame before (as d2s_fx_emitter.c) */
#define N_LINES 15
static float s_bnow[2][N_LINES][3], s_bprev[2][N_LINES][3];
static int s_bones_ok;
static void bones_step(void)
{
    int f, j;
    for (f = 0; f < 2; f++)
        for (j = 0; j < N_LINES; j++) { memcpy(s_bprev[f][j], s_bnow[f][j], 12); d2s_bone_pos(f, j, s_bnow[f][j]); }
    if (!s_bones_ok) { memcpy(s_bprev, s_bnow, sizeof s_bnow); s_bones_ok = 1; }
}

/* ── areas and falls (D2STiers) ────────────────────────────────────────── */
/* DOA3's CheckStageFallThrowRequirement 0xA96A0 kind 1 (no side effects):
 * fighter f in one of DOA3's stage-fall throws, DOA3's equivalent of
 * DOA2U's FUN_0010BA60 */
static int in_fall_throw(int f) { return d2s_fall_throw(f); }
/* GetNextTransitionID 0x1441B0, Safari's case: from the outcrop, the east
 * (x > 5) is TransitionID 1 onto the path (area 1), the west 3 into the
 * river west (area 3) unless a stage-fall throw is on (then 1, as DOA2U);
 * from any other area 2 (area 2: from the path's foot into the river east) */
static int sf_next_area(int f, float x, float z, int area, int *tid)
{
    (void)f; (void)z;
    if (area == 0) {
        if (x <= 5.0f && !in_fall_throw(0) && !in_fall_throw(1)) { *tid = 3; return 3; }
        *tid = 1;
        return 1;
    }
    *tid = 2;
    return 2;
}
/* Safari_SelectFallLandingPoint 0x245DF0 (TransitionID 3 only): the nearest
 * of the 10 points 0x78D720 by (x, z); past z 5.5 the last. DOA2U's mode 2
 * (the target only) */
static int sf_landing(int f, float *wp, float *xyz)
{
    float px, pz, best = 100000.0f;
    int i, k = 0;
    (void)wp;
    if (d2s_tid(D2S_SAFARI) != 3 || f < 0 || f > 1) return 0;
    px = MEMF(D2S_PLAYERS + (uint32_t)f * 0x68u + 4u);
    pz = MEMF(D2S_PLAYERS + (uint32_t)f * 0x68u + 0xCu);
    if (5.5f < pz) k = 9;
    else
        for (i = 0; i < 10; i++) {
            float dx = xf(X_LANDING + (uint32_t)i * 16u) - px, dz = xf(X_LANDING + (uint32_t)i * 16u + 8u) - pz, d = sqrtf(dx * dx + dz * dz);
            if (d < best) { best = d; k = i; }
        }
    xyz[0] = xf(X_LANDING + (uint32_t)k * 16u);
    xyz[1] = xf(X_LANDING + (uint32_t)k * 16u + 4u);
    xyz[2] = xf(X_LANDING + (uint32_t)k * 16u + 8u);
    return 2;
}
/* FUN_00101EC0: TransitionID 1 20 (DOA3's default), 2 / 3 30;
 * IsStairTransition 0x101D60: TransitionID 1 */
static D2STiers s_tiers;
static void tiers_init(void)
{
    memset(&s_tiers, 0, sizeof s_tiers);
    s_tiers.next_area = sf_next_area;
    s_tiers.fall_damage[2] = 30;
    s_tiers.fall_damage[3] = 30;
    s_tiers.stair_tids = 1u << 1;
    s_tiers.landing = sf_landing;
}

/* ── props (0x78D668: StageProps_Count3, Safari_GetPropCollider 0x24A8F0,
 * Safari_IsPropDisabled 0x245180, Safari_OnPropImpact 0x245290) ────────────
 * Prop 0: the post in the river east, an upright cylinder; props 1 / 2: the
 * two animals in the water of area 3 (DAT_00E45C14), ovals turned with them
 * (D2SProps.yaw), wider and higher unless a fighter is being thrown into a
 * wall or a prop (0x245DA0); disabled when they are away (NaN or beyond
 * 30). */
/* DOA2U 0x245DA0, a fighter: in the splat of a prop (row 10) or thrown
 * toward a wall */
static int in_row10(int f)
{
    uint16_t mv = MEM16(D2S_PLAYERS + (uint32_t)f * 0x68u + P_MOVE);
    int i;
    for (i = 0; i < 4; i++) if (MEM16(A_SPLAT_ROW10 + (uint32_t)i * 2u) == mv) return 1;
    return 0;
}
static int into_wall(void)
{
    int f;
    for (f = 0; f < 2; f++) if (in_row10(f) || MEM8(A_WALL_THROW + (uint32_t)f)) return 1;
    return 0;
}
static int s_ev, s_ev_count, s_ev_f = 0xFF, s_ev_prop;
static int s_ev_splat_f = 0xFF, s_ev_dusted;   /* the running event is this fighter's splat's; its dust is out */
static void handle_event(int f, int from_prop);
static int sf_prop_count(void) { return d2s_current() == D2S_SAFARI && s_ready ? 3 : -1; }
static int sf_prop_collider(unsigned i, uint32_t out)
{
    float x, z;
    uint32_t yaw;
    if (i == 1 || i == 2) {
        uint32_t e = X_PROP_C14 + (i - 1u) * 0x34u;
        int wall = into_wall(), k;
        if (!sfa_prop((int)i - 1, &x, &z, &yaw)) return 0;
        MEMF(out + 0x00) = x;
        MEMF(out + 0x04) = d2s_ground_height(x, z);
        MEMF(out + 0x08) = z;
        MEMF(out + 0x10) = xf(e) + (wall ? 0.0f : 0.1f);
        MEMF(out + 0x14) = wall ? 1.0f : xf(e + 4u);
        MEMF(out + 0x18) = xf(e + 8u) + (wall ? 0.0f : 0.35f);
        for (k = 0; k < 3; k++) MEMF(out + 0x20u + (uint32_t)k * 4u) = xf(e + 0x14u + (uint32_t)k * 4u);
        return 1;
    }
    if (i != 0 || !xa(X_PROP0, 0x34)) return 0;
    x = xf(X_PROP0); z = xf(X_PROP0 + 8u);
    MEMF(out + 0x00) = x;
    MEMF(out + 0x04) = d2s_ground_height(x, z);
    MEMF(out + 0x08) = z;
    MEMF(out + 0x10) = xf(X_PROP0 + 0x10u);
    MEMF(out + 0x14) = xf(X_PROP0 + 0x14u);
    MEMF(out + 0x18) = xf(X_PROP0 + 0x18u);
    MEMF(out + 0x20) = xf(X_PROP0 + 0x24u);   /* DOA2U's out +0x20..0x28 (0x78D69C) */
    MEMF(out + 0x24) = xf(X_PROP0 + 0x28u);
    MEMF(out + 0x28) = xf(X_PROP0 + 0x2Cu);
    return 1;
}
static int sf_prop_disabled(unsigned i)
{
    float x, z;
    uint32_t yaw;
    return i == 0 ? 0 : !sfa_prop((int)i - 1, &x, &z, &yaw);
}
static uint32_t sf_prop_yaw(unsigned i)
{
    float x, z;
    uint32_t yaw = 0;
    return i != 0 && sfa_prop((int)i - 1, &x, &z, &yaw) ? yaw : 0u;
}
static void sf_prop_impact(unsigned i, unsigned f)
{
    s_ev_prop = (int)i;   /* _DAT_00E45C6C, kept until the next prop hit */
    /* DOA2U runs the impact (UpdateWallAndFallingInteractions) before the
     * wall splat's event, which then finds the countdown running. Here the
     * splat's edge can come first: the impact takes that contact's event over */
    if (i <= 2) {
        int again = s_ev_splat_f == (int)f && s_ev_count >= 0xA;
        if (again) { s_ev_count = 0; s_ev_dusted = s_ev; }
        handle_event((int)f, 1);
        s_ev_splat_f = 0xFF; s_ev_dusted = 0;
    }
    if (d2s_test()) { fprintf(stderr, TAG " prop %u hit (fighter %u)\n", i, f); fflush(stderr); }
}
/* StartWallSplatReactions 0x107550 calls CallPropOnImpact on Safari for any
 * prop: each takes Lost World's prop reaction */
const D2SProps sf_props = { sf_prop_count, sf_prop_collider, sf_prop_disabled, sf_prop_impact, 7u, sf_prop_yaw };

/* ── stage events (Safari_HandleStageEvent 0x242030, the countdown of
 * Safari_ApplyStageEventToActors 0x250FC0) ──────────────────────────────
 * A wall splat (or a prop hit) picks event 1-0x10 by area and the
 * fighter's place (DAT_00E45DC8, countdown DAT_00E45DC4 = 0xC); events 1-4
 * also burst dust at the fighter (0x26E850), now and at 9. The 16 handlers
 * are sfa_react (safari_actors.c), run before each step, in replays too. */
static void ev_dust(int f) { if (s_ev != s_ev_dusted) d2s_fx_emit_at_fighter(f); }
static void handle_event(int f, int from_prop)
{
    float p[3];
    int area = d2s_area(D2S_SAFARI);
    if (f < 0 || f > 1 || s_ev_count != 0) return;
    if (!from_prop && MEM8(D2S_PLAYERS + (uint32_t)f * 0x68u + 0x40u) != 1) return;   /* WallSplatState 1 */
    d2s_bone_pos(f, 0, p);   /* BoneWorldPositions[f][0] */
    if (area == 0) {
        s_ev_count = 0xC;
        if (p[2] < 0.0f) { s_ev_f = f; s_ev = -0.5f <= p[0] ? 6 : 5; return; }
        s_ev = 7;
    } else if (area == 2) {
        s_ev_count = 0xC;
        s_ev_f = f;
        if (p[2] < -10.0f) { s_ev = 1; ev_dust(f); }
        else if (p[2] < 5.0f) { s_ev = 3; ev_dust(f); }
        else if (p[2] < 15.0f) s_ev = 0xE;
        else s_ev = 15.0f <= p[0] ? 0xD : 8;
    } else if (area == 3) {
        s_ev_count = 0xC;
        s_ev_f = f;
        if (p[2] < -9.0f) { s_ev = 2; ev_dust(f); }
        else if (p[0] < -21.0f) {
            if (p[2] < 2.7f) { s_ev = 4; ev_dust(f); }
            else s_ev = 6.3f <= p[2] ? (8.8f <= p[2] ? 0xB : 9) : 10;
        } else if (10.0f <= p[2]) s_ev = 0xC;
        else if (s_ev_prop == 1) s_ev = 0xF;
        else if (s_ev_prop == 2) s_ev = 0x10;
    }
    if (d2s_test()) { fprintf(stderr, TAG " stage event %d (fighter %d, area %d)\n", s_ev, f, area); fflush(stderr); }
}
void sf_event(int f, int kind, int wall2u)
{
    (void)wall2u;
    if (!s_ready || d2s_current() != D2S_SAFARI) return;
    if (kind == D2S_EV_SPLAT && s_ev_count == 0) { handle_event(f, 0); s_ev_splat_f = f; }
}
static void events_step(void)
{
    sfa_react(s_ev, s_ev_count, s_ev_f);
    if (--s_ev_count == 0) s_ev = 0;
}

/* ── sounds (Safari_ProcessStageSEs 0x240C20; the animals' are sfa_sounds) ─────────────────────────────
 * DOA2U's stage SE records (the core's interpreter runs them): the four
 * ambience records start on the first frame; an event's records restart
 * (0xB left) and play (10 left); a fall plays at the faller's hips.
 * DOA2U leaves some fighters out of the fall throws' sounds (by FighterId:
 * those whose throws carry their own); DOA3's throws are not theirs, so here
 * every stage-fall throw has them. Bass's 0x17A (his DOA2U move 0x177 over
 * the river) has no DOA3 move to follow. */
static uint32_t s_fall_se[2];   /* DAT_00E45C58 */
static void fall_ses(int f)
{
    int fall = d2s_tumbling(f) != 0, thrown = in_fall_throw(f);   /* 0x10BB40, 0x10BA60 */
    float p[3], b[3];
    if (!fall && !thrown) return;
    d2s_bone_pos(f, 0, p);
    if (s_area == 1) {
        if (fall && !thrown) {
            if (s_fall_se[f] != 0x172u) d2s_se_trigger(0x172, p); else d2s_se_move(0x172, p);
            s_fall_se[f] = 0x172u;
        }
        d2s_bone_pos(f, 9, b);
        if (thrown && b[1] < 1.0f) {
            if (s_fall_se[f] != 0x171u) { d2s_se_trigger(0x172, p); d2s_se_trigger(0x171, p); }
            else { d2s_se_move(0x172, p); d2s_se_move(0x171, p); }
            s_fall_se[f] = 0x171u;
        }
    } else {
        if (thrown && !fall) {   /* the thrower's */
            uint8_t st = MEM8(D2S_PLAYERS + (uint32_t)f * 0x68u + P_STATE);
            if (st == 0xAu || st == 0xBu) return;
        }
        if (s_fall_se[f] != 0x170u) d2s_se_trigger(0x170, p); else d2s_se_move(0x170, p);
        s_fall_se[f] = 0x170u;
    }
}
static void ses_frame(void)
{
    static const uint16_t ev_rec[8] = { 0x155, 0x156, 0x157, 0x158, 0x163, 0x167, 0x165, 0x169 };
    if (s_ev >= 1 && s_ev <= 4) {
        if (s_ev_count == 0xB) d2s_se_restart(ev_rec[s_ev - 1]);
        if (s_ev_count == 10) d2s_se_trigger(ev_rec[s_ev - 1], NULL);
    } else if (s_ev >= 5 && s_ev <= 8 && s_ev_count == 0xB) d2s_se_trigger(ev_rec[s_ev - 1], NULL);
    if (s_area == 0) s_fall_se[0] = s_fall_se[1] = 0;
    else if (s_area == 1 || s_area == 2) { fall_ses(0); fall_ses(1); }
    if (s_frames == 1) { d2s_se_trigger(0x151, NULL); d2s_se_trigger(0x152, NULL); d2s_se_trigger(0x153, NULL); d2s_se_trigger(0x154, NULL); }
    sfa_sounds(s_ev, s_ev_count);
}

/* ── occlusion fades (Safari_ProcessOcclusionFades 0x249EA0; PVX occluders
 * in dat section 8) ─────────────────────────────────────────────────── */
typedef struct { int16_t occ; int8_t area; uint8_t mode, clear; float a, min; } Fade;
static Fade s_fade[N_FADES];
static void fades_load(void)
{
    int i;
    for (i = 0; i < N_FADES; i++) {
        uint32_t e = X_FADES + (uint32_t)i * 16u;
        s_fade[i].occ = (int16_t)xu16(e);
        s_fade[i].min = xf(e + 8u);
        s_fade[i].area = (int8_t)xu8(e + 0xCu);
        s_fade[i].mode = xu8(e + 0xDu);
        s_fade[i].a = 1.0f;
    }
}
static float fade_a(int i) { return i >= 0 && i < N_FADES ? s_fade[i].a : 1.0f; }
/* FUN_00243310: the bone of {0, 3, 9, 6, 12, 5, 11} nearest the eye over
 * a floor below 15 */
static int pick_bone(int f)
{
    static const int k[7] = { 0, 3, 9, 6, 12, 5, 11 };
    float best = 1e7f, p[3];
    int i, r = 0;
    for (i = 0; i < 7; i++) {
        float dx, dy, dz, d;
        d2s_bone_pos(f, k[i], p);
        dx = d2s_eye[0] - p[0]; dy = d2s_eye[1] - p[1]; dz = d2s_eye[2] - p[2];
        d = dx * dx + dy * dy + dz * dz;
        if (d < best && floor2u(p[0], p[2]) < 15) { best = d; r = i; }
    }
    return k[r];
}
/* DOA2U's camera state 0x1B (the fall's shots) */
static int fall_camera(void)
{
    if (!d2s_replay()) return d2s_fall_shot();
    return MEM8(A_TIER_DONE) != 0 && (MEM8(D2S_PLAYERS + P_IN_FALL) || MEM8(D2S_PLAYERS + 0x68u + P_IN_FALL));
}
static void fades_update(void)
{
    uint32_t sec = d2s_fx_dat_section(8), n;
    float step = d2s_camera_cut() ? 1.0f : 0.1f, fp[2][3];
    int use[2], f, i, fall = fall_camera();
    if (!sec) return;
    n = MEM32(sec + 0x10u);
    for (f = 0; f < 2; f++) {
        use[f] = d2s_fighter_shown(f);
        if (use[f]) d2s_bone_pos(f, pick_bone(f), fp[f]);
        else { fp[f][0] = 0.0f; fp[f][1] = 1.0f; fp[f][2] = 0.0f; }
        if (fall) {   /* a fighter stunned, thrown or lying hides nothing during a fall */
            uint8_t st = MEM8(D2S_PLAYERS + (uint32_t)f * 0x68u + P_STATE);
            if (st == 9u || st == 0xAu || st == 0xCu) use[f] = 0;
        }
    }
    for (i = 0; i < N_FADES; i++) {
        Fade *e = &s_fade[i];
        float a;
        e->clear = 1;
        /* mode 1 fades in a fall only, 2 never in one, 3 only while the eye
         * (0x87D488) is not above 1.4 */
        if (fall ? e->mode == 2 || (e->mode == 3 && d2s_eye[1] > 1.4f) : e->mode == 1) { e->a = 1.0f; continue; }
        if (!(e->area < 0 || e->area == s_area) || e->occ < 0 || (uint32_t)e->occ >= n) { e->a = 1.0f; continue; }
        e->clear = (uint8_t)d2s_occluder_clear(sec + MEM32(sec + 0x14u + (uint32_t)e->occ * 4u), &s_stage, fp, use);
        a = e->a + (e->clear ? step : -step);
        if (a > 1.0f) a = 1.0f;
        else if (a < (fall && e->mode == 4 ? 0.0f : e->min)) a = fall && e->mode == 4 ? 0.0f : e->min;
        e->a = a;
    }
}
/* 0x243400: the fade-driven objects by area ({s16 object, s16 fade}) */
static void fade_pairs(uint32_t va, int n, int cut)
{
    int i;
    for (i = 0; i < n; i++) {
        uint32_t id = xu16(va + (uint32_t)i * 4u);
        int fi = (int16_t)xu16(va + (uint32_t)i * 4u + 2u);
        float a = fi < 0 ? 1.0f : fade_a(fi);
        if (cut) put_now(id, a >= 1.0f ? 1.0f : a); else put(id, a >= 1.0f ? 1.0f : a);
    }
}
static void fade_draws(void)
{
    stencil_off();
    at_stage();
    if (!s_flyby) {
        if (s_area == 0) { fade_pairs(X_FADE_A0, 4, 0); fade_pairs(X_FADE_A0_CUT, 2, 1); }
        else if (s_area < 3) {
            float f4 = fade_a(4), f14 = fade_a(14), f15 = fade_a(15), f12 = fade_a(12);
            fade_pairs(X_FADE_A12, 20, 0);
            put(0x12D, f14 * f4); put(0x12F, f14 * f4);
            put(0x129, f15 * f14);
            put(0x141, f12 * f14 * f4);
            put(0x140, f14 * f4);
            fade_pairs(X_FADE_A12_CUT, 2, 1);
        } else fade_pairs(X_FADE_A3, 20, 0);
    } else {
        int i;
        for (i = 0; i < 4; i++) put(xu16(X_FADE_A0 + (uint32_t)i * 4u), 1.0f);
        for (i = 0; i < 2; i++) put_now(xu16(X_FADE_A0_CUT + (uint32_t)i * 4u), 1.0f);
    }
    stencil_back();
}

/* ── the river's texture (Safari_DrawScrollingWater 0x23FB00) ─────────────
 * DOA2U moves texture coordinates with D3DTS_TEXTURE0 per draw (m32 =
 * counter * -0.0001 / -0.0002); DOA3's lists cannot, so the vertices' v
 * moves (d2s_fx_uv_scroll by the change, as Island's). */
#define N_VOFF 0x200
static float s_voff[N_VOFF];
static void set_voff(uint32_t id, float v)
{
    if (id >= N_VOFF || v == s_voff[id]) return;
    d2s_fx_uv_scroll(d2s_obj_at(id), 0.0f, v - s_voff[id]);
    s_voff[id] = v;
}
static void scroll_draw(void)
{
    set_voff(0x13B, fmodf(s_scroll * -0.0001f, 1.0f));
    set_voff(0x13C, fmodf(s_scroll * -0.0002f, 1.0f));
    at_stage();
    put_now(0x13B, 1.0f);
    put_now(0x13C, 1.0f);
}

/* ── the river's surfaces (Safari_CreateSurfaceSims 0x248960, the shared
 * GenerateSurfaceSimNoise 0x277F60 / ProcessSurfaceSimWaves 0x278000 /
 * WriteSurfaceSimNormals 0x2784E0 / FindSurfaceSimNode 0x278540 / the
 * fighters' push 0x279950) ────────────────────────────────────────────────
 * Two hexagonal height grids, one node a vertex of the water objects 0x14B
 * (areas 0-2) and 0x14C (area 3): dat sections 4-7 / 9-12 {count; the
 * lookup grid (z0, dz, rows, each row's offset: x0, dx, count, node each);
 * cells (u16 6 neighbours, 0 none; +0xC the offset of a list of vertex
 * offsets); the lists}. The parameters (Safari_ProcessSurfaceSimNoise
 * 0x240390 -> 0xE45D78): size 0.4, damping 0.995, coupling 0.01, pull
 * -0.00005, push 0.25, plane -2.52. */
typedef struct {
    uint32_t dat, grid, grid_n;
    int n, ok;
    float h[SIM_MAX], v[SIM_MAX], nrm[SIM_MAX][3];
    uint16_t nbr[SIM_MAX][6];
    uint32_t voff[SIM_MAX];
} Sim;
static Sim s_sim[2];
static const float k_sim_size = 0.4f, k_sim_damp = 0.995f, k_sim_couple = 0.01f, k_sim_pull = -0.00005f, k_sim_push = 0.25f;
static void sim_noise(Sim *s)
{
    int i;
    for (i = 1; i < s->n; i++) { s->h[i] = (rndf() * 2.0f - 1.0f) * 0.01f; s->v[i] = 0.0f; }
}
static int sim_setup(int k)
{
    Sim *s = &s_sim[k];
    uint32_t dat = d2s_fx_dat(), b = 4u + 5u * (uint32_t)k, cnt, look, cells, vl, i, j;
    if (dat == s->dat) return s->ok;
    s->dat = dat; s->ok = 0; s->n = 0;
    cnt = d2s_fx_dat_section(b); look = d2s_fx_dat_section(b + 1u); cells = d2s_fx_dat_section(b + 2u); vl = d2s_fx_dat_section(b + 3u);
    if (!cnt || !look || !cells || !vl || cells <= look) goto bad;
    s->n = (int)MEM32(cnt);
    if (s->n < 2 || s->n > SIM_MAX) goto bad;
    for (i = 0; i < (uint32_t)s->n; i++) {
        uint32_t c = cells + i * 16u, o = MEM32(c + 12u);
        for (j = 0; j < 6; j++) {
            s->nbr[i][j] = MEM16(c + 2u * j);
            if (s->nbr[i][j] >= (uint32_t)s->n) goto bad;
        }
        if (o > 0x100000u) goto bad;
        s->voff[i] = MEM32(vl + o);
    }
    s->grid = look; s->grid_n = cells - look;
    s->ok = 1;
    sim_noise(s);
    if (d2s_test()) { fprintf(stderr, TAG " river surface %d: %d nodes\n", k, s->n - 1); fflush(stderr); }
    return 1;
bad:
    fprintf(stderr, TAG " river surface %d: dat %08X not as expected (%d nodes), it stays still\n", k, dat, s->n);
    fflush(stderr);
    s->n = 0;
    return 0;
}
/* 0x278540: the entry of a (start, step, count, entries...) line nearest v */
static int sim_pick(uint32_t line, float v, uint32_t *out)
{
    float v0 = d2s_u2f(MEM32(line)), d = d2s_u2f(MEM32(line + 4)), t, f;
    uint32_t cnt = MEM32(line + 8);
    int i;
    if (!cnt || !(d > 0.0f) || !(v0 - d * 0.5f < v) || !(v < (float)cnt * d + v0 + d * 0.5f)) return 0;
    t = (v - v0) / d;
    f = floorf(t);
    i = (int)f + (t - f >= 0.5f);
    if (i > (int)cnt - 1) i = (int)cnt - 1;
    if (i < 0) i = 0;
    *out = line + 12u + 4u * (uint32_t)i;
    return 1;
}
static int sim_lookup(const Sim *s, float x, float z)
{
    uint32_t g = s->grid, e, row, end = s->grid + s->grid_n, n;
    if (s->grid_n < 12 || !sim_pick(g, z, &e) || e + 4 > end) return -1;
    row = g + MEM32(e);
    if (row < g || row + 12 > end || !sim_pick(row, x, &e) || e + 4 > end) return -1;
    n = MEM32(e);
    return n < (uint32_t)s->n ? (int)n : -1;
}
static void sim_drop(Sim *s, float x, float z, float depth)
{
    int k = sim_lookup(s, x, z);
    if (k >= 0) s->h[k] = depth;
}
/* 0x279950: a fighter's bone line crossing the plane pushes the node under it */
static void sim_push(Sim *s)
{
    int f, j;
    for (f = 0; f < 2; f++) {
        if (!d2s_fighter_shown(f)) continue;
        for (j = 0; j < N_LINES; j++) {
            const float *a = s_bnow[f][j], *b = s_bprev[f][j];
            float dx = a[0] - b[0], dy = a[1] - b[1], dz = a[2] - b[2];
            int k;
            if (s_plane <= a[1]) {
                if (b[1] < s_plane && (k = sim_lookup(s, a[0], a[2])) >= 0) { s->h[k] += k_sim_push; break; }
            } else if (b[1] <= s_plane) {
                if (0.01f < sqrtf(dx * dx + dy * dy + dz * dz) && (k = sim_lookup(s, a[0], a[2])) >= 0) s->h[k] -= k_sim_push * 0.1f;
            } else if ((k = sim_lookup(s, a[0], a[2])) >= 0) { s->h[k] -= k_sim_push; break; }
        }
    }
}
static void sim_tri(Sim *s, int i, int a, int b, float nx, float ny, float nz)
{
    int k, at[3];
    at[0] = i; at[1] = a; at[2] = b;
    for (k = 0; k < 3; k++) { s->nrm[at[k]][0] += nx; s->nrm[at[k]][1] += ny; s->nrm[at[k]][2] += nz; }
}
static void sim_waves(Sim *s)
{
    const float sz = k_sim_size, a = sz * 0.8660254f, b = sz * 0.5f, ny1 = b * a - a * sz * -0.5f, ny2 = b * 0.0f - a * sz;
    int n = s->n, i;
    if (!d2s_fighter_shown(0) && !d2s_fighter_shown(1) && (rnd() & 0x7F) == 0)
        s->h[(uint32_t)rnd() % (uint32_t)(n - 1) + 1] = -1.0f;   /* DOA2U: + 2 (one past its last node); kept in range */
    for (i = 1; i < n; i++) {
        const uint16_t *q = s->nbr[i];
        float sum = s->h[q[0]] + s->h[q[1]] + s->h[q[2]] + s->h[q[3]] + s->h[q[4]] + s->h[q[5]];
        s->v[i] = s->h[i] * k_sim_pull + (sum - s->h[i] * 6.0f) * k_sim_couple + k_sim_damp * s->v[i];
    }
    for (i = 1; i < n; i++) {
        s->h[i] += s->v[i];
        s->nrm[i][0] = 0.0f; s->nrm[i][1] = 1.0f; s->nrm[i][2] = 0.0f;
    }
    for (i = 1; i < n; i++) {
        const uint16_t *q = s->nbr[i];
        float d5, d;
        if (!q[5]) continue;
        d5 = s->h[q[5]] - s->h[i];
        if (q[4]) {
            d = s->h[q[4]] - s->h[i];
            sim_tri(s, i, q[4], q[5], a * d - d5 * a, ny1, d5 * sz * -0.5f - b * d);
        }
        if (q[3]) {
            d = s->h[q[3]] - s->h[i];
            sim_tri(s, i, q[5], q[3], d * a - d5 * 0.0f, ny2, d5 * sz - d * b);
        }
    }
}
/* 0x2784E0: into stream 0 of the water object (0x20 a vertex, normal at +0xC) */
static void sim_normals(const Sim *s, uint32_t id)
{
    uint32_t o = d2s_obj_at(id), vb = 0, nv, data;
    int i;
    if (!o || !(nv = d2s_fx_stream_vb(o, 0, &vb)) || !vb || nv > 0x10000u) return;
    data = MEM32(vb + 4u) & 0x03FFFFFFu;
    if (!data) return;
    for (i = 1; i < s->n; i++) {
        uint32_t v = s->voff[i];
        if (v % 0x20u || v / 0x20u >= nv) continue;
        memcpy((void *)XBOX_PTR(data + v + 0xCu), s->nrm[i], 12);
    }
}
/* Safari_ProcessSurfaceSimDrops 0x240450 / _Waves 0x240600 /
 * Safari_ApplySurfaceSimNormals 0x240690 (frames over 59.3 fps: every
 * frame here) */
static void sims_frame(void)
{
    int ok0 = sim_setup(0), ok1 = sim_setup(1);
    float depth = -0.02f;
    if (s_flyby) depth = -0.003f;   /* the reel's rate by its camera (FUN_00035EF0) is DOA2U's flyby camera's: one drop a frame */
    if (ok0) sim_drop(&s_sim[0], rndf() * 14.0f + 12.0f, rndf() * 14.549221f - 12.00666f, depth);
    if (ok1) sim_drop(&s_sim[1], rndf() * 14.800001f - 20.2f, rndf() * 19.74539f - 9.64949f, depth);
    if (ok0 && (s_area < 3 || s_flyby)) { sim_push(&s_sim[0]); sim_waves(&s_sim[0]); sim_normals(&s_sim[0], 0x14B); }
    if (ok1 && (s_area == 3 || s_flyby)) { sim_push(&s_sim[1]); sim_waves(&s_sim[1]); sim_normals(&s_sim[1], 0x14C); }
}

/* ── the river's reflection (0x248F20 -> the shared 0x278390 / 0x278720;
 * the rule for every 2U stage's reflections: d2s_mirror.c, guide 14) ─────
 * Its block: the scene 0x248B20, the plane -2.52, the clear alpha 0.8,
 * mode 0; area 0 both waters (0x14B, 0x14C), areas 1 / 2 0x14B, area 3
 * 0x14C; the fighters (flags) those in Safari_ProcessFighterWaterZones
 * 0x2408E0's zones (none in area 0). The target is 256 x 256
 * (Safari_CreateSurfaceSims: 0xE45B48). */
static D2SMirror s_mir;
static uint32_t s_refl_list, s_refl_vsh;
static int s_refl_ready = -1;
static int refl_setup(void)
{
    if (s_refl_ready >= 0) return s_refl_ready;
    s_refl_ready = 0;
    if (!s_mir.hdr || !s_refl_list) return 0;
    s_refl_vsh = d2s_vsh_create(X_WATER_DECL, 20u, X_WATER_PROG);
    if (d2s_test()) { fprintf(stderr, TAG " river reflection: target %08X, water shader %08X\n", s_mir.hdr, s_refl_vsh); fflush(stderr); }
    if (!s_refl_vsh) return 0;
    s_refl_ready = 1;
    return 1;
}
/* Safari_ProcessFighterWaterZones 0x2408E0: bit f, fighter f (or the eye)
 * over the water: areas 0-2 x > 12, z < 2.54256; area 3 x -20.2..-5.4, z
 * -9.64949..10.0959 */
static int in_zone(float x, float z)
{
    if (s_area < 3) return 12.0f < x && z < 2.54256f;
    return -20.2f < x && -9.64949f < z && x < -5.4f && z < 10.0959f;
}
static unsigned water_zones(void)
{
    unsigned r = 0;
    int eye = in_zone(d2s_eye[0], d2s_eye[2]);
    if (in_zone(MEMF(D2S_PLAYERS + 4u), MEMF(D2S_PLAYERS + 0xCu)) || eye) r |= 1u;
    if (in_zone(MEMF(D2S_PLAYERS + 0x68u + 4u), MEMF(D2S_PLAYERS + 0x68u + 0xCu)) || eye) r |= 2u;
    return r;
}
static void rput(uint32_t id)
{
    if (id == 0xFFFFu || MEM32(A_LIST_END) + REFL_OBJ_ROOM > s_refl_list + REFL_LIST_SIZE) return;
    d2s_w_apply();
    d2s_draw_object(d2s_obj_at(id), 1.0f);
}
static void rput_a(uint32_t id, float a)   /* the animals' parts */
{
    if (id == 0xFFFFu || MEM32(A_LIST_END) + REFL_OBJ_ROOM > s_refl_list + REFL_LIST_SIZE) return;
    d2s_w_apply();
    d2s_draw_object(d2s_obj_at(id), a > 1.0f ? 1.0f : a);
}
/* 0x248B20: the sky, the far scenery, the animals */
static void refl_scene(void)
{
    uint32_t saved_end = MEM32(A_LIST_END), end;
    int i;
    lights_base();
    d2s_set_blend(0x302, 0x303);
    MEM32(A_LIST_END) = s_refl_list;
    at_stage(); rput(0x169); rput(0x181);
    d2s_w_translate(0.0f, -500.0f, 30.0f); rput(0x16A);
    at_stage();
    if (s_area != 0) {
        if (s_area < 3) for (i = 0; i < 3; i++) rput(xu16(X_REFL_A12 + (uint32_t)i * 2u));
        else rput(xu16(X_REFL_A3));
    }
    sfa_reflect(s_plane, s_flyby ? s_frames : 0u, rput_a);
    end = MEM32(A_LIST_END);
    MEM32(A_LIST_END) = saved_end;
    if (end != s_refl_list) {
        PUSH32(esp, end);
        eax = s_refl_list;
        PUSH32(esp, 0); sub_00180730_gen();
        esp += 4;
    }
}
static void sf_fx1(void);
static void river_reflect(void)
{
    unsigned flags;
    D2SMat w;
    if (!d2s_objs || !refl_setup()) return;
    flags = s_area == 0 ? 0u : water_zones();
    d2s_mirror_begin(&s_mir, s_plane, (uint32_t)(int)(0.8f * 255.0f) << 24, D2S_MIRROR_WATER);
    if (s_mir.on) {
        refl_scene();
        if (flags) d2s_mirror_fighters(&s_mir, s_refl_list);   /* 0x5B9C0(f, 0x900): both (the core draws both) */
    }
    d2s_mirror_end(&s_mir);
    d2s_w = d2s_world; d2s_w_translate(0.0f, s_plane, 0.0f); w = d2s_w;
    if (s_area == 0 || s_area < 3) d2s_mirror_water(&s_mir, s_refl_vsh, d2s_obj_at(0x14B), &w);
    if (s_area == 0 || s_area == 3) d2s_mirror_water(&s_mir, s_refl_vsh, d2s_obj_at(0x14C), &w);
}

/* ── the water plants' surfaces (E10: 0x240AC0) ───────────────────────────
 * DOA2U's reflective water (d2s_rwater) on the river's own target: 0x146,
 * 0x147 lit from {0, 100, 0}, 0x149 from {0, 600, 300}; the environment 0x1F,
 * the bump frames 0x2A.., two frames each. */
static D2SRWater s_rw;
static int s_rw_made;
static void rw_load(void)
{
    D2SRWaterParams p;
    int i;
    d2s_rwater_defaults(&p);
    p.tex[0] = 0x1F;
    for (i = 0; i < 17; i++) p.tex[1 + i] = (uint16_t)(0x2A + i);
    p.hold = 2;
    p.y = s_plane;
    p.lw = p.lh = 5;                                                /* its own target is not used */
    if (!s_rw_made) s_rw_made = d2s_rwater_create(&s_rw, &p) ? 1 : -1;
    if (s_rw_made > 0) d2s_rwater_reload(&s_rw);
}
static void rw_draw(void)
{
    static const float c_a[4] = { 0.0f, 100.0f, 0.0f, 0.5f }, c_b[4] = { 0.0f, 600.0f, 300.0f, 0.5f };
    if (s_rw_made <= 0 || !s_refl_list) return;
    d2s_rwater_draw_on(&s_rw, &s_mir, d2s_obj_at(0x146), &s_stage, c_a);
    d2s_rwater_draw_on(&s_rw, &s_mir, d2s_obj_at(0x147), &s_stage, c_a);
    d2s_rwater_draw_on(&s_rw, &s_mir, d2s_obj_at(0x149), &s_stage, c_b);
}

/* ── billboards (Safari_ResetBillboardPool 0x241BC0, the spawner
 * 0x2491A0, the update 0x250E20, Safari_DrawBillboardPool 0x241C00) and
 * droplets (Safari_ResetSplashDroplets 0x241D00, 0x249670,
 * Safari_CreateSplashDroplets 0x241D70, Safari_DrawSplashDroplets
 * 0x241E60): the splashes a fighter's bone lines make through the plane
 * (0x2506F0) ─────────────────────────────────────────────────────────── */
typedef struct { float p[3], v[3], a, size, smax, asp; int16_t life, rot; } Bb;
typedef struct { float p[3], v[3], s, a; uint16_t type; int16_t life; } Drop;
static Bb s_bbp[N_BB];
static Drop s_drop[N_DROP];
static void bb_reset(void) { int i; memset(s_bbp, 0, sizeof s_bbp); for (i = 0; i < N_BB; i++) s_bbp[i].life = -1; }
static void drop_reset(void) { int i; memset(s_drop, 0, sizeof s_drop); for (i = 0; i < N_DROP; i++) s_drop[i].life = -1; }
static void bb_spawn(const float *c, float size, float smax, float a)
{
    int k;
    for (k = 0; k < 12; k++) {
        Bb *b = NULL;
        int i, best = 0x7FFFFFFF;
        float r, k2;
        int32_t ang;
        for (i = 0; i < N_BB; i++) if (s_bbp[i].life < 1) { b = &s_bbp[i]; break; }
        if (!b) for (i = 0; i < N_BB; i++) if (s_bbp[i].life < best) { best = s_bbp[i].life; b = &s_bbp[i]; }
        if (!b) return;
        (void)rnd();
        r = rndf() * 0.02f + 0.04f;
        ang = (int32_t)((float)((int)rnd() % 0x168) * 182.04445f);
        b->p[0] = sin16(ang) * r + cos16(ang) * 0.0f + c[0];
        b->p[1] = c[1] - 0.08f;
        b->p[2] = (cos16(ang) * r - sin16(ang) * 0.0f) + c[2];
        b->v[1] = rndf() * 0.004f + 0.012f;
        k2 = rndf() * 0.01f + 0.1f;
        b->v[0] = (b->p[0] - c[0]) * k2;
        b->v[2] = (b->p[2] - c[2]) * k2;
        b->a = a;
        b->life = (int16_t)((int)rnd() % 0x15 + 0x18);
        b->size = size;
        b->smax = smax;
        b->asp = 0.3f;
        (void)rnd();
        b->rot = 0;
    }
}
static void bb_update(void)
{
    int i;
    for (i = 0; i < N_BB; i++) {
        Bb *b = &s_bbp[i];
        if (b->life <= 0) continue;
        b->p[0] += b->v[0]; b->p[1] += b->v[1]; b->p[2] += b->v[2];
        b->v[1] -= 0.00055f;
        b->size += 0.022f;
        if (b->size > b->smax) b->size = b->smax;
        if (b->life < 6) b->a -= 0.12f; else b->a += 0.13f;
        if (b->a > 0.18f) b->a = 0.18f; else if (b->a < 0.0f) b->a = 0.0f;
        b->life--;
    }
}
static void drop_spawn(const float *c, const float *v, int count)
{
    int k;
    for (k = 0; k < count; k++) {
        Drop *d = NULL;
        int i, best = 0x7FFFFFFF;
        float l, r;
        int32_t a1, a2;
        for (i = 0; i < N_DROP; i++) if (s_drop[i].life < 1) { d = &s_drop[i]; break; }
        if (!d) for (i = 0; i < N_DROP; i++) if (s_drop[i].life < best) { best = s_drop[i].life; d = &s_drop[i]; }
        if (!d) return;
        l = v[0] * v[0] + v[1] * v[1] + v[2] * v[2];
        if (1e-05f < l) l = sqrtf(l);
        r = (rndf() + 0.4f) * l;
        memcpy(d->p, c, 12);
        memcpy(d->v, v, 12);
        d->type = (uint16_t)(rnd() & 1u);
        a1 = (int32_t)(rnd() << 1);
        a2 = (int32_t)(rnd() << 1);
        d->v[0] += cos16(a1) * sin16(a2) * r;
        d->v[1] += sin16(a1) * r;
        d->v[2] += cos16(a1) * cos16(a2) * r;
        d->s = (rndf() - 0.5f) * 1.4f + 0.5f;
        d->a = (rnd() & 1u) ? 0.3f : 0.5f;
        (void)rnd();
        d->life = 20;
    }
}
static void drop_update(void)
{
    int i;
    for (i = 0; i < N_DROP; i++) {
        Drop *d = &s_drop[i];
        if (d->life <= 0) continue;
        d->p[0] += d->v[0]; d->p[1] += d->v[1]; d->p[2] += d->v[2];
        d->v[1] -= 0.002f;
        if (d->p[1] < s_plane) d->life = -1;
        d->a = d->a != 0.5f ? 0.5f : 0.3f;
    }
}
/* the max of the bone's height ring over the last second (FUN_0027DB10 ->
 * 0x27D710 on DOA3's own rings; the splash bones are its ring bones) */
static float ring_max(int f, int j)
{
    uint32_t r = A_RINGS + (uint32_t)(f * 6 + j) * 0xF8u;
    int32_t head = (int32_t)MEM32(r + 0xF4u), tail = (int32_t)MEM32(r + 0xF0u), k;
    float m;
    if (head < 0 || head > 0x3B) return 0.0f;
    m = MEMF(r + (uint32_t)head * 4u);
    for (k = 0; k < 60; k++) {
        if (head == tail) break;
        if (m <= MEMF(r + (uint32_t)head * 4u)) m = MEMF(r + (uint32_t)head * 4u);
        if (--head < 0) head = 0x3B;
    }
    return m;
}
static void splash_spawn(void)
{
    const uint8_t *ids = (const uint8_t *)xa(X_SPLASH_BONES, 6);
    int under[2], f, j;
    if (!ids) return;
    for (f = 0; f < 2; f++) {
        under[f] = 0;
        for (j = 0; j < 6; j++) if (ids[j] < N_LINES && s_bprev[f][ids[j]][1] < s_plane) { under[f] = 1; break; }
    }
    for (f = 0; f < 2; f++) {
        if (!d2s_fighter_shown(f)) continue;
        for (j = 0; j < 6; j++) {
            const float *b, *p;
            float c[3];
            if (ids[j] >= N_LINES) continue;
            b = s_bnow[f][ids[j]]; p = s_bprev[f][ids[j]];
            if (wet(floor2u(p[0], p[2])) && s_plane < b[1] && p[1] <= s_plane) {   /* out of the water */
                c[0] = b[0]; c[1] = s_plane; c[2] = b[2];
                bb_spawn(c, 1.0f, 2.599998f, 0.1f);
            }
            if (wet(floor2u(b[0], b[2])) && b[1] < s_plane && s_plane < p[1]) {    /* into it */
                float h = (ring_max(f, j) - s_plane) + 1.0f, v[3], l;
                c[0] = b[0]; c[1] = s_plane; c[2] = b[2];
                if (1.2f < h) {
                    v[0] = b[0] - p[0]; v[2] = b[2] - p[2]; v[1] = 0.0f;
                    l = sqrtf(v[0] * v[0] + v[2] * v[2]);
                    if (0.075f < l) { v[0] *= 0.075f / l; v[2] *= 0.075f / l; }
                    v[0] *= 0.33f; v[1] = (h * 0.0625f * 0.1f + 0.05f) * 0.33f; v[2] *= 0.33f;
                    l = v3len(v);
                    if (0.12f < l) { l = 0.12f / l; v[0] *= l; v[1] *= l; v[2] *= l; }
                    drop_spawn(c, v, (int)(h * 0.125f * 32.0f + 48.0f));
                    c[1] = s_plane + 1e-05f;
                    bb_spawn(c, (ids[j] == 2 || ids[j] == 1) && !under[f] ? (h > 4.0f ? 0.85f : 0.8f) : 0.5f, 2.599998f, 0.1f);
                }
            }
        }
    }
}
static void additive(uint32_t id, float a)
{
    if (a <= 0.0f) return;
    d2s_set_blend(0x302, 1);
    d2s_draw_alpha(id, a);
    d2s_set_blend(0x302, 0x303);
}
static void bb_draw(void)   /* into slot 5's list */
{
    unsigned n = 0;
    int i;
    for (i = 0; i < N_BB && n < BB_DRAW_MAX; i++) {
        const Bb *b = &s_bbp[i];
        if (b->life <= 0 || !d2s_fx_list_room(&s_list5)) continue;
        m_ident(&d2s_w);
        d2s_w_translate(b->p[0], b->p[1], b->p[2]);
        w_rh(&s_bb);
        d2s_w_rot_z((uint32_t)(int32_t)b->rot & 0xFFFFu);
        d2s_w_scale3(b->size, b->asp * b->size, 1.0f);
        additive(0x106, b->a);
        n++;
    }
}
static void points_params(uint32_t va, D2SPoints *pt)
{
    const float *p = (const float *)xa(va, 28);
    float f = d2s_point_scale();
    memset(pt, 0, sizeof *pt);
    if (!p) return;
    pt->size = p[0] * f; pt->a = p[1]; pt->b = p[2]; pt->c = p[3];
    pt->max = p[4]; pt->min = p[5];
    pt->src = 0x302; pt->dst = 0x303; pt->tex_colour = 1;
}
static void drop_draw_objects(void)   /* type 1 into slot 5's list */
{
    int i;
    d2s_set_blend(0x302, 0x303);
    for (i = 0; i < N_DROP; i++) {
        const Drop *d = &s_drop[i];
        if (d->type != 1 || d->life <= 0 || !d2s_fx_list_room(&s_list5)) continue;
        m_ident(&d2s_w);
        d2s_w_translate(d->p[0], d->p[1], d->p[2]);
        w_rh(&s_bb);
        d2s_w_scale3(d->s, d->s, 1.0f);
        d2s_draw_alpha(xu16(X_DROP_OBJS + 2u), d->a);
    }
}
static void drop_draw_points(void)   /* type 0: point sprites, in sf_late */
{
    uint32_t n = 0;
    int i;
    if (!s_pts_buf) return;
    for (i = 0; i < N_DROP; i++) {
        const Drop *d = &s_drop[i];
        uint32_t at, a;
        if (d->type != 0 || d->life <= 0 || n >= 2000u) continue;
        at = s_pts_buf + n * 16u;
        a = (uint32_t)(int)(d->a * 255.0f) & 0xFFu;
        MEMF(at) = d->p[0]; MEMF(at + 4) = d->p[1]; MEMF(at + 8) = d->p[2];
        MEM32(at + 12) = (a << 24) | 0xFFFFFFu;
        n++;
    }
    if (n) {
        D2SPoints pt;
        points_params(X_DROP_PTS, &pt);
        d2s_points_begin(&pt);
        d2s_points_draw(d2s_tex_at(xu16(X_DROP_TEX)), s_pts_buf, n);
        d2s_points_end();
    }
}

/* ── the water module (DOA3's copy, d2s_fx_water.c): Safari's height
 * callback 0x240C10 returns the plane ─────────────────────────────────── */
static float sf_water_height(float x, float z) { (void)x; (void)z; return s_plane; }

/* ── the broken branches of a fall down the path (the pool 0x2445D0, the
 * spawner 0x24A1A0 / 0x244970, the update 0x24A4A0, the draw 0x244830) ───
 * Once the faller is below 1 in area 1, four throws of three pieces along
 * the line the faller came down, and one big dust puff at a time (0x23F500).
 * As DOA2U: a throw sets the count of pieces to 3, each end takes one off,
 * and nothing moves or draws at 0. */
#define N_DEB 60
typedef struct { float a, p[3], v[3], rx, ry, drx, dry, s; int16_t life; int8_t hits, type, under, was; } Deb;
static Deb s_deb[N_DEB];
static int s_deb_n, s_deb_t, s_deb_k, s_deb_area;
static uint32_t s_ripple_at;            /* guest {x, y, z} */
static int deb_dust(const float *pos, const float *vel, float scale)   /* 0x23F500 */
{
    static const float v[3] = { 0.0f, 0.0005f, 0.0f };
    (void)vel; (void)scale;
    return d2s_fx_emit_spawn_one(pos, v, rndf() * 0.5f + 2.0f, 1.0f);
}
static void deb_clear(void)
{
    int i;
    memset(s_deb, 0, sizeof s_deb);
    for (i = 0; i < N_DEB; i++) s_deb[i].life = -1;
    s_deb_n = 0;
}
static void deb_reset(void) { deb_clear(); s_deb_t = 0; s_deb_k = 0; d2s_fx_emit_set_spawner(NULL); }
static void deb_throw(const float *at, const float *line)
{
    float dir[3], l = v3len(line), r;
    int i, n = 0, k;
    int32_t ang;
    s_deb_n = 3;
    for (k = 0; k < 3; k++) dir[k] = l > 0.0f ? line[k] * 0.25f / l : 0.0f;
    for (i = 0; i < N_DEB && n < 3; i++) {
        Deb *d = &s_deb[i];
        if (d->life >= 0) continue;
        r = (rndf() * 0.75f + 0.25f) * 0.5f;
        ang = (int32_t)((rnd() & 0x7FFFu) << 1);
        d->p[0] = cos16(ang) * r + at[0] + dir[0];
        d->p[1] = at[1];
        d->p[2] = sin16(ang) * r + at[2] + dir[2];
        d->v[0] = (cos16((int32_t)((rnd() & 0x7FFFu) << 1)) * 0.05f + dir[0]) * 0.6f;
        d->v[1] = 0.0f;
        d->v[2] = (sin16((int32_t)((rnd() & 0x7FFFu) << 1)) * 0.05f + dir[2]) * 0.6f;
        d->rx = rndf() * 60.0f; d->ry = rndf() * 20.0f;
        d->drx = (rndf() + 1.0f) * 30.0f; d->dry = (rndf() + 1.0f) * 30.0f;
        d->s = 0.85f; d->a = 1.0f;
        d->life = 200; d->hits = 0; d->under = d->was = 0;
        d->type = (int8_t)(rnd() & 3u);
        n++;
    }
}
static void deb_spawn(void)             /* 0x24A1A0 */
{
    float from[3], line[3], at[3], m = -1.0f;
    int i;
    if (s_area == 1 && s_deb_t == 0) {
        uint8_t st = MEM8(D2S_PLAYERS + P_STATE);
        int f = !(st == 0xAu || st == 0xBu || MEM8(D2S_PLAYERS + P_IN_FALL));   /* 0x2F0C0 */
        float b[3], best = 1e6f;
        d2s_bone_pos(f, 9, b);
        if (b[1] < 1.0f) {
            uint32_t pl = D2S_PLAYERS + (uint32_t)f * 0x68u + 4u;
            deb_clear();
            s_deb_t = 0x1E;
            for (i = 0; i < 3; i++) {
                float x = MEMF(pl) - xf(X_DEB_FROM + (uint32_t)i * 16u), y = MEMF(pl + 4u) - xf(X_DEB_FROM + (uint32_t)i * 16u + 4u), z = MEMF(pl + 8u) - xf(X_DEB_FROM + (uint32_t)i * 16u + 8u), d;
                d = sqrtf(x * x + y * y + z * z);
                if (d < best) { best = d; s_deb_k = i; }
            }
            d2s_fx_emit_set_spawner(deb_dust);
            d2s_bone_pos(f, 0, b);
            d2s_se_trigger(0x172, b);
            if (d2s_test()) { fprintf(stderr, TAG " branches: line %d, fighter %d\n", s_deb_k, f); fflush(stderr); }
        }
    }
    if (s_deb_area == 1 && s_area == 2) d2s_fx_emit_set_spawner(NULL);
    if (s_deb_t == 0x1E) m = 0.0f; else if (s_deb_t == 0x14) m = 0.5f; else if (s_deb_t == 10) m = 1.0f; else if (s_deb_t == 2) m = 2.0f;
    if (m >= 0.0f) {
        for (i = 0; i < 3; i++) {
            from[i] = xf(X_DEB_FROM + (uint32_t)s_deb_k * 16u + (uint32_t)i * 4u);
            line[i] = xf(X_DEB_TO + (uint32_t)s_deb_k * 16u + (uint32_t)i * 4u) - from[i];
            at[i] = from[i] + line[i] * m;
        }
        deb_throw(at, line);
    }
    if (MEM8(A_PAUSED) != 1 && s_deb_t != 0 && !(s_area == 1 && s_deb_t == 1)) s_deb_t--;
    s_deb_area = s_area;
}
static void ripple(const float *c, float size)   /* DOA3's 0xE4E40, DOA2U's 0x27CAC0 */
{
    uint32_t sa = eax, sb = ebx, sc = ecx, sd = edx, ss = esi, sdi = edi, sp = esp;
    if (!s_ripple_at) return;
    memcpy((void *)XBOX_PTR(s_ripple_at), c, 12);
    edi = s_ripple_at;
    PUSH32(esp, d2s_f2u(size));
    PUSH32(esp, 0); sub_000E4E40();
    esp = sp;
    eax = sa; ebx = sb; ecx = sc; edx = sd; esi = ss; edi = sdi;
}
static void deb_kill(Deb *d) { d->life = -1; if (s_deb_n > 0) s_deb_n--; }
static void deb_update(void)            /* 0x24A4A0 */
{
    float dt = d2s_time_step(), g;
    int i, k;
    if (s_deb_n <= 0) return;
    for (i = 0; i < N_DEB; i++) {
        Deb *d = &s_deb[i];
        if (d->life < 0) continue;
        for (k = 0; k < 3; k++) d->p[k] += d->v[k] * dt;
        d->life--;
        d->v[1] -= dt * 0.01f;
        d->rx += d->drx; d->ry += d->dry;
        if (floor2u(d->p[0], d->p[2]) < 15) {
            g = d2s_ground_height(d->p[0], d->p[2]) + 0.015f;
            if (d->p[1] < g) {
                float up = d->hits < 3 ? -0.5f : -0.125f, on = d->hits < 3 ? 0.85f : 0.5f;
                d->p[1] = g;
                d->v[1] *= up; d->v[0] *= on; d->v[2] *= on;
                d->drx *= 0.5f; d->dry *= 0.5f;
                if (d->hits < 100) d->hits++;
            }
        } else if (d->p[1] < MEMF(A_GROUND_REF_Y) - 10.0f) { deb_kill(d); continue; }
        if (d->life < 0x28 && (d->a -= 0.025f) < 0.0f) { deb_kill(d); continue; }
        d->under = d->p[1] < -2.6f;
        if (d->under && !d->was) {
            float v[3], l, c[3];
            sim_drop(&s_sim[d->p[0] <= 0.0f], d->p[0], d->p[2], -0.25f);
            v[0] = d->v[0]; v[1] = 0.0f; v[2] = d->v[2];
            l = v3len(v);
            if (0.075f < l) { v[0] *= 0.075f / l; v[2] *= 0.075f / l; }
            v[0] *= 0.33f; v[2] *= 0.33f; v[1] = 0.0226875f;
            l = v3len(v);
            if (0.12f < l) { l = 0.12f / l; v[0] *= l; v[1] *= l; v[2] *= l; }
            c[0] = d->p[0]; c[1] = -2.47f; c[2] = d->p[2];
            drop_spawn(c, v, 0x58);
            bb_spawn(c, 0.85f, 2.599998f, 0.05f);
            ripple(c, 0.5f);
            d->v[1] *= 0.3f;
            d2s_se_trigger(xu32(X_DEB_SE + (uint32_t)((int)rnd() % 7) * 4u), d->p);
        }
        d->was = d->under;
    }
}
static void deb_draw(void)              /* 0x244830 */
{
    int i;
    if (s_deb_n == 0) return;
    for (i = 0; i < N_DEB; i++) {
        const Deb *d = &s_deb[i];
        if (d->life < 0) continue;
        d2s_w = d2s_world;
        d2s_w_translate(d->p[0], d->p[1], d->p[2]);
        d2s_w_rot_y((uint32_t)(int32_t)(d->ry * 182.04445f) & 0xFFFFu);
        d2s_w_rot_x((uint32_t)(int32_t)(d->rx * 182.04445f) & 0xFFFFu);
        d2s_w_scale3(d->s, d->s, d->s);
        put(xu16(X_DEB_OBJS + (uint32_t)d->type * 2u), d->a);
    }
}

/* ── the fighters' shadows (0x245BD0): off over the river, where both
 * stand in the water or beside it; 10 frames each way (0x622F0) ─────── */
static int s_sh_off, s_sh_left;
static void shadows_frame(void)
{
    int f, off = s_area >= 2;
    if (MEM8(A_PAUSED) == 1) return;
    for (f = 0; f < 2 && off; f++) {
        const float *b = s_bnow[f][2];
        if (s_area == 2) off = b[2] < -2.0f || (b[2] < 0.5f && b[0] < 21.0f);
        else off = wet(floor2u(b[0], b[2])) || (-8.3f < b[2] && b[2] < 7.3f && -9.5f < b[0]);
    }
    if (off != s_sh_off && s_sh_left == 0) { s_sh_off = off; s_sh_left = 10; }
    if (s_sh_left) s_sh_left--;
    d2s_shadow_scale(D2S_SAFARI, s_sh_off ? (float)s_sh_left * 0.1f : 1.0f - (float)s_sh_left * 0.1f);
}

/* ── the lens flare and the shimmer (extra effect slot 5) ──────────────── */
static D2SFxFlare s_flare;
static int s_flare_ok;
static D2SFxShimmer s_sh;
static D2SFxShimmerItem s_sh_item;
static int s_sh_ok = -1;
static int shimmer_ok(void)
{
    if (s_sh_ok < 0) {
        s_sh_ok = d2s_fx_shimmer_create(&s_sh, X_SHIMMER_PARAMS) && d2s_fx_shimmer_items_load(&s_sh_item, X_SHIMMER_ITEM, 1) == 1;
        if (d2s_test()) { fprintf(stderr, TAG " shimmer: %s\n", s_sh_ok ? "made" : "unavailable"); fflush(stderr); }
    }
    return s_sh_ok;
}

/* ── load / round ──────────────────────────────────────────────────────── */
static void render_flags(uint32_t id) { d2s_fx_render_flags(d2s_obj_at(id), 1, 0); }
/* Safari_HandleLoad 0x24AF50 */
static void load_init(void)
{
    uint32_t k;
    memset(s_voff, 0, sizeof s_voff);
    for (k = 0; k < 14; k++) render_flags(xu32(X_FLARE_ELEMS + k * 0x18u));
    render_flags(0x171); render_flags(0x143); render_flags(0x144);
    for (k = 0x157; k <= 0x15B; k++) render_flags(k);
    render_flags(0x13B); render_flags(0x13C);
    d2s_fx_set_texcoord(d2s_obj_at(0x13B), 1, 4);
    d2s_fx_set_texcoord(d2s_obj_at(0x13C), 1, 4);
    render_flags(0x106);                                            /* Safari_ResetBillboardPool */
    render_flags(xu16(X_DROP_OBJS)); render_flags(xu16(X_DROP_OBJS + 2u));   /* Safari_ResetSplashDroplets */
    render_flags(0xFF); render_flags(0x100);
    render_flags(0x146); render_flags(0x147); render_flags(0x149);
    rw_load();
    sfa_load();
    s_sim[0].dat = s_sim[1].dat = 0;
    sim_setup(0); sim_setup(1);
    shimmer_ok();
}
static int s_rp_playing;
/* DOA2U's reset flag (+0x87) alone, as the replay begins: the leaves, the
 * dust, the water module, the branches; the animals' clips again */
static void replay_reset(void)
{
    s_rp_playing = 0;
    d2s_fx_emit_reset();
    d2s_fx_water_reset();
    deb_reset();
    sfa_replay_jump();
}
/* Safari_Init 0x2510A0: a round */
static int s_made_fly;
static void round_init(void)
{
    int i;
    s_flyby = s_made_fly = flyby();
    sfa_round();
    sfa_create(s_flyby);
    if (!s_flyby) sfa_restart();                                    /* the introduction begins */
    deb_reset();
    s_deb_area = 0;
    s_sh_off = s_sh_left = 0;
    d2s_shadow_scale(D2S_SAFARI, 1.0f);
    d2s_fx_emit_init(0xFF, 0x100, 0x101, 1.0f);                     /* PrepareGroundDustPool */
    d2s_fx_water_init(s_wcb_h, 0, 0);                               /* 0x27D7E0 (0 / 1) .. 0x27DB70(0x240C10) */
    d2s_fx_water_reset();
    if (shimmer_ok() > 0) {
        d2s_fx_shimmer_speed(&s_sh, d2s_u2f(0xBB03126Fu), d2s_u2f(0xBB03126Fu));
        d2s_fx_shimmer_tile(&s_sh, 0.5f, 0.75f);
    }
    if (s_flare_ok) d2s_fx_flare_reset(&s_flare);
    for (i = 0; i < N_FADES; i++) s_fade[i].a = 1.0f;
    bb_reset();
    drop_reset();
    for (i = 0; i < 2; i++) if (s_sim[i].ok) sim_noise(&s_sim[i]);   /* 0x250610 -> 0x240390 */
    s_frames = 0;
    s_ev = s_ev_count = 0; s_ev_f = 0xFF; s_ev_prop = 0;
    s_fall_se[0] = s_fall_se[1] = 0;
    s_scroll = 0.0f;
    s_bones_ok = 0;
}

int sf_boot(void)
{
    const uint8_t *code = (const uint8_t *)xa(X_WATER_H_FN, 7);
    if (!xa(X_LIST_A0, 2) || !xa(X_FADES, N_FADES * 16u) || !xa(X_LANDING, 160) || !xa(X_PROP0, 0x34) || !code) return 0;
    /* the water plane: Safari's height callback is fld dword [imm32]; ret */
    if (code[0] != 0xD9 || code[1] != 0x05 || code[6] != 0xC3) {
        fprintf(stderr, TAG " DOA2.xbe's water height callback is not as expected: the stage is off\n");
        fflush(stderr);
        return 0;
    }
    s_plane = xf((uint32_t)code[2] | (uint32_t)code[3] << 8 | (uint32_t)code[4] << 16 | (uint32_t)code[5] << 24);
    fades_load();
    tiers_init();
    d2s_tiers_set(D2S_SAFARI, &s_tiers);
    s_pts_buf = xbox_HeapAllocHigh(2000u * 16u, 16);
    s_ripple_at = xbox_HeapAllocHigh(16, 16);
    s_wcb_h = d2s_guest_fn_f(sf_water_height);
    if (!d2s_fx_list_create(&s_list1, 64) || !d2s_fx_list_create(&s_list5, 640)) {
        fprintf(stderr, TAG " no memory for the effects' lists: the late effects are off\n");
        fflush(stderr);
    }
    s_refl_list = xbox_HeapAllocHigh(REFL_LIST_SIZE, 16);
    if (!s_refl_list || !d2s_mirror_create(&s_mir, 8, 8)) {   /* 256 x 256, as DOA2U's (0xE45B48) */
        fprintf(stderr, TAG " could not allocate the river's reflection: the river has none\n");
        fflush(stderr);
        s_refl_list = 0;
    }
    s_flare_ok = d2s_fx_flare_init(&s_flare, X_SUNS, X_FLARE_ELEMS, 0);
    s_ready = 1;
    if (d2s_test()) {
        fprintf(stderr, TAG " boot: plane %.3f, flare suns %d, reflection %s\n", s_plane, s_flare_ok, s_refl_list ? "on" : "off");
        fflush(stderr);
    }
    return 1;
}

static void stage_matrices(void)
{
    d2s_m_copy_from_guest(&d2s_world, A_WORLD_MATRIX);
    d2s_w = d2s_world;
    d2s_w_translate(0.0f, 1.0f, 0.0f);
    s_stage = d2s_w;
    m_ident(&d2s_w);
    d2s_w_rot_y(d2s_yaw);
    d2s_w_rot_x((uint32_t)(-(int32_t)d2s_pitch) & 0xFFFFu);
    s_bb = d2s_w;
}

static void ev_splash(const float *c) { bb_spawn(c, 2.5f, 2.999998f, 0.05f); }   /* 0x24D330 -> 0x2494D0 */
static uint8_t s_rec[D2S_REPLAY_BYTES];
static void rec_make(void)
{
    s_rec[0] = (uint8_t)s_area;
    s_rec[1] = (uint8_t)s_ev; s_rec[2] = (uint8_t)s_ev_count; s_rec[3] = (uint8_t)s_ev_f;
    memcpy(s_rec + 4, &s_scroll, 4);
    if (!d2s_replay()) sfa_replay_save(s_rec + 8, s_area);
}

/* Safari_UpdateAndDraw 0x251340 (the cutscene-only parts aside: object
 * 0x167 in cutscene 0x73, the dust's fade off there) */
void sf_draw(int live)
{
    uint32_t slot = MEM8(A_STAGE_BANK_INDEX), xpr = MEM32(A_SLOT_FILES + slot * 12u);
    static uint32_t s_last_xpr;
    static uint8_t s_phase;
    uint8_t phase = MEM8(A_PHASE);
    int fight = d2s_live_fight(), run, rs;
    if (!xpr || !s_ready) return;
    if (d2s_take_load(D2S_SAFARI)) s_last_xpr = 0;   /* rollback.490: loaded again at the same address */
    rs = d2s_take_reset(D2S_SAFARI);
    if (xpr != s_last_xpr) { s_last_xpr = xpr; load_init(); round_init(); }
    else if (rs) { if (d2s_replay()) replay_reset(); else round_init(); }
    if (!d2s_fx_emit_mine(0xFF)) d2s_fx_emit_init(0xFF, 0x100, 0x101, 1.0f);
    if (!d2s_fx_water_mine(D2S_SAFARI)) d2s_fx_water_init(s_wcb_h, 0, 0);
    s_live = live;
    s_flyby = flyby();
    if (s_flyby != s_made_fly) { s_made_fly = s_flyby; sfa_create(s_flyby); }
    if (phase != s_phase) {                               /* DOA2U: the replay's start (above) and the fight's end */
        if (phase > 3 || (s_phase == 3 && phase != 0)) { sfa_restart(); s_ev = s_ev_count = 0; }
        s_phase = phase;
    }
    s_area = d2s_area(D2S_SAFARI);
    if (s_area < 0 || s_area > 3) s_area = 0;
    if (live) s_frames++;
    d2s_camera_update();
    d2s_push_matrix();
    stage_matrices();
    lights_base();
    fog_stage();
    if (live) bones_step();
    fades_update();                                       /* Safari_ProcessOcclusionFades */
    at_stage();
    if (s_flare_ok) d2s_fx_flare_occlusion(&s_flare);    /* TestLensFlareSuns(0x78D7C0) */
    /* the scenery by area */
    at_stage();
    if (s_area == 0) put_list(X_LIST_A0, 36);
    else if (s_area < 3) {
        put_list(X_LIST_A12, 7);
        if (fade_a(4) < 1.0f) put_list(X_LIST_A12_F, 2);
        else if (fade_a(14) < 1.0f) put_list(X_LIST_A12_G, 1);
    } else {
        put_list(X_LIST_A3, 11);
        if (fade_a(11) < 1.0f) put_list(X_LIST_A3_F, 3);
    }
    put_now(0x169, 1.0f);
    scroll_draw();
    at_stage();
    put_now(0x181, 1.0f); put_now(0x10E, 1.0f); put_now(0x11F, 1.0f); put_now(0x120, 1.0f); put_now(0x121, 1.0f);
    d2s_draw_alpha(0x171, 1.0f);                          /* DrawObjectEx(.., 0x400, 1) */
    if (!s_flyby) {
        if (s_area == 0) put_seen(X_VIS_A0, 6);           /* DOA2U's draw budget is never over on PC */
        else if (s_area < 3) put_seen(X_VIS_A12, 2);
        else put_seen(X_VIS_A3, 2);
    } else {
        put_seen(X_VIS_A0, 6); put_seen(X_VIS_A12, 2); put_seen(X_VIS_A3, 2);
        d2s_draw_alpha(0x143, 1.0f); d2s_draw_alpha(0x144, 1.0f);
    }
    at_stage();
    if (s_area == 0 && !s_flyby) put_now_list(X_CUT_A0, 12);
    else {
        put_now_list(X_CUT_ALL, 12);
        if (s_area == 3) put_now(0x172, 1.0f);
    }
    stencil_off();
    if (s_area != 1 && s_area != 2) put_now(0x14D, 1.0f);
    if (s_area < 3) put_now(0x14E, 1.0f);
    stencil_back();
    if (live) sims_frame();
    run = live && MEM8(A_PAUSED) != 1;
    sfa_begin(s_area, s_flyby, run);
    sfa_events(&s_ev, &s_ev_count, s_ev_f, ev_splash);    /* 0x24D330 */
    stencil_off();
    sfa_step();
    sfa_draw(fade_a);
    stencil_back();
    sfa_leaves(s_ev, s_ev_count, live);
    fade_draws();                                         /* 0x243400 */
    rec_make();                                           /* Safari_RecordReplayStageState */
    /* the stage events' countdown, the dust */
    if (live) {
        if (s_ev_count != 0) events_step();               /* Safari_ApplyStageEventToActors */
        else if (fight) d2s_fx_emit_ground();             /* EmitGroundDustFromFootfalls */
    }
    if (live) d2s_fx_emit_update();                       /* StepGroundDustEmitters */
    at_stage();
    d2s_fx_emit_draw_faded(0.8f, 0.0f, 0.0f);            /* RenderDustEmittersWithFade */
    /* the water module */
    if (live) d2s_fx_water_update();
    lights_base(); fog_stage();
    d2s_fx_water_draw();                                  /* 0x27CC10 (slot 1) */
    /* splashes */
    if (live) {
        if (fight || s_flyby) splash_spawn();             /* 0x2506F0 */
        bb_update();
        drop_update();
        if (MEM8(A_PAUSED) != 1) s_scroll += d2s_replay() ? d2s_time_step() : 1.0f;
        if (!s_flyby) deb_spawn();
        deb_update();
        if (s_rw_made > 0) d2s_rwater_step(&s_rw, 1);
    }
    deb_draw();
    d2s_set_blend(0x302, 0x303);
    if (live && fight && MEM8(A_PAUSED) != 1) ses_frame();
    if (run && !s_flyby) {
        int in10[2];
        in10[0] = in_row10(0); in10[1] = in_row10(1);
        sfa_hide_frame(in10);                             /* 0x2458D0 */
        shadows_frame();                                  /* 0x245BD0 */
    }
    if (s_sh_ok > 0 && live) d2s_fx_shimmer_step(&s_sh, 0);
    /* slot 1's objects (0x24ACB0) and slot 5's billboards, after the
     * fighters: into this file's lists, run by sf_late */
    if (s_list1.base) {
        d2s_fx_list_begin(&s_list1);
        at_stage();
        if (d2s_fx_list_room(&s_list1)) d2s_draw_alpha(0x14F, 1.0f);
        if (d2s_fx_list_room(&s_list1)) d2s_draw_alpha(0x148, 1.0f);
        if (d2s_fx_list_room(&s_list1)) d2s_draw_alpha(0x14A, 1.0f);
        {
            static const uint16_t cuts[4] = { 0x11B, 0x11C, 0x11D, 0x11E };
            static const uint16_t objs[12] = { 0x10F, 0x112, 0x115, 0x118, 0x110, 0x113, 0x116, 0x119, 0x111, 0x114, 0x117, 0x11A };
            int i;
            for (i = 0; i < 4 && d2s_fx_list_room(&s_list1); i++) d2s_draw_alpha(cuts[i], 1.0f);
            for (i = 0; i < 12 && d2s_fx_list_room(&s_list1); i++) d2s_draw_alpha(objs[i], 1.0f);
        }
        d2s_fx_list_end(&s_list1);
    }
    d2s_extra_effect(1, sf_fx1);
    if (s_list5.base) {
        d2s_fx_list_begin(&s_list5);
        bb_draw();
        drop_draw_objects();
        d2s_set_blend(0x302, 0x303);
        d2s_fx_list_end(&s_list5);
    }
    lights_base();
    d2s_pop_matrix();
    s_drawn = 1;
    if (d2s_test()) {
        static unsigned s_n;
        if ((s_n++ % 600u) == 0) {
            int nb = 0, nd = 0, k;
            for (k = 0; k < N_BB; k++) nb += s_bbp[k].life > 0;
            for (k = 0; k < N_DROP; k++) nd += s_drop[k].life > 0;
            fprintf(stderr, TAG " frame %u: area %d (TID %d), billboards %d, droplets %d, event %d/%d, dust %d, fades %.2f %.2f %.2f\n",
                    s_n, s_area, d2s_tid(D2S_SAFARI), nb, nd, s_ev, s_ev_count, d2s_fx_emit_live(), s_fade[0].a, s_fade[4].a, s_fade[14].a);
            {
                char l[320];
                sfa_test_line(l, sizeof l);
                fprintf(stderr, TAG " %s, branches %d, shadows %s\n", l, s_deb_n, s_sh_off ? "off" : "on");
            }
            fflush(stderr);
        }
    }
}

/* extra effect slot 1 (0x24ACB0: the reflection and the waters, then its
 * objects), in DOA3's hook before the depth-sorted list: round the
 * fighters' hair a water drawn after it is refused */
static void sf_fx1(void)
{
    d2s_push_matrix();
    river_reflect();
    rw_draw();                                            /* 0x240AC0 */
    lights_base(); fog_stage();
    d2s_fx_list_run(&s_list1);
    d2s_pop_matrix();
}
/* slot 5 (Safari_DrawExtraEffects 0x245F00: the shimmer, the lens flare,
 * the billboards, the droplets), after the fighters */
void sf_late(void)
{
    if (!s_ready || !s_drawn || d2s_current() != D2S_SAFARI) { s_drawn = 0; return; }
    s_drawn = 0;
    d2s_push_matrix();
    lights_base(); fog_stage();
    if (s_sh_ok > 0 && !(d2s_dbg() & 0x20000u)) d2s_fx_shimmer_draw(&s_sh, &s_sh_item, 1);   /* 0x240BC0 */
    at_stage();
    fog_stage();
    if (s_flare_ok) {
        s_flare.paused = MEM8(A_PAUSED) == 1;
        d2s_fx_flare_draw(&s_flare, 1.0f);                /* DrawLensFlare(0x78A508, 0x78D7C0, 1.0) */
    }
    d2s_fx_list_run(&s_list5);
    drop_draw_points();
    d2s_set_blend(0x302, 0x303);
    d2s_pop_matrix();
}

/* StageSurfaceSE_Safari: the outcrop is 5; elsewhere water (DOA2U floor 5 /
 * 6 / 9) 6, else 5 */
int sf_surface(float x, float z)
{
    int a = d2s_area(D2S_SAFARI);
    if (a == 0) return 5;
    return wet(doa2u_stage_floor_type(D2S_SAFARI, a, x, z)) ? 6 : 5;
}

/* ── replays (Safari_RecordReplayStageState 0x243DE0 / _Apply 0x243820) ──
 * DOA3's replay re-runs the fight, falls included; the stage keeps its
 * area (the replay's first frame puts it back: a KO replay may start after
 * a fall), its event (the dust bursts and the animals react again, the
 * sounds are off in replays), the river's counter and the animals the
 * fighters can stir. */
void sf_replay(uint8_t *b, int play)
{
    int s = D2S_SAFARI;
    if (!s_ready || d2s_current() != s) return;
    if (!play) {
        memcpy(b, s_rec, sizeof s_rec);
        s_rp_playing = 0;
        return;
    }
    if (!s_rp_playing) {
        s_rp_playing = 1;
        if (b[0] <= 3 && (int)b[0] != d2s_area(s)) d2s_set_area(s, b[0]);
        memcpy(&s_scroll, b + 4, 4);
    }
    if (b[1] && b[2] == 0xC && (s_ev != b[1] || s_ev_count != 0xC) && b[3] <= 1 && b[1] <= 4) d2s_fx_emit_at_fighter(b[3]);
    s_ev = b[1]; s_ev_count = b[2]; s_ev_f = b[3];
    sfa_replay_load(b + 8, b[0]);
}
