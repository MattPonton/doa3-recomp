/* DOA2 Ultimate's Aquarium (DOA2U stage 0x36) as DOA3 stage 0x4E.
 *
 * DOA2.xbe's Aquarium code (0x223B80-0x229700: Init 0x225B50, UpdateAndDraw
 * 0x2295F0, Lifecycle 0x2296C0 -> Load 0x2288A0) hand ported onto DOA3's
 * stage engine. What every imported stage shares (files, Stage Select, the
 * ground, lights, fog, sounds, footsteps, the draw hook) is d2s.c's; DOA2U's
 * shared effect helpers are d2s_fx_*.c's. Research and status:
 * docs/AQUARIUM_PORT.md; the method: docs/STAGE_IMPORT_GUIDE.md. Offline
 * only.
 *
 * DOA2U keeps the stage's state in a work block (aqWork, StageDataAddresses
 * [slot][2]); here it is host statics, filled from the player's DOA2.xbe:
 *   +0x45 variant   0, 1 in a Tag fight outside the flyby (2, the draw
 *                   budget's low-poly variant, is never picked on PC);
 *   +0x48 fade      the glass and shimmer fade (Tag partner on screen);
 *   +0x50 placements 65 x 0x2C (0x77E170): pos, x / y angles, object,
 *                   occluder, fog, blend, draw mode, fade flag, alpha;
 *   +0x54 path groups (fish schools), +0x5C jellyfish, +0x64 kelp,
 *   +0x6C cables, +0x70 UV scrolls; +0x58 actors / +0x60 the mover (morph).
 * The cosmetic randomness uses d2s_fx_rand (host), never the guest's
 * Random, so the fight's random stream is untouched. */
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
#include "aquarium.h"

#define TAG "[AQUARIUM]"
#define A_STAGE_BANK_INDEX   D2S_VA(0xC59865u)   /* StageBankIndex: the slot being drawn */
#define A_SLOT_FILES         D2S_VA(0x5A0D70u)   /* per slot {xpr, dat, ?} buffers */
#define A_WORLD_MATRIX       D2S_VA(0x5964B0u)
#define A_PAUSED             D2S_VA(0x5A27A0u)
#define A_TGT_X   D2S_VA(0x5A26C4u)
#define A_TGT_Y   D2S_VA(0x591F58u)
#define A_TGT_Z   D2S_VA(0x5964F4u)
#define A_GAME_MODE D2S_VA(0x5A2858u)   /* 0 attract, 1 menus (the Stage Select reel), 2+ modes */
#define A_TAG_MODE  D2S_VA(0xC59866u)   /* IsTagMode: DOA2U's IsTagBattle 0x87D49D */
/* DOA3's Player records 2 / 3 (the Tag partners): +0x52 shown. DOA2U's
 * "a partner actor is on screen" flag 0x8A8C7C (the tag throws' actor
 * 0x8A8C78 +4, set by StartTagPartnerWith*) is read here as either partner
 * record shown (docs/AQUARIUM_PORT.md: check by hand). */
#define A_PARTNER2_SHOWN (D2S_PLAYERS + 2u * 0x68u + 0x52u)
#define A_PARTNER3_SHOWN (D2S_PLAYERS + 3u * 0x68u + 0x52u)
/* D3D render states (DOA2U's ids; DOA3's caches are DOA2U's - 0x16A2F0) */
#define RS_BLENDENABLE   0x40304u
#define RS_COLORWRITE    0x40358u
#define RS_COLORWRITE_C  D2S_VA(0x1EB07Cu)      /* DOA2U 0x35536C */

/* ── DOA2.xbe's tables ────────────────────────────────────────────────── */
#define X_PLACEMENTS   0x77E170u   /* g_abAquariumPlacements: 65 x 0x2C */
#define N_PLACE        65
#define X_ALT_FOG      0x77EC9Cu   /* g_abAquariumAltFog: {mode, alpha, r, g, b, start, end, density} */
#define X_TEXANIM_A    0x77ECC0u   /* 32 u16 texture indices */
#define X_TEXANIM_B    0x77ED00u   /* 31 */
#define X_STOP_SE      0x77ED40u   /* 3 u16 emitters stopped on a reset */
#define X_UV_SCROLL    0x77ED48u   /* 8 x {u32 object, du, dv, u, v} */
#define X_KELP         0x77EDF0u   /* 5 x {x, y, z, w, phase a, phase b} */
#define X_PATH_VARIANTS 0x780378u  /* 3 x {groups, count} */
#define X_PATH_DEFPAR  0x77EEC8u   /* the default school parameters (19 dwords) */
#define X_JELLY_BASE   0x780440u   /* 10 x {x, y, z, w}: the jellyfish homes */
#define X_JELLY_PAR    0x780650u   /* thrust, settle, steer, gravity, max fall, damping */
#define X_CABLE_ENDS   0x7804E0u   /* 4 x 2 x {x, y, z, w} */
#define X_CABLE_SPRING 0x780560u   /* damping, pull, link, kick */
#define X_SHIMMER_ITEM 0x77EE88u   /* g_abAquariumShimmerItem: {.., +0x14 object 0x89, +0x18 texture 0x9A, +0x34 alpha} */

/* the objects Load flags (SetXPRObjectRenderFlags(.., 1, 0): blended, no
 * depth writes) */
static const uint16_t k_flag_objs[15] = { 0x89, 0x54, 4, 5, 6, 7, 8, 9, 10, 0xB, 0xF, 0x7E, 0x85, 0xD, 0xC };
/* Update's texture-frame animations: A on these (object ids from the
 * offsets into the slot's object table, aqWork+0x78) */
static const uint16_t k_texanim_a[9] = { 0xF, 0x72, 0x71, 0x74, 0x73, 0x76, 0x75, 0x77, 0x78 };
static const uint16_t k_texanim_b[2] = { 0xD, 3 };

static int s_ready;              /* aq_boot read the tables */
static D2SMat s_stage;           /* world, then (0, 1, 0) */
static int s_variant;            /* aqWork +0x45 */
static float s_fade = 1.0f, s_fade_speed = 0.2f;   /* +0x48, +0x4C */
static uint32_t s_frame;         /* 0xE3BA50 */
static int s_first;
static float s_last_eye[3], s_last_tgt[3];
static int s_cut;
static int s_parity;               /* aqWork +0x44: the frame's parity (double buffers) */

/* ── placements (aqWork +0x50) ─────────────────────────────────────────── */
typedef struct {
    float pos[3], rx, ry;
    int16_t obj;          /* -1: the dynamic layer */
    uint8_t occ, fog, blend, mode, fade;
    float a;
} Place;
static Place s_pl[N_PLACE];
static int s_cable_pl;           /* the placement whose alpha the cables take (object 0x5F) */

static int places_load(void)
{
    const uint8_t *b = (const uint8_t *)doa2u_xbe_at(X_PLACEMENTS, N_PLACE * 0x2Cu);
    int i;
    if (!b) return 0;
    for (i = 0; i < N_PLACE; i++, b += 0x2C) {
        Place *p = &s_pl[i];
        memcpy(p->pos, b, 12);
        memcpy(&p->rx, b + 0x10, 4);
        memcpy(&p->ry, b + 0x14, 4);
        memcpy(&p->obj, b + 0x20, 2);
        p->occ = b[0x22]; p->fog = b[0x23]; p->blend = b[0x24]; p->mode = b[0x25]; p->fade = b[0x26];
        p->a = 1.0f;
    }
    /* Aquarium_InitSwingCables: the first placement of object 0x5F, else 0 */
    s_cable_pl = 0;
    for (i = 0; i < N_PLACE; i++) if (s_pl[i].obj == 0x5F) { s_cable_pl = i; break; }
    return 1;
}

/* ── small helpers ─────────────────────────────────────────────────────── */
static float frand(void) { return (float)(int)d2s_fx_rand() * 3.0517578e-05f; }   /* Random * (1 / 32768) */
static void v3sub(const float *a, const float *b, float *o) { o[0] = a[0] - b[0]; o[1] = a[1] - b[1]; o[2] = a[2] - b[2]; }
static float v3dot(const float *a, const float *b) { return a[0] * b[0] + a[1] * b[1] + a[2] * b[2]; }
static float v3len(const float *a) { return sqrtf(v3dot(a, a)); }
static float v3dist(const float *a, const float *b) { float d[3]; v3sub(a, b, d); return v3len(d); }
/* Core::Math::Vectors::CrossProduct(a, b, out) 0x283AC0 */
static void v3cross(const float *a, const float *b, float *o)
{
    float x = a[1] * b[2] - a[2] * b[1], y = a[2] * b[0] - a[0] * b[2], z = a[0] * b[1] - a[1] * b[0];
    o[0] = x; o[1] = y; o[2] = z;
}
/* SetVectorLength 0x283B80 / Normalize */
static void v3setlen(float *v, float l)
{
    float n = v3len(v);
    if (n > 0.0f) { n = l / n; v[0] *= n; v[1] *= n; v[2] *= n; }
}
static void v3norm(float *v) { v3setlen(v, 1.0f); }
static void m_ident(D2SMat *m) { memset(m, 0, sizeof *m); m->m[0] = m->m[5] = m->m[10] = m->m[15] = 1.0f; }
/* MultiplyMatrices(dst, a, b) = a * b (row vectors) */
static void m_mul(const D2SMat *a, const D2SMat *b, D2SMat *o)
{
    D2SMat r;
    int i, j;
    for (i = 0; i < 4; i++)
        for (j = 0; j < 4; j++)
            r.m[i * 4 + j] = a->m[i * 4] * b->m[j] + a->m[i * 4 + 1] * b->m[4 + j] + a->m[i * 4 + 2] * b->m[8 + j] + a->m[i * 4 + 3] * b->m[12 + j];
    *o = r;
}
/* MultiplyWorkMatrixRH(x): W = x * W */
static void w_mul_rh(const D2SMat *x) { m_mul(x, &d2s_w, &d2s_w); }
static void at_stage(void) { d2s_w = s_stage; }
static float sin16(int32_t a) { return d2s_fx_sin16(a); }
static float cos16(int32_t a) { return d2s_fx_cos16(a); }

/* 0x355A0 IsCameraCut on the current camera: as kokuan.c, a move over 0.5
 * (eye or target) since the last frame */
static int camera_cut(void)
{
    float t[3], de = 0.0f, dt = 0.0f;
    int k, cut;
    t[0] = MEMF(A_TGT_X); t[1] = MEMF(A_TGT_Y); t[2] = MEMF(A_TGT_Z);
    for (k = 0; k < 3; k++) {
        de += (d2s_eye[k] - s_last_eye[k]) * (d2s_eye[k] - s_last_eye[k]);
        dt += (t[k] - s_last_tgt[k]) * (t[k] - s_last_tgt[k]);
    }
    cut = de > 0.25f || dt > 0.25f;
    memcpy(s_last_eye, d2s_eye, sizeof s_last_eye);
    memcpy(s_last_tgt, t, sizeof s_last_tgt);
    return cut;
}
/* FindNearestWallForFighter(0, .., x, z) 0x146230 <= 0: (x, z) is behind
 * the nearest wall. On Aquarium the walls ring the arena (glass r 9.44,
 * back wall z -10): behind one is outside the ground (DOA2U floor 15). */
static int behind_wall(float x, float z) { return doa2u_stage_floor_type(D2S_AQUARIUM, 0, x, z) > 14; }

/* the draw kinds onto DOA3's: opaque there and then, blended to the last
 * list (0x400, DrawObjectIfVisible). What DOA2U draws before the fighters'
 * hair (DrawObjectEx 0x100 and 0x700) goes through d2s_draw_ex: queued last,
 * the water, glass and light shafts were missing inside the hair's outline
 * (2026-12-23) */
static void put(uint32_t id, float a, int blended)
{
    if (id >= 0x280u || a <= 0.0f) return;
    if (!blended && a >= 1.0f) d2s_draw_opaque(id);
    else d2s_draw_alpha(id, a);
}

/* ── stage lights: Aquarium overrides ActiveLightDescs[3] (0xDF45A8) for
 * its fish and its actors, then puts it back. In the stage row's 20-dword
 * light entries (d2s_apply_lights(.., 0)) desc dwords 0, 6-10 are 0, 4-8. */
static void light3(int set, float a, float b, float c, uint32_t w)
{
    const D2SStageTables *t = d2s_tables(D2S_AQUARIUM);
    uint32_t l[80];
    if (!t || (d2s_dbg() & 0x800u)) return;
    memcpy(l, t->lights, sizeof l);
    if (set) {
        l[60] = 1;
        l[64] = d2s_f2u(a); l[65] = d2s_f2u(b); l[66] = d2s_f2u(c);
        l[67] = w; l[68] = 0;
    }
    d2s_apply_lights(l, 0);
}

/* ── texture-frame animation and UV scroll (Aquarium_Update) ───────────── */
typedef struct { uint32_t obj; float du, dv, u, v; } UvScroll;
static UvScroll s_uv[8];
static void uv_load(void)   /* Load: the table copied (its sums 0) */
{
    const uint8_t *b = (const uint8_t *)doa2u_xbe_at(X_UV_SCROLL, 8u * 20u);
    int i;
    memset(s_uv, 0, sizeof s_uv);
    for (i = 0; b && i < 8; i++) {
        memcpy(&s_uv[i].obj, b + i * 20, 4);
        memcpy(&s_uv[i].du, b + i * 20 + 4, 4);
        memcpy(&s_uv[i].dv, b + i * 20 + 8, 4);
        memcpy(&s_uv[i].u, b + i * 20 + 12, 4);
        memcpy(&s_uv[i].v, b + i * 20 + 16, 4);
    }
}
static void texanim_update(void)
{
    const uint16_t *a = (const uint16_t *)doa2u_xbe_at(X_TEXANIM_A, 64), *b = (const uint16_t *)doa2u_xbe_at(X_TEXANIM_B, 62);
    uint32_t ta, tb;
    int i;
    s_frame++;
    if (!a || !b) return;
    ta = d2s_tex_at(a[(s_frame >> 1) & 0x1Fu]);
    tb = d2s_tex_at(b[(s_frame >> 1) % 0x1Fu]);
    for (i = 0; i < 2; i++) if (tb) d2s_fx_set_texture(d2s_obj_at(k_texanim_b[i]), 1, tb);
    for (i = 0; i < 9; i++) if (ta) d2s_fx_set_texture(d2s_obj_at(k_texanim_a[i]), 1, ta);
}
static void uv_update(void)
{
    int i;
    for (i = 0; i < 8; i++) {
        UvScroll *s = &s_uv[i];
        uint32_t o = d2s_obj_at(s->obj & 0xFFFFu);
        float bu = 0.0f, bv = 0.0f;
        d2s_fx_uv_scroll(o, s->du, s->dv);
        s->u += s->du; s->v += s->dv;
        if (s->du > 0.0f) { if (s->u > 1.0f) bu = -1.0f; } else if (s->du < 0.0f && s->u < -1.0f) bu = 1.0f;
        if (s->dv > 0.0f) { if (s->v > 1.0f) bv = -1.0f; } else if (s->dv < 0.0f && s->v < -1.0f) bv = 1.0f;
        if (bu != 0.0f || bv != 0.0f) { d2s_fx_uv_scroll(o, bu, bv); s->u += bu; s->v += bv; }
    }
}

/* ── kelp (Aquarium_DrawKelpAndProps 0x223C10; phases +0x10 / +0x14 move
 * 0x91 / 0xDA a frame in Update) ──────────────────────────────────────── */
static struct { float p[4]; int32_t a, b; } s_kelp[5];
static void kelp_load(void)
{
    const float *k = (const float *)doa2u_xbe_at(X_KELP, 30u * 4u);
    int i;
    memset(s_kelp, 0, sizeof s_kelp);
    for (i = 0; k && i < 5; i++) {
        memcpy(s_kelp[i].p, k + i * 6, 16);
        memcpy(&s_kelp[i].a, k + i * 6 + 4, 4);
        memcpy(&s_kelp[i].b, k + i * 6 + 5, 4);
    }
}
static void kelp_draw(void)
{
    int order[5], i, j;
    float z[5];
    d2s_set_rs(RS_BLENDENABLE, 0); MEM32(D2S_VA(0x1EB05Cu)) = 0;
    at_stage();
    for (i = 0; i < 4; i++) put(0x59u + (uint32_t)i, 1.0f, 0);   /* 0x288C00(.., 0x702): cutouts */
    /* the strands sorted by their depth (DOA2U: a tree on the transformed z,
     * nearest... drawn in its order); they are alpha-tested and unblended, so
     * any order draws the same: back to front here */
    for (i = 0; i < 5; i++) {
        float w[3];
        d2s_to_world(&s_stage, s_kelp[i].p, w);
        z[i] = v3dist(w, d2s_eye);
        order[i] = i;
    }
    for (i = 1; i < 5; i++) for (j = i; j > 0 && z[order[j]] > z[order[j - 1]]; j--) { int t = order[j]; order[j] = order[j - 1]; order[j - 1] = t; }
    for (j = 0; j < 5; j++) {
        D2SMat sh;
        i = order[j];
        m_ident(&sh);
        sh.m[4] = sin16(s_kelp[i].a) * 0.125f + sin16(s_kelp[i].b) * 0.125f;   /* m21: x leans with y */
        d2s_w = d2s_world;
        w_mul_rh(&sh);
        d2s_w_translate(0.0f, 1.0f, 0.0f);
        d2s_w_translate(s_kelp[i].p[0], s_kelp[i].p[1], s_kelp[i].p[2]);
        put(0x58, 1.0f, 0);
    }
    d2s_set_rs(RS_BLENDENABLE, 0); MEM32(D2S_VA(0x1EB05Cu)) = 0;
}

/* ── fish schools (path groups: Aquarium_InitPathGroups 0x223F70,
 * _UpdatePathGroups 0x2243F0, _DrawPathGroups 0x225E00, the Catmull-Rom
 * _ComputeSplinePoint 0x223EC0 / FUN_002BFEE9) ─────────────────────────────
 * A group follows a closed path of n points ({x, y, z, flags}, byte +0xC
 * bit 1 the last); its t moves `speed` a frame. Fish 0 chases the group's
 * t, each other fish fish 0's, with its own lag, speeds and acceleration;
 * the followers drift about the path (offset, velocity) and wiggle (a y
 * turn of sin(phase) * 1092). The group fades out (0.1 a frame, 1 on a
 * cut) while the camera is behind a wall and the school is near the eye or
 * between the eye and a fighter. */
#define MAX_GROUPS 40
#define MAX_FISH   24
typedef struct {
    float m[16];          /* +0x00 its wiggle (translate the offset, turn y) */
    float off[4], vel[4]; /* +0x40, +0x50 */
    int32_t phase;        /* +0x60 */
    int leader;           /* +0x64: -1 the group's t, else fish 0's */
    float t, lag, cur, target, thr_lo, spd_a, thr_hi, spd_b, accel, lim, lim2, scale;   /* +0x68 .. +0x94 */
} Fish;
typedef struct {
    uint32_t path;        /* +0x00 (DOA2.xbe) */
    int n;                /* +0x04 points */
    float t, speed;       /* +0x08, +0x0C */
    int count;            /* +0x10 fish */
    uint32_t obj;         /* +0x14 */
    float fade;           /* +0x18 */
    float par[19];        /* +0x1C's table */
    Fish f[MAX_FISH];
} Group;
static Group s_grp[MAX_GROUPS];
static int s_ngrp;

static int path_count(uint32_t path)
{
    int n = 1;
    const uint8_t *p;
    while ((p = (const uint8_t *)doa2u_xbe_at(path + 0xCu + (uint32_t)(n - 1) * 16u, 1)) != NULL && !(p[0] & 2) && n < 256) n++;
    return n;
}
/* 0x223EC0: the Catmull-Rom point at t on n points */
static void spline(const Group *g, float t, float *o)
{
    const float *pts = (const float *)doa2u_xbe_at(g->path, (uint32_t)g->n * 16u);
    int idx[4], k;
    float fl = floorf(t), s, s2, s3, c0, c1, c2, c3;
    if (!pts || g->n < 1) { o[0] = o[1] = o[2] = 0.0f; return; }
    for (k = 0; k < 4; k++) {
        int i = (int)fl - 1 + k;
        while (i < 0) i += g->n;
        if (i >= g->n) i %= g->n;
        idx[k] = i;
    }
    s = t - fl; s2 = s * s; s3 = s * s2;
    c0 = (s2 * 2.0f - s3) - s; c1 = (s3 * 3.0f - s2 * 5.0f) + 2.0f; c2 = (s2 * 4.0f - s3 * 3.0f) + s; c3 = s3 - s2;
    for (k = 0; k < 3; k++)
        o[k] = (c0 * pts[idx[0] * 4 + k] + c1 * pts[idx[1] * 4 + k] + c2 * pts[idx[2] * 4 + k] + c3 * pts[idx[3] * 4 + k]) * 0.5f;
}
static void groups_init(void)
{
    uint32_t v[6], groups, n, i;
    int k;
    s_ngrp = 0;
    if (!doa2u_xbe_read(X_PATH_VARIANTS, v, sizeof v)) return;
    k = s_variant < 0 ? 0 : s_variant > 2 ? 2 : s_variant;
    groups = v[k * 2]; n = v[k * 2 + 1];
    for (i = 0; i < n && s_ngrp < MAX_GROUPS; i++) {
        uint32_t e[4];
        Group *g = &s_grp[s_ngrp];
        const float *p = g->par;
        int f;
        if (!doa2u_xbe_read(groups + i * 16u, e, sizeof e)) break;
        memset(g, 0, sizeof *g);
        if (!doa2u_xbe_read(e[3] ? e[3] : X_PATH_DEFPAR, g->par, sizeof g->par)) break;
        g->path = e[0];
        g->t = d2s_u2f(e[1]);
        g->speed = p[0];
        g->n = path_count(g->path);
        g->obj = e[2] & 0xFFFFu;
        g->fade = 1.0f;
        {
            int32_t lo, hi;
            memcpy(&lo, &p[0xF], 4); memcpy(&hi, &p[0x10], 4);
            g->count = lo;
            if (lo < hi) g->count += (int)d2s_fx_rand() % (hi - lo + 1);
        }
        if (g->count > MAX_FISH) g->count = MAX_FISH;
        if (g->count < 0) g->count = 0;
        for (f = 0; f < g->count; f++) {
            Fish *q = &g->f[f];
            memset(q->m, 0, sizeof q->m); q->m[0] = q->m[5] = q->m[10] = q->m[15] = 1.0f;
            q->phase = (int32_t)(d2s_fx_rand() << 1);
            q->scale = p[0x11];
            q->scale = frand() * (p[0x12] - p[0x11]) + q->scale;
            if (f == 0) {
                q->leader = -1;
                q->t = g->t;
                q->lag = 0.0f;
                q->thr_lo = p[5];
                q->thr_hi = (frand() * 0.4f + 0.8f) * (p[4] - p[5]) + p[5];
                q->cur = 0.0f;
                q->target = p[2];
                q->spd_a = p[2];
                q->spd_b = p[1];
                q->accel = p[3];
            } else {
                q->leader = 0;
                q->t = g->t - (float)f * p[0xB];
                q->lag = p[0xC];
                q->thr_lo = (float)f * p[0xB] + p[0xA];
                q->thr_hi = (frand() * 2.0f + 0.5f) * (p[9] - p[0xA]) + q->thr_lo;
                q->cur = 0.0f;
                q->target = p[7];
                q->spd_a = (frand() * 0.2f + 0.9f) * p[7];
                q->spd_b = (frand() * 0.8f + 0.6f) * p[6];
                q->accel = (frand() * 0.4f + 0.8f) * p[8];
                q->lim2 = p[0xE];
                q->lim = p[0xD];
                q->off[0] = (frand() * 2.0f - 1.0f) * p[0xE];
                q->off[1] = (frand() * 2.0f - 1.0f) * p[0xD];
                q->vel[0] = (frand() * 2.0f - 1.0f) * p[0xE] * 0.01f;
                q->vel[1] = (frand() * 2.0f - 1.0f) * p[0xD] * 0.01f;
            }
        }
        s_ngrp++;
    }
}
static void groups_update(void)
{
    int gi, f;
    D2SMat save = d2s_w;
    for (gi = 0; gi < s_ngrp; gi++) {
        Group *g = &s_grp[gi];
        float n = (float)g->n;
        if (g->n < 1) continue;
        g->t += g->speed;
        if (n <= g->t) g->t = fmodf(g->t, n);
        for (f = 0; f < g->count; f++) {
            Fish *q = &g->f[f];
            float d = (q->leader < 0 ? g->t : g->f[0].t) - q->t, diff, k, l;
            if (d < 0.0f) d += n;
            d = q->lag <= d ? d - q->lag : 0.0f;
            if (d < q->thr_lo) q->target = q->spd_a;
            if (d > q->thr_hi) q->target = q->spd_b;
            diff = q->target - q->cur;
            if (diff > 0.0f) q->cur += q->accel;
            else if (diff < 0.0f) q->cur -= q->accel;
            if ((q->target - q->cur) * diff < 0.0f) q->cur = q->target;
            q->t += q->cur;
            if (n <= q->t) q->t = fmodf(q->t, n);
            k = g->speed != 0.0f ? q->cur / g->speed : 0.0f;
            q->phase += (int32_t)(k * 1456.0f);
            q->off[0] += q->vel[0] * k; q->off[1] += q->vel[1] * k; q->off[2] += q->vel[2] * k; q->off[3] += q->vel[3] * k;
            l = v3len(q->off);
            if (q->lim < l && v3dot(q->off, q->vel) > 0.0f) {
                float a[3], r[3];
                memcpy(a, q->off, 12);
                v3setlen(a, -1.0f);
                r[0] = frand() * 2.0f - 1.0f;
                r[1] = frand() * 2.0f - 1.0f;
                r[2] = frand() * 2.0f - 1.0f;
                v3norm(r);
                a[0] += r[0]; a[1] += r[1]; a[2] += r[2];
                v3setlen(a, frand() * q->lim * 0.01f);
                memcpy(q->vel, a, 12);
            }
            m_ident(&d2s_w);
            d2s_w_translate(q->off[0], q->off[1], q->off[2]);
            d2s_w_rot_y((uint32_t)(int32_t)(sin16(q->phase) * 1092.0f));
            memcpy(q->m, d2s_w.m, 64);
        }
    }
    d2s_w = save;
}
/* Aquarium_SegmentWithinRadius 0x225960 (eye, r; EDI the fighter's point,
 * ESI the school's): the school lies between the eye and the fighter within
 * r of their line */
static int seg_within(const float *eye, const float *head, const float *c, float r)
{
    float a[3], b[3], e[3], t, p[3], l2;
    v3sub(head, eye, a); v3sub(c, eye, b);
    if (v3dot(a, b) < 0.0f) return 0;
    v3sub(c, head, e);
    if (v3dot(a, e) > 0.0f) return 0;
    l2 = v3dot(a, a);
    if (l2 <= 0.0f) return 0;   /* FUN_0002DF70 returns its input then: no hit */
    t = v3dot(a, b) / l2;
    p[0] = eye[0] + a[0] * t; p[1] = eye[1] + a[1] * t; p[2] = eye[2] + a[2] * t;
    return v3dist(p, c) <= r;
}
static void groups_draw(void)
{
    float rate = s_cut || s_first ? 1.0f : 0.1f, head[2][3];
    int gi, f, outside = behind_wall(d2s_eye[0], d2s_eye[2]);
    d2s_bone_pos(0, 0, head[0]);
    d2s_bone_pos(1, 0, head[1]);
    light3(1, 1.13f, 1.65f, 2.12f, 0x3E00u);   /* ApplyActiveLight(3) with 0xDF45A8's override */
    for (gi = 0; gi < s_ngrp; gi++) {
        Group *g = &s_grp[gi];
        float mid[3], first[3], last[3], r, a;
        int im = g->count / 2, il = g->count - 1, down = 0;
        if (g->count < 1) continue;
        if (im > 23) im = 23;
        if (il > 23) il = 23;
        if (il < 0) il = 0;
        spline(g, g->f[im].t, mid);
        spline(g, g->f[0].t, first);
        spline(g, g->f[il].t, last);
        r = v3dist(mid, last) * 1.4f;
        a = v3dist(mid, first) * 1.4f;
        if (r < a) r = a;
        if (outside) {
            if (v3dist(mid, d2s_eye) < r) down = 1;
            else if ((seg_within(d2s_eye, head[0], mid, r) || v3dist(mid, head[0]) < r) && d2s_fighter_shown(0)) down = 1;
            else if ((seg_within(d2s_eye, head[1], mid, r) || v3dist(mid, head[1]) < r) && d2s_fighter_shown(1)) down = 1;
        }
        g->fade += down ? -rate : rate;
        g->fade = g->fade > 1.0f ? 1.0f : g->fade < 0.0f ? 0.0f : g->fade;
        if (g->fade <= 0.0f) continue;
        for (f = 0; f < g->count; f++) {
            Fish *q = &g->f[f];
            float p[3], p2[3];
            D2SMat m, fm;
            spline(g, q->t, p);
            spline(g, q->t + 0.1f, p2);
            m_ident(&m);
            v3sub(p2, p, &m.m[8]);
            v3setlen(&m.m[8], q->scale);
            v3cross(&m.m[4], &m.m[8], &m.m[0]);   /* row 0 = (0, 1, 0) x dir */
            v3setlen(&m.m[0], q->scale);
            v3cross(&m.m[8], &m.m[0], &m.m[4]);
            v3setlen(&m.m[4], q->scale);
            m.m[12] = p[0]; m.m[13] = p[1]; m.m[14] = p[2];
            m.m[3] = m.m[7] = m.m[11] = 0.0f; m.m[15] = 1.0f;
            memcpy(fm.m, q->m, 64);
            d2s_w = d2s_world;
            w_mul_rh(&m);
            w_mul_rh(&fm);
            put(g->obj, g->fade < 1.0f ? g->fade : 1.0f, 0);
        }
    }
    light3(0, 0, 0, 0, 0);
}

/* ── jellyfish (Aquarium_InitFallingSprites 0x2249B0, _Update 0x224AD0,
 * _Draw 0x224CA0): 10 of object 0x28, additive. Each pulses (phase; a
 * push along its direction while cos(phase) < 0), sinks, and steers back
 * to its home while it falls. Not in variant 2. ───────────────────────── */
typedef struct { float pos[4], vel[4], dir[4], home[4]; int32_t phase; float scale; } Jelly;
static Jelly s_jelly[10];
static void jelly_init(void)
{
    const float *b = (const float *)doa2u_xbe_at(X_JELLY_BASE, 160);
    int i;
    for (i = 0; i < 10; i++) {
        Jelly *j = &s_jelly[i];
        uint32_t a, r;
        memset(j, 0, sizeof *j);
        if (b) memcpy(j->home, b + i * 4, 16);
        memcpy(j->pos, j->home, 16);
        j->dir[1] = 1.0f;
        j->phase = (int32_t)(d2s_fx_rand() << 1);
        a = d2s_fx_rand() << 1;
        r = d2s_fx_rand();
        j->pos[0] += sin16((int32_t)a) * (float)(int)r * 3.0517578e-05f;
        j->pos[2] += cos16((int32_t)a) * (float)(int)r * 3.0517578e-05f;
        j->pos[1] += frand() * 2.0f;
        j->scale = frand() + 1.0f;
    }
}
static void jelly_update(void)
{
    float k[6];
    int i;
    if (s_variant >= 2 || !doa2u_xbe_read(X_JELLY_PAR, k, sizeof k)) return;
    for (i = 0; i < 10; i++) {
        Jelly *j = &s_jelly[i];
        int32_t ph;
        j->vel[0] *= k[5]; j->vel[1] *= k[5]; j->vel[2] *= k[5];
        if (-k[4] < j->vel[1]) j->vel[1] -= k[3];
        j->pos[0] += j->vel[0]; j->pos[1] += j->vel[1]; j->pos[2] += j->vel[2]; j->pos[3] += j->vel[3];
        /* + 0x8000, the high half cleared, - 0x8000: -0x8000 .. 0x7FFF */
        ph = (int32_t)(((uint32_t)j->phase + 0x8000u) & 0xFFFFu) - 0x8000;
        j->pos[3] = 1.0f;
        if (cos16(ph) < 0.0f) {
            float d[4];
            j->phase = ph + 0x2D8;
            memcpy(d, j->dir, 16);
            v3setlen(d, k[0]);
            j->vel[0] += d[0]; j->vel[1] += d[1]; j->vel[2] += d[2]; j->vel[3] += d[3];
        } else {
            j->phase = ph + 0x91;
            if (j->vel[1] < 0.0f) {
                float s[3];
                s[0] = j->home[0] - j->pos[0]; s[1] = 1.0f; s[2] = j->home[2] - j->pos[2];
                v3setlen(s, k[2]);
                j->dir[0] += s[0]; j->dir[2] += s[2]; j->dir[1] = 1.0f;
                v3norm(j->dir);
            }
            if (j->home[1] - k[1] < j->pos[1] && j->phase > 0x4000) j->phase = 0x4000;
        }
        j->phase = (int32_t)((uint32_t)j->phase & 0xFFFFu);   /* the high half cleared again */
    }
}
static void jelly_draw(void)
{
    int i;
    if (s_variant >= 2) return;
    d2s_set_blend(0x302, 1);
    for (i = 0; i < 10; i++) {
        Jelly *j = &s_jelly[i];
        float s = ((sin16(j->phase) + 1.0f) * 0.5f + 1.0f) * 0.5f, c = sin16(j->phase);
        D2SMat m;
        m_ident(&m);
        memcpy(&m.m[4], j->dir, 16);
        v3cross(&m.m[4], &m.m[8], &m.m[0]);
        v3cross(&m.m[0], &m.m[4], &m.m[8]);
        v3setlen(&m.m[0], s * j->scale);
        v3setlen(&m.m[4], ((c - 1.0f) * -0.5f * 0.5f + 0.75f) * j->scale);
        v3setlen(&m.m[8], s * j->scale);
        memcpy(&m.m[12], j->pos, 12);
        m.m[3] = m.m[7] = m.m[11] = 0.0f; m.m[15] = 1.0f;
        d2s_w = m;   /* DOA2U: the matrix as it is (world space) */
        d2s_draw_ex(0x28, 0x700, 1.0f);   /* under SRCALPHA / ONE */
    }
    d2s_set_blend(0x302, 0x303);
}

/* ── cables (Aquarium_InitSwingCables 0x224E30, the swing in
 * _UpdateWallHitsAndCables 0x224EB0, _DrawSwingCables 0x2252F0): 4 cables
 * on the back wall, each a curve through its two ends and two mid points
 * swung on a circle (0.2) by two coupled springs; drawn as 6 pieces of
 * object 0x10 (FUN_0002DC70: Lagrange through knots 0, 0.33, 0.67, 1),
 * with the alpha of placement 62 (object 0x5F). ──────────────────────── */
typedef struct { float a[4], b[4]; float s0, s1, v0, v1; } Cable;
static Cable s_cab[4];
static void cables_init(void)
{
    const float *e = (const float *)doa2u_xbe_at(X_CABLE_ENDS, 128);
    int i;
    memset(s_cab, 0, sizeof s_cab);
    for (i = 0; e && i < 4; i++) { memcpy(s_cab[i].a, e + i * 8, 16); memcpy(s_cab[i].b, e + i * 8 + 4, 16); }
}
static void cable_kick(int c)
{
    float k = doa2u_xbe_f32(X_CABLE_SPRING + 12u);
    s_cab[c].v0 = 0.0f - (frand() + 0.5f) * k;
    s_cab[c].v1 = 0.0f - (frand() + 0.5f) * k;
}
static void cables_update(void)
{
    float k[4];
    int i;
    if (!doa2u_xbe_read(X_CABLE_SPRING, k, sizeof k)) return;
    for (i = 0; i < 4; i++) {
        Cable *c = &s_cab[i];
        float s0 = c->s0, v;
        v = (c->s1 - c->s0) * k[2] + c->v0 * k[0] + c->s0 * k[1];
        c->v0 = v; c->s0 += v;
        v = (s0 - c->s1) * k[2] + c->s1 * k[1] + c->v1 * k[0];
        c->v1 = v; c->s1 += v;
        if (c->s0 >= 1.0f) { if (c->v0 > 0.0f) c->v0 = 0.0f; c->s0 = 1.0f; }
        if (c->s0 <= -1.0f) { if (c->v0 < 0.0f) c->v0 = 0.0f; c->s0 = -1.0f; }
        if (c->s1 >= 1.0f) { if (c->v1 > 0.0f) c->v1 = 0.0f; c->s1 = 1.0f; }
        if (c->s1 <= -1.0f) { if (c->v1 < 0.0f) c->v1 = 0.0f; c->s1 = -1.0f; }
    }
}
/* FUN_0002DAA0: Lagrange through (0, y0), (a, y1), (b, y2), (1, y3) at t */
static float lagrange(const float *y, float a, float b, float t)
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
/* Aquarium_DrawObjectBetweenPoints 0x2251C0 */
static void piece(const float *a, const float *b, float alpha)
{
    D2SMat m;
    float up[3];
    m_ident(&m);
    v3sub(a, b, &m.m[0]);
    v3cross(&m.m[0], &m.m[4], up);
    v3cross(up, &m.m[0], &m.m[4]);
    v3norm(&m.m[0]); v3norm(&m.m[4]); v3norm(up);
    memcpy(&m.m[8], up, 12);
    m.m[12] = (a[0] + b[0]) * 0.5f; m.m[13] = (a[1] + b[1]) * 0.5f; m.m[14] = (a[2] + b[2]) * 0.5f;
    m.m[3] = m.m[7] = m.m[11] = 0.0f; m.m[15] = 1.0f;
    d2s_w = m;
    if (alpha >= 1.0f) put(0x10, 1.0f, 0);          /* DrawOpaqueObject */
    else if (alpha > 0.0f) put(0x10, alpha, 1);     /* DrawObjectIfVisible(.., a) */
}
static void cables_draw(void)
{
    float alpha = s_pl[s_cable_pl].a;
    int i, k, s;
    d2s_set_blend(0x302, 0x303);
    for (i = 0; i < 4; i++) {
        Cable *c = &s_cab[i];
        float p[4][3], prev[3], cur[3];
        for (k = 0; k < 3; k++) {
            p[0][k] = c->a[k];
            p[1][k] = (c->b[k] - c->a[k]) * 0.33f + c->a[k];
            p[2][k] = (c->b[k] - c->a[k]) * 0.67f + c->a[k];
            p[3][k] = c->b[k];
        }
        p[1][1] -= cos16((int32_t)(c->s0 * 13653.0f)) * 0.2f;
        p[1][2] += sin16((int32_t)(c->s0 * 13653.0f)) * 0.2f;
        p[2][1] -= cos16((int32_t)(c->s1 * 13653.0f)) * 0.2f;
        p[2][2] += sin16((int32_t)(c->s1 * 13653.0f)) * 0.2f;
        memcpy(prev, p[0], 12);
        for (s = 1; s < 6; s++) {
            float t = (float)s / 6.0f;
            for (k = 0; k < 3; k++) {
                float y[4] = { p[0][k], p[1][k], p[2][k], p[3][k] };
                cur[k] = lagrange(y, 0.33f, 0.67f, t);
            }
            piece(prev, cur, alpha);
            memcpy(prev, cur, 12);
        }
        piece(prev, p[3], alpha);
    }
}

/* ── wall hits (Aquarium_UpdateWallHitsAndCables 0x224EB0) ──────────────
 * A shown fighter with WallSplatState 1: on the back wall (z < -9) within a
 * cable's span the cable is kicked and record 0x1AC plays (emitter 0x371 at
 * (x, 2.72, z)); elsewhere on the back wall within |x| 4.5 record 0x1AD
 * (0x372), else 0x1AB. The sound is the core's splat SE (aq_splat_pick);
 * the cable kick is here, on DOA3's +0x40 edge. In the KO replay the
 * cables take each played record's pose (aq_replay): nothing is kicked. */
static int cable_at(float x)
{
    if (x > -3.25f && x < -2.26f) return 3;
    if (x > -1.74f && x < -0.75f) return 2;
    if (x > 0.75f && x < 1.74f) return 1;
    if (x > 2.26f && x < 3.25f) return 0;
    return -1;
}
int aq_splat_pick(int f)
{
    uint32_t p = D2S_PLAYERS + (uint32_t)f * 0x68u;
    float x = MEMF(p + 4u), z = MEMF(p + 0xCu);
    if (z >= -9.0f) return 0x1AB;
    if (cable_at(x) >= 0) return 0x1AC;
    if (x >= -4.5f && x <= 4.5f) return 0x1AD;
    return 0x1AB;
}
static uint8_t s_splat_prev[2];
static uint8_t s_rp_prev[2];   /* aq_replay's own +0x40 edge (record side) */
static void wall_hits(void)
{
    int f;
    for (f = 0; f < 2; f++) {
        uint32_t p = D2S_PLAYERS + (uint32_t)f * 0x68u;
        uint8_t v = MEM8(p + 0x40u);
        /* live fights only: a replay's cables are its records' (aq_replay) */
        if (!d2s_replay() && v == 1 && s_splat_prev[f] != 1 && d2s_fighter_shown(f) && MEMF(p + 0xCu) < -9.0f) {
            int c = cable_at(MEMF(p + 4u));
            if (c >= 0) cable_kick(c);
        }
        s_splat_prev[f] = v;
    }
}

/* ── the KO replay (GuestStage.replay, D2S_REPLAY_BYTES a record) ────────
 * DOA2U (Aquarium_ReplaySyncWallHits 0x225A70, from Aquarium_Update
 * 0x228AC0 before everything else) keeps the fighters' WallSplatState == 1
 * as bits 0 / 1 of the record's +0x44 (ReplayDataPtr, battle states INTRO /
 * FIGHT / KO) and in REPLAY forces WallSplatState 1 from the played record
 * (DAT_008a7edc +0x44), so Aquarium_UpdateWallHitsAndCables 0x224EB0 kicks
 * the cable again (with a fresh Random) and plays the hit's record; Update
 * then puts the saved WallSplatState back. Nothing else of Aquarium's reads
 * the replay (no time step, no seek flags 0x8A7BE1 / 0x8A7ED4), and its
 * +0x87 (raised at the replay's start) only stops its three SEs (0x77ED40):
 * Init runs from StageWorkReset 0x14C4A0 alone, on a slot change, so the
 * fish, animals, jellyfish and the mover swim on through the replay and the
 * cables go on from their KO swing.
 * Here the record keeps the cables' pose itself, so the replay shows the
 * fight's swing at every frame (STAGE_IMPORT_GUIDE rule 10): a swing from a
 * hit before the replay's window, a hit and its kick in one record (the
 * save runs after the update), a record played twice by the slowed replay
 * and a rewind all just show the recorded pose; nothing is kicked in the
 * replay. The Tag glass fade (+0x48) is kept too (DOA2U recomputes it from
 * the partner flag 0x8A8C7C, which DOA3's replay may not carry). Bytes:
 * 0-15 the cables' {s0, s1} x 32767 (int16), 16-19 the fade (float), 20
 * 1 = written, 21 / 22 the fighters' hit that frame (0, else 1 | (cable +
 * 1) << 1 | (record - 0x1AA) << 4, DOA2U's +0x44 bits with the cable and
 * the record aq_splat_pick chose; for the log, the core keeps stage SEs off
 * in replays). */
static struct { uint8_t b[D2S_REPLAY_BYTES]; int fed; } s_rp;
static int16_t q16(float v)
{
    v = v > 1.0f ? 1.0f : v < -1.0f ? -1.0f : v;
    return (int16_t)lrintf(v * 32767.0f);
}
void aq_replay(uint8_t *bytes, int play)
{
    int f, i;
    if (!s_ready) return;
    if (!play) {
        memset(bytes, 0, D2S_REPLAY_BYTES);
        for (i = 0; i < 4; i++) {
            int16_t s[2];
            s[0] = q16(s_cab[i].s0); s[1] = q16(s_cab[i].s1);
            memcpy(bytes + i * 4, s, 4);
        }
        memcpy(bytes + 16, &s_fade, 4);
        bytes[20] = 1;
        for (f = 0; f < 2; f++) {
            uint32_t p = D2S_PLAYERS + (uint32_t)f * 0x68u;
            uint8_t v = MEM8(p + 0x40u), code = 0;
            if (v == 1 && s_rp_prev[f] != 1 && d2s_fighter_shown(f)) {
                int c = MEMF(p + 0xCu) < -9.0f ? cable_at(MEMF(p + 4u)) : -1;
                code = (uint8_t)(1 | ((c + 1) << 1) | ((aq_splat_pick(f) - 0x1AA) << 4));
            }
            s_rp_prev[f] = v;
            bytes[21 + f] = code;
        }
        return;
    }
    if (!bytes[20]) return;
    memcpy(s_rp.b, bytes, D2S_REPLAY_BYTES);
    s_rp.fed = 1;
}
/* each draw of the replay, after Init and before the cables are drawn: the
 * played record's pose and fade (a record played twice gives the same) */
static void replay_apply(void)
{
    const uint8_t *b = s_rp.b;
    int i;
    if (!d2s_replay()) { s_rp.fed = 0; return; }
    if (!s_rp.fed) return;
    for (i = 0; i < 4; i++) {
        int16_t s[2];
        memcpy(s, b + i * 4, 4);
        s_cab[i].s0 = (float)s[0] / 32767.0f;
        s_cab[i].s1 = (float)s[1] / 32767.0f;
        s_cab[i].v0 = s_cab[i].v1 = 0.0f;   /* after the replay the swing goes on from this pose */
    }
    memcpy(&s_fade, b + 16, 4);
    if (!(s_fade >= 0.0f)) s_fade = 0.0f;
    if (s_fade > 1.0f) s_fade = 1.0f;
    if (d2s_test() && (b[21] || b[22])) {   /* testing: a recorded hit, once a record */
        static uint8_t s_last[D2S_REPLAY_BYTES];
        if (memcmp(s_last, b, D2S_REPLAY_BYTES)) {
            fprintf(stderr, TAG " replay record: hits %02X %02X, cables %.2f %.2f / %.2f %.2f / %.2f %.2f / %.2f %.2f, fade %.2f\n",
                    b[21], b[22], s_cab[0].s0, s_cab[0].s1, s_cab[1].s0, s_cab[1].s1, s_cab[2].s0, s_cab[2].s1, s_cab[3].s0, s_cab[3].s1, s_fade);
            fflush(stderr);
            memcpy(s_last, b, D2S_REPLAY_BYTES);
        }
    }
}

/* ── placements (Aquarium_Draw 0x228FF0) ─────────────────────────────── */
static void apply_fog(uint8_t which)
{
    const D2SStageTables *t = d2s_tables(D2S_AQUARIUM);
    const uint32_t *f = NULL;
    if (d2s_dbg() & 0x400u) return;
    if (which == 0xFF) f = t ? t->fog : NULL;
    else f = (const uint32_t *)doa2u_xbe_at(X_ALT_FOG + (uint32_t)which * 0x20u, 32);
    if (f) d2s_apply_fog(f);
}
static void dynamic_layer(void);
static void places_draw(int live)
{
    uint32_t sec = d2s_fx_dat_section(1), nocc = sec ? MEM32(sec + 0x10u) : 0;
    float fp[2][3], rate = s_cut || s_first ? 1.0f : 0.1f;
    int use[2], f, i;
    uint8_t fog = 0xFE;
    (void)live;
    for (f = 0; f < 2; f++) {   /* BoneWorldPositions: a fighter behind a wall is left out */
        d2s_bone_pos(f, 0, fp[f]);
        use[f] = d2s_fighter_shown(f) && !behind_wall(fp[f][0], fp[f][2]);
    }
    for (i = 0; i < N_PLACE; i++) {
        Place *p = &s_pl[i];
        float a;
        at_stage();
        if (p->obj == -1) {
            if (p->fog != fog) { apply_fog(p->fog); fog = p->fog; }
            d2s_set_blend(0x302, 0x303);
            dynamic_layer();
            continue;
        }
        if (p->occ != 0xFF) {
            int clear = 1;
            if (sec && p->occ < nocc && !(d2s_dbg() & 0x2000u))
                clear = d2s_occluder_clear(sec + MEM32(sec + 0x14u + (uint32_t)p->occ * 4u), &s_stage, fp, use);
            p->a += clear ? rate : -rate;
            p->a = p->a > 1.0f ? 1.0f : p->a < 0.0f ? 0.0f : p->a;
            if (p->a == 0.0f) continue;
        }
        if (p->fade && !(s_fade > 0.0f)) continue;
        d2s_w_translate(p->pos[0], p->pos[1], p->pos[2]);
        d2s_w_rot_y((uint32_t)(int32_t)(p->ry * 182.04445f));
        d2s_w_rot_x((uint32_t)(int32_t)(p->rx * 182.04445f));
        if (p->fog != fog) { apply_fog(p->fog); fog = p->fog; }
        d2s_set_blend(0x302, (p->blend & 0x7F) == 1 ? 1u : 0x303u);
        a = p->a;
        if (p->fade) a *= s_fade;
        if (p->blend & 0x80) a *= 0.99995f;
        {
            int blended = (p->blend & 0x7F) == 1 || (p->blend & 0x80);
            uint32_t id = (uint16_t)p->obj;
            switch (p->mode) {
            case 0: if (p->a < 1.0f) put(id, a, 1); else put(id, 1.0f, 0); break;   /* DrawOpaqueObject, or 3 */
            case 1: d2s_draw_ex(id, 0x100, a); break;                                  /* DrawObjectEx 0x100: before the hair */
            case 2: put(id, a, blended); break;                                        /* DrawObjectIfVisible */
            case 3: put(id, a, 1); break;                                              /* 0x400 */
            case 4: d2s_draw_ex(id, 0x700, a); break;                                  /* 0x700: now */
            case 5: if (p->a < 1.0f) put(id, a, 1); else put(id, 1.0f, 0); break;   /* 0x288C00 0x702, or 0x400 */
            default: break;
            }
        }
    }
    at_stage();
    cables_draw();
    d2s_set_blend(0x302, 0x303);
}

/* ── the actors, the mover and the shimmer: see below ─────────────────── */
static void actors_draw(void);
static void mover_draw(void);
static void shimmer_draw(void);
static void actors_update(void);
static void mover_update(void);
static void actors_reset(void);
static void mover_reset(void);
static void actors_load(void);
static void mover_load(void);
static int flyby(void);
static void shimmer_init(void);
static void aq_fx1(void);
static void shimmer_step(void);

/* Aquarium_Draw's entry 28 (object -1): the dynamic layer, under the
 * stage fog */
static void dynamic_layer(void)
{
    if (!(d2s_dbg() & 0x40u)) kelp_draw();     /* Aquarium_DrawKelpAndProps */
    if (!(d2s_dbg() & 0x80u)) groups_draw();   /* Aquarium_DrawPathGroups */
    actors_draw();                             /* Aquarium_DrawAnimActors */
    mover_draw();                              /* Aquarium_DrawPathMovers */
    jelly_draw();                              /* Aquarium_DrawFallingSprites */
    shimmer_draw();                            /* 0x27BE10 while +0x48 > 0 */
    d2s_set_blend(0x302, 0x303);
}

/* ── Init (0x225B50) ──────────────────────────────────────────────────── */
static int flyby(void) { return MEM8(A_GAME_MODE) == 1; }   /* the Stage Select reel (IsStageSelectFlybyRunning) */
static void stage_init(void)
{
    int i;
    for (i = 0; i < N_PLACE; i++) s_pl[i].a = 1.0f;
    s_fade = 1.0f;
    s_fade_speed = 0.2f;
    s_variant = 0;
    /* a Tag fight outside the flyby: variant 1. Variant 2 (and fade speed
     * 0.5) is DOA2U's draw budget (FUN_00116AD0 > 1000): never on PC. */
    if (MEM8(A_TAG_MODE) && !flyby()) s_variant = 1;
    for (i = 0; i < 5; i++) {
        s_kelp[i].a = (int32_t)(d2s_fx_rand() << 1);
        s_kelp[i].b = (int32_t)(d2s_fx_rand() << 1);
    }
    groups_init();
    actors_reset();
    jelly_init();
    for (i = 0; i < 4; i++) { s_cab[i].s0 = s_cab[i].s1 = s_cab[i].v0 = s_cab[i].v1 = 0.0f; }
    mover_reset();
    shimmer_init();
    memset(s_splat_prev, 0, sizeof s_splat_prev);
    memset(s_rp_prev, 0, sizeof s_rp_prev);
    s_first = 1;
    if (d2s_test()) {
        int nf = 0, g;
        for (g = 0; g < s_ngrp; g++) nf += s_grp[g].count;
        fprintf(stderr, TAG " init: variant %d, %d schools (%d fish), cable alpha from placement %d\n", s_variant, s_ngrp, nf, s_cable_pl);
        fflush(stderr);
    }
}

/* Load (0x2288A0, Lifecycle message 1): once a slot gets the files */
static void stage_load(void)
{
    int i;
    for (i = 0; i < N_PLACE; i++) s_pl[i].a = 1.0f;
    uv_load();
    kelp_load();
    cables_init();
    for (i = 0; i < 15; i++) d2s_fx_render_flags(d2s_obj_at(k_flag_objs[i]), 1, 0);
    actors_load();
    mover_load();
    s_frame = 0;
}

/* ── Update (0x228AC0): a frame that moves the stage on ───────────────── */
static void stage_update(void)
{
    texanim_update();
    uv_update();
    wall_hits();
    if (!d2s_replay()) cables_update();   /* a replay's pose is its record's (replay_apply) */
    for (int i = 0; i < 5; i++) { s_kelp[i].a += 0x91; s_kelp[i].b += 0xDA; }
    groups_update();
    actors_update();
    jelly_update();
    mover_update();
    shimmer_step();   /* 0x27ADC0 */
}

/* ── the core's entry points ─────────────────────────────────────────── */
int aq_boot(void)
{
    if (!places_load() || !doa2u_xbe_at(X_PATH_VARIANTS, 24) || !doa2u_xbe_at(X_JELLY_PAR, 24) || !doa2u_xbe_at(X_CABLE_ENDS, 128)) {
        fprintf(stderr, TAG " its tables could not be read from DOA2.xbe\n");
        fflush(stderr);
        return 0;
    }
    s_ready = 1;
    return 1;
}

/* Aquarium_UpdateAndDraw (0x2295F0) */
void aq_draw(int live)
{
    uint32_t slot = MEM8(A_STAGE_BANK_INDEX), xpr = MEM32(A_SLOT_FILES + slot * 12u);
    static uint32_t s_last_xpr;
    int partner, reset;
    if (!xpr || !s_ready) return;
    if (d2s_take_load(D2S_AQUARIUM)) s_last_xpr = 0;   /* rollback.490: loaded again at the same address */
    if (xpr != s_last_xpr) stage_load();
    /* the KO replay's start raises the round reset (d2s.c replay_start,
     * DOA2U's +0x87); Aquarium's +0x87 only stops its SEs (the core's
     * se_reset does), DOA2U runs no Init there (aq_replay's note): taken, not
     * run */
    reset = d2s_take_reset(D2S_AQUARIUM);
    if (reset && d2s_replay()) reset = 0;
    if (reset || xpr != s_last_xpr) { s_last_xpr = xpr; stage_init(); }
    replay_apply();   /* the KO replay: the played record's cables and fade */
    d2s_camera_update();
    d2s_push_matrix();
    d2s_m_copy_from_guest(&d2s_world, A_WORLD_MATRIX);
    if (live) {
        s_parity = !s_parity;   /* +0x44: the double buffers' frame */
        /* the fade: down while a Tag partner is on screen in a fight with both
         * fighters shown (no cutscene: DOA3's fight scene), else up 0.05 */
        partner = MEM8(A_PARTNER2_SHOWN) || MEM8(A_PARTNER3_SHOWN);
        if (d2s_replay() && s_rp.fed) {}   /* the record's fade (replay_apply) */
        else if (partner && MEM8(A_TAG_MODE) && d2s_live_fight() && d2s_fighter_shown(0) && d2s_fighter_shown(1)) s_fade -= s_fade_speed;
        else s_fade += 0.05f;
        s_fade = s_fade > 1.0f ? 1.0f : s_fade < 0.0f ? 0.0f : s_fade;
    }
    d2s_w = d2s_world;
    d2s_w_translate(0.0f, 1.0f, 0.0f);
    s_stage = d2s_w;
    s_cut = camera_cut();
    if (live) stage_update();
    places_draw(live);
    d2s_extra_effect(1, aq_fx1);
    if (d2s_test()) {
        static unsigned s_n;
        if (s_n++ % 600u == 0) {
            int g, on = 0;
            for (g = 0; g < s_ngrp; g++) on += s_grp[g].fade > 0.0f;
            fprintf(stderr, TAG " frame: variant %d, fade %.2f, eye %.1f %.1f %.1f, schools shown %d / %d, cables %.2f %.2f\n",
                    s_variant, s_fade, d2s_eye[0], d2s_eye[1], d2s_eye[2], on, s_ngrp, s_cab[0].s0, s_cab[0].s1);
            fflush(stderr);
        }
    }
    d2s_pop_matrix();
    s_first = 0;
}

/* The extra effects after the fighters (DOA2U's slot 1,
 * Aquarium_DrawDepthOccluder 0x223B80; slots 0, 3, 5 are stubbed): object
 * 0x56 drawn into depth only (COLORWRITEENABLE 0), stage space, before the
 * hair (d2s_extra_effect; it ran after the last list until 2026-12-23). */
static void aq_fx1(void)
{
    uint32_t saved;
    if (!s_ready || !d2s_objs || !d2s_obj_at(0x56)) return;
    saved = MEM32(RS_COLORWRITE_C);
    d2s_set_rs(RS_COLORWRITE, 0); MEM32(RS_COLORWRITE_C) = 0;
    d2s_w = d2s_world;
    d2s_w_translate(0.0f, 1.0f, 0.0f);
    d2s_draw_now(0x56, 1.0f);
    d2s_set_rs(RS_COLORWRITE, saved); MEM32(RS_COLORWRITE_C) = saved;
}

/* GetStageSurfaceType 0x14A4C0 gives 0 for 0x36: no stage surface */
int aq_surface(float x, float z)
{
    (void)x; (void)z;
    return 0;
}

/* ── the large animals (Aquarium_InitAnimActors 0x224770, _ResetAnimActors
 * 0x2248F0, _UpdateAnimActors 0x226310, _DrawAnimActors 0x226800) ───────
 * 4 rows (g_abAquariumAnimActors 0x780390, 0x2C each: u16 objects[4],
 * u16 dat sections[4], path, speed, wiggle speed (int), wiggle amplitude,
 * scale, fade radius, byte +0x28 the wiggle on x (else y), +0x29 rolls).
 * Each swims its own Catmull-Rom path (t += speed); its frame looks from
 * the wiggled point at t to the one 20 steps on, and the point 40 steps on,
 * in the animal's own space, picks the morph: keys 3 / 4 by its x (a turn),
 * keys 2 / 1 by its y (a climb), key 0 the rest (weights |x|, |y|,
 * 1 - |x| - |y|, each 2.5 x clamped to 1.5). A roll (rows 0-2) starts at
 * random (1 in 256 a frame) and runs 120 frames. Objects and morph blocks
 * are double buffered by the frame's parity (aqWork +0x44): slots 0 / 1
 * (the body and its caustic copy) on one frame, 2 / 3 on the next. The
 * caustic copy is drawn after the body, added, with its texture laid on
 * from above (texgen CAMERASPACEPOSITION through the inverse view and
 * (x, z) x 0.25: here written into its UVs) and TFACTOR up . row1 x 0.5. */
#define X_ACTORS 0x780390u
#define N_ACTORS 4
typedef struct {
    float m[16];              /* +0x00 */
    D2SFxMorph rt[4];         /* +0x40: slots {body, caustic} x parity */
    uint32_t obj[4];
    float t;                  /* +0xE0 */
    int32_t phase;            /* +0xE4 */
    int n;                    /* +0xEC path points */
    float roll;               /* +0xF0 */
    int8_t state;             /* +0xF4 */
    float fade;               /* +0xF8 */
    uint8_t row[0x2C];        /* +0xE8's row */
    int ok;
} Actor;
static Actor s_act[N_ACTORS];
static int s_nact;
static uint32_t s_act_xpr;
static float rowf(const Actor *a, unsigned o) { float v; memcpy(&v, a->row + o, 4); return v; }
static int32_t rowi(const Actor *a, unsigned o) { int32_t v; memcpy(&v, a->row + o, 4); return v; }
static void actor_spline(const Actor *a, float t, float *o)
{
    Group g;
    g.path = (uint32_t)rowi(a, 0x10);
    g.n = a->n;
    spline(&g, t, o);
}
/* Init 0x224770 (the load): the morph runtimes (PrepareMorphBlockRuntime
 * on the dat's apv block: its first entry, offsets from the section) */
static void actors_load(void)
{
    int i, k;
    memset(s_act, 0, sizeof s_act);
    for (i = 0; i < N_ACTORS; i++) {
        Actor *a = &s_act[i];
        if (!doa2u_xbe_read(X_ACTORS + (uint32_t)i * 0x2Cu, a->row, sizeof a->row)) return;
        a->n = path_count((uint32_t)rowi(a, 0x10));
        a->fade = 1.0f;
        a->ok = 1;
        for (k = 0; k < 4; k++) {
            uint16_t id, sec;
            uint32_t s, blk;
            memcpy(&id, a->row + k * 2, 2);
            memcpy(&sec, a->row + 8 + k * 2, 2);
            a->obj[k] = d2s_obj_at(id);
            s = d2s_fx_dat_section(sec);
            if (!s || MEM32(s) != 0x767061u || !a->obj[k]) { a->ok = 0; continue; }   /* "apv" */
            blk = s + MEM32(s + 8u);
            d2s_fx_morph_prepare(&a->rt[k], blk, a->obj[k], 0, s);
        }
    }
}
static void actors_reset(void)
{
    int32_t ph, step;
    int i;
    s_nact = s_variant <= 0 ? 4 : s_variant == 1 ? 2 : 0;
    ph = (int32_t)(d2s_fx_rand() << 1);
    step = (int32_t)(d2s_fx_rand() << 1);
    for (i = 0; i < s_nact; i++) {
        Actor *a = &s_act[i];
        a->t = 0.0f;
        a->roll = 0.0f;
        a->phase = ph;
        a->state = 0;
        a->fade = 1.0f;
        memset(a->m, 0, sizeof a->m); a->m[0] = a->m[5] = a->m[10] = a->m[15] = 1.0f;
        ph += step % 0x2AAA + 0x4000;
    }
}
/* the frame of 0x226310: z toward `to`, x = (0, 1, 0) x z, y = z x x */
static void look_frame(float *m, const float *from, const float *to)
{
    memset(m, 0, 64);
    m[5] = 1.0f;
    v3sub(to, from, &m[8]); v3norm(&m[8]);
    v3cross(&m[4], &m[8], &m[0]); v3norm(&m[0]);
    v3cross(&m[8], &m[0], &m[4]); v3norm(&m[4]);
    memcpy(&m[12], from, 12);
    m[15] = 1.0f;
}
static void actors_update(void)
{
    int i, k;
    for (i = 0; i < s_nact; i++) {
        Actor *a = &s_act[i];
        float p[4][3], fr[3][16], q[3][3], inv[16], l[3], x, y;
        if (!a->ok) continue;
        a->t += rowf(a, 0x14);
        a->phase += rowi(a, 0x18);
        if (!a->row[0x29]) { a->state = 0; a->roll = 0.0f; }
        else if (!a->state) {
            if ((d2s_fx_rand() & 0xFFu) == 0) { a->state = (d2s_fx_rand() & 2) ? -1 : 1; a->roll = 0.0f; }
        } else {
            a->roll += 0.008333334f;
            if (1.0f <= a->roll) { a->state = 0; a->roll = 0.0f; }
        }
        for (k = 0; k < 4; k++) actor_spline(a, (float)k * rowf(a, 0x14) * 20.0f + a->t, p[k]);
        for (k = 0; k < 3; k++) look_frame(fr[k], p[k], p[k + 1]);
        for (k = 0; k < 3; k++) {   /* the wiggle, in each frame */
            float s = sin16(a->phase + rowi(a, 0x18) * k * 0x14) * rowf(a, 0x1C), v[3];
            D2SMat m;
            v[0] = a->row[0x28] ? s : 0.0f; v[1] = a->row[0x28] ? 0.0f : s; v[2] = 0.0f;
            memcpy(m.m, fr[k], 64);
            d2s_to_world(&m, v, q[k]);
        }
        look_frame(a->m, q[0], q[1]);
        if (a->state) {
            int32_t ang = (int32_t)((cos16((int32_t)((a->roll * 180.0f + 180.0f) * 182.04445f)) + 1.0f) * 0.5f * 360.0f * 182.04445f);
            D2SMat save = d2s_w;
            if (a->state < 0) ang = 0x10000 - ang;
            memcpy(d2s_w.m, a->m, 64);
            d2s_w_rot_z((uint32_t)ang);
            memcpy(a->m, d2s_w.m, 64);
            d2s_w = save;
        }
        /* MirrorMatrixTranslation: the rigid inverse; the third point in it */
        memset(inv, 0, sizeof inv);
        for (k = 0; k < 3; k++) { inv[k * 4] = a->m[k]; inv[k * 4 + 1] = a->m[4 + k]; inv[k * 4 + 2] = a->m[8 + k]; }
        inv[12] = -(a->m[12] * a->m[0] + a->m[13] * a->m[1] + a->m[14] * a->m[2]);
        inv[13] = -(a->m[12] * a->m[4] + a->m[13] * a->m[5] + a->m[14] * a->m[6]);
        inv[14] = -(a->m[12] * a->m[8] + a->m[13] * a->m[9] + a->m[14] * a->m[10]);
        inv[15] = 1.0f;
        { D2SMat im; memcpy(im.m, inv, 64); d2s_to_world(&im, q[2], l); }
        x = l[0] * 2.5f; x = x > 1.5f ? 1.5f : x < -1.5f ? -1.5f : x;
        y = l[1] * 2.5f; y = y > 1.5f ? 1.5f : y < -1.5f ? -1.5f : y;
        for (k = 0; k < 4; k++) {
            D2SFxMorph *r = &a->rt[k];
            if (!r->block) continue;
            r->key_a = d2s_fx_morph_key(r, 0);
            r->key_b = d2s_fx_morph_key(r, x > 0.0f ? 3 : x < 0.0f ? 4 : 0);
            r->key_0 = d2s_fx_morph_key(r, y > 0.0f ? 2 : y < 0.0f ? 1 : 0);
            r->w_b = fabsf(x);
            r->w_0 = fabsf(y);
            r->w_a = (1.0f - r->w_b) - r->w_0;
            r->dirty = 1;
        }
    }
}
/* the caustic copy's texture coordinates: the texgen's (x, z) x 0.25 of
 * each vertex in the world (DOA2U: camera-space position through the
 * inverse view, D3DTS_TEXTURE0 (0.25, 0, 0 / 0, 0, 0.25 / 0, 0.25, 0)) */
static void caustic_uvs(const D2SFxMorph *r, const D2SMat *w)
{
    int32_t lay[4][3];
    uint32_t vb = 0, nv, data, i, stride, at;
    unsigned k = r->stream;
    if (k > 3 || !doa2u_xbe_read(0x7AFF68u, lay, sizeof lay)) return;
    nv = d2s_fx_stream_vb(r->model, k, &vb);
    if (!nv || !vb || nv > 0x10000u) return;
    data = MEM32(vb + 4u) & 0x03FFFFFFu;
    stride = (uint32_t)(lay[k][0] + lay[k][1] + lay[k][2]) * 4u;
    at = (uint32_t)(lay[k][0] + lay[k][1]) * 4u;
    if (!data || !stride || stride > 0x100u || lay[k][0] < 3) return;
    for (i = 0; i < nv; i++) {
        uint32_t v = data + i * stride;
        float p[3], o[3];
        p[0] = MEMF(v); p[1] = MEMF(v + 4u); p[2] = MEMF(v + 8u);
        d2s_to_world(w, p, o);
        MEMF(v + at) = o[0] * 0.25f;
        MEMF(v + at + 4u) = o[2] * 0.25f;
    }
}
static void actors_draw(void)
{
    float rate = s_cut || s_first ? 1.0f : 0.1f, head[2][3];
    int i, par = s_parity;
    if (!s_nact) return;
    d2s_bone_pos(0, 0, head[0]);
    d2s_bone_pos(1, 0, head[1]);
    light3(1, 0.78f, 0.78f, 0.82f, 0x3200u);
    for (i = 0; i < s_nact; i++) {
        Actor *a = &s_act[i];
        const float *pos = &a->m[12];
        float r = rowf(a, 0x24), sc = rowf(a, 0x20), d;
        D2SFxMorph *body = &a->rt[par * 2], *cau = &a->rt[par * 2 + 1];
        D2SMat w;
        if (!a->ok) continue;
        if (v3dist(d2s_eye, pos) < r ||
            (seg_within(d2s_eye, head[0], pos, r) && d2s_fighter_shown(0)) ||
            (seg_within(d2s_eye, head[1], pos, r) && d2s_fighter_shown(1))) a->fade -= rate;
        else a->fade += rate;
        a->fade = a->fade > 1.0f ? 1.0f : a->fade < 0.0f ? 0.0f : a->fade;
        if (!(a->fade > 0.0f)) continue;
        memcpy(w.m, a->m, 64);
        d2s_w = w;
        d2s_w_scale3(sc, sc, sc);
        w = d2s_w;
        /* DOA2U skips an animal off screen (TestSphereVisibility on the
         * object's sphere); DOA3's converted object keeps no sphere there, so
         * the morph is applied whatever the view (the draw culls) */
        if (body->dirty) d2s_fx_morph_apply(body);
        if (cau->dirty) { d2s_fx_morph_apply(cau); caustic_uvs(cau, &w); }
        {   /* the slots' objects are ids: find the body's */
            uint16_t id;
            memcpy(&id, a->row + par * 4, 2);
            d2s_w = w;
            if (a->fade < 1.0f) put(id, a->fade, 1); else put(id, 1.0f, 0);
        }
        d = a->m[5];   /* (0, 1, 0) . row 1 */
        d = d > 1.0f ? 1.0f : d < 0.0f ? 0.0f : d;
        if (d * 0.5f > 0.0f && 1.0f <= a->fade) {
            uint16_t id;
            memcpy(&id, a->row + par * 4 + 2, 2);
            d2s_set_blend(0x302, 1);
            d2s_w = w;
            /* TFACTOR (d x 0.5 grey) x the texture, alpha the texture's:
             * here the alpha multiplier carries the factor (ZBias 1 is not
             * carried; docs/AQUARIUM_PORT.md) */
            d2s_draw_ex(id, 0x700, d * 0.5f);
            d2s_set_blend(0x302, 0x303);
        }
    }
    light3(0, 0, 0, 0, 0);
}

/* ── the large swimmer far outside (Aquarium_InitPathMovers 0x225530,
 * _ResetPathMovers 0x2255E0, _UpdatePathMovers 0x226D50, _DrawPathMovers
 * 0x2257E0; g_dwAquariumMover 0x780620 {waypoints 0x780570, 11, u16
 * objects 0x32 / 0x33, u16 dat sections 0x12 / 0x13, its own address (the
 * {waypoints, count} pair), damping, slow damping, glide damping, thrust,
 * turn push, rest speed, top speed}). A 16-state machine: drift (0), steer
 * along the waypoints (1, 15), accelerate (2), cruise (3), slow (4, 5),
 * pitch up (6, 14), pick a turn toward the next waypoint (7) and the turns
 * (8-13: right, left, the sides, up, down), each driving a morph (mode
 * 0-4 x weight) on its double-buffered object. Off in a Tag fight and in
 * the flyby (and over DOA2U's draw budget: never on PC). ─────────────── */
#define X_MOVER 0x780620u
typedef struct {
    D2SFxMorph rt[2];      /* +0x00 / +0x28 (objects +0x24 / +0x4C) */
    uint32_t obj[2];
    uint16_t id[2];
    float pos[4], vel[4], tgt[4];   /* +0x50, +0x60, +0x70 */
    int32_t yaw, pitch;             /* +0x80, +0x84 */
    float dir[3], cp;               /* +0x88 .. +0x94 */
    uint8_t state, mode;            /* +0x98, +0xA0 */
    float t, w;                     /* +0x9C, +0xA4 */
    int idx;                        /* +0xAC */
    float k[12];                    /* g_dwAquariumMover [5..] */
    uint32_t pts; int npts;
    int ok;
} Mover;
static Mover s_mv;
static int s_nmv;
static int32_t fixed_atan2(float y, float x)   /* Core::Math::Trig::FixedAtan2(y, x): 0x10000 a turn */
{
    return (int32_t)(atan2((double)y, (double)x) * (65536.0 / 6.283185307179586));
}
static int32_t wrap16(int32_t d) { return (int32_t)(((uint32_t)(d - 0x8000) & 0xFFFFu)) - 0x8000; }
static void mv_dir(void)
{
    float sp = sin16(s_mv.pitch), cp = cos16(s_mv.pitch);
    s_mv.dir[1] = sp; s_mv.cp = cp;
    s_mv.dir[0] = sin16(s_mv.yaw) * cp;
    s_mv.dir[2] = cos16(s_mv.yaw) * cp;
}
static void mv_wp(int i, float *o)
{
    const float *p = (const float *)doa2u_xbe_at(s_mv.pts + (uint32_t)i * 16u, 16);
    if (p) memcpy(o, p, 16); else memset(o, 0, 16);
}
static void mover_load(void)
{
    uint32_t t[17];
    int k;
    memset(&s_mv, 0, sizeof s_mv);
    if (!doa2u_xbe_read(X_MOVER, t, sizeof t)) return;
    s_mv.pts = t[0];
    s_mv.npts = (int)t[1];
    memcpy(s_mv.k, &t[5], sizeof s_mv.k);
    s_mv.ok = s_mv.npts > 0;
    for (k = 0; k < 2; k++) {
        uint16_t sec = (uint16_t)(t[3] >> (16 * k));
        uint32_t s = d2s_fx_dat_section(sec);
        s_mv.id[k] = (uint16_t)(t[2] >> (16 * k));
        s_mv.obj[k] = d2s_obj_at(s_mv.id[k]);
        if (!s || MEM32(s) != 0x767061u || !s_mv.obj[k]) { s_mv.ok = 0; continue; }
        d2s_fx_morph_prepare(&s_mv.rt[k], s + MEM32(s + 8u), s_mv.obj[k], 0, s);
    }
}
static void mv_keys_default(void)
{
    int k;
    for (k = 0; k < 2; k++) {
        D2SFxMorph *r = &s_mv.rt[k];
        if (!r->block) continue;
        r->key_a = r->key_b = r->key_0 = d2s_fx_morph_key(r, 1);
        r->w_a = 1.0f; r->w_b = 0.0f; r->w_0 = 0.0f;
        r->dirty = 1;
    }
}
static void mover_reset(void)
{
    float n[4];
    s_nmv = 0;
    if (!s_mv.ok) return;
    s_mv.state = 0; s_mv.t = 0.0f; s_mv.mode = 0; s_mv.w = 0.0f; s_mv.idx = 0;
    mv_wp(0, s_mv.pos);
    memcpy(s_mv.tgt, s_mv.pos, 16);
    s_mv.vel[0] = s_mv.vel[1] = s_mv.vel[2] = 0.0f;
    s_mv.idx = (s_mv.idx + 1) % s_mv.npts;
    mv_wp(s_mv.idx, n);
    s_mv.pitch = 0x2AAA;
    s_mv.yaw = fixed_atan2(n[0] - s_mv.pos[0], n[2] - s_mv.pos[2]);
    mv_dir();
    mv_keys_default();
    /* off in Tag and in the flyby (DOA2U also over its draw budget) */
    s_nmv = (MEM8(A_TAG_MODE) || flyby()) ? 0 : 1;
}
/* the eased step of the steering states: (c1 - c0) / (1 - c0) of the way */
static float mv_ease(float step)
{
    float c0 = (cos16((int32_t)((s_mv.t + 1.0f) * 180.0f * 182.04445f)) + 1.0f) * 0.5f, c1, r;
    s_mv.t += step;
    s_mv.t = s_mv.t > 1.0f ? 1.0f : s_mv.t < 0.0f ? 0.0f : s_mv.t;
    c1 = (cos16((int32_t)((s_mv.t + 1.0f) * 180.0f * 182.04445f)) + 1.0f) * 0.5f;
    r = 1.0f - c0;
    return r > 0.0f ? (c1 - c0) / r : -1.0f;
}
static void mv_steer(float step)   /* states 1, 2, 15: toward the waypoint */
{
    float d[3], h, f;
    int32_t pt, yt;
    v3sub(s_mv.tgt, s_mv.pos, d);
    h = sqrtf(d[0] * d[0] + d[2] * d[2]);
    pt = fixed_atan2(d[1], h);
    yt = fixed_atan2(d[0], d[2]);
    if ((f = mv_ease(step)) >= 0.0f) {
        int32_t dp = wrap16(pt - s_mv.pitch), dy = wrap16(yt - s_mv.yaw);
        s_mv.pitch += (int32_t)((float)dp * f);
        s_mv.yaw += (int32_t)((float)dy * f);
        mv_dir();
    }
}
static void mv_level(float step)   /* states 6, 14: the pitch to 0x38E3 */
{
    float f;
    if ((f = mv_ease(step)) >= 0.0f) {
        s_mv.pitch += (int32_t)(f * (float)wrap16(0x38E3 - s_mv.pitch));
        mv_dir();
    }
}
static void mv_advance_wp(void)    /* states 1, 15: the next waypoint within 4 */
{
    if (v3dist(s_mv.pos, s_mv.tgt) < 4.0f) {
        float p[4];
        mv_wp(s_mv.idx, p);
        if (s_mv.tgt[0] == p[0] && s_mv.tgt[1] == p[1] && s_mv.tgt[2] == p[2]) {
            s_mv.idx = (s_mv.idx + 1) % s_mv.npts;
            mv_wp(s_mv.idx, p);
        }
        memcpy(s_mv.tgt, p, 16);
    }
}
static void mv_damp(float k) { s_mv.vel[0] *= k; s_mv.vel[1] *= k; s_mv.vel[2] *= k; }
static float mv_tick(float step) { s_mv.t += step; s_mv.t = s_mv.t > 1.0f ? 1.0f : s_mv.t < 0.0f ? 0.0f : s_mv.t; return s_mv.t; }
static void mv_side(float a[3]) { memcpy(a, s_mv.dir, 12); a[1] = 0.0f; v3setlen(a, s_mv.k[4]); }
static void mover_update(void)
{
    float *k = s_mv.k, l;
    int done = 0, end = 0;   /* end: LAB_0022865F (t, mode, weight 0) */
    if (!s_nmv) return;
    s_mv.pos[0] += s_mv.vel[0]; s_mv.pos[1] += s_mv.vel[1]; s_mv.pos[2] += s_mv.vel[2]; s_mv.pos[3] += s_mv.vel[3];
    mv_damp(k[0]);
    if ((l = v3len(s_mv.vel)) > k[6]) v3setlen(s_mv.vel, k[6]);
    switch (s_mv.state) {
    case 0:
        mv_tick(0.008333334f);
        s_mv.mode = 0;
        s_mv.w = 0.125f - cos16((int32_t)(s_mv.t * 360.0f * 182.04445f)) * 0.125f;
        if (1.0f <= s_mv.t) {
            s_mv.t = 0.0f;
            if (3.0f <= v3dist(s_mv.pos, s_mv.tgt)) { s_mv.state = 6; end = 1; }
            else if (d2s_fx_rand() & 3u) { s_mv.state = 1; end = 1; }
        }
        done = 1;
        break;
    case 1: case 15:
        mv_advance_wp();
        mv_steer(s_mv.state == 1 ? 0.008333334f : 0.016666668f);
        if (s_mv.state == 15) { s_mv.mode = 0; s_mv.w = (cos16((int32_t)(s_mv.t * 180.0f * 182.04445f)) + 1.0f) * 0.5f; }
        if (1.0f <= s_mv.t) { s_mv.state = 2; end = 1; }
        done = 1;
        break;
    case 2:
        mv_steer(0.016666668f);
        mv_damp(k[1]);
        s_mv.vel[0] += s_mv.dir[0] * k[3]; s_mv.vel[1] += s_mv.dir[1] * k[3]; s_mv.vel[2] += s_mv.dir[2] * k[3];
        s_mv.mode = 0;
        s_mv.w = (cos16((int32_t)((s_mv.t + 1.0f) * 180.0f * 182.04445f)) + 1.0f) * 0.5f;
        if (1.0f <= s_mv.t) { s_mv.state = 3; s_mv.t = 0.0f; s_mv.mode = 0; s_mv.w = 1.0f; }
        done = 1;
        break;
    case 3:
        s_mv.mode = 0; s_mv.w = 1.0f;
        if (5.0f <= v3dist(s_mv.pos, s_mv.tgt)) {
            if (v3len(s_mv.vel) < k[5]) { s_mv.state = 5; s_mv.t = 0.0f; s_mv.mode = 0; s_mv.w = 1.0f; }
        } else {
            s_mv.t = 0.0f; s_mv.state = 0xE; s_mv.mode = 0; s_mv.w = 1.0f;
            if ((d2s_fx_rand() & 7u) < 5u) s_mv.state = 0xF;
        }
        done = 1;
        break;
    case 4:
        mv_tick(0.016666668f);
        mv_damp(k[1]);
        s_mv.mode = 0;
        s_mv.w = (cos16((int32_t)(s_mv.t * 180.0f * 182.04445f)) + 1.0f) * 0.5f;
        if (1.0f <= s_mv.t) {
            s_mv.state = 6; s_mv.t = 0.0f; s_mv.mode = 0; s_mv.w = 0.0f;
            if ((d2s_fx_rand() & 3u) == 0) s_mv.state = 1;
        }
        done = 1;
        break;
    case 5:
        mv_tick(0.016666668f);
        s_mv.mode = 0;
        s_mv.w = (cos16((int32_t)(s_mv.t * 180.0f * 182.04445f)) + 1.0f) * 0.5f;
        if (1.0f <= s_mv.t) {
            float d[3];
            s_mv.state = 2; s_mv.t = 0.0f; s_mv.mode = 0; s_mv.w = 0.0f;
            v3sub(s_mv.tgt, s_mv.pos, d);
            if (v3dot(d, s_mv.dir) < 0.0f) s_mv.state = 1;
        }
        done = 1;
        break;
    case 6:
        mv_level(0.016666668f);
        mv_damp(k[2]);
        break;
    case 7:
        if (2.0f <= v3dist(s_mv.pos, s_mv.tgt)) {
            /* the target in the swimmer's yaw frame: the largest axis picks */
            float sy = sin16(s_mv.yaw), cy = cos16(s_mv.yaw), r0[3], r1[3], r2[3], d[3], x, y, z;
            r2[0] = sy; r2[1] = 0.0f; r2[2] = cy;
            r0[0] = cy; r0[1] = 0.0f; r0[2] = -sy;
            v3cross(r2, r0, r1);
            v3sub(s_mv.tgt, s_mv.pos, d);
            x = v3dot(d, r0); y = v3dot(d, r1); z = v3dot(d, r2);
            if (fabsf(z) <= fabsf(x)) {
                if (fabsf(x) < fabsf(y)) s_mv.state = y <= 0.0f ? 0xD : 0xC;
                else s_mv.state = x <= 0.0f ? 0xB : 10;
            } else if (fabsf(z) < fabsf(y)) s_mv.state = y <= 0.0f ? 0xD : 0xC;
            else s_mv.state = z <= 0.0f ? 9 : 8;
        } else {
            static const uint8_t pick[7] = { 8, 9, 10, 0xB, 0xC, 0xD, 1 };
            int r = (int)(d2s_fx_rand() % 12u);
            s_mv.state = r < 7 ? pick[r] : 0;
        }
        end = 1;
        done = 1;
        break;
    case 8: case 9: case 10: case 11: {
        static const uint8_t modes[4] = { 2, 1, 4, 3 };
        float a[3];
        mv_tick(0.008333334f);
        s_mv.mode = modes[s_mv.state - 8];
        s_mv.w = 0.5f - cos16((int32_t)(s_mv.t * 360.0f * 182.04445f)) * 0.5f;
        mv_damp(k[2]);
        if (s_mv.t < 0.5f) {
            mv_side(a);
            switch (s_mv.state) {
            case 8: s_mv.vel[0] += a[0]; s_mv.vel[2] += a[2]; break;
            case 9: s_mv.vel[0] -= a[0]; s_mv.vel[2] -= a[2]; break;
            case 10: s_mv.vel[0] += a[2]; s_mv.vel[2] += -a[0]; break;
            default: s_mv.vel[0] += -a[2]; s_mv.vel[2] += a[0]; break;
            }
        }
        break;
    }
    case 12:
        mv_tick(0.008333334f);
        s_mv.mode = 0;
        s_mv.w = 0.25f - cos16((int32_t)(s_mv.t * 360.0f * 182.04445f)) * 0.25f;
        mv_damp(k[2]);
        if (s_mv.t < 0.5f) s_mv.vel[1] += k[4] * 0.5f;
        break;
    case 13:
        mv_tick(0.008333334f);
        s_mv.w = 0.0f; s_mv.mode = 0;
        mv_damp(k[2]);
        if (s_mv.t < 0.5f) s_mv.vel[1] -= k[4] * 0.5f;
        if (1.0f <= s_mv.t) { s_mv.state = 7; end = 1; }
        done = 1;
        break;
    case 14:
        mv_level(0.011111111f);
        mv_damp(k[1]);
        s_mv.mode = 0;
        s_mv.w = (cos16((int32_t)(s_mv.t * 180.0f * 182.04445f)) + 1.0f) * 0.5f;
        break;
    default:
        done = 1;
        break;
    }
    if (!done && 1.0f <= s_mv.t) { s_mv.state = 7; end = 1; }   /* the states that break out */
    if (end) { s_mv.t = 0.0f; s_mv.mode = 0; s_mv.w = 0.0f; }
    {   /* the morph by mode and weight (caseD_10) */
        int j;
        for (j = 0; j < 2; j++) {
            D2SFxMorph *r = &s_mv.rt[j];
            float w = s_mv.w;
            int set = 1;
            if (!r->block) continue;
            r->key_a = r->key_b = r->key_0 = d2s_fx_morph_key(r, 1);
            r->w_a = 1.0f; r->w_b = 0.0f; r->w_0 = 0.0f;
            switch (s_mv.mode) {
            case 0:
                if (w < 0.25f) { r->key_b = d2s_fx_morph_key(r, 2); r->w_b = w * 4.0f; r->w_a = 1.0f - r->w_b; }
                else if (w < 0.5f) { r->key_b = d2s_fx_morph_key(r, 3); r->w_b = (w - 0.25f) * 4.0f; r->key_0 = d2s_fx_morph_key(r, 2); r->w_0 = 1.0f - r->w_b; r->w_a = 0.0f; }
                else if (w < 0.75f) { r->key_b = d2s_fx_morph_key(r, 4); r->w_b = (w - 0.5f) * 4.0f; r->key_0 = d2s_fx_morph_key(r, 3); r->w_0 = 1.0f - r->w_b; r->w_a = 0.0f; }
                else if (w <= 1.0f) { r->key_b = d2s_fx_morph_key(r, 5); r->w_b = (w - 0.75f) * 4.0f; r->key_0 = d2s_fx_morph_key(r, 4); r->w_0 = 1.0f - r->w_b; r->w_a = 0.0f; }
                break;
            case 1: case 2: case 3: case 4:
                r->key_b = d2s_fx_morph_key(r, 6 + s_mv.mode);   /* keys 7-10 (+0x38 .. +0x50) */
                r->w_b = w; r->w_a = 1.0f - w;
                break;
            default: set = 0; break;
            }
            if (set) r->dirty = 1;
        }
    }
}
static void mover_draw(void)
{
    float sp, cp, sy, cy;
    D2SMat m;
    int par = s_parity;
    if (!s_nmv || !s_mv.ok) return;
    sp = sin16(s_mv.pitch); cp = cos16(s_mv.pitch); sy = sin16(s_mv.yaw); cy = cos16(s_mv.yaw);
    m_ident(&m);
    m.m[8] = sy * cp; m.m[9] = sp; m.m[10] = cy * cp;
    m.m[0] = cy; m.m[1] = 0.0f; m.m[2] = -sy;
    v3cross(&m.m[8], &m.m[0], &m.m[4]);
    memcpy(&m.m[12], s_mv.pos, 12);
    m.m[3] = m.m[7] = m.m[11] = 0.0f; m.m[15] = 1.0f;
    d2s_w = m;   /* DOA2U: the matrix as it is (world space) */
    if (s_mv.rt[par].dirty) d2s_fx_morph_apply(&s_mv.rt[par]);
    put(s_mv.id[par], 1.0f, 0);
}

/* ── the shimmer (Aquarium_CreateShimmer 0x225D90 / Init: FUN_0027AED0 with
 * g_dwAquariumShimmerParams 0x77EE68, scroll (0, -0.00075), tiling (0.5,
 * 0.5); stepped each frame (0x27ADC0); drawn in the dynamic layer while the
 * fade +0x48 > 0: the dome object 0x89 (item 0x77EE88) through the
 * distorted frame, alpha the fade. The engine is d2s_fx_shimmer.c. ───── */
#define X_SHIMMER_PARAMS 0x77EE68u
static D2SFxShimmer s_sh;
static D2SFxShimmerItem s_sh_item;
static int s_sh_ok = -1;
static int shimmer_ok(void)
{
    if (s_sh_ok < 0) {
        s_sh_ok = d2s_fx_shimmer_create(&s_sh, X_SHIMMER_PARAMS) && d2s_fx_shimmer_items_load(&s_sh_item, X_SHIMMER_ITEM, 1) == 1;
        if (d2s_test()) { fprintf(stderr, TAG " shimmer: %s (object 0x%X)\n", s_sh_ok ? "made" : "unavailable", (unsigned)s_sh_item.obj); fflush(stderr); }
    }
    return s_sh_ok;
}
static void shimmer_init(void)
{
    if (!shimmer_ok()) return;
    d2s_fx_shimmer_speed(&s_sh, 0.0f, d2s_u2f(0xBA449BA6u));
    d2s_fx_shimmer_tile(&s_sh, 0.5f, 0.5f);
}
static void shimmer_step(void) { if (s_sh_ok > 0) d2s_fx_shimmer_step(&s_sh, 0); }
static void shimmer_draw(void)
{
    if (s_sh_ok <= 0 || !(s_fade > 0.0f) || (d2s_dbg() & 0x20000u)) return;
    s_sh_item.alpha = s_fade;
    d2s_fx_shimmer_draw(&s_sh, &s_sh_item, 1);
}
