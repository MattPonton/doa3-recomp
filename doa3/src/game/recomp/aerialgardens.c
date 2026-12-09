/* DOA2 Ultimate's Aerial Gardens as DOA3 stages 0x68 / 0x69 (by day: DOA2U
 * 0x0F upper, 0x10 lower) and 0x6A / 0x6B (by night: 0x01, 0x1A). A port of
 * DOA2.xbe's stage code (the day upper 0x14C700-0x154FE0: UpdateAndDraw
 * 0x154C10, Init 0x154AF0; the day lower 0x159520-0x160AD0: 0x160750 /
 * 0x1605A0) and of the transition rules it gives DOA3's tier machinery
 * (GetNextTransitionID 0x1441B0, SetupSubStage 0x144660, the fall damage
 * 0x101EC0, the landing 0x15F5E0, the jump anchors 0x15EF80, the fall edges
 * of 0x105380). docs/AERIALGARDENS_PORT.md, STAGE_IMPORT_GUIDE.md 22-23.
 *
 * Every table, constant and draw list is read from the player's DOA2.xbe at
 * run time (guide 0): DOA2U's mutable data the stage code uses (.data
 * 0x6E4000-0x6ED000, BSS 0xE0D000-0xE15000) is a host shadow here, filled
 * from DOA2.xbe at boot, and the code below runs on it at DOA2U's own
 * addresses (F / I16 / U8 ...). Spaces: DOA2U's fighter space is DOA3's
 * world; the stage's objects are drawn through s_stage (the world, y + 1:
 * DOA2U's 0xE0DB00 / 0xE13D40). */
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
#include "d2s_math.h"
#include "aerialgardens.h"

#define TAG "[AERIAL]"

/* ── DOA3 ──────────────────────────────────────────────────────────────── */
#define A_STAGE_BANK_INDEX 0xC59865u   /* StageBankIndex: the slot being drawn */
#define A_SLOT_FILES       0x5A0D70u   /* per slot {xpr, dat, ?} */
#define A_WORLD_MATRIX     0x5964B0u
#define A_PAUSED           0x5A27A0u   /* 1 in the pause */
#define A_TIER_DONE        0xC59862u   /* a transition runs (set 0xA72A0, cleared 0xAB490) */
#define A_FALLING          0x9B26BCu   /* byte a fighter: DOA2U's FallingState */
#define A_FALL_START_Z     0x9B26CCu   /* the fall's start z (DOA2U 0xDF3C00) */
#define A_FALLER           0x59301Cu   /* the transition's faller */
#define A_AIR_VX           0x5CE7D8u
#define A_AIR_VZ           0x5CE764u
#define A_WALL_POINT       0x9B2694u   /* a fighter's wall point {x, ?, z} 0x10 apart (DOA2U 0xDF3BC8) */
#define P_SPLAT            0x40u       /* Player +0x40: WallSplatState */

/* ── DOA2.xbe ──────────────────────────────────────────────────────────── */
#define X_TRANS_2U   0x6A7E98u   /* TransitionDefinitions {id, type, -, ExtraInfo *, drop} */
#define X_RUMBLE_TBL 0x7BE278u   /* g_apRumblePatternTable: {u16 duration, left, right} .. 0 / -1 */
#define RUMBLE_BREAK 0x2B6u
#define X_EDGES_UP_A 0x440D10u   /* upper area 1's fall edges (0x105380): {0x440CE0, 3} */
#define X_EDGES_UP_B 0x440D18u   /* ... the second, while the fall started at z < -10.35: {0x440CF8, 3} */
#define X_EDGES_LOW  0x440D58u   /* lower area 1's: 2 sets */
#define X_ANCHORS_A  0x6EB1E8u   /* GetAerialGardensDayLowerJumpAnchor 0x15EF80: TIDs 2-6, 11 */
#define X_ANCHORS_B  0x6EB298u   /* TIDs 7-9, 9 */
#define X_ANCHORS_C  0x6EB328u   /* TID 10, 4 */

/* the shadow of DOA2U's mutable memory */
#define DATA_LO 0x6E4000u
#define DATA_SZ 0x9000u
#define BSS_LO  0xE0D000u
#define BSS_SZ  0x8000u
static uint8_t s_data[DATA_SZ], s_bss[BSS_SZ], s_junk[64];
static uint8_t *P(uint32_t va)
{
    const void *p;
    if (va - DATA_LO < DATA_SZ) return s_data + (va - DATA_LO);
    if (va - BSS_LO < BSS_SZ) return s_bss + (va - BSS_LO);
    if ((p = doa2u_xbe_at(va, 4)) != NULL) return (uint8_t *)(uintptr_t)p;   /* read-only DOA2U data */
    memset(s_junk, 0, sizeof s_junk);
    return s_junk;
}
#define F(a)   (*(float *)P(a))
#define I32(a) (*(int32_t *)P(a))
#define U32(a) (*(uint32_t *)P(a))
#define I16(a) (*(int16_t *)P(a))
#define U16(a) (*(uint16_t *)P(a))
#define I8(a)  (*(int8_t *)P(a))
#define U8(a)  (*(uint8_t *)P(a))
static const void *xa(uint32_t va, uint32_t n) { return doa2u_xbe_at(va, n); }
static uint16_t xu16(uint32_t va) { const uint8_t *p = (const uint8_t *)xa(va, 2); return p ? (uint16_t)(p[0] | p[1] << 8) : 0u; }
static int shadow_load(void)
{
    uint32_t k;
    int got = 0;
    for (k = 0; k < DATA_SZ; k += 0x100u) {
        const void *p = xa(DATA_LO + k, 0x100u);
        if (p) { memcpy(s_data + k, p, 0x100u); got++; }
        else memset(s_data + k, 0, 0x100u);
    }
    memset(s_bss, 0, sizeof s_bss);
    return got > 0x60;
}

/* ── the work matrix (DOA2U's, on d2s_w) ───────────────────────────────── */
static D2SMat s_stage, s_mstack[8];
static int s_msp;
static void push_w(void) { if (s_msp < 8) s_mstack[s_msp++] = d2s_w; }
static void pop_w(void) { if (s_msp > 0) d2s_w = s_mstack[--s_msp]; }
static void at_stage(void) { d2s_w = s_stage; }
static void tr_vec(const float *v) { d2s_w_translate(v[0], v[1], v[2]); }

/* draws: DrawOpaqueObject, DrawObjectEx(0x400, a) with its opaque twin, and
 * DrawObjectEx(0x700, a) (the object's own blend) */
static void op(uint32_t id) { d2s_draw_opaque(id); }
static void opa(uint32_t id, float a) { if (a < 1.0f) d2s_draw_alpha(id, a); else d2s_draw_opaque(id); }
static void ex700(uint32_t id, float a) { if (a >= 1.0f) d2s_draw_opaque(id); else if (a > 0.0f) d2s_draw_alpha(id, a); }
static void rflags(uint32_t id, int mode) { d2s_fx_render_flags(d2s_obj_at(id), mode, 0); }
/* a fade entry's alpha by index (-1: 1): the occlusion fades (16-byte
 * entries, alpha at +4 of `base`) and the camera fades (0x54-byte entries,
 * alpha at `cam`) */
static float occ_a(uint32_t base, int i) { return i < 0 ? 1.0f : F(base + 4u + (uint32_t)i * 16u); }
static float cam_a(uint32_t cam, int i) { return i < 0 ? 1.0f : F(cam + (uint32_t)i * 0x54u); }

/* ── state ─────────────────────────────────────────────────────────────── */
enum { V_DAY_UP, V_DAY_LOW, V_NIGHT_UP, V_NIGHT_LOW, V_N };
static const int k_stage_of[V_N] = { D2S_AERIAL_DAY, D2S_AERIAL_DAY_LOWER, D2S_AERIAL_NIGHT, D2S_AERIAL_NIGHT_LOWER };
static int s_ready;             /* the shadow and the tables were read */
static uint32_t s_last_xpr[V_N];
static int s_live;
static D2SMat s_m0;             /* the frame's stage matrix */

/* ── tiers (STAGE_IMPORT_GUIDE.md 23) ──────────────────────────────────── */
/* DOA2U's GetTransitionData 0x100E50 indexes ExtraInfo by the TransitionID,
 * not by the SubStageID the core copies rows for (docs: "Core changes
 * needed" 1). Until the core does, the transition's row is put into the
 * guest copy at the pending area's index before DOA3 reads it (0xA8370 /
 * 0xA8510: the re-base, LoadsOther), in both stages' copies. */
static uint32_t trans_extra_2u(uint8_t doa2u_id)
{
    uint32_t k;
    for (k = 0; k < 128; k++) {
        const uint8_t *r = (const uint8_t *)xa(X_TRANS_2U + k * 12u, 12);
        uint32_t e;
        if (!r || r[0] == 0xFFu) return 0;
        if (r[0] == doa2u_id && k > 0) { memcpy(&e, r + 4, 4); return e; }
    }
    return 0;
}
static void extra_patch(int s, int na, int tid)
{
    const D2SStageInfo *in = doa2u_stage_info(s);
    uint32_t src2u = trans_extra_2u(in->doa2u_id), r;
    const void *row;
    int k;
    if (!src2u || na < 0 || na >= D2S_AREAS || tid < 0 || tid >= D2S_TID_MAX) return;
    if (!(row = xa(src2u + (uint32_t)tid * 0x14u, 0x14u))) return;
    for (k = 0; k < 2; k++) {
        uint32_t id = k == 0 ? in->doa3_id : (in->lower_id ? in->lower_id : (uint32_t)in->doa3_id + 1u);
        if (k == 1 && !in->lower_id) {   /* a lower stage: its upper's id */
            int u;
            for (u = 0; u < D2S_COUNT; u++) if (doa2u_stage_info(u)->lower_id == in->doa3_id) break;
            if (u == D2S_COUNT) break;
            id = doa2u_stage_info(u)->doa3_id;
        }
        for (r = g_trans_defs; MEM8(r) != 0xFFu && r < g_trans_defs + 64u * 12u; r += 12u)
            if (MEM8(r) == id && MEM32(r + 4)) { memcpy((void *)XBOX_PTR(MEM32(r + 4) + (uint32_t)na * 0x14u), row, 0x14u); break; }
    }
}
/* the lower's SetupSubStage (0x144660 for 0x10 / 0x1A): TIDs 2, 3, 7 the
 * balcony (area 0), the others the basin (area 1) */
static int lower_area_of(int tid) { return tid == 2 || tid == 3 || tid == 7 ? 0 : 1; }
/* GetNextTransitionID 0x1441B0, upper ids: past the garden's west or
 * south edge the lower stage by the side, else the garden (TID 1) */
static int up_next(int f, float x, float z, int area, int *tid)
{
    int s = d2s_current(), t, na;
    (void)f; (void)area;
    if (x <= -22.5f || z <= -5.55f) t = z > 2.3f ? 2 : z <= -6.5f ? (x >= -19.0f ? 6 : 5) : 4;
    else t = 1;
    *tid = t;
    na = t == 1 ? 1 : lower_area_of(t);
    extra_patch(s, na, t);
    return na;
}
/* ... lower ids: the balcony falls to the basin (10); from the basin the
 * waterfall's hole east of the line z = 0.7x + 1.1275 to the balcony (7),
 * else back into the basin (8 / 9 alternate) */
static int low_next(int f, float x, float z, int area, int *tid)
{
    int s = d2s_current(), t;
    (void)f;
    if (area == 0) t = 10;
    else if (z > 0.7f * x + 1.1275f) t = 7;
    else t = d2s_tid(s) == 8 ? 9 : 8;
    *tid = t;
    extra_patch(s, lower_area_of(t), t);
    return lower_area_of(t);
}
/* the landing point (0x15F5E0, lower ids; the faller only, the jumper
 * keeps DOA3's prediction). FUN_001020D0's special throws (DOA2U moves
 * with their own landing) are not told here: the common target is used. */
static int ag_landing(int f, float *xyz)
{
    int s = d2s_current(), tid = d2s_tid(s);
    static const float k_t[5][3] = {
        { -4.5f, 8.0f, 4.0f }, { -2.006f, 1.462f, -1.559f }, { 4.0f, 1.462f, 0.0f }, { 0.0f, 1.2f, -2.125f }, { 0 } };
    int k;
    if ((int)MEM8(A_FALLER) % 2 != f) return 0;
    switch (tid) {
    case 2: case 3: case 7: k = 0; break;
    case 4: k = 1; break;
    case 5: case 6: k = 2; break;
    case 8: case 9: k = 3; break;
    default: return 0;
    }
    memcpy(xyz, k_t[k], 12);
    return 1;
}
static const uint8_t k_tier_up[2] = { 0, 1 }, k_tier_low[2] = { 1, 1 };
static D2STiers s_tiers[V_N];
static void tiers_build(void)
{
    int v, t;
    for (v = 0; v < V_N; v++) {
        D2STiers *T = &s_tiers[v];
        int up = v == V_DAY_UP || v == V_NIGHT_UP, night = v >= V_NIGHT_UP;
        memset(T, 0, sizeof *T);
        T->tier_of_area = up ? k_tier_up : k_tier_low;
        T->next_area = up ? up_next : low_next;
        /* FUN_00101EC0 for the lower ids (the faller is charged by the
         * TID; both stages carry it: DOA3 takes it on either side) */
        for (t = 2; t <= 10; t++) T->fall_damage[t] = (uint8_t)(t == 2 || t == 3 || t == 7 ? 40 : t == 10 ? 30 : 50);
        T->landing = ag_landing;
        T->fall_shots = 1;
        if (!night) {   /* GetStageTransitionAnchor 0x14B010 has no night-lower case */
            for (t = 2; t <= 6; t++) { T->jump_anchors[t].va = X_ANCHORS_A; T->jump_anchors[t].n = 11; }
            for (t = 7; t <= 9; t++) { T->jump_anchors[t].va = X_ANCHORS_B; T->jump_anchors[t].n = 9; }
            T->jump_anchors[10].va = X_ANCHORS_C; T->jump_anchors[10].n = 4;
        }
        if (!up) { T->edges[1].va = X_EDGES_LOW; T->edges[1].n = 2; T->edges[1].kind = 1; }
        /* DOA2U gives Aerial Gardens no stage-fall throws (no 0x21 walls,
         * no row in 0x69EED8) */
        T->cliff_throws_off = 0x3u;
        d2s_tiers_set(k_stage_of[v], T);
    }
}

/* The upper garden's fall edges (0x105380): the first set always, the
 * second only when the first does not hold the fighter and the fall began
 * at z < -10.35 (DOA2U's 0xDF3C00). D2STiers has no conditional set, so
 * both are here (the core's edge_push: docs, "Core changes needed" 3). */
static int edge_push(uint32_t p, int f, float ax, float az, float bx, float bz)
{
    float dx = bx - ax, dz = bz - az, len = sqrtf(dx * dx + dz * dz), sn, cs, px, pz, along, pen;
    if (len < 1e-6f) return 0;
    sn = dx / len; cs = dz / len;
    px = MEMF(p + 4) - ax; pz = MEMF(p + 0xC) - az;
    along = sn * px + cs * pz;
    pen = cs * px - sn * pz;
    if (along < 0.0f || along > len || pen <= 0.0f) return 0;
    MEMF(p + 4) -= pen * cs;
    MEMF(p + 0xC) += pen * sn;
    {
        uint32_t sv[4] = { eax, ecx, edx, edi };
        float vx = MEMF(A_AIR_VX + (uint32_t)f * 4u), vz = MEMF(A_AIR_VZ + (uint32_t)f * 4u), n = cs * vx - sn * vz;
        int air;
        edi = (uint32_t)f;
        PUSH32(esp, 0); sub_000A28C0();
        air = LO8(eax) != 0;
        eax = sv[0]; ecx = sv[1]; edx = sv[2]; edi = sv[3];
        if (air && n > 0.0f) {
            MEMF(A_AIR_VX + (uint32_t)f * 4u) = vx - 1.5f * n * cs;
            MEMF(A_AIR_VZ + (uint32_t)f * 4u) = vz + 1.5f * n * sn;
        }
    }
    return 1;
}
static int edge_set(uint32_t set_va, uint32_t p, int f)
{
    const uint8_t *set = (const uint8_t *)xa(set_va, 8);
    const float *q;
    uint32_t pts, c, k;
    int pushed = 0;
    if (!set) return 0;
    memcpy(&pts, set, 4); c = set[4];
    if (c < 2 || !(q = (const float *)xa(pts, c * 8u))) return 0;
    for (k = 0; k + 1 < c; k++) pushed |= edge_push(p, f, q[k * 2], q[k * 2 + 1], q[k * 2 + 2], q[k * 2 + 3]);
    return pushed;
}
static void up_edges(int s, int live)
{
    int f;
    if (!live || MEM8(A_PAUSED) == 1 || !d2s_live_fight() || d2s_area(s) != 1 || MEM8(A_TIER_DONE)) return;
    for (f = 0; f < 2; f++) {
        uint32_t p = D2S_PLAYERS + (uint32_t)f * 0x68u;
        if (MEM8(A_FALLING + (uint32_t)f) != 1) continue;
        if (!edge_set(X_EDGES_UP_A, p, f) && MEMF(A_FALL_START_Z) < -10.35f) edge_set(X_EDGES_UP_B, p, f);
    }
}

/* ── the rumble: DOA2U's pattern 0x2B6 from its table, both pads, a frame
 * at a time through DOA3's 0xBB440 (as Koku An's) ───────────────────── */
static int s_rumble_t = -1;
static void rumble_frame(void)
{
    uint32_t pat = doa2u_xbe_u32(X_RUMBLE_TBL + RUMBLE_BREAK * 4u), u, se = eax, ss = esi, sd = edx;
    int i, f;
    if (s_rumble_t < 0 || !pat) return;
    u = (uint32_t)s_rumble_t++ * 5u;
    for (i = 0; i < 16; i++) {
        uint16_t d = xu16(pat + (uint32_t)i * 6u);
        if (d == 0 || d == 0xFFFFu) { s_rumble_t = -1; return; }
        if (u < d) break;
        u -= d;
    }
    if (i == 16) { s_rumble_t = -1; return; }
    for (f = 0; f < 2; f++) {
        SET_LO8(eax, (uint8_t)f); esi = xu16(pat + (uint32_t)i * 6u + 2u); edx = xu16(pat + (uint32_t)i * 6u + 4u);
        PUSH32(esp, 0); sub_000BB440();
    }
    eax = se; esi = ss; edx = sd;
}

/* ── the occlusion fades (0x14F970 upper, 0x15BD70 lower): 16-byte
 * entries {s16 occluder (the dat's section 2), -, alpha, minimum, s8 area,
 * u8 clear}; clear of both fighters and the near plane brings an entry in,
 * else out, 0.1 a frame (1 on a camera cut). DOA2U leaves out a fighter
 * off the ground behind a wall (0x14B400 / FindNearestWallForFighter);
 * here off the ground (floor type over 14) is enough, as Koku An. ──── */
static void occ_fades(int s, uint32_t base, int n, int area, int cut)
{
    uint32_t slot = MEM8(A_STAGE_BANK_INDEX), dat = MEM32(0x5A0D74u + slot * 12u) /* rollback.491: the slot file's dat */, sec, nocc;
    float rate = cut ? 1.0f : 0.1f, fp[2][3];
    int use[2], p, i;
    if (!dat || memcmp((const void *)XBOX_PTR(dat), "LNK", 4) || MEM32(dat + 8) < 3) return;
    sec = dat + MEM32(dat + 0x10 + 2 * 4);
    nocc = MEM32(sec + 0x10);
    for (p = 0; p < 2; p++) {
        memcpy(fp[p], (const void *)XBOX_PTR(D2S_PLAYERS + (uint32_t)p * 0x68u + 4u), 12);
        use[p] = d2s_fighter_shown(p) && doa2u_stage_floor_type(s, area, fp[p][0], fp[p][2]) <= 14;
    }
    if (!use[0] && !use[1]) use[0] = use[1] = 1;   /* both left out: neither */
    for (i = 0; i < n; i++) {
        uint32_t e = base + (uint32_t)i * 16u;
        int occ = I16(e), ea = I8(e + 0xC);
        float a;
        if ((ea >= 0 && ea != area) || occ < 0 || (uint32_t)occ >= nocc) { F(e + 4) = 1.0f; continue; }
        U8(e + 0xD) = (uint8_t)d2s_occluder_clear(sec + MEM32(sec + 0x14 + (uint32_t)occ * 4u), &s_m0, fp, use);
        a = F(e + 4) + (U8(e + 0xD) ? rate : -rate);
        if (a > 1.0f) a = 1.0f;
        if (a < F(e + 8)) a = F(e + 8);
        F(e + 4) = a;
    }
}

/* ── the water: DOA2U's module on DOA3's copy (d2s_fx_water, as Island /
 * Burai Zenin). Aerial Gardens leaves DOA2U's own callbacks: its water is
 * the floor-6 cells (the pond, the basin), at the ground's height. ───── */
static uint32_t s_wcb_h, s_wcb_low;
static float ag_water_height(float x, float z)
{
    int s = d2s_current();
    /* the upper's water is level at 1.045 (0x1567E0); the lower's is still the ground (TODO 0x160750) */
    return s == D2S_AERIAL_DAY || s == D2S_AERIAL_NIGHT ? 1.045f : d2s_ground_height(x, z);
}
static int ag_water_cell(float x, float z)
{
    int s = d2s_current();
    return s >= 0 && doa2u_stage_floor_type(s, d2s_area(s), x, z) == 6;
}

/* ═══ the upper stage (day: 0x154C10) ═══════════════════════════════════ */
#define U_FADES   0x6E4ED0u   /* 26 occlusion fades */
#define U_CAMF    0x6E47E8u   /* 22 camera fades' alphas (0x54 apart; 0x14C810 sets them 1) */
#define U_RAIL    0x6E5130u   /* g_abAerialGardensUpperRailing: 25 x 0x24 {pos, rot +0x10, s16 fade +0x14, s16 pair +0x16, s16 piece +0x18, broken +0x1C, 1.0 +0x20} */
#define U_RAIL_PAIRS 0x6E57E0u   /* s16 objects: a piece's pair (+0 / +2), the broken stub (+8) */
#define U_RAIL_DEBRIS_OBJS 0x6E57A0u   /* 31 s16 */
#define U_DEBRIS  0xE0E208u   /* 31 x 0x38 {pos, -, vel +0x10, -, rx +0x20, rz +0x24 (degrees), drx +0x28, drz +0x2C, obj +0x30, life +0x34 (alpha)} */
#define U_HANG    0x6E5B38u   /* 2 hanging objects x 0x70 */
#define U_CYL     0xE0D8B8u   /* 4 cylinder occluders (0x14CEB0) */
static int s_rail_on;                /* 0xE0E8D0 */
static int s_rail_piece;             /* 0xE0E8D4 */
static uint8_t s_rp_break = 0xFF;    /* this frame's break (the replay's +0x45) */
static float up_alpha(void) { return F(U_CAMF + 0x54u) * F(U_CAMF); }   /* 0x6E483C * 0x6E47E8 */

/* 0x14CA60: the railing whole; the debris' objects */
static void rail_reset(void)
{
    uint32_t i;
    for (i = 0; i < 25; i++) {
        uint32_t e = U_RAIL + i * 0x24u;
        I16(e + 0x18) = (int16_t)i;
        U32(e + 0x1C) = 0;
        F(e + 0x20) = 1.0f;
    }
    for (i = 0; i < 31; i++) { U32(U_DEBRIS + i * 0x38u + 0x30u) = (uint32_t)(int32_t)I16(U_RAIL_DEBRIS_OBJS + i * 2u); F(U_DEBRIS + i * 0x38u + 0x34u) = 0.0f; }
    s_rail_on = 0;
}
/* CreateAerialGardensUpperRailingDebris 0x150130: 31 pieces thrown from
 * railing piece e, SE record 0x74 at it (y + 1), rumble 0x2B6 on both pads */
static void rail_debris(uint32_t e)
{
    D2SMat r;
    float dir[3] = { 0.0f, 0.0f, 1.0f }, pos[3];
    uint32_t i;
    d2s_m_ident(&d2s_w);
    d2s_w_rot_y(U32(e + 0x10));
    r = d2s_w;
    d2s_m_dir(&r, dir, dir);
    d2s_v3_norm(dir);
    s_rail_on = 1;
    for (i = 0; i < 31; i++) {
        uint32_t d = U_DEBRIS + i * 0x38u;
        float off[3], sc[3];
        sc[0] = F(0x6E54B8u + i * 0x10u); sc[1] = F(0x6E54BCu + i * 0x10u); sc[2] = F(0x6E54C0u + i * 0x10u);
        d2s_m_dir(&r, sc, off);
        F(d) = F(e) + off[0]; F(d + 4) = F(e + 4) + off[1]; F(d + 8) = F(e + 8) + off[2];
        F(d + 0x10) = ((d2s_rndf() - 0.5f) * 0.5f + dir[0]) * 0.05f;
        F(d + 0x14) = ((d2s_rndf() - 0.25f) * 0.1f + dir[1]) * 0.05f;
        F(d + 0x18) = (d2s_rndf() - 0.5f) * 0.025f + dir[2] * 0.05f;
        F(d + 0x20) = 0.0f; F(d + 0x24) = 0.0f;
        F(d + 0x28) = d2s_rndf() * 20.0f - 10.0f;
        F(d + 0x2C) = d2s_rndf() * 20.0f - 10.0f;
        F(d + 0x34) = 5.5f;
    }
    pos[0] = F(e); pos[1] = F(e + 4) + 1.0f; pos[2] = F(e + 8);
    d2s_se_trigger(0x74, pos);
    s_rumble_t = 0;
}
/* HandleAerialGardensUpperRailingBreak 0x1536D0: the debris' flight, and a
 * fall over the ring's railing (WallSplatState 4, DOA3's over-the-wall:
 * D2S_EV_OVER_WALL) breaks the piece nearest the fighter's wall point */
static void rail_debris_step(void)
{
    float st = d2s_time_step(), rp = d2s_replay() ? fabsf(st) - 1.0f : 0.0f;
    uint32_t i;
    if (!s_rail_on) return;
    for (i = 0; i < 31; i++) {
        uint32_t d = U_DEBRIS + i * 0x38u;
        float h;
        if (F(d + 0x34) <= 0.0f) continue;
        h = F(d) >= -22.5f ? d2s_ground_height(F(d), F(d + 8)) : -10.0f;
        if (F(d + 4) + 1.0f < h) {
            F(d + 4) = h - 1.0f;
            F(d + 0x10) *= 0.5f; F(d + 0x14) *= -0.75f; F(d + 0x18) *= 0.5f;
            F(d + 0x28) *= -0.8f; F(d + 0x2C) *= -0.8f;
        }
        F(d) += F(d + 0x10) * st; F(d + 4) += F(d + 0x14) * st; F(d + 8) += F(d + 0x18) * st;
        F(d + 0x20) += F(d + 0x28) * st; F(d + 0x24) += F(d + 0x2C) * st;
        F(d + 4) -= rp * 0.00272f;
        F(d + 0x14) -= st * 0.00272f;
        F(d + 0x34) -= st * 0.05f;
    }
}
static void rail_break_piece(int piece)
{
    uint32_t e;
    if (piece < 0 || piece >= 25) return;
    e = U_RAIL + (uint32_t)piece * 0x24u;
    s_rail_piece = I16(e + 0x18);
    U32(e + 0x1C) = 1;
    rail_debris(e);
    s_rp_break = (uint8_t)piece;
}
static void rail_break(int f)
{
    float q[3], best = 500.0f;
    int i, pick = -1;
    q[0] = MEMF(A_WALL_POINT + (uint32_t)f * 0x10u);
    q[1] = MEMF(D2S_PLAYERS + (uint32_t)f * 0x68u + 8u);
    q[2] = MEMF(A_WALL_POINT + (uint32_t)f * 0x10u + 8u);
    for (i = 0; i < 25; i++) {
        uint32_t e = U_RAIL + (uint32_t)i * 0x24u;
        float d[3], l;
        d[0] = q[0] - F(e); d[1] = q[1] - F(e + 4); d[2] = q[2] - F(e + 8);
        l = d2s_v3_len(d);
        if (l < best) { best = l; pick = i; }
    }
    if (pick >= 0) {
        rail_break_piece(pick);
        fprintf(stderr, TAG " railing piece %d broken by fighter %d\n", pick, f);
        fflush(stderr);
    }
}
/* 0x14FE30 (from 0x1503A0): the debris, then the 25 pieces; in a fight only
 * the first broken piece stays broken (DOA2U's sync byte +0x44) */
static void rail_draw(void)
{
    D2SMat base, rot;
    uint32_t i;
    int first = -1;
    float a = up_alpha();
    d2s_set_blend(0x302, 0x303);
    push_w();
    base = d2s_w;
    if (s_rail_on) {
        d2s_m_ident(&d2s_w);
        d2s_w_rot_y(U32(U_RAIL + (uint32_t)s_rail_piece * 0x24u + 0x10u));
        rot = d2s_w;
        for (i = 0; i < 31; i++) {
            uint32_t d = U_DEBRIS + i * 0x38u;
            if (F(d + 0x34) <= 0.0f) continue;
            d2s_w = base;
            d2s_w_translate(F(d), F(d + 4), F(d + 8));
            d2s_m_mul(&rot, &d2s_w, &d2s_w);
            d2s_w_rot_z((uint32_t)(int32_t)(F(d + 0x24) * 182.04445f) & 0xFFFFu);
            d2s_w_rot_x((uint32_t)(int32_t)(F(d + 0x20) * 182.04445f) & 0xFFFFu);
            opa(U32(d + 0x30), F(d + 0x34));
        }
    }
    for (i = 0; i < 25 && first < 0; i++) if (U32(U_RAIL + i * 0x24u + 0x1Cu)) first = (int)i;
    for (i = 0; i < 25; i++) U32(U_RAIL + i * 0x24u + 0x1Cu) = (int)i == first;
    for (i = 0; i < 25; i++) {
        uint32_t e = U_RAIL + i * 0x24u, pair = (uint32_t)(int32_t)I16(e + 0x16), o;
        d2s_w = base;
        tr_vec((const float *)P(e));
        d2s_w_rot_y(U32(e + 0x10));
        if (!U32(e + 0x1C)) {
            opa((uint32_t)I16(U_RAIL_PAIRS + pair * 2u), a);
            o = (uint32_t)I16(U_RAIL_PAIRS + 2u + pair * 2u);
        } else o = (uint32_t)I16(U_RAIL_PAIRS + 8u);
        opa(o, cam_a(U_CAMF, I16(e + 0x14)) * a);
    }
    pop_w();
}

/* the hanging objects (0x14CB30 reset, 0x150B90 sway, 0x150D30 draw); the
 * bone test that swings them (0x150660) is not ported (docs) */
static void hang_reset(void)
{
    int i;
    for (i = 0; i < 2; i++) {
        uint32_t h = U_HANG + (uint32_t)i * 0x70u;
        F(h + 0x3C) = 0.0f; F(h + 0x40) = 0.0f; F(h + 0x44) = 1.0f;   /* B */
        F(h + 0x4C) = 0.0f; F(h + 0x50) = 0.0f; F(h + 0x54) = 0.0f;   /* V */
        F(h + 0x2C) = 0.0f; F(h + 0x30) = 0.0f; F(h + 0x34) = 1.0f;   /* A = B */
        F(h + 0x38) = F(h + 0x48);
        U32(h + 0x6C) = 0;
    }
}
static void hang_sway(void)
{
    float ts = d2s_time_step();
    int i;
    for (i = 0; i < 2; i++) {
        uint32_t h = U_HANG + (uint32_t)i * 0x70u;
        float *A = (float *)P(h + 0x2C), *B = (float *)P(h + 0x3C), *V = (float *)P(h + 0x4C), bz = B[2];
        A[0] += (B[0] - A[0]) * ts * 0.1f;
        A[1] += (B[1] - A[1]) * ts * 0.1f;
        B[0] += ts * V[0]; B[1] += V[1] * ts; B[2] += V[2] * ts;
        A[2] += (bz - A[2]) * ts * 0.1f;
        V[0] *= 0.95f; V[1] *= 0.95f; V[2] *= 0.95f;
        d2s_v3_norm(A); d2s_v3_norm(B);
        V[0] += d2s_fx_sin16((int32_t)((0.0f - A[0]) * 10430.378f)) * ts * 0.0035f;
        V[1] += d2s_fx_sin16((int32_t)((0.0f - A[1]) * 10430.378f)) * ts * 0.0035f;
        V[2] += d2s_fx_sin16((int32_t)((1.0f - A[2]) * 10430.378f)) * ts * 0.0035f;
    }
}
static void hang_draw(void)
{
    float a = up_alpha(), k[2];
    uint32_t i;
    k[0] = F(0x6E4F24u) * a; k[1] = F(0x6E4F34u) * a;
    for (i = 0; i < 2; i++) {
        uint32_t v = 0x6E5C18u + i * 0x14u;
        at_stage();
        tr_vec((const float *)P(v));
        d2s_w_rot_y(U32(v + 0x10));
        if (a < 1.0f) d2s_draw_alpha(5, a); else op(5);
        opa(4, k[i]);
    }
    for (i = 0; i < 2; i++) {
        uint32_t h = U_HANG + i * 0x70u;
        at_stage();
        tr_vec((const float *)P(h));
        d2s_w_rot_z(U32(h + 0x28));
        d2s_w_rot_y(U32(h + 0x24));
        d2s_w_rot_x(U32(h + 0x20));
        if (F(h + 0x34) != 0.0f) {
            d2s_w_rot_y((uint32_t)d2s_atan16(F(h + 0x2C), F(h + 0x34)));
            d2s_w_rot_x((uint32_t)d2s_atan16(F(h + 0x30), F(h + 0x34)));
        }
        opa(6, k[i]);
    }
    at_stage();
}

/* 0x14C880: object 0x49, 12 faded objects (0x6E509C {obj, fade}), 2 more */
static void up_14c880(void)
{
    uint32_t i;
    at_stage();
    op(0x49);
    for (i = 0; i < 12; i++) { int fd = I16(0x6E509Eu + i * 4u); opa((uint32_t)I16(0x6E509Cu + i * 4u), occ_a(U_FADES, fd)); }
    for (i = 0; i < 2; i++) { int fd = I16(0x6E50CEu + i * 4u); opa((uint32_t)I16(0x6E50CCu + i * 4u), occ_a(U_FADES, fd)); }
}
/* 0x14C970: two objects faded by fade 16, each with its own floor */
static void up_14c970(void)
{
    float a0 = F(0x6E4FD4u), a;
    at_stage();
    a = a0 > F(0x6E50D8u) ? a0 : F(0x6E50D8u);
    opa((uint32_t)I16(0x6E50D4u), a);
    at_stage();
    a = a0 > F(0x6E50E0u) ? a0 : F(0x6E50E0u);
    opa((uint32_t)I16(0x6E50DCu), a);
}
/* 0x14CEB0 / 0x14CF00: 4 pillars and their tops faded by cylinder
 * occluders (ProcessCylinderOccluderFades); by night turned half round */
static void up_cyl_init(void)
{
    uint32_t i;
    for (i = 0; i < 4; i++) {
        uint32_t c = U_CYL + i * 0x20u;
        memcpy(P(c), P(0x6E5C98u + i * 0x14u), 16);
        F(c + 0x10) = 5.0f; F(c + 0x14) = 1.0f; F(c + 0x18) = 1.0f;
    }
}
static void up_14cf00(uint32_t o0, uint32_t o1, int night, int cut)
{
    D2SMat m = d2s_w;
    uint32_t i;
    d2s_fx_cyl_fades((D2SFxCyl *)(void *)P(U_CYL), 4, 0, cut);
    for (i = 0; i < 4; i++) {
        uint32_t v = 0x6E5C98u + i * 0x14u;
        float a = F(U_CYL + i * 0x20u + 0x18u);
        d2s_w = m;
        tr_vec((const float *)P(v));
        d2s_w_rot_y(U32(v + 0x10) + (night ? 0x8000u : 0u));
        op(o0);
        if (a < 1.0f) d2s_draw_alpha(o1, a > 0.0f ? a : 0.0f); else op(o1);
    }
    d2s_w = m;
}
/* 0x14D040(obj, only_on): 3 instances from 0x6E5CF8 */
static void up_14d040(uint32_t obj)
{
    D2SMat m = d2s_w;
    uint32_t i;
    for (i = 0; i < 3; i++) {
        uint32_t v = 0x6E5CF8u + i * 0x18u;
        d2s_w = m;
        tr_vec((const float *)P(v - 0x10u));
        d2s_w_rot_y(U32(v));
        op(obj);
    }
    d2s_w = m;
}
/* 0x14D470 / 0x14D4E0: 3 turning objects (0x6E6F40 {obj, -, -, -, spin,
 * angle, pos}), UV scrolls of objects 3 and 0x5D, objects 0x88 / 7 */
static void up_spin_init(void)
{
    uint32_t i;
    for (i = 0; i < 3; i++) { U32(0x6E6F48u + i * 0x1Cu) = 0; rflags((uint32_t)I16(0x6E6F40u + i * 0x1Cu), 1); }
    rflags(0x88, 1); rflags(7, 1);
}
static void up_14d4e0(int live)
{
    uint32_t i;
    if (live) {
        float st = d2s_time_step();
        for (i = 0; i < 3; i++) I32(0x6E6F48u + i * 0x1Cu) += I32(0x6E6F44u + i * 0x1Cu);
        d2s_fx_uv_scroll(d2s_obj_at(3), 0.0f, st * -0.0005f);
        d2s_fx_uv_scroll(d2s_obj_at(0x5D), st * 0.00025f, 0.0f);
    }
    at_stage();
    ex700(0x88, 1.0f); ex700(7, 1.0f);
    for (i = 0; i < 3; i++) {
        uint32_t r = 0x6E6F48u + i * 0x1Cu;
        at_stage();
        tr_vec((const float *)P(r + 4u));
        d2s_w_rot_y(U32(r));
        ex700((uint32_t)I16(r - 8u), 1.0f);
    }
    at_stage();
    ex700(3, 1.0f); ex700(0x5D, 1.0f);
}
/* 0x1514D0: 8 objects (0x6E5E90 {obj, fade}) on the camera fades */
static void up_1514d0(void)
{
    float k = up_alpha();
    uint32_t i;
    at_stage();
    for (i = 0; i < 8; i++) opa((uint32_t)I16(0x6E5E90u + i * 4u), occ_a(U_FADES, I16(0x6E5E92u + i * 4u)) * k);
}
/* 0x150F70: the area's balustrades and arches */
static void up_150f70(int area)
{
    float a = up_alpha(), k;
    uint32_t i;
    at_stage();
    if (a < 1.0f) {
        if (area != 0) d2s_draw_alpha(0x1A, a);
        for (i = 0; i < 2; i++) d2s_draw_alpha((uint32_t)I16(0x6E5C8Cu + i * 2u), a);
        k = a > 1.0f ? 1.0f : a < 0.25f ? 0.25f : a;
        d2s_draw_alpha(0x1F, k);
    } else {
        if (area != 0) op(0x1A);
        for (i = 0; i < 2; i++) op((uint32_t)I16(0x6E5C8Cu + i * 2u));
        op(0x1F);
    }
    opa(0x1D, F(0x6E4EF4u));
    for (i = 0; i < 2; i++) op((uint32_t)I16(0x6E5C78u + i * 2u));
    for (i = 0; i < 4; i++) opa((uint32_t)I16(0x6E5C7Cu + i * 4u), occ_a(U_FADES, I16(0x6E5C7Eu + i * 4u)));
    opa((uint32_t)I16(0x6E5C90u), cam_a(U_CAMF, I16(0x6E5C92u)) * a);
}
/* 0x151190 (from extra effect 1): the fountain's layers */
static void up_151190(void)
{
    static const uint8_t k_a[10] = { 8, 9, 0xB, 0xC, 0xE, 0xF, 0x11, 0x12, 0x14, 0x15 }, k_b[5] = { 10, 0xD, 0x10, 0x13, 0x16 };
    float a = F(0xE0E9D8u);
    int i;
    at_stage();
    d2s_set_blend(0x302, 0x303);
    ex700(0x9A, 1.0f); ex700(0x99, 1.0f);
    if (!(a < 1.0f)) a = 1.0f;
    for (i = 0; i < 10; i++) ex700(k_a[i], a);
    d2s_set_blend(0x302, 1);
    for (i = 0; i < 5; i++) ex700(k_b[i], a);
    d2s_set_blend(0x302, 0x303);
    ex700(0x96, F(0x6E5064u) < 1.0f ? F(0x6E5064u) : 1.0f);
    ex700(0x97, F(0x6E5064u) < 1.0f ? F(0x6E5064u) : 1.0f);
}
/* 0x14D2F0 / 0x14D3E0: 4 objects (0x6E6F2C {obj, s8 fade}), depth writes
 * by area */
static void up_14d2f0(int area, int mode)
{
    uint32_t i;
    for (i = 0; i < 4; i++) {
        uint32_t o = (uint32_t)I16(0x6E6F2Cu + i * 4u);
        int fd = I8(0x6E6F2Eu + i * 4u);
        at_stage();
        rflags(o, mode ? mode : (area == 0 ? 2 : 1));
        ex700(o, fd < 0 ? 1.0f : occ_a(U_FADES, fd));
    }
}
/* 0x152990: object 0xA5 (0x6E7AA8 pose; its ambient motion 0x153F20 is
 * not ported) under the stage's second lights 0x6E7920 */
static void up_152990(void)
{
    float h;
    at_stage();
    tr_vec((const float *)P(0x6E7AA8u));
    if (F(0x6E7AC0u) == 0.0f) d2s_w_rot_y(F(0x6E7AB8u) >= 0.0f ? 0x4000u : 0xFFFFC000u);
    else d2s_w_rot_y((uint32_t)d2s_atan16(F(0x6E7AB8u), F(0x6E7AC0u)));
    h = sqrtf(F(0x6E7AC0u) * F(0x6E7AC0u) + F(0x6E7AB8u) * F(0x6E7AB8u));
    d2s_w_rot_x((uint32_t)d2s_atan16(0.0f - F(0x6E7ABCu), h));
    d2s_w_rot_z(U32(0x6E7A94u));
    op(0xA5);
}
static void lights_stage(int s)
{
    const D2SStageTables *t = d2s_tables(s);
    if (t) d2s_apply_lights(t->lights, 0);
}

/* ═══ the upper stage's effects (rollback.495: the rest of 0x154C10) ════ */
uint32_t xbox_HeapAllocHigh(uint32_t size, uint32_t alignment);
static int frozen(int live) { return !live || MEM8(A_PAUSED) == 1; }   /* StageAnimFrozen */
static D2SMat s_bb;   /* 0xE0DB40: the camera billboard (0x14C770) */

/* ── the camera fades (0x14C810 init, 0x14F5B0): 22 wall quads 0x54 apart
 * at 0x6E4798 {-, A +4, -, B +0x14, -, box x +0x24..+0x28, z +0x2C..+0x30,
 * height +0x34, test +0x38 (StageMath_PointInBoxXZY 0x17D380), u8 flags
 * +0x3C (bits 0-1 the side, 2-3 the areas), u8 floor +0x3D, plane +0x40,
 * alpha +0x50}. A quad on the line from a near-plane corner of the view
 * (NDC +-1.25) to a shown fighter's bone 0 fades out, else in; 0.1 a
 * frame, 1 on a cut. ──────────────────────────────────────────────────── */
#define U_CAMB 0x6E4798u
#define X_BOX_TEST 0x17D380u
static void camf_init(void)
{
    uint32_t i;
    for (i = 0; i < 22; i++) {
        uint32_t b = U_CAMB + i * 0x54u;
        float c[3];
        F(b + 0x50) = 1.0f;
        c[0] = F(b + 4); c[1] = F(b + 8) - F(b + 0x34); c[2] = F(b + 0xC);
        d2s_plane3((float *)P(b + 0x40), (const float *)P(b + 4), (const float *)P(b + 0x14), c);
    }
}
static int camf_box(uint32_t b, const float *p)
{
    return F(b + 0x24) < p[0] && p[0] < F(b + 0x28) && F(b + 0x2C) < p[2] && p[2] < F(b + 0x30) &&
           p[1] < F(b + 8) && F(b + 8) - F(b + 0x34) < p[1];
}
static void camf_update(int area, int cut)
{
    static const float k_ndc[3][2] = { { 1.25f, -1.25f }, { -1.25f, -1.25f }, { 1.25f, 1.25f } };
    D2SMat vp, pr, inv;
    float corner[3][3], bone[2][3], rate = cut ? 1.0f : 0.1f;
    int shown[2], k, f;
    uint32_t i;
    memcpy(vp.m, d2s_view, 64);
    memcpy(pr.m, d2s_proj, 64);
    d2s_m_mul(&vp, &pr, &vp);
    if (!d2s_m_inverse(&vp, &inv)) return;
    for (k = 0; k < 3; k++) {
        float v[3];
        v[0] = k_ndc[k][0]; v[1] = k_ndc[k][1]; v[2] = 0.0f;
        if (!d2s_m_project(&inv, v, corner[k])) memcpy(corner[k], d2s_eye, 12);
    }
    for (f = 0; f < 2; f++) { shown[f] = d2s_fighter_shown(f); d2s_bone_pos(f, 0, bone[f]); }
    for (i = 0; i < 22; i++) {
        uint32_t b = U_CAMB + i * 0x54u;
        const float *pl = (const float *)P(b + 0x40);
        int flags = U8(b + 0x3C), hit = 0;
        float a;
        if (((1 << (area & 0x1F)) & ((flags >> 2) & 3)) != 0)
            for (f = 0; f < 2 && !hit; f++) {
                if (!shown[f]) continue;
                for (k = 0; k < 3 && !hit; k++) {
                    float dir[3], p[3], cp[3], bp[3], side;
                    d2s_v3_sub(bone[f], corner[k], dir);
                    if (!d2s_plane_line(p, pl, corner[k], dir)) continue;
                    d2s_v3_sub(corner[k], p, cp); d2s_v3_sub(bone[f], p, bp);
                    if (d2s_v3_dot(cp, bp) > 0.0f) continue;
                    side = d2s_v3_dot(bp, pl);
                    if ((flags & 3) == 1 && side < 0.0f) continue;
                    if ((flags & 3) == 2 && side > 0.0f) continue;
                    if (U32(b + 0x38) == X_BOX_TEST && camf_box(b, p)) hit = 1;
                }
            }
        a = F(b + 0x50) + (hit ? -rate : rate);
        if (U8(b + 0x3D) == 0) a = d2s_clampf(a, 0.0f, 1.0f);
        else if (U8(b + 0x3D) == 1) a = d2s_clampf(a, 0.25f, 1.0f);
        F(b + 0x50) = a;
    }
}

/* ── 0x151570(objects): the ring's posts (table *0x6E6EF8, s16 count
 * 0x6E6EFC, entries 0x1C {pos, -, rot y +0x10, s16 fades +0x14 / +0x16}):
 * objects[*0x6E6EFE] at the camera fades' alpha, objects[*0x6E6F00] at the
 * larger of its two fades (a fade < 0: none; both none: 1) ──────────────── */
static float camf_or(int idx, int *neg)
{
    if (idx < 0) { (*neg)++; return 0.0f; }
    if (idx < 0x16) return cam_a(U_CAMF, idx);
    return F(0xE0E9B0u + (uint32_t)(idx - 0x16) * 4u);
}
static void up_151570(void)
{
    static const uint16_t k_objs[4] = { 99, 0x67, 0x68, 0x69 };
    uint32_t tbl = U32(0x6E6EF8u);
    int n = I16(0x6E6EFCu), ia = I16(0x6E6EFEu), ib = I16(0x6E6F00u), i;
    float a = up_alpha();
    if (ib < 0 || ib > 3 || n <= 0 || n > 64) return;
    for (i = 0; i < n; i++) {
        uint32_t e = tbl + (uint32_t)i * 0x1Cu;
        int neg = 0;
        float fa, fb, v;
        at_stage();
        tr_vec((const float *)P(e));
        d2s_w_rot_y(U32(e + 0x10));
        if (ia >= 0 && ia <= 3) opa(k_objs[ia], a);
        fa = camf_or(I16(e + 0x14), &neg);
        fb = camf_or(I16(e + 0x16), &neg);
        v = neg < 2 ? (fa > fb ? fa : fb) : 1.0f;
        opa(k_objs[ib], v * a);
    }
    at_stage();
}

/* ── morph-block copies (0x5DA10): a block's header and destination lists
 * copied, the keys shared, so a second object morphs from the same keys
 * (demonschurch.c's flyers_load) ──────────────────────────────────────── */
static uint32_t morph_copy(uint32_t sec, uint32_t blk, uint32_t *buf, uint32_t *size)
{
    uint32_t need, d, at;
    int i;
    need = 0x1Cu + (MEM32(blk + 8u) + MEM32(blk + 0xCu)) * 4u;
    if (need > 0x40000u) return 0;
    if (!*buf || *size < need) { *buf = xbox_HeapAllocHigh(need, 16); *size = need; }
    if (!*buf || *buf < sec) return 0;   /* above the section (D2SFxMorph.rel) */
    d = *buf; at = d + 0x1Cu;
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
    return d;
}
static uint32_t apv_block(unsigned k, uint32_t *sec)   /* DOA2U's *(dat[k] + 8): section k's block */
{
    uint32_t s = d2s_fx_dat_section(k);
    *sec = s;
    return s && MEM32(s) == 0x767061u ? s + MEM32(s + 8u) : 0;   /* "apv" */
}

/* ── the swinging baskets (0x14DCF0 copies, 0x14DD70 init, 0x14DF50,
 * 0x151EB0): 8 records 0x24 apart at 0x6E74E0 {pos, -, rot y +0x10, s16
 * fade +0x14, u16 phase +0x16, x / y / z degrees +0x18}; objects 0x6E7600
 * {8 baskets, the post (8), the arm (9)}. The baskets' morph runs 6 keys
 * over the phase. DOA2U copies section 4's block twice only, so baskets 3-7
 * have no morph (their runtimes' blocks are empty there too). ────────── */
#define U_SWING  0x6E74E0u
#define U_SWING_OBJS 0x6E7600u
static D2SFxMorph s_swing_m[8];
static uint32_t s_swing_copy[2], s_swing_buf[2], s_swing_size[2];
static void swing_load(void)
{
    uint32_t sec, blk = apv_block(4, &sec);
    int c;
    s_swing_copy[0] = s_swing_copy[1] = 0;
    if (!blk) return;
    for (c = 0; c < 2; c++) s_swing_copy[c] = morph_copy(sec, blk, &s_swing_buf[c], &s_swing_size[c]);
}
static void swing_init(void)
{
    uint32_t sec, blk = apv_block(4, &sec), i;
    for (i = 0; i < 8; i++) {
        uint32_t r = U_SWING + i * 0x24u, b = i == 0 ? blk : i <= 2 ? s_swing_copy[i - 1] : 0;
        F(r + 0x18) = 20.0f; F(r + 0x1C) = -60.0f; F(r + 0x20) = 0.0f;
        U16(r + 0x16) = (uint16_t)(i * 20u);
        d2s_fx_morph_prepare(&s_swing_m[i], b, d2s_obj_at(U16(U_SWING_OBJS + i * 2u)), 0, sec);
    }
}
static float swing_sin(int ph, int period) { return d2s_fx_sin16((((ph % period) * 0x168) / period) * 0x10000 / 0x168); }
static void swing_step(int live)
{
    int st = (int)d2s_time_step();
    uint32_t i;
    if (frozen(live)) return;
    for (i = 0; i < 8; i++) {
        uint32_t r = U_SWING + i * 0x24u;
        D2SFxMorph *m = &s_swing_m[i];
        int ph = (st + 0xFD20 + (int)U16(r + 0x16)) % 0xFD20, k;
        float fr;
        U16(r + 0x16) = (uint16_t)ph;
        F(r + 0x18) = swing_sin(ph, 300) * 10.0f + 20.0f;
        F(r + 0x1C) = swing_sin(ph, 0x1E0) * 10.0f - 60.0f;
        F(r + 0x20) = swing_sin(ph, 0x78) * 5.0f;
        if (!m->block || !MEM32(m->block + 8u)) continue;
        k = ph / 6;
        fr = (float)(ph % 6) * 0.16666667f;
        m->key_a = d2s_fx_morph_key(m, k % 6);
        m->key_b = d2s_fx_morph_key(m, (k + 1) % 6);
        m->w_a = 1.0f - fabsf(fr); m->w_b = fr; m->w_0 = 0.0f;
        m->model = d2s_obj_at(U16(U_SWING_OBJS + i * 2u));
        m->dirty = 1;
        d2s_fx_morph_apply(m);
    }
}
static void swing_draw(void)
{
    uint32_t i;
    for (i = 0; i < 8; i++) {
        uint32_t r = U_SWING + i * 0x24u;
        int fi = I16(r + 0x14);
        float a = fi < 0 ? 1.0f : cam_a(U_CAMF, fi);
        if (fi == 0) a *= F(0x6E483Cu);
        at_stage();
        tr_vec((const float *)P(r));
        opa(U16(U_SWING_OBJS + 16u), a);
        d2s_w_rot_y(d2s_deg16(F(r + 0x1C)));
        d2s_w_rot_x(d2s_deg16(F(r + 0x18)));
        d2s_w_rot_z(d2s_deg16(F(r + 0x20)));
        d2s_w_rot_y(U32(r + 0x10));
        opa(U16(U_SWING_OBJS + 18u), a);
        opa(U16(U_SWING_OBJS + i * 2u), a);
    }
    at_stage();
}

/* ── the three birds (0x14E290 copies, 0x153D80 init, 0x152410, 0x152640
 * under the lights 0x6E7920): figure-eight flights round 0x6E7890 {centre,
 * -, radius +0x10, rot y +0x14} (0x18 apart), objects 0x6E78D8; wing
 * states 0x6E78E4 {frames, -, callback, -} (0x14E220: sin(t 6 deg) 0.15,
 * 0x14E260: sin(t 12 deg)) on section 3's morph (two copies) ─────────── */
#define X_BIRDS     0x6E7890u
#define X_BIRD_OBJS 0x6E78D8u
#define X_BIRD_ANIM 0x6E78E4u
#define X_WING_A    0x14E220u
#define X_WING_B    0x14E260u
typedef struct {
    float pos[4], ahead[4], vel[4], pvel[4], centre[3], radius, scale, w, t;
    int32_t ph0, ph1, sp0, sp1, state, dur;
    uint32_t ry, cb;
    uint16_t obj;
} AgBird;
static AgBird s_bird[3];
static D2SFxMorph s_bird_m[3];
static uint32_t s_bird_copy[2], s_bird_buf[2], s_bird_size[2];
static void bird_load(void)
{
    uint32_t sec, blk = apv_block(3, &sec);
    int c;
    s_bird_copy[0] = s_bird_copy[1] = 0;
    if (!blk) return;
    for (c = 0; c < 2; c++) s_bird_copy[c] = morph_copy(sec, blk, &s_bird_buf[c], &s_bird_size[c]);
}
static void bird_pick(AgBird *b, int st)
{
    b->state = st;
    b->dur = I32(X_BIRD_ANIM + (uint32_t)st * 16u);
    b->t = 0.0f;
    b->cb = U32(X_BIRD_ANIM + (uint32_t)st * 16u + 8u);
}
static void bird_step(int live)
{
    float stp = d2s_time_step();
    int i, k;
    if (frozen(live)) return;
    for (i = 0; i < 3; i++) {
        AgBird *b = &s_bird[i];
        D2SFxMorph *m = &s_bird_m[i];
        float w;
        memcpy(b->pvel, b->vel, 16);
        memcpy(b->vel, b->pos, 16);
        b->pos[0] = d2s_fx_sin16(b->ph1) * b->radius * 2.0f;
        b->pos[1] = d2s_fx_cos16(b->ph0) * 15.0f;
        b->pos[2] = d2s_fx_sin16(b->ph1 * 2) * b->radius;
        b->ahead[0] = d2s_fx_sin16(b->ph1 + b->sp1 * 0x14) * b->radius * 2.0f;
        b->ahead[1] = d2s_fx_cos16(b->ph0 + b->sp0 * 0x14) * 15.0f;
        b->ahead[2] = d2s_fx_sin16((b->ph1 + b->sp1 * 0x14) * 2) * b->radius;
        for (k = 0; k < 4; k++) b->vel[k] = b->pos[k] - b->vel[k];
        b->ph0 = ((int32_t)((float)b->sp0 * stp) + b->ph0) & 0xFFFF;
        b->ph1 = ((int32_t)((float)b->sp1 * stp) + b->ph1) & 0xFFFF;
        b->t += stp;
        if (b->t <= 0.0f || (float)b->dur <= b->t) bird_pick(b, b->state < 2 ? (int)(d2s_fx_rand() & 3u) : (int)(d2s_fx_rand() & 1u));
        w = b->cb == X_WING_A ? d2s_fx_sin16((int32_t)(b->t * 6.0f * 182.04444f) & 0xFFFF) * 0.15f
          : b->cb == X_WING_B ? d2s_fx_sin16((int32_t)(b->t * 12.0f * 182.04444f) & 0xFFFF) : 0.0f;
        b->w = w;
        if (!m->block) continue;
        m->w_a = w < 0.0f ? -w : 0.0f;
        m->w_b = 1.0f - fabsf(w);
        m->w_0 = w < 0.0f ? 0.0f : w;
        m->model = d2s_obj_at(b->obj);
        m->dirty = 1;
        d2s_fx_morph_apply(m);
    }
}
static void bird_init(void)
{
    uint32_t sec, blk = apv_block(3, &sec);
    int i;
    for (i = 0; i < 3; i++) {
        AgBird *b = &s_bird[i];
        D2SFxMorph *m = &s_bird_m[i];
        uint32_t e = X_BIRDS + (uint32_t)i * 0x18u;
        int sg = (i & 1) ? 1 : -1;
        memset(b, 0, sizeof *b);
        b->centre[0] = F(e); b->centre[1] = F(e + 4); b->centre[2] = F(e + 8);
        b->ry = U32(e + 0x14);
        b->radius = F(e + 0x10);
        b->ph1 = (int32_t)(d2s_fx_rand() & 0xFFFFu);
        b->scale = 1.0f;
        b->sp0 = sg * 0x20; b->sp1 = sg * 0x18;
        b->obj = U16(X_BIRD_OBJS + (uint32_t)i * 2u);
        bird_pick(b, (int)(d2s_fx_rand() & 3u));
        d2s_fx_morph_prepare(m, i == 0 ? blk : s_bird_copy[i - 1], d2s_obj_at(b->obj), 0, sec);
        if (m->block) { m->key_a = d2s_fx_morph_key(m, 0); m->key_b = d2s_fx_morph_key(m, 1); m->key_0 = d2s_fx_morph_key(m, 2); }
    }
    bird_step(1);
    bird_step(1);
}
static void bird_draw(void)
{
    static const float k_fwd[3] = { 0.0f, 0.0f, 1.0f }, k_left[3] = { -1.0f, 0.0f, 0.0f };
    int i;
    for (i = 0; i < 3; i++) {
        AgBird *b = &s_bird[i];
        float p0[3], p1[3], d[3], u[3], h, y, pitch, dir[3], dt, k;
        at_stage();
        tr_vec(b->centre);
        d2s_w_rot_y(b->ry);
        d2s_m_point(&d2s_w, b->pos, p0);
        d2s_m_point(&d2s_w, b->ahead, p1);
        tr_vec(b->pos);
        if (b->vel[2] == 0.0f) d2s_w_rot_y(b->vel[0] <= 0.0f ? 0xFFFFC000u : 0x4000u);
        else d2s_w_rot_y((uint32_t)d2s_atan16(b->vel[0], b->vel[2]));
        d2s_v3_sub(p1, p0, d);
        d2s_v3_unit(d, u);
        h = d2s_clampf(sqrtf(u[2] * u[2] + u[0] * u[0]), 0.0f, 0.5f);
        y = d2s_clampf(u[1], -0.5f, 0.5f);
        pitch = h == 0.0f ? 0.0f : (y / h) * 45.0f;
        d2s_w_rot_x(d2s_deg16(0.0f - pitch));
        u[1] = 0.0f;
        d2s_v3_norm(u);
        d2s_m_dir(&d2s_w, k_fwd, dir);
        dt = d2s_v3_dot(dir, u);
        k = 0.0f < dt ? 1.0f - dt : 1.0f;
        d2s_m_dir(&d2s_w, k_left, dir);
        d2s_w_rot_z(d2s_deg16((d2s_v3_dot(dir, u) <= 0.0f ? -1.0f : 1.0f) * k * 90.0f));
        d2s_w_scale3(b->scale, b->scale, b->scale);
        op(b->obj);
    }
    at_stage();
}

/* ── UV scrolls: the waterfalls 0x3E-0x41 (0x14D830) and the fountain
 * 0x99-0x9C, 8-0x16 (0x14CBA0, speed 0x6E8004) ─────────────────────────── */
static void up_14d830(int live)
{
    float st = d2s_time_step();
    if (frozen(live)) return;
    d2s_fx_uv_scroll(d2s_obj_at(0x3E), st * 0.0082f, 0.0f);
    d2s_fx_uv_scroll(d2s_obj_at(0x3F), st * 0.01f, 0.0f);
    d2s_fx_uv_scroll(d2s_obj_at(0x40), 0.0f, st * -0.0225f);
    d2s_fx_uv_scroll(d2s_obj_at(0x41), 0.0f, st * -0.01125f);
}
static void up_14cba0(int live)
{
    static const uint8_t k_o[15] = { 8, 9, 10, 0xB, 0xC, 0xD, 0xE, 0xF, 0x10, 0x11, 0x12, 0x13, 0x14, 0x15, 0x16 };
    static const float k_v[15] = { -0.002f, -0.005f, -0.006f, -0.003f, -0.005f, -0.006f, -0.0015f, -0.003f,
                                   -0.0035f, -0.0015f, -0.0035f, -0.004f, -0.0015f, -0.004f, -0.0045f };
    float st = d2s_time_step(), k = F(0x6E8004u);
    int i;
    if (frozen(live)) return;
    d2s_fx_uv_scroll(d2s_obj_at(0x99), 0.0f, st * -0.0045f);
    d2s_fx_uv_scroll(d2s_obj_at(0x9A), 0.0f, st * -0.003f);
    d2s_fx_uv_scroll(d2s_obj_at(0x9B), 0.0f, st * -0.0075f);
    d2s_fx_uv_scroll(d2s_obj_at(0x9C), 0.0f, st * -0.005f);
    for (i = 0; i < 15; i++) d2s_fx_uv_scroll(d2s_obj_at(k_o[i]), 0.0f, k * st * k_v[i]);
}
/* 0x14D930: the waterfalls. The bump-distortion surface 0x95 between
 * 0x26C980 / 0x26CFE0 is the shared StageFx distortion pass, not ported
 * (Great Wall's too: GREATWALL_PORT.md 5 #18), so it is not drawn. */
static void up_14d930(void)
{
    at_stage();
    d2s_set_blend(0x302, 0x303);
    ex700(0x3E, 1.0f); ex700(0x3F, 1.0f); ex700(0x41, 1.0f); ex700(0x40, 1.0f);
}

/* ── the fighters' bone lines (DOA2U's g_abFighterBoneLines: {this frame,
 * last frame} per bone, as island.c reads them) ──────────────────────── */
static float s_bl_now[2][32][3], s_bl_prev[2][32][3];
static int s_bl_ok;
static void bonelines_step(void)
{
    int f, b;
    for (f = 0; f < 2; f++)
        for (b = 0; b < 32; b++) {
            memcpy(s_bl_prev[f][b], s_bl_now[f][b], 12);
            d2s_bone_pos(f, b, s_bl_now[f][b]);
        }
    if (!s_bl_ok) { memcpy(s_bl_prev, s_bl_now, sizeof s_bl_now); s_bl_ok = 1; }
}

/* ── the pond's splashes (0x154950 -> 0x154560, 0x152E00, 0x1532D0,
 * 0x14ED90; drawn by 0x14E9E0 / 0x14EE80): island.c's system (the same
 * DOA2U code), the water at 1.045 (0x1567E0), DOA2U's six bones 0x6E7FF4,
 * the rings object 0x9F (0x14E950), the drops 0x6E7FFC {points, object},
 * their textures 0x6E8000, the points 0x6E7FD8. The third pool (0x14EBA0 /
 * 0x153130) has no spawner in DOA2.xbe: left out. ───────────────────── */
#define AG_WATER_Y 1.045f
#define X_SPL_BONES 0x6E7FF4u
#define X_DROP_OBJS 0x6E7FFCu
#define X_DROP_TEX  0x6E8000u
#define X_DROP_PTS  0x6E7FD8u
#define A_RINGS     0x9BB908u   /* DOA3's water module: 12 bone-height rings, 0xF8 each */
typedef struct { float p[3], v[3], a, amax, s, sy; int16_t life, rot; int8_t spin; } AgRing;
typedef struct { float p[3], v[3], s, a; uint16_t type; int16_t life; } AgDrop;
static AgRing s_ring[100];
static AgDrop s_drop[200];
static uint32_t s_pts_buf;
static int wet(int t) { return t == 6 || t == 9 || t == 5; }
static int floor_up(float x, float z) { return doa2u_stage_floor_type(D2S_AERIAL_DAY, d2s_area(D2S_AERIAL_DAY), x, z); }
static void rings_spawn(const float *c)
{
    int n;
    for (n = 0; n < 12; n++) {
        int i, best = 0;
        int16_t m = 0x7FFF;
        AgRing *r;
        float d, s, co, ry;
        int32_t a;
        for (i = 0; i < 100 && s_ring[i].life >= 1; i++) ;
        if (i >= 100) { for (i = 0; i < 100; i++) if (s_ring[i].life < m) { m = s_ring[i].life; best = i; } i = best; }
        r = &s_ring[i];
        ry = d2s_rndf();
        d = d2s_rndf() * 0.02f + 0.04f;
        a = (int32_t)((float)(int)(d2s_fx_rand() % 0x168u) * 182.04445f);
        co = d2s_fx_cos16(a); s = d2s_fx_sin16(a);
        r->p[0] = s * d + c[0];
        r->p[1] = c[1] + ((ry - 0.5f) * 0.0f - 0.15f);
        r->p[2] = co * d + c[2];
        r->v[1] = d2s_rndf() * 0.004f + 0.012f;
        d = d2s_rndf() * 0.01f + 0.1f;
        r->v[0] = (r->p[0] - c[0]) * d;
        r->v[2] = (r->p[2] - c[2]) * d;
        r->a = 0.2f;
        { float q = d2s_rndf(); r->amax = q * q * 0.7f + 0.3f; }
        r->life = (int16_t)(d2s_fx_rand() % 0x1Fu + 0xF);
        r->s = 0.5f;
        r->sy = d2s_rndf() * 0.0f + 0.3f;
        r->spin = (d2s_fx_rand() & 1u) ? -1 : 1;
        r->rot = 0;
    }
}
static void drops_spawn(const float *c, const float *v, int count)
{
    float l = d2s_v3_dot(v, v);
    if (1e-05f < l) l = sqrtf(l);
    while (count-- > 0) {
        int i, best = 0;
        int16_t m = 0x7FFF;
        AgDrop *d;
        float sp;
        int32_t a1, a2;
        for (i = 0; i < 200 && s_drop[i].life >= 1; i++) ;
        if (i >= 200) { for (i = 0; i < 200; i++) if (s_drop[i].life < m) { m = s_drop[i].life; best = i; } i = best; }
        d = &s_drop[i];
        sp = (d2s_rndf() + 0.4f) * l;
        memcpy(d->p, c, 12);
        memcpy(d->v, v, 12);
        d->type = (uint16_t)(d2s_fx_rand() & 1u);
        a1 = (int32_t)(d2s_fx_rand() << 1);
        a2 = (int32_t)(d2s_fx_rand() << 1);
        d->v[0] = d2s_fx_cos16(a1) * d2s_fx_sin16(a2) * sp + d->v[0];
        d->v[1] = d2s_fx_sin16(a1) * sp + d->v[1];
        d->v[2] = d2s_fx_cos16(a1) * d2s_fx_cos16(a2) * sp + d->v[2];
        d->s = (d2s_rndf() - 0.5f) * 1.4f + 0.4f;
        d->a = (d2s_fx_rand() & 1u) ? 0.3f : 1.0f;
        d2s_fx_rand();
        d->life = 20;
    }
}
/* the max of the bone's height ring over the last second (0x27DB10 on
 * DOA3's own rings, as island.c) */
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
static void splash_spawn(void)   /* 0x154560 (DOA2U lowers Tengu's line by 0.1: no Tengu in DOA3) */
{
    int f, j;
    for (f = 0; f < 2; f++) {
        if (!d2s_fighter_shown(f)) continue;
        for (j = 0; j < 6; j++) {
            int bi = U8(X_SPL_BONES + (uint32_t)j) & 31;
            const float *b = s_bl_now[f][bi], *p = s_bl_prev[f][bi];
            float c[3];
            if (wet(floor_up(p[0], p[2])) && AG_WATER_Y < b[1] && p[1] <= AG_WATER_Y) {
                c[0] = b[0]; c[1] = AG_WATER_Y; c[2] = b[2];
                rings_spawn(c);
            }
            if (wet(floor_up(b[0], b[2])) && b[1] < AG_WATER_Y && AG_WATER_Y < p[1]) {
                float h = (ring_max(f, j) - AG_WATER_Y) + 1.0f, v[3], l;
                c[0] = b[0]; c[1] = AG_WATER_Y; c[2] = b[2];
                if (1.2f < h) {
                    v[0] = b[0] - p[0]; v[2] = b[2] - p[2]; v[1] = 0.0f;
                    l = sqrtf(v[0] * v[0] + v[2] * v[2]);
                    if (0.075f < l) { v[0] *= 0.075f / l; v[2] *= 0.075f / l; }
                    v[0] *= 0.33f; v[1] = (h * 0.0625f * 0.1f + 0.05f) * 0.33f; v[2] *= 0.33f;
                    l = d2s_v3_len(v);
                    if (0.12f < l) { l = 0.12f / l; v[0] *= l; v[1] *= l; v[2] *= l; }
                    drops_spawn(c, v, (int)((h * 0.125f + 1.0f) * 64.0f));
                    c[1] = AG_WATER_Y + 1e-05f;
                    rings_spawn(c);
                }
            }
        }
    }
}
static void splash_update(int live)   /* 0x154950 / 0x14ED90 */
{
    int i;
    if (frozen(live)) return;
    splash_spawn();
    for (i = 0; i < 100; i++) {
        AgRing *r = &s_ring[i];
        if (r->life <= 0) continue;
        r->p[0] += r->v[0]; r->p[1] += r->v[1]; r->p[2] += r->v[2];
        r->v[1] -= 0.00055f;
        r->s += 0.022f;
        if (3.599998f < r->s) r->s = 3.599998f;
        if (r->life < 6) r->a -= 0.12f; else r->a += 0.13f;
        r->a = r->a <= r->amax ? (r->a < 0.0f ? 0.0f : r->a) : r->amax;
        r->life = (int16_t)(r->life - 1);
    }
    for (i = 0; i < 200; i++) {
        AgDrop *d = &s_drop[i];
        if (d->life <= 0) continue;
        d->p[0] += d->v[0]; d->p[1] += d->v[1]; d->p[2] += d->v[2];
        d->v[1] -= 0.002f;
        if (d->p[1] < 1.0f) d->life = -1;
        d->a = d->a != 1.0f ? 1.0f : 0.3f;
    }
}
static void splash_reset(void)
{
    int i;
    memset(s_ring, 0, sizeof s_ring);
    memset(s_drop, 0, sizeof s_drop);
    for (i = 0; i < 100; i++) s_ring[i].life = -1;
    for (i = 0; i < 200; i++) s_drop[i].life = -1;
    s_bl_ok = 0;
}
static void additive(uint32_t id, float a)
{
    if (a <= 0.0f) return;
    d2s_set_blend(0x302, 1);
    d2s_draw_alpha(id, a);
    d2s_set_blend(0x302, 0x303);
}
static void rings_draw(void)
{
    int i;
    for (i = 0; i < 100; i++) {
        const AgRing *r = &s_ring[i];
        if (r->life <= 0) continue;
        d2s_m_ident(&d2s_w);
        d2s_w_translate(r->p[0], r->p[1], r->p[2]);
        d2s_w_rh(&s_bb);
        d2s_w_rot_z((uint32_t)(int32_t)r->rot & 0xFFFFu);
        d2s_w_scale3(r->s, r->sy * r->s, 1.0f);
        additive(0x9F, r->a);
    }
    at_stage();
}
static void drops_draw(void)
{
    int t, i;
    for (t = 0; t < 2; t++) {
        uint32_t n = 0;
        for (i = 0; i < 200; i++) {
            const AgDrop *d = &s_drop[i];
            if (d->type != t || d->life <= 0) continue;
            if (t == 0) {
                if (s_pts_buf && n < 2000u) {
                    uint32_t at = s_pts_buf + n * 16u, a = (uint32_t)(int32_t)(d->a * 255.0f) & 0xFFu;
                    MEMF(at) = d->p[0]; MEMF(at + 4) = d->p[1]; MEMF(at + 8) = d->p[2];
                    MEM32(at + 12) = (a << 24) | 0xFFFFFFu;
                    n++;
                }
            } else {
                d2s_m_ident(&d2s_w);
                d2s_w_translate(d->p[0], d->p[1], d->p[2]);
                d2s_w_rh(&s_bb);
                d2s_w_scale3(d->s, d->s, 1.0f);
                additive(U16(X_DROP_OBJS + (uint32_t)t * 2u), d->a);
            }
        }
        if (n) {
            D2SPoints pt;
            const float *p = (const float *)P(X_DROP_PTS);
            float f = d2s_point_scale();
            memset(&pt, 0, sizeof pt);
            pt.size = p[0] * f; pt.a = p[1]; pt.b = p[2]; pt.c = p[3]; pt.max = p[4]; pt.min = p[5];
            pt.src = 0x302; pt.dst = 1; pt.tex_colour = 1;
            d2s_points_begin(&pt);
            d2s_points_draw(d2s_tex_at(U16(X_DROP_TEX + (uint32_t)t * 2u)), s_pts_buf, n);
            d2s_points_end();
        }
    }
    at_stage();
}

/* ── the mists (0x151D30(0x6E7038, 11) spawns, 0x1518B0 moves, 0x14DB30
 * draws with DOA2U's effect sprite 0xEB32E4 and the fade 0x14DCD0): 11
 * boxes 0x6C apart {A, B, velocity +0x20, size +0x30, growth +0x34, max size
 * +0x38, alpha +0x3C, fade +0x40, rise +0x44, floor +0x48, rate +0x4C, s16
 * fade-in frames +0x50, s8 pool +0x52, s8 fade +0x53, sphere +0x54, s8
 * shown +0x64, test +0x68}; pools of 75 (0x6E7010). The sprite is efc0.xpr's
 * object 81, which DOA3 does not load (the core's TODO d2s_efc_obj,
 * downtown.c): the mists run, and draw once the core gives the object. ── */
#define X_MIST 0x6E7038u
#define N_MIST_BOX 11
#define N_MIST 75
typedef struct { float p[3], v[3]; int32_t rot; float s, a, age; int16_t fade; uint8_t box; } AgMist;
static AgMist s_mist[5][N_MIST];
static int16_t s_mist_head[5];
static uint8_t s_mist_hidden[N_MIST_BOX];
static uint32_t efc_obj(unsigned k) { (void)k; return 0; }   /* TODO core: d2s_efc_obj */
static void mist_reset(void)
{
    int k, i;
    for (k = 0; k < 5; k++) {
        s_mist_head[k] = 0;
        for (i = 0; i < N_MIST; i++) { memset(&s_mist[k][i], 0, sizeof(AgMist)); s_mist[k][i].age = -1.0f; }
    }
}
static void mist_spawn(int live)   /* 0x151D30 */
{
    float st = d2s_time_step();
    int i;
    for (i = 0; i < N_MIST_BOX; i++) {
        uint32_t r = X_MIST + (uint32_t)i * 0x6Cu;
        int pool = I8(r + 0x52) & 3, h;
        float t, p[3];
        AgMist *m;
        if (I8(r + 0x64) >= 0) {
            int vis = d2s_sphere_visible((const float *)P(r + 0x54), F(r + 0x60));
            s_mist_hidden[i] = (uint8_t)!vis;
            if (!vis) continue;
        } else s_mist_hidden[i] = 0;
        if (U32(r + 0x68) || frozen(live)) continue;   /* no box has a test in DOA2.xbe */
        if (!(d2s_rndf() < F(r + 0x4C) * st)) continue;
        t = d2s_rndf();
        p[0] = F(r) + (F(r + 0x10) - F(r)) * t;
        p[1] = F(r + 4) + (F(r + 0x14) - F(r + 4)) * t;
        p[2] = F(r + 8) + (F(r + 0x18) - F(r + 8)) * t;
        h = (s_mist_head[pool] + 1) % N_MIST;   /* 0x14DA80 */
        s_mist_head[pool] = (int16_t)h;
        m = &s_mist[pool][h];
        memcpy(m->p, p, 12);
        m->v[0] = F(r + 0x20); m->v[1] = F(r + 0x24); m->v[2] = F(r + 0x28);
        m->rot = (int32_t)(d2s_fx_rand() & 0xFFFFu);
        m->box = (uint8_t)i;
        m->fade = (int16_t)I8(r + 0x53);
        m->s = F(r + 0x30);
        m->a = F(r + 0x3C);
        m->age = 0.0f;
    }
}
static void mist_move(int live)   /* 0x1518B0 */
{
    float st = d2s_time_step();
    int k, i;
    if (frozen(live)) return;
    for (k = 0; k < 5; k++)
        for (i = 0; i < N_MIST; i++) {
            AgMist *m = &s_mist[k][i];
            uint32_t r = X_MIST + (uint32_t)m->box * 0x6Cu;
            if (!(m->age >= 0.0f) || s_mist_hidden[m->box] >= 1) continue;
            m->age += st;
            m->p[0] += m->v[0] * st; m->p[1] += m->v[1] * st; m->p[2] += m->v[2] * st;
            m->rot += (int32_t)(st * 182.04445f);
            m->v[1] += F(r + 0x44);
            m->a *= F(r + 0x40);
            if (m->s < F(r + 0x38)) m->s *= F(r + 0x34);
            if (m->p[1] < F(r + 0x48) || m->a < 0.025f) m->age = -1.0f;
        }
}
static void mist_draw(void)   /* 0x14DB30 */
{
    uint32_t spr = efc_obj(81);
    int k, i;
    if (!spr) return;
    for (k = 0; k < 5; k++)
        for (i = 0; i < N_MIST; i++) {
            const AgMist *m = &s_mist[k][i];
            uint32_t r = X_MIST + (uint32_t)m->box * 0x6Cu;
            float fade = m->fade >= 0 && m->fade <= 7 ? F(0x6E5064u) : 1.0f, in = (float)I16(r + 0x50);
            if (!(0.0f < m->age) || s_mist_hidden[m->box] >= 1 || !(0.0f < fade)) continue;
            d2s_w = d2s_world;
            d2s_w_translate(m->p[0], m->p[1], m->p[2]);
            d2s_w_rh(&s_bb);
            d2s_w_rot_z((uint32_t)m->rot & 0xFFFFu);
            d2s_w_scale3(m->s, m->s, 1.0f);
            d2s_set_blend(0x302, 0x303);
            d2s_w_apply();
            d2s_draw_object(spr, m->a * (in <= m->age ? 1.0f : m->age / in) * fade);
        }
    at_stage();
}

/* ── the hanging lanterns' hits (0x150660 / 0x1504B0; the SE flag from the
 * stage event 0x150EC0): a shown fighter within 2 of a lantern whose bone
 * line (7 bones 0x6E5C40 {bone, strength}) crosses the lantern's plane
 * from its front within 1 of its point swings it; SE 0x73 at the lantern */
#define X_HANG_BONES 0x6E5C40u
static void hang_swing(int i, const float *v, float k)   /* 0x1504B0 (2 in a cutscene) */
{
    uint32_t h = U_HANG + (uint32_t)i * 0x70u;
    float f8 = 0.25f, fx = (v[0] + 1.0f) * 0.5f, fy = (v[1] + 1.0f) * 0.5f, *B = (float *)P(h + 0x3C), lim, z[3] = { 0.0f, 0.0f, 0.0f };
    B[0] += 0.0f - ((1.0f - fx) * (0.0f - f8) + fx * f8) * k;
    B[1] += ((1.0f - fy) * (0.0f - f8) + fy * f8) * k;
    B[2] += f8 * k;
    d2s_v3_norm(B);
    lim = fabsf(d2s_fx_sin16(0x71C) * B[2]);
    B[0] = d2s_clampf(B[0], -lim, lim);
    B[1] = d2s_clampf(B[1], -lim, lim);
    d2s_v3_norm(B);
    at_stage();
    tr_vec((const float *)P(h));
    d2s_w_rot_z(U32(h + 0x28)); d2s_w_rot_y(U32(h + 0x24)); d2s_w_rot_x(U32(h + 0x20));
    d2s_m_point(&d2s_w, z, (float *)P(h + 0x5C));
    F(h + 0x68) = 0.0f;
    at_stage();
}
static void hang_hits(int live)
{
    int i, f, j;
    if (frozen(live)) return;
    for (i = 0; i < 2; i++) {
        uint32_t h = U_HANG + (uint32_t)i * 0x70u;
        float pl[4];
        at_stage();
        d2s_w_rot_z(U32(h + 0x28)); d2s_w_rot_y(U32(h + 0x24)); d2s_w_rot_x(U32(h + 0x20));
        d2s_m_dir(&d2s_w, (const float *)P(h + 0x2C), pl);
        d2s_v3_norm(pl);
        pl[3] = -d2s_v3_dot(pl, (const float *)P(h + 0x10));
        for (f = 0; f < 2; f++) {
            float dx, dz;
            if (!d2s_fighter_shown(f)) continue;
            dx = F(h + 0x10) - MEMF(D2S_PLAYERS + (uint32_t)f * 0x68u + 4u);
            dz = F(h + 0x18) - MEMF(D2S_PLAYERS + (uint32_t)f * 0x68u + 0xCu);
            if (sqrtf(dx * dx + dz * dz) > 2.0f) continue;
            for (j = 0; j < 7; j++) {
                int b = I32(X_HANG_BONES + (uint32_t)j * 8u) & 31;
                const float *p0 = s_bl_now[f][b], *p1 = s_bl_prev[f][b];   /* the line's +0 / +0x10 */
                float d[3], p[3], a[3], c[3];
                d2s_v3_sub(p1, p0, d);
                if (d2s_v3_len(d) < 0.001f || !d2s_plane_line(p, pl, p0, d)) continue;
                d2s_v3_sub(p1, p, a);
                if (d2s_v3_dot(a, pl) < 0.0f) continue;
                d2s_v3_sub(p0, p, c);
                if (d2s_v3_dot(a, c) > 0.0f) continue;
                d2s_v3_sub(p, (const float *)P(h + 0x10), c);
                if (d2s_v3_len(c) < 1.0f) hang_swing(i, c, F(X_HANG_BONES + (uint32_t)j * 8u + 4u));
            }
        }
        if (U32(h + 0x6C)) {
            float q[4];
            memcpy(q, P(h + 0x5C), 16);
            q[1] -= 1.5f;
            d2s_se_trigger(0x73, q);
        }
        U32(h + 0x6C) = 0;
    }
    at_stage();
}
static void hang_flag(int f)   /* 0x150EC0: the lantern nearer the fighter */
{
    int i, pick = 0;
    float best = 10000.0f;
    for (i = 0; i < 2; i++) {
        uint32_t h = U_HANG + (uint32_t)i * 0x70u;
        float dx = F(h + 0x10) - MEMF(D2S_PLAYERS + (uint32_t)f * 0x68u + 4u);
        float dz = F(h + 0x18) - MEMF(D2S_PLAYERS + (uint32_t)f * 0x68u + 0xCu), l = sqrtf(dx * dx + dz * dz);
        if (l < best) { best = l; pick = i; }
    }
    U32(U_HANG + (uint32_t)pick * 0x70u + 0x6Cu) = 1;
}

/* ── the stage SEs (0x14F2F0): the ambience 0x6F-0x72 kept on (DOA2U
 * triggers them every frame), SE 0x75 at a fighter's bone 0 as it lands
 * from a fall (the first fighter only). The reset's stops are the core's
 * round reset; SE 0x76 comes from Bass's throw (FUN_0026AF80, DOA2U move
 * 0x177): no DOA3 mapping (ISLAND_PORT.md 10). ───────────────────────── */
static uint8_t s_land_seen[2];
static void up_ses(int live)
{
    int f, played = 0;
    uint32_t r;
    if (frozen(live)) return;
    for (r = 0x6F; r <= 0x72; r++) d2s_se_resume(r);
    for (f = 0; f < 2; f++) {
        uint8_t st = MEM8(A_FALLING + (uint32_t)f);
        if (st == 2 && s_land_seen[f] != 2 && !played) {
            float p[4] = { 0.0f, 0.0f, 0.0f, 0.0f };
            d2s_bone_pos(f, 0, p);
            d2s_se_trigger(0x75, p);
            played = 1;
        }
        s_land_seen[f] = st;
    }
}

/* the upper's Init (0x154AF0 / night 0x158A90), what of it is ported */
static void up_load(int v)
{
    (void)v;
    if (!s_wcb_h) s_wcb_h = d2s_guest_fn_f(ag_water_height);
    if (!s_wcb_low) s_wcb_low = d2s_guest_fn_i(ag_water_cell);
    d2s_fx_water_init(s_wcb_h, s_wcb_low, 0);
    rflags(0x3E, 1); rflags(0x3F, 1); rflags(0x40, 1); rflags(0x41, 1); rflags(0x95, 1);   /* 0x151730 */
    camf_init();                                                                             /* 0x14C810 */
    up_cyl_init();
    up_spin_init();
    swing_load(); swing_init();   /* 0x14DCF0, 0x14DD70 */
    bird_load(); bird_init();     /* 0x14E290, 0x153D80 */
    if (!s_pts_buf) s_pts_buf = xbox_HeapAllocHigh(2000u * 16u, 16u);
}
static void up_round(void)
{
    uint32_t i;
    d2s_fx_water_reset();
    rail_reset();
    hang_reset();
    for (i = 0; i < 26; i++) F(U_FADES + 4u + i * 16u) = 1.0f;
    s_rumble_t = -1;
    splash_reset();
    mist_reset();
    s_land_seen[0] = s_land_seen[1] = 0;
}
static void up_hangs(int area, int live)
{
    up_150f70(area);
    hang_hits(live);
    if (live) hang_sway();
    hang_draw();
}
/* the upper's frame (0x154C10) in DOA2U's order */
static void up_draw(int v, int live)
{
    int s = k_stage_of[v], area = d2s_area(s), cut = d2s_camera_cut(), night = v == V_NIGHT_UP;
    d2s_camera_update();
    push_w();
    d2s_m_copy_from_guest(&d2s_w, A_WORLD_MATRIX);
    d2s_w_translate(0.0f, 1.0f, 0.0f);
    s_stage = s_m0 = d2s_w;
    d2s_m_billboard(&s_bb);   /* 0x14C770 */
    lights_stage(s);
    bonelines_step();
    if (live) { rail_debris_step(); rumble_frame(); }
    if (area == 0) {
        camf_update(area, cut);                       /* 0x14F5B0 */
        up_150f70(area);
        if (live) occ_fades(s, U_FADES, 26, area, cut);   /* 0x14F970 */
        hang_hits(live);
        if (live) hang_sway();
        hang_draw();
    } else {
        if (live) occ_fades(s, U_FADES, 26, area, cut);
        up_14c880();
        camf_update(area, cut);
    }
    at_stage();
    rail_draw();                                    /* 0x1503A0 -> 0x14FE30 */
    up_151570();
    at_stage();
    opa(0x55, F(0x6E4FC4u));
    at_stage();
    up_14cf00(0x90, 0x91, night, cut);
    up_1514d0();
    swing_step(live);                               /* 0x14DF50 */
    swing_draw();                                   /* 0x151EB0 */
    at_stage();
    op((uint32_t)I16(0x6E477Cu));
    up_14c970();
    if (area == 0) up_14c880();
    else up_hangs(area, live);
    at_stage();
    {
        uint32_t i;
        for (i = 0; i < 9; i++) op((uint32_t)I16(0x6E4780u + i * 2u));
    }
    at_stage();
    up_14d040(1);
    up_14d4e0(live);
    if (area != 0) {
        if (live && MEM8(A_PAUSED) != 1) d2s_fx_water_update();
        splash_update(live);                        /* 0x154950 */
    }
    /* the birds under the second lights (0x6E7920), then the stage's back */
    bird_step(live);                                /* 0x152410 */
    d2s_apply_lights((const uint32_t *)(void *)P(0x6E7920u), 1);
    bird_draw();                                    /* 0x152640 */
    lights_stage(s);
    up_152990();   /* its wander 0x153F20 / 0x152CA0 not ported: drawn where it starts */
    mist_spawn(live);                               /* 0x151D30 */
    mist_move(live);                                /* 0x1518B0 */
    up_14d830(live);
    up_ses(live);                                   /* 0x14F2F0 */
    up_edges(s, live);
    /* extra effect 1 (0x153590) */
    at_stage();
    up_14cba0(live);
    at_stage();
    ex700(0x9C, 1.0f);
    ex700(0x9B, 1.0f);
    up_14d930();
    at_stage();
    ex700(0x17, 1.0f);
    up_151190();
    mist_draw();
    up_14d2f0(area, 0);
    rings_draw();
    drops_draw();
    /* extra effect 3 (0x14F280): the lights back, 0x14D3E0, the water */
    lights_stage(s);
    if (area == 1) up_14d2f0(area, 2);
    if (area != 0) d2s_fx_water_draw();
    lights_stage(s);
    pop_w();
}

/* the upper's fighter lights (0x14E3F0): DOA2U's 20-dword tables by area
 * (the win pose's own) made 22-dword descs */
static uint32_t s_flights[4 * 22];
static const uint32_t *up_fighter_lights(int win)
{
    int s = d2s_current(), i, k;
    uint32_t t;
    if (s < 0) return NULL;
    t = d2s_area(s) == 0 ? (win ? 0x6E7C18u : 0x6E7AD8u) : (win ? 0x6E7E98u : 0x6E7D58u);
    for (i = 0; i < 4; i++) {
        uint32_t *d = s_flights + i * 22, src = t + (uint32_t)i * 0x50u;
        d[0] = U32(src); d[1] = 0; d[2] = U32(src + 4); d[3] = U32(src + 8); d[4] = U32(src + 12); d[5] = 0;
        for (k = 4; k < 20; k++) d[k + 2] = U32(src + (uint32_t)k * 4u);
    }
    return s_flights;
}

/* the upper's props (StageProps_Count2 0x19AA00, 0x14FDB0): 2 colliders
 * from 0x6E50F4 (0x1C apart) at the ground's height */
static int ag_prop_count(void) { int s = d2s_current(); return s_ready && (s == D2S_AERIAL_DAY) ? 2 : -1; }
static int ag_prop_collider(unsigned i, uint32_t out)
{
    uint32_t r;
    float x, z;
    if (i >= 2) return 0;
    r = 0x6E50F4u + i * 0x1Cu;
    x = F(r); z = F(r + 8);
    MEMF(out) = x; MEMF(out + 8) = z;
    MEMF(out + 4) = d2s_ground_height(x, z);
    MEMF(out + 0x10) = F(r + 0x10); MEMF(out + 0x14) = F(r + 0x14); MEMF(out + 0x18) = F(r + 0x18);
    MEMF(out + 0x30) = 0.0f;
    eax = 1;
    return 1;
}
const D2SProps ag_props = { ag_prop_count, ag_prop_collider, NULL, NULL, 0 };

/* ═══ the lower stage (day: 0x160750) ═══════════════════════════════════ */
#define L_FADES 0x6E90B8u   /* 22 occlusion fades */
#define L_CAMF  0x6E92A0u   /* 10 camera fades' alphas (0x159630 sets them 1) */
static void low_list_faded(uint32_t va, int n, int opaque702)
{
    int i;
    for (i = 0; i < n; i++) {
        uint32_t o = (uint32_t)I16(va + (uint32_t)i * 4u);
        int fd = I16(va + 2u + (uint32_t)i * 4u);
        float a = occ_a(L_FADES, fd);
        (void)opaque702;
        opa(o, a);
    }
}
static float occ_min2(uint32_t a, uint32_t b)
{
    float x = occ_a(L_FADES, I16(a)), y = occ_a(L_FADES, I16(b));
    return y <= x ? y : x;
}
/* 0x15FB80 (its 0x15D8F0 not ported) */
static void low_15fb80(int area)
{
    float f19 = F(0x6E91ECu), k;
    at_stage();
    opa(0x4E, f19);
    opa(area == 0 ? 0x4F : 0x50, F(0x6E90DCu) * f19);
    opa(area == 0 ? 0xE : 0x11, f19);
    opa((uint32_t)I16(0x6E9CA0u), f19);
    k = F(0x6E915Cu) * f19;
    opa(0x2E, k);
}
/* 0x15B5B0 */
static void low_15b5b0(int area)
{
    uint32_t i;
    at_stage();
    for (i = 0; i < 0x14; i += 2) op(U16(0x6EB1C4u + i));
    low_list_faded(0x6EB160u, 13, 0);
    opa((uint32_t)I16(0x6EB194u), occ_min2(0x6EB196u, 0x6EB198u));
    if (area != 0 || F(0x6E910Cu) >= 1.0f) op(7); else d2s_draw_alpha(7, F(0x6E910Cu));
    low_list_faded(0x6EB19Cu, 2, 1);
    for (i = 0; i < 2; i++) { uint32_t r = 0x6EB1A4u + i * 6u; opa((uint32_t)I16(r), occ_min2(r + 2u, r + 4u)); }
    low_list_faded(0x6EB1B0u, 3, 0);
    opa((uint32_t)I16(0x6EB1BCu), occ_min2(0x6EB1BEu, 0x6EB1C0u));
}
/* 0x15EE70 */
static void low_15ee70(void)
{
    at_stage();
    low_list_faded(0x6EB1D8u, 2, 0);
    opa((uint32_t)I16(0x6EB1E0u), occ_a(L_FADES, I16(0x6EB1E2u)));
    opa(0x52, F(0x6E92F4u));
}
/* 0x15A9C0: object 0x42 at 9 places (0x6E9E90, 0x20 apart) */
static void low_15a9c0(void)
{
    uint32_t i;
    for (i = 0; i < 9; i++) {
        uint32_t v = 0x6E9E90u + i * 0x20u;
        at_stage();
        tr_vec((const float *)P(v));
        d2s_w_rot_y(U32(v + 0x10u));
        op(0x42);
    }
    at_stage();
}
/* 0x159BA0 / 0x159BF0: 6 turning objects (0x6E95B8 {obj, -, -, -, angle
 * (degrees, float), speed}), the waterfall's scroll (object 0x2F) */
static void low_spin_init(void)
{
    uint32_t i;
    for (i = 0; i < 6; i++) { U32(0x6E95C0u + i * 12u) = 0; rflags((uint32_t)I16(0x6E95B8u + i * 12u), 1); }
}
static void low_159bf0(int live)
{
    uint32_t i;
    if (live) {
        float st = d2s_time_step();
        for (i = 0; i < 6; i++) F(0x6E95C0u + i * 12u) += F(0x6E95BCu + i * 12u) * st;
        d2s_fx_uv_scroll(d2s_obj_at(0x2F), 0.0f, st * -0.0005f);
    }
    push_w();
    at_stage();
    ex700(0x7D, 1.0f); ex700(0x2F, 1.0f);
    for (i = 0; i < 6; i++) {
        at_stage();
        d2s_w_rot_y((uint32_t)(int32_t)(F(0x6E95C0u + i * 12u) * 182.04445f) & 0xFFFFu);
        ex700((uint32_t)I16(0x6E95B8u + i * 12u), 1.0f);
    }
    pop_w();
}
/* 0x15A1E0 */
static void low_15a1e0(int area)
{
    float k = F(0x6E913Cu) <= F(0x6E915Cu) ? F(0x6E913Cu) : F(0x6E915Cu), a;
    at_stage();
    opa(0x8F, k); opa(0x90, k);
    a = area != 0 ? F(0x6E90FCu) : F(0x6E910Cu);
    opa(0x1E, a); opa(0x1F, a);
}
static void low_load(int v)
{
    uint32_t i;
    (void)v;
    if (!s_wcb_h) s_wcb_h = d2s_guest_fn_f(ag_water_height);
    if (!s_wcb_low) s_wcb_low = d2s_guest_fn_i(ag_water_cell);
    d2s_fx_water_init(s_wcb_h, s_wcb_low, 0);
    for (i = 0; i < 10; i++) F(0x6E9258u + i * 0x54u + 0x48u) = 1.0f;   /* 0x159630 */
    rflags(0x7B, 1);
    low_spin_init();
    rflags(0x8D, 1);
    rflags(0x14, 1); rflags(0x16, 1); rflags(0x15, 1); rflags(0x17, 1);   /* 0x15A450 */
    for (i = 0; i < 4; i++) rflags(U16(0x6E90ACu + i * 2u), 1);
}
static void low_round(void)
{
    uint32_t i;
    d2s_fx_water_reset();
    for (i = 0; i < 22; i++) F(L_FADES + 4u + i * 16u) = 1.0f;
}
static void low_draw(int v, int live)
{
    int s = k_stage_of[v], area = d2s_area(s), cut = d2s_camera_cut();
    uint32_t i;
    d2s_camera_update();
    push_w();
    d2s_m_copy_from_guest(&d2s_w, A_WORLD_MATRIX);
    d2s_w_translate(0.0f, 1.0f, 0.0f);
    s_stage = s_m0 = d2s_w;
    lights_stage(s);
    if (live) occ_fades(s, L_FADES, 22, area, cut);   /* 0x15BD70 */
    low_15fb80(area);
    low_15b5b0(area);
    at_stage();
    for (i = 0; i < 4; i++) op(U16(0x6E909Cu + i * 2u));
    at_stage();
    op(U16(0x6E90A4u));
    at_stage();
    low_list_faded(0x6E9A14u, 4, 0);   /* 0x15FAC0: the balcony (its debris not ported) */
    low_15ee70();
    low_15a9c0();
    low_159bf0(live);
    at_stage();
    for (i = 0; i < 2; i++) ex700(U16(0x6E90A8u + i * 2u), 1.0f);
    low_15a1e0(area);
    at_stage();
    for (i = 0; i < 4; i++) op(U16(0x6E90ACu + i * 2u));
    if (live && MEM8(A_PAUSED) != 1) d2s_fx_water_update();
    d2s_fx_water_draw();
    lights_stage(s);
    pop_w();
}

/* ═══ the core's hooks ══════════════════════════════════════════════════ */
static int var_of(int s)
{
    int v;
    for (v = 0; v < V_N; v++) if (k_stage_of[v] == s) return v;
    return -1;
}
static void draw_v(int v, int live)
{
    uint32_t slot = MEM8(A_STAGE_BANK_INDEX), xpr = MEM32(A_SLOT_FILES + slot * 12u);
    int s = k_stage_of[v], up = v == V_DAY_UP || v == V_NIGHT_UP;
    if (!xpr || !s_ready) return;
    s_live = live;
    s_rp_break = 0xFF;
    if (d2s_take_load(s)) s_last_xpr[v] = 0;   /* rollback.490: loaded again at the same address */
    if (xpr != s_last_xpr[v]) {
        s_last_xpr[v] = xpr;
        if (up) { up_load(v); up_round(); } else { low_load(v); low_round(); }
        (void)d2s_take_reset(s);
    } else if (d2s_take_reset(s)) {
        if (up) up_round(); else low_round();
    }
    if (up) up_draw(v, live); else low_draw(v, live);
}
void ag_draw(int live) { draw_v(V_DAY_UP, live); }
void ag2_draw(int live) { draw_v(V_DAY_LOW, live); }
/* rollback.489: the night stages' own code is not ported: selectable anyway,
 * their xprs drawn in place (d2s_draw_fallback) */
void agn_draw(int live) { (void)live; d2s_draw_fallback(); }
void agn2_draw(int live) { (void)live; d2s_draw_fallback(); }

/* DOA2U's footstep surfaces by the area's floor (DOA2U's types): the
 * upper's ring stone (1), the garden's grass (5) and water (6), wood (0) */
static int surface(int s, float x, float z, int upper)
{
    int a = d2s_area(s), t = doa2u_stage_floor_type(s, a, x, z);
    if (t == 8) return 0;
    if (a == 0) return upper ? 1 : 5;
    return t == 6 ? 6 : 5;
}
int ag_surface(float x, float z) { return surface(D2S_AERIAL_DAY, x, z, 1); }
int ag2_surface(float x, float z) { return surface(D2S_AERIAL_DAY_LOWER, x, z, 0); }
int agn_surface(float x, float z) { return surface(D2S_AERIAL_NIGHT, x, z, 1); }
int agn2_surface(float x, float z) { return surface(D2S_AERIAL_NIGHT_LOWER, x, z, 0); }

/* DOA2U's 0x14A380 events: any slam or splat rings the nearer lantern
 * (0x150EC0: its SE 0x73 next frame); a fall over the ring's railing
 * breaks it */
void ag_event(int f, int kind, int wall2u)
{
    int s = d2s_current(), v = var_of(s);
    (void)wall2u;
    if (v != V_DAY_UP || f < 0 || f > 1) return;
    hang_flag(f);
    if (kind != D2S_EV_OVER_WALL || d2s_area(s) != 0) return;
    rail_break(f);
}
const uint32_t *ag_fighter_lights(int win) { return up_fighter_lights(win); }

/* the replay (DOA2U ReplayData +0x44 / +0x45): [0] the broken railing
 * piece (0xFF none), [1] this frame's break (0xFF none) */
void ag_replay(uint8_t *b, int play)
{
    int i;
    if (!s_ready || var_of(d2s_current()) != V_DAY_UP) return;
    if (!play) {
        b[0] = 0xFF;
        for (i = 0; i < 25; i++) if (U32(U_RAIL + (uint32_t)i * 0x24u + 0x1Cu)) { b[0] = (uint8_t)i; break; }
        b[1] = s_rp_break;
        return;
    }
    if (b[1] != 0xFF) rail_break_piece(b[1]);
    for (i = 0; i < 25; i++) U32(U_RAIL + (uint32_t)i * 0x24u + 0x1Cu) = b[0] == (uint8_t)i;
}

/* ── boots ─────────────────────────────────────────────────────────────── */
static int boot_common(void)
{
    static int s_done, s_ok;
    if (s_done) return s_ok;
    s_done = 1;
    if (!xa(0x154C10u, 16) || !xa(X_TRANS_2U, 12) || !shadow_load()) {
        fprintf(stderr, TAG " DOA2.xbe's Aerial Gardens data could not be read: the stages are off\n");
        fflush(stderr);
        return 0;
    }
    tiers_build();
    s_ok = s_ready = 1;
    return 1;
}
int ag_boot(void) { return boot_common(); }
int ag2_boot(void) { return boot_common(); }
/* the night stages: their own code (0x154FE0-0x159520, 0x160AD0-0x167000)
 * with their own tables is not ported yet (docs: Status); off */
int agn_boot(void) { return 1; }
int agn2_boot(void) { return 1; }

