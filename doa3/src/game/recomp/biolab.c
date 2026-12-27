/* DOA2 Ultimate's Biolab (DOA2U stage 0x18) as DOA3 stage 0x4F.
 *
 * DOA2.xbe's Biolab code (0x16D120-0x17A9FF: Init 0x178DF0, UpdateAndDraw
 * 0x17A510, Lifecycle 0x176270, 132 functions, all named Biolab_* in the
 * Ghidra project) hand ported onto DOA3's stage engine. What every imported
 * stage shares (files, Stage Select, the ground, lights, fog, sounds,
 * footsteps, the draw hook) is d2s.c's; DOA2U's shared stage engines
 * (StageFx, texture helpers, curves, glow) are d2s_fx_*.c's. Research and
 * status: docs/BIOLAB_PORT.md; the method: docs/STAGE_IMPORT_GUIDE.md.
 * Offline only.
 *
 * Every table is read from the player's DOA2.xbe (doa2u_xbe_at), never
 * pasted here; the static initialiser 0x342C60 (the wall-panel points) is
 * replayed from DOA2.xbe's code (doa2u_xbe_replay).
 *
 * The frame, as Biolab_UpdateAndDraw:
 *   the stage matrix (world + (0, 1, 0)), the fog flashes, the frame's
 *   lights kept for the effects (0xE1A508), the billboard (0xE165B0);
 *   the updates (live frames): steam, the ambient arcs (pillars, wall
 *   panels, floor), the events (the splat burst A, the floor-slam burst B),
 *   the shock arcs, the console blink, the busy flag (in the KO replay the
 *   events, shocks and tank pushes come from the played record: bl_replay);
 *   the scenery: StageFx (0x2677D0 with Biolab's sort 0x1758D0), the
 *   unfaded list 0x6EDEF8, pass 1, the list 0x6EE2A0;
 *   the texture animations, the glow;
 *   DOA2U's extra effect slots 1 / 3 (0x17A420 / 0x17A470: the per-entry
 *   effects in the sorted order, pass 0 of StageFx): queued from here,
 *   slot 1's before the fighters' hair and slot 3's after it (d2s_draw_slot,
 *   guide 26.6d).
 *
 * DOA2U draw calls: DrawOpaqueObject -> d2s_draw_opaque (drawn now);
 * DrawObjectEx(.., 0x700, a) -> d2s_draw_ex (the lists keep the blend
 * factors in the object's header);
 * DrawObjectsComplex(obj, matrices, n, alphas) -> one d2s_draw_alpha a
 * matrix. */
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
#include "biolab.h"

uint32_t xbox_HeapAllocHigh(uint32_t size, uint32_t alignment);

#define TAG "[BIOLAB]"
#define A_STAGE_BANK_INDEX   D2S_VA(0xC59865u)   /* StageBankIndex: the slot being drawn */
#define A_SLOT_FILES         D2S_VA(0x5A0D70u)   /* per slot {xpr, dat, ?} buffers */
#define A_WORLD_MATRIX       D2S_VA(0x5964B0u)
#define A_PAUSED             D2S_VA(0x5A27A0u)   /* 1 in the pause */
#define A_LIGHT_DESCS        D2S_VA(0x9B3048u)   /* DOA3's active light descs, 4 of 0x58 */
#define A_RS_BLENDENABLE     D2S_VA(0x1EB05Cu)   /* DOA3's cache of render state 0x40304 (DOA2U 0x35534C - 0x16A2F0) */

/* ── DOA2.xbe's tables (read where they are; DOA2U addresses) ───────────── */
#define X_ENTRIES       0x6EE2E0u   /* StageFx: 31 fade entries of 0x38 bytes */
#define X_SEG_POINTS    0x6EE9C0u   /* 13 floor-plan points */
#define N_ENTRIES       31
#define X_TANK_ENTRY    0x6EE9A8u   /* u16 x 3: the tanks' point entries (2, 3, 4) */
#define X_TANK_CYL      0x6EE9B0u   /* u16 x 3: the tanks' cylinder entries (0x15-0x17) */
#define X_PILLAR_ENT    0x6EE9B8u   /* u8 x 2 / x 2 (+4): entries 10, 11 / 13, 14 (0x16D240) */
#define X_TANK_POS      0x6EEA48u   /* 3 x {x, y, z} */
#define X_ANIM          0x6EEA28u   /* u16 x 15: the screens' texture cycle */
#define X_UNFADED_LIST  0x6EDEF8u
#define X_E5_LIST       0x6EE2A0u
#define X_LIGHTS_A      0x6EEFD0u   /* 4 x 20 dwords (0x175B50) */
#define X_LIGHTS_B      0x6EF110u   /* 4 x 20 dwords (0x175B90) */
#define X_FAN_POS       0x6EEAD0u   /* 0x175720: 3 x {x, y, z}, then 0x6EEAF4 */
#define X_FAN_ROT       0x6EEB30u   /* u16 x 3, then 0x6EEB38 */
#define X_PANEL_LAMP    0x6EEA70u   /* 0x175610: 8 x {x, y, z} */
#define X_PANEL_ROT     0x6EEB20u   /* u16 x 8 */
#define X_TANK_ROT      0x6EEB18u   /* u16 x 3 (0x175800) */
#define X_PILLARS       0x6EEB40u   /* 2 x {x, y, z, w} */
#define X_STEAM_EM      0x6EEBA8u   /* 2 x 0x14: {x, y, z, s16 angle, s16 spread, counter} */
#define X_STEAM_OBJ     0x6EEBD0u   /* u16 x 3 */
#define X_ELECTRODES    0x6EEBD8u   /* s32 x 10: the pillars' electrode angles */
#define X_BOLT_OBJ      0x6EEC00u   /* u16 pairs: the bolt pieces (0x16D5A0) */
#define X_FOG_FLASH     0x6EEC40u   /* fog {mode, alpha, r, g, b, start, end, density} */
#define X_FLOOR_ARCS    0x6EF280u   /* 6 x 0xE4: u16 entry first */
#define X_BLINK_OFF     0x44321Cu   /* s32 x 4 */
#define X_BLINK_ON      0x44322Cu   /* s32 x 4 */
#define X_PANEL_SINIT   0x342C60u   /* the static initialiser of the panel points 0x6EF7D8 */
#define X_PANEL_PTS     0x6EF7D8u   /* 8 x {x, y, z, w} (written by X_PANEL_SINIT) */
#define X_ARC_K_SINIT   0x342C40u   /* stores 0xE21240 (the pillar arcs' bow, 0.7) */
#define X_SURF_R2       0x44326Cu   /* 12.46: the pillars' footstep radius, squared */

/* DOA3_YOZ_DEBUG bits this file reads (d2s_dbg) */
#define DBG_NOFADES  0x2000u
#define DBG_NOFX     0x80u      /* no effects (arcs, steam, bursts) */

static int s_ready;              /* bl_boot read the tables */
static float s_panel_pts[8][4];  /* 0x6EF7D8, from the static initialiser */
static float s_arc_k = 0.7f;     /* 0xE21240, from its static initialiser */
static float s_surf_r2;
static float s_pillar[2][4], s_tank[3][3];
static int32_t s_electrode[10];

static float xf(uint32_t va) { return doa2u_xbe_f32(va); }
static uint16_t xu16(uint32_t va) { uint16_t v = 0; doa2u_xbe_read(va, &v, 2); return v; }
static int32_t xs32(uint32_t va) { return (int32_t)doa2u_xbe_u32(va); }

static void sinit_store(void *ctx, uint32_t va, uint32_t v)
{
    (void)ctx;
    if (va >= X_PANEL_PTS && va < X_PANEL_PTS + sizeof s_panel_pts) {
        uint32_t o = (va - X_PANEL_PTS) / 4u;
        s_panel_pts[o / 4u][o % 4u] = d2s_u2f(v);
    } else if (va == 0xE21240u) s_arc_k = d2s_u2f(v);
}

static int tables_load(void)
{
    int ok = 1, i;
    ok &= doa2u_xbe_read(X_PILLARS, s_pillar, sizeof s_pillar);
    ok &= doa2u_xbe_read(X_TANK_POS, s_tank, sizeof s_tank);
    ok &= doa2u_xbe_read(X_ELECTRODES, s_electrode, sizeof s_electrode);
    s_surf_r2 = xf(X_SURF_R2);
    memset(s_panel_pts, 0, sizeof s_panel_pts);
    ok &= doa2u_xbe_replay(X_PANEL_SINIT, 0x181u, sinit_store, NULL) != 0;
    ok &= doa2u_xbe_replay(X_ARC_K_SINIT, 0x11u, sinit_store, NULL) != 0;
    for (i = 0; i < 8; i++) if (s_panel_pts[i][0] == 0.0f && s_panel_pts[i][2] == 0.0f) ok = 0;
    if (!(s_surf_r2 > 0.0f) || !doa2u_xbe_at(X_ENTRIES, N_ENTRIES * 0x38u) || !doa2u_xbe_at(X_FLOOR_ARCS, 6 * 0xE4u)) ok = 0;
    return ok;
}

/* ── small helpers ────────────────────────────────────────────────────── */
static D2SMat s_stage;           /* 0xE1D370: world, then (0, 1, 0) */
static D2SMat s_bill;            /* 0xE165B0: RotY(yaw), RotX(-pitch) */
static uint8_t s_lights[4 * 0x58];   /* 0xE1A508: the frame's lights (SaveActiveLights) */
static int s_anim;               /* this frame moves the stage on (!StageAnimFrozen) */
static int s_fight;              /* not the menu backdrop (0x264F70): the fight-only effects run */
static unsigned s_budget;        /* effect objects left this frame (DOA3's last list holds ~760) */
#define FX_BUDGET 520u

/* DOA2U's Core::Math::Random (d2s_fx_rand), except while an event spawns:
 * then the event's own stream (ev_seed: the event's kind, serial and place),
 * so a spawn the KO replay makes again or rebuilds (bl_replay) throws its
 * pieces as the fight's did. The CRT's LCG either way. */
static uint32_t s_lrng;
static int s_lrng_on;
static unsigned rnd15(void)
{
    if (!s_lrng_on) return d2s_fx_rand();
    s_lrng = s_lrng * 0x343FDu + 0x269EC3u;
    return (s_lrng >> 16) & 0x7FFFu;
}
static float frnd(void) { return (float)rnd15() * 3.0517578e-05f; }
static int irnd(void) { return (int)rnd15(); }
static uint32_t ev_seed(int kind, int ser, int a, int b)
{
    uint32_t h = (uint32_t)kind * 0x9E3779B1u ^ (uint32_t)ser * 0x85EBCA6Bu ^ (uint32_t)(uint16_t)a * 0xC2B2AE35u ^ (uint32_t)(uint16_t)b * 0x27D4EB2Fu;
    h ^= h >> 15; h *= 0x2C1B3C6Du; h ^= h >> 12;
    return h ? h : 1u;
}
static uint8_t next_ser(int s, int mask) { s = (s + 1) & mask; return (uint8_t)(s ? s : 1); }   /* an event's serial: 1.. (0 none) */
static float clampf(float v, float lo, float hi) { return v < lo ? lo : v > hi ? hi : v; }
static float fsin(int a) { return d2s_fx_sin16(a); }
static float fcos(int a) { return d2s_fx_cos16(a); }
/* M = L * M (DOA2U's MultiplyWorkMatrixRH: the matrix in object space) */
static void w_mul(const D2SMat *l)
{
    D2SMat o;
    int x, y, z;
    for (x = 0; x < 4; x++)
        for (y = 0; y < 4; y++) {
            float t = 0.0f;
            for (z = 0; z < 4; z++) t += l->m[x * 4 + z] * d2s_w.m[z * 4 + y];
            o.m[x * 4 + y] = t;
        }
    d2s_w = o;
}
static void lights_restore(void)
{
    uint32_t k;
    memcpy((void *)XBOX_PTR(A_LIGHT_DESCS), s_lights, sizeof s_lights);
    for (k = 0; k < 4; k++) { PUSH32(esp, k); PUSH32(esp, 0); sub_000BBF20(); esp += 4; }
    PUSH32(esp, 0); sub_00180060();
}
/* an effect object (0x700): there and then, or where its slot is (d2s_draw_slot) */
static void fx_put(uint32_t id, float a)
{
    if (!(a > 0.0f) || !s_budget) return;
    s_budget--;
    d2s_draw_ex(id, 0x700, a);
}
static void ex700(uint32_t id, float a) { d2s_draw_ex(id, 0x700, a); }
static int obj_ok(uint32_t id) { return id < 0x280u && d2s_obj_at(id) != 0; }

/* ── StageFx: the scenery (E1) ────────────────────────────────────────── */
static D2SFx s_fx;
static D2SFxCyl s_tank_cyl[3];   /* 0xE1CBE8 / 0xE1CC08 / 0xE1CC28 */
static D2SFxCyl s_burst_cyl;     /* 0xE20ADC: the bursts' entry 0x18 */
static int s_fx_ok;

static D2SFxEntry *ent(int i) { return i >= 0 && i < s_fx.n ? &s_fx.e[i] : NULL; }

/* Init's writes into the entry table (0x178DF0) */
static void fx_entries_init(void)
{
    int k;
    for (k = 0; k < 3; k++) {
        D2SFxEntry *p = ent(xu16(X_TANK_ENTRY + (uint32_t)k * 2u)), *c = ent(xu16(X_TANK_CYL + (uint32_t)k * 2u));
        D2SFxCyl *y = &s_tank_cyl[k];
        memset(y, 0, sizeof *y);
        y->x = s_tank[k][0]; y->z = s_tank[k][2];
        y->y0 = 1.0f; y->pad = 1.0f; y->y1 = 1.65f; y->r = 0.5f; y->a = 1.0f;
        if (p) { p->px = y->x; p->pz = y->z; p->radius = 0.5f; }
        if (c) { c->px = y->x; c->pz = y->z; c->radius = 0.5f; d2s_fx_sfx_bind_cylinder(&s_fx, (int)(c - s_fx.e), y); }
    }
    if (ent(9)) { ent(9)->px = 10000.0f; ent(9)->pz = 10000.0f; }
    for (k = 0; k < 2; k++) {
        D2SFxEntry *e = ent(10 + k);
        if (e) { e->px = s_pillar[k][0]; e->pz = s_pillar[k][2]; e->radius = 10.0f; }
    }
    memset(&s_burst_cyl, 0, sizeof s_burst_cyl);
    if (ent(0x18)) { d2s_fx_sfx_bind_cylinder(&s_fx, 0x18, &s_burst_cyl); }
}

/* Biolab_SortTransparents (0x1758D0) over the buckets of 0x265720: the
 * segment bucket's opaque entries, the point bucket's opaque then faded
 * ones, the segment bucket's faded ones, then the last bucket. The engine
 * keeps its buckets to itself, so the order is rebuilt here after its
 * update (TODO d2s_fx: give the sort callback the buckets). */
static void sort_nop(D2SFx *s) { (void)s; }
static void fx_order(D2SFx *s)
{
    int b[3][64], nb[3] = { 0, 0, 0 }, out[64], n = 0, i, k, j;
    for (i = 0; i < s->n; i++) {
        uint32_t q = s->e[i].sort > 2 ? 2 : s->e[i].sort;
        int *l = b[q], c = nb[q], at = 0;
        while (at < c && !(s->e[l[at]].key <= s->e[i].key)) at++;
        for (k = c; k > at; k--) l[k] = l[k - 1];
        l[at] = i;
        nb[q]++;
    }
    for (i = 0; i < nb[0]; i++) if (s->e[b[0][i]].alpha >= 1.0f) out[n++] = b[0][i];
    for (i = 0; i < nb[1]; i++) if (s->e[b[1][i]].alpha >= 1.0f) out[n++] = b[1][i];
    for (i = 0; i < nb[1]; i++) if (s->e[b[1][i]].alpha < 1.0f) out[n++] = b[1][i];
    for (i = 0; i < nb[0]; i++) if (s->e[b[0][i]].alpha < 1.0f) out[n++] = b[0][i];
    for (i = 0; i < nb[2]; i++) out[n++] = b[2][i];
    memset(s->order, 0, sizeof s->order);
    for (j = 0; j < n; j++) { s->order[j] = (uint16_t)out[j]; s->e[out[j]].order = (uint8_t)(s->n - j - 1); }
}

/* ── the console screens' blink (E3) and the busy flag ────────────────── */
static int s_blink_on, s_blink_t, s_blink_len;   /* 0xE20AC0 / 0xE20AC4 / 0xE20AC8 */
static int s_busy;                               /* 0xE20AD0 */
static int s_tex_t;                              /* 0xE1CB90: the screens' frame */
static int s_arcs;                               /* 0xE1CB8C: ambient arcs alive (cap 7) */
static float s_cam_d2;                           /* 0xE20AB8: the nearest fighter's squared xz distance from the eye */

/* Biolab_BlinkTimer_Update (0x175220) */
static void blink_update(void)
{
    if (!s_anim || !s_fight) return;
    if (++s_blink_t < s_blink_len) return;
    s_blink_on = 1 - s_blink_on;
    s_blink_t = 0;
    s_blink_len = xs32((s_blink_on ? X_BLINK_ON : X_BLINK_OFF) + (uint32_t)(irnd() & 3) * 4u);
}

/* ── the scenery lists' callbacks (DOA2U code the lists name) ────────── */
static void lights_set(uint32_t va)   /* 0x175B50 / 0x175B90: 4 lights of 20 dwords */
{
    const uint32_t *l = (const uint32_t *)doa2u_xbe_at(va, 4u * 80u);
    if (l) d2s_apply_lights(l, 0);
}
/* Biolab_DrawConsoleLights (0x175300, op 6 of 0x6EDEF8): render state
 * 0x40304 (NV097 BLEND_ENABLE) on around the console objects; 0x8E
 * additive unless busy, 0x33 additive on the blink */
static void draw_console(void)
{
    static const uint16_t a[3] = { 0x6D, 0x6E, 0xA7 }, b[7] = { 0xA2, 0xA5, 0x36, 0x97, 0x60, 0x6A, 0x68 };
    uint32_t saved = MEM32(A_RS_BLENDENABLE);
    float blink = (s_blink_on && ((s_blink_t / 2) & 1)) ? 1.0f : 0.0f;
    int i;
    if (s_busy) blink = 0.0f;
    d2s_w = s_stage;
    d2s_set_rs(0x40304, 1); MEM32(A_RS_BLENDENABLE) = 1;
    if (!s_busy) for (i = 0; i < 3; i++) d2s_draw_opaque(a[i]);
    for (i = 0; i < 7; i++) d2s_draw_opaque(b[i]);
    d2s_set_blend(0x302, 1);
    if (!s_busy) fx_put(0x8E, 1.0f);
    fx_put(0x33, blink);
    d2s_set_rs(0x40304, saved); MEM32(A_RS_BLENDENABLE) = saved;
    d2s_set_blend(0x302, 0x303);
}
/* 0x16F510: the door glass 0x1D while any of the room's entries 0xD-0x14 is faded */
static void draw_16f510(void)
{
    static const uint8_t k[8] = { 0x14, 0x13, 0x12, 0x0D, 0x0F, 0x11, 0x10, 0x0E };
    int i;
    for (i = 0; i < 8; i++) {
        D2SFxEntry *e = ent(k[i]);
        if (e && e->alpha < 1.0f) { ex700(0x1D, 1.0f); return; }
    }
}
/* 0x175720: the ceiling fans (0x2A, 0x1C) of entries 0 / 1 / 0x10 */
static void draw_fans(D2SFxEntry *e)
{
    int i = e->occ == 0 ? 0 : e->occ == 1 ? 1 : e->occ == 0x10 ? 2 : -1;
    D2SMat w = d2s_w;
    if (i < 0) return;
    d2s_w = s_stage;
    d2s_w_translate(xf(X_FAN_POS + i * 12u), xf(X_FAN_POS + i * 12u + 4u), xf(X_FAN_POS + i * 12u + 8u));
    d2s_w_rot_y(xu16(X_FAN_ROT + i * 2u));
    d2s_fx_draw_prop(&s_fx, 0x2A, e, e->alpha);
    d2s_w = s_stage;
    d2s_w_translate(xf(X_FAN_POS + 0x24u + i * 12u), xf(X_FAN_POS + 0x28u + i * 12u), xf(X_FAN_POS + 0x2Cu + i * 12u));
    d2s_w_rot_y(xu16(X_FAN_ROT + 8u + i * 2u));
    d2s_fx_draw_prop(&s_fx, 0x1C, e, e->alpha);
    d2s_w = w;
}
/* 0x175610: the wall panels' lamps (object 0x26) of entries 6 / 7 */
static void draw_panel_lamps(D2SFxEntry *e)
{
    int i0 = e->occ == 6 ? 0 : e->occ == 7 ? 4 : 0, i1 = e->occ == 6 ? 3 : e->occ == 7 ? 7 : -1, i;
    D2SMat w = d2s_w;
    for (i = i0; i <= i1; i++) {
        float a = e->alpha;
        d2s_w = s_stage;
        d2s_w_translate(xf(X_PANEL_LAMP + i * 12u), xf(X_PANEL_LAMP + 4u + i * 12u), xf(X_PANEL_LAMP + 8u + i * 12u));
        d2s_w_rot_y(xu16(X_PANEL_ROT + i * 2u));
        if (!e->hidden) {
            if (e->fading && a < 1.0f) { if (s_fx.opaque_mode) d2s_draw_alpha(0x26, a); else ex700(0x26, a); }
            else if (s_fx.opaque_mode) d2s_draw_opaque(0x26);
            else ex700(0x26, 1.0f);
        } else if (e->draw_hidden) {
            if (s_fx.opaque_mode) d2s_draw_alpha(0x26, a); else ex700(0x26, a);
        }
    }
    d2s_w = w;
}
/* 0x16F350: the console lamps (0x32 / 0x31 / 0x34 by entry 0x12-0x14), additive on the blink */
static void draw_lamps(D2SFxEntry *e)
{
    float k = (s_blink_on && ((s_blink_t / 2) & 1)) ? 1.0f : 0.0f;
    uint32_t id = e->occ == 0x12 ? 0x32 : e->occ == 0x13 ? 0x31 : e->occ == 0x14 ? 0x34 : 0;
    D2SMat w = d2s_w;
    d2s_w = s_stage;
    d2s_set_blend(0x302, 1);
    if (id) fx_put(id, e->alpha * k);
    d2s_set_blend(0x302, 0x303);
    d2s_w = w;
}
/* 0x175A20: the big screen 0x94 and its glow 0xC0 (rotating with the screens' frame) */
static void draw_screen(D2SFxEntry *e, int plain)
{
    float a = e ? e->alpha : 1.0f;
    D2SMat w = d2s_w;
    d2s_w = s_stage;
    d2s_w_translate(9.93f, 3.96f, 1.51f);
    d2s_w_rot_y(0xFFFFCF6Fu);
    d2s_w_rot_z((uint32_t)(int32_t)((float)s_tex_t * 2.0f * 182.04445f));
    if (!plain && e) d2s_fx_draw_prop(&s_fx, 0x94, e, a); else ex700(0x94, a);
    if (!s_busy) {
        d2s_set_blend(0x302, 1);
        fx_put(0x30, a);
        d2s_set_blend(0x302, 0x303);
    }
    d2s_w = w;
}
/* 0x175800: the tanks' tops (0x0B) of the cylinder entries, not with the eye inside */
static void draw_tank_top(D2SFxEntry *e)
{
    int i = e->occ == 0x8015 ? 0 : e->occ == 0x8016 ? 1 : e->occ == 0x8017 ? 2 : -1;
    float dx, dz;
    D2SMat w = d2s_w;
    if (i < 0) return;
    dx = d2s_eye[0] - e->px; dz = d2s_eye[2] - e->pz;
    if (dx * dx + dz * dz < 1.4884001f) return;
    d2s_w = s_stage;
    d2s_w_translate(s_tank[i][0], s_tank[i][1], s_tank[i][2]);
    d2s_w_rot_y(xu16(X_TANK_ROT + (uint32_t)i * 2u));
    d2s_fx_draw_prop(&s_fx, 0x0B, e, e->alpha);
    d2s_w = w;
}
static void fx_call(uint32_t fn, D2SFxEntry *e, uint32_t arg)
{
    D2SFxEntry *a;
    switch (fn) {
    case 0x175300u: draw_console(); break;
    case 0x16F510u: draw_16f510(); break;
    case 0x175B50u: lights_set(X_LIGHTS_A); break;
    case 0x175B90u: lights_set(X_LIGHTS_B); break;
    case 0x16F650u: lights_restore(); break;
    case 0x175720u: if (e) draw_fans(e); break;
    case 0x175610u: if (e) draw_panel_lamps(e); break;
    case 0x16F350u: if (e) draw_lamps(e); break;
    case 0x175A20u: draw_screen(e, 0); break;
    case 0x175800u: if (e) draw_tank_top(e); break;
    case 0x2656C0u:   /* the object (low half) additive at the entry's (high half) alpha */
        a = ent((int)(arg >> 16));
        if (e && a) { d2s_set_blend(0x302, 1); d2s_fx_draw_prop(&s_fx, arg & 0xFFFFu, e, a->alpha); d2s_set_blend(0x302, 0x303); }
        break;
    case 0x265680u:
        a = ent((int)(arg >> 16));
        if (e && a) d2s_fx_draw_prop(&s_fx, arg & 0xFFFFu, e, a->alpha);
        break;
    default: {
        static uint32_t s_warned;
        if (s_warned != fn) { s_warned = fn; fprintf(stderr, TAG " scenery list: callback %08X not ported\n", fn); fflush(stderr); }
        break; }
    }
}

/* Biolab_UpdateCameraState (0x16F5A0): while a shock light burns (the
 * flicker lights' timers 0xE1CBAC), every entry snaps to shown / hidden */
typedef struct { float p[4]; int t; float v, v2; } Flick;   /* Biolab_LightFlicker's record (0x1C bytes) */
static Flick s_flick[2], s_flick2[2];   /* 0xE1CB9C / 0xE1D318: the shock lights */
static void camera_state(void)
{
    int i, k, on = 0;
    for (k = 0; k < 2; k++) if (s_flick[k].t >= 0) on = 1;
    if (!on) return;
    for (i = 0; i < s_fx.n; i++) s_fx.e[i].alpha = s_fx.e[i].hidden ? 0.0f : 1.0f;
}

/* ── the screens' texture animation (E2) ──────────────────────────────── */
static void texanim(void)
{
    int u = s_tex_t % 15;
    uint16_t t0 = xu16(X_ANIM + (uint32_t)u * 2u), t1 = xu16(X_ANIM + (uint32_t)(14 - u) * 2u);
    if (obj_ok(0x91)) d2s_fx_set_texture(d2s_obj_at(0x91), 1, d2s_tex_at(t0));
    if (obj_ok(0x93)) d2s_fx_set_texture(d2s_obj_at(0x93), 1, d2s_tex_at(t0));
    if (obj_ok(0x90)) d2s_fx_set_texture(d2s_obj_at(0x90), 1, d2s_tex_at(t1));
    if (obj_ok(0x92)) d2s_fx_set_texture(d2s_obj_at(0x92), 1, d2s_tex_at(t1));
    if (s_anim) s_tex_t++;
}

/* ── the steam around the pillars (E5: 0x1701A0 / 0x16FFD0 / 0x16D120 /
 * 0x176400) ──────────────────────────────────────────────────────────── */
typedef struct {
    float p[3], v[3], sx, sy, a;   /* +0 / +0xC / +0x18 / +0x1C / +0x20 */
    int16_t life, life0, rot, spin;
    uint8_t st, idx, grp, far;
} Steam;
#define N_STEAM 96
static Steam s_steam[2][N_STEAM];

/* Biolab_Steam_Step: (re)spawn q at emitter k */
static void steam_step(Steam *q, int k)
{
    uint32_t em = X_STEAM_EM + (uint32_t)k * 0x14u;
    int16_t base = (int16_t)xu16(em + 0xC), spread = (int16_t)xu16(em + 0xE);
    int ang = (int)((float)(spread / 16) * ((0.5f - frnd()) + (float)q->idx) + (float)base);
    float l, dx, dz;
    q->life = q->life0 = (int16_t)(irnd() % 90 + 130);
    q->v[1] = 0.001f;
    q->v[0] = fcos(ang) * 0.025f;
    q->p[1] = 0.51f;
    q->v[2] = fsin(ang) * -1.0f * 0.025f;
    dx = q->v[0]; dz = q->v[2];
    l = dx * dx + dz * dz;
    if (l != 0.0f) { l = sqrtf(l); dx /= l; dz /= l; }
    q->p[0] = dx * 1.6f + xf(em);
    q->p[2] = dz * 1.6f + xf(em + 8u);
    q->sx = 1.4f; q->sy = 0.6f; q->a = 0.0f; q->rot = 0; q->st = 0;
    q->spin = (int16_t)((irnd() & 1) * -0xA0 + 0x50);
}
static void steam_update(void)
{
    int k, i;
    if (s_anim) for (k = 0; k < 2; k++) {
        if (!s_busy) {
            int at = -1, m = 0x7FFFFFFF;
            for (i = 0; i < N_STEAM; i++) if (s_steam[k][i].life < 1) { at = i; break; }
            if (at < 0) for (i = 0; i < N_STEAM; i++) if (s_steam[k][i].life < m) { m = s_steam[k][i].life; at = i; }
            steam_step(&s_steam[k][at], k);
        }
        for (i = 0; i < N_STEAM; i++) {
            Steam *q = &s_steam[k][i];
            float d[3];
            q->p[0] += q->v[0]; q->p[1] += q->v[1]; q->p[2] += q->v[2];
            d[0] = d2s_eye[0] - q->p[0]; d[1] = d2s_eye[1] - q->p[1]; d[2] = d2s_eye[2] - q->p[2];
            if (d[0] * d[0] + d[2] * d[2] + d[1] * d[1] < 57.759968f) q->a -= 0.04f;
            if (s_busy) { q->a = 0.0f; q->life = -1; q->st = 2; }
            if (q->st == 0) {
                q->life--;
                q->a += 0.08f;
                if (q->life0 - q->life > 0x13) { q->v[1] = 0.0043f; q->v[0] *= 0.3f; q->st = 1; q->v[2] *= 0.3f; }
            } else if (q->st == 1) {
                q->life--;
                if (q->life < 0x82) { q->v[1] = 0.001f; q->v[0] *= 0.2f; q->st = 2; q->v[2] *= 0.2f; }
                q->rot = (int16_t)(q->rot + q->spin);
                if (q->sx < q->sy) q->sx += 0.002f;
                q->sy += 0.01f;
            } else if (q->st == 2) {
                float a0 = q->a;
                q->rot = (int16_t)(q->rot + q->spin);
                q->sx += 0.0015f; q->sy += 0.0015f;
                q->a = a0 - 0.03f;
                if (a0 - 0.03f <= 0.0f) q->life = -1;
            }
            q->a = q->a > 1.0f ? 1.0f : q->a >= 0.0f ? q->a : 0.0f;
            if (q->life < 0) q->life = -1;
        }
    }
    for (k = 0; k < 2; k++)
        for (i = 0; i < N_STEAM; i++) {
            Steam *q = &s_steam[k][i];
            float d[3];
            d[0] = q->p[0] - d2s_eye[0]; d[1] = q->p[1] - d2s_eye[1]; d[2] = q->p[2] - d2s_eye[2];
            q->far = (uint8_t)(s_cam_d2 <= d[0] * d[0] + d[1] * d[1] + d[2] * d[2]);
        }
}
/* Biolab_Steam_PreRoll (0x176400): spread over their lives, 200 steps */
static void steam_preroll(void)
{
    int k, i, n;
    int anim = s_anim, busy = s_busy;
    memset(s_steam, 0, sizeof s_steam);
    for (k = 0; k < 2; k++)
        for (i = 0; i < N_STEAM; i++) {
            Steam *q = &s_steam[k][i];
            float f;
            q->idx = (uint8_t)(i & 0xF); q->grp = (uint8_t)(i >> 4);
            steam_step(q, k);
            f = (float)q->grp * 30.0f;
            q->p[0] += q->v[0] * f;
            q->life = q->life0 = (int16_t)((q->life / 6) * (5 - q->grp));
            q->p[2] += q->v[2] * f;
        }
    s_anim = 1; s_busy = 0;
    for (n = 0; n < 200; n++) steam_update();
    s_anim = anim; s_busy = busy;
}
static void steam_draw(int k, int pass)
{
    int u, i;
    for (u = 0; u < 3; u++) {
        uint32_t id = xu16(X_STEAM_OBJ + (uint32_t)u * 2u);
        for (i = u * 32; i < u * 32 + 32; i++) {
            const Steam *q = &s_steam[k][i];
            if (q->far != (uint8_t)pass || q->life <= 0) continue;
            d2s_w = s_stage;
            d2s_w_translate(q->p[0], q->p[1], q->p[2]);
            w_mul(&s_bill);
            d2s_w_rot_z((uint32_t)(int32_t)q->rot);
            d2s_w_scale3(q->sx, q->sy, 1.0f);
            fx_put(id, (u & 1) ? q->a * 0.5f : q->a);
        }
    }
}

/* ── the lightning arcs (E6-E10): DOA2U's bolt 0x2DC70 ───────────────────
 * A bolt is the curve through 4 points at t = 0, t1, t2, 1 (Lagrange,
 * 0x2DBE0 / 0x2DAA0), cut into n segments; each segment (0x170640 ->
 * 0x16D5A0) is two crossed pieces (0x6EEC00 pairs, by the arc's two
 * random type bytes) stretched from one end to the other, facing the eye,
 * scaled (2.2, 1, 1), at the arc's fade; the ends get a glow sprite 0xC0
 * pulled 0.1 toward the eye (0x16D300). */
typedef struct {
    int8_t ea, eb, life; uint8_t far;   /* +0 .. +3 */
    int16_t aa, ab, da, db, m1, m2;     /* pillar arcs: angles (+4 .. +0xE) */
    float ha, hb, dha, dhb, mh1, mh2;   /* panel arcs: heights */
    uint8_t ta0, tb0;                   /* panel arcs: next types (+4 / +5) */
    float scale, alpha;                 /* +0x10 / +0x14 (panels +0x20 / +0x24) */
    uint8_t ta, tb;                     /* the bolt's piece types (+0x38 / +0x39) */
    float fade;                         /* +0x3C */
    float P[4][3];                      /* the bolt's points */
} Arc;
static Arc s_parc[2][5];        /* 0xE1CC50: 2 pillars x 5 */
static Arc s_narc[2][4];        /* 0xE1A668: 2 panel groups x 4 */

static float lagr(float v0, float v1, float v2, float v3, float t1, float t2, float t)
{
    float l0 = (t - t1) * (t - t2) * (t - 1.0f) / ((0.0f - t1) * (0.0f - t2) * (0.0f - 1.0f));
    float l1 = (t - 0.0f) * (t - t2) * (t - 1.0f) / ((t1 - 0.0f) * (t1 - t2) * (t1 - 1.0f));
    float l2 = (t - 0.0f) * (t - t1) * (t - 1.0f) / ((t2 - 0.0f) * (t2 - t1) * (t2 - 1.0f));
    float l3 = (t - 0.0f) * (t - t1) * (t - t2) / ((1.0f - 0.0f) * (1.0f - t1) * (1.0f - t2));
    return v0 * l0 + v1 * l1 + v2 * l2 + v3 * l3;
}
static void norm3(float *v) { float l = sqrtf(v[0] * v[0] + v[1] * v[1] + v[2] * v[2]); if (l > 0.0f) { v[0] /= l; v[1] /= l; v[2] /= l; } }
static void cross3(const float *a, const float *b, float *o)
{
    o[0] = a[1] * b[2] - a[2] * b[1]; o[1] = a[2] * b[0] - a[0] * b[2]; o[2] = a[0] * b[1] - a[1] * b[0];
}
/* FUN_0016D5A0(2.2, 1.0): one segment */
static void bolt_seg(const float *a, const float *b, uint8_t ta, uint8_t tb, float alpha)
{
    float mid[3], d[3], e[3], n1[3], n2[3];
    D2SMat l;
    if (a[0] == b[0] && a[1] == b[1] && a[2] == b[2]) return;
    mid[0] = (a[0] + b[0]) * 0.5f; mid[1] = (b[1] + a[1]) * 0.5f; mid[2] = (b[2] + a[2]) * 0.5f;
    d[0] = b[0] - a[0]; d[1] = b[1] - a[1]; d[2] = b[2] - a[2];
    e[0] = d2s_eye[0] - a[0]; e[1] = d2s_eye[1] - a[1]; e[2] = d2s_eye[2] - a[2];
    cross3(d, e, n1); norm3(n1);
    cross3(n1, d, n2); norm3(n2);
    memset(&l, 0, sizeof l);
    l.m[0] = a[0] - mid[0]; l.m[1] = a[1] - mid[1]; l.m[2] = a[2] - mid[2];
    l.m[4] = n1[0]; l.m[5] = n1[1]; l.m[6] = n1[2];
    l.m[8] = n2[0]; l.m[9] = n2[1]; l.m[10] = n2[2];
    l.m[15] = 1.0f;
    d2s_w = d2s_world;
    d2s_w_translate(mid[0], mid[1], mid[2]);
    w_mul(&l);
    d2s_w_scale3(2.2f, 1.0f, 1.0f);
    fx_put(xu16(X_BOLT_OBJ + (uint32_t)(ta & 3) * 4u), alpha);
    fx_put(xu16(X_BOLT_OBJ + 2u + (uint32_t)(tb & 3) * 4u), alpha);
}
/* FUN_0002DC70 with 0x170640, t1 0.33, t2 0.67 (0x3EA8F5C3 / 0x3F2B851F), 4 segments */
static void bolt(const float P[4][3], uint8_t ta, uint8_t tb, float fade)
{
    const float t1 = d2s_u2f(0x3EA8F5C3u), t2 = d2s_u2f(0x3F2B851Fu);
    float a[3], b[3];
    int i, n = 4, k;
    memcpy(a, P[0], 12);
    for (i = 1; i < n; i++) {
        float t = (float)i / (float)n;
        for (k = 0; k < 3; k++) b[k] = lagr(P[0][k], P[1][k], P[2][k], P[3][k], t1, t2, t);
        bolt_seg(a, b, ta, tb, fade);
        memcpy(a, b, 12);
    }
    bolt_seg(a, P[3], ta, tb, fade);
}
/* Biolab_DrawArcSegment (0x16D300): the ends' glows */
static void arc_ends(const float P[4][3], float scale, float alpha, float fade)
{
    int k;
    for (k = 0; k < 2; k++) {
        const float *p = P[k ? 3 : 0];
        float d[3] = { d2s_eye[0] - p[0], d2s_eye[1] - p[1], d2s_eye[2] - p[2] };
        norm3(d);
        d2s_w = d2s_world;
        d2s_w_translate(p[0] + d[0] * 0.1f, p[1] + d[1] * 0.1f, p[2] + d[2] * 0.1f);
        w_mul(&s_bill);
        d2s_w_scale3(scale, scale, 1.0f);
        fx_put(0xC0, alpha * fade);
    }
}
static void arc_draw(const Arc *a)
{
    bolt(a->P, a->ta, a->tb, a->fade);
    arc_ends(a->P, a->scale, a->alpha, a->fade);
}
static void far_flag(Arc *a)   /* 0x175D10 / 0x175ED0: P2 at least as far (xz) as the nearest fighter */
{
    float dx = a->P[2][0] - d2s_eye[0], dz = a->P[2][2] - d2s_eye[2];
    if (a->life > 0) a->far = (uint8_t)(s_cam_d2 <= dx * dx + dz * dz);
}
/* the next alpha: high or low at random (both ambient arc kinds) */
static float arc_alpha(float a, float fade)
{
    a = (a >= 0.5f) ? frnd() * 0.4f + 0.1f : (frnd() + 1.0f) * 0.5f;
    return fade * a;
}

/* Biolab_PillarAmbientArcs_Spawn (0x176560) / _Update (0x176890) */
static void pillar_point(int k, int e, int16_t ang, float r0, float *o)
{
    int ea = s_electrode[k * 5 + e];
    float r = fcos(ang) * 0.5f + r0;
    (void)r0;
    o[0] = fcos(ea) * r + s_pillar[k][0];
    o[1] = fsin(ang) * 0.5f + s_pillar[k][1];
    o[2] = fsin(ea) * -r + s_pillar[k][2];
}
static void pillar_arcs_spawn(void)
{
    int k, i;
    if (!s_anim || !s_fight) return;
    for (k = 0; k < 2; k++) {
        if ((irnd() & 0xF) != 0) continue;
        for (i = 0; i < 4; i++) {
            Arc *a = &s_parc[k][i];
            float p0[3], p3[3], mx, mz;
            if (a->life >= 1) continue;
            if (s_arcs < 7) {
                a->ea = (int8_t)(irnd() & 3);
                a->eb = (int8_t)(a->ea + 1);
                a->aa = (int16_t)((irnd() & 0x7FFF) - 0x4000);
                a->ab = (int16_t)((irnd() & 0x7FFF) - 0x4000);
                a->da = (int16_t)(irnd() % 0x2D8 - 0x16C);
                a->db = (int16_t)(irnd() % 0x2D8 - 0x16C);
                pillar_point(k, a->ea, a->aa, 1.75f, p0);
                pillar_point(k, a->eb, a->ab, 1.75f, p3);
                mx = (p3[0] - p0[0]) * 0.5f + p0[0] - d2s_eye[0];
                mz = (p3[2] - p0[2]) * 0.5f + p0[2] - d2s_eye[2];
                if (16.0f <= mx * mx + mz * mz) {
                    s_arcs++;
                    a->life = 60;
                    a->alpha = frnd() * 0.4f + 0.1f;
                    { float r = frnd(); a->scale = (r * r + 1.0f) * 0.5f; }
                    a->far = 0;
                    a->P[0][0] = p0[0]; a->P[0][2] = p0[2];
                    a->P[3][0] = p3[0]; a->P[3][2] = p3[2];
                }
            }
            break;
        }
    }
}
static void pillar_arcs_update(void)
{
    int k, i;
    pillar_arcs_spawn();
    if (s_anim) for (k = 0; k < 2; k++)
        for (i = 0; i < 5; i++) {
            Arc *a = &s_parc[k][i];
            int e0, e1, em;
            float r;
            if (a->life <= 0) continue;
            a->m1 = (int16_t)((int16_t)(a->ab - a->aa) / 3 + a->aa);
            a->m2 = (int16_t)((int16_t)(a->ab - a->aa) * 2 / 3 + a->aa);
            if (a->life >= 16) {
                a->aa = (int16_t)(a->aa + a->da);
                a->ab = (int16_t)(a->ab + a->db);
                a->m1 = (int16_t)(a->m1 + (irnd() % 0x71C - 0x38E));
                a->m2 = (int16_t)(a->m2 + (irnd() % 0x71C - 0x38E));
                if (a->aa > 0x4000 && a->da > 0) a->da = (int16_t)-a->da;
                if (a->ab > 0x4000 && a->db > 0) a->db = (int16_t)-a->db;
                if (a->aa < -0x4000 && a->da < 0) a->da = (int16_t)-a->da;
                if (a->ab < -0x4000 && a->db < 0) a->db = (int16_t)-a->db;
            }
            a->ta = (uint8_t)(irnd() & 3);
            a->tb = (uint8_t)(irnd() & 3);
            a->fade = clampf((float)a->life / 16.0f, 0.0f, 0.95f);
            a->alpha = arc_alpha(a->alpha, a->fade);
            if ((irnd() & 0x1F) == 0) a->scale = 1.25f;
            else if (a->scale > 1.0f) a->scale -= 0.1f;
            pillar_point(k, a->ea, a->aa, 1.75f, a->P[0]);
            pillar_point(k, a->eb, a->ab, 1.75f, a->P[3]);
            e0 = s_electrode[k * 5 + a->ea]; e1 = s_electrode[k * 5 + a->eb];
            em = (e1 - e0) / 3 + e0;
            r = fcos(a->m1) * s_arc_k + 1.75f;
            a->P[1][0] = fcos(em) * r + s_pillar[k][0];
            a->P[1][1] = fsin(a->m1) * s_arc_k + s_pillar[k][1];
            a->P[1][2] = fsin(em) * -r + s_pillar[k][2];
            em = ((e1 - e0) * 2) / 3 + e0;
            r = fcos(a->m2) * s_arc_k + 1.75f;
            a->P[2][0] = fcos(em) * r + s_pillar[k][0];
            a->P[2][1] = fsin(a->m2) * s_arc_k + s_pillar[k][1];
            a->P[2][2] = fsin(em) * -r + s_pillar[k][2];
            if (--a->life < 1) s_arcs--;
        }
    for (k = 0; k < 2; k++) for (i = 0; i < 5; i++) far_flag(&s_parc[k][i]);
}
/* Biolab_DrawPillarArc (0x1705A0) */
static void pillar_arcs_draw(int k, int pass)
{
    int i;
    if (s_busy) return;
    d2s_set_blend(0x302, 1);
    for (i = 0; i < 5; i++) {
        const Arc *a = &s_parc[k][i];
        if (a->far == (uint8_t)pass && a->life > 0) arc_draw(a);
    }
    d2s_set_blend(0x302, 0x303);
}

/* Biolab_PanelAmbientArcs_Spawn (0x170690) / _Update (0x176DF0): between
 * consecutive points of a panel group (s_panel_pts) */
static void panel_arcs_spawn(void)
{
    int g, i;
    if (!s_anim || !s_fight) return;
    for (g = 0; g < 2; g++) {
        if ((irnd() & 0xF) != 0) continue;
        for (i = 0; i < 3; i++) {
            Arc *a = &s_narc[g][i];
            if (a->life >= 1) continue;
            if (s_arcs < 7) {
                s_arcs++;
                a->life = 60;
                a->ta0 = (uint8_t)(irnd() & 3);
                a->tb0 = (uint8_t)(irnd() & 3);
                a->ea = (int8_t)(irnd() % 3);
                a->eb = (int8_t)(a->ea + 1);
                a->ha = frnd() * 0.6999999f + 1.9f;
                a->hb = frnd() * 0.6999999f + 1.9f;
                a->dha = (frnd() - 0.5f) * 0.05f;
                a->dhb = (frnd() - 0.5f) * 0.05f;
                a->alpha = frnd() * 0.4f + 0.1f;
                a->scale = (frnd() + 1.0f) * 0.5f;
                a->far = 0;
                a->P[0][0] = s_panel_pts[a->ea + g * 4][0]; a->P[0][2] = s_panel_pts[a->ea + g * 4][2];
                a->P[3][0] = s_panel_pts[a->eb + g * 4][0]; a->P[3][2] = s_panel_pts[a->eb + g * 4][2];
            }
            break;
        }
    }
}
static void panel_arcs_update(void)
{
    int g, i;
    if (s_anim) {
        panel_arcs_spawn();
        for (g = 0; g < 2; g++)
            for (i = 0; i < 4; i++) {
                Arc *a = &s_narc[g][i];
                float s, c, dx, dz;
                if (a->life <= 0) continue;
                a->mh1 = (a->hb - a->ha) * 0.33333334f + a->ha;
                a->mh2 = (a->hb - a->ha) * 0.6666667f + a->ha;
                if (a->life > 15) {
                    a->ha += a->dha; a->hb += a->dhb;
                    a->mh1 += (frnd() - 0.5f) * 0.12f;
                    a->mh2 += (frnd() - 0.5f) * 0.12f;
                    if (a->ha > 2.6f && a->dha > 0.0f) a->dha = -a->dha;
                    if (a->hb > 2.6f && a->dhb > 0.0f) a->dhb = -a->dhb;
                    if (a->ha < 1.9f && a->dha < 0.0f) a->dha = -a->dha;
                    if (a->hb < 1.9f && a->dhb < 0.0f) a->dhb = -a->dhb;
                    a->ta0 = (uint8_t)(irnd() & 3);
                    a->tb0 = (uint8_t)(irnd() & 3);
                }
                a->fade = clampf((float)a->life * 0.0625f, 0.0f, 0.95f);
                a->alpha = arc_alpha(a->alpha, a->fade);
                a->ta = a->ta0; a->tb = a->tb0;
                a->P[0][1] = a->ha;
                a->P[3][1] = a->hb;
                s = fsin(-0xE38); c = fcos(-0xE38);
                dx = (a->P[3][0] - a->P[0][0]) * 0.45f;
                dz = (a->P[3][2] - a->P[0][2]) * 0.45f;
                a->P[1][0] = dx * c + dz * s + a->P[0][0];
                a->P[1][2] = (dz * c - dx * s) + a->P[0][2];
                a->P[1][1] = a->mh1;
                a->P[2][0] = (0.0f - dx) * c + (0.0f - dz) * (0.0f - s) + a->P[3][0];
                a->P[2][2] = ((0.0f - dz) * c - (0.0f - dx) * (0.0f - s)) + a->P[3][2];
                a->P[2][1] = a->mh2;
                if (--a->life < 1) s_arcs--;
            }
    }
    for (g = 0; g < 2; g++) for (i = 0; i < 4; i++) far_flag(&s_narc[g][i]);
}
/* Biolab_DrawPanelArc (0x170910) */
static void panel_arcs_draw(int g, int pass)
{
    int i;
    if (s_busy) return;
    d2s_set_blend(0x302, 1);
    for (i = 0; i < 4; i++) {
        const Arc *a = &s_narc[g][i];
        if (a->far == (uint8_t)pass && a->life > 0) arc_draw(a);
    }
    d2s_set_blend(0x302, 0x303);
}

/* ── the floor arcs (E8: 0x1771E0 / 0x1776A0 / 0x170B20, 6 records at
 * 0x6EF280 of 0xE4 bytes; each has a StageFx cylinder entry 0x19-0x1E) ── */
typedef struct {
    int entry;
    D2SFxCyl cyl;
    int8_t life; uint8_t far, ta0, tb0;
    float k1, k2, dk1, dk2;
    uint8_t stop0, stop3, enabled;
    float speed, dir[3];
    Arc a;   /* scale, alpha, types, fade, points */
} FArc;
static FArc s_farc[6];

static int surface_at(float x, float z);
static void farc_ends(FArc *f)   /* Biolab_FloorArcEndpoints (0x170A20) */
{
    float *p3 = f->a.P[3], *p0 = f->a.P[0];
    float f1 = (p3[0] - p0[0]) * 0.33f, f2 = (p3[2] - p0[2]) * 0.33f;
    f->a.P[1][0] = p0[0] + f1 + f->k1 * f->dir[0];
    f->a.P[1][2] = p0[2] + f2 + f->dir[2] * f->k1;
    f->a.P[2][0] = p3[0] + (0.0f - f1) + f->dir[0] * f->k2;
    f->a.P[2][2] = p3[2] + (0.0f - f2) + f->dir[2] * f->k2;
}
static void farcs_reset(void)   /* Biolab_ResetFloorArcs (0x1709B0) */
{
    int k;
    for (k = 0; k < 6; k++) {
        FArc *f = &s_farc[k];
        D2SFxEntry *e;
        memset(f, 0, sizeof *f);
        f->entry = xu16(X_FLOOR_ARCS + (uint32_t)k * 0xE4u);
        e = ent(f->entry);
        f->life = -1;
        f->enabled = 1;
        f->cyl.y0 = 1.0f; f->cyl.pad = 1.0f; f->cyl.y1 = 2.0f; f->cyl.a = 1.0f;
        if (e) {
            f->cyl.x = e->px; f->cyl.z = e->pz; f->cyl.r = e->radius;
            d2s_fx_sfx_bind_cylinder(&s_fx, f->entry, &f->cyl);
        }
    }
}
static void farcs_spawn(void)
{
    int k;
    FArc *f = NULL;
    float len, v[3], m[2];
    int ang;
    if (!s_anim || !s_fight || irnd() % 5 != 0) return;
    for (k = 0; k < 6; k++) if (s_farc[k].life < 1) { f = &s_farc[k]; break; }
    if (!f) return;
    len = frnd() * 0.39999998f + 1.4f;
    ang = (int)((float)(irnd() % 0x168) * 182.04445f);
    v[0] = fsin(ang) * 0.0f + fcos(ang) * len;
    v[1] = 0.0f;
    v[2] = fcos(ang) * 0.0f - fsin(ang) * len;
    f->a.P[0][0] = 0.5f - frnd() * 7.5f;
    f->a.P[0][2] = frnd() * 13.0f + 0.5f;
    f->a.P[3][0] = f->a.P[0][0] + v[0];
    f->a.P[3][2] = f->a.P[0][2] + v[2];
    m[0] = (f->a.P[3][0] - f->a.P[0][0]) * 0.5f + f->a.P[0][0];
    m[1] = (f->a.P[3][2] - f->a.P[0][2]) * 0.5f + f->a.P[0][2];
    if (surface_at(f->a.P[0][0], f->a.P[0][2]) == 4 && surface_at(f->a.P[3][0], f->a.P[3][2]) == 4 && surface_at(m[0], m[1]) == 4) {
        float r = frnd();
        int sg;
        f->stop0 = f->stop3 = 0;
        sg = (irnd() & 1) * -2 + 1;
        f->speed = (float)sg * (r * r * 0.015f + 0.005f);
        f->dir[0] = v[2]; f->dir[1] = 0.0f; f->dir[2] = 0.0f - v[0];
        norm3(f->dir);
        f->a.P[0][1] = 1.0f;
        f->a.P[3][1] = 1.0f;
        f->a.P[1][1] = frnd() * 0.2f + 1.0f;
        s_arcs++;
        f->a.P[2][1] = frnd() * 0.2f + 1.0f;
        sg = (irnd() & 1) * -2 + 1;
        f->life = 60;
        f->ta0 = (uint8_t)(irnd() & 3);
        f->tb0 = (uint8_t)(irnd() & 3);
        f->k1 = frnd() * 0.209999f + 0.110004f;
        f->k2 = frnd() * 0.209999f + 0.110004f;
        r = frnd(); f->dk1 = (r * r * 0.018f + 0.012f) * (float)sg;
        r = frnd(); f->dk2 = (float)(sg * -2 + 1) * (r * r * 0.018f + 0.012f);
        f->a.alpha = frnd() * 0.4f + 0.1f;
        f->a.scale = (frnd() + 1.0f) * 0.5f;
        f->far = 0;
        farc_ends(f);
        return;
    }
    f->life = -1;
}
static void farcs_update(void)
{
    int k;
    if (s_anim) {
        farcs_spawn();
        for (k = 0; k < 6; k++) {
            FArc *f = &s_farc[k];
            D2SFxEntry *e;
            float mx, mz;
            if (f->life <= 0 || !f->enabled) continue;
            f->k1 += f->dk1; f->k2 += f->dk2;
            if (f->k1 > 0.320003f && f->dk1 > 0.0f) f->dk1 = -f->dk1;
            if (f->k2 > 0.320003f && f->dk2 > 0.0f) f->dk2 = -f->dk2;
            if (f->k1 < -0.320003f && f->dk1 < 0.0f) f->dk1 = -f->dk1;
            if (f->k2 < -0.320003f && f->dk2 < 0.0f) f->dk2 = -f->dk2;
            f->ta0 = (uint8_t)(irnd() & 3);
            f->tb0 = (uint8_t)(irnd() & 3);
            f->a.fade = clampf((float)f->life * 0.0625f, 0.0f, 0.95f);
            f->a.alpha = arc_alpha(f->a.alpha, f->a.fade);
            f->a.ta = f->ta0; f->a.tb = f->tb0;
            mx = f->dir[0] * f->speed; mz = f->dir[2] * f->speed;
            if (!f->stop0 && surface_at(f->a.P[0][0] + mx, f->a.P[0][2] + mz) != 4) f->stop0 = 1;
            if (!f->stop3 && surface_at(f->a.P[3][0] + mx, f->a.P[3][2] + mz) != 4) f->stop3 = 1;
            if (!f->stop0) { f->a.P[0][0] += mx; f->a.P[0][2] += mz; }
            if (!f->stop3) { f->a.P[3][0] += mx; f->a.P[3][2] += mz; }
            if (!f->stop0 && !f->stop3) farc_ends(f);
            if (--f->life < 1) s_arcs--;
            f->cyl.x = f->a.P[1][0]; f->cyl.z = f->a.P[1][2];
            if ((e = ent(f->entry)) != NULL) { e->px = f->a.P[1][0]; e->pz = f->a.P[1][2]; e->radius = f->cyl.r; }
        }
    }
    for (k = 0; k < 6; k++) {
        FArc *f = &s_farc[k];
        float dx = f->a.P[2][0] - d2s_eye[0], dz = f->a.P[2][2] - d2s_eye[2];
        if (f->life > 0) f->far = (uint8_t)(s_cam_d2 <= dx * dx + dz * dz);
    }
}
static void farc_draw(int k, int pass)   /* Biolab_DrawFloorArc (0x170B20) */
{
    const FArc *f = &s_farc[k];
    if (s_busy || f->far != (uint8_t)pass || f->life <= 0 || !f->enabled) return;
    d2s_set_blend(0x302, 1);
    arc_draw(&f->a);
    d2s_set_blend(0x302, 0x303);
}

/* ── the events (E11 / E12 / E13) and their flashes ───────────────────── */
/* DOA2U fires Event A on GroundSlamType 3 (0x1796F0) and Event B on 1 / 4
 * over the grating away from the pillars (0x179830; 0x107B60 keeps 1 / 4
 * on Biolab only there), the wall SE on a WallSplatState 1 splat into a
 * 0x1F / 0x20 wall (0x107B60 -> 0x14A380 -> 0x16F780), and the shocks on a
 * WallSplatState 4 / GroundSlamType 2 hit into a 0x14 wall (0x1729D0).
 * DOA3's state edges stand in (d2s.c events_frame, or bl_poll below):
 * Event A on a splat (+0x40 turning 1: DOA3's motions never set type 3,
 * the Yozakura precedent) or on +0x62 turning 3 should DOA3 give it. */
static struct { int f, cool, t; float fog, scr; } s_eva, s_evb;   /* 0xE20B0C.. / 0xE1CBD4.. */
static int s_pend_a = -1, s_pend_b = -1;   /* the fighter that triggered this frame */
/* each event's last spawn, for the replay records (bl_replay): its serial
 * (1..255, 0 none this round), fighter, frames since (saturating at 255)
 * and place (bone 0, in mm: the spawn runs from it, live or replayed) */
typedef struct { uint8_t ser, f; int age; int16_t q[3]; } EvRec;
static EvRec s_ra, s_rb;
static float s_flash_pos[4];               /* 0xE1D35C: the last event's place */
static Flick s_fla, s_flb;                 /* 0xE1EAF8 / 0xE18540: the flash sprites 0xC9 */
static uint32_t s_fog_now[8];
static int s_fog_on, s_fog_was;
static int s_wall_se_t = -1;               /* 0xE1D354 */
static float s_step = 1.0f;                /* 0x6EEC9C: the burst pieces' step */
static uint32_t s_grav;                    /* 0xE1EAF4: the burst pieces' gravity (bits) */

/* Biolab_LightFlicker (0x16EA30): a 10-frame fade with a 0.8..1.0 flicker */
static void flicker_one(Flick *L)
{
    float r;
    if (L->t < 0) return;
    L->v = L->t < 10 ? (float)L->t / 10.0f : 1.0f;
    r = s_anim ? frnd() * 0.19999999f + 0.8f : 0.8f;
    L->v2 = r * 2.0f;
    L->v *= r;
    if (s_anim) { L->t -= 1; if (L->t < -1) L->t = -1; }
}
static void flick_start(Flick *L, const float *p)   /* Biolab_StartFlashA / B (0x172BB0 / 0x172ED0) */
{
    L->t = 30;
    L->p[0] = p[0]; L->p[1] = p[1] - 1.0f; L->p[2] = p[2]; L->p[3] = 1.0f;
    L->v = 1.0f; L->v2 = 2.0f;
}

/* ── the burst particles (E11 / E12: 0x171950 .. 0x16E450) ────────────── */
typedef struct {   /* 0x2C bytes: the sparks 0xE1D4B4 (200) and the ceiling debris 0xE1CB80 (60) */
    float p[3], v[3], k, scale, drag;
    uint16_t obj; int16_t life, drag_until; int8_t delay;
} Piece;
typedef struct { float p[3], v[3]; int16_t life; } Mote;             /* 0x24: 0xE1EAD4 (10) */
typedef struct { float p[3], v[3], a; int16_t life; uint8_t far; } Dust;   /* 0x20: 0xE1D490 (50) */
typedef struct { float p[3], v[3], a, scale; int16_t life, delay; uint8_t far; } Spark;   /* 0x28: 0xE18594 (70) */
static Piece s_spk[200], s_deb[60];
static Mote s_mote[10];
static Dust s_dust[50];
static Spark s_ssp[70];
static int s_dust_f, s_ssp_f;   /* 0xE1D4C0 / 0xE20AD8: the fighter the far flags compare with */

static uint16_t piece_obj(void) { return xu16(0x6EEC90u + (uint32_t)(irnd() % 5) * 2u); }
/* the direction of 0x171950 and its kin: elevation e, a random azimuth */
static void burst_dir(float e_deg, float *d)
{
    int e = (int)(e_deg * 182.04445f), a = (int)((float)(irnd() % 0x168) * 182.04445f);
    float ce = fcos(e), se = fsin(e);
    d[0] = fcos(a) * ce + fsin(a) * 0.0f;
    d[1] = se;
    d[2] = fcos(a) * 0.0f - fsin(a) * ce;
}
static void particles_reset(void)   /* ResetBurstA, ClearBurstA, ResetDebris, ResetSparks, ResetSlamFlash */
{
    int i;
    memset(s_spk, 0, sizeof s_spk); memset(s_deb, 0, sizeof s_deb);
    memset(s_mote, 0, sizeof s_mote); memset(s_dust, 0, sizeof s_dust); memset(s_ssp, 0, sizeof s_ssp);
    for (i = 0; i < 200; i++) { s_spk[i].life = -1; s_spk[i].delay = -1; s_spk[i].obj = piece_obj(); }
    for (i = 0; i < 60; i++) { s_deb[i].life = -1; s_deb[i].delay = -1; s_deb[i].obj = piece_obj(); }
    for (i = 0; i < 10; i++) s_mote[i].life = -1;
    for (i = 0; i < 50; i++) s_dust[i].life = -1;
    for (i = 0; i < 70; i++) s_ssp[i].life = -1;
}
static void spawn_burst(const float *at)   /* Biolab_SpawnBurst (0x171950): 200 sparks at y 0.7 */
{
    int i;
    for (i = 0; i < 200; i++) {
        Piece *q = &s_spk[i];
        float d[3], s, r, u;
        burst_dir((float)(irnd() % 0x1F + 10), d);
        u = frnd(); s = u * u * u * 0.11999999f + 0.23f;
        q->v[0] = d[0] * s; q->v[1] = d[1] * s; q->v[2] = d[2] * s;
        r = (frnd() + 1.0f) * 0.9f;
        q->p[1] = 0.7f - frnd() * 0.0f;
        q->p[0] = at[0] + r * d[0];
        q->p[2] = at[2] + r * d[2];
        u = frnd(); q->drag = u * u * u * 0.026999999f + 0.02f;
        u = frnd(); q->scale = u * u * 0.10000001f + 0.2f;
        q->life = (int16_t)(irnd() % 0x47 + 0x23);
        q->drag_until = (int16_t)((float)q->life * 0.4f);
        q->delay = (int8_t)(int)(frnd() * 7.0f + 3.0f);
    }
}
static void spawn_ceiling(const float *at)   /* Biolab_SpawnCeilingDebris (0x170E50): 60 at y 3.7 */
{
    int i;
    s_grav = 0x3A03126Fu;
    for (i = 0; i < 60; i++) {
        Piece *q = &s_deb[i];
        float d[3], s, r, u;
        burst_dir((float)(irnd() % 0x23), d);
        d[1] = -d[1];
        s = frnd() * 0.095f + 0.0509f;
        q->v[0] = d[0] * s; q->v[1] = d[1] * s; q->v[2] = d[2] * s;
        r = frnd() * 1.5f;
        q->p[1] = 3.7f - frnd() * 0.2f;
        q->p[0] = at[0] + r * d[0];
        q->p[2] = at[2] + r * d[2];
        u = frnd(); q->drag = u * u * 0.012f + 0.01f;
        u = frnd(); u = u * u; q->scale = u * u * 0.10000001f + 0.2f;
        q->life = (int16_t)(irnd() % 0x29 + 0x1E);
        q->drag_until = (int16_t)(q->life / 2);
        q->delay = (int8_t)(int)(frnd() * 17.0f + 3.0f);
    }
}
static void spawn_motes(const float *at)   /* Biolab_SpawnBurstB (0x171290): 10 at y 3.5 */
{
    int i;
    for (i = 0; i < 10; i++) {
        Mote *q = &s_mote[i];
        int a = (int)((float)(irnd() % 0x168) * 182.04445f);
        float d[3], s, r;
        d[0] = fcos(a); d[1] = 0.0f; d[2] = -fsin(a);
        s = frnd() * 0.009f + 0.01f;
        q->v[0] = d[0] * s; q->v[1] = 0.0f; q->v[2] = d[2] * s;
        r = frnd() * 0.6f;
        q->p[1] = 3.500001f;
        q->p[0] = at[0] + r * d[0];
        q->p[2] = at[2] + r * d[2];
        q->life = (int16_t)(irnd() % 0x29 + 0x1E);
    }
}
static void spawn_dust(const float *at, int f)   /* Biolab_SpawnDust (0x171460): 50 at y 4 - 0..1.25 */
{
    int i;
    s_dust_f = f;
    for (i = 0; i < 50; i++) {
        Dust *q = &s_dust[i];
        int a = (int)((float)(irnd() % 0x168) * 182.04445f);
        float d[3], s, r;
        d[0] = fcos(a); d[1] = 0.0f; d[2] = -fsin(a);
        s = frnd() * 0.007f + 0.0049f;
        q->v[0] = d[0] * s; q->v[1] = 0.0f; q->v[2] = d[2] * s;
        r = frnd() * 0.6f;
        q->p[1] = 4.0f;
        q->p[0] = at[0] + r * d[0];
        q->p[2] = at[2] + r * d[2];
        q->p[1] -= frnd() * 1.25f;
        q->a = 0.0f;
        q->life = (int16_t)(irnd() % 0x1F + 0x28);
        q->far = 0;
    }
}
static void spawn_slam_sparks(const float *at, int f)   /* Biolab_SpawnSlamSparks (0x171EF0): 70 at y 0.6 */
{
    int i;
    s_ssp_f = f;
    for (i = 0; i < 70; i++) {
        Spark *q = &s_ssp[i];
        float d[3], s, r;
        burst_dir((float)(irnd() % 0x1E), d);
        s = frnd() * 0.007f + 0.01f;
        q->v[0] = d[0] * s; q->v[1] = d[1] * s; q->v[2] = d[2] * s;
        r = frnd() * 0.4f + 0.5f;
        q->p[0] = at[0] + r * d[0];
        q->p[1] = r * d[1] + 0.6f;
        q->p[2] = at[2] + r * d[2];
        q->p[1] -= frnd() * 0.8f;
        q->scale = frnd() * 0.6f + 0.4f;
        q->a = 0.0f;
        q->life = (int16_t)((irnd() & 0x1F) + 0x32);
        q->delay = 0;
        q->far = 0;
    }
}
/* Biolab_SpawnDebrisPiece (0x170C10): one piece's step; 1 when it moved */
static int piece_step(Piece *q)
{
    if (q->delay > 0) { q->delay--; if (q->delay < 0) q->delay = 0; }
    if (q->delay != 0 || q->life <= 0) return 0;
    {
        float u = frnd(), g = d2s_u2f(s_grav);
        q->k = q->k >= 0.5f ? u * u * 0.4f + 0.1f : (u * u + 1.0f) * 0.5f;
        q->p[0] += s_step * q->v[0]; q->p[1] += q->v[1] * s_step; q->p[2] += q->v[2] * s_step;
        if (q->drag_until <= q->life) {
            q->v[0] -= q->drag * q->v[0]; q->v[2] -= q->drag * q->v[2]; q->v[1] -= q->drag * q->v[1];
        }
        q->v[1] -= g * s_step;
        q->obj = piece_obj();
        if (--q->life < 0) q->life = -1;
    }
    return 1;
}
static void piece_rescale(Piece *q)   /* UpdateBurst / UpdateDebris (0x171C10 / 0x171110) */
{
    float u = frnd();
    q->scale = q->scale < 0.3f ? (u * u + 1.0f) * 0.3f : u * u * 0.10000001f + 0.2f;
}
static void particles_update(void)
{
    int i;
    float ex = d2s_eye[0], ez = d2s_eye[2], fd2, dx, dz;
    if (!s_anim) return;
    for (i = 0; i < 200; i++) if (piece_step(&s_spk[i])) piece_rescale(&s_spk[i]);
    /* (UpdateDebris' trail of 2000 sprites 0xE1AC28 has no draw in DOA2U's frame: left out) */
    for (i = 0; i < 60; i++) if (piece_step(&s_deb[i])) piece_rescale(&s_deb[i]);
    for (i = 0; i < 10; i++) {   /* Biolab_UpdateParticlesA (0x16DBB0) */
        Mote *q = &s_mote[i];
        if (q->life <= 0) continue;
        q->p[0] += q->v[0]; q->p[1] += q->v[1]; q->p[2] += q->v[2];
        q->v[1] -= 0.0001f;
        if (--q->life < 0) q->life = -1;
    }
    {   /* Biolab_UpdateDust (0x171680) */
        uint32_t p = D2S_PLAYERS + (uint32_t)(s_dust_f & 1) * 0x68u;
        dx = MEMF(p + 4u) - ex; dz = MEMF(p + 0xCu) - ez; fd2 = dx * dx + dz * dz;
        for (i = 0; i < 50; i++) {
            Dust *q = &s_dust[i];
            if (q->life < 0) continue;
            if (q->life < 0x1F) {
                float d2;
                q->p[0] += q->v[0]; q->p[1] += q->v[1]; q->p[2] += q->v[2];
                q->v[1] -= 0.0007f;
                dx = q->p[0] - ex; dz = q->p[2] - ez; d2 = dx * dx + dz * dz;
                q->far = (uint8_t)(fd2 <= d2);
                if (q->life < 20) { q->a -= 0.01f; if (q->a <= 0.0f) q->life = -1; }
                else { q->a += 0.04f; q->life--; }
                q->a = clampf(q->a, 0.0f, 1.0f);
            } else q->life--;
        }
    }
    {   /* Biolab_UpdateSparks (0x172170) */
        uint32_t p = D2S_PLAYERS + (uint32_t)(s_ssp_f & 1) * 0x68u;
        dx = MEMF(p + 4u) - ex; dz = MEMF(p + 0xCu) - ez; fd2 = dx * dx + dz * dz;
        for (i = 0; i < 70; i++) {
            Spark *q = &s_ssp[i];
            float d2;
            if (q->delay > 0) { q->delay--; if (q->delay < 0) q->delay = 0; }
            if (q->delay != 0 || q->life <= 0) continue;
            q->p[0] += q->v[0]; q->p[1] += q->v[1]; q->p[2] += q->v[2];
            q->v[0] -= q->v[0] * 0.04f; q->v[1] -= q->v[1] * 0.04f; q->v[2] -= q->v[2] * 0.04f;
            dx = q->p[0] - ex; dz = q->p[2] - ez; d2 = dx * dx + dz * dz;
            q->far = (uint8_t)(fd2 <= d2);
            if (d2 < 9.0f) { q->a *= 0.4f; q->life = 19; }
            if (q->life < 20) { q->a -= 0.01f; if (q->a <= 0.0f) q->life = -1; }
            else { q->a += 0.05f; q->life--; }
            q->a = clampf(q->a, 0.0f, 0.4f);
        }
    }
}
/* one billboard sprite at p in the stage's space, additive or not */
static void sprite(const float *p, float sx, uint32_t obj, float a)
{
    d2s_w = s_stage;
    d2s_w_translate(p[0], p[1], p[2]);
    w_mul(&s_bill);
    d2s_w_scale3(sx, sx, 1.0f);
    fx_put(obj, a);
}
static void flash_draw(const Flick *L, int f, float sk, float ak)   /* Biolab_FlashAObject / FlashBObject (0x172CD0 / 0x172FF0) */
{
    float ey = d2s_eye[1] - 1.0f;
    if (f == 2 || L->t < 0) return;
    d2s_danger_ko();   /* 0x172D04 / 0x173024: DOA2U's 0x87D22C = 2 */
    d2s_w = s_stage;
    d2s_w_translate((L->p[0] - d2s_eye[0]) * 0.75f + d2s_eye[0], (L->p[1] - ey) * 0.75f + ey,
                    (L->p[2] - d2s_eye[2]) * 0.75f + d2s_eye[2]);
    w_mul(&s_bill);
    d2s_w_scale3(L->v2 * sk, L->v2 * sk, 1.0f);
    d2s_set_blend(0x302, 1);
    fx_put(0xC9, L->v * ak);
    d2s_set_blend(0x302, 0x303);
}
/* DrawExtraEntry's entry 0x18 (the bursts' place in the order) */
static void bursts_draw(int pass)
{
    int i, k;
    if (pass == 0) {
        flash_draw(&s_fla, s_eva.f, 1.7f, 1.0f);
        /* Biolab_DrawBurstA (0x16DAE0): the ceiling debris, each with a glow 0xC0 */
        d2s_set_blend(0x302, 1);
        for (i = 0; i < 60; i++) {
            const Piece *q = &s_deb[i];
            float a;
            if (q->life <= 0 || q->delay != 0) continue;
            a = q->life < 10 ? (float)q->life * 0.1f : 1.0f;
            sprite(q->p, q->scale, q->obj, a);
            fx_put(0xC0, q->k * a);
        }
        /* Biolab_DrawDebris (0x16DC80): the motes, glow 0xC0 */
        for (i = 0; i < 10; i++) {
            const Mote *q = &s_mote[i];
            if (q->life <= 0) continue;
            sprite(q->p, 1.0f, 0xC0, q->life < 20 ? (float)q->life / 20.0f : 1.0f);
        }
        d2s_set_blend(0x302, 0x303);
    }
    /* Biolab_DrawDust (0x16DE20): three objects, 16 each, normal blending */
    for (k = 0; k < 3; k++) {
        uint32_t obj = xu16(0x6EECA0u + (uint32_t)k * 2u);
        for (i = k * 16; i < k * 16 + 16; i++) {
            const Dust *q = &s_dust[i];
            if (q->life < 0 || q->life >= 0x1F || q->far != (uint8_t)pass) continue;
            sprite(q->p, 1.0f, obj, q->a);
        }
    }
    if (pass == 0) {
        flash_draw(&s_flb, s_evb.f, 0.9f, 0.8f);
        /* Biolab_DrawSparks (0x16E110): every other one with a glow 0xC0 */
        d2s_set_blend(0x302, 1);
        for (i = 0; i < 200; i++) {
            const Piece *q = &s_spk[i];
            float a;
            if (q->life <= 0 || q->delay != 0) continue;
            a = q->life < 0x23 ? (float)q->life * 0.028571429f : 1.0f;
            sprite(q->p, q->scale, q->obj, a);
            if (!(i & 1)) fx_put(0xC0, q->k * a);
        }
        d2s_set_blend(0x302, 0x303);
    }
    /* Biolab_DrawSlamFlash (0x16E450): three objects, 23 each, additive */
    d2s_set_blend(0x302, 1);
    for (k = 0; k < 3; k++) {
        uint32_t obj = xu16(0x6EECA8u + (uint32_t)k * 2u);
        for (i = k * 23; i < k * 23 + 23; i++) {
            const Spark *q = &s_ssp[i];
            if (q->life <= 0 || q->delay != 0 || q->far != (uint8_t)pass) continue;
            sprite(q->p, q->scale, obj, q->a);
        }
    }
    d2s_set_blend(0x302, 0x303);
}

/* ── the events ───────────────────────────────────────────────────────── */
static void fog_flash(float k);
static void q_from_bone(int f, int16_t *q)   /* bone 0 in mm */
{
    float p[4] = { 0, 0, 0, 1.0f };
    int i;
    d2s_bone_pos(f, 0, p);
    for (i = 0; i < 3; i++) {
        float v = clampf(p[i] * 1000.0f, -32767.0f, 32767.0f);
        q[i] = (int16_t)(v < 0.0f ? v - 0.5f : v + 0.5f);
    }
}
/* Biolab_SplatEvent_Spawn (0x177A30) / SlamEvent_Spawn (0x177D10) at a
 * place: the pieces from the event's stream, the timers, the flash */
static void event_spawn(int which, const EvRec *r)
{
    float p[4];
    int f = r->f & 1;
    p[0] = (float)r->q[0] * 0.001f; p[1] = (float)r->q[1] * 0.001f; p[2] = (float)r->q[2] * 0.001f; p[3] = 1.0f;
    s_lrng = ev_seed(which, r->ser, r->q[0], r->q[2]);
    s_lrng_on = 1;
    if (!which) {
        s_eva.f = f; s_eva.cool = 20; s_eva.t = 20;
        spawn_burst(p);
        spawn_ceiling(p);
        spawn_motes(p);
        spawn_dust(p, f);
    } else {
        s_evb.f = f; s_evb.cool = 20; s_evb.t = 8;
        s_grav = 0x3B5ED289u;
        spawn_burst(p);
        spawn_slam_sparks(p, f);
    }
    s_lrng_on = 0;
    memcpy(s_flash_pos, p, sizeof s_flash_pos);
    flick_start(which ? &s_flb : &s_fla, p);
    if (!d2s_replay()) d2s_fx_se_at_fighter(0xBD, f);   /* DOA3 has no stage SEs in its replay */
    *(which ? &s_rb : &s_ra) = *r;
    (which ? &s_rb : &s_ra)->age = 0;
}
/* Biolab_SplatEvent_Start (0x177AD0) / SlamEvent_Start (0x177DB0) after
 * the spawn, then the fog / screen factors of SplatEvent_Update (0x1796F0)
 * / SlamEvent_Update (0x179830): one frame of an event's state */
static void event_tick(int which)
{
    struct { int f, cool, t; float fog, scr; } *ev = which ? (void *)&s_evb : (void *)&s_eva;
    if (--ev->cool < 0) ev->cool = -1;
    if (--ev->t < 0) ev->t = -1;
    /* FlashAState / FlashBState (0x172C50 / 0x172F70): entry 0x18's cylinder at the flash */
    s_burst_cyl.x = s_flash_pos[0]; s_burst_cyl.y0 = 4.0f; s_burst_cyl.z = s_flash_pos[2];
    s_burst_cyl.pad = 1.0f; s_burst_cyl.y1 = 1.0f; s_burst_cyl.r = 1.0f;
    if (ent(0x18)) { ent(0x18)->px = s_flash_pos[0]; ent(0x18)->pz = s_flash_pos[2]; ent(0x18)->radius = 1.0f; }
    flicker_one(which ? &s_flb : &s_fla);
    if (!which) {
        if (s_eva.t <= 10) {
            if (s_eva.t < 1) { s_eva.fog = 0.0f; s_eva.scr = 0.0f; }
            else {
                float t = (float)(10 - s_eva.t) / 10.0f, t3 = t * t * t;
                s_eva.fog = clampf(1.0f - t3 * t3, 0.0f, 1.0f);
                s_eva.scr = clampf(1.0f - t3, 0.0f, 1.0f);
            }
        } else {
            s_eva.fog = s_eva.fog != 1.0f ? 1.0f : 0.986f;
            s_eva.scr = 1.0f;
        }
    } else {
        if (s_evb.t > 5) { s_evb.fog = 1.0f; s_evb.scr = 1.0f; }
        else if (s_evb.t <= 0) { s_evb.fog = 0.0f; s_evb.scr = 0.0f; }
        else {
            float t = (float)(5 - s_evb.t) / 5.0f, t3 = t * t * t;
            s_evb.scr = clampf(1.0f - t, 0.0f, 1.0f);
            s_evb.fog = clampf(1.0f - t3 * t3, 0.0f, 1.0f);
        }
    }
}
/* One moving frame of the events, in Biolab_UpdateAndDraw's order: Event
 * A (its spawn, a: NULL none), the pieces, Event B (b). The fight runs it
 * with the fighters' triggers (events_live), the KO replay with the
 * played records' spawns (events_replay). */
static void events_frame(const EvRec *a, const EvRec *b)
{
    if (s_fight) { if (a) event_spawn(0, a); event_tick(0); }
    particles_update();
    if (s_fight) { if (b) event_spawn(1, b); event_tick(1); }
}
static void events_clear(void)   /* Biolab_ResetFlashA / B, ResetBurstA .. ResetSlamFlash: the replay's rebuild */
{
    particles_reset();
    memset(&s_eva, 0, sizeof s_eva); memset(&s_evb, 0, sizeof s_evb);
    s_eva.f = s_evb.f = 2; s_eva.cool = s_eva.t = s_evb.cool = s_evb.t = -1;
    s_fla.t = s_flb.t = -1;
    s_grav = 0x3A03126Fu;
}
static void events_live(void)   /* a fight's frame: a trigger (ev_take) spawns once the event's 20 frames are over */
{
    EvRec a, b;
    int sa = s_fight && s_pend_a >= 0 && s_eva.cool < 1, sb = s_fight && s_pend_b >= 0 && s_evb.cool < 1;
    if (sa) { a.ser = next_ser(s_ra.ser, 0xFF); a.f = (uint8_t)s_pend_a; a.age = 0; q_from_bone(s_pend_a, a.q); }
    if (sb) { b.ser = next_ser(s_rb.ser, 0xFF); b.f = (uint8_t)s_pend_b; b.age = 0; q_from_bone(s_pend_b, b.q); }
    s_pend_a = s_pend_b = -1;
    events_frame(sa ? &a : NULL, sb ? &b : NULL);
}
/* Biolab_FogFlashA / B (0x16D810 / 0x16DF20): the fog toward 0x6EEC40 */
static void fog_flash(float k)
{
    const uint32_t *to = (const uint32_t *)doa2u_xbe_at(X_FOG_FLASH, 32);
    const D2SStageTables *tb = d2s_tables(D2S_BIOLAB);
    int i;
    if (!to || !tb || !(k > 0.0f)) return;
    if (k >= 1.0f) memcpy(s_fog_now, to, 32);
    else {
        s_fog_now[0] = to[0];
        for (i = 1; i < 8; i++) s_fog_now[i] = d2s_f2u((d2s_u2f(to[i]) - d2s_u2f(tb->fog[i])) * k + d2s_u2f(tb->fog[i]));
    }
    s_fog_on = 1;
}
const uint32_t *bl_fog(void) { return s_fog_on ? s_fog_now : NULL; }

/* ── the shocks (E9 / E10): a hit into the electrified walls ──────────── */
/* Biolab_FlagShockedFighters (0x1729D0) flags a fighter; within 3.0 of a
 * pillar Biolab_PillarShockArcs (0x178010) runs: the shock light at the
 * fighter (0xE1CB9C), SE 188, 2 x 4 bolts from the pillar's two electrodes
 * nearest the fighter (in angle) to random bones 0-13, 40 frames; else
 * Biolab_PanelShockArcs (0x178660 / 0x173690) from the wall panels' points.
 * The bolts' shape per frame (0x179960 / 0x178610) is approximated with the
 * ambient arcs' bolt: the ends wobble, the middle points bow at random. */
typedef struct { int life, f, bone, pillar; float src[3]; Arc a; } Shock;
static Shock s_shk[2][8];   /* [0] pillars (0xE1D3B0), [1] panels */
static int s_shock_cool[2] = { -1, -1 };
typedef struct { uint8_t ser, geo; int age; } ShRec;   /* each fighter's last shock, for the replay records */
static ShRec s_rs[2];

static void shock_point(const Shock *s, float *o)   /* the bolt's source, wobbling */
{
    o[0] = s->src[0] + (frnd() - 0.5f) * 0.2f;
    o[1] = s->src[1] + (frnd() - 0.5f) * 0.2f;
    o[2] = s->src[2] + (frnd() - 0.5f) * 0.2f;
}
/* the shock's sources: set 0 the pillar kp's electrode idx, 1 the wall panels' point idx */
static void shock_src(int set, int kp, int idx, float *o)
{
    if (set == 0) {
        int ea = s_electrode[kp * 5 + (idx < 5 ? idx : 4)];
        o[0] = fcos(ea) * 1.75f + s_pillar[kp][0];
        o[1] = s_pillar[kp][1];
        o[2] = fsin(ea) * -1.75f + s_pillar[kp][2];
    } else memcpy(o, s_panel_pts[idx & 7], 12);
}
/* Biolab_PillarShockArcs / PanelShockArcs' choice for fighter f: the set
 * (within 3.0 of a pillar: its electrodes nearest in angle, else the wall
 * panels' points nearest), as set | pillar << 1 | first << 2 | second << 5 */
static int shock_geo(int f)
{
    float best = 100000.0f, dd[8];
    int k, kp = 0, i, j, set, order[8], n = 0;
    uint32_t p = D2S_PLAYERS + (uint32_t)f * 0x68u;
    float fx = MEMF(p + 4u), fz = MEMF(p + 0xCu);
    for (k = 0; k < 2; k++) {
        float dx = fx - s_pillar[k][0], dz = fz - s_pillar[k][2];
        if (dx * dx + dz * dz < best) { best = dx * dx + dz * dz; kp = k; }
    }
    set = best < 9.0f ? 0 : 1;
    if (set == 0) {
        int16_t fa = (int16_t)(atan2f(-(fz - s_pillar[kp][2]), fx - s_pillar[kp][0]) * 10430.378f);
        for (i = 0; i < 5; i++) {
            int16_t d = (int16_t)((int16_t)s_electrode[kp * 5 + i] - fa);
            dd[n++] = (float)(d < 0 ? -d : d);
        }
    } else
        for (i = 0; i < 8; i++) {
            float dx = fx - s_panel_pts[i][0], dz = fz - s_panel_pts[i][2];
            dd[n++] = dx * dx + dz * dz;
        }
    for (i = 0; i < n; i++) order[i] = i;
    for (i = 0; i < n; i++) for (j = i + 1; j < n; j++) if (dd[order[j]] < dd[order[i]]) { k = order[i]; order[i] = order[j]; order[j] = k; }
    return set | kp << 1 | order[0] << 2 | order[1] << 5;
}
/* the shock (0x178010 / 0x178660): the light at the fighter, SE 188, 2 x 4
 * bolts from the two sources to random bones 0-13 (the shock's stream),
 * 40 frames */
static void shock_start(int f, int geo, uint8_t ser)
{
    float b[4] = { 0, 0, 0, 1 };
    int i, set = geo & 1, kp = geo >> 1 & 1;
    s_shock_cool[f] = 40;
    d2s_bone_pos(f, 0, b);
    if (set == 0) flick_start(&s_flick[f], b); else flick_start(&s_flick2[f], b);
    if (s_anim && !d2s_replay()) d2s_fx_se_at_fighter(0xBC, f);
    s_lrng = ev_seed(2 + f, ser, geo, 0);
    s_lrng_on = 1;
    for (i = 0; i < 8; i++) {
        Shock *s = &s_shk[set][i];
        memset(s, 0, sizeof *s);
        s->life = 40;
        s->f = f;
        s->pillar = kp;
        s->bone = irnd() % 14;
        shock_src(set, kp, geo >> (i < 4 ? 2 : 5) & 7, s->src);
        s->a.alpha = frnd() * 0.4f + 0.1f;
        s->a.scale = (frnd() + 1.0f) * 0.5f;
    }
    s_lrng_on = 0;
    s_rs[f].ser = ser; s_rs[f].geo = (uint8_t)geo; s_rs[f].age = 0;
}
static void shocks_update(void)
{
    int set, i, k;
    for (k = 0; k < 2; k++) {
        if (s_anim && s_shock_cool[k] >= 0) s_shock_cool[k]--;
        flicker_one(&s_flick[k]);
        if (s_anim) flicker_one(&s_flick2[k]);
    }
    if (!s_anim) return;
    for (set = 0; set < 2; set++)
        for (i = 0; i < 8; i++) {
            Shock *s = &s_shk[set][i];
            float b[4] = { 0, 0, 0, 1 }, n[3], d[3];
            if (s->life <= 0) continue;
            shock_point(s, s->a.P[0]);
            d2s_bone_pos(s->f, s->bone, b);
            memcpy(s->a.P[3], b, 12);
            for (k = 0; k < 3; k++) d[k] = s->a.P[3][k] - s->a.P[0][k];
            n[0] = -d[2]; n[1] = 0.0f; n[2] = d[0];
            norm3(n);
            for (k = 0; k < 3; k++) {
                float o1 = (frnd() - 0.5f) * 0.5f, o2 = (frnd() - 0.5f) * 0.5f;
                s->a.P[1][k] = s->a.P[0][k] + d[k] * 0.33f + n[k] * o1 + (k == 1 ? o2 : 0.0f);
                s->a.P[2][k] = s->a.P[0][k] + d[k] * 0.67f + n[k] * o2 + (k == 1 ? o1 : 0.0f);
            }
            s->a.ta = (uint8_t)(irnd() & 3);
            s->a.tb = (uint8_t)(irnd() & 3);
            s->a.fade = clampf((float)s->life / 16.0f, 0.0f, 0.95f);
            s->a.alpha = arc_alpha(s->a.alpha, s->a.fade);
            if ((irnd() & 0x1F) == 0) s->a.scale = 1.25f;
            else if (s->a.scale > 1.0f) s->a.scale -= 0.1f;
            s->life--;
        }
}
static void shocks_draw(int set)   /* Biolab_DrawPillarShockArc / DrawPanelShockArc (0x179960 / 0x178610) */
{
    int i;
    d2s_set_blend(0x302, 1);
    for (i = 0; i < 8; i++) if (s_shk[set][i].life > 0) {
        d2s_danger_ko();   /* Biolab_DrawArcGlow 0x173189: DOA2U's 0x87D22C = 2 */
        arc_draw(&s_shk[set][i].a);
    }
    d2s_set_blend(0x302, 0x303);
}
/* Biolab_UpdateBusyFlag (0x16F470) */
static void busy_update(void)
{
    int k, b = 0;
    if (!s_anim) return;
    if (s_eva.t > 10 || s_evb.t > 5) b = 1;
    for (k = 0; k < 2; k++) if (s_flick[k].t >= 0 || s_flick2[k].t >= 0) b = 1;
    s_busy = b;
}

/* ── the footstep surface (StageSurfaceSE_Biolab 0x16FF00) ────────────── */
/* 0 off the grating (DOA2U floor 8), 3 within the pillars' radius, else 4
 * (Biolab_IsOnArcFloor 0x175CD0: the floor arcs and Event B's floor). */
static int surface_at(float x, float z)
{
    int k;
    if (doa2u_stage_floor_type(D2S_BIOLAB, 0, x, z) != 8) return 0;
    for (k = 0; k < 2; k++) {
        float dx = s_pillar[k][0] - x, dz = s_pillar[k][2] - z;
        if (dx * dx + dz * dz < s_surf_r2) return 3;
    }
    return 4;
}
int bl_surface(float x, float z) { return s_ready ? surface_at(x, z) : 0; }

/* ── DOA2U's stage events on DOA3's state edges ───────────────────────── */
static int s_ev_core;          /* the core calls bl_event (the k_g row names it) */
static int s_shock_req[2];
static void ev_take(int f, int kind, int w)
{
    int k = kind & 0xFF, t = (kind >> 8) & 0xFF;
    uint32_t p = D2S_PLAYERS + (uint32_t)f * 0x68u;
    if (f < 0 || f > 1) return;
    /* 2026-12-20: the full electrified walls are DOA3's danger wall 0xC (the
     * converter's danger-group rule), so a triggered splat on them is state 4
     * (D2S_EV_OVER_WALL) whatever DOA2U wall lies within 1.5; a slam counts
     * where DOA2U keeps it (0x105030); a plain splat near a 0x14 wall stands
     * for the low cut pieces (DOA3's low wall gives no state 4) */
    if (k == D2S_EV_OVER_WALL || (k == D2S_EV_SLAM_WALL && d2s_slam_wall_kept2u(f)) || (k == D2S_EV_SPLAT && w == 0x14)) {
        s_shock_req[f] = 1;   /* the electrified walls: the shock, not the burst */
        return;
    }
    if (k == D2S_EV_SPLAT) {
        s_pend_a = f;
        /* Biolab_OnWallEvent (0x16F780): SE 187 on a splat into a 0x1F / 0x20 wall */
        if ((w == 0x1F || w == 0x20) && s_wall_se_t < 0) { s_wall_se_t = 10; d2s_fx_se_at_fighter(0xBB, f); }
    }
    if (k == D2S_EV_SLAM_GROUND && (t == 1 || t == 4) && surface_at(MEMF(p + 4u), MEMF(p + 0xCu)) == 4) s_pend_b = f;
}
void bl_event(int f, int kind, int wall2u)
{
    s_ev_core = 1;
    if (s_ready) ev_take(f, kind, wall2u);
}
/* Until the k_g row names bl_event: the same edges as d2s.c events_frame */
static void ev_poll(void)
{
    static uint8_t prev[2][3];
    int f;
    if (s_ev_core) return;
    if (!d2s_live_fight() || MEM8(A_PAUSED) == 1) { memset(prev, 0, sizeof prev); return; }
    for (f = 0; f < 2; f++) {
        uint32_t p = D2S_PLAYERS + (uint32_t)f * 0x68u;
        uint8_t slam = (uint8_t)d2s_slam_type(f), splat = MEM8(p + 0x40u), wt = MEM8(D2S_VA(0x9B2898u) + (uint32_t)f);
        int w = -1;
        if ((slam && slam != prev[f][0]) || (splat && splat != prev[f][1]))
            w = doa2u_stage_wall_type2u(D2S_BIOLAB, 0, MEMF(p + 4u), MEMF(p + 0xCu), 1.5f, NULL);
        if (slam != prev[f][0] && (slam == 1 || slam == 4)) ev_take(f, D2S_EV_SLAM_GROUND | slam << 8, w);
        if (slam != prev[f][0] && slam == 2) ev_take(f, D2S_EV_SLAM_WALL, w);
        if (splat != prev[f][1] && splat == 1) ev_take(f, D2S_EV_SPLAT, w);
        if (splat != prev[f][1] && splat == 4) ev_take(f, D2S_EV_OVER_WALL, w);
        prev[f][0] = slam; prev[f][1] = splat; prev[f][2] = wt;
    }
}
/* One moving frame of the shocks: fighter 0's start, fighter 1's (s0 / s1:
 * NULL none), then the bolts and lights (the fight: shocks_live, the KO
 * replay: shocks_replay) */
static void shocks_frame(const ShRec *s0, const ShRec *s1)
{
    if (s0) shock_start(0, s0->geo, s0->ser);
    if (s1) shock_start(1, s1->geo, s1->ser);
    shocks_update();
}
static void shocks_live(void)
{
    ShRec r[2];
    int f, go[2];
    for (f = 0; f < 2; f++) {
        go[f] = s_shock_req[f] && s_shock_cool[f] < 0;
        if (go[f]) { r[f].ser = next_ser(s_rs[f].ser, 0xFF); r[f].geo = (uint8_t)shock_geo(f); r[f].age = 0; }
        s_shock_req[f] = 0;
    }
    shocks_frame(go[0] ? &r[0] : NULL, go[1] ? &r[1] : NULL);
}
static void shocks_clear(void)
{
    int k;
    memset(s_shk, 0, sizeof s_shk);
    for (k = 0; k < 2; k++) { s_flick[k].t = -1; s_flick2[k].t = -1; s_shock_cool[k] = -1; }
}

/* ── the tanks (E14-E18: Biolab_DrawTank 0x179E20) ────────────────────── */
/* The glass 0x38 at each tank's matrix (0xE21250, built by the static
 * initialiser 0x342B30 from its PUSH immediates: translate, then Z, Y, X
 * in radians), the liquid (0x6EECD8) under the tank fog 0x6EEC60 and the
 * front (0x6EECE0). Left out: the refraction family (0x27FFC0-0x281B00:
 * no host pass), the bubbles (0x16F050), the water ripple and the wobble
 * (0x174E10), the scroll object (0x16EBC0), the occupant (cutscenes). */
static D2SMat s_tank_m[3];
static int s_tank_ok;
static int push_imm(uint32_t va, float *o)
{
    uint8_t b[5];
    if (!doa2u_xbe_read(va, b, 5) || b[0] != 0x68) return 0;
    *o = d2s_u2f((uint32_t)b[1] | (uint32_t)b[2] << 8 | (uint32_t)b[3] << 16 | (uint32_t)b[4] << 24);
    return 1;
}
static uint32_t rad16(float r) { return (uint32_t)(int32_t)(r * 10430.378f) & 0xFFFFu; }
static void tank_mats(void)
{
    static const uint32_t base[3] = { 0x342B35u, 0x342B8Du, 0x342BE5u };
    int k, ok = 1;
    for (k = 0; k < 3; k++) {
        float z, y, x, rz, ry, rx;
        uint32_t b = base[k];
        ok &= push_imm(b, &z) & push_imm(b + 5u, &y) & push_imm(b + 10u, &x);
        ok &= push_imm(b + 0x14u, &rz) & push_imm(b + 0x1Eu, &ry) & push_imm(b + 0x28u, &rx);
        if (!ok) break;
        memset(&d2s_w, 0, sizeof d2s_w);
        d2s_w.m[0] = d2s_w.m[5] = d2s_w.m[10] = d2s_w.m[15] = 1.0f;
        d2s_w_translate(x, y, z);
        d2s_w_rot_z(rad16(rz));
        d2s_w_rot_y(rad16(ry));
        d2s_w_rot_x(rad16(rx));
        s_tank_m[k] = d2s_w;
    }
    s_tank_ok = ok;
}
/* Biolab_TankBubbles (E16: _Update 0x178A70, _Step 0x174B70, reset
 * 0x178A00, drawn by Biolab_DrawTankInner 0x16F050): 12 a tank rising from
 * one of the three vents 0x6EED08 (turned by the tank's 0x6EEB18 against
 * tank 0's), respawned 1.0 above the tank's base or when their life ends;
 * a new sideways push every 20 frames. Point sprites of the stage's
 * texture 0 with the parameters 0x6EECEC (0x265E60). */
typedef struct { float p[3], v[3], a[3]; int on, life; } Bubble;
static Bubble s_bub[3][12];
static uint32_t s_bub_buf;   /* guest: 36 points of 16 bytes */
static void bubble_step(int k, Bubble *q)
{
    int ang = (int)xu16(X_TANK_ROT + (uint32_t)k * 2u) - (int)xu16(X_TANK_ROT);
    uint32_t v = 0x6EED08u + (uint32_t)(irnd() % 3) * 12u;
    float vx = xf(v), vy = xf(v + 4u), vz = xf(v + 8u), c = fcos(ang), sn = fsin(ang);
    q->on = 1;
    q->p[0] = s_tank[k][0] + sn * vz + c * vx;
    q->p[1] = s_tank[k][1] + vy;
    q->p[2] = s_tank[k][2] + (c * vz - sn * vx);
    q->p[0] += (frnd() - 0.5f) * 0.02f;
    q->p[1] += (frnd() - 0.5f) * 0.02f;
    q->p[2] += (frnd() - 0.5f) * 0.02f;
    q->v[0] = 0.0f; q->v[1] = 0.005f; q->v[2] = 0.0f;
    q->a[0] = q->a[1] = q->a[2] = 0.0f;
    q->life = irnd() % 0x32 + 0x78;
}
static void bubbles_reset(void)
{
    int k, i;
    for (k = 0; k < 3; k++)
        for (i = 0; i < 12; i++) { bubble_step(k, &s_bub[k][i]); s_bub[k][i].p[1] += (float)i * 0.1f; }
}
static void bubbles_update(void)
{
    int k, i;
    if (!s_anim) return;
    for (k = 0; k < 3; k++)
        for (i = 0; i < 12; i++) {
            Bubble *q = &s_bub[k][i];
            if (q->life < 1 || q->p[1] - s_tank[k][1] > 1.0f) { bubble_step(k, q); continue; }
            q->p[0] += q->v[0]; q->p[1] += q->v[1]; q->p[2] += q->v[2];
            q->v[0] += q->a[0]; q->v[1] += q->a[1]; q->v[2] += q->a[2];
            if (q->life % 0x14 == 0) {
                float ax = (frnd() - 0.5f) * 0.0001f, az = (frnd() - 0.5f) * 0.0001f;
                q->a[0] = ax; q->a[2] = az;
                if (fabsf(ax + q->v[0]) > 0.0005f && ax * q->v[0] > 0.0f) q->a[0] = -ax;
                if (fabsf(az + q->v[2]) > 0.0005f && az * q->v[2] > 0.0f) q->a[2] = -az;
            }
            q->life--;
        }
}
static void bubbles_draw(int k)
{
    D2SPoints pt;
    float f = d2s_point_scale();
    uint32_t n = 0, at;
    int i;
    if (!s_bub_buf) return;
    for (i = 0; i < 12; i++) {
        const Bubble *q = &s_bub[k][i];
        float *o;
        if (q->life < 0 || !q->on) continue;
        at = s_bub_buf + ((uint32_t)k * 12u + n) * 16u;
        o = (float *)XBOX_PTR(at);
        o[0] = q->p[0]; o[1] = q->p[1] + 1.0f; o[2] = q->p[2];   /* the stage's space: world + (0, 1, 0) */
        MEM32(at + 12u) = 0xFFFFFFFFu;
        n++;
    }
    if (!n) return;
    pt.size = xf(0x6EECECu) * f; pt.a = xf(0x6EECF0u); pt.b = xf(0x6EECF4u); pt.c = xf(0x6EECF8u);
    pt.max = xf(0x6EECFCu) * f; pt.min = xf(0x6EED00u) * f;
    pt.src = 0x302; pt.dst = 0x303; pt.tex_colour = 1;
    d2s_points_begin(&pt);
    d2s_points_draw(d2s_tex_at(0), s_bub_buf + (uint32_t)k * 12u * 16u, n);
    d2s_points_end();
}

/* Biolab_TankWobble (E17: _Update 0x174E10, _Step 0x16F2C0, reset
 * 0x16F1D0): a fighter splatted (WallSplatState 1, DOA3's Player +0x40)
 * within 1.0 (xz) of a tank kicks three springs: the glass's height
 * (+-0.5) and its X / Z tilt (+-4000), applied in Biolab_DrawTankGlass.
 * (The vertex-buffer wobble 0x16FB70 and its snapshots 0x16F8D0 run only
 * in cutscene 7, the occupant scene: left out with E26.) */
static struct { int t; float y, vy, ay, rx, vrx, arx, rz, vrz, arz; } s_wob[3];   /* 0xE1E9C8, 0x28 each */
typedef struct { uint8_t ser, signs; int age; } WbRec;   /* each tank's last kick (serial 1..31), for the replay records */
static WbRec s_rw[3];
static void wobble_kick(int k, int signs, uint8_t ser)   /* Biolab_TankWobble_Step (0x16F2C0): the springs' push, its signs */
{
    s_wob[k].vy = (float)((signs & 1) * -2 + 1) * 0.06f;
    s_wob[k].vrx = (float)((signs >> 1 & 1) * -2 + 1) * 13500.0f;
    s_wob[k].vrz = (float)((signs >> 2 & 1) * -2 + 1) * 12400.0f;
    s_wob[k].t = 10;
    s_rw[k].ser = ser; s_rw[k].signs = (uint8_t)signs; s_rw[k].age = 0;
}
/* One moving frame of the tanks: the kicks (kick[k]: NULL none), then
 * every tank's springs */
static void wobble_frame(const WbRec **kick)
{
    int k;
    for (k = 0; k < 3; k++) if (kick[k]) wobble_kick(k, kick[k]->signs, kick[k]->ser);
    for (k = 0; k < 3; k++) {
        {
            float *w = &s_wob[k].y;   /* y, vy, ay, rx, vrx, arx, rz, vrz, arz */
            w[2] = (0.0f - w[0]) * 10.0f - w[1];
            w[1] += w[2] * 0.08f;
            w[0] = clampf(w[1] * 0.08f + w[0], -0.5f, 0.5f);
            w[5] = (0.0f - w[3]) * 13.0f - w[4] * 1.2f;
            w[4] += w[5] * 0.02f;
            w[3] = clampf(w[4] * 0.02f + w[3], -4000.0f, 4000.0f);
            w[8] = (0.0f - w[6]) * 10.0f - w[7] * 1.7f;
            w[7] += w[8] * 0.02f;
            w[6] = clampf(w[7] * 0.02f + w[6], -4000.0f, 4000.0f);
        }
        if (--s_wob[k].t < 0) s_wob[k].t = -1;
    }
}
static void wobble_live(void)   /* a fight's frame: a splat within 1.0 kicks the tank, every frame it lasts (0x174E10) */
{
    WbRec r[3];
    const WbRec *kick[3] = { NULL, NULL, NULL };
    int k, f;
    for (k = 0; k < 3; k++) {
        if (s_fight) for (f = 0; f < 2; f++) {
            uint32_t p = D2S_PLAYERS + (uint32_t)f * 0x68u;
            float dx = MEMF(p + 4u) - s_tank[k][0], dz = MEMF(p + 0xCu) - s_tank[k][2];
            if (MEM8(p + 0x40u) == 1 && dx * dx + dz * dz < 1.0f) {
                r[k].ser = next_ser(s_rw[k].ser, 0x1F);
                r[k].signs = (uint8_t)((irnd() & 1) | (irnd() & 1) << 1 | (irnd() & 1) << 2);
                r[k].age = 0;
                kick[k] = &r[k];
                break;
            }
        }
    }
    wobble_frame(kick);
}
static void wobble_clear(void)
{
    int k;
    memset(s_wob, 0, sizeof s_wob);
    for (k = 0; k < 3; k++) s_wob[k].t = -1;
}

/* â”€â”€ the KO replay (D2S_REPLAY_BYTES a record) â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€
 * DOA2U records Biolab's one-shot effects in each ReplayData record: the
 * events' fighter while the event is 0-3 frames old, else 2 (+0x48 bits
 * 0-1 A, 2-3 B: Biolab_SplatEvent_Start 0x177AD0 / SlamEvent_Start
 * 0x177DB0), the shocked fighters (+0x44 / +0x46, Biolab_FlagShocked-
 * Fighters 0x1729D0), the wall SE's fighter (+0x49, 0x175470) and the
 * kicked tanks (+0x4A, Biolab_TankWobble_Update 0x174E10: kicked within 5
 * frames). Played forwards, each fires again on a recorded fighter when its
 * own timer says more than 4 frames since its last; played backwards
 * (g_bReplayPlayBackwards 0x8A7ED4: Stage_IsReplayPlayback 0x18E360 is 1)
 * nothing fires and every effect is cleared each frame (the reset blocks
 * of 0x177AD0 / 0x177DB0 / 0x17A510, as on StageWork +0x87 or a jump,
 * g_bReplayPlayJumped 0x8A7BE1). DOA3's replay starts with the round reset
 * (d2s.c replay_start: DOA2U's +0x87), plays a record twice when slowed and
 * runs backwards, so here each record keeps the effects' last start
 * instead: its serial, fighter, frames since and place (events), source
 * choice (shocks), push signs (tanks), with the round's frame count. A
 * played record steps the shown state on to it (the start that happened
 * between at its frame: the same spawn from the same stream, so the pieces
 * fly as in the fight); a record played again changes nothing (the effects
 * move with the records, not the draws); anything else (the replay's first
 * record, a rewind, a jump) rebuilds the record's state from a cleared
 * stage: each effect still going started again at its place and stepped on
 * to its age, the older first (A / B share the sparks and the gravity, the
 * two fighters' shocks share the bolts). DOA3 plays no stage SEs in its
 * replay, so the wall SE (+0x49) is not kept. A tank pushed again while
 * still swinging, rebuilt, swings from its last push alone.
 * Bytes: 0 1 = written; A: 1 serial, 2 fighter, 3 frames since, 4-9 place
 * (mm); B: 10-18 the same; 19-21 / 22-24 fighter 0 / 1's shock: serial,
 * frames since, sources (shock_geo); 25-27 the tanks' serial << 3 |
 * signs, 28-30 their frames since; 31 the round's frame (mod 256). */
#define EV_LIVE 200   /* frames an event's effects last at most (pieces 116, dust ~100) */
#define SH_LIVE 64    /* a shock's (bolts 40, light 30) */
#define WB_LIVE 255   /* a tank's swing (the X tilt is ~1 degree at 255) */
static uint8_t s_rec_frame;   /* the fight's frames this round (mod 256) */
static struct { uint8_t b[D2S_REPLAY_BYTES], shown[D2S_REPLAY_BYTES]; int fed, valid; } s_rp;
static int age8(int a) { return a > 255 ? 255 : a; }
static void rec_tick(void)   /* a fight's moving frame: every effect one frame older */
{
    int k;
    s_rec_frame++;
    if (s_ra.age < 255) s_ra.age++;
    if (s_rb.age < 255) s_rb.age++;
    for (k = 0; k < 2; k++) if (s_rs[k].age < 255) s_rs[k].age++;
    for (k = 0; k < 3; k++) if (s_rw[k].age < 255) s_rw[k].age++;
}
/* a record's effect against the shown one, n frames on: 0 the same start
 * (nothing new), 1 the next start, within the n frames; -1 neither (rebuild) */
static int rp_chan(int cur_ser, int cur_age, int ser, int age, int n, int mask)
{
    if (ser == cur_ser) return !ser || age == age8(cur_age + n) ? 0 : -1;
    return ser == next_ser(cur_ser, mask) && age < n ? 1 : -1;
}
static void put_q(uint8_t *b, const int16_t *q) { int i; for (i = 0; i < 3; i++) { b[i * 2] = (uint8_t)q[i]; b[i * 2 + 1] = (uint8_t)((uint16_t)q[i] >> 8); } }
static void get_q(const uint8_t *b, int16_t *q) { int i; for (i = 0; i < 3; i++) q[i] = (int16_t)(uint16_t)(b[i * 2] | b[i * 2 + 1] << 8); }
static void events_replay(const uint8_t *b, int n, int valid)
{
    EvRec ra, rb;
    int ca, cb, j, la, lb;
    ra.ser = b[1]; ra.f = b[2] & 1; ra.age = b[3]; get_q(b + 4, ra.q);
    rb.ser = b[10]; rb.f = b[11] & 1; rb.age = b[12]; get_q(b + 13, rb.q);
    ca = valid ? rp_chan(s_ra.ser, s_ra.age, ra.ser, ra.age, n, 0xFF) : -1;
    cb = valid ? rp_chan(s_rb.ser, s_rb.age, rb.ser, rb.age, n, 0xFF) : -1;
    if (ca >= 0 && cb >= 0)
        for (j = n - 1; j >= 0; j--) events_frame(ca && ra.age == j ? &ra : NULL, cb && rb.age == j ? &rb : NULL);
    else {
        la = ra.ser && ra.age < EV_LIVE; lb = rb.ser && rb.age < EV_LIVE;
        events_clear();
        j = la && lb ? (ra.age > rb.age ? ra.age : rb.age) : la ? ra.age : lb ? rb.age : -1;
        for (; j >= 0; j--) events_frame(la && ra.age == j ? &ra : NULL, lb && rb.age == j ? &rb : NULL);
    }
    s_ra = ra; s_rb = rb;
}
static void shocks_replay(const uint8_t *b, int n, int valid)
{
    ShRec r[2];
    int c[2], l[2], f, j;
    for (f = 0; f < 2; f++) {
        r[f].ser = b[19 + f * 3]; r[f].age = b[20 + f * 3]; r[f].geo = b[21 + f * 3];
        c[f] = valid ? rp_chan(s_rs[f].ser, s_rs[f].age, r[f].ser, r[f].age, n, 0xFF) : -1;
        l[f] = r[f].ser && r[f].age < SH_LIVE;
    }
    if (c[0] >= 0 && c[1] >= 0)
        for (j = n - 1; j >= 0; j--) shocks_frame(c[0] && r[0].age == j ? &r[0] : NULL, c[1] && r[1].age == j ? &r[1] : NULL);
    else {
        shocks_clear();
        j = l[0] && l[1] ? (r[0].age > r[1].age ? r[0].age : r[1].age) : l[0] ? r[0].age : l[1] ? r[1].age : -1;
        for (; j >= 0; j--) shocks_frame(l[0] && r[0].age == j ? &r[0] : NULL, l[1] && r[1].age == j ? &r[1] : NULL);
    }
    s_rs[0] = r[0]; s_rs[1] = r[1];
}
static void wobble_replay(const uint8_t *b, int n, int valid)
{
    WbRec r[3];
    const WbRec *kick[3];
    int c[3], l[3], k, j, ok = 1, top = -1;
    for (k = 0; k < 3; k++) {
        r[k].ser = b[25 + k] >> 3; r[k].signs = b[25 + k] & 7; r[k].age = b[28 + k];
        c[k] = valid ? rp_chan(s_rw[k].ser, s_rw[k].age, r[k].ser, r[k].age, n, 0x1F) : -1;
        l[k] = r[k].ser && r[k].age < WB_LIVE;
        if (c[k] < 0) ok = 0;
        if (l[k] && r[k].age > top) top = r[k].age;
    }
    if (ok)
        for (j = n - 1; j >= 0; j--) {
            for (k = 0; k < 3; k++) kick[k] = c[k] && r[k].age == j ? &r[k] : NULL;
            wobble_frame(kick);
        }
    else {
        wobble_clear();
        for (j = top; j >= 0; j--) {
            for (k = 0; k < 3; k++) kick[k] = l[k] && r[k].age == j ? &r[k] : NULL;
            wobble_frame(kick);
        }
    }
    for (k = 0; k < 3; k++) s_rw[k] = r[k];
}
void bl_replay(uint8_t *b, int play)
{
    int k;
    if (!s_ready) return;
    if (!play) {
        memset(b, 0, D2S_REPLAY_BYTES);
        b[0] = 1;
        b[1] = s_ra.ser; b[2] = s_ra.f; b[3] = (uint8_t)age8(s_ra.age); put_q(b + 4, s_ra.q);
        b[10] = s_rb.ser; b[11] = s_rb.f; b[12] = (uint8_t)age8(s_rb.age); put_q(b + 13, s_rb.q);
        for (k = 0; k < 2; k++) { b[19 + k * 3] = s_rs[k].ser; b[20 + k * 3] = (uint8_t)age8(s_rs[k].age); b[21 + k * 3] = s_rs[k].geo; }
        for (k = 0; k < 3; k++) { b[25 + k] = (uint8_t)(s_rw[k].ser << 3 | (s_rw[k].signs & 7)); b[28 + k] = (uint8_t)age8(s_rw[k].age); }
        b[31] = s_rec_frame;
        return;
    }
    if (!b[0]) return;
    memcpy(s_rp.b, b, D2S_REPLAY_BYTES);
    s_rp.fed = 1;
}
/* in the KO replay's draw: the played record's effects (bl_replay), once a record */
static void replay_apply(void)
{
    const uint8_t *b = s_rp.b;
    int n, valid = s_rp.valid, anim = s_anim;
    if (!s_rp.fed) return;
    s_rp.fed = 0;
    n = (uint8_t)(b[31] - s_rp.shown[31]);
    if (valid && !memcmp(b, s_rp.shown, D2S_REPLAY_BYTES)) return;   /* the slowed replay's record again */
    if (n < 1 || n > 8) valid = 0;   /* back, or far on: rebuild */
    if (d2s_test()) {
        static uint32_t s_said;
        uint32_t key = (uint32_t)b[1] | (uint32_t)b[10] << 8 | (uint32_t)b[19] << 16 | (uint32_t)b[22] << 24;
        static int s_was_valid = 1;
        if ((!valid && s_was_valid) || s_said != key) {
            fprintf(stderr, TAG " replay record frame %u: %s, A %u/%u age %u, B %u/%u age %u, shocks %u/%u age %u / %u, tanks %02X %02X %02X\n",
                    b[31], valid ? "on" : "rebuilt", b[1], b[2], b[3], b[10], b[11], b[12], b[19], b[22], b[20], b[23], b[25], b[26], b[27]);
            fflush(stderr);
            s_said = key;
        }
        s_was_valid = valid;
    }
    s_anim = 1;   /* the steps move the effects, as a fight's frame */
    events_replay(b, n, valid);
    shocks_replay(b, n, valid);
    wobble_replay(b, n, valid);
    s_anim = anim;
    memcpy(s_rp.shown, b, D2S_REPLAY_BYTES);
    s_rp.valid = 1;
}

static void tank_draw(int i, int pass)
{
    D2SFxEntry *e = ent(xu16(X_TANK_ENTRY + (uint32_t)i * 2u)), *c = ent(xu16(X_TANK_CYL + (uint32_t)i * 2u));
    float dx, dz;
    uint16_t o;
    if (!e || !c || !s_tank_ok) return;
    if (pass == 0 ? !(e->key <= s_cam_d2) : !(e->key >= s_cam_d2)) return;
    dx = d2s_eye[2] - e->pz; dz = d2s_eye[0] - e->px;
    if (dx * dx + dz * dz < 1.4884001f || c->hidden) return;
    /* Biolab_DrawTankGlass (0x1788A0) under the tank lights (0x175BD0: the scene's 0x6EED50) */
    lights_set(0x6EED50u);
    d2s_w = s_stage;
    d2s_w_translate(0.0f, s_wob[i].y, 0.0f);
    w_mul(&s_tank_m[i]);
    d2s_w_rot_z((uint32_t)(int32_t)s_wob[i].rz & 0xFFFFu);
    d2s_w_rot_x((uint32_t)(int32_t)s_wob[i].rx & 0xFFFFu);
    if (obj_ok(0x38)) ex700(0x38, 1.0f);
    lights_restore();
    d2s_w = s_stage;
    bubbles_draw(i);   /* Biolab_DrawTankInner (0x16F050) */
    d2s_w = s_stage;
    {   /* the liquid under the tank fog, its end by the flashes */
        const uint32_t *tf = (const uint32_t *)doa2u_xbe_at(0x6EEC60u, 32);
        uint32_t f[8];
        float k = s_eva.fog > s_evb.fog ? s_eva.fog : s_evb.fog;
        o = xu16(0x6EECD8u + (uint32_t)i * 2u);
        if (tf && obj_ok(o)) {
            memcpy(f, tf, 32);
            f[6] = d2s_f2u((xf(0x6EEC8Cu) - xf(0x6EEC88u)) * k + xf(0x6EEC88u));
            d2s_apply_fog(f);
            d2s_draw_opaque(o);
            d2s_apply_fog(s_fog_on ? s_fog_now : d2s_tables(D2S_BIOLAB)->fog);
        }
    }
    o = xu16(0x6EECE0u + (uint32_t)i * 2u);
    if (o != 0xFFFFu && obj_ok(o)) ex700(o, 1.0f);
}

/* ── Biolab_DrawExtraEntry (0x17A220): the per-entry effects in the order ── */
static void extra_entries(int pass)
{
    int i, pd = 1, sd = 1;
    for (i = 0; i < N_ENTRIES && i < s_fx.n; i++) {
        int id = s_fx.order[i];
        D2SFxEntry *e = ent(id);
        if (!e) continue;
        switch (id) {
        case 2: case 3: case 4: tank_draw(id - 2, pass); break;
        case 6: case 7:
            if (!e->hidden) panel_arcs_draw(id - 6, pass);
            if (sd) { if (pass == 0) shocks_draw(1); sd = 0; }
            break;
        case 10: case 11:
            steam_draw(id != 10, pass);
            if (!e->hidden) pillar_arcs_draw(id - 10, pass);
            if (pd) { if (pass == 0) shocks_draw(0); pd = 0; }
            break;
        case 0x18: bursts_draw(pass); break;
        case 0x19: case 0x1A: case 0x1B: case 0x1C: case 0x1D: case 0x1E: farc_draw(id - 0x19, pass); break;
        default: break;
        }
    }
}

/* ── Init (0x178DF0) / ResetOnRestart (0x1732A0) ──────────────────────── */
static void hide(uint32_t id) { if (obj_ok(id)) d2s_fx_render_flags(d2s_obj_at(id), 1, 0); }
static void stage_init(void)
{
    static const uint16_t k_fx_objs[] = { 0x30, 0x27, 0x90, 0x91, 0x92, 0x93, 0xC9, 0x31, 0x33, 0x34, 0xBF };
    int i, k;
    s_fx_ok = d2s_fx_sfx_init(&s_fx, 1, X_ENTRIES, N_ENTRIES, X_SEG_POINTS, 13, 0);
    s_fx.call = fx_call;
    if (s_fx_ok) { fx_entries_init(); farcs_reset(); }
    for (i = 0; i < (int)(sizeof k_fx_objs / sizeof k_fx_objs[0]); i++) hide(k_fx_objs[i]);
    for (i = 0x46; i <= 0x4F; i++) hide((uint32_t)i);
    for (k = 0; k < 3; k++) { hide(xu16(X_STEAM_OBJ + (uint32_t)k * 2u)); hide(xu16(0x6EECA0u + (uint32_t)k * 2u)); hide(xu16(0x6EECA8u + (uint32_t)k * 2u)); }
    for (k = 0; k < 5; k++) hide(xu16(0x6EEC90u + (uint32_t)k * 2u));
    memset(s_parc, 0, sizeof s_parc);
    memset(s_narc, 0, sizeof s_narc);
    memset(s_shk, 0, sizeof s_shk);
    s_arcs = 0;
    particles_reset();
    memset(&s_eva, 0, sizeof s_eva); memset(&s_evb, 0, sizeof s_evb);
    s_eva.f = s_evb.f = 2; s_eva.cool = s_eva.t = s_evb.cool = s_evb.t = -1;
    s_pend_a = s_pend_b = -1;
    s_fla.t = s_flb.t = -1;
    for (k = 0; k < 2; k++) { s_flick[k].t = -1; s_flick2[k].t = -1; s_shock_cool[k] = -1; s_shock_req[k] = 0; }
    s_wall_se_t = -1;
    s_blink_on = 0; s_blink_t = 0; s_blink_len = 0;
    s_busy = 0; s_tex_t = 0;
    s_fog_on = 0;
    s_grav = 0x3A03126Fu;
    memset(s_wob, 0, sizeof s_wob);
    for (k = 0; k < 3; k++) s_wob[k].t = -1;
    /* the replay records' starts; the record fed this frame stays (the KO
     * replay's reset runs after its first record came, d2s.c replay_start) */
    memset(&s_ra, 0, sizeof s_ra); memset(&s_rb, 0, sizeof s_rb);
    memset(s_rs, 0, sizeof s_rs); memset(s_rw, 0, sizeof s_rw);
    s_rec_frame = 0;
    s_rp.valid = 0;
    bubbles_reset();
    steam_preroll();
}

/* ── Biolab_UpdateAndDraw (0x17A510) ──────────────────────────────────── */
void bl_draw(int live)
{
    uint32_t slot = MEM8(A_STAGE_BANK_INDEX), xpr = MEM32(A_SLOT_FILES + slot * 12u);
    static uint32_t s_last_xpr;
    int f, cut, nofx = (d2s_dbg() & DBG_NOFX) != 0;
    D2SFxEntry *e5;
    if (!xpr || !s_ready) return;
    d2s_camera_update();
    if (d2s_take_load(D2S_BIOLAB)) s_last_xpr = 0;   /* rollback.490: loaded again at the same address */
    if (d2s_take_reset(D2S_BIOLAB) || xpr != s_last_xpr) { s_last_xpr = xpr; stage_init(); }
    s_anim = live && MEM8(A_PAUSED) != 1;
    s_fight = d2s_live_fight() || d2s_replay();
    s_budget = FX_BUDGET;
    d2s_push_matrix();
    d2s_m_copy_from_guest(&d2s_world, A_WORLD_MATRIX);
    d2s_w = d2s_world;
    d2s_w_translate(0.0f, 1.0f, 0.0f);
    s_stage = d2s_w;
    memcpy(s_lights, (const void *)XBOX_PTR(A_LIGHT_DESCS), sizeof s_lights);
    /* the fog flashes (A, then B over it) */
    s_fog_was = s_fog_on;
    s_fog_on = 0;
    fog_flash(s_eva.fog);
    fog_flash(s_evb.fog);
    if (s_fog_on) d2s_apply_fog(s_fog_now);
    else if (s_fog_was && d2s_tables(D2S_BIOLAB)) d2s_apply_fog(d2s_tables(D2S_BIOLAB)->fog);
    /* the billboard 0xE165B0 */
    memset(&d2s_w, 0, sizeof d2s_w);
    d2s_w.m[0] = d2s_w.m[5] = d2s_w.m[10] = d2s_w.m[15] = 1.0f;
    d2s_w_rot_y(d2s_yaw);
    d2s_w_rot_x((0x10000u - d2s_pitch) & 0xFFFFu);
    s_bill = d2s_w;
    /* Biolab_UpdateCameraDistance (0x16F6F0) */
    s_cam_d2 = 1e6f;
    for (f = 0; f < 2; f++) {
        uint32_t p = D2S_PLAYERS + (uint32_t)f * 0x68u;
        float dx = MEMF(p + 4u) - d2s_eye[0], dz = MEMF(p + 0xCu) - d2s_eye[2];
        if (dx * dx + dz * dz < s_cam_d2) s_cam_d2 = dx * dx + dz * dz;
    }
    if (live) ev_poll();
    if (!nofx) {
        steam_update();
        pillar_arcs_update();
        panel_arcs_update();
        farcs_update();
        if (d2s_replay()) replay_apply();   /* the KO replay: the played record's events, shocks and tanks */
        else if (s_anim) {
            rec_tick();
            events_live();
            shocks_live();
            wobble_live();
        } else shocks_update();   /* paused: the shock lights' flicker at rest (0x16EA30) */
        bubbles_update();
        if (s_anim && s_wall_se_t >= 0) s_wall_se_t--;
    }
    if (!d2s_replay()) s_rp.fed = 0;
    busy_update();
    blink_update();
    /* the scenery (StageFx) */
    if (s_fx_ok) {
        cut = d2s_camera_cut();
        s_fx.opaque_mode = 1;
        if (ent(0)) ent(0)->min_alpha = 0.0f;
        if (!(d2s_dbg() & DBG_NOFADES)) {
            d2s_fx_sfx_update(&s_fx, cut, d2s_camera_index(), &s_stage, sort_nop);
            fx_order(&s_fx);
            camera_state();
        }
        d2s_w = s_stage;
        d2s_fx_sfx_list_plain(&s_fx, X_UNFADED_LIST);
        d2s_w = s_stage;
        d2s_fx_sfx_draw(&s_fx, 1);
        e5 = ent(5);
        d2s_w = s_stage;
        if (e5 && !e5->hidden) d2s_fx_sfx_list(&s_fx, X_E5_LIST, e5);
    }
    texanim();
    /* Biolab_Glow (0x178D20): needs a screen-rect glow (BIOLAB_PORT.md, core needs) */
    lights_restore();
    if (s_fx_ok) {
        s_fx.opaque_mode = 0;
        if (!nofx) { d2s_draw_slot(1); extra_entries(1); d2s_draw_slot(3); extra_entries(0); }
        d2s_draw_slot(3);
        d2s_w = s_stage;
        d2s_fx_sfx_draw(&s_fx, 0);
        e5 = ent(5);
        d2s_w = s_stage;
        if (e5 && e5->hidden) d2s_fx_sfx_list(&s_fx, X_E5_LIST, e5);
        d2s_draw_slot(-1);
    }
    d2s_pop_matrix();
}

int bl_boot(void)
{
    if (!tables_load()) { fprintf(stderr, TAG " DOA2.xbe's Biolab tables unreadable: the stage is off\n"); fflush(stderr); return 0; }
    s_step = xf(0x6EEC9Cu);
    if (!(s_step > 0.0f)) s_step = 1.0f;
    tank_mats();
    if (!s_bub_buf) s_bub_buf = xbox_HeapAllocHigh(36u * 16u, 16u);
    s_ready = 1;
    fprintf(stderr, TAG " ready: pillars (%.2f, %.2f) (%.2f, %.2f), arc bow %.2f, tank matrices %s\n",
            s_pillar[0][0], s_pillar[0][2], s_pillar[1][0], s_pillar[1][2], s_arc_k, s_tank_ok ? "ok" : "unread");
    fflush(stderr);
    return 1;
}
