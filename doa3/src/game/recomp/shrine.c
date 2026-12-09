/* DOA2 Ultimate's Shrine (DOA2U 0x32) as DOA3 stage 0x59.
 *
 * DOA2.xbe's Shrine code (0x194DB0-0x1A2EDF, under Shrine_Init 0x1A2B10,
 * Shrine_UpdateAndDraw 0x1A2CC0 and Shrine_Lifecycle 0x19C840) hand ported
 * onto DOA3's stage engine: its tables (read from the player's DOA2.xbe at
 * boot), the visibility flags by area and camera, the occlusion fades of
 * the 27 scenery entries (dat section 7, "PVX"), the lantern light rows and
 * the flicker, the scenery draw lists (lanterns, posts, poles, stones, the
 * glow billboards), the ropes and the four loose bodies as placed, the
 * river (its surface simulation and its reflection, d2s_mirror.c), the glow,
 * the stage-move sounds, and the three areas (top plaza, stair, bottom
 * plaza) on DOA3's own tier machinery (d2s_tiers.c): the stair head's 0x21
 * opening is DOA3's pass-through 0xE, DOA3's DetectStageFall takes the
 * faller over it, the switch to area 1 is DOA2U's immediate stair switch,
 * the fall lands at the stair foot (DOA2U's floor 7 plus its 1.6) and the
 * landing there switches to area 2 (DOA2U's landing handler 0x106480's
 * floor-7 rule). DOA3 has no stair tumble motions (its common motions stop
 * at 0x2285; DOA2U's tumbles are 0x22BC-0x22C2), so the faller flies the
 * stair down in DOA3's stage-fall flight instead.
 * Research and status: docs/SHRINE_PORT.md; the method:
 * docs/STAGE_IMPORT_GUIDE.md. Offline only. */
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
#include "shrine.h"

/* ── guest addresses (DOA3.1, Ghidra names) ─────────────────────────────── */
#define A_STAGE_BANK_INDEX   0xC59865u   /* StageBankIndex: the slot being drawn */
#define A_SLOT_FILES         0x5A0D70u   /* per slot {xpr, dat, ?} buffers */
#define A_WORLD_MATRIX       0x5964B0u
#define A_PAUSED             0x5A27A0u
#define A_TIER_DONE          0xC59862u
#define A_FALLER             0x59301Cu   /* the transition's faller (DOA2U TransitionState) */
#define A_AIR_VX             0x5CE7D8u   /* float a fighter (StartStageFallFlight 0xA1D70) */
#define A_AIR_VY             0x5CE8C0u
#define A_AIR_VZ             0x5CE764u
#define A_GRAVITY            0x5CE824u   /* float a fighter: 0x25111C's 0.006 */
#define P_STAGE_FALL         0x50u       /* Player +0x50: InStageFall (DOA2U Fighter +0x54) */
#define P_SLAM               0x62u       /* Player +0x62: GroundSlamType */

#define SHR D2S_SHRINE
static int s_ready;
static int shr_current(void) { return d2s_current() == SHR; }

/* ── Shrine's tables, from the player's DOA2.xbe ────────────────────────
 * Read once at boot by their DOA2.xbe addresses; the counts are the loops'
 * in DOA2U's code (the function each serves named). */
#define X_FADES      0x6FA028u   /* g_abShrineFadeTable - 4: 27 x {s16 occluder, s16 clear, f32 alpha, f32 min, s8 area a, s8 area b, -} */
#define N_FADES      27
#define X_LANT_A     0x6FA1D8u   /* Shrine_DrawLanterns: 2 x {u16 object, u16 fade, u8 kind, u8 flag} */
#define X_LANT_B     0x6FA1E8u   /* ... 154 of them */
#define N_LANT_B     154
#define X_LANT_LIT   0x6FA584u   /* ... then 3 s16 objects under the lantern lights */
#define X_LIGHT_ROWS 0x6FCEF8u   /* 4 light rows of 20 dwords: 0 / 1 the lanterns', 2 / 3 the fireworks' */
#define X_BODY_LIGHT 0x6FD038u   /* 0x1A2980: the loose bodies' 2 light rows */
#define X_BODY_START 0x6FD858u   /* g_flShrineBodyStarts: 4 x 0x20 {x, y, z, ...} */
#define X_ROPES      0x6FD4F8u   /* 4 ropes x 0xAC {x, y, z, -, rot (degrees), s32 fade, rope def *} */
#define X_REFL_A     0x6FB5B0u   /* 0x1A25B0: 46 u16 objects reflected */
#define X_REFL_B     0x6FB60Cu   /* ... 4 more out of area 0 */
#define X_REFL_LIT   0x6FB614u   /* ... 3 under the lantern lights */
#define X_SE_KINDS   0x6F9FF8u   /* Shrine_ProcessStageSEs: 4 x {record, emitter} */
#define X_JUMP_REACH 0x6E27E8u   /* FUN_00144EA0's {f32, u16 stage, u16 TID} rows: Shrine TID 1's 9.0 */
#define X_FOOT_MARGIN 0x4145D4u  /* 0x1027B0's 1.6 past the floor-7 point */
#define X_WATER_DECL 0x7AF0D8u   /* DOA2U's water shader (0x278720), as Yozakura's */
#define X_WATER_PROG 0x7AF0F0u

/* instance groups {x, y, z, s32 rx, ry, rz} drawn by one object each */
typedef struct { float p[3]; int32_t r[3]; } Inst;
typedef struct {
    uint32_t va;     /* the records */
    uint8_t n;
    uint8_t obj;     /* DOA2U object id (the slot's) */
    uint32_t fa;     /* byte table: fade index a per entry (0: none) */
    uint32_t fb;     /* second fade index (0: none) */
    uint32_t vis;    /* visibility flag index (0xFF always; 0: none) */
    uint8_t step;    /* the byte tables' stride */
    uint8_t rot;     /* rotations applied (0x19C990 translates only) */
} Group;
/* FUN_0019CEB0 / FUN_0019C990 / FUN_0019CB20 / FUN_0019D1A0 */
enum { G_POSTS, G_POLES, G_LAMP_A, G_LAMP_B, G_STONE_TOP, G_STONE_BASE, G_FAR_A, G_FAR_B, G_FAR_C, G_FAR_D, G_FAR_E, G_D1A0, G_COUNT };
static const Group k_grp[G_COUNT] = {
    { 0x6FB0E0u, 10, 0x83, 0x6FB484u, 0x6FB485u, 0, 2, 1 },        /* 0x19CEB0, fades in pairs */
    { 0x6FAFF0u, 10, 0x82, 0x6FB498u, 0x6FB499u, 0, 2, 0 },        /* 0x19C990 */
    { 0x6FAA80u, 4, 0x70, 0x6FB5A0u, 0, 0x6FB5A1u, 2, 1 },         /* 0x19CEB0: {fade, flag} */
    { 0x6FAAE0u, 4, 0x71, 0, 0, 0x6FB5A9u, 2, 1 },
    { 0x6FAB40u, 18, 0x7F, 0, 0, 0, 1, 1 },                        /* 0x19CEB0: 0x7F, then 0x22 faded */
    { 0x6FAB40u, 18, 0x22, 0x6FB470u, 0, 0, 1, 1 },
    { 0x6FB1D0u, 10, 0xAF, 0x6FB530u, 0, 0, 1, 1 },                /* 0x19CB20 (flag 1) */
    { 0x6FB2C0u, 8, 0xBA, 0x6FB548u, 0, 0, 1, 1 },
    { 0x6FA5A0u, 4, 0x5F, 0x6FB53Cu, 0, 0, 1, 1 },
    { 0x6FA600u, 4, 0x60, 0x6FB540u, 0, 0, 1, 1 },
    { 0x6FA660u, 2, 0x61, 0x6FB544u, 0, 0, 1, 1 },
    { 0x6FACF0u, 32, 0x81, 0x6FB560u, 0, 0x6FB561u, 2, 1 },        /* 0x19D1A0: {fade, flag} */
};
#define GRP_MAX 32
static Inst k_inst[G_COUNT][GRP_MAX];
static uint8_t k_fa[G_COUNT][GRP_MAX], k_fb[G_COUNT][GRP_MAX], k_vis[G_COUNT][GRP_MAX];
/* FUN_0019D290: the lanterns' glow billboards (object 0x65) */
#define X_GLOW_A     0x6FA690u   /* 42 x {x, y, z, ...}, bytes 0x6FB4B0 {fade a, fade b, flag} */
#define X_GLOW_A_B   0x6FB4B0u
#define N_GLOW_A     42
#define X_GLOW_B     0x6FB380u   /* 10 x {x, y, z, ...}, fades 0x6FB550 (flag 1) */
#define X_GLOW_B_B   0x6FB550u
#define N_GLOW_B     10
static float k_glow_a[N_GLOW_A][3], k_glow_b[N_GLOW_B][3];
static uint8_t k_glow_a_b[N_GLOW_A][3], k_glow_b_f[N_GLOW_B];

static struct { int16_t occ; float min; int8_t area_a, area_b; } k_fade[N_FADES];
static struct { uint16_t obj, fade; uint8_t kind, flag; } k_lant_a[2], k_lant_b[N_LANT_B];
static uint16_t k_lant_lit[3], k_refl_a[46], k_refl_b[4], k_refl_lit[3];
static uint32_t k_light_rows[4][20], k_body_light[2][20];
static float k_body_start[4][3];
static struct { float p[3], rot; int32_t fade; uint32_t obj; } k_rope[4];
static uint32_t k_se_kind[4][2];
static float k_reach = 9.0f, k_margin = 1.6f;

static uint16_t xu16(uint32_t va) { uint16_t v = 0; doa2u_xbe_read(va, &v, 2); return v; }
static uint8_t xu8(uint32_t va) { uint8_t v = 0xFF; doa2u_xbe_read(va, &v, 1); return v; }
static int tables_load(void)
{
    int ok = 1, g, i;
    for (g = 0; g < G_COUNT; g++) {
        const Group *q = &k_grp[g];
        if (q->n > GRP_MAX) return 0;
        ok &= doa2u_xbe_read(q->va, k_inst[g], (size_t)q->n * sizeof(Inst));
        for (i = 0; i < q->n; i++) {
            k_fa[g][i] = q->fa ? xu8(q->fa + (uint32_t)i * q->step) : 0x7F;
            k_fb[g][i] = q->fb ? xu8(q->fb + (uint32_t)i * q->step) : 0x7F;
            k_vis[g][i] = q->vis ? xu8(q->vis + (uint32_t)i * q->step) : 0xFF;
        }
    }
    for (i = 0; i < N_FADES; i++) {
        const uint8_t *e = (const uint8_t *)doa2u_xbe_at(X_FADES + (uint32_t)i * 16u, 16);
        if (!e) return 0;
        memcpy(&k_fade[i].occ, e, 2);
        memcpy(&k_fade[i].min, e + 8, 4);
        k_fade[i].area_a = (int8_t)e[12]; k_fade[i].area_b = (int8_t)e[13];
    }
    for (i = 0; i < 2 + N_LANT_B; i++) {
        uint32_t va = i < 2 ? X_LANT_A + (uint32_t)i * 6u : X_LANT_B + (uint32_t)(i - 2) * 6u;
        const uint8_t *e = (const uint8_t *)doa2u_xbe_at(va, 6);
        if (!e) return 0;
        if (i < 2) { k_lant_a[i].obj = (uint16_t)(e[0] | e[1] << 8); k_lant_a[i].fade = (uint16_t)(e[2] | e[3] << 8); k_lant_a[i].kind = e[4]; k_lant_a[i].flag = e[5]; }
        else { k_lant_b[i - 2].obj = (uint16_t)(e[0] | e[1] << 8); k_lant_b[i - 2].fade = (uint16_t)(e[2] | e[3] << 8); k_lant_b[i - 2].kind = e[4]; k_lant_b[i - 2].flag = e[5]; }
    }
    ok &= doa2u_xbe_read(X_LANT_LIT, k_lant_lit, sizeof k_lant_lit);
    ok &= doa2u_xbe_read(X_LIGHT_ROWS, k_light_rows, sizeof k_light_rows);
    ok &= doa2u_xbe_read(X_BODY_LIGHT, k_body_light, sizeof k_body_light);
    ok &= doa2u_xbe_read(X_REFL_A, k_refl_a, sizeof k_refl_a);
    ok &= doa2u_xbe_read(X_REFL_B, k_refl_b, sizeof k_refl_b);
    ok &= doa2u_xbe_read(X_REFL_LIT, k_refl_lit, sizeof k_refl_lit);
    ok &= doa2u_xbe_read(X_SE_KINDS, k_se_kind, sizeof k_se_kind);
    for (i = 0; i < 4; i++) ok &= doa2u_xbe_read(X_BODY_START + (uint32_t)i * 0x20u, k_body_start[i], 12);
    for (i = 0; i < 4; i++) {
        uint32_t b = X_ROPES + (uint32_t)i * 0xACu, def = 0;
        ok &= doa2u_xbe_read(b, k_rope[i].p, 12);
        k_rope[i].rot = doa2u_xbe_f32(b + 0x10);
        ok &= doa2u_xbe_read(b + 0x14, &k_rope[i].fade, 4);
        ok &= doa2u_xbe_read(b + 0x18, &def, 4);
        ok &= doa2u_xbe_read(def, &k_rope[i].obj, 4);
    }
    for (i = 0; i < N_GLOW_A; i++) {
        ok &= doa2u_xbe_read(X_GLOW_A + (uint32_t)i * 24u, k_glow_a[i], 12);
        ok &= doa2u_xbe_read(X_GLOW_A_B + (uint32_t)i * 3u, k_glow_a_b[i], 3);
    }
    for (i = 0; i < N_GLOW_B; i++) {
        ok &= doa2u_xbe_read(X_GLOW_B + (uint32_t)i * 24u, k_glow_b[i], 12);
        k_glow_b_f[i] = xu8(X_GLOW_B_B + (uint32_t)i);
    }
    /* FUN_00144EA0's row for (Shrine, TID 1): the tumbler's reach to floor 7 */
    for (i = 0; i < 64; i++) {
        uint32_t r = X_JUMP_REACH + (uint32_t)i * 8u;
        uint16_t st = xu16(r + 4), tid = xu16(r + 6);
        if (st == 0x32 && tid == 1) { k_reach = doa2u_xbe_f32(r); break; }
        if (st == 0xFFFF) break;
    }
    k_margin = doa2u_xbe_f32(X_FOOT_MARGIN);
    /* what the code relies on */
    for (i = 0; i < N_FADES; i++) if (k_fade[i].occ < 0 || k_fade[i].occ > 64) ok = 0;
    for (i = 0; i < 4; i++) if (k_rope[i].obj >= 0x280u) ok = 0;
    if (!(k_margin > 0.0f && k_margin < 8.0f) || !(k_reach > 0.0f && k_reach < 40.0f)) ok = 0;
    return ok;
}

/* ── per-frame state (DOA2U 0xE24E68.. / 0xE25A10..) ──────────────────── */
static D2SMat s_stage;          /* 0xE248C0: world, then (0, 1, 0) */
static uint8_t s_vis[9];        /* 0xE24EA0-0xE24EA8 */
static float s_alpha[N_FADES];  /* the fade table's alphas (g_abShrineFadeTable + 0x10 i) */
static float s_water = 1.0f;    /* 0xE24E78 */
static float s_flicker = 1.0f;  /* 0xE25A28 */
static uint32_t s_lights[80];   /* the stage's 4 lights now (DOA2U's ActiveLightDescs as 20-dword rows) */
static int s_first = 1;

static uint32_t s_rng = 0x5A4E1F3u;
static int rnd(void) { s_rng = s_rng * 1103515245u + 12345u; return (int)((s_rng >> 16) & 0x7FFFu); }   /* Core::Math::Random */
static float rndf(void) { return (float)rnd() * (1.0f / 32768.0f); }

static float fade_of(int idx) { return idx == 0x7F || idx < 0 || idx >= N_FADES ? 1.0f : s_alpha[idx]; }
static int flag_on(int f) { return f == 0xFF || (f >= 0 && f < 9 && s_vis[f]); }

/* The flyby: DOA2U's IsStageSelectFlybyRunning. DOA3's Stage Select reel
 * draws the stage outside a fight (d2s_fx_menu_backdrop's note). */
static int flyby(void) { return !d2s_live_fight() && !d2s_replay(); }

/* ── Shrine_ResetStageState 0x19F860: the visibility flags ──────────────
 * 0 / 2 / 4 always; 1 not in area 2, 3 not in area 0; area 0: 5 off, 6 / 7
 * by the eye's z (behind the shrine at z < -30: 6 off, 7 on); out of area
 * 0: 5 / 6 on, 7 off, 8 (the river) by the camera's yaw (0x4000, 0xF555).
 * The water's fade 0xE24E78 follows DOA2U's draw budget (FUN_00116AC0, the
 * costumes' weights: under 0x259 it stays 1). DOA3's fighters have no such
 * weights; the port takes the flyby's budget (0x1068 - 0x1068 = 0), so the
 * water keeps 1, as in DOA2U with light costumes. */
static void update_flags(void)
{
    int a = d2s_area(SHR);
    uint32_t yaw = d2s_yaw & 0xFFFFu;
    s_vis[0] = s_vis[2] = s_vis[4] = 1;
    if (flyby()) {
        s_vis[1] = s_vis[3] = s_vis[5] = s_vis[6] = s_vis[8] = 1;
        s_vis[7] = 0;
    } else {
        s_vis[1] = a != 2;
        s_vis[3] = a != 0;
        if (a == 0) {
            s_vis[5] = 0;
            if (d2s_eye[2] < -30.0f) { s_vis[6] = 0; s_vis[7] = 1; }
            else { s_vis[6] = 1; s_vis[7] = 1; }
            s_vis[8] = 0;
        } else {
            s_vis[5] = 1; s_vis[6] = 1; s_vis[7] = 0;
            s_vis[8] = yaw > 0x4000u && yaw < 0xF555u;
        }
    }
    s_water = 1.0f;
}

/* ── Shrine_ProcessCameraFades 0x19F520 ─────────────────────────────────
 * The 27 fade entries of the areas they belong to (bytes +8 / +9), each
 * against its occluder of dat section 7 ("PVX", offsets at +0x14): it fades
 * out (0.1 a frame, 1 on a camera cut) while it hides a shown fighter's
 * bone 0 from the eye or the near plane is inside it, and back in, never
 * under its minimum. A fighter over DOA2U's outside floor (> 14) is left
 * out (DOA2U also asks FindNearestWallForFighter that it is past the wall;
 * the port takes the floor alone). DOA2U's camera state 6 (the transition
 * shot) puts every entry at 1: here while a fighter is in a stage fall. */
static void update_fades(void)
{
    uint32_t sec = d2s_fx_dat_section(7);
    float rate = (s_first || d2s_camera_cut()) ? 1.0f : 0.1f, fp[2][3];
    int use[2], f, i, a = d2s_area(SHR);
    if (MEM8(D2S_PLAYERS + P_STAGE_FALL) || MEM8(D2S_PLAYERS + 0x68u + P_STAGE_FALL)) {
        for (i = 0; i < N_FADES; i++) s_alpha[i] = 1.0f;
        return;
    }
    if (!sec || memcmp((const void *)XBOX_PTR(sec), "PVX", 3)) return;
    for (f = 0; f < 2; f++) {
        d2s_bone_pos(f, 0, fp[f]);
        use[f] = d2s_fighter_shown(f) && doa2u_stage_floor_type(SHR, a, fp[f][0], fp[f][2]) <= 14;
    }
    for (i = 0; i < N_FADES; i++) {
        float v;
        if (k_fade[i].area_a != a && k_fade[i].area_b != a) { s_alpha[i] = 1.0f; continue; }
        if ((uint32_t)k_fade[i].occ >= MEM32(sec + 0x10)) continue;
        v = s_alpha[i] + (d2s_occluder_clear(sec + MEM32(sec + 0x14 + (uint32_t)k_fade[i].occ * 4u), &s_stage, fp, use) ? rate : -rate);
        if (v > 1.0f) v = 1.0f;
        if (v < k_fade[i].min) v = k_fade[i].min;
        s_alpha[i] = v;
    }
}

/* ── the lights: Shrine_ApplyLightFlicker 0x199D80 ──────────────────────
 * Lights 0 / 1 are the stage's; 2 / 3 are the fireworks' flashes
 * (FUN_001999F0: the brightest burst by side, its colour times its
 * intensity, the rows' +0x24 / +0x28 from 0x6FCF98 / 0x6FCFE8, type 1).
 * With no burst lit they are black, as DOA2U's in a fight between bursts.
 * The flicker 0xE25A28 (0.95..1.0, Shrine_ProcessWaterSurface) scales the
 * glow billboards. */
static void lights_apply(int lanterns)
{
    uint32_t l[80];
    memcpy(l, s_lights, sizeof l);
    if (lanterns) {   /* FUN_00116F20(0 / 1, 0x6FCEF8 / 0x6FCF48), type 2 */
        memcpy(l, k_light_rows[0], 80);
        memcpy(l + 20, k_light_rows[1], 80);
        l[0] = l[20] = 2u;
    }
    d2s_apply_lights(l, 0);
}
static void lights_frame(void)
{
    const D2SStageTables *t = d2s_tables(SHR);
    int i;
    if (!t) return;
    memcpy(s_lights, t->lights, sizeof s_lights);
    for (i = 2; i < 4; i++) {
        uint32_t *r = s_lights + i * 20;
        r[0] = 1u;
        r[4] = r[5] = r[6] = 0u;   /* colour: no firework lit */
        r[7] = k_light_rows[i][7];
        r[8] = k_light_rows[i][8];
    }
    lights_apply(0);
}

/* ── the draw lists ───────────────────────────────────────────────────── */
static void inst_matrix(const Inst *q, int rot)
{
    d2s_w = s_stage;
    d2s_w_translate(q->p[0], q->p[1], q->p[2]);
    if (rot) { d2s_w_rot_z((uint32_t)q->r[2]); d2s_w_rot_y((uint32_t)q->r[1]); d2s_w_rot_x((uint32_t)q->r[0]); }
}
static void draw_faded(uint32_t obj, float a)
{
    if (a < 1.0f) d2s_draw_alpha(obj, a);
    else d2s_draw_opaque(obj);
}
/* one group as 0x19CEB0's loops: the flag, then the product of its fades */
static void draw_group(int g)
{
    const Group *q = &k_grp[g];
    int i;
    for (i = 0; i < q->n; i++) {
        if (!flag_on(k_vis[g][i])) continue;
        inst_matrix(&k_inst[g][i], q->rot);
        if (g == G_D1A0) d2s_draw_alpha(q->obj, fade_of((int8_t)k_fa[g][i]));   /* FUN_0019D1A0: DrawObjectEx always */
        else draw_faded(q->obj, fade_of((int8_t)k_fa[g][i]) * fade_of((int8_t)k_fb[g][i]));
    }
}
/* FUN_0019C990: the poles (0x82), opaque or, as the glow pass's, at 0.5 */
static void draw_poles(int glow)
{
    int i;
    for (i = 0; i < k_grp[G_POLES].n; i++) {
        float a = fade_of((int8_t)k_fa[G_POLES][i]) * fade_of((int8_t)k_fb[G_POLES][i]);
        inst_matrix(&k_inst[G_POLES][i], 0);
        if (glow) d2s_draw_alpha(k_grp[G_POLES].obj, (k_fa[G_POLES][i] == 0x7F) ? 0.5f : a);
        else draw_faded(k_grp[G_POLES].obj, a);
    }
}
/* Shrine_DrawLanterns 0x1A1310 (with FUN_0019CB20 between its lists) */
static void draw_lanterns(void)
{
    int i, g;
    d2s_w = s_stage;
    for (i = 0; i < 2; i++) {
        if (!flag_on(k_lant_a[i].flag)) continue;
        d2s_w = s_stage;
        if (k_lant_a[i].kind == 1) draw_faded(k_lant_a[i].obj, fade_of(k_lant_a[i].fade));
        else d2s_draw_opaque(k_lant_a[i].obj);
    }
    if (s_vis[1]) for (g = G_FAR_A; g <= G_FAR_E; g++) draw_group(g);   /* FUN_0019CB20 */
    for (i = 0; i < N_LANT_B; i++) {
        float a;
        if (!flag_on(k_lant_b[i].flag)) continue;
        d2s_w = s_stage;
        switch (k_lant_b[i].kind) {
        case 1: a = fade_of(k_lant_b[i].fade); break;
        case 2: a = s_alpha[10] * s_alpha[9]; break;
        case 3: a = s_alpha[11] * s_alpha[9]; break;
        default: a = 1.0f; break;
        }
        draw_faded(k_lant_b[i].obj, a);
    }
    lights_apply(1);
    d2s_w = s_stage;
    for (i = 0; i < 3; i++) d2s_draw_opaque(k_lant_lit[i]);
    lights_apply(0);
}
/* FUN_0019CEB0 */
static void draw_scenery(void)
{
    draw_group(G_POSTS);
    draw_poles(0);
    draw_group(G_LAMP_A);
    draw_group(G_LAMP_B);
    draw_group(G_STONE_TOP);
    draw_group(G_STONE_BASE);
}
/* Rotate the work matrix by the billboard 0xE24EC0 (RotY yaw, RotX -pitch;
 * MultiplyWorkMatrixRH): the object faces the camera */
static void billboard(float s)
{
    d2s_w_rot_y(d2s_yaw);
    d2s_w_rot_x((uint32_t)(0x10000u - (d2s_pitch & 0xFFFFu)));
    d2s_w_scale3(s, s, 1.0f);
}
/* FUN_0019D290: the lanterns' glows (0x65), pulled toward the eye, at the
 * flicker's size; between them the poles' glow pass */
static void glow_at(const float *p, float dy, float pull, float a)
{
    float v[3], len;
    d2s_w = s_stage;
    d2s_w_translate(p[0], p[1] - dy, p[2]);
    v[0] = d2s_eye[0] - p[0]; v[1] = d2s_eye[1] - p[1]; v[2] = d2s_eye[2] - p[2];
    len = sqrtf(v[0] * v[0] + v[1] * v[1] + v[2] * v[2]);
    if (len > 1e-6f) { v[0] *= pull / len; v[1] *= pull / len; v[2] *= pull / len; }
    d2s_w_translate(v[0], v[1], v[2]);
    billboard(s_flicker);
    d2s_draw_alpha(0x65, a);
}
static void draw_glows(void)
{
    int i;
    d2s_set_blend(0x302, 0x303);
    for (i = 0; i < N_GLOW_A; i++) {
        int8_t fa = (int8_t)k_glow_a_b[i][0], fb = (int8_t)k_glow_a_b[i][1];
        if (!flag_on(k_glow_a_b[i][2])) continue;
        glow_at(k_glow_a[i], 0.05f, 1.0f, fa == 0x7F ? 0.8f : fade_of(fa) * fade_of(fb) * 0.8f);
    }
    draw_poles(1);
    if (s_vis[1])
        for (i = 0; i < N_GLOW_B; i++) {
            int8_t fa = (int8_t)k_glow_b_f[i];
            glow_at(k_glow_b[i], 0.1f, 0.3f, fa == 0x7F ? 0.65f : fade_of(fa) * 0.65f);
        }
    d2s_set_blend(0x302, 0x303);
}
/* FUN_0019AED0 / FUN_0019AFF0: the four ropes / cloths at their places
 * (their verlet shapes are not ported: section 4 row 13 of the doc) */
static void draw_ropes(void)
{
    int i;
    for (i = 0; i < 4; i++) {
        d2s_w = s_stage;
        d2s_w_translate(k_rope[i].p[0], k_rope[i].p[1], k_rope[i].p[2]);
        d2s_w_rot_y((uint32_t)(int32_t)(k_rope[i].rot * 182.04445f));
        draw_faded(k_rope[i].obj, fade_of(k_rope[i].fade));
    }
}
/* FUN_001A2980 -> FUN_0019BDE0 (flag 1): the four loose bodies (0xA6) under
 * their own two lights, upright at their starts (Shrine_CreateLooseBodies:
 * y + 1.49932; world space). Their physics and flames are not ported. */
static void draw_bodies(void)
{
    uint32_t l[80];
    int i;
    if (!s_vis[1]) return;
    memcpy(l, s_lights, sizeof l);
    memcpy(l, k_body_light[0], 80);
    memcpy(l + 20, k_body_light[1], 80);
    d2s_apply_lights(l, 0);
    for (i = 0; i < 4; i++) {
        d2s_w = d2s_world;
        d2s_w_translate(k_body_start[i][0], k_body_start[i][1] + 1.49932f, k_body_start[i][2]);
        d2s_draw_opaque(0xA6);
    }
    lights_apply(0);
}

/* ── the river's surface (FUN_00194DB0 / FUN_00194EA0 / FUN_00194F40,
 * ProcessSurfaceSimWaves 0x278000, WriteSurfaceSimNormals 0x2784E0) ───────
 * As Yozakura's river (yozakura.c), on Shrine's sections: DOA2U dat +0xC
 * (section 3) the node count, +0x10 (4) the lookup grid, +0x14 (5) the
 * nodes, +0x18 (6) the vertex lists; the water is object 0x5D. Its
 * parameters (FUN_00194EA0): damping 0.995, coupling 0.01, pull -0.00005,
 * noise 0.01 at the start. A frame while the river shows (flag 8): a node
 * at random within 25 of the centre pushed to -0.03 (FUN_00194F40). */
#define SIM_MAX 4096
static struct { uint32_t dat, grid, grid_n; int n, ok; } s_sim;
static float s_sim_h[SIM_MAX + 2], s_sim_v[SIM_MAX + 2], s_sim_nrm[SIM_MAX + 2][3];
static uint16_t s_sim_nbr[SIM_MAX][6];
static uint32_t s_sim_voff[SIM_MAX];

static void sim_reset(void)
{
    int i;
    memset(s_sim_h, 0, sizeof s_sim_h); memset(s_sim_v, 0, sizeof s_sim_v);
    for (i = 1; i < s_sim.n; i++) s_sim_h[i] = (rndf() * 2.0f - 1.0f) * 0.01f;   /* GenerateSurfaceSimNoise(.., 0.01) */
}
static int sim_setup(void)
{
    uint32_t dat = d2s_fx_dat(), cnt = d2s_fx_dat_section(3), grid = d2s_fx_dat_section(4),
             nodes = d2s_fx_dat_section(5), lists = d2s_fx_dat_section(6), lists_end = d2s_fx_dat_section(7), i, k;
    if (dat == s_sim.dat) return s_sim.ok;
    s_sim.dat = dat; s_sim.ok = 0; s_sim.n = 0;
    if (!cnt || !grid || !nodes || !lists || !lists_end || grid > nodes || nodes > lists || lists > lists_end) goto bad;
    s_sim.n = (int)MEM32(cnt);
    if (s_sim.n < 2 || s_sim.n > SIM_MAX || lists - nodes < (uint32_t)s_sim.n * 16u) goto bad;
    for (i = 1; i < (uint32_t)s_sim.n; i++) {
        uint32_t c = nodes + i * 16u, p = MEM32(c + 12);
        for (k = 0; k < 6; k++) {
            s_sim_nbr[i][k] = MEM16(c + 2 * k);
            if (s_sim_nbr[i][k] >= (uint32_t)s_sim.n) goto bad;
        }
        if (p + 4 > lists_end - lists) goto bad;
        s_sim_voff[i] = MEM32(lists + p);
    }
    s_sim.grid = grid; s_sim.grid_n = nodes - grid;
    s_sim.ok = 1;
    sim_reset();
    fprintf(stderr, "[SHRINE] river surface: %d nodes\n", s_sim.n - 1);
    fflush(stderr);
    return 1;
bad:
    fprintf(stderr, "[SHRINE] river surface: dat %08X not as expected (%d nodes), the water stays still\n", dat, s_sim.n);
    fflush(stderr);
    s_sim.n = 0;
    return 0;
}
/* FindSurfaceSimNode 0x278540 (as yozakura.c sim_pick / sim_lookup) */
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
    const float s = 1.0f, damp = 0.995f, couple = 0.01f, pull = -0.00005f;   /* 0xE25E68.. (FUN_00194EA0) */
    const float a = s * 0.8660254f, b = s * 0.5f, ny1 = b * a - a * s * -0.5f, ny2 = b * 0.0f - a * s;
    uint32_t o, nv, res, data;
    int n, i, k;
    if (!sim_setup()) return;
    n = s_sim.n;
    {   /* FUN_00194F40 */
        float x = (rndf() - 0.5f) * 50.0f, z = (rndf() - 0.5f) * 50.0f;
        k = sim_lookup(x, z);
        if (k >= 0) s_sim_h[k] = -0.03f;
    }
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
        if (q[4]) { d = s_sim_h[q[4]] - s_sim_h[i]; sim_tri(i, q[4], q[5], a * d - d5 * a, ny1, d5 * s * -0.5f - b * d); }
        if (q[3]) { d = s_sim_h[q[3]] - s_sim_h[i]; sim_tri(i, q[5], q[3], d * a - d5 * 0.0f, ny2, d5 * s - d * b); }
    }
    o = d2s_obj_at(0x5D);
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

/* ── the river's reflection: Shrine_DrawWater 0x1A28A0 (extra effect 1,
 * FUN_001A2A20: while the river shows or out of area 0) ─────────────────
 * DOA2U's 0x278720: the target cleared at alpha 0.4 x the water's fade,
 * the camera mirrored about y = -2, the scene (FUN_001A25B0: 46 objects of
 * 0x6FB5B0, 4 more of 0x6FB60C out of area 0, 3 of 0x6FB614 under the
 * lantern lights; the fireworks' reflection is the fireworks' port's), the
 * frame's target and view back, then the water 0x5D at T(0, -2, 0) with
 * DOA2U's water shader: through d2s_mirror.c (guide 14). */
#define REFL_H (-2.0f)
static D2SMirror s_mir;
static D2SFxList s_refl_list;
static uint32_t s_refl_vsh;
static int s_refl_ready = -1;
static int refl_setup(void)
{
    if (s_refl_ready >= 0) return s_refl_ready;
    s_refl_ready = 0;
    if (!s_mir.hdr || !s_refl_list.base) return 0;
    s_refl_vsh = d2s_vsh_create(X_WATER_DECL, 20u, X_WATER_PROG);
    fprintf(stderr, "[SHRINE] river reflection: target %08X, water shader %08X\n", s_mir.hdr, s_refl_vsh);
    fflush(stderr);
    if (!s_refl_vsh) return 0;
    s_refl_ready = 1;
    return 1;
}
static void refl_scene(void)
{
    int i;
    lights_apply(0);
    d2s_set_blend(0x302, 0x303);
    d2s_fx_list_begin(&s_refl_list);
    for (i = 0; i < 46 && d2s_fx_list_room(&s_refl_list); i++) { d2s_w = s_stage; d2s_draw_alpha(k_refl_a[i], 1.0f); }
    if (d2s_area(SHR) != 0)
        for (i = 0; i < 4 && d2s_fx_list_room(&s_refl_list); i++) { d2s_w = s_stage; d2s_draw_alpha(k_refl_b[i], 1.0f); }
    lights_apply(1);
    for (i = 0; i < 3 && d2s_fx_list_room(&s_refl_list); i++) { d2s_w = s_stage; d2s_draw_alpha(k_refl_lit[i], 1.0f); }
    d2s_fx_list_end(&s_refl_list);
    d2s_fx_list_run(&s_refl_list);
    lights_apply(0);
}
static void river_reflect(void)
{
    uint32_t water;
    float a;
    D2SMat w;
    if (!s_vis[8] && d2s_area(SHR) == 0) return;
    if (!(s_water > 0.0f) || !d2s_objs || !refl_setup() || !(water = d2s_obj_at(0x5D))) return;
    a = s_water * 0.4f * 255.0f;
    d2s_mirror_begin(&s_mir, REFL_H, (uint32_t)(a < 0 ? 0 : a > 255 ? 255 : (int)a) << 24, D2S_MIRROR_WATER);
    if (s_mir.on) refl_scene();
    d2s_mirror_end(&s_mir);
    w = d2s_world;
    d2s_w = w; d2s_w_translate(0.0f, REFL_H, 0.0f); w = d2s_w;
    d2s_mirror_water(&s_mir, s_refl_vsh, water, &w);
}

/* ── the stage-move sounds: Shrine_TrackStageMoveSEs 0x19C460 and
 * Shrine_ProcessStageSEs 0x19FB80 ─────────────────────────────────────────
 * Four kinds (0x6F9FF8 {record, emitter}): 0 the stair throws (0x13F),
 * 1 the tumble (0x142), 2 the tumble's end in area 2 (0x141), 3 the other
 * fighter's transition jump (0x140). A kind's record starts on the first
 * frame of its move and its emitter follows the fighter while it runs.
 * DOA3 has neither the stair throws nor the tumble moves: the tumble is the
 * faller's stage-fall flight in area 1, its end the switch to area 2, the
 * jump the other fighter's stage fall in area 1 (DOA3's 0xA6F80 jump). */
static uint8_t s_mv[2];        /* 0xE2486C: 2 bits a kind (1 started, 2 running) */
static uint16_t s_mv_last[2];  /* 0xE24EAC: the kind's record last running */
static uint8_t s_slam_seen[2];
static int s_area_seen;        /* 0xE24900: the last frame's area */
static void mv_set(int f, int kind)
{
    uint16_t rec = (uint16_t)k_se_kind[kind][0];
    s_mv[f] |= (uint8_t)((s_mv_last[f] == rec ? 2u : 1u) << (kind * 2));
    s_mv_last[f] = rec;
}
static void se_track(int ended_faller)
{
    int a = d2s_area(SHR), f, faller = MEM8(A_FALLER) & 1;
    s_mv[0] = s_mv[1] = 0;
    if (a == 0) { s_mv_last[0] = s_mv_last[1] = 0; return; }
    for (f = 0; f < 2; f++) {
        int falling = MEM8(D2S_PLAYERS + (uint32_t)f * 0x68u + P_STAGE_FALL) != 0;
        if (a == 1 && falling) mv_set(f, f == faller ? 1 : 3);
        if (a == 2 && f == ended_faller) mv_set(f, 2);
    }
}
static void se_play(void)
{
    int f, k;
    for (f = 0; f < 2; f++) {
        float p[3];
        d2s_bone_pos(f, 0, p);
        for (k = 0; k < 4; k++) {
            unsigned st = s_mv[f] >> (k * 2) & 3u;
            if (st == 1) d2s_se_trigger(k_se_kind[k][0], p);
            if (st == 1 || st == 2) d2s_se_move(k_se_kind[k][0], p);
        }
    }
    if (d2s_area(SHR) == 0) {
        /* back on the top plaza: record 0x13F from its start; 0x143 at a
         * fighter's slam of type 3 (DOA2U's 0xDF3A78, ProcessWallSplatAndSlamEffects) */
        if (s_area_seen != 0) d2s_se_restart(0x13Fu);
        for (f = 0; f < 2; f++) {
            uint8_t slam = MEM8(D2S_PLAYERS + (uint32_t)f * 0x68u + P_SLAM);
            if (slam == 3 && s_slam_seen[f] != 3) { float p[3]; d2s_bone_pos(f, 0, p); d2s_se_trigger(0x143u, p); }
            s_slam_seen[f] = slam;
        }
    }
}

/* ── the areas: DOA2U's transitions on DOA3's machinery (d2s_tiers.c) ───
 * GetNextTransitionID (0x1441B0 / 0x144840) for Shrine: 0 -> 1, 1 -> 2,
 * 2 -> 0, SubStageID = TransitionID. TID 1 is a stair transition
 * (IsStairTransition 0x101D60): the switch is immediate (0x108200 cases 0
 * / 1). Fall damage FUN_00101EC0 = 0x14 for Shrine: DOA3's default 20, so
 * fall_damage stays 0. No anchors (GetStageTransitionAnchor 0x14B010 has
 * no Shrine case), no scripted shots (0x33780: mode 0, DOA3's state 6). */
static int shr_next_area(int f, float x, float z, int area, int *tid)
{
    (void)f; (void)x; (void)z;
    switch (area) {
    case 0: *tid = 1; return 1;
    case 1: *tid = 2; return 2;
    default: *tid = 0; return 0;
    }
}
/* The stair foot as DOA2U's tumble finds it: from (x, z) down the stair
 * (+z, the way its heights fall) the first point over floor 7 (DOA2U's
 * value, doa2u_stage_floor_type), then 0x1027B0's 1.6 further. 1 found. */
static int stair_foot(float x, float z, float *fz)
{
    const D2SGround *g = doa2u_stage_ground(SHR);
    float t;
    if (!g) return 0;
    for (t = z; t <= g[1].max_z; t += 0.125f)
        if (doa2u_stage_floor_type(SHR, 1, x, t) == 7) { *fz = t + k_margin; return 1; }
    return 0;
}
/* PredictStageFallLanding's override (after 0xA1F00, once a faller at the
 * switch): the stair foot. DOA2U's faller tumbles there (0x234-0x237);
 * DOA3 has no tumble motions, so the stage-fall flight StartStageFallFlight
 * 0xA1D70 just set (the momentum, DOA3's gravity) is aimed there: x / z
 * speeds such that it comes down at the foot when its height does. The
 * flight's arc stays over the stair (it falls 0.6 at most where the stair
 * has fallen 4). */
static int shr_landing(int f, float *xyz)
{
    uint32_t p = D2S_PLAYERS + (uint32_t)f * 0x68u;
    float x = MEMF(p + 4), y = MEMF(p + 8), z = MEMF(p + 0xC), fz, yt, vy, g, h, t;
    if (!shr_current() || d2s_area(SHR) != 1 || !stair_foot(x, z, &fz)) return 0;
    yt = d2s_ground_height(x, fz);
    xyz[0] = x; xyz[1] = yt; xyz[2] = fz;
    vy = MEMF(A_AIR_VY + (uint32_t)f * 4u);
    g = MEMF(A_GRAVITY + (uint32_t)f * 4u);
    h = y - yt;
    if (g > 0.0f && h > 0.0f) {
        t = (vy + sqrtf(vy * vy + 2.0f * g * h)) / g;
        if (t > 1.0f) {
            MEMF(A_AIR_VX + (uint32_t)f * 4u) = 0.0f;
            MEMF(A_AIR_VZ + (uint32_t)f * 4u) = (fz - z) / t;
        }
    }
    fprintf(stderr, "[SHRINE] fighter %d falls down the stair: from %.2f %.2f %.2f to the foot %.2f %.2f %.2f\n", f, x, y, z, x, yt, fz);
    fflush(stderr);
    return 1;
}
static const D2STiers k_tiers = {
    NULL,               /* tier bytes: area 0 upper, 1 / 2 lower */
    shr_next_area,
    { 0 },              /* fall damage: DOA3's */
    1u << 1,            /* stair TIDs: 1 */
    0,                  /* immediate */
    shr_landing,
    0,                  /* fall shots: DOA3's state 6 */
    { { 0, 0 } },       /* jump anchors: none */
    { { 0, 0, 0 } },    /* fall edges: none */
    { { 0, 0, 0, 0 } }, /* stairs: by floor, below */
    0,                  /* cliff throws: DOA3's */
    NULL
};
/* The stair's end (the landing handler 0x106480's floor-7 rule, and
 * HandleStageFallThrowMoves 0x10EBE0's both-fighters rule): once nobody is
 * in a stage fall, the faller down on floor 6 / 7 and the other one there
 * too or within area 2's ground, area 2 is set (FUN_00102DC0, TID 2); a
 * fighter still more than 1.0 over its new ground starts
 * BeginAirborneStageFall (DOA3 0xA92C0), as 0x108200's switch does.
 * Fight frames only: in a replay the core puts the recorded area back. */
static int on_foot(int f)
{
    uint32_t p = D2S_PLAYERS + (uint32_t)f * 0x68u;
    int v = doa2u_stage_floor_type(SHR, 1, MEMF(p + 4), MEMF(p + 0xC));
    return v == 6 || v == 7;
}
static int in_ground(int f, int a)
{
    const D2SGround *g = doa2u_stage_ground(SHR);
    uint32_t p = D2S_PLAYERS + (uint32_t)f * 0x68u;
    float x = MEMF(p + 4), z = MEMF(p + 0xC);
    return g && x >= g[a].min_x && x <= g[a].max_x && z >= g[a].min_z && z <= g[a].max_z;
}
static int stair_frame(void)
{
    int f, faller = MEM8(A_FALLER) & 1;
    if (d2s_area(SHR) != 1 || !d2s_live_fight() || d2s_replay()) return -1;
    for (f = 0; f < 2; f++) if (MEM8(D2S_PLAYERS + (uint32_t)f * 0x68u + P_STAGE_FALL)) return -1;
    if (!on_foot(faller) || !(on_foot(faller ^ 1) || in_ground(faller ^ 1, 2))) return -1;
    fprintf(stderr, "[SHRINE] stair transition 2: fighter %d at the foot, area 1 -> 2\n", faller);
    fflush(stderr);
    d2s_set_area(SHR, 2);
    for (f = 0; f < 2; f++) {
        uint32_t p = D2S_PLAYERS + (uint32_t)f * 0x68u;
        if (MEMF(p + 8) > d2s_ground_height(MEMF(p + 4), MEMF(p + 0xC)) + 1.0f) {
            uint32_t r[6] = { eax, ebx, ecx, edx, esi, edi };
            edi = (uint32_t)f;
            PUSH32(esp, 0); sub_000A92C0();
            eax = r[0]; ebx = r[1]; ecx = r[2]; edx = r[3]; esi = r[4]; edi = r[5];
        }
    }
    return faller;
}
/* SampleHeight while area 1 (the stair) is loaded: its ground covers the
 * plaza only from z -29.75, and DOA2U's SampleHeight 0x146E90 answers
 * ref + 10000 past it (a fighter there stays where it is: DOA2U's other
 * fighter jumps down at once). DOA3 keeps the other fighter on the plaza
 * until its own jump, so past area 1's grid the plaza's own ground (area
 * 0's converted grid, DOA2U's bilinear) answers. */
int shr_height(float x, float z, float *y)
{
    const D2SGround *g;
    uint32_t sec, grid;
    float inv, fx, fz, sc;
    int ix, iz;
    uint32_t o;
    if (!s_ready || !y || d2s_area(SHR) != 1 || !(g = doa2u_stage_ground(SHR))) return 0;
    if (x >= g[1].min_x && x <= g[1].max_x && z >= g[1].min_z && z <= g[1].max_z) return 0;
    if (!(x >= g[0].min_x && x <= g[0].max_x && z >= g[0].min_z && z <= g[0].max_z)) return 0;
    if (!(sec = d2s_fx_dat_section((unsigned)doa2u_stage_area_section(SHR, 0)))) return 0;
    grid = sec + MEM32(sec);
    inv = 1.0f / g[0].cell;
    ix = (int)((x - g[0].min_x) * inv); iz = (int)((z - g[0].min_z) * inv);
    if (ix < 0) ix = 0;
    if (iz < 0) iz = 0;
    if ((uint32_t)ix + 1 >= g[0].count_x) ix = (int)g[0].count_x - 2;
    if ((uint32_t)iz + 1 >= g[0].count_z) iz = (int)g[0].count_z - 2;
    fx = (x - ((float)ix * g[0].cell + g[0].min_x)) * inv;
    fz = (z - ((float)iz * g[0].cell + g[0].min_z)) * inv;
    o = (uint32_t)ix * g[0].count_z + (uint32_t)iz;
    sc = g[0].hscale >= 1.0f ? 1.0f / g[0].hscale : 1.0f / 1024.0f;
#define H(k) (float)(MEM16(grid + 2u * (k)) & 0xFFFu)
    *y = ((1.0f - fz) * (1.0f - fx) * H(o) + fz * (1.0f - fx) * H(o + 1) +
          (1.0f - fz) * fx * H(o + g[0].count_z) + fz * fx * H(o + g[0].count_z + 1)) * sc + g[0].ref_y + 1.0f;
#undef H
    return 1;
}

/* ── replays: the stage's bytes a frame (Shrine_PackReplayState 0x19AAD0's
 * 4-6: the stage-move flags) and the generator, so the river and the
 * sounds play as recorded; the area is the core's ────────────────────── */
void shr_replay(uint8_t *bytes, int play)
{
    if (!play) {
        bytes[0] = 0x5A;
        bytes[1] = s_mv[0]; bytes[2] = s_mv[1];
        memcpy(bytes + 4, &s_rng, 4);
        return;
    }
    if (bytes[0] != 0x5A) return;
    s_mv[0] = bytes[1]; s_mv[1] = bytes[2];
    memcpy(&s_rng, bytes + 4, 4);
}

/* ── the core's entry points (d2s.c) ─────────────────────────────────── */
int shr_boot(void)
{
    if (!tables_load()) {
        fprintf(stderr, "[SHRINE] DOA2.xbe's Shrine tables could not be read: the stage stays off\n");
        fflush(stderr);
        return 0;
    }
    if (!d2s_fx_list_create(&s_refl_list, 64) || !d2s_mirror_create(&s_mir, 8, 8)) {   /* 256 x 256, as DOA2U's (FUN_00194DB0) */
        fprintf(stderr, "[SHRINE] could not allocate the river's reflection: the river has none\n");
        fflush(stderr);
        memset(&s_refl_list, 0, sizeof s_refl_list);
    }
    d2s_tiers_set(SHR, &k_tiers);
    s_ready = 1;
    return 1;
}

/* StageProps_Count2 0x19AA00 (GetStageSurfaceType 0x14A4C0): 2 everywhere */
int shr_surface(float x, float z) { (void)x; (void)z; return 2; }

/* A new load (Shrine_Load 0x19C6B0 / Shrine_Init 0x1A2B10): the glows'
 * and flames' objects drawn without depth writes (SetXPRObjectRenderFlags
 * (1, 0) on 0x15, 0x5B, 0xA5, 0x62-0x65), the fades at 1, the river. */
static void stage_reset(void)
{
    static const uint8_t k_nodepth[] = { 0x15, 0x5B, 0xA5, 0x62, 0x63, 0x64, 0x65 };
    int i;
    for (i = 0; i < (int)sizeof k_nodepth; i++) d2s_fx_render_flags(d2s_obj_at(k_nodepth[i]), 1, 0);
    for (i = 0; i < N_FADES; i++) s_alpha[i] = 1.0f;
    s_water = 1.0f; s_flicker = 1.0f;
    s_mv[0] = s_mv[1] = 0; s_mv_last[0] = s_mv_last[1] = 0;
    s_sim.dat = 0;
    s_first = 1;
}

/* Shrine_UpdateAndDraw 0x1A2CC0: the stage's frame, inside DrawCurrentStage
 * (d2s_draw_current); `live` once a frame out of the pause. */
void shr_draw(int live)
{
    uint32_t slot = MEM8(A_STAGE_BANK_INDEX), xpr = MEM32(A_SLOT_FILES + slot * 12u);
    static uint32_t s_last_xpr;
    int ended = -1;
    if (!xpr || !s_ready) return;
    if (d2s_take_load(SHR)) s_last_xpr = 0;   /* rollback.490: loaded again at the same address */
    if (xpr != s_last_xpr) { s_last_xpr = xpr; stage_reset(); }
    if (d2s_take_reset(SHR)) { s_first = 1; s_mv_last[0] = s_mv_last[1] = 0; }
    d2s_camera_update();
    d2s_push_matrix();
    d2s_m_copy_from_guest(&d2s_world, A_WORLD_MATRIX);
    d2s_w = d2s_world;
    d2s_w_translate(0.0f, 1.0f, 0.0f);
    s_stage = d2s_w;
    if (live) {
        ended = stair_frame();
        if (!d2s_replay()) se_track(ended);
    }
    update_flags();
    lights_frame();
    update_fades();
    if (live) {
        se_play();
        if (s_vis[8]) river_sim();
        s_flicker = rndf() * 0.05f + 0.95f;
    }
    d2s_set_blend(0x302, 0x303);
    draw_lanterns();
    draw_scenery();
    draw_bodies();
    draw_group(G_D1A0);
    draw_glows();
    draw_ropes();
    s_area_seen = d2s_area(SHR);
    d2s_pop_matrix();
    s_first = 0;
}

/* After the frame's last list: extra effects 1 (the river), 3 (the late
 * fades: the ropes' faded draws went into the frame's list with the rest)
 * and 5 (the glow, FUN_0019C890: SetStageGlowParams {3, 3, 0.1, 0.8},
 * ApplyStageGlow). */
void shr_late(void)
{
    if (!s_ready || !shr_current() || d2s_drawn != SHR + 1) return;
    river_reflect();
    d2s_fx_glow(0.1f, 0.8f, 3);
}
