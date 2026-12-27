/* DOA2 Ultimate's Cyclotron (DOA2U stage 0x38) as DOA3 stage 0x51: the
 * stage's own code.
 *
 * DOA2.xbe's Cyclotron code (0x2370D0-0x23F2E0; Init 0x23DE70, UpdateAndDraw
 * 0x23F1B0, extra effect 5 0x23F0B0, extra effect 1 0x23A800) hand ported
 * onto DOA3's stage engine. What every imported stage shares (files, Stage
 * Select, ground, lights, fog rows, stage sounds, footsteps, draw hook) is
 * d2s.c's; DOA2U's shared effect engines are d2s_fx_*.c's (shimmer, glow,
 * UV scroll, render flags, random). Research and status:
 * docs/CYCLOTRON_PORT.md; the method: docs/STAGE_IMPORT_GUIDE.md.
 *
 * Every table is read from the player's DOA2.xbe at boot (one block,
 * 0x78952C-0x78A418, kept as DOA2U keeps its data section: the few values
 * DOA2U's code changes there change in our copy): nothing of DOA2U's is in
 * this source but addresses and the code's own constants.
 *
 * UpdateAndDraw, in its order (all ported):
 *   the wall events: replay decode (0x23A930), the detector (0x2370D0:
 *   a fighter over the wall or slammed into it, the nearest of 30 wall
 *   points, two event slots), the fog flash (0x237750);
 *   the opaque lists 0x78952C / 0x789530, object 0x4F in the Stage Select
 *   reel only; the 8 occluder fades (0x23A9A0); the barrier frames
 *   (0x237B10); the rotating parts (0x237F30); the two orbiter sets
 *   (0x23E560 pushed by the events, 0x23B220); the 32 animated objects and
 *   the two elevators (0x238D80); the ring glows (0x239580); the spinners
 *   (0x239E30); the orbiters' arc bolts (0x23EAA0 / 0x23B7F0 / 0x23E8C0 /
 *   0x23B580); the barriers and the force field (0x2383E0); the event's
 *   sounds (0x23A580); extra effect 1 (0x23A800: objects 0x3B, 0x3D, 0x3E
 *   before the fighters' hair, no depth writes).
 * Extra effect 5, after the fighters (cy_late): the wall lightning
 * (0x23EDE0: 16 Catmull-Rom arcs as strips), the sparks (0x23EF30: 20
 * arcs as quads), the three screen flashes (0x23E1B0 / 0x23CAB0 /
 * 0x23D780), the glow {5, 5, 0.1, ramp} and the gate shimmer (0x23DB30).
 * The danger-KO flag DOA2U sets while the event's light is up (0x87D22C
 * = 2) is DOA3's 0x5A25DC = 2 (X-Octagon's electrified walls set it).
 * The KO replay: DOA2U's record (0x23A930) and what it holds beside it, so
 * each record shows the fight's frame (cy_replay).
 * Left out: the network state (0x23A930's second half). The transition-jump test (0x23A700) is always 0 here (no
 * move 0x35 across areas: Cyclotron has one area). */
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
#include "cyclotron.h"

uint32_t xbox_HeapAllocHigh(uint32_t size, uint32_t alignment);

#define TAG "[CYCLOTRON]"
#define A_STAGE_BANK_INDEX D2S_VA(0xC59865u)   /* StageBankIndex: the slot being drawn */
#define A_SLOT_FILES       D2S_VA(0x5A0D70u)   /* per slot {xpr, dat, ?} */
#define A_WORLD_MATRIX     D2S_VA(0x5964B0u)
#define A_PAUSED           D2S_VA(0x5A27A0u)
#define A_GAME_MODE        D2S_VA(0x5A2858u)   /* 0 attract, 1 menus (the Stage Select reel), 2+ modes */
#define A_TAG_MODE         D2S_VA(0xC59866u)   /* IsTagMode: DOA2U's IsTagBattle 0x87D49D */

/* DOA3's D3D state caches (d2s_mirror.c): DOA2U's sit 0x16A2F0 above */
#define A_DIRTY       D2S_VA(0x1EAD68u)
#define TSS(st, i)    (D2S_VA(0x1EAD70u) + (uint32_t)(st) * 0x80u + (uint32_t)(i) * 4u)
#define TSS_ADDRU 0
#define TSS_ADDRV 1
#define TSS_MAG   3
#define TSS_MIN   4
#define TSS_MIP   5
#define TSS_COP   12
#define TSS_CA1   14
#define TSS_CA2   15
#define TSS_AOP   16
#define RS_FOG        D2S_VA(0x1EB0B8u)   /* deferred FOGENABLE (DOA2U D3D_g_DeferredRenderState) */
#define RS_LIGHTING   D2S_VA(0x1EB0E0u)   /* DOA2U 0x3553F8 */
#define RS_TFACTOR    D2S_VA(0x1EB174u)
#define RS_ZENABLE    D2S_VA(0x1EB160u)
#define RS_STENCIL_ON D2S_VA(0x1EB164u)
#define RS_CULL       D2S_VA(0x1EB170u)
#define RS_ZWRITE     D2S_VA(0x1EB070u)   /* 0x4035C (DOA2U 0x355360) */
#define RS_BLEND_ON   D2S_VA(0x1EB05Cu)   /* 0x40304 (DOA2U 0x35534C) */
#define RS_ATEST_ON   D2S_VA(0x1EB060u)   /* 0x40300 (DOA2U 0x355350) */
#define RS_TCI0       D2S_VA(0x1EADE0u)
#define RS_TCC0       D2S_VA(0x1EADC4u)   /* TSS(0, 21) */

/* ── DOA2.xbe ─────────────────────────────────────────────────────────── */
#define X_BASE        0x78952Cu
#define X_END         0x78A418u
#define X_LIST1       0x78952Cu   /*  2 x u16 object: opaque, first */
#define X_LIST2       0x789530u   /*  5 x u16 object: opaque, after the animated objects */
#define X_WALLPTS     0x789540u   /* 30 x {x, y, z, w}: g_flCyclotronWallPoints */
#define X_FADES       0x789720u   /*  8 x {s16 occluder, -, alpha, min, s8 area, u8 always, u8 visible, -} */
#define X_ANIM_SPD    0x7897A0u   /*  2 speeds (0xE45524 / 0xE45528) */
#define X_ANIM_T      0x7897A8u   /*  7 x {angle, speed}: DOA2U steps the angles in its data */
#define X_ANIM        0x7897E0u   /* 32 x 0x40: pos, rot x y z, scale, mult, period, i32 k, i32 axis, i32 object */
#define N_ANIM        32
#define X_ORB_A       0x789FE0u   /*  4 x 0x1C: {pos x y z w, i32 link, rot x, rot y} */
#define X_ORB_K       0x78A050u   /* +0x50 push radius^2 .. +0x78: the orbiters' constants */
#define X_ORB_B       0x78A080u
#define X_RING_SPD    0x78A0F0u   /*  5 ring speeds, +0x14 (0x78A104) the rise */
#define X_SPIN_A      0x78A108u   /* the spinners' angle and speed (set by Init) */
#define X_SPIN_DA     0x78A10Cu
#define X_BOLT_OBJ    0x78A110u   /*  4 x u32 object: the bolt segments */
#define X_BOLT_T      0x78A120u   /* the bolt's jitter period; +4 far, +8 near (squared distances) */
#define X_ARC_TPL     0x78A130u   /*  9 x {point, direction}: where a bolt leaves an orbiter */
#define X_ARC_MIN     0x78A250u   /* the score a bolt needs; +4 its charge factor */
#define X_LT_PTS      0x78A258u   /* 16 x {x, y, z, w}: the lightning's sources */
#define X_SPARK_V     0x78A358u   /*  4 x {v0, v1}: the sparks' texture rows */
#define X_SHIM_ITEM   0x78A378u   /* the gate shimmer's item (0x40) */
#define X_SHIM_CFG    0x78A3B8u   /* g_abCyclotronShimmerConfig */
#define N_WALLPTS 30
#define N_FADES   8

static uint32_t s_xw[(X_END - X_BASE) / 4u];   /* the block, as DOA2U's data */
static float xf(uint32_t va) { float f; memcpy(&f, (const uint8_t *)s_xw + (va - X_BASE), 4); return f; }
static void xset(uint32_t va, float f) { memcpy((uint8_t *)s_xw + (va - X_BASE), &f, 4); }
static int32_t xi(uint32_t va) { int32_t v; memcpy(&v, (const uint8_t *)s_xw + (va - X_BASE), 4); return v; }
static uint16_t xh(uint32_t va) { uint16_t v; memcpy(&v, (const uint8_t *)s_xw + (va - X_BASE), 2); return v; }
static const float *xp(uint32_t va) { return (const float *)((const uint8_t *)s_xw + (va - X_BASE)); }

/* ── state ────────────────────────────────────────────────────────────── */
static int s_ready;
static D2SMat s_stage;               /* Matrix4_00E451B0: world * T(0, 1, 0) */
static uint32_t s_loaded_xpr;
static int s_frozen, s_paused, s_reel, s_fight;
static float s_step;
/* the wall events (0xE454F0..): two slots */
static uint32_t s_act[2], s_wall[2], s_tim[2], s_who[2];
static uint32_t s_n;                 /* 0xE451F0: the event's frames left (0x82 down) */
static uint32_t s_e184, s_e480, s_e2b78;   /* the force field's, the lightning's, the sparks' clocks */
static uint32_t s_group;             /* 0xE454EC: the sound group to play */
static uint32_t s_draw_ok;           /* 0xE45514 */
static uint16_t s_e510;              /* 0xE45510 (packed, never set) */
static float s_pos1[4], s_pos2[4], s_pos3[4];   /* 0xE45198 / 0xE45188 / 0xE42B9C */
static uint32_t s_n_pack;            /* s_n where DOA2U packs it (before the live frame's decrement) */
/* the KO replay (cy_replay, D2S_REPLAY_BYTES): the record played this
 * frame, whether one was given in this replay, and its record (0x5CD558) */
static uint8_t s_rp[D2S_REPLAY_BYTES];
static int s_rp_have, s_was_replay;
static uint32_t s_rp_rec, s_flick_rec, s_se_rec;
#define A_REC_PLAY D2S_VA(0x5CD558u)
/* each slot's event: a seed for its lightning or sparks and where its
 * fighter was (bone 0 x, z) when it began; set by the detector, recorded */
static uint16_t s_seed[2];
static float s_bx[2], s_bz[2];
static int s_fogged;                 /* the fog flash is applied */
/* the occluder fades */
static struct { int16_t occ; float a, min; int8_t area; uint8_t always; } s_fade[N_FADES];
/* the rotating parts, rings, animated objects */
static float s_rot, s_rot_spd;       /* 0xE4551C, 0xE45520 */
static float s_e524, s_e528;
static float s_ring[6];              /* 0xE4552C..0xE45540 */
/* the orbiters (0x50 bytes as DOA2U's) */
typedef struct { float p[4], q[4]; int32_t on, link; float rx, ry, a, da, b, db, c, dc, charge, base; } Orb;
static Orb s_oa[8], s_ob[8];         /* 0xE45200, 0xE44EB0 */
static float s_damped[256];          /* Cyclotron_BuildDampedTable 0x2392A0 */
/* the arc bolts (0x8C bytes, pool 0xE42BB0) */
typedef struct { float p0[4], c0a[4], c0b[4], p1[4], c1a[4], c1b[4]; int32_t on; float t; int32_t tag; float alpha; int32_t var[4]; } Bolt;
#define N_BOLTS 64
#define N_BOLT_TAB 216
static Bolt s_bolt[N_BOLTS];
static int16_t s_bolt_tab[N_BOLT_TAB];   /* 0xE45788: by (set, orbiter, template point) */
/* the lightning (16 x 0x9C dwords) and the sparks (20 x 0x22 dwords),
 * raw as DOA2U's: the strips read past an arc's points into its angles */
#define LT_N 16
#define LT_DW 0x9Cu
#define SP_N 20
#define SP_DW 0x22u
static union { float f[LT_N * LT_DW]; uint32_t u[LT_N * LT_DW]; } s_lt;
static union { float f[SP_N * SP_DW]; uint32_t u[SP_N * SP_DW]; } s_sp;
static float s_sp_base[5][4];        /* 0xE45488 */
/* what the arcs were last built from (slot's seed, start, wall), the
 * lightning's angles at its build and its steps since */
typedef struct { int on; uint16_t seed; float bx, bz; uint32_t wall; } BuildId;
static BuildId s_lt_id, s_sp_id;
static uint32_t s_lt_a0[LT_N][2];
static uint32_t s_lt_steps;
/* the gate shimmer */
static D2SFxShimmer s_sh;
static D2SFxShimmerItem s_sh_item;
static int s_sh_ok = -1;
/* guest memory for the immediate draws */
static uint32_t s_g;
#define G_MAT   0x000u   /* the world for SetTransform */
#define G_SURF  0x040u
#define G_QUAD  0x080u   /* a flash's or a spark's 4 vertices */
#define G_STRIP 0x100u   /* a lightning strip (up to 0x80 vertices of 0x18) */
#define G_SIZE  0xD00u

/* ── small helpers ────────────────────────────────────────────────────── */
static float rnd(void) { return (float)(int)d2s_fx_rand() * 3.0517578e-05f; }   /* Random() / 32768 */
/* the arcs' builds draw from their slot's seed (the same LCG as Random), so
 * a replayed record builds them again as the fight did */
static uint32_t s_lrng;
static unsigned lrand(void) { s_lrng = s_lrng * 0x343FDu + 0x269EC3u; return (s_lrng >> 16) & 0x7FFFu; }
static float lrnd(void) { return (float)(int)lrand() * 3.0517578e-05f; }
static float fmod_turn(float a)       /* fmod(a, 2 pi), + 2 pi when negative (DOA2U's pattern) */
{
    float r = (float)fmod((double)a, 6.2831854820251465);
    return r < 0.0f ? r + 6.2831855f : r;
}
static float dot3(const float *a, const float *b) { return a[0] * b[0] + a[1] * b[1] + a[2] * b[2]; }
static void cross3(const float *a, const float *b, float *o)   /* CrossProduct 0x283AC0 */
{
    float t[3];
    t[0] = a[1] * b[2] - a[2] * b[1];
    t[1] = a[2] * b[0] - a[0] * b[2];
    t[2] = a[0] * b[1] - a[1] * b[0];
    o[0] = t[0]; o[1] = t[1]; o[2] = t[2];
}
static void norm3(float *v)           /* Normalize 0x283840 */
{
    float l = sqrtf(dot3(v, v));
    if (l > 0.0f) { v[0] /= l; v[1] /= l; v[2] /= l; }
}
static void setlen3(float *v, float l) { norm3(v); v[0] *= l; v[1] *= l; v[2] *= l; }   /* SetVectorLength 0x283B80 */
/* the work matrix's radian rotations (0x285330 X, 0x285450 Y, 0x285570 Z) */
static void w_rot_rad(int i, int j, float r)
{
    float s = sinf(r), c = cosf(r);
    int k;
    for (k = 0; k < 4; k++) {
        float ri = d2s_w.m[i * 4 + k], rj = d2s_w.m[j * 4 + k];
        d2s_w.m[i * 4 + k] = c * ri + s * rj;
        d2s_w.m[j * 4 + k] = c * rj - s * ri;
    }
}
static void rx(float r) { w_rot_rad(1, 2, r); }
static void ry(float r) { w_rot_rad(2, 0, r); }
static void rz(float r) { w_rot_rad(0, 1, r); }
static void at_stage(void) { d2s_w = s_stage; }
static void w_point(const float *v, float *o) { d2s_to_world(&d2s_w, v, o); o[3] = 1.0f; }   /* TransformPoint 0x2842C0 */
static void w_dir(const float *v, float *o)   /* 0x284370 / TransformDir4: w 0 */
{
    int k;
    for (k = 0; k < 3; k++) o[k] = v[0] * d2s_w.m[k] + v[1] * d2s_w.m[4 + k] + v[2] * d2s_w.m[8 + k];
    o[3] = 0.0f;
}
static void opq(uint32_t id) { d2s_draw_opaque(id); }
/* the UV scrolls' direction: back when the replay plays backwards (0x8A7ED4) */
static float uv_dir(void) { return s_step < 0.0f ? -1.0f : 1.0f; }
/* DrawObjectIfVisible: the frame's last list (DOA3 culls it) */
static void fx(uint32_t id, float a) { d2s_draw_alpha(id, a < 1.0f ? a : 1.0f); }
/* DrawObjectEx(.., a < 1 ? 0x400 : 0x700, min(a, 1)): there and then unless
 * faded; fx7 0x700 always. All of them went to the last list until
 * 2026-12-23, after the fighters' hair, whose outline was left in them */
static void fx7(uint32_t id, float a) { d2s_draw_ex(id, 0x700, a); }
static void fxo(uint32_t id, float a) { d2s_draw_ex(id, a < 1.0f ? 0x400u : 0x700u, a); }
static float fade(int i) { return s_reel ? 1.0f : s_fade[i].a; }
static void bone4(int f, int b, float *o) { d2s_bone_pos(f, b, o); o[3] = 1.0f; }
static float player_x(int f) { return MEMF(D2S_PLAYERS + (uint32_t)f * 0x68u + 4u); }
static float player_z(int f) { return MEMF(D2S_PLAYERS + (uint32_t)f * 0x68u + 0xCu); }
/* FixedAtan2 (y, x): a 16-bit angle */
static int32_t fixed_atan2(float y, float x)
{
    if (x == 0.0f && y == 0.0f) return 0;
    return (int32_t)(atan2((double)y, (double)x) * 10430.378);
}
/* 0x2839F0: a direction's pitch and yaw */
static void dir_angles(const float *d, int32_t *pitch, int32_t *yaw)
{
    float s = d[0] * d[0] + d[2] * d[2];
    if (s <= 1e-15f) { *pitch = d[1] <= 0.0f ? 0x4000 : -0x4000; *yaw = 0; return; }
    *pitch = fixed_atan2(0.0f - d[1], sqrtf(s));
    *yaw = fixed_atan2(d[0], d[2]);
}
/* the offset turned to follow d (identity, RotY(yaw), RotX(pitch), TransformDir4) */
static void turn_offset(const float *d, const float *off, float *o)
{
    int32_t p, y;
    dir_angles(d, &p, &y);
    memset(&d2s_w, 0, sizeof d2s_w);
    d2s_w.m[0] = d2s_w.m[5] = d2s_w.m[10] = d2s_w.m[15] = 1.0f;
    d2s_w_rot_y((uint32_t)y);
    d2s_w_rot_x((uint32_t)p);
    w_dir(off, o);
}
/* Catmull-Rom 0x2BFEE9 (out, p0, p1, p2, p3, t), 4 floats */
static void catmull(float *o, const float *p0, const float *p1, const float *p2, const float *p3, float t)
{
    float t2 = t * t, t3 = t2 * t;
    float a = 2.0f * t2 - t3 - t, b = 3.0f * t3 - 5.0f * t2 + 2.0f, c = 4.0f * t2 - 3.0f * t3 + t, d = t3 - t2;
    int k;
    for (k = 0; k < 4; k++) o[k] = 0.5f * (a * p0[k] + b * p1[k] + c * p2[k] + d * p3[k]);
}

/* ── the guest's D3D calls (DOA3's, as d2s.c / d2s_mirror.c) ─────────── */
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
static void g_world(void)
{
    memcpy((void *)XBOX_PTR(s_g + G_MAT), (const void *)XBOX_PTR(A_WORLD_MATRIX), 64);
    PUSH32(esp, s_g + G_MAT); PUSH32(esp, 6); PUSH32(esp, 0); sub_001DC3F0();   /* SetTransform(WORLD) */
}
/* DrawVerticesUP (stdcall): Xbox primitives 5 TRIANGLELIST, 6 TRIANGLESTRIP, 8 QUADLIST */
static void g_draw_up(uint32_t prim, uint32_t n, uint32_t data, uint32_t stride)
{
    PUSH32(esp, stride); PUSH32(esp, data); PUSH32(esp, n); PUSH32(esp, prim); PUSH32(esp, 0); sub_001DF490();
}
static uint32_t grey(float k)   /* __ftol2(k * 255) & 0xFF, as 0x00GGGGGG */
{
    uint32_t v = (uint32_t)(int64_t)(k * 255.0f) & 0xFFu;
    return (v << 16) | (v << 8) | v;
}
/* the states the immediate draws change, put back after them */
static struct { uint32_t zen, sten, zw, cull, blend, atest, tf, fog, light, tci0, tcc0, au, av, mag, mn, mip; } s_sv;
static void save_states(void)
{
    s_sv.zen = MEM32(RS_ZENABLE); s_sv.sten = MEM32(RS_STENCIL_ON); s_sv.zw = MEM32(RS_ZWRITE);
    s_sv.cull = MEM32(RS_CULL); s_sv.blend = MEM32(RS_BLEND_ON); s_sv.atest = MEM32(RS_ATEST_ON);
    s_sv.tf = MEM32(RS_TFACTOR); s_sv.fog = MEM32(RS_FOG); s_sv.light = MEM32(RS_LIGHTING);
    s_sv.tci0 = MEM32(RS_TCI0); s_sv.tcc0 = MEM32(RS_TCC0);
    s_sv.au = MEM32(TSS(0, TSS_ADDRU)); s_sv.av = MEM32(TSS(0, TSS_ADDRV));
    s_sv.mag = MEM32(TSS(0, TSS_MAG)); s_sv.mn = MEM32(TSS(0, TSS_MIN)); s_sv.mip = MEM32(TSS(0, TSS_MIP));
}
/* Cyclotron_RestoreLightningStates 0x23A320 (+ RestoreDefaultTextureStageStates),
 * and what the flashes leave changed */
static void restore_states(void)
{
    int st;
    g_zenable(s_sv.zen);
    g_stencil(s_sv.sten);
    g_rs(0x4035C, RS_ZWRITE, s_sv.zw);
    g_cull(s_sv.cull);
    g_rs(0x40304, RS_BLEND_ON, s_sv.blend);
    g_rs(0x40300, RS_ATEST_ON, s_sv.atest);
    g_tfactor(s_sv.tf);
    MEM32(RS_FOG) = s_sv.fog; MEM32(RS_LIGHTING) = s_sv.light; MEM32(A_DIRTY) |= 0x3200u;
    g_tci(0, s_sv.tci0);
    MEM32(A_DIRTY) |= 0x400u; MEM32(RS_TCC0) = s_sv.tcc0;
    for (st = 0; st < 4; st++) g_texture((uint32_t)st, 0);
    MEM32(A_DIRTY) |= 0xC01u | 0x800u;
    for (st = 0; st < 4; st++) { MEM32(TSS(st, TSS_COP)) = 1; MEM32(TSS(st, TSS_AOP)) = 1; }
    MEM32(TSS(0, TSS_ADDRU)) = s_sv.au; MEM32(TSS(0, TSS_ADDRV)) = s_sv.av;
    MEM32(TSS(0, TSS_MAG)) = s_sv.mag; MEM32(TSS(0, TSS_MIN)) = s_sv.mn; MEM32(TSS(0, TSS_MIP)) = s_sv.mip;
    d2s_set_blend(0x302, 0x303);
    g_commit();
}

/* ── the wall events ──────────────────────────────────────────────────── */
/* Cyclotron_DecodeEventState 0x237030 */
static void decode(const uint8_t *b)
{
    s_tim[0] = b[0];
    s_act[0] = (b[1] & 0x20u) >> 5; s_wall[0] = b[1] & 0x1Fu; s_who[0] = (b[1] & 0x40u) >> 6;
    s_tim[1] = b[2];
    s_act[1] = (b[3] & 0x20u) >> 5; s_wall[1] = b[3] & 0x1Fu; s_who[1] = (b[3] & 0x40u) >> 6;
    s_draw_ok = b[3] >> 7;
    s_e510 = (uint16_t)(b[4] | b[5] << 8);
    s_n = b[6];
}
/* the bytes UpdateAndDraw packs into ReplayData +0x44..+0x4A (before the
 * event SE and the live frame's decrement: s_n_pack) */
static void encode(uint8_t *b)
{
    b[0] = (uint8_t)s_tim[0];
    b[1] = (uint8_t)(((s_act[0] & 1u) << 5) | (s_wall[0] & 0x1Fu) | ((s_who[0] & 1u) << 6));
    b[2] = (uint8_t)s_tim[1];
    b[3] = (uint8_t)(((s_act[1] & 1u) << 5) | (s_wall[1] & 0x1Fu) | ((s_who[1] & 1u) << 6) | (s_draw_ok << 7));
    b[4] = (uint8_t)s_e510; b[5] = (uint8_t)(s_e510 >> 8);
    b[6] = (uint8_t)s_n_pack;
}
/* The KO replay (STAGE_IMPORT_GUIDE rule 10). DOA2U records only the event
 * state above; in its replay Cyclotron_ApplyReplayOrNetState 0x23A930
 * decodes the played record (DAT_008a7edc +0x44) and the detector does not
 * run (0xE45518 = 1), so the effects follow the records. The rest of the
 * stage (orbiters, rings, rotations, elevators, UV scrolls) runs on its
 * time step (GetStageTimeStep, the UV scrolls reversed with the replay,
 * 0x8A7ED4), as here. What DOA2U holds across frames beside the record is
 * kept with it here, so a record shows the fight's frame even after a seek,
 * a rewind or for an event that began before the replay's first record:
 * the event clocks 0xE45184 / 0xE45480 / 0xE42B78 (they hold their last
 * value), the lightning's steps, and each slot's seed and start, from which
 * the lightning and the sparks are built again (DOA2U builds them from
 * Random and the fighter's bone 0 at the event's first frame).
 * The save runs after cy_draw but before cy_late (DOA3's flush hooks), so a
 * record has the clocks 0xE45480 / 0xE42B78 and the steps as cy_late finds
 * them in that frame: what it needs to go on as the fight did.
 * Bytes: 0-6 DOA2U's pack, 7 0xE45184, 8 0xE45480, 9 0xE42B78, 10 the
 * lightning's steps, 11 1 = written, 12-15 the slots' seeds, 16-23 slot 0's
 * start (x, z), 24-31 slot 1's. */
static void encode_rec(uint8_t *b)
{
    uint32_t st = s_lt_steps > 0xFFu ? 0xFFu : s_lt_steps;
    memset(b, 0, D2S_REPLAY_BYTES);
    encode(b);
    b[7] = (uint8_t)(s_e184 > 0xFFu ? 0xFFu : s_e184);
    b[8] = (uint8_t)(s_e480 > 0xFFu ? 0xFFu : s_e480);
    b[9] = (uint8_t)(s_e2b78 > 0xFFu ? 0xFFu : s_e2b78);
    b[10] = (uint8_t)st;
    b[11] = 1;
    b[12] = (uint8_t)s_seed[0]; b[13] = (uint8_t)(s_seed[0] >> 8);
    b[14] = (uint8_t)s_seed[1]; b[15] = (uint8_t)(s_seed[1] >> 8);
    memcpy(b + 16, &s_bx[0], 4); memcpy(b + 20, &s_bz[0], 4);
    memcpy(b + 24, &s_bx[1], 4); memcpy(b + 28, &s_bz[1], 4);
}
static void decode_rec(const uint8_t *b)
{
    decode(b);   /* Cyclotron_DecodeEventState */
    s_e184 = b[7]; s_e480 = b[8]; s_e2b78 = b[9];
    s_lt_steps = b[10];
    s_seed[0] = (uint16_t)(b[12] | b[13] << 8);
    s_seed[1] = (uint16_t)(b[14] | b[15] << 8);
    memcpy(&s_bx[0], b + 16, 4); memcpy(&s_bz[0], b + 20, 4);
    memcpy(&s_bx[1], b + 24, 4); memcpy(&s_bz[1], b + 28, 4);
}
void cy_replay(uint8_t *bytes, int play)
{
    if (!s_ready) return;
    if (!play) { encode_rec(bytes); return; }
    if (!bytes[11]) return;   /* a record written before the stage was ready */
    memcpy(s_rp, bytes, sizeof s_rp);
    s_rp_have = 1;
    s_rp_rec = MEM32(A_REC_PLAY);   /* the sparks' flicker goes with the records */
}

/* the case table 0x23759C: the |x| refinement around the corners */
static uint32_t refine(uint32_t w, float x)
{
    float ax = fabsf(x);
    switch (w) {
    case 6:    if (ax > 6.0f) w = 7; break;
    case 0xC:  if (ax > 6.0f) w = 0xB; break;
    case 0x15: if (ax > 6.0f) w = 0x16; break;
    case 0x1B: if (ax > 6.0f) w = 0x1A; break;
    }
    switch (w) {
    case 0:    if (ax > 2.11f) w = 0x1D; break;
    case 3:    if (ax > 2.11f) w = 4; break;
    case 4:    if (ax <= 2.11f) w = 3; break;
    case 0xE:  if (ax <= 2.11f) w = 0xF; break;
    case 0xF:  if (ax > 2.11f) w = 0xE; break;
    case 0x12: if (ax > 2.11f) w = 0x13; break;
    case 0x13: if (ax <= 2.11f) w = 0x12; break;
    case 0x1D: if (ax <= 2.11f) w = 0; break;
    }
    return w;
}
/* Cyclotron_DetectWallEvents 0x2370D0. A fighter over the wall (DOA3's
 * WallSplatState +0x40 == 4) or slammed into it (GroundSlamType +0x62 ==
 * 2), polled each frame as DOA2U polls its fighter's states. */
static void detect(int replaying)
{
    int f;
    uint32_t i;
    if (s_frozen) return;
    if (!replaying) {
        if (s_act[0] && ++s_tim[0] > 0xFFu) s_act[0] = 0;
        if (s_act[1] && ++s_tim[1] > 0xFFu) s_act[1] = 0;
        for (f = 0; f < 2 && d2s_live_fight(); f++) {
            uint32_t p = D2S_PLAYERS + (uint32_t)f * 0x68u, w = 0, slot, best_t = 0;
            float b[4], best = 10000.0f;
            if (!(MEM8(p + 0x40u) == 4 || MEM8(p + 0x62u) == 2)) continue;
            bone4(f, 0, b);
            for (i = 0; i < N_WALLPTS; i++) {
                const float *q = xp(X_WALLPTS + i * 16u);
                float dx = b[0] - q[0], dz = b[2] - q[2], d = dx * dx + dz * dz;
                if (d < best) { w = i; best = d; }
            }
            w = refine(w, player_x(f));
            slot = 0;
            for (i = 0; i < 2; i++) {   /* the first free slot, else the oldest */
                if (!s_act[i]) { slot = i; break; }
                if (best_t <= s_tim[i]) { best_t = s_tim[i]; slot = i; }
            }
            s_act[slot] = 1; s_wall[slot] = w; s_tim[slot] = 0; s_who[slot] = (uint32_t)f;
            /* the replay's: the seed its lightning or sparks are built from,
             * and where the fighter is (the arcs' far end, DOA2U's bone 0
             * at their build in the extra effect, the same frame) */
            s_seed[slot] = (uint16_t)((d2s_fx_rand() << 1) ^ d2s_fx_rand());
            s_bx[slot] = b[0]; s_bz[slot] = b[2];
        }
    }
    /* a new event: its sound group and where (not played backwards, 0x8A7ED4;
     * in a replay once a record, which the slowed replay plays twice. The
     * core keeps stage SEs off in replays; DOA2U plays them, 0x23A580) */
    for (i = 0; i < 2 && !(replaying && (s_step < 0.0f || s_rp_rec == s_se_rec)); i++) {
        uint32_t w = s_wall[i];
        float *dst;
        if (!s_act[i] || s_tim[i] != 0) continue;
        if (w < 4) { s_group = 3; dst = s_pos3; }
        else if (w < 7) { s_group = 2; dst = s_pos2; }
        else if (w < 0xC) { s_group = 1; dst = s_pos1; }
        else if (w < 0xF) { s_group = 2; dst = s_pos2; }
        else if (w < 0x13) { s_group = 3; dst = s_pos3; }
        else if (w < 0x16 || w > 0x1A) { s_group = 2; dst = s_pos2; }
        else { s_group = 1; dst = s_pos1; }
        bone4((int)(s_who[i] & 1u), 0, dst);
    }
    s_se_rec = replaying ? s_rp_rec : 0;
    {
        int u = -1;
        if (s_act[0] == 1) u = s_act[1] == 1 ? (s_tim[1] <= s_tim[0]) : 0;
        else if (s_act[1] == 1) u = 1;
        s_n = u >= 0 && s_tim[u] < 0x82u ? 0x82u - s_tim[u] : 0;
    }
    if (!replaying) s_draw_ok = 1;   /* the transition jump (0xE454D8) never runs here */
}

/* Cyclotron_UpdateFogFlash 0x237750 (+ FogFlashDistance 0x2375C0); the
 * stage's fog back once the event is over */
static float fog_distance(void)
{
    float dx = d2s_target[0] - d2s_eye[0], dy = d2s_target[1] - d2s_eye[1], dz = d2s_target[2] - d2s_eye[2];
    float l = sqrtf(dx * dx + dy * dy + dz * dz), m, b, s, f0, f1;
    m = dx == 0.0f ? 0.0f : dz * (-1.0f / dx);
    b = d2s_target[2] - d2s_target[0] * m;
    s = d2s_eye[0] * m - d2s_eye[2] + b;
    f0 = player_x(0) * m - player_z(0) + b;
    f1 = player_x(1) * m - player_z(1) + b;
    if (f0 * s > 0.0f && f1 * s > 0.0f) return l;
    if (f0 * s < 0.0f && f1 * s > 0.0f) return fabsf(f0) / sqrtf(m * m + 1.0f) + l;
    return fabsf(f1) / sqrtf(m * m + 1.0f) + l;
}
static void fog_flash(void)
{
    const D2SStageTables *t;
    uint32_t f[8];
    if (s_n == 0) {
        if (s_fogged) { s_fogged = 0; t = d2s_tables(D2S_CYCLOTRON); if (t) d2s_apply_fog(t->fog); }
        return;
    }
    t = d2s_tables(D2S_CYCLOTRON);
    if (!t) return;
    memcpy(f, t->fog, sizeof f);
    {
        float base_r = d2s_u2f(t->fog[2]), base_g = d2s_u2f(t->fog[3]), base_b = d2s_u2f(t->fog[4]);
        float base_s = d2s_u2f(t->fog[5]), base_e = d2s_u2f(t->fog[6]), d = fog_distance(), r, g, bl, st, en;
        if (s_n < 0x65u) {
            float tt = (float)s_n * d * 0.01f, a = tt + 30.0f, e = tt + 80.0f;
            float k = (float)((int)s_n - 100) * -0.01f;
            k = k * k;   /* _CIpow(k, 2) */
            r = k * base_r; g = k * base_g; bl = k * base_b;
            st = (base_s - a) * k + a;
            en = (base_e - e) * k + e;
        } else {
            st = d + 30.0f; en = d + 80.0f; r = g = bl = 0.0f;
        }
        f[0] = 3;
        f[2] = d2s_f2u(r); f[3] = d2s_f2u(g); f[4] = d2s_f2u(bl); f[5] = d2s_f2u(st); f[6] = d2s_f2u(en);
    }
    d2s_fog_override(f);   /* SetStageFog (0xBD830) would put the table's back */
    s_fogged = 1;
}

/* Cyclotron_PlayEventSE 0x23A580 */
static void event_se(void)
{
    if (s_paused) return;
    if (s_group == 1) d2s_se_trigger(0x1CE, s_pos1);
    else if (s_group == 2) d2s_se_trigger(0x1CF, s_pos2);
    else if (s_group == 3) { d2s_se_trigger(0x1D0, s_pos3); d2s_se_trigger(0x1D1, NULL); }
    s_group = 0;
}

/* ── the occluder fades: Cyclotron_UpdateOccluderFades 0x23A9A0 ──────── */
/* Cyclotron_NearestFighterBone 0x2378B0: of bones 0, 7, 0xD, 6, 0xC, 4,
 * 0xA, the nearest the eye */
static int nearest_bone(int f)
{
    static const int k_b[6] = { 0, 7, 0xD, 6, 0xC, 4 };
    float p[4], d, best = 1e7f;
    int i, r = 0;
    for (i = 0; i < 6; i++) {
        bone4(f, k_b[i], p);
        d = (d2s_eye[2] - p[2]) * (d2s_eye[2] - p[2]) + (d2s_eye[1] - p[1]) * (d2s_eye[1] - p[1]) + (d2s_eye[0] - p[0]) * (d2s_eye[0] - p[0]);
        if (d < best) { best = d; r = i; }
    }
    bone4(f, 0xA, p);
    d = (d2s_eye[2] - p[2]) * (d2s_eye[2] - p[2]) + (d2s_eye[1] - p[1]) * (d2s_eye[1] - p[1]) + (d2s_eye[0] - p[0]) * (d2s_eye[0] - p[0]);
    return d < best ? 0xA : k_b[r];
}
static void fades_update(void)
{
    uint32_t sec = d2s_fx_dat_section(1), nocc;
    float step = d2s_camera_cut() ? 1.0f : 0.1f, fp[2][3], b[4];
    int use[2], f, i;
    if (!sec || memcmp((const void *)XBOX_PTR(sec), "PVX", 3)) return;
    nocc = MEM32(sec + 0x10u);
    for (f = 0; f < 2; f++) {
        use[f] = 0;
        fp[f][0] = 0.0f; fp[f][1] = 1.0f; fp[f][2] = 0.0f;
        if (!d2s_fighter_shown(f)) continue;
        bone4(f, nearest_bone(f), b);
        memcpy(fp[f], b, 12);
        /* a fighter outside the ground (floor over 14: past the walls) is left out */
        use[f] = doa2u_stage_floor_type(D2S_CYCLOTRON, 0, b[0], b[2]) <= 14;
    }
    for (i = 0; i < N_FADES; i++) {
        float a;
        if (s_fade[i].always == 1) { s_fade[i].a = 1.0f; continue; }
        if (!(s_fade[i].area < 0 || s_fade[i].area == 0) || s_fade[i].occ < 0 || (uint32_t)s_fade[i].occ >= nocc) { s_fade[i].a = 1.0f; continue; }
        a = s_fade[i].a + (d2s_occluder_clear(sec + MEM32(sec + 0x14u + (uint32_t)s_fade[i].occ * 4u), &s_stage, fp, use) ? step : -step);
        s_fade[i].a = a > 1.0f ? 1.0f : (s_fade[i].min <= a ? a : s_fade[i].min);
    }
}

/* ── the scenery ──────────────────────────────────────────────────────── */
/* Cyclotron_DrawBarrierFrames 0x237B10 */
static void barrier_frames(void)
{
    float a;
    at_stage(); a = fade(0); fxo(0x61, a); if (a >= 1.0f) opq(0x62);
    at_stage(); d2s_w_rot_y(0x8000); a = fade(1); fxo(0x61, a); if (a >= 1.0f) opq(0x62);
    at_stage(); d2s_w_scale3(-1.0f, 1.0f, 1.0f); a = fade(4); fxo(0x63, a); fxo(0x65, a);
    at_stage(); d2s_w_scale3(-1.0f, 1.0f, -1.0f); a = fade(5); fxo(0x63, a); fxo(0x65, a);
    at_stage(); d2s_w_scale3(1.0f, 1.0f, -1.0f); a = fade(6); fxo(0x63, a); fxo(0x65, a);
    at_stage(); a = fade(7); fxo(0x51, a); fxo(0x63, a); fxo(0x65, a);
}
/* Cyclotron_DrawRotatingParts 0x237F30 */
static void rotating_parts(void)
{
    static const float k_at[4][3] = { { -36.04f, 10.33f, 2.57f }, { -65.0f, -8.0f, -10.0f }, { 41.99f, 2.4f, 7.14f }, { 61.81f, -4.99f, 5.77f } };
    int i;
    if (!s_frozen) s_rot = fmod_turn(s_rot + s_step * s_rot_spd);
    at_stage(); d2s_w_translate(0.0f, 2.4f, 0.0f); rz(s_rot); fxo(0x2D, fade(0));
    at_stage(); d2s_w_translate(0.0f, 2.4f, 0.0f); d2s_w_rot_y(0x8000); rz(s_rot); fxo(0x2D, fade(1));
    at_stage(); d2s_w_translate(0.0f, -1.15f, 0.0f); rz(s_rot * 2.0f); opq(0x3A);
    for (i = 0; i < 4; i++) {
        at_stage(); d2s_w_translate(k_at[i][0], k_at[i][1], k_at[i][2]);
        rz(i < 3 ? s_rot * 2.0f : 0.0f - s_rot);
        opq(0x52u + (uint32_t)i);
    }
}

/* ── the orbiters ─────────────────────────────────────────────────────── */
/* Cyclotron_InitOrbiterEntry 0x239320 */
static void orb_init(Orb *e, uint32_t src)
{
    const float *s = xp(src);
    memcpy(e->p, s, 16);
    memcpy(e->q, s, 16); e->q[1] -= 1.0f;
    e->on = 1;
    e->link = xi(src + 0x10u); e->rx = s[5]; e->ry = s[6];
    e->a = rnd() * 6.2831855f; e->da = rnd() * xf(X_ORB_K + 0x18u) + xf(X_ORB_K + 0x14u);
    e->b = rnd() * 6.2831855f; e->db = rnd() * xf(X_ORB_K + 0x20u) + xf(X_ORB_K + 0x1Cu);
    e->c = rnd() * 6.2831855f; e->dc = rnd() * xf(X_ORB_K + 0x28u) + xf(X_ORB_K + 0x24u);
    e->charge = 0.0f; e->base = 1.0f;
}
static void orbs_init(Orb *set, uint32_t src)
{
    int i;
    for (i = 0; i < 4; i++) orb_init(&set[i], src + (uint32_t)i * 0x1Cu);
    for (i = 4; i < 8; i++) set[i].on = 0;
}
/* Cyclotron_OrbiterMatrix 0x23ADA0: at the orbiter, its y axis from where
 * it is pushed to (+0x10) to where it is, then RotY(ry), RotX(rx) */
static void orb_matrix(const Orb *e)
{
    float v[3], u[3], w[3], x[3] = { 1.0f, 0.0f, 0.0f };
    int k;
    d2s_w = d2s_world;
    d2s_w_translate(e->p[0], e->p[1], e->p[2]);
    for (k = 0; k < 3; k++) v[k] = e->p[k] - e->q[k];
    norm3(v);
    cross3(x, v, u); norm3(u);
    cross3(v, u, w); norm3(w);
    for (k = 0; k < 3; k++) { d2s_w.m[k] = w[k]; d2s_w.m[4 + k] = v[k]; d2s_w.m[8 + k] = u[k]; }
    ry(e->ry);
    rx(e->rx);
}
/* Cyclotron_StepOrbiter 0x23AED0: charged near a fighter, spun */
static void orb_step(Orb *e)
{
    float b0[4], b1[4], d0, d1, as = fabsf(s_step);
    bone4(0, 0, b0); bone4(1, 0, b1);
    d0 = (e->p[2] - b0[2]) * (e->p[2] - b0[2]) + (e->p[0] - b0[0]) * (e->p[0] - b0[0]);
    d1 = (e->p[2] - b1[2]) * (e->p[2] - b1[2]) + (e->p[0] - b1[0]) * (e->p[0] - b1[0]);
    if (d1 <= d0) d0 = d1;
    if (xf(X_ORB_K) <= d0) e->charge -= as * xf(X_ORB_K + 8u);
    else e->charge += as * xf(X_ORB_K + 4u);
    e->charge = e->charge > xf(X_ORB_K + 0xCu) ? xf(X_ORB_K + 0xCu) : (e->charge < 0.0f ? 0.0f : e->charge);
    e->a = fmod_turn(e->a + s_step * e->da);
    e->b = fmod_turn(e->b + s_step * e->db);
    e->c = fmod_turn(e->c + s_step * e->dc);
}
/* Cyclotron_PushOrbitersByEvent 0x23B0B0: away from the event's wall point */
static void orb_push(Orb *e)
{
    float sum[3] = { 0.0f, 0.0f, 0.0f };
    int i;
    for (i = 0; i < 2; i++) {
        float p[3], d[3], d2, k;
        if (!s_act[i]) continue;
        memcpy(p, xp(X_WALLPTS + (s_wall[i] % N_WALLPTS) * 16u), 12);
        setlen3(p, 4.0f);
        d[0] = e->p[0] - p[0]; d[1] = 0.0f; d[2] = e->p[2] - p[2];
        d2 = dot3(d, d);
        norm3(d);
        k = s_damped[s_tim[i] & 0xFFu] / d2;
        sum[0] += d[0] * k; sum[1] += d[1] * k; sum[2] += d[2] * k;
    }
    e->q[0] = e->p[0] + sum[0];
    e->q[1] = e->p[1] + sum[1] - 1.0f;
    e->q[2] = e->p[2] + sum[2];
}
/* Cyclotron_UpdateDrawOrbitersA 0x23E560 */
static void orbiters_a(void)
{
    float a = fade(2);
    int i;
    if (!s_frozen) for (i = 0; i < 8; i++) if (s_oa[i].on) { orb_push(&s_oa[i]); orb_step(&s_oa[i]); }
    at_stage(); fxo(0x56, a); fxo(0x26, a);
    for (i = 0; i < 8; i++) {
        const Orb *e = &s_oa[i];
        D2SMat m;
        if (!e->on) continue;
        orb_matrix(e); m = d2s_w;
        ry(e->c); fxo(0x59, a); fx(0x5C, a);
        d2s_set_blend(0x302, 1);
        if (!s_frozen) d2s_fx_uv_scroll(d2s_obj_at(6), uv_dir() * -0.01f, uv_dir() * 0.01f);
        d2s_w = m; d2s_w_rot_y(d2s_yaw); fx(6, a); fx(5, a * 0.8f);
        d2s_set_blend(0x302, 0x303);
        d2s_w = m; ry(e->c); fxo(0x59, a); fx(0x5B, a); fxo(0x5A, a);
        d2s_w = m; ry(e->a); fxo(0x5F, a);
        d2s_w = m; ry(e->b); fxo(0x5D, a);
    }
}
/* Cyclotron_UpdateDrawOrbitersB 0x23B220 */
static void orbiters_b(void)
{
    float a = fade(3);
    int i;
    if (!s_frozen) for (i = 0; i < 8; i++) if (s_ob[i].on) orb_step(&s_ob[i]);
    for (i = 0; i < 8; i++) {
        const Orb *e = &s_ob[i];
        D2SMat m;
        if (!e->on) continue;
        orb_matrix(e); m = d2s_w;
        ry(e->c); fxo(0x59, a); fx(0x5C, a);
        d2s_set_blend(0x302, 1);
        if (!s_frozen) {
            d2s_fx_uv_scroll(d2s_obj_at(0xE), uv_dir() * -0.002f, uv_dir() * 0.005f);
            d2s_fx_uv_scroll(d2s_obj_at(0xD), uv_dir() * -0.003f, uv_dir() * -0.0005f);
            d2s_fx_uv_scroll(d2s_obj_at(0xC), uv_dir() * -0.007f, uv_dir() * 0.001f);
        }
        d2s_w = m; d2s_w_rot_y(i < 2 ? 0x4000u - d2s_pitch : d2s_pitch + 0xC000u);
        fx(0xE, a); fx(0xC, a); fx(0xD, a);
        d2s_set_blend(0x302, 0x303);
        d2s_w = m; ry(e->c); fxo(0x59, a); fx(0x5B, a); fxo(0x5A, a);
        d2s_w = m; ry(e->a); fxo(0x5F, a);
    }
    at_stage(); fxo(0x5E, a);
}

/* ── the arc bolts between the orbiters ───────────────────────────────── */
static int bolt_index(int set, int i, int k) { return k + (set ? i + 8 : i) * 9; }
/* Cyclotron_AllocBolt 0x23A040 */
static int bolt_alloc(int idx, int tag)
{
    int b, k;
    for (b = 0; b < N_BOLTS; b++) {
        Bolt *q = &s_bolt[b];
        if (q->on) continue;
        s_bolt_tab[idx] = (int16_t)b;
        memset(q->c0a, 0, 16); memset(q->c0b, 0, 16); memset(q->c1a, 0, 16); memset(q->c1b, 0, 16);
        q->on = 1; q->t = 0.0f; q->tag = tag;
        for (k = 0; k < 4; k++) q->var[k] = (int32_t)(d2s_fx_rand() & 3u);
        return b;
    }
    return -1;
}
static void jitter(float *o, const float *dir)
{
    int k;
    for (k = 0; k < 3; k++) o[k] = (rnd() * xf(0x78A3FCu) + xf(0x78A3F8u)) * dir[k];
    o[3] = 0.0f;
}
/* Cyclotron_BuildArcBolt 0x23B7F0: for each of the 9 template points of P,
 * the point of Q a bolt goes to (facing, nearest, most charged), and the
 * bolt kept, eased there and its bends re-jittered each period */
static void bolt_build(int set, int i, int tag, const Orb *P, const Orb *Q, float alpha)
{
    float pa[9][4], da[9][4], pb[9][4], db[9][4];
    int k, j;
    orb_matrix(P); ry(P->c);
    for (k = 0; k < 9; k++) { w_point(xp(X_ARC_TPL + (uint32_t)k * 0x20u), pa[k]); w_dir(xp(X_ARC_TPL + (uint32_t)k * 0x20u + 0x10u), da[k]); }
    orb_matrix(Q); ry(0.0f - Q->c);
    for (k = 0; k < 9; k++) { w_point(xp(X_ARC_TPL + (uint32_t)k * 0x20u), pb[k]); w_dir(xp(X_ARC_TPL + (uint32_t)k * 0x20u + 0x10u), db[k]); }
    for (k = 0; k < 9; k++) {
        float best = -1000.0f;
        int jb = 0, idx = bolt_index(set, i, k), b;
        for (j = 0; j < 9; j++) {
            float d[3];
            d[0] = pb[j][0] - pa[k][0]; d[1] = pb[j][1] - pa[k][1]; d[2] = pb[j][2] - pa[k][2];
            if (dot3(d, da[k]) > 0.0f && dot3(d, db[j]) < 0.0f) {
                float s = dot3(da[k], db[j]) * (xf(X_ARC_MIN + 4u) * Q->charge + Q->base) * (xf(X_ARC_MIN + 4u) * P->charge + P->base) * -1.0f / dot3(d, d);
                if (best < s) { best = s; jb = j; }
            }
        }
        b = s_bolt_tab[idx];
        if (best <= xf(X_ARC_MIN)) {
            if (b >= 0 && s_bolt[b].tag == tag) { s_bolt[b].on = 0; s_bolt_tab[idx] = -1; }
            continue;
        }
        if (b < 0) {
            b = bolt_alloc(idx, tag);
            if (b < 0) continue;
            memcpy(s_bolt[b].p0, pa[k], 16);
            memcpy(s_bolt[b].p1, pb[jb], 16);
        }
        {
            Bolt *q = &s_bolt[b];
            float w, iw, per = xf(X_BOLT_T);
            if (q->tag != tag) continue;
            w = xf(0x78A404u) * fabsf(s_step) + xf(0x78A400u);
            w = w > 1.0f ? 1.0f : (w < 0.0f ? 0.0f : w);
            iw = 1.0f - w;
            for (j = 0; j < 3; j++) { q->p0[j] = pa[k][j] * iw + q->p0[j] * w; q->p1[j] = q->p1[j] * w + pb[jb][j] * iw; }
            q->t += s_step;
            if (!(q->t < per)) {
                memcpy(q->c0a, q->c0b, 16); jitter(q->c0b, da[k]);
                memcpy(q->c1a, q->c1b, 16); jitter(q->c1b, db[jb]);
            } else if (q->t < 0.0f) {
                memcpy(q->c0b, q->c0a, 16); jitter(q->c0a, da[k]);
                memcpy(q->c1b, q->c1a, 16); jitter(q->c1a, db[jb]);
            }
            q->t = (float)fmod((double)q->t, (double)per);
            if (q->t < 0.0f) q->t += per;
            q->alpha = alpha;
            for (j = 0; j < 4; j++) q->var[j] = (int32_t)(d2s_fx_rand() & 3u);
        }
    }
}
/* Cyclotron_DrawBoltSegment 0x23B580: one segment object along a -> b,
 * faded near the eye */
static void bolt_segment(const float *a, const float *b, const Bolt *q, int *count)
{
    float v[3], ea[3], eb[3], d, s[3], r1[3], r2[3], f;
    int k;
    for (k = 0; k < 3; k++) { v[k] = d2s_target[k] - d2s_eye[k]; ea[k] = a[k] - d2s_eye[k]; eb[k] = b[k] - d2s_eye[k]; }
    if (dot3(v, ea) < 0.0f && dot3(v, eb) < 0.0f) return;
    d = dot3(ea, ea); f = dot3(eb, eb); if (f <= d) d = f;
    f = xf(X_BOLT_T + 8u) <= d ? (xf(X_BOLT_T + 4u) <= d ? 1.0f : (d - xf(X_BOLT_T + 8u)) / (xf(X_BOLT_T + 4u) - xf(X_BOLT_T + 8u))) : 0.0f;
    if (!(0.0f < q->alpha * f)) return;
    for (k = 0; k < 3; k++) s[k] = b[k] - a[k];
    cross3(s, ea, r1); norm3(r1);
    cross3(s, r1, r2); norm3(r2);
    memset(&d2s_w, 0, sizeof d2s_w);
    for (k = 0; k < 3; k++) { d2s_w.m[k] = s[k]; d2s_w.m[4 + k] = r1[k]; d2s_w.m[8 + k] = r2[k]; d2s_w.m[12 + k] = a[k]; }
    d2s_w.m[15] = 1.0f;
    k = *count < 4 ? q->var[*count] & 3 : 0;
    (*count)++;
    fx((uint32_t)xi(X_BOLT_OBJ + (uint32_t)k * 4u), q->alpha * f);
}
/* Cyclotron_DrawArcBolts 0x23E8C0: each bolt a cubic Bezier from p0 to p1
 * (bends eased between their two jitters), 4 segments (0x2DE50) */
static void bolts_draw(void)
{
    float per = xf(X_BOLT_T), half = xf(0x78A3E8u);
    int b, k, i, count;
    d2s_set_blend(0x302, 1);
    for (b = 0; b < N_BOLTS; b++) {
        const Bolt *q = &s_bolt[b];
        float c0[3], c1[3], prev[3], cur[3];
        if (!q->on || !(0.0f < q->alpha)) continue;
        for (k = 0; k < 3; k++) {
            c0[k] = (q->c0b[k] * q->t + q->c0a[k] * (per - q->t)) * half + q->p0[k];
            c1[k] = (q->c1b[k] * q->t + q->c1a[k] * (per - q->t)) * half + q->p1[k];
        }
        count = 0;
        memcpy(prev, q->p0, 12);
        for (i = 1; i < 4; i++) {   /* FUN_0002DD90 at i / 4 */
            float t = (float)i / 4.0f, u = 1.0f - t;
            for (k = 0; k < 3; k++) cur[k] = u * u * u * q->p0[k] + 3.0f * t * u * u * c0[k] + 3.0f * t * t * u * c1[k] + t * t * t * q->p1[k];
            bolt_segment(prev, cur, q, &count);
            memcpy(prev, cur, 12);
        }
        bolt_segment(prev, q->p1, q, &count);
    }
    d2s_set_blend(0x302, 0x303);
}
/* Cyclotron_UpdateDrawOrbiterArcs 0x23EAA0 */
static void orbiter_arcs(void)
{
    if (!s_frozen) {
        float a = fade(2), sp[3], al;
        int i, j;
        for (i = 0; i < 8; i++) {
            if (!s_oa[i].on) continue;
            for (j = 0; j < 8; j++) {
                if (!(s_oa[j].on && s_oa[j].link == s_oa[i].link + 1)) continue;
                sp[0] = (s_oa[j].p[0] + s_oa[i].p[0]) * 0.5f;
                sp[1] = (s_oa[i].p[1] + s_oa[j].p[1]) * 0.5f + xf(0x78A414u);
                sp[2] = (s_oa[i].p[2] + s_oa[j].p[2]) * 0.5f;
                al = d2s_sphere_visible(sp, xf(0x78A410u)) ? a : 0.0f;
                bolt_build(0, i, j, &s_oa[i], &s_oa[j], al);
                bolt_build(0, j, i, &s_oa[j], &s_oa[i], al);
                break;
            }
        }
        a = fade(3);
        sp[0] = (s_ob[0].p[0] + s_ob[1].p[0]) * 0.5f; sp[1] = (s_ob[0].p[1] + s_ob[1].p[1]) * 0.5f;
        sp[2] = (s_ob[0].p[2] + s_ob[1].p[2]) * 0.5f + xf(0x78A40Cu);
        al = d2s_sphere_visible(sp, xf(0x78A408u)) ? a : 0.0f;
        bolt_build(1, 0, 1, &s_ob[0], &s_ob[1], al);
        bolt_build(1, 1, 0, &s_ob[1], &s_ob[0], al);
        sp[0] = (s_ob[2].p[0] + s_ob[3].p[0]) * 0.5f; sp[1] = (s_ob[2].p[1] + s_ob[3].p[1]) * 0.5f;
        sp[2] = (s_ob[2].p[2] + s_ob[3].p[2]) * 0.5f - xf(0x78A40Cu);
        al = d2s_sphere_visible(sp, xf(0x78A408u)) ? a : 0.0f;
        bolt_build(1, 2, 3, &s_ob[2], &s_ob[3], al);
        bolt_build(1, 3, 2, &s_ob[3], &s_ob[3], al);   /* DOA2U's: B3 to itself */
    }
    bolts_draw();
}

/* ── the animated objects: Cyclotron_DrawAnimatedObjects 0x238D80 ─────── */
static float anim_angle(uint32_t e)   /* fmod(T[k].angle * mult, period) */
{
    uint32_t base = X_ANIM + e * 0x40u;
    int32_t k = xi(base + 0x2Cu);
    if (k < 0 || k > 6) k = 0;
    return (float)fmod((double)(xf(X_ANIM_T + (uint32_t)k * 8u) * xf(base + 0x24u)), (double)xf(base + 0x28u));
}
static void animated(void)
{
    uint32_t e;
    int i;
    float t, inv, y, per;
    if (!s_frozen) {
        s_e524 = fmod_turn(s_e524 + s_step * xf(X_ANIM_SPD));
        s_e528 = fmod_turn(s_e528 + s_step * xf(X_ANIM_SPD + 4u));
        for (i = 0; i < 7; i++) {
            uint32_t a = X_ANIM_T + (uint32_t)i * 8u;
            xset(a, fmod_turn(xf(a) + s_step * xf(a + 4u)));
        }
    }
    for (e = 0; e < N_ANIM; e++) {
        uint32_t base = X_ANIM + e * 0x40u;
        const float *p = xp(base);
        float ang = anim_angle(e);
        int32_t axis = xi(base + 0x30u);
        d2s_w = d2s_world;
        d2s_w_translate(p[0], p[1], p[2]);
        rz(p[5]); ry(p[4]); rx(p[3]);
        if (axis == 0) rx(ang); else if (axis == 1) ry(ang); else if (axis == 2) rz(ang);
        d2s_w_scale3(p[6], p[7], p[8]);
        opq((uint32_t)xi(base + 0x34u));
    }
    /* the elevators (entries 28 and 30's clocks) */
    per = xf(X_ANIM + 28u * 0x40u + 0x28u);
    t = anim_angle(28); inv = 1.0f / per; y = inv * t * 3.9f;
    d2s_w = d2s_world; d2s_w_translate(-28.54f, y + 7.43f, -32.34f); rz(inv * t * t * 0.5f); opq(0x28);
    d2s_w = d2s_world; d2s_w_translate(-28.54f, y + 3.52f, -32.34f); opq(0x2A);
    d2s_w = d2s_world; d2s_w_translate(-43.67f, 11.33f - y, -32.34f); opq(0x2B);
    per = xf(X_ANIM + 30u * 0x40u + 0x28u);
    t = anim_angle(30); inv = 1.0f / per; y = inv * t * 3.9f;
    d2s_w = d2s_world; d2s_w_translate(34.42f, 7.3f - y, 33.37f); rz(per * 0.5f + inv * t * t * 0.5f);
    d2s_w_scale3(1.0f, 1.0f, -1.0f); opq(0x29);
    d2s_w = d2s_world; d2s_w_translate(34.42f, 11.21f - y, 33.37f); rz(3.1415927f); d2s_w_scale3(1.0f, 1.0f, -1.0f);
    for (i = 0; i < 4; i++) { if (i) d2s_w_translate(0.0f, -23.400002f, 0.0f); opq(0x2A); }
    d2s_w = d2s_world; d2s_w_translate(49.57f, y + 3.4f, 33.41f); rz(3.1415927f); d2s_w_scale3(1.0f, 1.0f, -1.0f);
    for (i = 0; i < 4; i++) { if (i) d2s_w_translate(0.0f, -23.400002f, 0.0f); opq(0x2B); }
}

/* ── the ring glows: Cyclotron_DrawRingGlows 0x239580 ─────────────────── */
static float ring_curve(float v)
{
    float rise = xf(0x78A104u), top = xf(0x78A3D8u), end = xf(0x78A3DCu), f;
    if (v < rise) { f = (rise - v) / rise; return 1.0f - f * f; }
    if (v < top) return 1.0f;
    if (v < end) { f = (end - v) / (end - top); return f * f; }
    return 0.0f;
}
static void ring_glows(void)
{
    static const uint8_t k_add[5][2] = { { 0x41, 0x42 }, { 0x44, 0x45 }, { 0x47, 0x48 }, { 0x4A, 0x4B }, { 0x4D, 0x4E } };
    float fe = s_n < 0x3Du ? 1.0f - (float)s_n * 0.016666668f : 0.0f, f4, f3, per = xf(0x78A3E0u), v;
    D2SMat m110, m90, md0;
    int side, i;
    if (!s_frozen) {
        for (i = 0; i < 5; i++) s_ring[i] = fmod_turn(s_ring[i] + s_step * xf(X_RING_SPD + (uint32_t)i * 4u));
        v = (float)fmod((double)(s_ring[5] + s_step), (double)per); s_ring[5] = v < 0.0f ? v + per : v;
        v = (float)fmod((double)(xf(0x78A3E4u) + s_step), (double)per); xset(0x78A3E4u, v < 0.0f ? v + per : v);
    }
    f4 = ring_curve(s_ring[5]) * fe;
    f3 = ring_curve(xf(0x78A3E4u)) * fe;
    for (side = 0; side < 2; side++) {
        float sg = side ? -1.0f : 1.0f;
        at_stage(); d2s_w_translate(0.0f, 1.2f, 0.0f); if (side) ry(3.1415927f); m110 = d2s_w;
        at_stage(); d2s_w_translate(0.0f, 2.4f, 0.0f); if (side) ry(3.1415927f); m90 = d2s_w;
        at_stage(); if (side) ry(3.1415927f); md0 = d2s_w;
        if (!side) { d2s_w = m110; rz(s_ring[0]); opq(0x40); }
        d2s_w = m90; rz(s_ring[1] * sg); opq(0x43);
        if (side) { d2s_w = m110; rz(s_ring[2] * sg); opq(0x46); }
        if (!(0.0f < fe)) continue;
        if (!side) { d2s_w = m110; rz(s_ring[2]); opq(0x46); }
        d2s_w = m110; rz(s_ring[3] * sg); opq(0x49);
        d2s_w = m110; rz(s_ring[4] * sg); opq(0x4C);
        d2s_set_blend(0x302, 1);
        for (i = 4; i >= 2; i--) { d2s_w = md0; rz(s_ring[i] * sg); fx7(k_add[i][0], f4); fx7(k_add[i][1], f3); }
        d2s_w = m90; d2s_w_translate(0.0f, -2.4f, 0.0f); rz(s_ring[1] * sg); fx7(k_add[1][0], f4); fx7(k_add[1][1], f3);
        if (!side) { d2s_w = m90; rz(s_ring[0]); fx7(k_add[0][0], f4); fx7(k_add[0][1], f3); }
        d2s_set_blend(0x302, 0x303);
    }
}

/* ── the spinners: Cyclotron_DrawSpinners 0x239E30 ───────────────────── */
static void spinners(void)
{
    float a, ang;
    if (!(s_n < 0x3Du)) return;
    a = 1.0f - (float)s_n * 0.016666668f;
    if (!s_frozen) xset(X_SPIN_A, fmod_turn(xf(X_SPIN_A) + s_step * xf(X_SPIN_DA)));
    ang = xf(X_SPIN_A) * 4.0f;
    d2s_w = d2s_world; rz(ang); fx7(0x57, a);
    d2s_w = d2s_world; ry(3.1415927f); rz(ang); fx7(0x57, a);
    if (!s_paused) d2s_fx_uv_scroll(d2s_obj_at(0x58), 0.0f, 0.001f);
    d2s_w = d2s_world; d2s_w_translate(0.0f, 1.0f, 0.0f); fx7(0x58, a);
    ry(3.1415927f); fx7(0x58, a);
}

/* ── the barriers and the force field: 0x2383E0 (+ 0x238220) ─────────── */
/* The gate veils' two alphas. Both return in XMM0, which Ghidra's
 * decompile drops for 0x238310 (it shows a "BarrierUnused" void function);
 * the disassembly of 0x2383E0 stores both and draws (rollback.492, the
 * user's correction):
 *   0x20 / 0x21, the gold aura and its smoke: fade * veil_alpha (0x238310);
 *   0x19, the sparks: fade;
 *   0x1A / 0x1B: fade * barrier_alpha (0x238220).
 * Both use t, a triangle on the eye's |z| (BakEyeVectorZ 0x8783E8): 0 at
 * 5.25, 1 at 6.25, 0 at 7.25, the camera nearly in a gate's plane, where
 * the flat veils are edge-on; and the view's angle out of the x-y plane,
 * asin(|view z|). barrier_alpha = t times 1 under 20 degrees, falling to 0
 * at 30 (side-on views in the band). veil_alpha = max(1 - t, ramp), the
 * ramp 0 under 20 degrees, rising to 1 at 30: the aura is full face-on and
 * out of the band, and fades only in a side-on view from the band. DOA2U's
 * 6.25 is kept: DOA3's fight camera seldom reaches the band (|eye z| 3.9-4.9
 * at a gate), so the aura is nearly always shown, as in DOA2U's footage. */
#define BARRIER_EYE_Z 6.25f   /* 0x442878 */
static float barrier_band(void)   /* t; -1 out of the band */
{
    float f = fabsf(d2s_eye[2]) - BARRIER_EYE_Z;
    if (!(-1.0f <= f && f < 1.0f)) return -1.0f;
    f += 1.0f;
    if (f > 1.0f) f = 2.0f - f;
    return f;
}
static float view_deg(float az) { return fabsf(asinf(az)) * 57.295776f; }
/* Cyclotron_BarrierAlphaFromAngle 0x238220 */
static float barrier_alpha(float az)
{
    float f = barrier_band(), deg;
    if (!(0.0f < f)) return 0.0f;
    deg = view_deg(az);
    if (deg < 20.0f) return f;
    if (deg < 30.0f) return (1.0f - (deg - 20.0f) * 0.1f) * f;
    return f * 0.0f;
}
/* 0x238310 (named Cyclotron_BarrierUnused in Ghidra: it is the aura's) */
static float veil_alpha(float az)
{
    float f = barrier_band(), s, deg, g;
    if (f < -0.5f) return 1.0f;   /* out of the band */
    s = 1.0f - f;
    if (!(s < 1.0f)) return 1.0f;
    deg = view_deg(az);
    if (deg < 20.0f) g = 0.0f;
    else if (deg < 30.0f) g = (deg - 20.0f) * 0.1f;
    else g = 1.0f;
    return s > g ? s : g;
}
static void barriers(void)
{
    static const struct { uint8_t id; float du, dv; } k_scroll[14] = {
        { 0x20, -0.001f, -0.002f }, { 0x21, 0.001f, -0.002f }, { 0x19, 0.003f, -0.0075f }, { 0x0F, 0.0005f, 0.008f },
        { 0x10, 0.001f, 0.005f }, { 0x1A, 0.0045f, -0.001f }, { 0x1B, -0.002f, 0.001f }, { 0x04, 0.015f, 0.02f },
        { 0x12, 0.001f, 0.01f }, { 0x14, -0.001f, 0.01f }, { 0x11, -0.001f, 0.01f }, { 0x13, 0.001f, 0.01f },
        { 0x01, 0.015f, 0.01f }, { 0x02, -0.015f, 0.01f } };
    float v[3], az, ba, va, f;
    int i, side;
    if (!s_frozen) for (i = 0; i < 14; i++) d2s_fx_uv_scroll(d2s_obj_at(k_scroll[i].id), uv_dir() * k_scroll[i].du, uv_dir() * k_scroll[i].dv);
    for (i = 0; i < 3; i++) v[i] = d2s_target[i] - d2s_eye[i];
    norm3(v);
    az = fabsf(v[2]);
    ba = barrier_alpha(az);
    va = veil_alpha(az);
    d2s_set_blend(0x302, 1);
    for (side = 0; side < 2; side++) {
        f = fade(side);
        at_stage(); if (side) d2s_w_rot_y(0x8000); d2s_w_translate(0.0f, 2.4f, -6.4f);
        fxo(0x20, f * va); fxo(0x21, f * va); fxo(0x19, f); fxo(0x1A, f * ba); fxo(0x1B, f * ba);
    }
    if (s_n != 0) {   /* the force field of a group-3 event (walls 0-3 / 0xF-0x12) */
        int b0 = 0, b1 = 0, l_a2c = 0;
        uint32_t ang = 0;
        float l84, l64;
        if (s_act[0] == 1 && (s_wall[0] < 4 || (s_wall[0] >= 0xF && s_wall[0] <= 0x12))) {
            ang = s_wall[0] < 4 ? 0u : 0x8000u;
            b0 = 1;
            if (!(s_tim[0] > 0x81u)) {
                if (s_act[1] != 0) { if (s_tim[0] < s_tim[1]) s_e184 = s_n; }
                else l_a2c = 1;
            }
        }
        if (!l_a2c && s_act[1] == 1) {
            if (s_wall[1] < 4 || (s_wall[1] >= 0xF && s_wall[1] <= 0x12)) {
                ang = s_wall[1] < 4 ? 0u : 0x8000u;
                b1 = 1;
                if (s_tim[1] < 0x82u && (s_act[0] == 0 || s_tim[1] < s_tim[0])) l_a2c = 1;
            }
        }
        if (l_a2c) s_e184 = s_n;
        if (s_e184 > 0x50u) d2s_danger_ko();   /* 0x2389EC / 0x238A41 */
        if (s_e184 >= 0x79u) { l84 = 1.0f; l64 = 1.0f - (float)(s_e184 - 0x78u) * 0.1f; }
        else if (s_e184 >= 0x51u) { l84 = 1.0f; l64 = 1.0f; }
        else if (s_e184 >= 0x3Du) { l84 = (float)(s_e184 - 0x3Cu) * 0.05f; l64 = 1.0f; }
        else { l84 = 0.0f; l64 = 0.0f; b0 = b1 = 0; }
        if (b0 || b1) {
            at_stage(); d2s_w_rot_y(ang); d2s_w_translate(0.0f, 2.4f, -6.4f); d2s_w_scale3(1.0f, 1.0f, l64);
            fx(0x00, (1.0f - az) * l84);
            fx(0x03, l84 * az);
            fx(0x0F, l84);
        }
    }
    at_stage(); d2s_w_scale3(-1.0f, 1.0f, 1.0f); fxo(0x64, fade(4));
    at_stage(); d2s_w_scale3(-1.0f, 1.0f, -1.0f); fxo(0x64, fade(5));
    at_stage(); d2s_w_scale3(1.0f, 1.0f, -1.0f); fxo(0x64, fade(6));
    at_stage(); fxo(0x64, fade(7));
    d2s_set_blend(0x302, 0x303);
}

/* ── extra effect 5 (cy_late) ─────────────────────────────────────────── */
/* the slot of a lightning / spark group: the newer active one */
static int pick_slot(int a0, int a1, uint32_t *clock)
{
    int u;
    if (a1) {
        if (a0 && s_tim[1] <= s_tim[0]) u = 1;
        else if (a0) u = 0;
        else u = 1;
    } else u = 0;
    if (s_tim[u] < 0x46u) *clock = 0x46u - s_tim[u];
    return u;
}
static int lightning_group(uint32_t w) { return (w >= 4 && w < 7) || (w >= 0xC && w < 0xF) || (w >= 0x13 && w < 0x16) || w > 0x1A; }
/* the arcs were built from slot n's event */
static int built_from(const BuildId *id, int n)
{
    return id->on && id->seed == s_seed[n] && id->bx == s_bx[n] && id->bz == s_bz[n] && id->wall == s_wall[n];
}
static void set_built(BuildId *id, int n)
{
    id->on = 1; id->seed = s_seed[n]; id->bx = s_bx[n]; id->bz = s_bz[n]; id->wall = s_wall[n];
}
/* Cyclotron_BuildWallLightning 0x23BED0, for slot n's event. DOA2U builds
 * the arcs at the event's first frame (0xE45480 == 0x46) from Random and
 * the fighter's bone 0, and steps their angles each unpaused draw (back
 * when the replay plays backwards). Here they are built from the slot's
 * seed and start, again whenever they are not that event's (a replay's
 * first record in the middle of an event, a seek, a rewind: the fight
 * always has its newest lightning event's arcs, which is this slot's), and
 * a replay takes the angles from the record's steps instead of stepping. */
static void lightning_build(int n, int replaying)
{
    uint32_t wall = s_wall[n];
    int f = (int)(s_who[n] & 1u);
    float sx, sz, b0[4];
    int k, u, i;
    if (wall < 7) { sx = 1.0f; sz = 1.0f; }
    else if (wall < 0xF) { sx = 1.0f; sz = -1.0f; }
    else { sx = -1.0f; sz = wall > 0x15 ? 1.0f : -1.0f; }
    bone4(f, 0, b0);
    if (s_e480 == 0x46u || !built_from(&s_lt_id, n)) {
        s_lrng = s_seed[n];
        for (k = 0; k < LT_N; k++) {
            float *a = &s_lt.f[(uint32_t)k * LT_DW];
            const float *pt = xp(X_LT_PTS + (uint32_t)(k & 15) * 16u);
            a[0] = pt[0] * sx; a[1] = pt[1]; a[2] = pt[2] * sz;
            a[4] = (lrnd() - 0.5f) * 0.5f + s_bx[n];
            a[5] = b0[1];
            a[6] = (lrnd() - 0.5f) * 0.5f + s_bz[n];
            s_lt_a0[k][0] = s_lt.u[(uint32_t)k * LT_DW + 0x98u] = (lrand() & 0x7FFFu) << 1;
            s_lt_a0[k][1] = s_lt.u[(uint32_t)k * LT_DW + 0x99u] = (lrand() & 0x7FFFu) << 1;
            a[0x9A] = (lrnd() + 1.0f) * 0.3f;
            a[0x9B] = (lrnd() + 1.0f) * 0.3f;
        }
        set_built(&s_lt_id, n);
        if (!replaying) s_lt_steps = 0;
    }
    if (replaying) {   /* the angles at the record's steps (0 at the event's first frame) */
        uint32_t st = s_e480 == 0x46u ? 0u : s_lt_steps;
        for (k = 0; k < LT_N; k++) {
            uint32_t s = (k & 1) ? 0x888u : (uint32_t)-0x888;
            s_lt.u[(uint32_t)k * LT_DW + 0x98u] = (s_lt_a0[k][0] + st * s) & 0xFFFFu;
            s_lt.u[(uint32_t)k * LT_DW + 0x99u] = (s_lt_a0[k][1] + st * s) & 0xFFFFu;
        }
    }
    for (k = 0; k < LT_N; k++) {
        float *a = &s_lt.f[(uint32_t)k * LT_DW];
        uint32_t *au = &s_lt.u[(uint32_t)k * LT_DW];
        float offa[4], offb[4], bone[4], d[4], c1[4], c2[4], o[4];
        const float *P[5];
        offa[0] = d2s_fx_cos16((int32_t)au[0x98]) * a[0x9A]; offa[1] = d2s_fx_sin16((int32_t)au[0x98]) * a[0x9A]; offa[2] = offa[3] = 0.0f;
        offb[0] = d2s_fx_cos16((int32_t)au[0x99]) * a[0x9B]; offb[1] = d2s_fx_sin16((int32_t)au[0x99]) * a[0x9B]; offb[2] = offb[3] = 0.0f;
        bone4(f, k % 15, bone);
        for (i = 0; i < 4; i++) d[i] = bone[i] - a[i];
        turn_offset(d, offa, o);
        for (i = 0; i < 4; i++) c1[i] = d[i] * 0.5f + a[i] + o[i];
        for (i = 0; i < 4; i++) d[i] = a[4 + i] - bone[i];
        turn_offset(d, offb, o);
        for (i = 0; i < 4; i++) c2[i] = d[i] * 0.5f + bone[i] + o[i];
        P[0] = a; P[1] = c1; P[2] = bone; P[3] = c2; P[4] = a + 4;
        for (u = 0; u < 4; u++) {
            const float *q0 = P[u == 0 ? 0 : u - 1], *q1 = P[u], *q2 = P[u + 1], *q3 = P[u == 3 ? 4 : u + 2];
            for (i = 1; i <= 9; i++) catmull(&a[8u + (uint32_t)u * 36u + (uint32_t)(i - 1) * 4u], q0, q1, q2, q3, (float)i * 0.11111111f);
        }
        a[5] = b0[1];
        if (!s_paused && !replaying) {
            uint32_t s = (k & 1) ? 0x888u : (uint32_t)-0x888;
            au[0x98] = (au[0x98] + s) & 0xFFFFu;
            au[0x99] = (au[0x99] + s) & 0xFFFFu;
        }
    }
    if (!s_paused && !replaying) s_lt_steps++;
}
/* the immediate draws' states (Cyclotron_SetLightningStates 0x23A130 /
 * SetSparkStates 0x23A390): additive, no depth writes, no cull, no fog or
 * lighting. DOA2U draws XYZ|TEX1 as texture x TFACTOR, alpha op disabled
 * (so alpha 1, the missing diffuse's), blended SRCALPHA / ONE: the screen
 * gains texture x factor. The host draws inline vertices as texture x
 * diffuse with the texture's alpha, and the lightning texture's alpha is
 * 0: nothing showed, and the factor's fade was lost (rollback.493). The
 * same sum as XYZ|DIFFUSE|TEX1, the factor in each vertex's diffuse
 * (s_col), texture x diffuse, ONE / ONE. */
static uint32_t s_col;               /* the draw's factor as the vertices' diffuse */
static void strip_states(uint32_t tex, uint32_t tf)
{
    int st;
    save_states();
    g_world();
    g_texture(0, tex);
    for (st = 1; st < 4; st++) g_texture((uint32_t)st, 0);
    MEM32(A_DIRTY) |= 0x3A00u;
    MEM32(TSS(0, TSS_COP)) = 4; MEM32(TSS(0, TSS_CA1)) = 2; MEM32(TSS(0, TSS_CA2)) = 0;   /* x DIFFUSE */
    for (st = 1; st < 4; st++) MEM32(TSS(st, TSS_COP)) = 1;
    for (st = 0; st < 4; st++) MEM32(TSS(st, TSS_AOP)) = 1;
    /* rollback.493: v runs along the arc (0..36 a segment each), so the
     * texture must WRAP; DOA2U relies on its default states (WRAP, no alpha
     * test), DOA3 leaves CLAMP from the flash and others, which drew only
     * the first segment of each arc */
    MEM32(TSS(0, TSS_ADDRU)) = 1; MEM32(TSS(0, TSS_ADDRV)) = 1;
    MEM32(TSS(0, TSS_MAG)) = 2; MEM32(TSS(0, TSS_MIN)) = 2;
    MEM32(A_DIRTY) |= 0xC01u;
    g_rs(0x40300, RS_ATEST_ON, 0);
    MEM32(RS_LIGHTING) = 0; MEM32(RS_FOG) = 0;
    g_rs(0x40304, RS_BLEND_ON, 1);
    g_rs(0x4035C, RS_ZWRITE, 0);
    g_cull(0);
    MEM32(A_DIRTY) |= 0x400u; MEM32(RS_TCC0) = 0;
    g_tci(0, 0);
    g_tfactor(tf);
    s_col = 0xFF000000u | tf;
    g_vsh(0x142);
    g_psh0();
    d2s_set_blend(1, 1);
    g_commit();
}
/* a vertex of the strips (xyz diffuse u v, 0x18 bytes) */
#define VW 6
static float s_vb[0x80 * VW];
static void vtx(int i, const float *p, const float *s, float sg, float u, float v)
{
    float *o = &s_vb[i * VW];
    o[0] = p[0] + s[0] * sg; o[1] = p[1] + s[1] * sg; o[2] = p[2] + s[2] * sg;
    memcpy(&o[3], &s_col, 4); o[4] = u; o[5] = v;
}
static void strip_side(const float *view, const float *a, const float *b, float *s)
{
    float d[3] = { b[0] - a[0], b[1] - a[1], b[2] - a[2] };
    cross3(view, d, s);
    setlen3(s, 0.035f);
}
static void strip_draw(int from, int n)
{
    memcpy((void *)XBOX_PTR(s_g + G_STRIP), &s_vb[from * VW], (size_t)n * 0x18u);
    g_draw_up(6, (uint32_t)n, s_g + G_STRIP, 0x18);
}
/* Cyclotron_DrawLightningStrips 0x23C470: each arc a strip 0.07 wide
 * facing the camera, its first `number` points (u 0..0.5) and a tip
 * (u 0.5..1) */
static void lightning_strips(void)
{
    float view[3], num, fr, f9, s[3], P[3];
    int k, pv, n3, l54, u4, b5, b8, i;
    for (i = 0; i < 3; i++) view[i] = d2s_target[i] - d2s_eye[i];
    if (s_e480 < 0x15u) num = 0.0f;
    else if (s_e480 < 0x2Eu) num = (float)(s_e480 - 0x14u) * 1.44f;
    else if (s_e480 < 0x3Du) num = 36.0f;
    else num = (1.0f - ((float)s_e480 - 60.0f) * 0.1f) * 36.0f;
    fr = num - (float)(int)num;
    f9 = 1.0f - fr;
    for (k = 0; k < LT_N; k++) {
        const float *A = &s_lt.f[(uint32_t)k * LT_DW];
        strip_side(view, A, A + 8, s);
        vtx(0, A, s, 1.0f, 0.0f, 0.0f);
        vtx(1, A, s, -1.0f, 0.5f, 0.0f);
        pv = 2;
        if (1.0f < num) {
            u4 = 0;
            n3 = (int)num;
            if (n3 != 1) {
                for (u4 = 0; u4 < n3 - 1; u4++) {
                    const float *a = A + 8 + u4 * 4;
                    strip_side(view, a, a + 4, s);
                    vtx(pv, a, s, 1.0f, 0.0f, (float)u4 + 1.0f);
                    vtx(pv + 1, a, s, -1.0f, 0.5f, (float)u4 + 1.0f);
                    pv += 2;
                }
            }
            l54 = n3 - 1;
            if (fr != 0.0f) {
                if (u4 != 0) { b5 = (u4 + 2) * 4; b8 = (u4 + 1) * 4; } else { b5 = 8; b8 = 0; }
                strip_side(view, A + b8, A + b5, s);
                for (i = 0; i < 3; i++) P[i] = f9 * A[b8 + i] + A[b5 + i] * fr;
                vtx(pv, P, s, 1.0f, 0.0f, num);
                vtx(pv + 1, P, s, -1.0f, 0.5f, num);
                pv += 2;
                l54 = n3;
            }
            strip_draw(0, l54 * 2 + 2);
        }
        s_vb[(pv - 2) * VW + 4] = 0.5f; s_vb[(pv - 2) * VW + 5] = 1.0f;
        s_vb[(pv - 1) * VW + 4] = 1.0f; s_vb[(pv - 1) * VW + 5] = 1.0f;
        b5 = 0; b8 = 8;
        if (1.0f < num) { b8 = ((int)num + 2) * 4; b5 = ((int)num + 1) * 4; }
        strip_side(view, A + b5, A + b8, s);
        for (i = 0; i < 3; i++) P[i] = A[b8 + i] * fr + f9 * A[b5 + i];
        vtx(pv, P, s, 1.0f, 0.5f, 0.0f);
        vtx(pv + 1, P, s, -1.0f, 1.0f, 0.0f);
        strip_draw(pv - 2, 4);
    }
}
/* Cyclotron_DrawWallLightning 0x23EDE0 */
static void lightning(void)
{
    int a0, a1, u;
    float k;
    if (s_n == 0) return;
    a0 = s_act[0] == 1 && lightning_group(s_wall[0]);
    a1 = s_act[1] == 1 && lightning_group(s_wall[1]);
    if (!a0 && !a1) return;
    u = pick_slot(a0, a1, &s_e480);
    lightning_build(u, d2s_replay());
    if (s_e480 > 0x1Eu) d2s_danger_ko();   /* Cyclotron_SetLightningStates 0x23A230 */
    if (s_e480 < 0x19u) return;
    if (s_e480 < 0x1Fu) k = (float)(s_e480 - 0x18u) * 0.16666667f;
    else if (s_e480 < 0x42u) k = 1.0f;
    else k = 1.0f - ((float)s_e480 - 65.0f) * 0.2f;
    if (!s_draw_ok) return;
    strip_states(d2s_tex_at(0x71), grey(k));
    lightning_strips();
    restore_states();
}

/* Cyclotron_BuildWallSparks 0x23CE60, for slot n's event: built as the
 * lightning (from the slot's seed and start; DOA2U draws the 5 bases from
 * Random at each call and uses them at the build). The texture rows'
 * flicker is drawn again each unpaused draw, in a replay at each record. */
static void sparks_build(int n, int replaying)
{
    uint32_t wall = s_wall[n];
    int f = (int)(s_who[n] & 1u), flick = replaying ? s_rp_rec != s_flick_rec : !s_paused;
    float sg = wall > 0xE ? -1.0f : 1.0f, b0[4];
    const float *W = xp(X_WALLPTS + (wall % N_WALLPTS) * 16u);
    int k, u, i;
    bone4(f, 0, b0);
    if (s_e2b78 == 0x46u || !built_from(&s_sp_id, n)) {
        s_lrng = s_seed[n];
        for (k = 0; k < 5; k++) {
            s_sp_base[k][0] = lrnd() * sg * 2.0f + W[0];
            s_sp_base[k][1] = W[1] + 2.0f;
            s_sp_base[k][2] = (lrnd() - 0.5f) * 4.0f + W[2];
        }
        for (k = 0; k < SP_N; k++) {
            float *a = &s_sp.f[(uint32_t)k * SP_DW];
            memcpy(a, s_sp_base[k % 5], 12);
            a[4] = (lrnd() - 0.5f) * 0.5f + s_bx[n];
            a[5] = b0[1];
            a[6] = (lrnd() - 0.5f) * 0.5f + s_bz[n];
            s_sp.u[(uint32_t)k * SP_DW + 0x20u] = (lrand() & 0x7FFFu) << 1;
            a[0x21] = 1.0f;
        }
        set_built(&s_sp_id, n);
        flick = 1;   /* the rows of a fresh build */
    }
    s_flick_rec = s_rp_rec;
    for (k = 0; k < SP_N; k++) {
        float *a = &s_sp.f[(uint32_t)k * SP_DW];
        uint32_t ang = s_sp.u[(uint32_t)k * SP_DW + 0x20u];
        float off[4], bone[4], d[4], c[4], o[4];
        const float *P[4];
        off[0] = d2s_fx_cos16((int32_t)ang) * a[0x21]; off[1] = d2s_fx_sin16((int32_t)ang) * a[0x21]; off[2] = off[3] = 0.0f;
        bone4(f, k % 15, bone);
        for (i = 0; i < 4; i++) d[i] = bone[i] - a[i];
        turn_offset(d, off, o);
        for (i = 0; i < 4; i++) c[i] = d[i] * 0.5f + a[i] + o[i];
        P[0] = a; P[1] = c; P[2] = bone; P[3] = a + 4;
        for (u = 0; u < 3; u++) {
            const float *q0 = P[u == 2 ? 1 : 0], *q1 = P[u], *q2 = P[u + 1], *q3 = P[u == 0 ? 2 : 3];
            for (i = 1; i <= 2; i++) catmull(&a[8u + (uint32_t)u * 8u + (uint32_t)(i - 1) * 4u], q0, q1, q2, q3, (float)i * 0.5f);
            if (flick) { a[8u + u * 8u + 3u] = rnd() * 3.96f; a[8u + u * 8u + 7u] = rnd() * 3.96f; }
        }
        a[5] = b0[1];
    }
}
/* the texture rows of a point (its w: 0..3) */
static const float *spark_v(float w)
{
    int i = (int)w;
    if (i < 0 || X_SPARK_V + (uint32_t)i * 8u + 8u > X_END) i = 0;
    return xp(X_SPARK_V + (uint32_t)i * 8u);
}
static void spark_quad(const float *a, const float *sa, const float *b, const float *sb, const float *v)
{
    float *q = (float *)XBOX_PTR(s_g + G_QUAD);
    int i;
    q[0] = a[0] + sa[0]; q[1] = a[1] + sa[1]; q[2] = a[2] + sa[2]; q[4] = 0.0f; q[5] = v[0];
    q[6] = a[0] - sa[0]; q[7] = a[1] - sa[1]; q[8] = a[2] - sa[2]; q[10] = 0.0f; q[11] = v[1];
    q[12] = b[0] + sb[0]; q[13] = b[1] + sb[1]; q[14] = b[2] + sb[2]; q[16] = 1.0f; q[17] = v[1];
    q[18] = b[0] - sb[0]; q[19] = b[1] - sb[1]; q[20] = b[2] - sb[2]; q[22] = 1.0f; q[23] = v[0];
    for (i = 0; i < 4; i++) memcpy(&q[i * VW + 3], &s_col, 4);
    g_draw_up(8, 4, s_g + G_QUAD, 0x18);   /* QUADLIST */
}
/* Cyclotron_DrawWallSparks2 0x23D2A0: each spark 6 quads 0.2 wide; fewer
 * sparks the more the camera looks along the wall */
static void sparks_quads(int side)
{
    float view[3], ax[3] = { side ? -1.0f : 1.0f, 0.0f, 0.0f }, d, s[3], s2[3], dd[3];
    int n, k, j, i;
    for (i = 0; i < 3; i++) view[i] = d2s_target[i] - d2s_eye[i];
    norm3(view);
    d = dot3(ax, view);
    n = (d <= -0.5f ? 3 - (int)((d + 1.0f + d + 1.0f) * -2.0f) : 5) * 4;
    if (n > SP_N) n = SP_N;
    for (k = 0; k < n; k++) {
        const float *a = &s_sp.f[(uint32_t)k * SP_DW], *p = a + 8;
        for (i = 0; i < 3; i++) dd[i] = p[i] - a[i];
        cross3(view, dd, s); setlen3(s, 0.1f);
        for (i = 0; i < 3; i++) dd[i] = p[4 + i] - p[i];
        cross3(view, dd, s2); setlen3(s2, 0.1f);
        {   /* p0 -> the first point: the first point's side at its end */
            float v[2];
            memcpy(v, spark_v(p[3]), 8);
            spark_quad(a, s, p, s2, v);
        }
        for (j = 0; j < 5; j++) {
            const float *q = p + j * 4;
            for (i = 0; i < 3; i++) dd[i] = q[4 + i] - q[i];
            cross3(view, dd, s); setlen3(s, 0.1f);
            spark_quad(q, s, q + 4, s, spark_v(q[7]));
        }
    }
}
/* Cyclotron_DrawWallSparks 0x23EF30 */
static void sparks(void)
{
    int a0 = 0, a1 = 0, s0 = 0, s1 = 0, side = 0, u;
    float k;
    if (s_n == 0) return;
    if (s_act[0] == 1 && s_wall[0] > 6) {
        if (s_wall[0] < 0xC) { a0 = 1; s0 = 0; }
        else if (s_wall[0] >= 0x16 && s_wall[0] <= 0x1A) { a0 = 1; s0 = 1; }
    }
    if (s_act[1] == 1 && s_wall[1] >= 7) {
        if (s_wall[1] < 0xC) { a1 = 1; s1 = 0; }
        else if (s_wall[1] >= 0x16 && s_wall[1] <= 0x1A) { a1 = 1; s1 = 1; }
    }
    if (!a0 && !a1) return;
    u = pick_slot(a0, a1, &s_e2b78);
    side = u == 0 ? s0 : s1;
    sparks_build(u, d2s_replay());
    if (s_e2b78 > 0x1Eu) d2s_danger_ko();   /* Cyclotron_SetSparkStates 0x23A480 */
    if (s_e2b78 < 0x15u) return;
    if (s_e2b78 < 0x1Fu) k = (float)(s_e2b78 - 0x14u) * 0.1f;
    else if (s_e2b78 < 0x42u) k = 1.0f;
    else k = 1.0f - ((float)s_e2b78 - 65.0f) * 0.2f;
    if (!s_draw_ok) return;
    strip_states(d2s_tex_at(0xB), grey(k));
    sparks_quads(side);
    restore_states();
}

/* the screen flashes (Cyclotron_DrawFlashA/B/C 0x23E1B0 / 0x23CAB0 /
 * 0x23D780): the render target covered (XYZRHW|TEX1, its QUADSTRIP as a
 * strip), texture x TFACTOR, additive, clamped, no depth */
static void screen_size(float *w, float *h)
{
    uint32_t surf, sz;
    *w = 640.0f; *h = 480.0f;
    MEM32(s_g + G_SURF) = 0;
    PUSH32(esp, s_g + G_SURF); PUSH32(esp, 0); sub_001DD1F0();   /* GetRenderTarget */
    surf = MEM32(s_g + G_SURF);
    if (!surf) return;
    sz = MEM32(surf + 0x10u);   /* D3DSurface Size: width - 1, height - 1 << 12 */
    if (sz) { *w = (float)((sz & 0xFFFu) + 1u); *h = (float)(((sz >> 12) & 0xFFFu) + 1u); }
    PUSH32(esp, surf); PUSH32(esp, 0); sub_001E08B0();          /* Release */
}
static void flash(uint32_t tex_i, uint32_t tf)
{
    float w, h, *q;
    int st;
    screen_size(&w, &h);
    save_states();
    q = (float *)XBOX_PTR(s_g + G_QUAD);
    {   /* XYZRHW, diffuse (the factor, as strip_states), u v */
        static const float k[4][4] = { { 0, 0, 0, 0 }, { 1, 0, 1, 0 }, { 0, 1, 0, 1 }, { 1, 1, 1, 1 } };
        uint32_t col = 0xFF000000u | tf;
        int i;
        for (i = 0; i < 4; i++) {
            float *o = q + i * 7;
            o[0] = k[i][0] * w - 0.5f; o[1] = k[i][1] * h - 0.5f; o[2] = 1.0f; o[3] = 1.0f;
            memcpy(&o[4], &col, 4); o[5] = k[i][2]; o[6] = k[i][3];
        }
    }
    g_texture(0, d2s_tex_at(tex_i));
    MEM32(TSS(0, TSS_COP)) = 4; MEM32(TSS(0, TSS_CA1)) = 2; MEM32(TSS(0, TSS_CA2)) = 0; MEM32(TSS(0, TSS_AOP)) = 1;   /* x DIFFUSE */
    MEM32(TSS(0, TSS_ADDRU)) = 3; MEM32(TSS(0, TSS_ADDRV)) = 3;
    MEM32(TSS(0, TSS_MAG)) = 2; MEM32(TSS(0, TSS_MIN)) = 2; MEM32(TSS(0, TSS_MIP)) = 0;
    MEM32(A_DIRTY) |= 0xC01u;
    MEM32(A_DIRTY) |= 0x400u; MEM32(RS_TCC0) = 0;
    g_tci(0, 0);
    for (st = 1; st < 4; st++) {
        g_texture((uint32_t)st, 0);
        MEM32(TSS(st, TSS_COP)) = 1; MEM32(TSS(st, TSS_AOP)) = 1;
        MEM32(A_DIRTY) |= (1u << st) | 0x800u;
    }
    g_rs(0x40304, RS_BLEND_ON, 1);
    g_zenable(0);
    g_rs(0x4035C, RS_ZWRITE, 0);
    g_rs(0x40300, RS_ATEST_ON, 0);
    MEM32(A_DIRTY) |= 0x3200u; MEM32(RS_LIGHTING) = 0; MEM32(RS_FOG) = 0;
    g_stencil(0);
    g_cull(0);
    g_tfactor(tf);
    d2s_set_blend(1, 1);   /* DOA2U's SRCALPHA / ONE at alpha 1 (strip_states) */
    g_vsh(0x144);
    g_psh0();
    g_commit();
    g_draw_up(6, 4, s_g + G_QUAD, 0x1C);
    restore_states();
}
static uint32_t grey_byte(float x) { uint32_t v = (uint32_t)(int64_t)x & 0xFFu; return (v << 16) | (v << 8) | v; }
static void flashes(void)
{
    if (s_e184 > 0x5Au) flash(0x1E, s_e184 < 0x7Eu ? grey_byte((float)(s_e184 - 0x5Au) * 0.028571429f * 127.5f) : 0x808080u);
    if (s_e480 > 0x32u) flash(0x1F, grey_byte((float)(s_e480 - 0x32u) * 0.05f * 127.5f));
    if (s_e2b78 > 0x1Eu) flash(0x20, s_e2b78 < 0x3Du ? grey_byte((float)(s_e2b78 - 0x1Eu) * 0.033333335f * 127.5f) : 0x808080u);
}

/* Cyclotron_DrawGateShimmer 0x23DB30: the screen through the shimmer near
 * either gate (z = 6, z = -6), looking through it; not in Tag fights */
/* a gate's strength: near it (eye's x, z), looking through it (the view
 * against its normal); 0 when facing away (dot over 0.5) */
static float gate_strength(float gz, float nz, int fade_i)
{
    float v[3], d, s, dt;
    int i;
    for (i = 0; i < 3; i++) v[i] = d2s_target[i] - d2s_eye[i];
    norm3(v);
    d = sqrtf(d2s_eye[0] * d2s_eye[0] + (d2s_eye[2] - gz) * (d2s_eye[2] - gz));
    s = d < 3.0f ? 0.6f : (d < 5.0f ? (5.0f - d) * 0.3f : 0.0f);
    s *= fade(fade_i);
    dt = v[2] * nz;
    if (dt > 0.5f) return 0.0f;
    if (0.0f < dt) s = (0.5f - dt) * s * 2.0f;
    return s;
}
static void gate_shimmer(void)
{
    float best = 0.0f, s, a;
    if (s_sh_ok <= 0 || MEM8(A_TAG_MODE)) return;
    s = gate_strength(6.0f, -1.0f, 1);    /* the gate at z 6 (fade 1) */
    if (0.0f < s) best = s;
    s = gate_strength(-6.0f, 1.0f, 0);    /* the gate at z -6 (fade 0) */
    if (best < s) best = s;
    if (!(s_e184 < 0x3Du)) return;
    a = (float)(0x3Cu - s_e184) * best * 0.016666668f;
    if (a == 0.0f) return;
    s_sh_item.alpha = a;
    d2s_fx_shimmer_step(&s_sh, s_frozen);
    d2s_fx_shimmer_screen(&s_sh, &s_sh_item);
}

/* Cyclotron_DrawWallEventEffects 0x23F0B0 (extra effect 5): after the
 * render list, so after the fighters */
void cy_late(void)
{
    if (!s_ready || !s_g || d2s_drawn != D2S_CYCLOTRON + 1) return;
    lightning();
    sparks();
    if (s_n != 0) {
        float tf;
        flashes();
        tf = s_n >= 0x6Fu ? 1.0f : (s_n >= 0x51u ? (float)(s_n - 0x50u) * 0.033333335f : 0.0f);
        if (0.0f < tf) d2s_fx_glow(0.1f, tf, 5u);   /* {5, 5, 0.1, tf} */
    }
    gate_shimmer();
}

/* ── load, Init, the frame ────────────────────────────────────────────── */
/* Cyclotron_BuildDampedTable 0x2392A0: X3F0 e^(X3F4 i) sin(i X3EC pi) */
static void damped_build(void)
{
    int i;
    for (i = 0; i < 256; i++)
        s_damped[i] = (float)(exp((double)xf(0x78A3F4u) * i) * (double)xf(0x78A3F0u))   /* 2^(log2(e) X3F4 i) */
                      * sinf((float)i * xf(0x78A3ECu) * 3.1415927f);                   /* 0x282FD0: sin */
}
static void flags(const uint8_t *ids, unsigned n, int alpha)
{
    unsigned i;
    for (i = 0; i < n; i++) d2s_fx_render_flags(d2s_obj_at(ids[i]), 1, alpha);
}
/* Cyclotron_Init 0x23DE70 (StageWorkReset: a load or a round) */
static void stage_init(void)
{
    static const uint8_t k_ring[10] = { 0x41, 0x44, 0x47, 0x4A, 0x4D, 0x42, 0x45, 0x48, 0x4B, 0x4E };
    static const uint8_t k_spin[2] = { 0x57, 0x58 };
    static const uint8_t k_orb1[7] = { 0x5B, 0x5C, 5, 6, 0xC, 0xD, 0xE };
    static const uint8_t k_orb0[5] = { 8, 0xA, 0xB, 0x1A, 0x1B };
    static const uint8_t k_bolt[4] = { 0x1C, 0x1D, 0x1E, 0x1F };
    static const uint8_t k_main[18] = { 0x64, 0x19, 0x20, 0x21, 0, 3, 0xF, 0x10, 1, 2, 4, 0x11, 0x13, 0x12, 0x14, 0x3B, 0x3D, 0x3E };
    int i;
    memset(s_act, 0, sizeof s_act); memset(s_wall, 0, sizeof s_wall); memset(s_tim, 0, sizeof s_tim); memset(s_who, 0, sizeof s_who);
    memset(s_seed, 0, sizeof s_seed); memset(s_bx, 0, sizeof s_bx); memset(s_bz, 0, sizeof s_bz);
    for (i = 0; i < N_FADES; i++) s_fade[i].a = 1.0f;
    s_e510 = 0; s_e524 = s_e528 = 0.0f; s_rot = 0.0f;
    s_draw_ok = 0; s_n = s_n_pack = 0;
    s_rot_spd = d2s_u2f(0x3C2B92A6u);
    /* Cyclotron_InitRingObjects 0x239480 */
    memset(s_ring, 0, sizeof s_ring);
    xset(0x78A3E4u, xf(0x78A3D8u));
    flags(k_ring, 10, 0);
    xset(X_SPIN_A, d2s_u2f(0x40B96C7Du)); xset(X_SPIN_DA, d2s_u2f(0xB97403C5u));
    flags(k_spin, 2, 0);
    orbs_init(s_oa, X_ORB_A);   /* Cyclotron_InitOrbitersA 0x23ACB0 */
    flags(k_orb1, 7, 1);
    flags(k_orb0, 5, 0);
    orbs_init(s_ob, X_ORB_B);   /* 0x239440 */
    /* Cyclotron_ClearBoltPool 0x239FC0 */
    for (i = 0; i < N_BOLTS; i++) s_bolt[i].on = 0;
    for (i = 0; i < N_BOLT_TAB; i++) s_bolt_tab[i] = -1;
    flags(k_bolt, 4, 0);
    s_e184 = s_e480 = s_e2b78 = 0;
    flags(k_main, 18, 0);
    s_group = 0;
    if (s_sh_ok > 0) {   /* 0x27AED0 (cfg 0x78A3B8), 0x27AD70, 0x27AD90 */
        d2s_fx_shimmer_speed(&s_sh, d2s_u2f(0xBB03126Fu), d2s_u2f(0xBB03126Fu));
        d2s_fx_shimmer_tile(&s_sh, 0.5f, 0.75f);
    }
    if (s_fogged) { const D2SStageTables *t = d2s_tables(D2S_CYCLOTRON); s_fogged = 0; if (t) d2s_apply_fog(t->fog); }
}
/* a flagged object's first material keeps the load's render flags (high
 * half 2): a fresh load (even at the same address) has 0 there */
static int needs_load(uint32_t xpr)
{
    uint32_t o = d2s_obj_at(0x3B);
    if (xpr != s_loaded_xpr) return 1;
    return o && MEM32(o + 0x60u) && (MEM32(o + 0x68u) >> 16) != 2u;
}
/* the load (CreateStageWork: Cyclotron_AllocWork 0x23A8C0, CreateShimmer 0x23A790) */
static void stage_load(void)
{
    if (s_sh_ok < 0) {
        s_sh_ok = d2s_fx_shimmer_create(&s_sh, X_SHIM_CFG) && d2s_fx_shimmer_items_load(&s_sh_item, X_SHIM_ITEM, 1) == 1;
        if (d2s_test()) { fprintf(stderr, TAG " shimmer: %s\n", s_sh_ok ? "made" : "unavailable"); fflush(stderr); }
    }
    memset(&s_lt, 0, sizeof s_lt);
    memset(&s_sp, 0, sizeof s_sp);
    s_lt_id.on = s_sp_id.on = 0;
}

static int tables_load(void)
{
    uint32_t i;
    if (!doa2u_xbe_read(X_BASE, s_xw, sizeof s_xw)) return 0;
    for (i = 0; i < 2; i++) if (xh(X_LIST1 + i * 2u) >= 0x280u) return 0;
    for (i = 0; i < 5; i++) if (xh(X_LIST2 + i * 2u) >= 0x280u) return 0;
    for (i = 0; i < N_ANIM; i++) {
        uint32_t b = X_ANIM + i * 0x40u;
        if ((uint32_t)xi(b + 0x2Cu) > 6u || (uint32_t)xi(b + 0x30u) > 2u || (uint32_t)xi(b + 0x34u) >= 0x280u || !(xf(b + 0x28u) > 0.0f)) return 0;
    }
    for (i = 0; i < 4; i++) if ((uint32_t)xi(X_BOLT_OBJ + i * 4u) >= 0x280u) return 0;
    if (!(xf(X_BOLT_T) > 0.0f) || !(xf(0x78A3E0u) > 0.0f) || !(xf(0x78A104u) > 0.0f) || !(xf(0x78A3DCu) > xf(0x78A3D8u))) return 0;
    for (i = 0; i < N_FADES; i++) {
        uint32_t b = X_FADES + i * 16u;
        int16_t occ;
        memcpy(&occ, (const uint8_t *)s_xw + (b - X_BASE), 2);
        s_fade[i].occ = occ;
        s_fade[i].a = 1.0f;
        s_fade[i].min = xf(b + 8u);
        s_fade[i].area = (int8_t)((const uint8_t *)s_xw)[b - X_BASE + 0xC];
        s_fade[i].always = ((const uint8_t *)s_xw)[b - X_BASE + 0xD];
    }
    damped_build();
    return 1;
}

int cy_boot(void)
{
    if (!tables_load()) {
        fprintf(stderr, TAG " its tables could not be read from DOA2.xbe: the stage stays off\n");
        fflush(stderr);
        return 0;
    }
    s_g = xbox_HeapAllocHigh(G_SIZE, 16);
    if (!s_g) return 0;
    memset((void *)XBOX_PTR(s_g), 0, G_SIZE);
    s_ready = 1;
    return 1;
}

/* DOA2U's StageSurfaceSE: every Cyclotron floor is the metal plate */
int cy_surface(float x, float z) { (void)x; (void)z; return 0; }

/* Cyclotron_UpdateAndDraw 0x23F1B0 */
void cy_draw(int live)
{
    uint32_t slot = MEM8(A_STAGE_BANK_INDEX), xpr = MEM32(A_SLOT_FILES + slot * 12u), i;
    int replaying = d2s_replay();
    if (!xpr || !s_ready) return;
    d2s_camera_update();
    d2s_push_matrix();
    d2s_m_copy_from_guest(&d2s_world, A_WORLD_MATRIX);
    d2s_w = d2s_world;
    d2s_w_translate(0.0f, 1.0f, 0.0f);
    s_stage = d2s_w;
    if (d2s_take_load(D2S_CYCLOTRON)) s_loaded_xpr = 0;   /* rollback.490: loaded again at the same address */
    if (d2s_take_fight_start(D2S_CYCLOTRON)) { memset(&s_lt, 0, sizeof s_lt); memset(&s_sp, 0, sizeof s_sp); s_lt_id.on = s_sp_id.on = 0; }   /* rollback.491: a load's (stage_load), a fight's here */
    if (needs_load(xpr)) {
        s_loaded_xpr = xpr;
        stage_load();
        stage_init();
        d2s_take_reset(D2S_CYCLOTRON);
        if (d2s_test()) { fprintf(stderr, TAG " loaded\n"); fflush(stderr); }
    } else if (d2s_take_reset(D2S_CYCLOTRON)) {
        /* the KO replay's start (d2s.c replay_start, DOA2U's +0x87): DOA2U's
         * UpdateAndDraw clears only the event clocks there (its Init runs at
         * a stage load, StageWorkReset); the event comes from the records
         * and the rest goes on with its time step */
        if (replaying) { s_n = s_n_pack = 0; s_e184 = s_e480 = s_e2b78 = 0; }
        else stage_init();
    }
    s_reel = MEM8(A_GAME_MODE) == 1;
    s_fight = d2s_live_fight() || replaying;
    s_paused = MEM8(A_PAUSED) == 1;
    s_step = d2s_time_step();
    s_frozen = !live || (replaying && s_step == 0.0f);
    /* Cyclotron_ApplyReplayOrNetState 0x23A930: the replay's own events */
    if (replaying) {
        if (s_rp_have) decode_rec(s_rp);
        else { memset(s_act, 0, sizeof s_act); s_n = 0; s_draw_ok = 0; }
    } else {
        if (s_was_replay) {   /* the replay is over: no event of its records goes on into what follows */
            memset(s_act, 0, sizeof s_act);
            s_n = s_n_pack = 0; s_draw_ok = 0; s_group = 0;
            s_e184 = s_e480 = s_e2b78 = 0;
        }
        s_rp_have = 0;
    }
    s_was_replay = replaying;
    detect(replaying);
    fog_flash();
    at_stage();
    for (i = 0; i < 2; i++) opq(xh(X_LIST1 + i * 2u));
    if (s_reel) opq(0x4F);
    if (s_fight && live) fades_update();
    barrier_frames();
    rotating_parts();
    orbiters_a();
    orbiters_b();
    animated();
    at_stage();
    for (i = 0; i < 5; i++) opq(xh(X_LIST2 + i * 2u));
    ring_glows();
    spinners();
    orbiter_arcs();
    barriers();
    s_n_pack = s_n;   /* DOA2U packs the record here */
    event_se();
    if (live && !replaying && !s_paused && s_n != 0) s_n--;
    /* extra effect 1 (Cyclotron_DrawNoZWriteObjects 0x23A800): after the
     * fighters, before their hair, no depth writes (their render flags) */
    at_stage();
    d2s_draw_ex(0x3B, 0x100, 1.0f); d2s_draw_ex(0x3D, 0x100, 1.0f); d2s_draw_ex(0x3E, 0x100, 1.0f);
    if (d2s_test()) {
        static unsigned s_t;
        if (s_t++ % 600u == 0) {
            fprintf(stderr, TAG " frame: eye %.1f %.1f %.1f, event %u (slots %u/%u walls %u/%u), fades %.2f %.2f %.2f %.2f\n",
                    d2s_eye[0], d2s_eye[1], d2s_eye[2], s_n, s_act[0], s_act[1], s_wall[0], s_wall[1],
                    s_fade[0].a, s_fade[1].a, s_fade[2].a, s_fade[3].a);
            fflush(stderr);
        }
    }
    d2s_pop_matrix();
}
