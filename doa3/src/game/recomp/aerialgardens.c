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
#define A_STAGE_BANK_INDEX D2S_VA(0xC59865u)   /* StageBankIndex: the slot being drawn */
#define A_SLOT_FILES       D2S_VA(0x5A0D70u)   /* per slot {xpr, dat, ?} */
#define A_WORLD_MATRIX     D2S_VA(0x5964B0u)
#define A_PAUSED           D2S_VA(0x5A27A0u)   /* 1 in the pause */
#define A_TIER_DONE        D2S_VA(0xC59862u)   /* a transition runs (set 0xA72A0, cleared 0xAB490) */
#define A_FALLING          D2S_VA(0x9B26BCu)   /* byte a fighter: DOA2U's FallingState */
#define A_FALL_START_Z     D2S_VA(0x9B26CCu)   /* the fall's start z (DOA2U 0xDF3C00) */
#define A_FALLER           D2S_VA(0x59301Cu)   /* the transition's faller */
#define A_AIR_VX           D2S_VA(0x5CE7D8u)
#define A_AIR_VZ           D2S_VA(0x5CE764u)
#define A_WALL_POINT       D2S_VA(0x9B2694u)   /* a fighter's wall point {x, ?, z} 0x10 apart (DOA2U 0xDF3BC8) */
#define P_SPLAT            0x40u       /* Player +0x40: WallSplatState */

/* ── DOA2.xbe ──────────────────────────────────────────────────────────── */
#define X_TRANS_2U   0x6A7E98u   /* TransitionDefinitions {id, type, -, ExtraInfo *, drop} */
#define X_RUMBLE_TBL 0x7BE278u   /* g_apRumblePatternTable: {u16 duration, left, right} .. 0 / -1 */
#define RUMBLE_BREAK 0x2B6u
#define X_EDGES_UP_A 0x440D10u   /* upper area 1's fall edges (0x105380): {0x440CE0, 3} */
#define X_EDGES_UP_B 0x440D18u   /* ... the second, while the fall started at z < -10.35: {0x440CF8, 3} */
#define X_EDGES_LOW  0x440D58u   /* lower area 1's: 2 sets */
#define X_ANCHORS_A  0x6EB1E8u   /* GetAerialGardensDayLowerJumpAnchor 0x15EF80: the other TIDs, 11 */
#define X_ANCHORS_B  0x6EB298u   /* TIDs 7-9, 9 */
#define X_ANCHORS_C  0x6EB328u   /* the jumper below y 10 (the balcony), 4 */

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
static void ex700(uint32_t id, float a) { d2s_draw_ex(id, 0x700, a); }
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
    d2s_trans_row_put(s, na, t);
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
    d2s_trans_row_put(s, lower_area_of(t), t);
    return lower_area_of(t);
}
/* the fall's start and landing (0x15F5E0, from DOA2U's FUN_0014AF60 for
 * both lower stages; d2s_landing does the rest as 0xF55A0): per TID the
 * waypoint the fighter starts its fall at (mode bit 0, 0x6EB370 / 0x6EB380
 * / 0x6EB390 and immediates) and the target it falls to (bit 1). For 8 / 9
 * the nearer of two waypoints to the fighter's bone 0 (BoneWorldPositions,
 * still where it left the basin: d2s_leave_pos). A stage-fall throw is
 * DOA3's and never asks (d2s_landing); DOA2U's own targets for one
 * (8 / 9: 4.25 1.2 0) are left out. The upper TIDs (1)
 * have none (DOA2U's 0x14AF60 has no upper case). */
static int ag_landing(int f, float *wp, float *tgt)
{
    int s = d2s_current(), tid = d2s_tid(s);
    static const float k_wp[3][3] = { { -2.006f, 22.0f, 3.5f }, { 3.75f, 21.0f, 7.0f }, { -2.75f, 21.0f, 7.0f } };
    static const float k5[3] = { 8.0f, 20.475f, 2.75f };
    static const float k8[2][3] = { { 10.795f, 21.35f, -0.833f }, { 9.3f, 21.35f, 2.0f } };
    static const float k_t[4][3] = {
        { -4.5f, 8.0f, 4.0f }, { -2.006f, 1.462f, -1.559f }, { 4.0f, 1.462f, 0.0f }, { 0.0f, 1.2f, -2.125f } };
    const float *w, *t;
    if (s != D2S_AERIAL_DAY_LOWER && s != D2S_AERIAL_NIGHT_LOWER) return 0;
    switch (tid) {
    case 2: case 3: w = k_wp[2]; t = k_t[0]; break;
    case 4: w = k_wp[0]; t = k_t[1]; break;
    case 5: case 6: w = k5; t = k_t[2]; break;
    case 7: w = k_wp[1]; t = k_t[0]; break;
    case 8: case 9: {
        float d[2], b[3];
        int i;
        d2s_leave_pos(f, b);
        for (i = 0; i < 2; i++) {
            float dx = b[0] - k8[i][0], dy = b[1] - k8[i][1], dz = b[2] - k8[i][2];
            d[i] = dx * dx + dy * dy + dz * dz;
        }
        w = k8[d[1] <= d[0]]; t = k_t[3];
        break;
    }
    default: return 0;
    }
    memcpy(wp, w, 12);
    memcpy(tgt, t, 12);
    return 3;
}
/* the jumper's start (GetAerialGardensDayLowerJumpAnchor 0x15EF80: both
 * lower stages, the night one by 0x102AC0's fallback FUN_00101AF0): the
 * nearest to the jumper of 0x6EB328 when it stands below 10 (the balcony),
 * else of 0x6EB298 for TIDs 7-9, else of 0x6EB1E8 */
static int ag_jump_anchor(int j, float *xyzw)
{
    int s = d2s_current(), tid = d2s_tid(s), n, i, k = 0;
    uint32_t q = D2S_PLAYERS + (uint32_t)j * 0x68u, va;
    const float *a;
    float best = 1e30f;
    if (s != D2S_AERIAL_DAY_LOWER && s != D2S_AERIAL_NIGHT_LOWER) return 0;
    if (MEMF(q + 8) < 10.0f) { va = X_ANCHORS_C; n = 4; }
    else if (tid >= 7 && tid <= 9) { va = X_ANCHORS_B; n = 9; }
    else { va = X_ANCHORS_A; n = 11; }
    if (!(a = (const float *)xa(va, (uint32_t)n * 16u))) return 0;
    for (i = 0; i < n; i++) {
        float dx = a[i * 4] - MEMF(q + 4), dz = a[i * 4 + 2] - MEMF(q + 0xC), d = dx * dx + dz * dz;
        if (d < best) { best = d; k = i; }
    }
    memcpy(xyzw, a + k * 4, 16);
    return 1;
}
static const uint8_t k_tier_up[2] = { 0, 1 }, k_tier_low[2] = { 1, 1 };
static D2STiers s_tiers[V_N];
static void tiers_build(void)
{
    int v, t;
    for (v = 0; v < V_N; v++) {
        D2STiers *T = &s_tiers[v];
        int up = v == V_DAY_UP || v == V_NIGHT_UP;
        memset(T, 0, sizeof *T);
        T->tier_of_area = up ? k_tier_up : k_tier_low;
        T->next_area = up ? up_next : low_next;
        /* FUN_00101EC0 for the lower ids (the faller is charged by the
         * TID; both stages carry it: DOA3 takes it on either side) */
        for (t = 2; t <= 10; t++) T->fall_damage[t] = (uint8_t)(t == 2 || t == 3 || t == 7 ? 40 : t == 10 ? 30 : 50);
        T->landing = ag_landing;
        if (!up) T->jump_anchor = ag_jump_anchor;
        T->fall_shots = 1;
        if (!up) { T->edges[1].va = X_EDGES_LOW; T->edges[1].n = 2; T->edges[1].kind = 1; }
        /* rollback.497: DOA3's stage-fall throws stay on (the user: walls
         * that should count as a cliff did not; gameplay defers to DOA3,
         * guide 0.1). DOA2U itself gives Aerial Gardens none (no 0x21 walls,
         * no row in 0x69EED8); its open edges 0x16 are DOA3's 0xE. */
        T->cliff_throws_off = 0;
        d2s_tiers_set(k_stage_of[v], T);
    }
}

/* The upper garden's fall edges (0x105380): the first set always, the
 * second only when the first does not hold the fighter and the fall began
 * at z < -10.35 (DOA2U's 0xDF3C00). D2STiers has no conditional set, so
 * both are asked for here (d2s_fall_edge_sets, d2s_tiers.c). */
static void up_edges(int s, int live)
{
    int f;
    if (!live || MEM8(A_PAUSED) == 1 || !d2s_live_fight() || d2s_area(s) != 1 || MEM8(A_TIER_DONE)) return;
    for (f = 0; f < 2; f++) {
        uint32_t p = D2S_PLAYERS + (uint32_t)f * 0x68u;
        if (MEM8(A_FALLING + (uint32_t)f) != 1) continue;
        if (!d2s_fall_edge_sets(p, f, X_EDGES_UP_A, 1) && MEMF(A_FALL_START_Z) < -10.35f) d2s_fall_edge_sets(p, f, X_EDGES_UP_B, 1);
    }
}

/* ── the rumble: DOA2U's pattern 0x2B6 from its table, both pads, a frame
 * at a time through DOA3's 0xBB440 (as Koku An's) ───────────────────── */
static int s_rumble_t = -1;
static void rumble_frame(void)
{
    uint32_t pat = doa2u_xbe_u32(X_RUMBLE_TBL + RUMBLE_BREAK * 4u), u, se = eax, ss = esi, sd = edx;
    int i, f;
    if (s_rumble_t < 0 || !pat || d2s_replay() || MEM8(A_PAUSED) == 1) return;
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
 * the upper's u8 clear, the lower's u8 kind, u8 clear}; clear of both
 * fighters' hips and the near plane brings an entry in, else out, 0.1 a
 * frame (1 on a camera cut). The lower's kinds (2026-12-23; its clear byte
 * was written over them): 1 is whole but in a fall's shot, 2 whole in one,
 * so the rocks before the waterfalls (12, 18) open for the fall camera.
 * DOA2U leaves out a fighter off the ground behind a wall (0x14B400 /
 * FindNearestWallForFighter), on the upper not one in a stage-fall throw;
 * here off the ground (floor type over 14) is enough, as Koku An. ──── */
#define U_FADES   0x6E4ED0u   /* 26 occlusion fades */
static int fall_camera(void);
static void occ_fades(int s, uint32_t base, int n, int area, int cut, uint32_t sec_k)
{
    int low = base != U_FADES, shot = low && fall_camera();
    uint32_t clr = low ? 0xEu : 0xDu;
    uint32_t slot = MEM8(A_STAGE_BANK_INDEX), dat = MEM32(D2S_VA(0x5A0D74u) + slot * 12u) /* rollback.491: the slot file's dat */, sec, nocc;
    float rate = cut ? 1.0f : 0.1f, fp[2][3];
    int use[2], p, i;
    if (!dat || memcmp((const void *)XBOX_PTR(dat), "LNK", 4) || MEM32(dat + 8) <= sec_k) return;
    sec = dat + MEM32(dat + 0x10 + sec_k * 4u);   /* rollback.496: the upper's occluders are section 2, the lower's section 3 (0x15BD70 reads dat +0xC) */
    nocc = MEM32(sec + 0x10);
    for (p = 0; p < 2; p++) {
        d2s_bone_pos(p, 0, fp[p]);
        use[p] = d2s_fighter_shown(p) && (doa2u_stage_floor_type(s, area, fp[p][0], fp[p][2]) <= 14 || (!low && d2s_fall_throw(p)));
    }
    if (!use[0] && !use[1]) use[0] = use[1] = 1;   /* both left out: neither */
    for (i = 0; i < n; i++) {
        uint32_t e = base + (uint32_t)i * 16u;
        int occ = I16(e), ea = I8(e + 0xC);
        float a;
        if ((ea >= 0 && ea != area) || occ < 0 || (uint32_t)occ >= nocc) { F(e + 4) = 1.0f; continue; }
        if (low && U8(e + 0xD) == (shot ? 2 : 1)) { F(e + 4) = 1.0f; continue; }
        U8(e + clr) = (uint8_t)d2s_occluder_clear(sec + MEM32(sec + 0x14 + (uint32_t)occ * 4u), &s_m0, fp, use);
        a = F(e + 4) + (U8(e + clr) ? rate : -rate);
        if (a > 1.0f) a = 1.0f;
        if (a < F(e + 8)) a = F(e + 8);
        F(e + 4) = a;
    }
    if (d2s_test() && shot) {   /* testing: the fades in a fall's shot */
        static unsigned t;
        if (t++ % 10u == 0) {
            fprintf(stderr, "[%s] shot fades (eye %.2f %.2f %.2f, left out %d %d):", low ? "AERIAL2" : "AERIAL", d2s_eye[0], d2s_eye[1], d2s_eye[2], !use[0], !use[1]);
            for (i = 0; i < n; i++) fprintf(stderr, " %d:o%d,k%d,%.1f", i, I16(base + (uint32_t)i * 16u), U8(base + (uint32_t)i * 16u + 0xDu), F(base + (uint32_t)i * 16u + 4u));
            fprintf(stderr, "\n"); fflush(stderr);
        }
    }
}

/* ── the water: DOA2U's module on DOA3's copy (d2s_fx_water, as Island /
 * Burai Zenin). Aerial Gardens leaves DOA2U's own callbacks: its water is
 * the floor-6 cells (the pond, the basin), at the ground's height. ───── */
static uint32_t s_wcb_h, s_wcb_low;
static float ag_water_height(float x, float z)
{
    int s = d2s_current();
    (void)x; (void)z;
    /* level water: the upper's 0x1567E0 (1.045, DOA2.xbe 0x442BC0), the
     * lower's 0x162DE0 (1.35, 0x442C4C; rollback.496, was the ground) */
    return doa2u_xbe_f32(s == D2S_AERIAL_DAY || s == D2S_AERIAL_NIGHT ? 0x442BC0u : 0x442C4Cu);
}
static int ag_water_cell(float x, float z)
{
    int s = d2s_current();
    return s >= 0 && doa2u_stage_floor_type(s, d2s_area(s), x, z) == 6;
}

/* ═══ the upper stage (day: 0x154C10) ═══════════════════════════════════ */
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
        sc[0] = F(0x6E54B8u + i * 0x18u); sc[1] = F(0x6E54BCu + i * 0x18u); sc[2] = F(0x6E54C0u + i * 0x18u);   /* 0x18 apart: the offset, then angles DOA2U does not read here */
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
/* object 0xA5's wander (rollback.496): 0x1528D0 starts it, 0x153F20 moves
 * it once a frame (not in the replay or while frozen). Its target
 * (0x6E7A98) flies at 0x6E7AC8 inside a circle (centre 0x6E7A80, radius
 * 0x6E7A90; y +-15 about the centre, bounced); leaving the circle it
 * either bounces off it or turns along it (0x152CA0 / 0x152B00: where its
 * line crosses the circle, the tangent there). The drawn pose 0x6E7AA8
 * follows the target (Core::Math::Damp 0x2ECE0), 0x6E7AB8 its last step
 * (the draw's heading), 0x6E7A94 the bank (DampAngle 0x2ED80). */
#define A5_C   0x6E7A80u   /* the circle's centre */
#define A5_R   0x6E7A90u
#define A5_BANK 0x6E7A94u
#define A5_T   0x6E7A98u   /* the target */
#define A5_P   0x6E7AA8u   /* the drawn pose */
#define A5_D   0x6E7AB8u   /* its last step */
#define A5_V   0x6E7AC8u   /* the target's velocity */
static void damp_f(uint32_t va, float target, float thr, float damp, float max_step)   /* 0x2ECE0 */
{
    float v = F(va), d = target - v, st;
    if (damp == 0.0f || v == target) return;
    if (d > thr) { st = (d - thr) / damp; if (st > max_step) st = max_step; else if (st < 0.0f) return; }
    else if (d < -thr) { st = (d + thr) / damp; if (st > 0.0f) return; if (st < -max_step) st = -max_step; }
    else return;
    F(va) = v + st;
}
static void damp_angle(uint32_t va, int target, int thr, float damp, int max_step)   /* 0x2ED80 */
{
    int v = I32(va), d = (target - v) & 0xFFFF, k;
    if (damp == 0.0f) return;
    if (d != 0 && thr < d && d < 0x10000 - thr) {
        k = (int)((float)(d <= 0x8000 ? d - thr : 0x10000 - d - thr) / damp);
        if (k < 0) k = 0; else if (k > max_step) k = max_step;
        v = d <= 0x8000 ? v + k : v - k;
    }
    I32(va) = v & 0xFFFF;
}
static void a5_init(void)   /* 0x1528D0 */
{
    int i;
    F(A5_P) = -160.0f; F(A5_P + 4) = F(A5_C + 4); F(A5_P + 8) = -35.0f;
    F(A5_T) = -160.0f; F(A5_T + 4) = F(A5_C + 4); F(A5_T + 8) = -35.0f;
    F(A5_V) = 0.0f; F(A5_V + 4) = 0.05f; F(A5_V + 8) = 0.4f;
    F(A5_D) = F(A5_D + 4) = F(A5_D + 8) = 0.0f;
    I32(A5_BANK) = 0;
    for (i = 0; i < 10; i++) { F(A5_T + 4) += 0.05f; F(A5_T + 8) += 0.4f; }
}
static void a5_step(int live)   /* 0x153F20 */
{
    static const float up[3] = { 0.0f, 1.0f, 0.0f };
    static float s_hit[3], s_tan[3];   /* DOA2U leaves its stack's when the line misses */
    float n[3], old[3], c[3], p[3], v[3], q[3], d[3], dn[3], r = F(A5_R), hv, a, b, k, disc, t, rel[3];
    int ang;
    if (frozen(live) || d2s_replay()) return;
    d2s_v3_cross((const float *)P(A5_D), up, n);
    d2s_v3_norm(n);
    hv = sqrtf(F(A5_V) * F(A5_V) + F(A5_V + 8) * F(A5_V + 8));
    k = hv > 0.0f ? sqrtf(F(A5_D + 8) * F(A5_D + 8) + F(A5_D) * F(A5_D)) / hv : 2.0f;
    ang = k <= 1.0f ? (int)(acosf(k) * 10430.378f) : 0;
    damp_angle(A5_BANK, (d2s_v3_dot(n, (const float *)P(A5_V)) > 0.0f ? 1 : -1) * ang, 0xB6, 16.0f, 0x71C);
    memcpy(old, P(A5_P), 12);
    damp_f(A5_P, F(A5_T), 0.1f, 64.0f, 0.5f);
    damp_f(A5_P + 4, F(A5_T + 4), 0.1f, 64.0f, 0.5f);
    damp_f(A5_P + 8, F(A5_T + 8), 0.1f, 64.0f, 0.5f);
    F(A5_D) = F(A5_P) - old[0]; F(A5_D + 4) = F(A5_P + 4) - old[1]; F(A5_D + 8) = F(A5_P + 8) - old[2];
    rel[0] = F(A5_T) - F(A5_C); rel[1] = F(A5_T + 4) - F(A5_C + 4); rel[2] = F(A5_T + 8) - F(A5_C + 8);
    if (rel[1] < -15.0f || rel[1] > 15.0f) F(A5_V + 4) = -F(A5_V + 4);
    F(A5_T + 4) += F(A5_V + 4);
    if (sqrtf(rel[0] * rel[0] + rel[2] * rel[2]) < r) {
        F(A5_T) += F(A5_V); F(A5_T + 4) += F(A5_V + 4); F(A5_T + 8) += F(A5_V + 8);
        return;
    }
    p[0] = F(A5_T); p[1] = 0.0f; p[2] = F(A5_T + 8);
    v[0] = F(A5_V); v[1] = 0.0f; v[2] = F(A5_V + 8);
    c[0] = F(A5_C); c[1] = 0.0f; c[2] = F(A5_C + 8);
    /* 0x152B00: the line p + t v on the circle, the crossing nearest p */
    a = v[0] * v[0] + v[2] * v[2];
    b = (v[0] * (p[0] - c[0]) + v[2] * (p[2] - c[2])) * 2.0f;
    disc = b * b - ((p[2] - c[2]) * (p[2] - c[2]) + (p[0] - c[0]) * (p[0] - c[0]) - r * r) * a * 4.0f;
    if (disc >= 0.0f && a > 0.0f) {
        float sq = sqrtf(disc);
        t = (sq - b) / (a * 2.0f);
        s_hit[0] = p[0] + v[0] * t; s_hit[1] = 0.0f; s_hit[2] = p[2] + v[2] * t;
        if (disc != 0.0f && (s_hit[0] - p[0]) * v[0] + (s_hit[2] - p[2]) * v[2] >= 0.0f) {
            t = (-b - sq) / (a * 2.0f);
            s_hit[0] = p[0] + v[0] * t; s_hit[2] = p[2] + v[2] * t;
        }
        s_tan[0] = -(s_hit[2] - c[2]); s_tan[1] = 0.0f; s_tan[2] = s_hit[0] - c[0];   /* 0x152CA0 */
        d2s_v3_norm(s_tan);
    }
    q[0] = p[0] + v[0]; q[1] = 0.0f; q[2] = p[2] + v[2];
    d[0] = q[0] - s_hit[0]; d[1] = 0.0f; d[2] = q[2] - s_hit[2];
    memcpy(dn, d, 12); d2s_v3_norm(dn);
    n[0] = c[0] - s_hit[0]; n[1] = 0.0f; n[2] = c[2] - s_hit[2];
    d2s_v3_norm(n);
    a = d2s_v3_dot(n, d);
    if (d2s_v3_dot(n, dn) < 0.75f && (int)d2s_fx_rand() % 5 < 4) {
        if (a >= 0.0f) {   /* back inside: on */
            F(A5_T) = q[0]; F(A5_T + 8) = q[2];
            return;
        }
        k = a * -2.0f;     /* off the circle */
        q[0] += n[0] * k; q[2] += n[2] * k;
        k = d2s_v3_dot(n, v) * -2.0f;
        v[0] += n[0] * k; v[2] += n[2] * k;
    } else {               /* along it */
        float tq = d2s_v3_dot(s_tan, d), sg = tq > 0.0f ? 1.0f : -1.0f, tv, nv;
        q[0] = n[0] * fabsf(tq) + s_hit[0] + s_tan[0] * fabsf(a) * sg;
        q[2] = n[2] * fabsf(tq) + s_hit[2] + s_tan[2] * fabsf(a) * sg;
        nv = d2s_v3_dot(n, v); tv = d2s_v3_dot(s_tan, v);
        sg = tv > 0.0f ? 1.0f : -1.0f;
        v[0] = n[0] * fabsf(tv) + s_tan[0] * fabsf(nv) * sg;
        v[2] = n[2] * fabsf(tv) + s_tan[2] * fabsf(nv) * sg;
    }
    F(A5_V) = v[0]; F(A5_V + 8) = v[2];
    F(A5_T) = q[0]; F(A5_T + 8) = q[2];
}
/* 0x152990: object 0xA5 at its pose under the stage's second lights
 * 0x6E7920 */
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
static void camf_init(uint32_t base, uint32_t n)   /* 0x14C810 / the lower's 0x159630 */
{
    uint32_t i;
    for (i = 0; i < n; i++) {
        uint32_t b = base + i * 0x54u;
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
static void camf_update(uint32_t base, uint32_t n, int area, int cut)   /* 0x14F5B0 / the lower's 0x15C1A0 */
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
    for (i = 0; i < n; i++) {
        uint32_t b = base + i * 0x54u;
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
/* rollback.496: the lower's basin runs the same system (0x160750 calls
 * 0x154950 / 0x14ED90; its Init 0x14E950(slot, 0xBD), 0x14ECF0(0x6EB368,
 * 0x6EB36C), the water 0x162DE0): what differs is here */
static struct { float y; int stage; uint32_t ring_obj, drop_objs, drop_tex; } s_spl;
#define AG_WATER_Y (s_spl.y)
#define X_SPL_BONES 0x6E7FF4u
#define X_DROP_OBJS 0x6E7FFCu
#define X_DROP_TEX  0x6E8000u
#define X_DROP_PTS  0x6E7FD8u
#define A_RINGS     D2S_VA(0x9BB908u)   /* DOA3's water module: 12 bone-height rings, 0xF8 each */
typedef struct { float p[3], v[3], a, amax, s, sy; int16_t life, rot; int8_t spin; } AgRing;
typedef struct { float p[3], v[3], s, a; uint16_t type; int16_t life; } AgDrop;
static AgRing s_ring[100];
static AgDrop s_drop[200];
static uint32_t s_pts_buf;
static int wet(int t) { return t == 6 || t == 9 || t == 5; }
static int floor_up(float x, float z) { return doa2u_stage_floor_type(s_spl.stage, d2s_area(s_spl.stage), x, z); }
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
        additive(s_spl.ring_obj, r->a);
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
                additive(U16(s_spl.drop_objs + (uint32_t)t * 2u), d->a);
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
            d2s_points_draw(d2s_tex_at(U16(s_spl.drop_tex + (uint32_t)t * 2u)), s_pts_buf, n);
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
 * object 81, from the core's d2s_efc_obj (2026-12-20; before, the mists ran
 * and drew nothing). ── */
#define X_MIST 0x6E7038u
#define N_MIST_BOX 11
#define N_MIST 75
typedef struct { float p[3], v[3]; int32_t rot; float s, a, age; int16_t fade; uint8_t box; } AgMist;
/* rollback.496: a set of boxes and its pools; the lower runs 0x151D30 /
 * 0x1518B0 on its own 6 boxes (0x6E9600) and draws with the fade 0x159E20 */
typedef struct {
    uint32_t boxes; int nbox;
    AgMist m[5][N_MIST];
    int16_t head[5];
    uint8_t hidden[N_MIST_BOX];
} AgMistSet;
static AgMistSet s_mist_up = { X_MIST, N_MIST_BOX }, s_mist_low = { 0x6E9600u, 6 };
static uint32_t efc_obj(unsigned k) { return d2s_efc_obj(k); }   /* the core's efc0.xpr (2026-12-20) */
static void mist_reset(AgMistSet *ms)
{
    int k, i;
    for (k = 0; k < 5; k++) {
        ms->head[k] = 0;
        for (i = 0; i < N_MIST; i++) { memset(&ms->m[k][i], 0, sizeof(AgMist)); ms->m[k][i].age = -1.0f; }
    }
}
static void mist_spawn(AgMistSet *ms, int live)   /* 0x151D30 */
{
    float st = d2s_time_step();
    int i;
    for (i = 0; i < ms->nbox; i++) {
        uint32_t r = ms->boxes + (uint32_t)i * 0x6Cu;
        int pool = I8(r + 0x52) & 3, h;
        float t, p[3];
        AgMist *m;
        if (I8(r + 0x64) >= 0) {
            int vis = d2s_sphere_visible((const float *)P(r + 0x54), F(r + 0x60));
            ms->hidden[i] = (uint8_t)!vis;
            if (!vis) continue;
        } else ms->hidden[i] = 0;
        if (U32(r + 0x68) || frozen(live)) continue;   /* no box has a test in DOA2.xbe */
        if (!(d2s_rndf() < F(r + 0x4C) * st)) continue;
        t = d2s_rndf();
        p[0] = F(r) + (F(r + 0x10) - F(r)) * t;
        p[1] = F(r + 4) + (F(r + 0x14) - F(r + 4)) * t;
        p[2] = F(r + 8) + (F(r + 0x18) - F(r + 8)) * t;
        h = (ms->head[pool] + 1) % N_MIST;   /* 0x14DA80 */
        ms->head[pool] = (int16_t)h;
        m = &ms->m[pool][h];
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
static void mist_move(AgMistSet *ms, int live)   /* 0x1518B0 */
{
    float st = d2s_time_step();
    int k, i;
    if (frozen(live)) return;
    for (k = 0; k < 5; k++)
        for (i = 0; i < N_MIST; i++) {
            AgMist *m = &ms->m[k][i];
            uint32_t r = ms->boxes + (uint32_t)m->box * 0x6Cu;
            if (!(m->age >= 0.0f) || ms->hidden[m->box] >= 1) continue;
            m->age += st;
            m->p[0] += m->v[0] * st; m->p[1] += m->v[1] * st; m->p[2] += m->v[2] * st;
            m->rot += (int32_t)(st * 182.04445f);
            m->v[1] += F(r + 0x44);
            m->a *= F(r + 0x40);
            if (m->s < F(r + 0x38)) m->s *= F(r + 0x34);
            if (m->p[1] < F(r + 0x48) || m->a < 0.025f) m->age = -1.0f;
        }
}
/* 0x14DB30 with the fade callback: the upper's 0x14DCD0 (fades 0-7: the
 * camera fade 0x6E5064), the lower's 0x159E20 (case 0: 0x6E91EC; the other
 * cases read the fall-camera flag 0xE141C4: here 0x6E91EC too) */
static void mist_draw(AgMistSet *ms, int lower)
{
    uint32_t spr = efc_obj(81);
    int k, i, drawn = 0;
    if (!spr) return;
    for (k = 0; k < 5; k++)
        for (i = 0; i < N_MIST; i++) {
            const AgMist *m = &ms->m[k][i];
            uint32_t r = ms->boxes + (uint32_t)m->box * 0x6Cu;
            float fade = lower ? (m->fade >= 0 && m->fade <= 5 ? F(0x6E91ECu) : 1.0f)
                               : (m->fade >= 0 && m->fade <= 7 ? F(0x6E5064u) : 1.0f), in = (float)I16(r + 0x50);
            if (!(0.0f < m->age) || ms->hidden[m->box] >= 1 || !(0.0f < fade)) continue;
            d2s_w = d2s_world;
            d2s_w_translate(m->p[0], m->p[1], m->p[2]);
            d2s_w_rh(&s_bb);
            d2s_w_rot_z((uint32_t)m->rot & 0xFFFFu);
            d2s_w_scale3(m->s, m->s, 1.0f);
            d2s_set_blend(0x302, 0x303);
            d2s_w_apply();
            d2s_draw_object(spr, m->a * (in <= m->age ? 1.0f : m->age / in) * fade);
            if (!drawn++ && d2s_test()) {   /* testing: where the mist draws (every 300th frame with any) */
                static unsigned s_n;
                if (s_n++ % 300 == 0) { fprintf(stderr, TAG " mist (%s): drawing, first at %.2f %.2f %.2f size %.2f alpha %.2f\n",
                                                lower ? "lower" : "upper", m->p[0], m->p[1], m->p[2], m->s, m->a); fflush(stderr); }
            }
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
 * triggers them every frame). Record 0x75 is the wall splat: DOA2U plays it
 * at bone 0 of the first fighter whose slam-3 splat flag 0xDF3A78
 * (FUN_001021E0, set by ProcessWallSplatAndSlamEffects 0x107B60) is up; here
 * the core's splat_rec on DOA3's splat edge (d2s.c se_splats; until
 * 2026-12-20 it was wrongly played at a fall's landing). The reset's stops
 * are the core's round reset; SE 0x76 comes from Bass's throw
 * (FUN_0026AF80, DOA2U move 0x177): no DOA3 mapping (ISLAND_PORT.md 10). */
static void up_ses(int live)
{
    uint32_t r;
    if (frozen(live)) return;
    for (r = 0x6F; r <= 0x72; r++) d2s_se_resume(r);
}

/* ── the water (2026-12-20): DOA2U's reflective water (d2s_rwater, the
 * core's port of 0x26BD20-0x26D7C0). Before, the surfaces 0x95 (the pond)
 * and 0x8D (the basin) had their render flags set and nothing drew them.
 *   upper: textures 0x2D, 0x90-0xA0 (0x14D640); plane 1.0, light (0.74,
 *     0.525, -0.4215), refresh 10 in area 0 and 1 or 2 in the garden
 *     (0x151730, 0x14D830); the mirrored scene 0x14D6F0 with the fighters
 *     in the garden (0x153590); the surface at the stage matrix (0x14D930).
 *   lower: textures 0x30, 0x7B-0x8B (0x1596A0); plane 1.3, the default
 *     block (0x15FA20); the mirrored scene 0x15C550 with the fighters, and
 *     the surface (0x159750), both only out of area 0 (0x15F950). ──────── */
static D2SRWater s_rw_up, s_rw_low;
static int s_rw_up_made, s_rw_low_made, s_rw_area;
static void rw_up_params(D2SRWaterParams *p, int area)
{
    uint32_t i;
    d2s_rwater_defaults(p);
    p->tex[0] = 0x2D;
    for (i = 0; i < 17; i++) p->tex[1 + i] = (uint16_t)(0x90u + i);
    p->y = 1.0f;
    p->light[0] = 0.74f; p->light[1] = 0.525f; p->light[2] = -0.4215f;   /* 0x3F3D70A4, 0x3F066666, 0xBED7CED9 */
    p->every = area == 0 ? 10u : 1u;
}
static void rw_up_scene(void)
{
    static const uint16_t k_obj[13] = { 0x44, 0x4B, 0x4C, 0x4D, 0x51, 0x50, 0x47, 0x3C, 0x8E, 0x8C, 0x89, 0x94, 0x93 };   /* 0x6E6F94 */
    static const uint16_t k_add[6] = { 0x99, 0x08, 0x0B, 0x0E, 0x11, 0x14 };                                             /* 0x6E6FB4 */
    int s = d2s_current(), i;
    if (s < 0) return;
    lights_stage(s);
    at_stage();
    if (d2s_area(s) != 0) d2s_rwater_put(d2s_obj_at(0x92));   /* 0x6E6FB0 (DOA2U also when 0x8A39F0 == 1) */
    for (i = 0; i < 13; i++) d2s_rwater_put(d2s_obj_at(k_obj[i]));
    for (i = 0; i < 3; i++) {   /* 0x14D040(1, 1): the entries flagged */
        uint32_t e = 0x6E5CF8u + (uint32_t)i * 0x18u;
        if (!U32(e + 4u)) continue;
        at_stage();
        tr_vec((const float *)P(e - 0x10u));
        d2s_w_rot_y(U32(e));
        d2s_rwater_put(d2s_obj_at(1));
    }
    at_stage();
    d2s_set_blend(0x302, 1);
    for (i = 0; i < 6; i++) d2s_rwater_put(d2s_obj_at(k_add[i]));
    d2s_set_blend(0x302, 0x303);
}
static void rw_up_fx0(void)
{
    int s = d2s_current();
    if (s < 0 || s_rw_up_made <= 0) return;
    d2s_rwater_reflect(&s_rw_up, rw_up_scene, d2s_area(s) == 1);
}
static void rw_up_fx1(void)
{
    if (s_rw_up_made <= 0) return;
    d2s_rwater_draw(&s_rw_up, d2s_obj_at(0x95), &s_stage);
}
/* the upper's Init (0x154AF0 / night 0x158A90), what of it is ported */
static void up_load(int v)
{
    (void)v;
    a5_init();                                                                /* 0x1528D0 */
    d2s_fx_water_init(s_wcb_h, s_wcb_low, 0);
    rflags(0x3E, 1); rflags(0x3F, 1); rflags(0x40, 1); rflags(0x41, 1); rflags(0x95, 1);   /* 0x151730 */
    {   D2SRWaterParams p;   /* 0x14D640 + 0x151730: the water */
        rw_up_params(&p, 0);
        if (!s_rw_up_made) s_rw_up_made = d2s_rwater_create(&s_rw_up, &p) ? 1 : -1;
        else if (s_rw_up_made > 0) d2s_rwater_params(&s_rw_up, &p);
        if (s_rw_up_made > 0) d2s_rwater_reload(&s_rw_up);
        s_rw_area = -1;
    }
    camf_init(U_CAMB, 22);                                                                   /* 0x14C810 */
    up_cyl_init();
    up_spin_init();
    swing_load(); swing_init();   /* 0x14DCF0, 0x14DD70 */
    bird_load(); bird_init();     /* 0x14E290, 0x153D80 */
}
static uint8_t s_rp_dedup_break = 0xFF, s_rp_dedup_balc = 0xFF, s_rp_dedup_rope = 0xFF, s_rp_dedup_pot = 0xFF;
static void up_round(void)
{
    uint32_t i;
    d2s_fx_water_reset();
    camf_init(U_CAMB, 22);
    up_cyl_init();
    rail_reset();
    hang_reset();
    for (i = 0; i < 26; i++) F(U_FADES + 4u + i * 16u) = 1.0f;
    s_rumble_t = -1;
    s_rp_break = s_rp_dedup_break = 0xFF;
    splash_reset();
    mist_reset(&s_mist_up);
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
    s_spl.y = ag_water_height(0.0f, 0.0f); s_spl.stage = s; s_spl.ring_obj = 0x9F; s_spl.drop_objs = X_DROP_OBJS; s_spl.drop_tex = X_DROP_TEX;
    lights_stage(s);
    if (s_rw_up_made > 0 && !night) {   /* the water: 0x14D830's refresh by area, 0x26C140, extra effects 0 / 1 */
        if (area != s_rw_area) { D2SRWaterParams p; rw_up_params(&p, area); d2s_rwater_params(&s_rw_up, &p); s_rw_area = area; }
        d2s_rwater_step(&s_rw_up, !frozen(live));
        d2s_extra_effect(0, rw_up_fx0);
        d2s_extra_effect(1, rw_up_fx1);
    }
    bonelines_step();
    if (live) { rail_debris_step(); rumble_frame(); }
    if (area == 0) {
        camf_update(U_CAMB, 22, area, cut);           /* 0x14F5B0 */
        up_150f70(area);
        if (live) occ_fades(s, U_FADES, 26, area, cut, 2);   /* 0x14F970 */
        hang_hits(live);
        if (live) hang_sway();
        hang_draw();
    } else {
        if (live) occ_fades(s, U_FADES, 26, area, cut, 2);
        up_14c880();
        camf_update(U_CAMB, 22, area, cut);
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
    a5_step(live);                                  /* 0x153F20 */
    up_152990();
    mist_spawn(&s_mist_up, live);                   /* 0x151D30 */
    mist_move(&s_mist_up, live);                    /* 0x1518B0 */
    up_14d830(live);
    up_ses(live);                                   /* 0x14F2F0 */
    up_edges(s, live);
    /* extra effect 1 (0x153590) */
    d2s_draw_slot(1);
    at_stage();
    up_14cba0(live);
    at_stage();
    ex700(0x9C, 1.0f);
    ex700(0x9B, 1.0f);
    up_14d930();
    at_stage();
    ex700(0x17, 1.0f);
    up_151190();
    mist_draw(&s_mist_up, 0);
    up_14d2f0(area, 0);
    rings_draw();
    drops_draw();
    /* extra effect 3 (0x14F280): the lights back, 0x14D3E0, the water */
    d2s_draw_slot(3);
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

/* ═══ the lower stage (day: 0x160750) ═══════════════════════════════════
 * rollback.496: the whole of 0x160750 (it drew only its scenery before):
 * the camera fades 0x15C1A0, the pots 0x160240 / 0x15DB20 (and their
 * pieces 0x15DE40 / 0x15AB10), the balcony and its break 0x15FAC0 /
 * 0x15D1E0 / 0x160100 / 0x15D270, the upper railing seen from below and the
 * arrival debris 0x15A4F0 / 0x15A580 / 0x15CFD0 / 0x15A7C0, the arrival SEs
 * 0x15C610, the falling stones 0x15F200 / 0x15B9E0, the basin railing (rope)
 * 0x15E010 / 0x15E6F0 / 0x15E960 and its debris 0x15B230 / 0x15ED30 /
 * 0x15B4F0, the mist, the water's splashes, 0x15CA40, and the extra effects
 * 0 (0x15F8F0), 1 (0x15F950), 3 (0x159520). */
#define L_FADES 0x6E90B8u   /* 22 occlusion fades */
#define L_CAMB  0x6E9250u   /* 10 camera fades (0x54 apart; 0x159630 init) */
#define L_CAMF  0x6E92A0u   /* ... their alphas */
#define L_OCC14 0x6E9218u   /* 14 s32 fade indexes copied by 0x15BD70's tail (to 0xE13F08) */
#define L_BALC  0x6E9CA8u   /* g_abAerialGardensLowerBalcony: 4 x 0x2C {pos, rx +0x10, ry +0x14, rz +0x18, s16 camera fade +0x20, broken +0x24, 1.0 +0x28} */
#define L_BALC_OBJS     0x6E9E0Cu   /* s16 {whole A, whole B, broken} */
#define L_BALC_DEB_OBJS 0x6E9DF8u   /* 10 s16 */
#define L_BALC_DEB_OFS  0x6E9D58u   /* 10 x 0x10 offsets in the piece's frame */
#define L_ROPE   0x6EAEB0u   /* g_abAerialGardensLowerRailing: 14 x 0x30 {p0, p3, s16 fades +0x18 / +0x1A, s8 pieces +0x1C, broken +0x1E, a +0x20, b +0x24, va +0x28, vb +0x2C} */
#define L_ROPE_K 0x6EAE98u   /* the sway's angle scale, damping, spring, coupling, the wind's gain */
#define L_ROPE_C 0x6EB150u   /* the debris' centre x (+8 z) */
#define L_POTS   0x6EA050u   /* 100 x 0x18 {pos, -, rot y +0x10, type +0x14, broken +0x15} */
#define L_POT_WHOLE  0x6EA040u   /* s16 objects by type */
#define L_POT_BROKEN 0x6EA048u
#define L_POT_OFS    0x6EA9D8u   /* 8 x 0x10 the pieces' offsets */
#define L_POT_SPEED  0x6EAA68u   /* 8 floats */
#define L_POT_PIECES 0x6EAA58u   /* 8 s16 objects */
#define L_ARR_OBJS   0x6E9B90u   /* 17 s16: the arrival debris */
#define L_RAIL_UP    0x6E9A28u   /* 15 x 0x18 {pos, rot y +0x10, s32 the upper's railing piece +0x14} */
#define L_MORPH      0x6E9888u   /* 2 groups x 3 x 0x40 {sphere, period +0x10, s16 t +0x14, s16 t2 +0x16, v +0x18} */
#define L_MORPH_OBJS 0x6E9A08u
#define L_FADE_A     0x6E91ECu   /* the stage's general fade (occlusion fade 0x13) */
static void zbias(uint32_t v) { PUSH32(esp, v); PUSH32(esp, 0); sub_001DE390(); }   /* D3DDevice_SetRenderState_ZBias */
static float l_cam(int i) { return i < 0 ? 1.0f : cam_a(L_CAMF, i); }
static float l_occ14(int k) { int i = I32(L_OCC14 + (uint32_t)k * 4u); return i < 0 ? 1.0f : occ_a(L_FADES, i); }   /* 0xE13F08 + k * 4 */
static int in_fall(int f) { return MEM8(D2S_PLAYERS + (uint32_t)f * 0x68u + 0x50u) != 0; }   /* DOA2U's InStageFall (Fighter +0x54) */
static int fall_camera(void)   /* DOA2U's camera 6 / 0x1B */
{
    return d2s_replay() ? (in_fall(0) || in_fall(1)) && MEM8(A_TIER_DONE) != 0 : d2s_fall_shot();
}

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
/* 0x15D8F0: objects 0x80 / 0x81 at 5 places (0x6E9E18, 0x18 apart {pos,
 * rot +0x10, s16 camera fades +0x14 / +0x16}), objects 9 and 10 */
static void low_15d8f0(void)
{
    float f1 = F(L_FADE_A), a, b;
    uint32_t i;
    for (i = 0; i < 5; i++) {
        uint32_t e = 0x6E9E18u + i * 0x18u;
        int ia = I16(e + 0x14), ib = I16(e + 0x16);
        at_stage();
        tr_vec((const float *)P(e));
        d2s_w_rot_y(U32(e + 0x10));
        a = ia < 0 ? 0.0f : cam_a(L_CAMF, ia);
        b = ib < 0 ? 0.0f : cam_a(L_CAMF, ib);
        a = (a > b ? a : b) * f1;
        if (f1 < 1.0f) d2s_draw_alpha(0x80, a); else op(0x80);
        opa(0x81, a);
    }
    at_stage();
    opa(9, F(0x6E919Cu));
    opa(10, F(0x6E911Cu) * F(0x6E919Cu));
}
/* 0x15FB80 */
static void low_15fb80(int area)
{
    float f19 = F(L_FADE_A), k;
    at_stage();
    opa(0x4E, f19);
    opa(area == 0 ? 0x4F : 0x50, F(0x6E90DCu) * f19);
    low_15d8f0();
    at_stage();
    if (f19 < 1.0f) { if (area == 0) d2s_draw_alpha(0xE, f19); else op(0x11); }
    else op(area == 0 ? 0xE : 0x11);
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
/* 0x15A9C0: the basin railing's posts, object 0x42 at 9 places (0x6E9E90,
 * 0x18 apart, as 0x15AA20's; the chains hang between them) */
static void low_15a9c0(void)
{
    uint32_t i;
    for (i = 0; i < 9; i++) {
        uint32_t v = 0x6E9E90u + i * 0x18u;
        at_stage();
        tr_vec((const float *)P(v));
        d2s_w_rot_y(U32(v + 0x10));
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

/* ── the arrival (0x15BB60): DOA2U counts the falls out of the basin (from
 * TransitionID 4-6 or 8-10 to another: E13EE1) and flags the frame of one
 * (E13EE2); the stage below is the same stage again, so the broken pieces
 * move to the copy above (0x15ACD0, 0x15AFF0) and the balcony, pots and
 * mists start whole. The phase is DOA3's transition (0xC59862). ───────── */
static struct {
    int ee1, ee2;          /* E13EE1 / E13EE2 */
    int tid;               /* E13EE0 */
    int phase, phase_t;    /* the transition seen, its frame (E13EF0) */
    int faller;            /* E141C8 */
    int jump_se;           /* the jumper's SE played this phase */
} s_arr;

/* ── the pots on the balcony (0x160240 / 0x15DCF0 / 0x15DE40 / 0x15AB10 /
 * 0x15DB20): a fighter slamming into the ground (DOA2U GroundSlamType, DOA3
 * Player +0x62) within 0.5 of a whole pot breaks it: 8 pieces, SE 0x82.
 * DOA2U also breaks one under a fighter landing with some of its own
 * animations (tables 0x6EA9B0 / 0x6EA9C4 / 0x6EA9CC, DOA2U AnimDefIds):
 * DOA3's animations are not DOA2U's, so those are left out. ─────────── */
typedef struct { float p[3], v[3]; int16_t rx, ry, drx, dry, piece; int8_t pot, state; } AgPiece;   /* 0x24 at *0xE13D34 */
static AgPiece s_piece[64];
static uint8_t s_rp_pot = 0xFF;
static AgPiece *piece_alloc(void)   /* 0x15AA80 */
{
    int i;
    for (i = 0; i < 64; i++) if (s_piece[i].state == 0) return &s_piece[i];
    return &s_piece[d2s_fx_rand() & 63u];
}
static void pot_break(int k)   /* 0x160240's break: 0x15DCF0, SE 0x82 */
{
    uint32_t e = L_POTS + (uint32_t)k * 0x18u;
    float x = F(e), z = F(e + 8), q[4];
    int i;
    for (i = 0; i < 8; i++) {
        AgPiece *pc = piece_alloc();
        uint32_t o = L_POT_OFS + (uint32_t)i * 0x10u;
        pc->state = 1;
        pc->p[0] = F(o) + x;
        pc->p[2] = F(o + 8) + z;
        pc->p[1] = d2s_ground_height(pc->p[0], pc->p[2]) + F(o + 4);
        pc->v[0] = (0.5f - d2s_rndf()) * 0.01f;
        pc->v[2] = (0.5f - d2s_rndf()) * 0.01f;
        pc->v[1] = (d2s_rndf() * 0.03f + 0.02f) * F(L_POT_SPEED + (uint32_t)i * 4u);
        pc->rx = pc->ry = 0;
        pc->drx = (int16_t)((int)d2s_fx_rand() % 0x71C - 0x38E);
        pc->dry = (int16_t)((int)d2s_fx_rand() % 0x71C - 0x38E);
        pc->piece = (int16_t)i;
        pc->pot = (int8_t)k;
    }
    q[0] = x; q[1] = d2s_ground_height(x, z); q[2] = z; q[3] = 0.0f;
    d2s_se_trigger(0x82, q);
    U8(e + 0x15) = 1;
    s_rp_pot = (uint8_t)k;
}
static void pots_reset(void)   /* 0x15DAC0 */
{
    uint32_t k;
    for (k = 0; k < 100; k++) U8(L_POTS + k * 0x18u + 0x15u) = 0;
    for (k = 0; k < 64; k++) s_piece[k].state = 0;
}
static void pots_hits(int live)
{
    int f, k;
    if (!live || d2s_replay() || !d2s_live_fight() || MEM8(A_PAUSED) == 1) return;
    for (f = 0; f < 2; f++) {
        uint32_t p = D2S_PLAYERS + (uint32_t)f * 0x68u;
        if (!d2s_fighter_shown(f) || !d2s_slam_type(f)) continue;
        for (k = 0; k < 100; k++) {
            uint32_t e = L_POTS + (uint32_t)k * 0x18u;
            if (U8(e + 0x15)) continue;
            if (fabsf(MEMF(p + 4u) - F(e)) < 0.5f && fabsf(MEMF(p + 0xCu) - F(e + 8)) < 0.5f) pot_break(k);
        }
    }
}
static void pieces_move(int live)   /* 0x15DE40 */
{
    float st = d2s_time_step();
    int i;
    if (frozen(live)) return;
    for (i = 0; i < 64; i++) {
        AgPiece *pc = &s_piece[i];
        float g;
        if (!pc->state) continue;
        if (!(pc->pot < 0 || (pc->pot < 100 && U8(L_POTS + (uint32_t)pc->pot * 0x18u + 0x15u)))) { pc->state = 0; continue; }
        pc->p[0] += pc->v[0] * st; pc->p[1] += pc->v[1] * st; pc->p[2] += pc->v[2] * st;
        pc->rx = (int16_t)(pc->rx + (int16_t)(int)((float)pc->drx * st));
        pc->ry = (int16_t)(pc->ry + (int16_t)(int)((float)pc->dry * st));
        g = d2s_ground_height(pc->p[0], pc->p[2]);
        if (g + 0.01f <= pc->p[1]) { if (pc->state > 0) pc->v[1] -= st * 0.00272f; continue; }
        if (pc->v[1] < 0.0f) { pc->v[1] *= -0.5f; if (pc->state < 0x40) pc->state++; }
        if ((pc->v[1] > 0.0f && pc->v[1] < 0.0025f) || pc->state > 0x3F) {
            pc->v[0] = pc->v[1] = pc->v[2] = 0.0f;
            pc->drx = pc->dry = 0;
            pc->rx = (int16_t)((d2s_fx_rand() & 1u) ? 0 : 0x8000);
            pc->state = -1;
        }
    }
}
static void pieces_draw(int area)   /* 0x15AB10 (DOA2U batches them by piece) */
{
    int i;
    if (area != 0) return;
    for (i = 0; i < 64; i++) {
        const AgPiece *pc = &s_piece[i];
        if (!pc->state) continue;
        d2s_w = d2s_world;
        d2s_w_translate(pc->p[0], pc->p[1], pc->p[2]);
        d2s_w_rot_y((uint32_t)(int32_t)pc->ry & 0xFFFFu);
        d2s_w_rot_x((uint32_t)(int32_t)pc->rx & 0xFFFFu);
        op(U16(L_POT_PIECES + (uint32_t)(pc->piece & 7) * 2u));
    }
    at_stage();
}
static void pots_draw(int area)   /* 0x15DB20: from the basin only in the fall's shots */
{
    float a = F(L_FADE_A);
    uint32_t k;
    if (area != 0 && !fall_camera()) return;
    for (k = 0; k < 100; k++) {
        uint32_t e = L_POTS + k * 0x18u, t = U8(e + 0x14) & 3u;
        at_stage();
        tr_vec((const float *)P(e));
        d2s_w_rot_y(U32(e + 0x10));
        opa((uint32_t)I16((U8(e + 0x15) ? L_POT_BROKEN : L_POT_WHOLE) + t * 2u), a);
    }
    at_stage();
}

/* ── the balcony (0x15FCE0 / 0x15D580 / 0x15D270): a fighter falling over
 * its edge (WallSplatState 4, D2S_EV_OVER_WALL) in area 0 breaks the piece
 * nearest its wall point: 10 pieces thrown, SE 0x7C, rumble 0x2B6. One
 * piece is broken at a time (the replay's +0x48). ─────────────────────── */
typedef struct { float p[3], v[3]; int32_t rx, ry, drx, dry; float life; float age; uint32_t obj; } AgDebris;
static AgDebris s_bdeb[10];
static int s_balc_on, s_balc_piece = -1;   /* E141A8, the broken piece */
static uint8_t s_rp_balc = 0xFF;
static void balc_reset(void)   /* 0x15A8E0 */
{
    int i;
    for (i = 0; i < 4; i++) { U32(L_BALC + (uint32_t)i * 0x2Cu + 0x24u) = 0; F(L_BALC + (uint32_t)i * 0x2Cu + 0x28u) = 1.0f; }
    for (i = 0; i < 10; i++) { s_bdeb[i].obj = (uint32_t)I16(L_BALC_DEB_OBJS + (uint32_t)i * 2u); s_bdeb[i].age = -1.0f; }
    s_balc_on = 0;
    s_balc_piece = -1;
}
static void balc_rot(uint32_t e)
{
    d2s_m_ident(&d2s_w);
    d2s_w_rot_z(U32(e + 0x18)); d2s_w_rot_y(U32(e + 0x14)); d2s_w_rot_x(U32(e + 0x10));
}
static void balc_debris(int piece)   /* 0x15D580 */
{
    uint32_t e = L_BALC + (uint32_t)piece * 0x2Cu;
    float dir[3] = { 0.0f, 0.0f, 1.0f }, q[4];
    D2SMat r;
    int i;
    push_w();
    balc_rot(e);
    r = d2s_w;
    d2s_m_dir(&r, dir, dir);
    d2s_v3_norm(dir);
    s_balc_on = 1;
    for (i = 0; i < 10; i++) {
        AgDebris *d = &s_bdeb[i];
        float off[3];
        d2s_m_point(&r, (const float *)P(L_BALC_DEB_OFS + (uint32_t)i * 0x10u), off);
        d->p[0] = F(e) + off[0]; d->p[1] = F(e + 4) + off[1]; d->p[2] = F(e + 8) + off[2];
        d->v[0] = ((d2s_rndf() - 0.5f) * 0.5f + dir[0]) * 0.05f;
        d->v[1] = ((d2s_rndf() - 0.25f) * 0.1f + dir[1]) * 0.05f;
        d->v[2] = (d2s_rndf() - 0.5f) * 0.025f + dir[2] * 0.05f;
        d->rx = d->ry = 0;
        d->drx = (int32_t)d2s_fx_rand() % 0xE38 - 0x71C;
        d->dry = (int32_t)d2s_fx_rand() % 0xE38 - 0x71C;
        d->life = 6.5f;
        d->age = 0.0f;
    }
    pop_w();
    q[0] = F(e); q[1] = F(e + 4) + 1.0f; q[2] = F(e + 8); q[3] = 0.0f;
    d2s_se_trigger(0x7C, q);
    s_rumble_t = 0;
}
static void balc_break_piece(int piece)
{
    if (piece < 0 || piece > 3) return;
    s_balc_piece = piece;
    balc_debris(piece);
    s_rp_balc = (uint8_t)piece;
}
static void balc_break(int f)
{
    float q[3], best = 500.0f;
    int i, pick = -1;
    q[0] = MEMF(A_WALL_POINT + (uint32_t)f * 0x10u);
    q[1] = MEMF(D2S_PLAYERS + (uint32_t)f * 0x68u + 8u);
    q[2] = MEMF(A_WALL_POINT + (uint32_t)f * 0x10u + 8u);
    for (i = 0; i < 4; i++) {
        float l = d2s_v3_dist(q, (const float *)P(L_BALC + (uint32_t)i * 0x2Cu));
        if (l < best) { best = l; pick = i; }
    }
    if (pick < 0) return;
    balc_break_piece(pick);
    fprintf(stderr, TAG " balcony piece %d broken by fighter %d\n", pick, f);
    fflush(stderr);
}
static void balc_step(int live)   /* 0x15FCE0's flight */
{
    float st = d2s_time_step();
    int i;
    if (!s_balc_on || frozen(live)) return;
    for (i = 0; i < 10; i++) {
        AgDebris *d = &s_bdeb[i];
        float g, y0;
        if (d->age < 0.0f) continue;
        if (d2s_replay() && st < 0.0f) { d->age = -1.0f; continue; }
        d->life -= st * 0.05f;
        if (d->life < 0.0f) { d->age = -1.0f; continue; }
        if (d->p[1] + 1.0f < 4.0f) {
            g = (d->p[0] < -7.25f || d->p[0] > 1.85f || d->p[2] < 0.915f || d->p[2] > 11.4f) ? 0.13f : 6.75f;
            if (d->p[1] + 1.0f < g) {
                int32_t k;
                d->v[0] *= 0.5f; d->v[1] *= -0.35f; d->v[2] *= 0.5f;
                k = (int32_t)((float)d->drx * -0.8f); d->drx = k - (int32_t)((float)k * -0.25f);
                k = (int32_t)((float)d->dry * -0.8f); d->dry = k - (int32_t)((float)k * -0.25f);
            }
        }
        y0 = d->p[1];
        d->p[0] += d->v[0] * st; d->p[1] += d->v[1] * st; d->p[2] += d->v[2] * st;
        d->rx += (int32_t)((float)d->drx * st);
        d->ry += (int32_t)((float)d->dry * st);
        d->v[1] -= st * 0.00272f;
        (void)y0;   /* DOA2U splashes a piece entering the basin (0x27CFF0): no DOA3 entry for it (docs) */
        d->age += st;
    }
}
static void balc_draw(void)   /* 0x15D270 */
{
    float k = l_occ14(11);   /* 0xE13F34 */
    D2SMat rot;
    int i;
    d2s_set_blend(0x302, 0x303);
    if (s_balc_on && s_balc_piece >= 0) {
        push_w();
        balc_rot(L_BALC + (uint32_t)s_balc_piece * 0x2Cu);
        rot = d2s_w;
        pop_w();
        for (i = 0; i < 10; i++) {
            const AgDebris *d = &s_bdeb[i];
            if (d->age < 0.0f) continue;
            at_stage();
            d2s_w_translate(d->p[0], d->p[1], d->p[2]);
            d2s_w_rh(&rot);
            d2s_w_rot_x((uint32_t)d->rx & 0xFFFFu);
            d2s_w_rot_y((uint32_t)d->ry & 0xFFFFu);
            opa(d->obj, d->life);
        }
    }
    for (i = 0; i < 4; i++) {
        uint32_t e = L_BALC + (uint32_t)i * 0x2Cu;
        float a = l_cam(I16(e + 0x20)) * k;
        U32(e + 0x24) = i == s_balc_piece;
        at_stage();
        tr_vec((const float *)P(e));
        d2s_w_rot_z(U32(e + 0x18)); d2s_w_rot_y(U32(e + 0x14)); d2s_w_rot_x(U32(e + 0x10));
        if (!U32(e + 0x24)) {
            if (a < 1.0f) { d2s_draw_alpha((uint32_t)I16(L_BALC_OBJS), a); d2s_draw_alpha((uint32_t)I16(L_BALC_OBJS + 2u), k); }
            else { op((uint32_t)I16(L_BALC_OBJS)); op((uint32_t)I16(L_BALC_OBJS + 2u)); }
        } else opa((uint32_t)I16(L_BALC_OBJS + 4u), a);
    }
    at_stage();
}
/* 0x15A870: object 0xB3 at 11 places (0x6E9BB8, 0x14 apart {pos, rot}) */
static void low_15a870(void)
{
    uint32_t i;
    for (i = 0; i < 11; i++) {
        uint32_t v = 0x6E9BB8u + i * 0x14u;
        at_stage();
        tr_vec((const float *)P(v));
        d2s_w_rot_y(U32(v + 0x10));
        op(0xB3);
    }
    at_stage();
}
/* 0x15AA20: object 0x42 at 9 places (0x6E9F68, 0x18 apart) */
static void low_15aa20(void)
{
    uint32_t i;
    for (i = 0; i < 9; i++) {
        uint32_t v = 0x6E9F68u + i * 0x18u;
        at_stage();
        tr_vec((const float *)P(v));
        d2s_w_rot_y(U32(v + 0x10));
        op(0x42);
    }
    at_stage();
}

/* ── the arrival from the upper stage (0x15A4F0 / 0x15A580 / 0x15CFD0 /
 * 0x15A7C0): during the transition the upper's railing is drawn above
 * (object 0xA0, its broken pieces left out), and a faller who broke it
 * (TransitionIDs 2-4, one of pieces 6-24 broken) brings 17 pieces down with
 * them round the higher fighter ───────────────────────────────────────── */
typedef struct { float p[3], v[3]; int32_t r[3], dr[3]; float a; int8_t hits; } AgArrDeb;
static AgArrDeb s_adeb[17];
static int s_adeb_on;   /* E141B8 */
static int up_rail_broken(int k) { return k >= 0 && k < 25 && U32(U_RAIL + (uint32_t)k * 0x24u + 0x1Cu) != 0; }   /* 0x14CB10 */
static void arr_debris_start(int tid)   /* 0x15A580 */
{
    int k, hi, lo, i;
    float d[3];
    s_adeb_on = 0;
    if (tid < 2 || tid > 4) return;
    for (k = 6; k <= 0x18 && !up_rail_broken(k); k++) ;
    if (k > 0x18) return;
    hi = MEMF(D2S_PLAYERS + 8u) <= MEMF(D2S_PLAYERS + 0x68u + 8u) ? 1 : 0;
    lo = hi ^ 1;
    d[0] = MEMF(D2S_PLAYERS + (uint32_t)hi * 0x68u + 4u) - MEMF(D2S_PLAYERS + (uint32_t)lo * 0x68u + 4u);
    d[1] = 0.0f;
    d[2] = MEMF(D2S_PLAYERS + (uint32_t)hi * 0x68u + 0xCu) - MEMF(D2S_PLAYERS + (uint32_t)lo * 0x68u + 0xCu);
    d2s_v3_norm(d); d[0] *= 0.05f; d[2] *= 0.05f;
    for (i = 0; i < 17; i++) {
        AgArrDeb *a = &s_adeb[i];
        uint32_t p = D2S_PLAYERS + (uint32_t)hi * 0x68u;
        a->p[0] = (d2s_rndf() - 0.5f) * 2.0f + MEMF(p + 4u);
        a->p[1] = (-1.0f - d2s_rndf() * 2.0f) + MEMF(p + 8u);
        a->p[2] = (d2s_rndf() - 0.5f) * 2.0f + MEMF(p + 0xCu);
        a->v[0] = (d2s_rndf() - 0.5f) * 0.075f + d[0];
        a->v[1] = -0.05f;
        a->v[2] = (d2s_rndf() - 0.5f) * 0.075f + d[2];
        a->r[0] = (int32_t)(d2s_fx_rand() & 0xFFFFu); a->r[1] = (int32_t)(d2s_fx_rand() & 0xFFFFu); a->r[2] = (int32_t)(d2s_fx_rand() & 0xFFFFu);
        a->dr[0] = (int32_t)d2s_fx_rand() % 0xE38 - 0x71C; a->dr[1] = (int32_t)d2s_fx_rand() % 0xE38 - 0x71C; a->dr[2] = (int32_t)d2s_fx_rand() % 0xE38 - 0x71C;
        a->a = 1.0f;
        a->hits = 0;
    }
    s_adeb_on = 1;
}
static void arr_debris_step(int live)   /* 0x15CFD0 */
{
    float st = d2s_time_step();
    int i, k;
    if (!s_adeb_on || frozen(live)) return;
    for (i = 0; i < 17; i++) {
        AgArrDeb *a = &s_adeb[i];
        float g;
        if (a->a < 0.0f) continue;
        if (a->a < 0.05f || d2s_replay()) { a->a = -1.0f; continue; }
        for (k = 0; k < 3; k++) a->r[k] += (int32_t)((float)a->dr[k] * st);
        a->p[1] += a->v[1] * st;
        a->p[0] += a->v[0] * st; a->p[2] += a->v[2] * st;
        a->v[1] -= st * 0.00272f;
        g = (a->p[0] < -7.25f || a->p[0] > 1.85f || a->p[2] < 0.915f || a->p[2] > 11.4f) ? 0.13f : 6.75f;
        if (a->p[1] < g) {
            a->v[1] *= -0.25f;
            for (k = 0; k < 3; k++) a->dr[k] = (int32_t)d2s_fx_rand() % 0xE38 - 0x71C;
            a->hits++;
        }
        if (a->hits >= 2) a->a *= 0.95f;
    }
}
static void arr_debris_draw(void)   /* 0x15A7C0 */
{
    int i;
    if (!s_adeb_on) return;
    for (i = 0; i < 17; i++) {
        const AgArrDeb *a = &s_adeb[i];
        if (!(a->a > 0.0f)) continue;
        at_stage();
        tr_vec(a->p);
        d2s_w_rot_z((uint32_t)a->r[2] & 0xFFFFu);
        d2s_w_rot_x((uint32_t)a->r[0] & 0xFFFFu);
        d2s_w_rot_y((uint32_t)a->r[1] & 0xFFFFu);
        opa((uint32_t)I16(L_ARR_OBJS + (uint32_t)i * 2u), a->a);
    }
    at_stage();
}
static void low_15a4f0(void)   /* the upper's railing over the arrival */
{
    uint32_t i;
    if (!MEM8(A_TIER_DONE)) return;
    for (i = 0; i < 15; i++) {
        uint32_t e = L_RAIL_UP + i * 0x18u;
        int k = I32(e + 0x14);
        if (k >= 0 && up_rail_broken(k)) continue;
        at_stage();
        tr_vec((const float *)P(e));
        d2s_w_rot_y(U32(e + 0x10));
        op(0xA0);
    }
    at_stage();
}
/* ProcessAerialGardensLowerTransitionSE 0x15C610: on the transition's
 * second frame the faller's SE at its bone 0 (0x85 onto the balcony, TIDs
 * 2 / 3 / 7; else 0x87) and, once the other fighter is jumping down, the
 * jumper's (0x86 / 0x88; DOA3's jump starts later than DOA2U's). Records
 * 0x78-0x7B (the ambience) are kept on. Bass's throw splash 0x84 (0x27FE10)
 * has no DOA3 move: left out (ISLAND_PORT.md 10). */
static void arr_ses(int live)
{
    uint32_t r;
    int f, j, onto;
    if (frozen(live)) return;
    for (r = 0x78; r <= 0x7B; r++) d2s_se_resume(r);
    if (!s_arr.phase) return;
    onto = s_arr.tid == 2 || s_arr.tid == 3 || s_arr.tid == 7;
    f = s_arr.faller; j = f ^ 1;
    if (s_arr.phase_t == 1 && in_fall(f)) {
        float b[3];
        d2s_bone_pos(f, 0, b);
        d2s_se_trigger(onto ? 0x85 : 0x87, b);
    }
    if (!s_arr.jump_se && s_arr.phase_t >= 1 && in_fall(j)) {
        float b[3];
        d2s_bone_pos(j, 0, b);
        d2s_se_trigger(onto ? 0x86 : 0x88, b);
        s_arr.jump_se = 1;
    }
}

/* ── the falling stones (ProcessAerialGardensLowerFallingStones 0x15F200,
 * 0x15F020, 0x15B9E0): in area 0, 10 stones fall from the cliff and bounce
 * on the stone ground (dat section 2, its own height scale 256; DOA2U swaps
 * it in for the frame through 0x144850 / 0x144890); a burst 1 in 1800
 * frames, 1 in 60 while the camera shakes (0x350E0) ───────────────────── */
typedef struct { float p[3], v[3], s[3]; int32_t r[3], dr[3]; int8_t hits; uint8_t alive, shown; } AgStone;
static AgStone s_stone[10];
static int s_stone_next;   /* E13D28 */
static float stone_ground(float x, float z, float *n)   /* SampleHeight / 0x145240 on section 2 */
{
    uint32_t sec = d2s_fx_dat_section(2), g;
    const float cell = 0.25f, min_x = -8.25f, min_z = 0.0f, ref = 4.09f, sc = 1.0f / 256.0f;
    const uint32_t cx = 0x41u, cz = 0x46u;
    float fx, fz, h00, h01, h10, h11, y;
    int ix, iz;
    uint32_t o;
    if (!sec) { if (n) { n[0] = 0.0f; n[1] = 1.0f; n[2] = 0.0f; } return -100.0f; }
    g = sec + MEM32(sec);
    ix = (int)((x - min_x) / cell); iz = (int)((z - min_z) / cell);
    if (ix < 0) ix = 0;
    if (iz < 0) iz = 0;
    if ((uint32_t)ix + 1u >= cx) ix = (int)cx - 2;
    if ((uint32_t)iz + 1u >= cz) iz = (int)cz - 2;
    fx = (x - ((float)ix * cell + min_x)) / cell;
    fz = (z - ((float)iz * cell + min_z)) / cell;
    o = (uint32_t)ix * cz + (uint32_t)iz;
#define SH(k) ((float)(MEM16(g + 2u * (k)) & 0xFFFu) * sc)
    h00 = SH(o); h01 = SH(o + 1u); h10 = SH(o + cz); h11 = SH(o + cz + 1u);
#undef SH
    y = (1.0f - fz) * (1.0f - fx) * h00 + fz * (1.0f - fx) * h01 + (1.0f - fz) * fx * h10 + fz * fx * h11 + ref + 1.0f;
    if (n) {
        float dx = ((h10 - h00) * (1.0f - fz) + (h11 - h01) * fz) / cell, dz = ((h01 - h00) * (1.0f - fx) + (h11 - h10) * fx) / cell;
        n[0] = -dx; n[1] = 1.0f; n[2] = -dz;
        d2s_v3_norm(n);
    }
    return y;
}
static void stones_burst(void)   /* 0x15F020 */
{
    int i;
    for (i = 0; i < 10; i++) {
        int k = (s_stone_next + i) % 10;
        AgStone *t = &s_stone[k];
        float cx = s_arr.ee1 ? 5.0f : 3.485f, cy = s_arr.ee1 ? 17.25f : 16.3f, cz = s_arr.ee1 ? 9.235f : 8.835f, c, sn, sc;
        if (t->alive) continue;
        s_stone_next = (s_stone_next + 1) % 10;
        c = d2s_fx_cos16((int32_t)(d2s_fx_rand() & 0xFFFFu));
        t->p[0] = d2s_rndf() * c + cx;
        t->p[1] = d2s_rndf() * 0.25f + cy;
        sn = d2s_fx_sin16((int32_t)(d2s_fx_rand() & 0xFFFFu));
        sn *= d2s_rndf();
        t->p[2] = sn + sn + cz;
        t->v[0] = -0.005f; t->v[1] = 0.0f; t->v[2] = 0.0f;
        t->r[0] = t->r[1] = t->r[2] = 0;
        t->dr[0] = (int32_t)d2s_fx_rand() % 0x222 + 0x16C;
        t->dr[1] = (int32_t)d2s_fx_rand() % 0x222 + 0x16C;
        t->dr[2] = (int32_t)d2s_fx_rand() % 0x222 + 0x16C;
        sc = (d2s_rndf() + 1.0f) * 0.25f;
        t->s[0] = t->s[1] = t->s[2] = sc;
        t->hits = 0; t->shown = 1; t->alive = 1;
    }
}
static void stones_step(int area, int live)
{
    static const uint32_t k_rec[3] = { 0x7F, 0x80, 0x81 };
    float st = d2s_time_step();
    int i, k;
    if (frozen(live) || area != 0) return;
    for (i = 0; i < 10; i++) {
        AgStone *t = &s_stone[i];
        float g, n[3], d;
        if (!t->alive) continue;
        for (k = 0; k < 3; k++) t->r[k] = (t->r[k] + t->dr[k]) & 0xFFFF;
        t->p[0] += t->v[0] * st; t->p[2] += t->v[2] * st; t->p[1] += t->v[1] * st;
        t->v[1] -= 0.00272f;
        if (t->hits > 7) for (k = 0; k < 3; k++) t->dr[k] -= 0x12;
        g = stone_ground(t->p[0], t->p[2], NULL);
        if (!(t->p[1] < g)) continue;
        t->p[1] = stone_ground(t->p[0], t->p[2], n) + 0.005f;
        d = d2s_v3_dot(n, t->v) * 2.0f;
        for (k = 0; k < 3; k++) t->v[k] -= n[k] * d;
        if (t->hits < 4) {
            t->v[0] += (d2s_rndf() - 0.5f) * 0.025f;
            t->v[2] += (d2s_rndf() - 0.5f) * 0.025f;
        }
        for (k = 0; k < 3; k++) t->v[k] *= 0.525f;
        for (k = 0; k < 3; k++) t->dr[k] = (int32_t)d2s_fx_rand() % 0x11C7 + 0x38E;
        if ((t->v[0] * t->v[0] + t->v[2] * t->v[2] < 1e-05f && t->hits > 1) || ++t->hits > 15) t->alive = 0;
        {
            float q[4] = { t->p[0], t->p[1], t->p[2], 0.0f };
            d2s_se_trigger(k_rec[d2s_fx_rand() % 3u], q);
        }
    }
    if ((int)d2s_fx_rand() % (d2s_fx_shake_active() ? 0x3C : 0x708) == 0) stones_burst();
}
static void stones_draw(int area)   /* 0x15B9E0 */
{
    int i;
    if (area != 0) return;
    for (i = 0; i < 10; i++) {
        const AgStone *t = &s_stone[i];
        if (!t->shown) continue;
        at_stage();
        d2s_w_translate(0.0f, -1.0f, 0.0f);
        tr_vec(t->p);
        d2s_w_rot_x((uint32_t)t->r[0]); d2s_w_rot_y((uint32_t)t->r[1]); d2s_w_rot_z((uint32_t)t->r[2]);
        d2s_w_scale3(t->s[0], t->s[1], t->s[2]);
        op(0x7F);
    }
    at_stage();
}

/* ── the basin's railing: 14 ropes (0x15E010 / 0x15E6F0 / 0x15E960; the
 * first 7 the basin's, 7-13 the copy above, drawn in the fall's shots after
 * a fall out of the basin). A splat (WallSplatState 1) near them sways them,
 * SE 0x7E at the nearest; a fall over them (4) breaks the nearest of the
 * first 7 (SE 0x7D, rumble 0x2B6) into 32 pieces (0x15B230 -> 0x15B050,
 * moved by 0x15ED30, drawn by 0x15B4F0). Drawn as Demon's Church's: object
 * 0x2D stretched along DOA2U's curve 0x2DC70 (StageFx_DrawStretchedBetween-
 * Points 0x230BE0). ──────────────────────────────────────────────────── */
typedef struct { float p[3], v[3]; int16_t r[3], dr[3]; uint8_t on; } AgRopeDeb;
static AgRopeDeb s_rdeb[32];
static uint8_t s_rp_rope = 0xFF;
static float lagr4(const float *y, float a, float b, float t)   /* FUN_0002DAA0 */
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
typedef void (*AgSegFn)(const float *a, const float *b, void *user);
static void curve4(const float P4[4][3], int n, AgSegFn fn, void *user)   /* FUN_0002DC70 */
{
    const float t1 = d2s_u2f(0x3EA8F5C3u), t2 = d2s_u2f(0x3F2B851Fu);
    float a[3], b[3];
    int i, k;
    if (n < 1) n = 1;
    memcpy(a, P4[0], 12);
    for (i = 1; i < n; i++) {
        float t = (float)i / (float)n;
        for (k = 0; k < 3; k++) { float y[4] = { P4[0][k], P4[1][k], P4[2][k], P4[3][k] }; b[k] = lagr4(y, t1, t2, t); }
        fn(a, b, user);
        memcpy(a, b, 12);
    }
    fn(a, P4[3], user);
}
static void rope_points(uint32_t e, float y_off, float P4[4][3])
{
    float d[3], sa, sb, k0 = F(L_ROPE_K) * 182.04445f;
    int k;
    for (k = 0; k < 3; k++) {
        float p0 = F(e + (uint32_t)k * 4u) + (k == 1 ? y_off : 0.0f), p3 = F(e + 0xCu + (uint32_t)k * 4u) + (k == 1 ? y_off : 0.0f);
        d[k] = (p3 - p0) * 0.33f;
        P4[0][k] = p0; P4[3][k] = p3;
        P4[1][k] = p0 + d[k]; P4[2][k] = p3 - d[k];
    }
    d2s_v3_norm(d);
    sa = d2s_fx_sin16((int32_t)(F(e + 0x20) * k0));
    sb = d2s_fx_sin16((int32_t)(F(e + 0x24) * k0));
    P4[1][0] -= sa * 0.2f * d[2]; P4[1][2] += sa * 0.2f * d[0]; P4[1][1] -= d2s_fx_cos16((int32_t)(F(e + 0x20) * k0)) * 0.2f;
    P4[2][0] -= sb * 0.2f * d[2]; P4[2][2] += sb * 0.2f * d[0]; P4[2][1] -= d2s_fx_cos16((int32_t)(F(e + 0x24) * k0)) * 0.2f;
}
typedef struct { uint32_t obj; float alpha, k; int n; } AgRopeDraw;
static void rope_seg(const float *a, const float *b, void *user)   /* 0x15AC90 -> 0x230BE0 */
{
    AgRopeDraw *rd = (AgRopeDraw *)user;
    float d[3], up[3] = { 0.0f, 1.0f, 0.0f }, sd[3], u[3], nu[3];
    const float *r1, *r2;
    D2SMat m;
    int k;
    for (k = 0; k < 3; k++) d[k] = (b[k] - a[k]) * rd->k;
    d2s_v3_cross(d, up, sd);
    d2s_v3_cross(d, sd, u);
    d2s_v3_norm(u); d2s_v3_norm(sd);
    if ((rd->n & 1) == 0) { nu[0] = -u[0]; nu[1] = -u[1]; nu[2] = -u[2]; r1 = sd; r2 = nu; }
    else { r1 = u; r2 = sd; }
    d2s_m_ident(&m);
    for (k = 0; k < 3; k++) { m.m[k] = d[k] * 0.5f; m.m[4 + k] = r1[k]; m.m[8 + k] = r2[k]; }
    at_stage();
    d2s_w_translate((a[0] + b[0]) * 0.5f, (a[1] + b[1]) * 0.5f, (a[2] + b[2]) * 0.5f);
    d2s_w_rh(&m);
    opa(rd->obj, rd->alpha);
    rd->n++;
}
typedef struct { int n; } AgRopeBreak;
static void rope_piece(const float *a, const float *b, void *user)   /* 0x15B050 */
{
    AgRopeBreak *rb = (AgRopeBreak *)user;
    AgRopeDeb *d;
    float m[3], v[3];
    if (rb->n >= 32) return;
    d = &s_rdeb[rb->n++];
    m[0] = (a[0] + b[0]) * 0.5f; m[1] = (a[1] + b[1]) * 0.5f; m[2] = (a[2] + b[2]) * 0.5f;
    d->on = 1;
    memcpy(d->p, m, 12);
    d->r[0] = (int16_t)d2s_fx_rand(); d->r[1] = (int16_t)d2s_fx_rand(); d->r[2] = (int16_t)d2s_fx_rand();
    d->dr[0] = (int16_t)((int)d2s_fx_rand() % 0x1555 - 0xAAA);
    d->dr[1] = (int16_t)((int)d2s_fx_rand() % 0x1555 - 0xAAA);
    d->dr[2] = (int16_t)((int)d2s_fx_rand() % 0x1555 - 0xAAA);
    v[0] = m[0] - F(L_ROPE_C); v[1] = 0.0f; v[2] = m[2] - F(L_ROPE_C + 8u);
    d2s_v3_norm(v); v[0] *= 0.075f; v[2] *= 0.075f;
    d->v[0] = (d2s_rndf() - 0.5f) * 0.1f - v[0];
    d->v[2] = (d2s_rndf() - 0.5f) * 0.1f - v[2];
    d->v[1] = d2s_rndf() * 0.075f;
}
static void rope_break_piece(int i)   /* 0x15B230, SE 0x7D, rumble */
{
    uint32_t e = L_ROPE + (uint32_t)i * 0x30u;
    float P4[4][3], q[4];
    AgRopeBreak rb = { 0 };
    if (i < 0 || i >= 7) return;
    U8(e + 0x1E) = 1;
    rope_points(e, 1.0f, P4);
    curve4((const float (*)[3])P4, 0x20, rope_piece, &rb);
    q[0] = (F(e) + F(e + 0xC)) * 0.5f; q[1] = (F(e + 4) + F(e + 0x10)) * 0.5f + 1.0f; q[2] = (F(e + 8) + F(e + 0x14)) * 0.5f; q[3] = 0.0f;
    d2s_se_trigger(0x7D, q);
    s_rumble_t = 0;
    s_rp_rope = (uint8_t)i;
}
/* the distance sum from fighter f's bone 0 to rope e's ends (y + 1) */
static float rope_reach(uint32_t e, const float *bp, float *len)
{
    float a[3] = { F(e), F(e + 4) + 1.0f, F(e + 8) }, b[3] = { F(e + 0xC), F(e + 0x10) + 1.0f, F(e + 0x14) };
    if (len) *len = d2s_v3_dist(a, b);
    return d2s_v3_dist(a, bp) + d2s_v3_dist(b, bp);
}
static void rope_event(int f, int over)   /* 0x15E010 for one fighter's state 1 or 4 */
{
    float bp[3], best = 10000.0f, len, d;
    int i, pick = -1;
    d2s_bone_pos(f, 0, bp);
    if (!over) {
        for (i = 0; i < 14; i++) {
            uint32_t e = L_ROPE + (uint32_t)i * 0x30u;
            if (U8(e + 0x1E)) continue;
            d = rope_reach(e, bp, &len);
            if (d < best) { best = d; pick = i; }
            if (d < len * 4.0f) {
                float k = 1.0f - d / (len * 4.0f);
                F(e + 0x20) += (d2s_rndf() + 0.5f) * k;   /* the angles, not their speeds: 0x15E010 adds to +0x20 / +0x24 */
                F(e + 0x24) += (d2s_rndf() + 0.5f) * k;
            }
        }
        if (pick >= 0 && best < 4.0f) {
            uint32_t e = L_ROPE + (uint32_t)pick * 0x30u;
            float q[4] = { (F(e + 0xC) + F(e)) * 0.5f, (F(e + 0x10) + F(e + 4)) * 0.5f + 1.0f, (F(e + 0x14) + F(e + 8)) * 0.5f, 0.0f };
            d2s_se_trigger(0x7E, q);
        }
        return;
    }
    for (i = 0; i < 7; i++) {
        d = rope_reach(L_ROPE + (uint32_t)i * 0x30u, bp, NULL);
        if (d < best) { best = d; pick = i; }
    }
    if (pick < 0) return;
    {
        uint32_t e = L_ROPE + (uint32_t)pick * 0x30u;
        (void)rope_reach(e, bp, &len);
        if (best < len * 4.0f && !U8(e + 0x1E)) {
            rope_break_piece(pick);
            fprintf(stderr, TAG " basin railing %d broken by fighter %d\n", pick, f);
            fflush(stderr);
        } else {
            float q[4] = { (F(e) + F(e + 0xC)) * 0.5f, (F(e + 4) + F(e + 0x10)) * 0.5f + 1.0f, (F(e + 8) + F(e + 0x14)) * 0.5f, 0.0f };
            d2s_se_trigger(0x7D, q);
            s_rumble_t = 0;
        }
    }
}
static void ropes_reset(void)
{
    uint32_t i;
    for (i = 0; i < 14; i++) {
        uint32_t e = L_ROPE + i * 0x30u;
        F(e + 0x20) = F(e + 0x24) = F(e + 0x28) = F(e + 0x2C) = 0.0f;
        U8(e + 0x1E) = 0;
    }
    for (i = 0; i < 32; i++) s_rdeb[i].on = 0;
}
static void ropes_shift(void)   /* 0x15ACD0 / 0x15AFF0: the basin's ropes become the copy above */
{
    uint32_t i;
    for (i = 0; i < 7; i++) {
        uint32_t a = L_ROPE + i * 0x30u, b = L_ROPE + (i + 7u) * 0x30u;
        memcpy(P(b + 0x20), P(a + 0x20), 16);
        U8(b + 0x1E) = U8(a + 0x1E);
        memset(P(a + 0x20), 0, 16);
        U8(a + 0x1E) = 0;
    }
    for (i = 0; i < 32; i++) { s_rdeb[i].p[0] += 19.0f; s_rdeb[i].p[1] += 20.5f; s_rdeb[i].p[2] += 10.885f; }
}
static int ropes_n(void) { return fall_camera() && s_arr.ee1 ? 14 : 7; }
static void ropes_wind(int live)   /* 0x15E6F0 */
{
    static const float k_zero[3] = { 0.0f, 0.0f, 0.0f };
    float w[3], st = d2s_time_step(), k2 = F(L_ROPE_K + 4u), k3 = F(L_ROPE_K + 8u), k4 = F(L_ROPE_K + 12u), k5 = F(L_ROPE_K + 16u);
    int i, n = ropes_n();
    if (frozen(live)) return;
    d2s_fx_wind_at(w, 0, k_zero);
    for (i = 0; i < n; i++) {
        uint32_t e = L_ROPE + (uint32_t)i * 0x30u;
        float d[3], pn[3], dot, va, vb, a, b;
        if (U8(e + 0x1E)) continue;
        d[0] = F(e) - F(e + 0xC); d[1] = F(e + 4) - F(e + 0x10); d[2] = F(e + 8) - F(e + 0x14);
        d2s_v3_norm(d);
        pn[0] = d[2]; pn[1] = d[1]; pn[2] = 0.0f - d[0];
        dot = d2s_v3_dot(pn, w);
        a = F(e + 0x20); b = F(e + 0x24);
        va = (b - a) * k4 + k3 * a + F(e + 0x28) * k2;
        vb = (a - b) * k4 + b * k3 + F(e + 0x2C) * k2;
        va += d2s_rndf() * k5 * dot;
        vb += d2s_rndf() * k5 * dot;
        F(e + 0x28) = va; F(e + 0x2C) = vb;
        F(e + 0x20) = a + va * st;
        F(e + 0x24) = b + vb * st;
    }
}
static void ropes_draw(void)   /* 0x15E960 */
{
    AgRopeDraw rd;
    int i, n = ropes_n();
    rd.obj = 0x2D; rd.k = 10.683761f;
    for (i = 0; i < n; i++) {
        uint32_t e = L_ROPE + (uint32_t)i * 0x30u;
        float P4[4][3], a, b;
        if (U8(e + 0x1E)) continue;
        a = l_cam(I16(e + 0x18)); b = l_cam(I16(e + 0x1A));
        rd.alpha = b < a ? b : a;
        rd.n = 0;
        rope_points(e, 0.0f, P4);
        curve4((const float (*)[3])P4, (int)I8(e + 0x1C), rope_seg, &rd);
    }
    at_stage();
}
static void rope_debris_step(int live)   /* 0x15ED30 */
{
    float st = d2s_time_step();
    int i, k;
    if (frozen(live)) return;
    for (i = 0; i < 32; i++) {
        AgRopeDeb *d = &s_rdeb[i];
        if (!d->on) continue;
        for (k = 0; k < 3; k++) { d->p[k] += d->v[k] * st; d->r[k] = (int16_t)(d->r[k] + (int16_t)(int)((float)d->dr[k] * st)); }
        if (d->p[1] + 5.0f <= 0.0f || d2s_replay()) d->on = 0;
        else d->v[1] += st * -0.00375f;
    }
}
static void rope_debris_draw(void)   /* 0x15B4F0 (in the world: the pieces carry the + 1) */
{
    int i;
    for (i = 0; i < 32; i++) {
        const AgRopeDeb *d = &s_rdeb[i];
        if (!d->on) continue;
        d2s_w = d2s_world;
        d2s_w_translate(d->p[0], d->p[1], d->p[2]);
        d2s_w_rot_z((uint32_t)(int32_t)d->r[2] & 0xFFFFu);
        d2s_w_rot_y((uint32_t)(int32_t)d->r[1] & 0xFFFFu);
        d2s_w_rot_x((uint32_t)(int32_t)d->r[0] & 0xFFFFu);
        op(0x2D);
    }
    at_stage();
}

/* ── the morphs (0x159F00 / 0x159FF0, from extra effect 0): 2 groups of 3
 * objects (0x6E9A08) on sections 4-9's blocks, a sway on a cosine,
 * stepped while their sphere is in view ───────────────────────────────── */
static D2SFxMorph s_lmorph[6];
static void lmorph_init(void)
{
    int g, i;
    for (g = 0; g < 2; g++)
        for (i = 0; i < 3; i++) {
            uint32_t e = L_MORPH + (uint32_t)g * 0xC0u + (uint32_t)i * 0x40u, sec, blk = apv_block((unsigned)(4 + g * 3 + i), &sec);
            D2SFxMorph *m = &s_lmorph[g * 3 + i];
            I16(e + 0x14) = (int16_t)((I32(e + 0x10) / 6) * i);
            I16(e + 0x16) = 0;
            d2s_fx_morph_prepare(m, blk, d2s_obj_at(U16(L_MORPH_OBJS + (uint32_t)(g * 3 + i) * 2u)), 0, sec);
            if (m->block) { m->key_a = d2s_fx_morph_key(m, 0); m->key_b = d2s_fx_morph_key(m, 1); m->key_0 = d2s_fx_morph_key(m, 2); }
        }
}
static void lmorph_step(void)
{
    int g, i;
    for (g = 0; g < 2; g++)
        for (i = 0; i < 3; i++) {
            uint32_t e = L_MORPH + (uint32_t)g * 0xC0u + (uint32_t)i * 0x40u;
            D2SFxMorph *m = &s_lmorph[g * 3 + i];
            int per = I32(e + 0x10), t;
            float fr, v;
            if (per <= 0 || !d2s_sphere_visible((const float *)P(e), F(e + 0xC))) continue;
            t = (I16(e + 0x14) + 1) % per;
            I16(e + 0x14) = (int16_t)t;
            fr = (float)t / (float)per;
            v = d2s_fx_cos16((int32_t)(fr * 720.0f * 182.04445f));
            v = (fr < 0.25f || fr >= 0.75f) ? (v + 1.0f) * 0.5f : v * -0.5f - 0.5f;
            t = (I16(e + 0x16) + 1) % 0xB4;
            I16(e + 0x16) = (int16_t)t;
            v = v * 0.9f + d2s_fx_cos16((int32_t)((float)t * 0.0055555557f * 360.0f * 182.04445f)) * 0.1f;
            F(e + 0x18) = v;
            if (!m->block) continue;
            m->w_a = 1.0f - fabsf(v);
            m->w_b = v < 0.0f ? -v : 0.0f;
            m->w_0 = v > 0.0f ? v : 0.0f;
            m->model = d2s_obj_at(U16(L_MORPH_OBJS + (uint32_t)(g * 3 + i) * 2u));
            m->dirty = 1;
            d2s_fx_morph_apply(m);
        }
}

/* ── the extra effects' draws ─────────────────────────────────────────── */
static void low_159930(int live)   /* the waterfalls' scrolls */
{
    static const uint8_t k_o[17] = { 0x30, 0x31, 0x36, 0x37, 0xB8, 0xB9, 0x33, 0x34, 0x35, 0x32, 0xB7, 0x18, 0x1A, 0x1C, 0x19, 0x1B, 0x1D };
    static const float k_v[17] = { -0.0075f, -0.005f, -0.0075f, -0.005f, -0.0075f, -0.005f, -0.01f, -0.0075f, -0.03f, -0.01f, -0.01f,
                                   -0.0175f, -0.015f, -0.015f, -0.0125f, -0.01f, -0.01f };
    float st = d2s_time_step();
    int i;
    if (frozen(live)) return;
    for (i = 0; i < 17; i++) d2s_fx_uv_scroll(d2s_obj_at(k_o[i]), 0.0f, st * k_v[i]);
}
static struct { float a, target; int t; } s_flk;   /* E13570 / E13574 / E13578 */
static void flicker_init(void)   /* 0x15A450 */
{
    s_flk.a = d2s_rndf();
    s_flk.target = d2s_rndf() * 0.05f + 0.15f;
    (void)d2s_fx_rand();
    s_flk.t = 0x3C;
}
static void low_15cd80(int live)   /* objects 0x14-0x17: a slow flicker */
{
    float f2 = F(L_FADE_A), fk = f2 * F(0x6E915Cu) * F(0x6E913Cu), k;
    if (!frozen(live)) {
        if (s_flk.t < 1) {
            s_flk.a = s_flk.target;
            s_flk.target = d2s_clampf((d2s_rndf() - 0.5f) * 0.1f + (1.0f - s_flk.target), 0.0f, 1.0f);
            (void)d2s_fx_rand();
            s_flk.t = 0x3C;
        } else {
            s_flk.a += (s_flk.target - s_flk.a) / (float)s_flk.t;
            s_flk.t--;
        }
    }
    at_stage();
    zbias(0);
    k = s_flk.a * 0.75f;
    ex700(0x14, f2 < 1.0f ? f2 * k : k);
    ex700(0x15, fk < 1.0f ? k * fk : k);
    zbias(1);
    k = (1.0f - s_flk.a) * 0.75f;
    ex700(0x16, f2 < 1.0f ? f2 * k : k);
    ex700(0x17, fk < 1.0f ? k * fk : k);
    zbias(0);
}
static void low_15a2f0(int area)
{
    float a = F(0x6E913Cu) <= F(0x6E915Cu) ? F(0x6E913Cu) : F(0x6E915Cu);
    at_stage();
    opa(0x9A, a); opa(0x9B, a); opa(0x9C, a);
    a = area != 0 ? F(0x6E90FCu) : F(0x6E910Cu);
    opa(0x29, a); opa(0x2A, a); opa(0x2B, a);
}
static void low_15cb80(void)   /* the waterfalls */
{
    float a = fall_camera() ? 1.0f : F(0x6E916Cu);
    at_stage();
    d2s_set_blend(0x302, 0x303);
    zbias(0);
    ex700(0x38, 1.0f); ex700(0x19, 1.0f); ex700(0x1B, 1.0f); ex700(0x1D, 1.0f);
    zbias(3);
    ex700(0x18, 1.0f); ex700(0x1A, 1.0f); ex700(0x1C, 1.0f);
    zbias(0);
    if (!s_arr.ee1) { ex700(0x31, a); ex700(0x30, a); ex700(0x32, a); }
    ex700(0xB9, a); ex700(0xB8, a); ex700(0xB7, a);
}
static void low_15ca40(void)
{
    float a = F(L_FADE_A);
    at_stage();
    d2s_set_blend(0x302, 0x303);
    op(0x37);
    zbias(1); op(0x36); zbias(0);
    opa(0x34, a); opa(0x33, a);
    d2s_set_blend(0x302, 1);
    opa(0x35, a);
    d2s_set_blend(0x302, 0x303);
}

/* the splash of a fall into the basin (DOA2U's 0x27F200, which DOA3's copy
 * of the water module lacks): a fighter's line crossing the water (1.35)
 * downward over a wet cell, the ground 0.05 under it, after a drop of 3 or
 * more over the last second; SE 0x83 at the fighter */
static uint8_t s_big_splash[2];
static void big_splash(int live)
{
    float w = ag_water_height(0.0f, 0.0f);
    int f;
    if (frozen(live)) return;
    for (f = 0; f < 2; f++) {
        const float *b = s_bl_now[f][0], *p = s_bl_prev[f][0];
        int hit;
        if (!d2s_fighter_shown(f)) { s_big_splash[f] = 0; continue; }
        hit = w <= p[1] - 0.2f && b[1] - 0.2f < w && wet(floor_up(b[0], b[2])) &&
              d2s_ground_height(b[0], b[2]) + 0.05f < w && ring_max(f, 2) - w > 3.0f;
        if (hit && !s_big_splash[f]) {
            float q[4] = { MEMF(D2S_PLAYERS + (uint32_t)f * 0x68u + 4u), MEMF(D2S_PLAYERS + (uint32_t)f * 0x68u + 8u), MEMF(D2S_PLAYERS + (uint32_t)f * 0x68u + 0xCu), 0.0f };
            d2s_se_trigger(0x83, q);
        }
        s_big_splash[f] = (uint8_t)hit;
    }
}

static void rw_low_scene(void)
{
    int s = d2s_current(), i;
    if (s < 0) return;
    lights_stage(s);
    at_stage();
    for (i = 0; i < 12; i++) d2s_rwater_put(d2s_obj_at(U16(0x6E9598u + (uint32_t)i * 2u)));
    if (!s_arr.ee1) d2s_rwater_put(d2s_obj_at(0x8A));
    d2s_set_blend(0x302, 1);
    for (i = 0; i < 2; i++) d2s_rwater_put(d2s_obj_at(U16(0x6E95B0u + (uint32_t)i * 2u)));
    d2s_set_blend(0x302, 0x303);
}
static void rw_low_fx0(void)
{
    int s = d2s_current();
    if (s < 0 || s_rw_low_made <= 0 || d2s_area(s) == 0) return;
    d2s_rwater_reflect(&s_rw_low, rw_low_scene, 1);
}
static void rw_low_fx1(void)
{
    int s = d2s_current();
    if (s < 0 || s_rw_low_made <= 0 || d2s_area(s) == 0) return;
    d2s_rwater_draw(&s_rw_low, d2s_obj_at(0x8D), &s_stage);
}

static void low_load(int v)
{
    uint32_t i;
    (void)v;
    d2s_fx_water_init(s_wcb_h, s_wcb_low, 0);
    d2s_fx_wind_reset(0x10);
    camf_init(L_CAMB, 10);                                                    /* 0x159630 */
    rflags(0x7B, 1);
    low_spin_init();                                                          /* 0x159BA0 */
    rflags(0x8D, 1);                                                          /* 0x15FA20 */
    {   D2SRWaterParams p;   /* 0x1596A0 + 0x15FA20: the water */
        d2s_rwater_defaults(&p);
        p.tex[0] = 0x30;
        for (i = 0; i < 17; i++) p.tex[1 + i] = (uint16_t)(0x7Bu + i);
        p.y = 1.3f;   /* 0x3FA66666 */
        p.every = 1;
        if (!s_rw_low_made) s_rw_low_made = d2s_rwater_create(&s_rw_low, &p) ? 1 : -1;
        else if (s_rw_low_made > 0) d2s_rwater_params(&s_rw_low, &p);
        if (s_rw_low_made > 0) d2s_rwater_reload(&s_rw_low);
    }
    for (i = 0; i < 17; i++) {                                                /* 0x159800 */
        static const uint8_t k_o[17] = { 0x30, 0x31, 0x36, 0x37, 0xB8, 0xB9, 0x33, 0x34, 0x35, 0x32, 0xB7, 0x18, 0x1A, 0x1C, 0x19, 0x1B, 0x1D };
        rflags(k_o[i], 1);
    }
    rflags(0x38, 1);
    lmorph_init();                                                            /* 0x159F00 */
    flicker_init();
    rflags(0x14, 1); rflags(0x16, 1); rflags(0x15, 1); rflags(0x17, 1);      /* 0x15A450 */
    for (i = 0; i < 4; i++) rflags(U16(0x6E90ACu + i * 2u), 1);
}
static void low_round(void)
{
    uint32_t i;
    int k;
    d2s_fx_water_reset();
    for (i = 0; i < 22; i++) F(L_FADES + 4u + i * 16u) = 1.0f;
    for (i = 0; i < 10; i++) F(L_CAMB + i * 0x54u + 0x50u) = 1.0f;
    pots_reset();
    balc_reset();
    ropes_reset();
    memset(s_stone, 0, sizeof s_stone);                                       /* 0x15B970 */
    s_stone_next = 0;
    s_adeb_on = 0;
    memset(&s_arr, 0, sizeof s_arr);
    s_arr.tid = d2s_tid(D2S_AERIAL_DAY_LOWER);
    s_rumble_t = -1;
    s_rp_balc = s_rp_rope = s_rp_pot = 0xFF;
    s_rp_dedup_balc = s_rp_dedup_rope = s_rp_dedup_pot = 0xFF;
    splash_reset();
    s_big_splash[0] = s_big_splash[1] = 0;
    mist_reset(&s_mist_low);                                                  /* 0x153BD0: 120 steps ahead */
    for (k = 0; k < 120; k++) { mist_spawn(&s_mist_low, 1); mist_move(&s_mist_low, 1); }
}
/* 0x15BB60's arrival and the transition's frames */
static void low_arrival(int s, int live)
{
    int tid = d2s_tid(s), phase = MEM8(A_TIER_DONE) != 0;
    s_arr.ee2 = 0;
    if (tid != s_arr.tid) {
        int o = s_arr.tid;
        if (o == 4 || o == 5 || o == 6 || o == 8 || o == 9 || o == 10) { s_arr.ee1++; s_arr.ee2 = 1; }
        s_arr.tid = tid;
    }
    if (phase && !s_arr.phase) {
        s_arr.phase_t = 0;
        s_arr.jump_se = 0;
        s_arr.faller = (int)(MEM8(A_FALLER) & 1u);
        arr_debris_start(tid);
    }
    s_arr.phase = phase;
    if (phase && !frozen(live)) s_arr.phase_t++;
    if (s_arr.ee2) {
        balc_reset();       /* 0x15A8E0 */
        ropes_shift();      /* 0x15ACD0, 0x15AFF0 */
        pots_reset();       /* 0x15DAC0 */
        mist_reset(&s_mist_low);
    }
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
    d2s_m_billboard(&s_bb);
    s_spl.y = ag_water_height(0.0f, 0.0f); s_spl.stage = s; s_spl.ring_obj = 0xBD; s_spl.drop_objs = 0x6EB368u; s_spl.drop_tex = 0x6EB36Cu;
    lights_stage(s);
    if (s_rw_low_made > 0 && v == V_DAY_LOW) {   /* the water: 0x26C140, extra effects 0 / 1 (0x15F950) */
        d2s_rwater_step(&s_rw_low, !frozen(live));
        d2s_extra_effect(0, rw_low_fx0);
        d2s_extra_effect(1, rw_low_fx1);
    }
    bonelines_step();
    low_arrival(s, live);
    if (live) { rumble_frame(); d2s_fx_wind_step(0, 0); }
    if (live) occ_fades(s, L_FADES, 22, area, cut, 3);   /* 0x15BD70 */
    low_15fb80(area);
    pots_hits(live);                                      /* 0x160240 */
    if (area == 0) { pots_draw(area); low_15b5b0(area); }
    else { low_15b5b0(area); pots_draw(area); }
    pieces_move(live);                                    /* 0x15DE40 */
    pieces_draw(area);                                    /* 0x15AB10 */
    at_stage();
    for (i = 0; i < 4; i++) op(U16(0x6E909Cu + i * 2u));
    camf_update(L_CAMB, 10, area, cut);                   /* 0x15C1A0 */
    at_stage();
    op(U16(0x6E90A4u));
    if (!s_arr.ee1) {                                     /* 0x15FAC0 */
        at_stage();
        low_list_faded(0x6E9A14u, 4, 0);
        low_15a870();
        low_15a4f0();
        arr_debris_step(live);                            /* 0x15CFD0 */
        arr_debris_draw();                                /* 0x15A7C0 */
    } else {                                              /* 0x15D1E0 */
        at_stage();
        low_list_faded(0x6E9C94u, 3, 0);
        low_15aa20();
    }
    low_15ee70();
    balc_step(live);                                      /* 0x160100 -> 0x15FCE0 */
    balc_draw();                                          /* 0x15D7E0 -> 0x15D270 */
    low_15a9c0();
    low_159bf0(live);
    at_stage();
    for (i = 0; i < 2; i++) ex700(U16(0x6E90A8u + i * 2u), 1.0f);
    arr_ses(live);                                        /* 0x15C610 */
    stones_step(area, live);                              /* 0x15F200 */
    stones_draw(area);                                    /* 0x15B9E0 */
    ropes_wind(live);                                     /* 0x15E6F0 */
    ropes_draw();                                         /* 0x15E960 */
    rope_debris_step(live);                               /* 0x15ED30 */
    rope_debris_draw();                                   /* 0x15B4F0 */
    mist_spawn(&s_mist_low, live);                        /* 0x151D30(0x6E9600, 6) */
    mist_move(&s_mist_low, live);
    low_15a1e0(area);
    at_stage();
    for (i = 0; i < 4; i++) op(U16(0x6E90ACu + i * 2u));
    if (live && MEM8(A_PAUSED) != 1) d2s_fx_water_update();
    splash_update(live);                                  /* 0x154950 / 0x14ED90 */
    big_splash(live);                                     /* 0x27F200 -> SE 0x83 */
    low_15ca40();
    /* extra effect 0 (0x15F8F0) */
    lights_stage(s);
    low_159930(live);
    if (!frozen(live)) lmorph_step();                     /* 0x159FF0 */
    low_15cd80(live);
    low_15a2f0(area);
    /* extra effect 1 (0x15F950): the distortion surface 0x8D (0x159750,
     * between 0x26C980 / 0x26CFE0) is the StageFx distortion pass, not
     * ported (as the upper's 0x95) */
    d2s_draw_slot(1);
    lights_stage(s);
    low_15cb80();
    mist_draw(&s_mist_low, 1);
    rings_draw();
    drops_draw();
    /* extra effect 3 (0x159520): the water module's draw */
    lights_stage(s);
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
    int s = k_stage_of[v], up = v == V_DAY_UP || v == V_NIGHT_UP, rs;
    if (!xpr || !s_ready) return;
    s_live = live;
    d2s_camera_update();
    if (d2s_take_load(s)) s_last_xpr[v] = 0;   /* rollback.490: loaded again at the same address */
    rs = d2s_take_reset(s);
    if (xpr != s_last_xpr[v]) {
        s_last_xpr[v] = xpr;
        if (up) { up_load(v); up_round(); } else { low_load(v); low_round(); }
    } else if (rs && !d2s_replay()) {
        if (up) up_round(); else low_round();
    } else if (rs) {
        s_rumble_t = -1;
        s_rp_break = s_rp_balc = s_rp_rope = s_rp_pot = 0xFF;
        s_rp_dedup_break = s_rp_dedup_balc = s_rp_dedup_rope = s_rp_dedup_pot = 0xFF;
    }
    if (!d2s_fx_water_mine(s)) d2s_fx_water_init(s_wcb_h, s_wcb_low, 0);
    if (!up && !d2s_fx_wind_mine(0x10)) d2s_fx_wind_reset(0x10);
    if (up) up_draw(v, live); else low_draw(v, live);
    if (!d2s_live_fight()) s_rp_break = s_rp_balc = s_rp_rope = s_rp_pot = 0xFF;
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

/* DOA2U's 0x14A380 event rings the nearer gong (0x150EC0: its SE 0x73
 * next frame) only where ProcessWallSplatAndSlamEffects 0x107B60 calls it
 * for this stage (not in its 0x101B10 / 0x101C70 groups): a splat
 * (WallSplatState 1) or a slam into a wall (GroundSlamType 2) on a wall of
 * DOA2U's type 0x1F / 0x20, the gongs' own (rollback.497: it rang on every
 * slam and splat before). A fall over the ring's railing breaks it. */
void ag_event(int f, int kind, int wall2u)
{
    int s = d2s_current(), v = var_of(s);
    if (v != V_DAY_UP || f < 0 || f > 1) return;
    if ((kind == D2S_EV_SPLAT || kind == D2S_EV_SLAM_WALL) && (wall2u == 0x1F || wall2u == 0x20)) hang_flag(f);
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
        s_rp_break = 0xFF;
        s_rp_dedup_break = 0xFF;
        return;
    }
    if (b[1] != 0xFF && b[1] != s_rp_dedup_break) rail_break_piece(b[1]);
    s_rp_dedup_break = b[1];
    for (i = 0; i < 25; i++) U32(U_RAIL + (uint32_t)i * 0x24u + 0x1Cu) = b[0] == (uint8_t)i;
}

/* the lower's 0x15E010 / 0x15FCE0 events: in the basin (area 1) a splat
 * sways the ropes near the fighter, a fall over them breaks the nearest;
 * on the balcony (area 0) a fall over its edge breaks the nearest piece */
void ag2_event(int f, int kind, int wall2u)
{
    int s = d2s_current(), v = var_of(s), area;
    (void)wall2u;
    if (v != V_DAY_LOW || f < 0 || f > 1 || !s_ready) return;
    area = d2s_area(s);
    if (kind == D2S_EV_SPLAT && area == 1) rope_event(f, 0);
    else if (kind == D2S_EV_OVER_WALL) {
        if (area == 1) rope_event(f, 1);
        else if (area == 0 && s_balc_piece < 0) balc_break(f);
    }
}
/* the lower's replay (DOA2U ReplayData +0x48 the balcony, +0x4C the ropes,
 * +0x50 the pots): [0] the broken balcony piece, [1] its break this frame,
 * [2-3] the broken ropes, [4] a rope's break, [5] a pot's break, [6-18]
 * the broken pots (0xFF none) */
void ag2_replay(uint8_t *b, int play)
{
    int i;
    if (!s_ready || var_of(d2s_current()) != V_DAY_LOW) return;
    if (!play) {
        uint32_t m = 0;
        memset(b, 0, 19);
        b[0] = (uint8_t)(s_balc_piece < 0 ? 0xFF : s_balc_piece);
        b[1] = s_rp_balc;
        for (i = 0; i < 14; i++) if (U8(L_ROPE + (uint32_t)i * 0x30u + 0x1Eu)) m |= 1u << i;
        b[2] = (uint8_t)m; b[3] = (uint8_t)(m >> 8);
        b[4] = s_rp_rope;
        b[5] = s_rp_pot;
        for (i = 0; i < 100; i++) if (U8(L_POTS + (uint32_t)i * 0x18u + 0x15u)) b[6 + i / 8] |= (uint8_t)(1u << (i & 7));
        s_rp_balc = s_rp_rope = s_rp_pot = 0xFF;
        s_rp_dedup_balc = s_rp_dedup_rope = s_rp_dedup_pot = 0xFF;
        return;
    }
    if (b[1] != 0xFF && b[1] != s_rp_dedup_balc) balc_break_piece(b[1]);
    else if (b[1] == 0xFF) s_balc_piece = b[0] < 4 ? b[0] : -1;
    s_rp_dedup_balc = b[1];
    if (b[4] != 0xFF && b[4] != s_rp_dedup_rope) rope_break_piece(b[4]);
    s_rp_dedup_rope = b[4];
    for (i = 0; i < 14; i++) U8(L_ROPE + (uint32_t)i * 0x30u + 0x1Eu) = (uint8_t)((((uint32_t)b[2] | (uint32_t)b[3] << 8) >> i) & 1u);
    if (b[5] != 0xFF && b[5] < 100 && b[5] != s_rp_dedup_pot) pot_break(b[5]);
    s_rp_dedup_pot = b[5];
    for (i = 0; i < 100; i++) U8(L_POTS + (uint32_t)i * 0x18u + 0x15u) = (uint8_t)((b[6 + i / 8] >> (i & 7)) & 1u);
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
    s_wcb_h = d2s_guest_fn_f(ag_water_height);
    s_wcb_low = d2s_guest_fn_i(ag_water_cell);
    s_pts_buf = xbox_HeapAllocHigh(2000u * 16u, 16u);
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

