/* DOA2 Ultimate's Miyama (DOA2U stage 0x12, "dark": the storm at night) as
 * DOA3 stage 0x55: the stage's own code.
 *
 * DOA2.xbe's Miyama code (0x1D3B80-0x1E3A00; dark: Init 0x1D7840,
 * UpdateAndDraw 0x1D7A90, Lifecycle 0x1D72E0) hand ported onto DOA3's stage
 * engine. What every imported stage shares (files, Stage Select, ground,
 * lights, fog rows, stage sounds, footsteps, draw hook) is d2s.c's; DOA2U's
 * shared effect engines are d2s_fx_*.c's. Research and status:
 * docs/MIYAMA_PORT.md; the method: docs/STAGE_IMPORT_GUIDE.md. Offline only.
 *
 * Every table is read from the player's DOA2.xbe (doa2u_xbe_at): nothing of
 * DOA2U's is in this source but addresses and the code's own constants.
 *
 * What dark's UpdateAndDraw does in a fight, in its order (all ported):
 *   the stage matrix (World * T(0, 1, 0)) and the billboard matrix
 *   (0xE321E0: RotY(yaw) RotX(-pitch));
 *   the 14 occluder fades (Miyama_UpdateOccluderFades 0x1D6140, the dat's
 *   PVX section 1, table 0x742CB8);
 *   the wind offset history (0x1D42E0) and its strength (0x1D54C0);
 *   the lights (its row) and the fog animation (0x1D5550: colour on three
 *   sines, start pulled in by the wind);
 *   the glow objects' UV scroll and additive draw (0x1D45C0, 0x743E88);
 *   the object tables (0x1D3C50: 0x742D98 x40, 0x742E88 x5, 0x742EA8 x13);
 *   object 0x1F at 7 placements (0x1D4540, 0x742F48);
 *   objects 0x4A-0x4C (0x1D4700);
 *   the lightning: two random sources (0xE311C4), bolts and their flashes
 *   (0x1D5C70 / 0x1D4E70 / 0x1D4F10, table 0x743FE0, flicker 0x743F68,
 *   objects 0x743FD4 and 0x39), thunder (stage SE record 0x8C), the sky
 *   flash (0x1D50E0, object 0x38, curve 0x743F78);
 *   the rope (the spring chain: 0x1D6560 / 0x1D68F0 / 0x1D67F0 / 0x1D6C50 /
 *   0x1D7520, params 0x744258, chain 0x7442C0, bones 0x7441C8; impacts from
 *   wall splats on the rope wall 0x1F / 0x20, 0x1D5210);
 *   the extra effects: objects 0x3E-0x43 (slot 1, before the fighters'
 *   hair); after them the
 *   rope when faded (slot 3), the sky flash and DOA2U's post glow {3, 3,
 *   0.05, 0.3} (slot 5, 0x1D7730).
 * Left out (docs/MIYAMA_PORT.md): the rain, rain splashes, billboard
 * particles, particle pools and drift grid, which 0x1D7730 runs only in
 * cutscene 0x69; the cutscene lightning (0x1D4D40), the cutscene 0x6D fade;
 * the Tengu season change and whirl (no Tengu in DOA3);
 * MiyamaDark_ToggleStencilState 0x1D7310 (sets and puts back the same
 * states: no effect). */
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
#include "miyama.h"

#define TAG "[MIYAMA]"
#define A_STAGE_BANK_INDEX D2S_VA(0xC59865u)   /* StageBankIndex: the slot being drawn */
#define A_SLOT_FILES       D2S_VA(0x5A0D70u)   /* per slot {xpr, dat, ?} */
#define A_WORLD_MATRIX     D2S_VA(0x5964B0u)
#define A_PAUSED           D2S_VA(0x5A27A0u)
#define A_COS_HALF_FOV     D2S_VA(0x596A4Cu)   /* DOA2U's FLOAT_0087D228 */

/* ── DOA2.xbe ─────────────────────────────────────────────────────────── */
#define X_FADES       0x742CB8u   /* 14 x {s16 occluder, -, alpha, min, u8 clear, u8 area, -} */
#define X_TAB1        0x742D98u   /* 40 x {u16 object, s16 fade, u16 mode} */
#define X_TAB2        0x742E88u   /*  5 */
#define X_TAB3        0x742EA8u   /* 13 */
#define X_FLAGGED     0x742F08u   /* 16 x u32 object: render flags (1, 0) at load */
#define X_OBJ1F       0x742F48u   /*  7 x {x, y, z, i32 rx, ry, rz, sx, sy, sz} */
#define X_GLOWS       0x743E88u   /* 12 x {s16 object, u16 phase, du, dv, -} */
#define X_FLICKER     0x743F68u   /*  9 u8: 0 hidden, 1 / 2 the bolt's object a / b */
#define X_FLASH_CURVE 0x743F78u   /* 10 floats */
#define X_BOLT_OBJS   0x743FD4u   /*  4 x s16 */
#define X_BOLTS       0x743FE0u   /*  9 x {x, y, z, sx, sy} */
#define X_CHAIN       0x7442C0u   /* {pos, rot y (degrees), -, params*, ...}, +0xA8 push, +0xAC radius */
#define X_CHAIN_BONES 0x7441C8u   /* 12 x {i32 bone, radius, push} */
#define X_CHAIN_STRIDE 0x7440E8u  /* 8 x u32: the vertex stride by stream */
#define X_FOG_PHASE   0x744370u   /* 3 x i32 phase, 3 x i32 step */
#define N_FADES  14
#define N_BOLTS  9
#define N_NODES_MAX 32
#define OBJ_ROPE    0x23u
#define OBJ_FLASH   0x38u
#define OBJ_BOLT_FLASH 0x39u
#define SE_THUNDER  0x8Cu

static const uint8_t *xb(uint32_t va, uint32_t n) { return (const uint8_t *)doa2u_xbe_at(va, n); }
static float xf(uint32_t va) { float f = 0.0f; doa2u_xbe_read(va, &f, 4); return f; }
static int32_t xi(uint32_t va) { int32_t v = 0; doa2u_xbe_read(va, &v, 4); return v; }

/* ── state ────────────────────────────────────────────────────────────── */
static int s_ready;
static D2SMat s_stage;          /* Miyama_StageBaseMatrix */
static struct { int16_t occ; float a, min; uint8_t clear, area; } s_fade[N_FADES];
#define N_HIST 320
static float s_hist[N_HIST][3]; /* Miyama_OffsetHistory[slot]: wind samples, newest first (x, z halved) */
static float s_wind;            /* 0xE3261C: the wind's strength 0..1 */
static int32_t s_fog_ph[3], s_fog_step[3];   /* 0x744370.. (DOA2U never resets them) */
static uint32_t s_fog[8];       /* the fog now */
static uint16_t s_glow_ph[12];  /* 0x743E8A + 16i */
/* the lightning (0xE32328 bolts, 0xE32220 their flashes, 0xE311C4 sources) */
typedef struct { float p[3], sx, sy, a; int16_t ry, t; uint8_t ka, kb, n, on; } Bolt;
static Bolt s_bolt[N_BOLTS], s_bflash[N_BOLTS];
static int16_t s_src_i[2], s_src_t[2];
static int16_t s_flash_t, s_flash_t2, s_flash_k, s_flash_n;   /* 0xE32634, 0xE32638, 0xE3263A, 0xE3263E */
/* the rope */
typedef struct { float p[4], v[4], sp[4], sv[4]; } Node;   /* 0x40 bytes as DOA2U's */
static Node s_node[N_NODES_MAX];
static int s_nn, s_substeps, s_rope_on;
static float s_spacing, s_k1, s_k2, s_damp, s_grav, s_thresh;
static float s_rest[N_NODES_MAX][4];
static float s_chain_pos[3], s_chain_ry, s_push, s_radius;
static float s_bone_r[12], s_bone_push[12]; static int s_bone_id[12];
static uint32_t s_chain_stride[2];
typedef struct { uint32_t data, n, stride; float *yz; uint8_t *node; } RopeStream;
static RopeStream s_rs[2];
static int s_imp_f[2]; static unsigned s_imp_t[2];   /* Miyama_ChainImpactFighter0/1, Timer0/1 */
static uint8_t s_splat_was[2];
static uint32_t s_loaded_xpr;   /* the xpr CreateStageWork ran on */
static float s_obj3_r;          /* dark's object 3 / spring's 7 grown sphere: a reload at the same address puts it back */

/* ── the seasons (one DOA3 id, four looks: MIYAMA_PORT.md) ───────────────
 * DOA2U gives each its own stage id, xpr, env bank and code; the dat (ground,
 * walls, PVX occluders) is the same. The core picks the season before the
 * load and serves that season's files (mi_set_season); until it does, the
 * stage is dark. */
static const struct { uint8_t id2u, rope; const char *name; } k_season[MI_SEASONS] = {
    { 0x12, 0x23, "dark" }, { 0x3F, 0x37, "spring" }, { 0x40, 0x25, "fall" }, { 0x41, 0x14, "winter" },
};
static int s_season;            /* the season being drawn */
static int s_season_next;       /* the one asked for the next load */
static int s_season_ok[MI_SEASONS];   /* its code is ported (mi_season_ported) */

/* ── DOA2U's draws on DOA3's ──────────────────────────────────────────── */
static void at_stage(void) { d2s_w = s_stage; }
static uint32_t s_turn[2];      /* fall: 0xE32728 (+2 a frame), 0xE3272C (+5) */
static void opaque(uint32_t id) { d2s_draw_opaque(id); }
/* DrawObjectEx(.., 0x400, a), and what DOA2U draws in its slots 3 and 5: the
 * frame's last list; first: 0x100 and slot 1, before the fighters' hair */
static void faded(uint32_t id, float a) { d2s_draw_alpha(id, a); }
static void first(uint32_t id, float a) { d2s_draw_ex(id, 0x100, a); }
static float fade(int i) { return i < 0 || i >= N_FADES ? 1.0f : s_fade[i].a; }

/* ── load: MiyamaDark_CreateStageWork 0x1D6F70 ───────────────────────── */
/* FUN_002863E0(obj, s): the object's and its materials' bounding spheres
 * grown (DOA3's object: sphere at +0x50, materials' at +0x10) */
static void scale_spheres(uint32_t obj, float s)
{
    uint32_t m;
    if (!obj) return;
    MEMF(obj + 0x5Cu) = MEMF(obj + 0x5Cu) * s;
    for (m = obj + 0x60u; MEM32(m) != 0 && MEM32(m + 4u); m = m + MEM32(m + 4u) * 4u)
        MEMF(m + 0x1Cu) = MEMF(m + 0x1Cu) * s;
}
/* Miyama_SetupSpringChainBuffers 0x1D6560: each vertex's node (x / spacing,
 * rounded; x under 0 made 0), and the rest y / z kept host side (DOA2U
 * double-buffers the vertex buffer instead; here the deform writes it in
 * place, which the host sees). */
static void rope_setup(void)
{
    uint32_t obj = d2s_obj_at(k_season[s_season].rope), k, i;
    for (k = 0; k < 2; k++) {
        RopeStream *r = &s_rs[k];
        uint32_t vb = 0, nv = obj ? d2s_fx_stream_vb(obj, k, &vb) : 0;
        free(r->yz); free(r->node);
        memset(r, 0, sizeof *r);
        if (!nv || !vb || nv > 0x10000u || !s_chain_stride[k]) continue;
        r->data = MEM32(vb + 4u) & 0x03FFFFFFu;
        if (!r->data) continue;
        r->n = nv; r->stride = s_chain_stride[k];
        r->yz = (float *)malloc(nv * 8u);
        r->node = (uint8_t *)malloc(nv);
        if (!r->yz || !r->node) { free(r->yz); free(r->node); memset(r, 0, sizeof *r); continue; }
        for (i = 0; i < nv; i++) {
            uint32_t v = r->data + i * r->stride;
            float x = MEMF(v);
            int n;
            if (x < 0.0f) { MEMF(v) = 0.0f; x = 0.0f; }
            n = (int)((s_spacing * 0.5f + x) * (1.0f / s_spacing));
            r->node[i] = (uint8_t)(n < 0 ? 0 : n >= s_nn ? s_nn - 1 : n);
            r->yz[i * 2] = MEMF(v + 4u); r->yz[i * 2 + 1] = MEMF(v + 8u);
        }
    }
}
static void create_stage_work(void)
{
    const uint32_t *fl = (const uint32_t *)xb(X_FLAGGED, 64);
    static const uint8_t k_flag[] = { 0x27, 0x38, 0x39, 3, 4, 0x3A, 0x3B, 0x49, 0x4A, 0x4B, 0x4C, 0x4D,
        0x55, 0x56, 0x57, 0x58, 0x59, 0x5A, 0x5B, 0x5C, 0x5D, 0x5E, 0x5F, 0x60, 0x3E, 0x3F, 0x40, 0x41, 0x42, 0x43 };
    unsigned i;
    rope_setup();
    if (fl) for (i = 0; i < 16; i++) d2s_fx_render_flags(d2s_obj_at(fl[i]), 1, 0);
    for (i = 0; i < sizeof k_flag; i++) d2s_fx_render_flags(d2s_obj_at(k_flag[i]), 1, 0);
    scale_spheres(d2s_obj_at(3), 500.0f);
    scale_spheres(d2s_obj_at(4), 500.0f);
    scale_spheres(d2s_obj_at(0x3A), 500.0f);
    scale_spheres(d2s_obj_at(0x3B), 500.0f);
    s_obj3_r = d2s_obj_at(3) ? MEMF(d2s_obj_at(3) + 0x5Cu) : 0.0f;
    /* StageSlot_CreatePostFxShaders: the host's glow (d3d8_post_glow.c) */
}

/* ── the rope (Miyama's spring chain) ─────────────────────────────────── */
/* Miyama_DeformSpringChainMesh 0x1D6C50: each vertex moved by its node's
 * swing: -(cos, sin)(atan2(node z, node y)) * the node's rest y */
static void rope_deform(void)
{
    unsigned k, i;
    if (!s_rope_on) return;
    for (k = 0; k < 2; k++) {
        RopeStream *r = &s_rs[k];
        for (i = 0; i < r->n; i++) {
            const Node *q = &s_node[r->node[i]];
            float amp = s_rest[r->node[i]][1], ang = 0.0f;
            uint32_t v = r->data + i * r->stride;
            if (q->p[1] != 0.0f || q->p[2] != 0.0f) ang = atan2f(q->p[2], q->p[1]);
            MEMF(v + 4u) = r->yz[i * 2] - cosf(ang) * amp;
            MEMF(v + 8u) = r->yz[i * 2 + 1] - sinf(ang) * amp;
        }
    }
}
/* Miyama_ResetSpringChain 0x1D74A0 (with 0x1D5720 / 0x1D51F0's impacts) */
static void rope_reset(void)
{
    int i;
    for (i = 0; i < s_nn; i++) {
        memset(&s_node[i], 0, sizeof s_node[i]);
        memcpy(s_node[i].p, s_rest[i], 16);
    }
    s_rope_on = 1;
    rope_deform();
}
/* Miyama_SpringChainPushNodes 0x1D67F0 (p in the chain's space) */
static int rope_push(const float *p, float radius, float push)
{
    int i, hit = 0;
    if (!(p[2] <= radius && -radius <= p[2])) return 0;
    for (i = 1; i < s_nn - 1; i++) {
        float d[3] = { s_node[i].p[0] - p[0], s_node[i].p[1] - p[1], s_node[i].p[2] - p[2] };
        if (d[0] * d[0] + d[1] * d[1] + d[2] * d[2] < radius * radius) { s_node[i].v[2] += push; hit = 1; }
    }
    if (hit) s_rope_on = 1;
    return hit;
}
/* the chain's space: stage * T(pos) * RotY(rot y * 182.04445), inverted */
static D2SMat s_chain_m;
static void to_chain(const float *w, float *o)
{
    const float *m = s_chain_m.m;
    float d[3] = { w[0] - m[12], w[1] - m[13], w[2] - m[14] };
    int k;
    for (k = 0; k < 3; k++) {
        float l = m[k * 4] * m[k * 4] + m[k * 4 + 1] * m[k * 4 + 1] + m[k * 4 + 2] * m[k * 4 + 2];
        o[k] = (d[0] * m[k * 4] + d[1] * m[k * 4 + 1] + d[2] * m[k * 4 + 2]) / (l > 0.0f ? l : 1.0f);
    }
}
static void chain_matrix(void)
{
    at_stage();
    d2s_w_translate(s_chain_pos[0], s_chain_pos[1], s_chain_pos[2]);
    d2s_w_rot_y((uint32_t)(int32_t)(s_chain_ry * 182.04445f));
    s_chain_m = d2s_w;
}
/* Miyama_CollideFightersWithSpringChain 0x1D7520. DOA3's bones carry
 * DOA2U's numbers (as Koku An's spray and deformable snow use them). */
static void rope_collide(void)
{
    float b[3], l[3];
    int f, i, k;
    for (i = 0; i < 2; i++)
        if (s_imp_t[i] != 0 && s_imp_t[i] < 10u) {
            d2s_bone_pos(s_imp_f[i], 0, b); to_chain(b, l);
            rope_push(l, s_radius, s_push);
        }
    for (f = 0; f < 2; f++) {
        if (!d2s_fighter_shown(f)) continue;
        d2s_bone_pos(f, 0, b); to_chain(b, l);
        if (!(l[2] <= 2.5f && -2.5f <= l[2] && l[0] <= (float)(s_nn - 1) * s_spacing + 2.5f && -2.5f <= l[0])) continue;
        for (k = 0; k < 12; k++) {
            d2s_bone_pos(f, s_bone_id[k], b); to_chain(b, l);
            if (rope_push(l, s_bone_r[k], s_bone_push[k])) break;
        }
    }
}
/* Miyama_SimulateSpringChain 0x1D68F0: params +0x18 substeps x |the frame
 * step| (g_flStageFrameStep, GetStageTimeStep 0x14B2A0: 1 in a fight; in the
 * KO replay its play step, 0.5 -> 1, negative rewinding, which still runs
 * forward), none over 5 and none on the stage's +0x87 frame (s_rope_hold:
 * the replay's start, replay_reset) */
static int s_rope_hold;
static void rope_simulate(void)
{
    float fs = d2s_time_step();
    int step, i, n;
    if (s_rope_hold) { s_rope_hold = 0; return; }
    if (fs > 5.0f || fs < -5.0f) return;
    n = (int)((float)s_substeps * (fs <= 0.0f ? -fs : fs));
    for (step = 0; step < n; step++) {
        float e = 0.0f, c = 1.0f - s_k1 * 2.0f, h = s_k2 * 0.5f;
        if (!s_rope_on) continue;
        for (i = 0; i < s_nn; i++) { memcpy(s_node[i].sp, s_node[i].p, 16); memcpy(s_node[i].sv, s_node[i].v, 16); }
        for (i = 1; i < s_nn - 1; i++) {
            Node *q = &s_node[i];
            const Node *a = &s_node[i - 1], *z = &s_node[i + 1];
            int k;
            for (k = 0; k < 3; k++) q->v[k] = ((a->sv[k] + z->sv[k]) * s_k1 + q->sv[k] * c) * s_damp;
            for (k = 0; k < 3; k++) q->v[k] += ((z->sp[k] - q->sp[k]) + (a->sp[k] - q->sp[k])) * h;
            q->v[1] += s_grav;
            for (k = 0; k < 3; k++) q->p[k] += q->v[k];
            e += q->v[0] * q->v[0] + q->v[1] * q->v[1] + q->v[2] * q->v[2];
        }
        if (e < s_thresh) s_rope_on = 0;
    }
}
/* Miyama_UpdateSpringChain 0x1D7A50 (once a live frame: not frozen):
 * 0x1D7520 collides the fighters except while a replay runs backwards
 * (g_bReplayPlayBackwards 0x8A7ED4: a rewind does not push the rope), then
 * the simulation */
static void rope_update(int live)
{
    if (!live) return;
    if (!(d2s_replay() && d2s_time_step() < 0.0f)) rope_collide();
    rope_simulate();
}
/* Miyama_DrawSpringChainOpaque 0x1D5260 / _Translucent 0x1D5390 (alpha:
 * fade entry 3, DAT_00742CEC) */
static void rope_draw(void)
{
    float a = fade(3);
    d2s_w = s_chain_m;
    if (a >= 1.0f) opaque(k_season[s_season].rope); else faded(k_season[s_season].rope, a);
}
/* Miyama_RegisterChainImpact 0x1D5210: the first free slot, else the
 * oldest. A second call for the same fighter in the same frame (the core's
 * event and this file's own watch) is one impact. */
static void register_impact(int f)
{
    int i, k = 0;
    unsigned oldest = 0;
    for (i = 0; i < 2; i++) if (s_imp_t[i] == 1u && s_imp_f[i] == f) return;
    for (i = 0; i < 2; i++) {
        if (s_imp_t[i] == 0) { k = i; goto put; }
        if (oldest <= s_imp_t[i]) { oldest = s_imp_t[i]; k = i; }
    }
put:
    s_imp_f[k] = f; s_imp_t[k] = 1;
}
/* Miyama_TickChainImpactTimers 0x1D6510 */
static void tick_impacts(void)
{
    int i;
    for (i = 0; i < 2; i++) if (s_imp_t[i] != 0 && ++s_imp_t[i] > 0xFFu) s_imp_t[i] = 0;
}
/* DOA2U: ProcessWallSplatAndSlamEffects 0x107C00 (a slam into a wall, the
 * splat starting, over the wall) -> FUN_0014A380 -> 0x1D5210 when the wall
 * hit is 0x1F / 0x20 (the rope wall: DOA2U's 0x1F wall 156). */
void mi_event(int f, int kind, int wall2u)
{
    if (!s_ready || f < 0 || f > 1) return;
    if ((kind & 0xFF) != D2S_EV_SLAM_WALL && kind != D2S_EV_SPLAT && kind != D2S_EV_OVER_WALL) return;
    if (wall2u == 0x1F || wall2u == 0x20) register_impact(f);
}
/* the same, watched here (WallSplatState, Player +0x40, becoming 1 or 4) so
 * the rope shakes before the core's event callback is wired to mi_event */
static void watch_splats(void)
{
    int f;
    for (f = 0; f < 2; f++) {
        uint32_t p = D2S_PLAYERS + (uint32_t)f * 0x68u;
        uint8_t st = MEM8(p + 0x40u);
        if (st != s_splat_was[f] && (st == 1 || st == 4)) {
            float d;
            int w = doa2u_stage_wall_type2u(D2S_MIYAMA, 0, MEMF(p + 4u), MEMF(p + 0xCu), 1.5f, &d);
            if (w == 0x1F || w == 0x20) register_impact(f);
        }
        s_splat_was[f] = st;
    }
}
/* the KO replay (D2S_REPLAY_BYTES): Miyama_RecordChainImpactState 0x1D6440
 * (the end of each season's UpdateAndDraw) keeps the two impact slots in
 * ReplayData +0x44..0x46: byte 0 fighter bits (slot 0 bit 0, slot 1 bit 1),
 * bytes 1 / 2 the timers. Miyama_SyncChainImpactState 0x1D73B0 (the start of
 * UpdateAndDraw) puts the played record's back (DAT_008A7EDC; REPLAY, or OVER
 * sub-phase 4) instead of ticking them, so the replayed rope is pushed when
 * and by whom the fight's was. Nothing else of the stage is in DOA2U's
 * records: the rope itself, the leaves, petals, snow and lightning re-run
 * from the replayed fighters (MIYAMA_PORT.md, Replays). Saved here after
 * the frame's update (d2s_draw_current), as DOA2U's at the end of its; a
 * played record (game logic, before the draw) is kept and put back at the
 * draw's Sync point (impacts_sync), after a reset the draw may run first. */
static struct { uint8_t b[3]; int fed; } s_rp;
void mi_replay(uint8_t *bytes, int play)
{
    if (!play) {
        bytes[0] = (uint8_t)((s_imp_f[0] & 1) | ((s_imp_f[1] & 1) << 1));
        bytes[1] = (uint8_t)s_imp_t[0]; bytes[2] = (uint8_t)s_imp_t[1];
        return;
    }
    memcpy(s_rp.b, bytes, 3);
    s_rp.fed = 1;
}
/* Miyama_SyncChainImpactState 0x1D73B0: the replay's played record (a
 * record played twice in the slowed replay gives the same slots twice), else
 * the timers ticked once a live frame */
static void impacts_sync(int live)
{
    if (!d2s_replay()) { s_rp.fed = 0; if (live) tick_impacts(); return; }
    if (!s_rp.fed) return;   /* no record kept for this frame: the slots stay */
    s_imp_f[0] = s_rp.b[0] & 1; s_imp_f[1] = (s_rp.b[0] >> 1) & 1;
    s_imp_t[0] = s_rp.b[1]; s_imp_t[1] = s_rp.b[2];
}

/* ── occluder fades: Miyama_UpdateOccluderFades 0x1D6140 ─────────────── */
static float s_last_eye[3], s_last_tgt[3];
static int camera_cut(void)
{
    float de = 0.0f, dt = 0.0f;
    int k, cut;
    for (k = 0; k < 3; k++) {
        de += (d2s_eye[k] - s_last_eye[k]) * (d2s_eye[k] - s_last_eye[k]);
        dt += (d2s_target[k] - s_last_tgt[k]) * (d2s_target[k] - s_last_tgt[k]);
    }
    cut = de > 0.25f || dt > 0.25f;
    memcpy(s_last_eye, d2s_eye, 12); memcpy(s_last_tgt, d2s_target, 12);
    return cut;
}
static void update_fades(int cut)
{
    uint32_t sec = d2s_fx_dat_section(1), n;
    float step = cut ? 1.0f : 0.1f, fp[2][3];
    int use[2], p, i;
    if (!sec || memcmp((const void *)XBOX_PTR(sec), "PVX", 3)) return;
    n = MEM32(sec + 0x10u);
    for (p = 0; p < 2; p++) {
        d2s_bone_pos(p, 0, fp[p]);   /* the hips (DOA2U's bone 0), as 0x1D6170 */
        /* a fighter outside the ground (floor over 14, past the walls) is left out */
        use[p] = d2s_fighter_shown(p) && doa2u_stage_floor_type(D2S_MIYAMA, 0, fp[p][0], fp[p][2]) <= 14;
    }
    for (i = 0; i < N_FADES; i++) {
        float a;
        if (s_fade[i].area != 0 || s_fade[i].occ < 0 || (uint32_t)s_fade[i].occ >= n) { s_fade[i].a = 1.0f; continue; }
        s_fade[i].clear = (uint8_t)d2s_occluder_clear(sec + MEM32(sec + 0x14u + (uint32_t)s_fade[i].occ * 4u), &s_stage, fp, use);
        a = s_fade[i].a + (s_fade[i].clear ? step : -step);
        if (a > 1.0f) a = 1.0f;
        if (a < s_fade[i].min) a = s_fade[i].min;
        s_fade[i].a = a;
    }
}

/* ── wind, lights, fog ────────────────────────────────────────────────── */
/* Miyama_PushOffsetHistory 0x1D42E0 (only its newest entry is read in a
 * fight) and FUN_001D54C0 / 0x1D5550's strength: |sample| * 100, at most 1 */
static void wind_frame(int live)
{
    float w[3], l;
    if (live) {
        d2s_fx_wind_step(0, 0);
        memmove(s_hist[1], s_hist[0], sizeof s_hist - sizeof s_hist[0]);
        d2s_fx_wind_at(w, 0, NULL);
        s_hist[0][0] = w[0] * 0.5f; s_hist[0][1] = w[1]; s_hist[0][2] = w[2] * 0.5f;
    }
    l = sqrtf(s_hist[0][0] * s_hist[0][0] + s_hist[0][1] * s_hist[0][1] + s_hist[0][2] * s_hist[0][2]);
    s_wind = l < 0.01f ? l * 100.0f : 1.0f;
}
/* MiyamaDark_AnimateLightsAndFog 0x1D5550: the stage's light row, and its
 * fog with the colour on three sines ((sin + 1) * 20 + 30) and the start
 * pulled in by 600 * the wind */
static void lights_and_fog(int live)
{
    const D2SStageTables *t = d2s_tables(D2S_MIYAMA);
    int k;
    if (!t) return;
    d2s_apply_lights(t->lights, 0);
    if (live) for (k = 0; k < 3; k++) s_fog_ph[k] += s_fog_step[k];
    memcpy(s_fog, t->fog, sizeof s_fog);
    for (k = 0; k < 3; k++) s_fog[2 + k] = d2s_f2u((d2s_fx_sin16(s_fog_ph[k]) + 1.0f) * 20.0f + 30.0f);
    s_fog[5] = d2s_f2u(d2s_u2f(t->fog[5]) - s_wind * 600.0f);
    s_fog[6] = t->fog[6];
    d2s_apply_fog(s_fog);
}
const uint32_t *mi_fog(void) { return s_ready && s_fog[0] ? s_fog : NULL; }   /* the season's fog now */

/* ── the scenery ──────────────────────────────────────────────────────── */
/* MiyamaDark_ScrollAndDrawGlowObjects 0x1D45C0 */
static void glow_objects(int live)
{
    const uint8_t *g = xb(X_GLOWS, 12u * 16u);
    int i;
    if (!g) return;
    if (live) {
        d2s_fx_uv_scroll(d2s_obj_at(0x49), 0.003f, 0.0f);
        d2s_fx_uv_scroll(d2s_obj_at(0x4A), 0.003f, 0.0f);
        d2s_fx_uv_scroll(d2s_obj_at(0x4B), 0.003f, 0.0f);
        d2s_fx_uv_scroll(d2s_obj_at(0x4C), 0.002f, 0.0f);
        d2s_fx_uv_scroll(d2s_obj_at(0x4D), -0.003f, 0.0f);
        for (i = 0; i < 12; i++) {
            float du, dv; int16_t o;
            memcpy(&o, g + i * 16, 2); memcpy(&du, g + i * 16 + 4, 4); memcpy(&dv, g + i * 16 + 8, 4);
            s_glow_ph[i] = (uint16_t)(s_glow_ph[i] + 0x100u);
            d2s_fx_uv_scroll(d2s_obj_at((uint16_t)o), du, dv);
        }
    }
    d2s_set_blend(0x302, 1);
    at_stage();
    for (i = 0; i < 12; i++) {
        int16_t o; memcpy(&o, g + i * 16, 2);
        first((uint16_t)o, d2s_fx_sin16((int16_t)s_glow_ph[i]) * 0.25f + 0.75f);
    }
    d2s_set_blend(0x302, 0x303);
}
/* one of 0x1D3C50's tables: {object, fade, mode}; `second` the 0x742E88
 * table's modes (2 additive opaque, 5 additive faded, 6 / 7 none) */
static void draw_table(uint32_t va, int n, int second)
{
    const uint16_t *e = (const uint16_t *)xb(va, (uint32_t)n * 6u);
    int i;
    if (!e) return;
    for (i = 0; i < n; i++, e += 3) {
        uint32_t id = e[0];
        float a = fade((int16_t)e[1]);
        switch (e[2]) {
        case 1: d2s_set_blend(0x302, 0x303); opaque(id); break;   /* 0x288C00(.., 0x702) */
        case 2: d2s_set_blend(0x302, 1); opaque(id); break;
        case 3: d2s_set_blend(0x302, 0x303); if (a < 1.0f) faded(id, a); else opaque(id); break;
        case 4:
            d2s_set_blend(0x302, 0x303);
            if (second) opaque(id);   /* the second table has no mode 4: its default */
            else if (a < 1.0f) faded(id, a); else opaque(id);
            break;
        case 5:
            if (!second) { d2s_set_blend(0x302, 0x303); opaque(id); break; }
            d2s_set_blend(0x302, 1); if (a < 1.0f) faded(id, a); else opaque(id);
            break;
        case 6: case 7:
            if (second) {   /* fall: turning objects (0xE32728 / 0xE3272C) */
                d2s_set_blend(0x302, 0x303);
                at_stage(); d2s_w_rot_y(s_turn[e[2] - 6]);
                opaque(id);
                at_stage();
                break;
            } /* fall through */
        default: d2s_set_blend(0x302, 0x303); opaque(id); break;
        }
    }
}
/* MiyamaDark_DrawTranslucentObjectTable 0x1D3C50 */
static void object_tables(void)
{
    d2s_set_blend(0x302, 0x303);
    at_stage();
    opaque(0x44);   /* DrawObjectEx(.., 0x700, 1): every material now, as Koku An's */
    opaque(0x45);
    draw_table(X_TAB1, 40, 0);
    at_stage();
    draw_table(X_TAB2, 5, 1);
    draw_table(X_TAB3, 13, 0);
    d2s_set_blend(0x302, 0x303);
}
/* MiyamaDark_DrawObject1FInstances 0x1D4540 */
static void object_1f(void)
{
    const uint8_t *e = xb(X_OBJ1F, 7u * 36u);
    int i;
    if (!e) return;
    for (i = 0; i < 7; i++, e += 36) {
        float p[3], s[3]; int32_t r[3];
        memcpy(p, e, 12); memcpy(r, e + 12, 12); memcpy(s, e + 24, 12);
        at_stage();
        d2s_w_translate(p[0], p[1], p[2]);
        d2s_w_rot_z((uint32_t)r[2]); d2s_w_rot_y((uint32_t)r[1]); d2s_w_rot_x((uint32_t)r[0]);
        d2s_w_scale3(s[0], s[1], s[2]);
        opaque(0x1F);
    }
}
/* MiyamaDark_DrawScrolledOpaqueObjects 0x1D4700 */
static void scrolled_objects(void)
{
    d2s_set_blend(0x302, 0x303);
    at_stage();
    opaque(0x4A); opaque(0x4B); opaque(0x4C);
}

/* ── the lightning ───────────────────────────────────────────────────── */
static int16_t rmod(int m) { return (int16_t)((int)d2s_fx_rand() % m); }
/* MiyamaDark_SpawnLightningBolt 0x1D5C70 (EAX: the bolt) */
static void spawn_bolt(int i)
{
    const float *b = (const float *)xb(X_BOLTS + (uint32_t)i * 0x14u, 0x14);
    Bolt *q = &s_bolt[i], *f = &s_bflash[i];
    uint8_t others[3]; int k, n = 0;
    if (!b || i < 0 || i >= N_BOLTS) return;
    memcpy(q->p, b, 12); q->sx = b[3]; q->sy = b[4]; q->a = 1.0f;
    q->on = (uint8_t)((d2s_fx_rand() & 1) == 0);   /* +0x25, unused by the draw */
    q->ry = (d2s_fx_rand() & 1) == 0 ? (int16_t)0x8000 : 0;
    (void)rmod(60); (void)(d2s_fx_rand() & 3);    /* +0x1E / +0x20: unused in fights, drawn for the RNG */
    q->t = 0x2D;
    q->n = 0;
    q->ka = (uint8_t)(d2s_fx_rand() & 3);
    for (k = 0; k < 4; k++) if (k != q->ka) others[n++] = (uint8_t)k;
    *f = *q;
    f->t = (int16_t)(q->t + 0x1E);
    f->a = 1.0f;
    s_flash_n = 0;
    s_flash_t = s_flash_k = s_flash_t2 = 0x5A;
    q->kb = others[d2s_fx_rand() % 3u];
    d2s_se_trigger(SE_THUNDER, NULL);   /* FUN_0026A770(1, 0x8C) */
}
/* MiyamaDark_ProcessLightningTimerA 0x1D50A0 */
static void lightning_reset(void)
{
    int k;
    memset(s_bolt, 0, sizeof s_bolt); memset(s_bflash, 0, sizeof s_bflash);   /* 0x1D4E40 */
    for (k = 0; k < 2; k++) { s_src_i[k] = (int16_t)(d2s_fx_rand() % 7u + 2u); s_src_t[k] = (int16_t)(rmod(0x168) + 0xF0); }
    s_flash_t = s_flash_t2 = s_flash_n = 0;
    s_flash_k = 0;
}
/* MiyamaDark_BlendLightningLight 0x1D5E60 with 0x1D5E00 (its light blend
 * results are never read in a fight; the counters drive the sky flash) */
static void lightning_frame(void)
{
    int k;
    for (k = 0; k < 2; k++)
        if (s_src_t[k] != 0 && --s_src_t[k] == 0) {
            s_src_i[k] = (int16_t)(d2s_fx_rand() % 7u + 2u);
            s_src_t[k] = (int16_t)(rmod(0x168) + 0xF0);
            spawn_bolt(s_src_i[k]);
        }
    if (s_flash_t) s_flash_t--;
    if (s_flash_t2) s_flash_t2--;
}
/* MiyamaDark_TickLightningBolts 0x1D4E70 */
static void bolts_tick(void)
{
    int i;
    for (i = 0; i < N_BOLTS; i++) {
        Bolt *q = &s_bolt[i], *f = &s_bflash[i];
        if (q->t > 0) q->t--;
        q->a = q->t < 0x26 ? (float)q->t * 0.027027028f : 1.0f;
        if (++q->n > 8) q->n = 8;
        if (f->t > 0) f->t--;
        f->a = f->t < 0x44 ? (float)f->t * 0.014925373f : 1.0f;
    }
}
/* MiyamaDark_DrawLightningBolts 0x1D4F10: additive, facing the camera */
static void bolts_draw(void)
{
    const uint8_t *fl = xb(X_FLICKER, 9);
    const int16_t *ob = (const int16_t *)xb(X_BOLT_OBJS, 8);
    int i;
    if (!fl || !ob) return;
    d2s_set_blend(0x302, 1);
    for (i = 0; i < N_BOLTS; i++) {
        const Bolt *q = &s_bolt[i], *f = &s_bflash[i];
        uint8_t m = fl[q->n < 9 ? q->n : 8];
        if (q->t != 0 && (m == 1 || m == 2)) {
            at_stage();
            d2s_w_translate(q->p[0], q->p[1], q->p[2]);
            d2s_w_rot_y(d2s_yaw); d2s_w_rot_x((uint32_t)-(int32_t)d2s_pitch);   /* * 0xE321E0 */
            d2s_w_rot_y((uint32_t)(int32_t)q->ry);
            d2s_w_scale3(q->sx, q->sy, 1.0f);
            first((uint16_t)ob[m == 1 ? q->ka : q->kb], q->a);
        }
        if (f->t != 0 && m != 0) {
            at_stage();
            d2s_w_translate(f->p[0], f->p[1], f->p[2]);
            d2s_w_rot_y(d2s_yaw); d2s_w_rot_x((uint32_t)-(int32_t)d2s_pitch);
            d2s_w_rot_y((uint32_t)(int32_t)f->ry);
            d2s_w_scale3(f->sx, f->sy, 1.0f);
            d2s_w_translate(0.0f, 0.0f, f->ry == 0 ? 10.0f : -10.0f);
            first(OBJ_BOLT_FLASH, f->a);
        }
    }
    d2s_set_blend(0x302, 0x303);
    at_stage();
}
/* MiyamaDark_DrawSkyFlash 0x1D50E0 on FUN_0014A8A0(0.301, 1, 1): a quad
 * 0.301 in front of the eye, facing it, sized by sin(fov / 2), scaled 75 x
 * 55, additive (the camera's roll is 0 in DOA3's fight cameras) */
static void sky_flash(void)
{
    const float *cv = (const float *)xb(X_FLASH_CURVE, 40);
    float k = 1.0f;
    int j;
    if (!cv || !(s_flash_t2 > 0x1E)) return;
    if (s_flash_t2 > 0x50) { j = 0x5A - s_flash_t; if (j < 0) j = 0; if (j > 9) j = 9; k = cv[j]; }
    if (k == 0.0f || s_flash_k == 0x1E) return;
    /* 2026-12-12: sized from DOA3's view / projection, not DOA2U's 4:3 75 x 55 */
    if (!d2s_screen_quad(d2s_obj_at(OBJ_FLASH))) return;
    d2s_set_blend(0x302, 1);
    faded(OBJ_FLASH, (float)(s_flash_t2 - 0x1E) / (float)(s_flash_k - 0x1E) * k);
    d2s_set_blend(0x302, 0x303);
    at_stage();
}

/* ── fall (MiyamaFall_*: Init 0x1D8BB0, UpdateAndDraw 0x1D98B0, Lifecycle
 * 0x1D8C80) ──────────────────────────────────────────────────────────── */
#define X_FALL_TAB1   0x7443B0u   /* 35 x {object, fade, mode} */
#define X_FALL_TAB2   0x744488u   /* 23, drawn under the fog 0x744730 */
#define X_FALL_TAB3   0x744518u   /* 13 */
#define X_FALL_FOG    0x744730u
#define X_FALL_1E     0x7447A0u   /*  7 x {x, y, z, i32 rx, ry, rz, sx, sy, sz}: object 0x1E */
#define X_FALL_1D     0x7448A0u   /* 79 of the same: object 0x1D on the ground (- 1.02), scaled 0.65 */
#define X_FALL_LEAVES 0x744750u   /*  5 x u32 object: the leaf groups */
#define X_FALL_SUN    0x744568u   /* the sun's place */
#define X_FALL_SUNS   0x744578u   /* the lens flare's sun records */
#define X_FALL_ELEMS  0x7445C8u   /* its elements, 14 x 0x18 (object first) */
#define N_LEAF_G 5
#define N_LEAF   150
typedef struct { float p[3], v[3], fall, wf; uint16_t rx, ry; uint8_t delay, g; } Leaf;   /* 0x28 bytes in DOA2U */
static Leaf s_leaf[N_LEAF_G * N_LEAF];
static float s_leaf_v[3];         /* 0xE32890.. */
static D2SFxFlare s_flare;
static int s_flare_ok;
static float rndf(void) { return (float)(int)d2s_fx_rand() * 3.0517578e-05f; }
/* MiyamaFall_InitFallingLeaves 0x1D7DE0 (the history delay by z band; a
 * leaf past every band keeps its old one) */
static void leaf_init(Leaf *q)
{
    float z;
    q->p[0] = (rndf() - 0.5f) * 24.0f;
    q->p[1] = rndf() * 2.0f + 5.0f;
    z = (rndf() - 0.5f) * 35.0f - 8.0f;
    q->p[2] = z;
    if (z > 10.0f) q->delay = 0;
    else if (z > 5.0f) q->delay = 0x14;
    else if (z > 0.0f) q->delay = 0x28;
    else if (z > -5.0f) q->delay = 0x3C;
    else if (z > -10.0f) q->delay = 0x50;
    q->v[0] = rndf() * s_leaf_v[0];
    q->v[1] = s_leaf_v[1];
    q->v[2] = rndf() * s_leaf_v[2];
    q->fall = (rndf() * 0.6f + 0.4f) * -0.02f;
    q->wf = rndf() * 0.9f + 0.1f;
    q->rx = (uint16_t)(d2s_fx_rand() << 1);
    q->ry = (uint16_t)(d2s_fx_rand() << 1);
}
/* MiyamaFall_ProcessFallingLeaves 0x1D7F60: drift on the wind `delay`
 * frames ago, tumble, start over 0.3 under the ground */
static void leaves_step(void)
{
    int i;
    for (i = 0; i < N_LEAF_G * N_LEAF; i++) {
        Leaf *q = &s_leaf[i];
        const float *h = s_hist[q->delay < N_HIST ? q->delay : 0];
        q->p[0] += h[0] * q->wf + q->v[0];
        q->p[1] += h[1] * q->wf + q->v[1] + q->fall;
        q->p[2] += h[2] * q->wf + q->v[2];
        q->rx = (uint16_t)(q->rx + (d2s_fx_rand() & 0xFFFu));
        q->ry = (uint16_t)(q->ry + (d2s_fx_rand() & 0xFFFu));
        if (q->p[1] < d2s_ground_height(q->p[0], q->p[2]) - 0.3f) leaf_init(q);
    }
}
/* MiyamaFall_ProcessFallingLeavesFrame 0x1D8160: all set, then 180 steps */
static void leaves_reset(void)
{
    int g, i;
    s_leaf_v[0] = -0.01f; s_leaf_v[1] = 0.0f; s_leaf_v[2] = 0.02f;
    for (g = 0; g < N_LEAF_G; g++)
        for (i = 0; i < N_LEAF; i++) { Leaf *q = &s_leaf[g * N_LEAF + i]; memset(q, 0, sizeof *q); q->g = (uint8_t)g; leaf_init(q); }
    for (i = 0; i < 0xB4; i++) leaves_step();
}
/* MiyamaFall_DrawFallingLeaves 0x1D8070: each leaf over 1 from the eye, at
 * World * T * RotY * RotX (DOA2U instances them by group, 0x287F10) */
static void leaves_draw(void)
{
    const uint32_t *ob = (const uint32_t *)xb(X_FALL_LEAVES, 20);
    int g, i;
    if (!ob) return;
    for (g = 0; g < N_LEAF_G; g++)
        for (i = 0; i < N_LEAF; i++) {
            const Leaf *q = &s_leaf[g * N_LEAF + i];
            float d[3] = { q->p[0] - d2s_eye[0], q->p[1] - d2s_eye[1], q->p[2] - d2s_eye[2] };
            if (!(d[0] * d[0] + d[1] * d[1] + d[2] * d[2] > 1.0f)) continue;
            d2s_w = d2s_world;
            d2s_w_translate(q->p[0], q->p[1], q->p[2]);
            d2s_w_rot_y((uint32_t)(int32_t)(int16_t)q->ry);
            d2s_w_rot_x((uint32_t)(int32_t)(int16_t)q->rx);
            opaque(ob[g]);
        }
}
/* ── fall: the kicked leaves (MiyamaFall_ProcessKickedLeaves 0x1D92D0) ──
 * 125 leaves (0x34 bytes each at 0xE32704) that the fighters' feet kick up:
 * a 10-frame trail of 6 bones per fighter (0xE328C0, head 0xE3289C), a
 * spawn where a bone near the ground moved over 0.8 in those frames, the
 * leaves' flight and landing, drawn by group with the falling leaves'
 * objects. DOA2U reads its bone lines; this reads DOA3's skeleton (DOA2U's
 * bone numbers, d2s_bone_pos). */
#define X_KICK_BONES 0x744764u   /* 6 x s16: the trail's bones */
#define X_KICK_DY    0x744770u   /* 6 floats: the kick's y scale */
#define X_KICK_R     0x744788u   /* 6 floats: the spawn radius */
#define N_KICK  125
#define N_TRAIL 10
typedef struct { float p[3], r, v[3], g, damp; int16_t rx, ry, drx, dry, grp, st; } Kick;   /* st: -1 free, >= 6000 a wait, < 6000 flying, 7 landed */
static Kick s_kick[N_KICK];
static float s_trail[2][6][N_TRAIL][4];   /* {x, y, z, distance to the oldest} */
static int s_trail_h;
static int16_t s_kick_bone[6];
static float s_kick_dy[6], s_kick_r[6];
static int s_kick_ok;
static float clampf(float v, float m) { return (v < 0.0f ? -v : v) > m ? (v <= 0.0f ? -m : m) : v; }
/* 0x1D81D0: every trail entry at the bone now, the head at 0 */
static void kick_trail_fill(void)
{
    int f, k, i;
    s_trail_h = 0;
    for (f = 0; f < 2; f++)
        for (k = 0; k < 6; k++) {
            float b[3];
            d2s_bone_pos(f, s_kick_bone[k], b);
            for (i = 0; i < N_TRAIL; i++) memcpy(s_trail[f][k][i], b, 12);
        }
}
/* 0x1D82E0: the bones at the head; a shown fighter's also their distance
 * to the oldest entry */
static void kick_record(void)
{
    int f, k, h = s_trail_h;
    for (f = 0; f < 2; f++) {
        int shown = d2s_fighter_shown(f);
        for (k = 0; k < 6; k++) {
            float b[3], *o = s_trail[f][k][(h + 1) % N_TRAIL];
            d2s_bone_pos(f, s_kick_bone[k], b);
            memcpy(s_trail[f][k][h], b, 12);
            if (shown) {
                float dx = b[0] - o[0], dy = b[1] - o[1], dz = b[2] - o[2];
                s_trail[f][k][h][3] = sqrtf(dx * dx + dy * dy + dz * dz);
            }
        }
    }
    s_trail_h = h + 1 > 9 ? 0 : h + 1;
}
/* 0x1D8D00: up to two free leaves (state < 1) around the bone, flung by
 * its motion and outwards, the closer the harder */
static void kick_spawn_at(const float *bone, float *d, int k)
{
    float r = s_kick_r[k];
    int i, n = 0;
    if (!(r > 0.0f)) return;
    for (i = 0; i < N_KICK; i++) {
        Kick *q = &s_kick[i];
        float rx, rz, len, inv, f;
        if (q->st >= 1) continue;
        q->p[0] = (rndf() - 0.5f) * 0.7f + bone[0];
        q->p[2] = (rndf() - 0.5f) * 0.7f + bone[2];
        q->p[1] = d2s_ground_height(q->p[0], q->p[2]) - 1.0f;
        q->rx = (int16_t)(d2s_fx_rand() << 1);
        q->ry = (int16_t)(d2s_fx_rand() << 1);
        rx = q->p[0] - bone[0]; rz = q->p[2] - bone[2];
        len = sqrtf(rx * rx + rz * rz);
        inv = len > 0.0f ? 1.0f / (len * 15.0f) : 0.0f;
        rx *= inv; rz *= inv;
        if (d[1] < 0.0f) d[1] = -d[1];
        f = (r - (r < len ? r : len)) / r;
        q->v[0] = (d[0] + rx) * f;
        q->v[1] = d[1] * f * 2.0f;
        q->v[2] = (d[2] + rz) * f;
        if ((int)d2s_fx_rand() % 10 == 0) {
            q->v[0] = clampf(q->v[0], 0.15f); if (q->v[1] > 0.08f) q->v[1] = 0.08f; q->v[2] = clampf(q->v[2], 0.15f);
        } else {
            q->v[0] = clampf(q->v[0], 0.08f); if (q->v[1] > 0.025f) q->v[1] = 0.025f; q->v[2] = clampf(q->v[2], 0.08f);
        }
        q->g = (rndf() * 0.7f + 0.3f) * -0.001f;
        q->damp = rndf() * 0.05f + 0.9f;
        q->drx = (int16_t)((int)d2s_fx_rand() % 0x1FF);
        q->dry = (int16_t)((int)d2s_fx_rand() % 0x1FF);
        q->st = (int16_t)((int)d2s_fx_rand() % 3 - (int)((1.0f - f) * -2.0f) + 6000);
        if (++n > 1) return;
    }
}
/* 0x1D90B0: a shown fighter's bone under ground + 0.5 that moved over 0.8
 * (the trail's oldest entry, against the next) kicks; DOA2U's area test is
 * ReturnZero on Miyama (SubStageID 0) */
static void kick_spawn(void)
{
    int f, k, h = s_trail_h;
    for (f = 0; f < 2; f++) {
        if (!d2s_fighter_shown(f)) continue;
        for (k = 0; k < 6; k++) {
            const float *e = s_trail[f][k][h], *o = s_trail[f][k][(h + 1) % N_TRAIL];
            float d[3];
            if (!(e[1] < d2s_ground_height(e[0], e[2]) + 0.5f) || !(e[3] > 0.8f)) continue;
            d[0] = clampf(e[0] - o[0], 0.05f);
            d[1] = e[1] - o[1];
            d[2] = clampf(e[0] - o[2], 0.05f);   /* x - old z: DOA2U's own (0x1D91A9) */
            if (d[1] <= 0.0f) { if (-0.075f < d[1]) d[1] = -0.075f; }
            else if (d[1] > 0.05f) d[1] = 0.05f;
            d[1] *= s_kick_dy[k];
            kick_spawn_at(e, d, k);
        }
    }
}
/* 0x1D8560: a landed leaf goes once out of sight (sphere r 0.1 in stage
 * space); a flying one moves, falls, and lands flat 0.98 under the ground
 * height (stage space is 1 up); a waiting one counts down */
static void kick_move(void)
{
    int i;
    for (i = 0; i < N_KICK; i++) {
        Kick *q = &s_kick[i];
        if (q->st < 0) continue;
        if (q->st == 7) {
            const float *m = s_stage.m;
            float w[3];
            int c;
            for (c = 0; c < 3; c++) w[c] = q->p[0] * m[c] + q->p[1] * m[4 + c] + q->p[2] * m[8 + c] + m[12 + c];
            if (!d2s_sphere_visible(w, q->r)) q->st = -1;
        } else if (q->st < 6000) {
            float h;
            q->p[0] += q->v[0]; q->p[1] += q->v[1]; q->p[2] += q->v[2];
            h = d2s_ground_height(q->p[0], q->p[2]) - 0.98f;
            q->v[1] += q->g;
            if (q->v[1] > 0.0f) q->v[1] *= q->damp;
            q->v[0] *= q->damp; q->v[2] *= q->damp;
            if (h <= q->p[1]) { q->rx = (int16_t)(q->rx + q->drx); q->ry = (int16_t)(q->ry + q->dry); }
            else {
                q->p[1] = h;
                q->rx = (int16_t)((uint16_t)q->rx == 0 || (uint16_t)q->rx > 0x7FFF ? 0xC000 : 0x4000);
                q->st = 7;
            }
        } else q->st--;
    }
}
/* 0x1D86D0: the leaves in use at stage * T * RotY * RotX, by group (DOA2U
 * instances them, 0x288200 mode 2) */
static void kick_draw(void)
{
    const uint32_t *ob = (const uint32_t *)xb(X_FALL_LEAVES, 20);
    int g, i;
    if (!ob) return;
    d2s_set_blend(0x302, 0x303);
    for (g = 0; g < N_LEAF_G; g++)
        for (i = 0; i < N_KICK; i++) {
            const Kick *q = &s_kick[i];
            if (q->grp != g || q->st <= 0) continue;
            at_stage();
            d2s_w_translate(q->p[0], q->p[1], q->p[2]);
            d2s_w_rot_y((uint32_t)(int32_t)q->ry);
            d2s_w_rot_x((uint32_t)(int32_t)q->rx);
            opaque(ob[g]);
        }
    at_stage();
}
/* 0x1D8510 (from 0x1D8B40 on a round reset, a replay's start, the intro) */
static void kick_reset(void)
{
    int i;
    kick_trail_fill();
    for (i = 0; i < N_KICK; i++) { s_kick[i].r = 0.1f; s_kick[i].st = -1; s_kick[i].grp = (int16_t)(i % 5); }
}
/* 0x1D92D0: on a camera cut the trail and the leaves start over, else the
 * trail and the kicks; then the flight (DOA2U's cutscene branches: none in
 * DOA3) */
static void kicked_leaves(int live, int cut)
{
    if (!s_kick_ok) return;
    if (live) {
        if (cut) {
            int i;
            kick_trail_fill();
            for (i = 0; i < N_KICK; i++) s_kick[i].st = -1;
            kick_trail_fill();
        } else { kick_record(); kick_spawn(); }
        kick_move();
    }
    kick_draw();
}
/* {x, y, z, i32 rx, ry, rz, sx, sy, sz} instances: RotZ RotY RotX */
static void instances(uint32_t va, int n, uint32_t id, int on_ground, float k)
{
    const uint8_t *e = xb(va, (uint32_t)n * 36u);
    int i;
    if (!e) return;
    for (i = 0; i < n; i++, e += 36) {
        float p[3], sc[3]; int32_t r[3];
        memcpy(p, e, 12); memcpy(r, e + 12, 12); memcpy(sc, e + 24, 12);
        if (on_ground) p[1] = d2s_ground_height(p[0], p[2]) - 1.02f;
        at_stage();
        d2s_w_translate(p[0], p[1], p[2]);
        d2s_w_rot_z((uint32_t)r[2]); d2s_w_rot_y((uint32_t)r[1]); d2s_w_rot_x((uint32_t)r[0]);
        d2s_w_scale3(sc[0] * k, sc[1] * k, sc[2] * k);
        opaque(id);
    }
}
/* MiyamaFall_DrawScenery 0x1D9350 */
static void fall_scenery(void)
{
    const uint32_t *fog = (const uint32_t *)xb(X_FALL_FOG, 32);
    d2s_set_blend(0x302, 0x303);
    at_stage();
    opaque(0x3E); opaque(0x3F); opaque(0x40); opaque(0x41);
    d2s_set_blend(0x302, 1);
    opaque(0x42);
    d2s_set_blend(0x302, 0x303);
    draw_table(X_FALL_TAB1, 35, 0);
    if (fog) d2s_apply_fog(fog);
    at_stage();
    draw_table(X_FALL_TAB2, 23, 1);
    d2s_apply_fog(s_fog);
    draw_table(X_FALL_TAB3, 13, 0);
    d2s_set_blend(0x302, 0x303);
}
/* the sun's space: stage, T(0x744568), * the billboard */
static D2SMat s_sun_m;
static void sun_matrix(void)
{
    float p[3] = { 0 };
    doa2u_xbe_read(X_FALL_SUN, p, 12);
    at_stage();
    d2s_w_translate(p[0], p[1], p[2]);
    d2s_w_rot_y(d2s_yaw); d2s_w_rot_x((uint32_t)-(int32_t)d2s_pitch);
    s_sun_m = d2s_w;
}
static void fall_create(void)
{
    uint32_t i;
    rope_setup();
    d2s_fx_render_flags(d2s_obj_at(0x1D), 1, 0);
    d2s_fx_render_flags(d2s_obj_at(0x53), 1, 0);
    d2s_fx_render_flags(d2s_obj_at(0x54), 1, 0);
    for (i = 0; i < 0x150u; i += 0x18u) d2s_fx_render_flags(d2s_obj_at((uint32_t)xi(X_FALL_ELEMS + i)), 1, 0);
}
static void fall_init(void)
{
    if (s_flare_ok) d2s_fx_flare_reset(&s_flare);   /* ResetLensFlareTests(0) */
    leaves_reset();   /* 0x1D8160 */
    if (s_kick_ok) kick_reset();   /* 0x1D8510 */
}
static void fall_draw(int live, int cut)
{
    sun_matrix();
    d2s_w = s_sun_m;
    if (s_flare_ok) d2s_fx_flare_occlusion(&s_flare);   /* MiyamaFall_TestSunOcclusion 0x1D8890 */
    if (live) { s_turn[0] = (s_turn[0] + 2u) & 0xFFFFu; s_turn[1] = (s_turn[1] + 5u) & 0xFFFFu; }
    fall_scenery();
    instances(X_FALL_1E, 7, 0x1E, 0, 1.0f);    /* MiyamaFall_DrawPlacedObjects 0x1D89B0 */
    instances(X_FALL_1D, 79, 0x1D, 1, 0.65f);
    d2s_set_blend(0x302, 1);                   /* MiyamaFall_DrawAdditiveObjects 0x1D8960 */
    at_stage();
    opaque(0x53); opaque(0x54);
    d2s_set_blend(0x302, 0x303);
    rope_update(live);
    rope_deform();
    rope_draw();
    if (live) leaves_step();
    leaves_draw();
    kicked_leaves(live, cut);
    /* extra effect 1 (0x1D8CA0 -> 0x1D8830): the sun, after the fighters, before their hair */
    d2s_w = s_sun_m;
    first(0x51, 1.0f);
    at_stage();
}

/* ── spring (MiyamaSpring_*: Init 0x1DE370, UpdateAndDraw 0x1DE4D0,
 * CreateStageWork 0x1D9B00) ───────────────────────────────────────────── */
#define X_SPR_TAB1    0x745E48u   /* 35 x {u16 object, s16 fade, u16 mode} */
#define X_SPR_TAB2    0x745F20u   /* 19 */
#define X_SPR_TAB3    0x745F98u   /* 37 */
#define X_SPR_CHAINS  0x745E20u   /* the chain objects' defs, NULL-ended */
#define X_SPR_26      0x746270u   /*  7 x {x, y, z, i32 rx, ry, rz, sx, sy, sz}: object 0x26 */
#define X_SPR_FLAGGED 0x746260u   /*  6 x s16: the chain objects (render flags) */
#define X_SPR_CLUMPS  0x7465E8u   /* 25 x {x, z}: the ground scatter's clumps */
#define X_SPR_ITEMS   0x7466B0u   /* 14 x {s16 object, pad}: a clump's items */
#define X_SPR_IOFF    0x7466E8u   /*  9 x {x, z}: the first 9 items' offsets */
#define X_SPR_BONES   0x746B3Cu   /*  6 x s16: the foot trail's bones */
#define X_SPR_DY      0x746B48u   /*  6 floats: the kick's y scale */
#define X_SPR_R       0x746B60u   /*  6 floats: the kick's radius (x 0.75) */
#define X_SPR_PETALS  0x746B78u   /*  3 x u32: the petal objects */
/* the scatter's fixed groups: {x, y, z} rows of one chain object each */
static const struct { uint32_t va; uint8_t n, obj; } k_spr_fixed[6] = {
    { 0x746370u, 6, 0x27 }, { 0x7463B8u, 7, 0x29 }, { 0x746410u, 7, 0x2B },
    { 0x746468u, 10, 0x2D }, { 0x7464E0u, 12, 0x2F }, { 0x746570u, 10, 0x31 } };
#define N_CLUMP  25
#define N_CITEM  14
#define N_SCAT   (N_CLUMP * N_CITEM + 52)

/* the chain objects (InitStageChainObjects 0x263EC0, the update / skinning
 * 0x264010): links hanging from an anchor, pushed by a force along the
 * def's direction (fading down the chain), gravity, damping and the wind;
 * each link's vertices rewritten in the object's vertex buffer at DOA2U's
 * byte offsets (as d2s_fx_morph does). Spring's six (objects 0x27-0x31)
 * are the grass and flowers the ground scatter draws.
 * TODO d2s_fx: move to shared (Yozakura, Prairie and Dragon Hill name the
 * same engine) */
#define N_CHAIN    6
#define N_CLINK    8
#define N_CVTX     96
#define N_COFF     160
typedef struct { float p[4], d[4], v[4], o[4]; } CLink;   /* pos, dir (pos - prev), velocity, last pos */
typedef struct {
    int n, wind, flags, reset, ok;
    uint32_t obj;
    float len, grav, k, damp, dir[3], fall, wscale, anchor[3];
    float vtx[N_CVTX][4]; int nvtx;   /* per link, {x, y, z, -} rows ended by x == 999 */
    uint32_t off[N_COFF]; int noff;   /* byte offsets; bit 0: another for the same vertex */
    uint32_t max_off;
    CLink l[N_CLINK];
} Chain;
static Chain s_chain[N_CHAIN];
static int s_nchain;
static int chain_load(Chain *c, uint32_t def)
{
    const uint8_t *d = xb(def, 0x50);
    uint32_t vl, ol;
    int link, vi = 0, oi = 0;
    memset(c, 0, sizeof *c);
    if (!d) return 0;
    c->obj = (uint32_t)(d[0] | d[1] << 8); c->n = d[2]; c->wind = d[3];
    memcpy(&c->len, d + 4, 4); memcpy(&c->grav, d + 8, 4); memcpy(&c->k, d + 0xC, 4); memcpy(&c->damp, d + 0x10, 4);
    memcpy(c->dir, d + 0x14, 12); memcpy(&c->fall, d + 0x24, 4); memcpy(&c->wscale, d + 0x28, 4);
    memcpy(c->anchor, d + 0x2C, 12); c->flags = d[0x3C] | d[0x3D] << 8;
    memcpy(&vl, d + 0x40, 4); memcpy(&ol, d + 0x44, 4);
    if (c->n < 1 || c->n > N_CLINK || c->wind > 63) return 0;
    for (link = 0; link < c->n; link++)
        for (;;) {
            uint32_t o;
            if (vi >= N_CVTX || !doa2u_xbe_read(vl + 16u * (uint32_t)vi, c->vtx[vi], 16)) return 0;
            if (c->vtx[vi++][0] == 999.0f) break;
            do {
                if (oi >= N_COFF || !doa2u_xbe_read(ol + 4u * (uint32_t)oi, &o, 4)) return 0;
                c->off[oi++] = o;
                if (o != 0xFFFFFFFFu && (o & ~1u) > c->max_off) c->max_off = o & ~1u;
            } while (o != 0xFFFFFFFFu && (o & 1u));
        }
    c->nvtx = vi; c->noff = oi;
    return c->ok = 1;
}
static void chains_init(void)
{
    int i, k;
    for (i = 0; i < s_nchain; i++) {
        Chain *c = &s_chain[i];
        float y = -c->len;
        for (k = 0; k < c->n; k++, y -= c->len) {
            CLink *q = &c->l[k];
            q->p[0] = 0.0f; q->p[1] = y; q->p[2] = 0.0f;
            q->d[0] = 0.0f; q->d[1] = -c->len; q->d[2] = 0.0f;
            memset(q->v, 0, 12); memset(q->o, 0, 12);
        }
        c->reset = 1;
    }
}
/* v . M (3 x 3, row vectors) */
static void rot3(const float *m, const float *v, float *o)
{
    float x = v[0], y = v[1], z = v[2];
    o[0] = x * m[0] + y * m[4] + z * m[8]; o[1] = x * m[1] + y * m[5] + z * m[9]; o[2] = x * m[2] + y * m[6] + z * m[10];
}
static void setlen(float *v, float l)
{
    float s = v[0] * v[0] + v[1] * v[1] + v[2] * v[2];
    if (s > 0.0f) { s = l / sqrtf(s); v[0] *= s; v[1] *= s; v[2] *= s; }
}
/* 0x264010 (the work matrix the stage's) */
static void chain_update(Chain *c, int paused)
{
    D2SMat w = s_stage, inv;
    float anchor[3], f[3], wind[3];
    int i, u;
    uint32_t vb = 0, data, nv, o;
    const uint32_t *off;
    const float (*vt)[4];
    if (!c->ok) return;
    if (!paused) {
        d2s_w = w; d2s_w_translate(c->anchor[0], c->anchor[1], c->anchor[2]); w = d2s_w;
        memcpy(anchor, &w.m[12], 12);
        d2s_fx_wind_at(wind, c->wind, anchor);
        for (i = 0; i < 3; i++) wind[i] *= c->wscale;
        rot3(w.m, c->dir, f);
        if (!c->reset) {
            const float *prev = anchor;
            for (i = 0; i < c->n; i++) {
                CLink *q = &c->l[i];
                for (u = 0; u < 3; u++) q->v[u] += (q->p[u] - q->o[u]) * c->k;
                q->v[0] *= c->damp; q->v[1] = q->v[1] * c->damp - c->grav; q->v[2] *= c->damp;
                for (u = 0; u < 3; u++) q->v[u] += wind[u];
                memcpy(q->o, q->p, 12);
                for (u = 0; u < 3; u++) { q->p[u] += q->v[u] + f[u]; f[u] *= c->fall; }
            }
            for (i = 0; i < c->n; i++) {   /* FUN_0004BA70: no longer than a link */
                CLink *q = &c->l[i];
                float d[3] = { q->p[0] - prev[0], q->p[1] - prev[1], q->p[2] - prev[2] };
                float l = sqrtf(d[0] * d[0] + d[1] * d[1] + d[2] * d[2]);
                if (c->len < l) {
                    float s = (l - c->len) / (l == 0.0f ? 1.0f : l);
                    for (u = 0; u < 3; u++) q->p[u] -= s * d[u];
                }
                for (u = 0; u < 3; u++) q->d[u] = q->p[u] - prev[u];
                prev = q->p;
            }
        } else {
            float acc[3];
            memcpy(acc, anchor, 12);
            c->reset = 0;
            for (i = 0; i < c->n; i++) {
                CLink *q = &c->l[i];
                float v[3] = { f[0], f[1] - c->grav, f[2] };
                setlen(v, c->len);
                for (u = 0; u < 3; u++) { f[u] *= c->fall; acc[u] += v[u]; }
                memcpy(q->p, acc, 12); memcpy(q->d, v, 12); memcpy(q->o, acc, 12);
            }
        }
    }
    /* the links into the object's space (MirrorMatrixTranslation: the
     * inverse of a rigid matrix), each link's frame, its vertices */
    nv = d2s_fx_stream_vb(d2s_obj_at(c->obj), 0, &vb);
    if (!nv || !vb || !(data = MEM32(vb + 4u) & 0x03FFFFFFu) || c->max_off + 12u > nv * 0x20u) return;   /* DOA2U's stride 0x20 */
    for (i = 0; i < 16; i++) inv.m[i] = w.m[(i & 3) * 4 + (i >> 2)];
    {
        float dl[N_CLINK][3], p[3];
        memcpy(p, c->anchor, 12);
        for (i = 0; i < c->n; i++) rot3(inv.m, c->l[i].d, dl[i]);
        vt = (const float (*)[4])c->vtx; off = c->off;
        for (i = 0, u = c->n; i < c->n; i++, u--) {
            float a[3], cx[3], r1[3], l;
            int k;
            for (k = 0; k < 3; k++) p[k] += dl[i][k];
            if (c->flags & 1) memcpy(a, c->dir, 12);
            else if (u == 1) memcpy(a, dl[i], 12);
            else for (k = 0; k < 3; k++) a[k] = dl[i][k] + dl[i + 1][k];
            setlen(a, -1.0f);
            cx[0] = 0.0f; cx[1] = -a[2]; cx[2] = a[1];
            l = sqrtf(cx[1] * cx[1] + cx[2] * cx[2]);
            if (l > 0.0f) { cx[1] /= l; cx[2] /= l; }
            r1[0] = cx[2] * a[1] - cx[1] * a[2]; r1[1] = a[2] * cx[0] - cx[2] * a[0]; r1[2] = cx[1] * a[0] - a[1] * cx[0];
            for (; (*vt)[0] != 999.0f; vt++) {
                float q[3];
                if (*off == 0xFFFFFFFFu) continue;   /* DOA2U stays on it */
                for (k = 0; k < 3; k++) q[k] = (*vt)[0] * r1[k] + (*vt)[1] * a[k] + (*vt)[2] * cx[k] + p[k];
                do {
                    o = *off++;
                    memcpy((void *)XBOX_PTR(data + (o & ~1u)), q, 12);
                } while (o & 1u);
            }
            vt++;
        }
    }
}

/* the ground scatter (Miyama_SetupSpringGroundScatter 0x1D9CD0): 25 clumps
 * of 14 chain objects, jittered, and 52 in fixed rows; all in stage space */
typedef struct { float p[3], key, a; int16_t idx, obj; } ScatItem;   /* 0x18 bytes as DOA2U's */
static struct { float p[3], r, vis; } s_clump[N_CLUMP];
static ScatItem s_scat[N_SCAT], s_scat_list[N_SCAT];
static int s_scat_n, s_scat_far;
static void scatter_setup(void)
{
    int c, j, g, i, n = 0;
    for (c = 0; c < N_CLUMP; c++) {
        float xz[2] = { 0 };
        doa2u_xbe_read(X_SPR_CLUMPS + 8u * (uint32_t)c, xz, 8);
        s_clump[c].p[0] = xz[0]; s_clump[c].p[2] = xz[1];
        s_clump[c].p[1] = d2s_ground_height(xz[0], xz[1]) - 1.0f;
        s_clump[c].r = 1.2f; s_clump[c].vis = 0.0f;
    }
    for (c = 0; c < N_CLUMP; c++)
        for (j = 0; j < N_CITEM; j++, n++) {
            ScatItem *q = &s_scat[n];
            int16_t ob = 0;
            if (j < 9) {
                float o[2] = { 0 };
                doa2u_xbe_read(X_SPR_IOFF + 8u * (uint32_t)j, o, 8);
                q->p[0] = (rndf() - 0.5f) * 0.6666667f + s_clump[c].p[0] + o[0];
                q->p[2] = (rndf() - 0.5f) * 0.6666667f + s_clump[c].p[2] + o[1];
            } else {
                q->p[0] = (rndf() - 0.5f) * 2.0f + s_clump[c].p[0];
                q->p[2] = (rndf() - 0.5f) * 2.0f + s_clump[c].p[2];
            }
            q->p[1] = d2s_ground_height(q->p[0], q->p[2]) - 1.0f - 0.02f;
            doa2u_xbe_read(X_SPR_ITEMS + 4u * (uint32_t)j, &ob, 2);
            q->idx = (int16_t)n; q->obj = ob; q->a = 0.0f;
        }
    for (g = 0; g < 6; g++)
        for (i = 0; i < k_spr_fixed[g].n; i++, n++) {
            ScatItem *q = &s_scat[n];
            float r[3] = { 0 };
            doa2u_xbe_read(k_spr_fixed[g].va + 12u * (uint32_t)i, r, 12);
            q->p[0] = r[0]; q->p[2] = r[2];
            q->p[1] = d2s_ground_height(r[0], r[2]) - 1.0f - 0.02f;
            q->idx = (int16_t)n; q->obj = k_spr_fixed[g].obj; q->a = 0.0f;
        }
}
static void to_world(const float *p, float *w)
{
    const float *m = s_stage.m;
    int c;
    for (c = 0; c < 3; c++) w[c] = p[0] * m[c] + p[1] * m[4 + c] + p[2] * m[8 + c] + m[12 + c];
}
static int by_key_desc(const void *a, const void *b)
{
    float x = ((const ScatItem *)a)->key, y = ((const ScatItem *)b)->key;
    return x < y ? 1 : x > y ? -1 : 0;
}
/* MiyamaSpring_CullGroundScatterCells 0x1DA120: the clumps in view (a
 * clump coming into view starts its items at 1; one out of view keeps
 * them at 1) and the fixed rows, far first (StageMath_HeapSortByKey
 * 0x20D770 on the view z); past near + 0.3 fade in by 0.2 a frame, the
 * rest out. DOA2U's Tengu sphere branch: the Tengu fight only. */
static void scatter_cull(void)
{
    float zn = d2s_proj[10] != 0.0f ? -d2s_proj[14] / d2s_proj[10] : 0.0f;
    int c, i, n = 0, far = 0;
    for (c = 0; c < N_CLUMP; c++) {
        float w[3], vis;
        to_world(s_clump[c].p, w);
        vis = d2s_sphere_visible(w, s_clump[c].r) ? 1.0f : 0.0f;
        if (vis != 0.0f) {
            if (s_clump[c].vis == 0.0f) for (i = 0; i < N_CITEM; i++) s_scat[c * N_CITEM + i].a = 1.0f;
            memcpy(&s_scat_list[n], &s_scat[c * N_CITEM], N_CITEM * sizeof(ScatItem));
            n += N_CITEM;
        } else for (i = 0; i < N_CITEM; i++) s_scat[c * N_CITEM + i].a = 1.0f;
        s_clump[c].vis = vis;
    }
    memcpy(&s_scat_list[n], &s_scat[N_CLUMP * N_CITEM], 52 * sizeof(ScatItem));
    n += 52;
    for (i = 0; i < n; i++) {
        float w[3];
        to_world(s_scat_list[i].p, w);
        s_scat_list[i].key = w[0] * d2s_view[2] + w[1] * d2s_view[6] + w[2] * d2s_view[10] + d2s_view[14];
        if (zn + 0.3f < s_scat_list[i].key) far++;
    }
    qsort(s_scat_list, (size_t)n, sizeof(ScatItem), by_key_desc);
    for (i = 0; i < n; i++) {
        ScatItem *q = &s_scat_list[i];
        if (i < far) { q->a += 0.2f; if (q->a > 1.0f) q->a = 1.0f; }
        else { q->a -= 0.2f; if (q->a < 0.0f) q->a = 0.0f; }
        s_scat[q->idx].a = q->a;
    }
    s_scat_n = n; s_scat_far = far;
}
/* MiyamaSpring_DrawGroundScatterCells 0x1DA540 (extra effect 3): each item
 * at its alpha (0x2890F0 0x700), into the frame's last list; DOA2U draws
 * the near ones (past the far count) with ZFUNC ALWAYS, which that list
 * does not keep (they keep the depth test) */
static void scatter_draw(void)
{
    int i;
    scatter_cull();
    d2s_set_blend(0x302, 0x303);
    for (i = 0; i < s_scat_n; i++) {
        const ScatItem *q = &s_scat_list[i];
        if (q->a == 0.0f) continue;
        at_stage();
        d2s_w_translate(q->p[0], q->p[1], q->p[2]);
        faded((uint32_t)q->obj, q->a);
    }
    at_stage();
}

/* the foot trail (MiyamaSpring_ResetFootTrail 0x1DBEF0 / _RecordFootTrail
 * 0x1DBF70): 10 frames x 6 bones (0x746B3C) per fighter, {x, y, z,
 * distance to the oldest, near the ground (under ground + 0.5), valid} */
typedef struct { float p[3], dist; int16_t low, valid; } Foot;
static Foot s_foot[2][6][N_TRAIL];
static int s_foot_h;
static int16_t s_spr_bone[6];
static float s_spr_dy[6], s_spr_r[6];
static uint32_t s_spr_petal[3];
static void foot_reset(void)
{
    int f, k, i;
    s_foot_h = 0;
    for (f = 0; f < 2; f++)
        for (k = 0; k < 6; k++) {
            float b[3];
            d2s_bone_pos(f, s_spr_bone[k], b);
            for (i = 0; i < N_TRAIL; i++) { memcpy(s_foot[f][k][i].p, b, 12); s_foot[f][k][i].low = 0; s_foot[f][k][i].valid = 0; }
        }
}
static void foot_record(void)
{
    int f, k, h;
    s_foot_h = s_foot_h + 1 > 9 ? 0 : s_foot_h + 1;
    h = s_foot_h;
    for (f = 0; f < 2; f++) {
        int shown = d2s_fighter_shown(f);
        for (k = 0; k < 6; k++) {
            Foot *e = &s_foot[f][k][h];
            const Foot *o = &s_foot[f][k][(h + 1) % N_TRAIL];
            float b[3];
            d2s_bone_pos(f, s_spr_bone[k], b);
            memcpy(e->p, b, 12);
            if (shown) {
                float dx = b[0] - o->p[0], dy = b[1] - o->p[1], dz = b[2] - o->p[2];
                e->dist = sqrtf(dx * dx + dy * dy + dz * dz);
            }
            e->low = d2s_ground_height(b[0], b[2]) + 0.5f <= b[1] ? 0 : 1;
            if (shown) e->valid = 1;
        }
    }
}

/* the petals: 20 kicked (FUN_001DD960) and 30 shaken off a lifting foot
 * (FUN_001DDD80), 0x34 bytes each at 0xE339D0 in DOA2U; they drift on the
 * wind history `delay` frames ago and go when they reach the ground */
typedef struct { float p[3], r, v[3], pad, g, damp; int16_t rx, ry, drx, dry, st; uint8_t delay, grp; } Petal;
#define N_PET_A 20
#define N_PET_B 30
static Petal s_pet[N_PET_A + N_PET_B];
static void petals_reset(void)   /* FUN_001DC1A0 */
{
    int i;
    for (i = 0; i < N_PET_A + N_PET_B; i++) { s_pet[i].r = 0.1f; s_pet[i].st = -1; }
}
static void petal_spins(Petal *q)
{
    if ((int)d2s_fx_rand() % 20 == 0) {
        q->drx = (int16_t)((int)d2s_fx_rand() % 0x7FF + 0x600);
        q->dry = (int16_t)((int)d2s_fx_rand() % 0x7FF + 0x600);
    } else {
        q->drx = (int16_t)((int)d2s_fx_rand() % 0x7FF);
        q->dry = (int16_t)((int)d2s_fx_rand() % 0x7FF);
    }
    q->delay = (uint8_t)((int)d2s_fx_rand() % 0x140);   /* a byte: DOA2U's (char) */
    q->grp = (uint8_t)((int)d2s_fx_rand() % 3);
}
/* FUN_001DD960 (pool A): a fast foot near the ground on floor 8 (grass)
 * kicks up to 2, as the fall's leaves (0x746B60 radius x 0.75) */
static void petal_kick(const float *pos, float *d, int k)
{
    float r = s_spr_r[k] * 0.75f;
    int i, n = 0;
    if (!(r > 0.0f) || doa2u_stage_floor_type(D2S_MIYAMA, 0, pos[0], pos[2]) != 8) return;
    for (i = 0; i < N_PET_A; i++) {
        Petal *q = &s_pet[i];
        float rx, rz, len, inv, f;
        if (q->st >= 1) continue;
        q->p[0] = (rndf() - 0.5f) * 0.7f + pos[0];
        q->p[2] = (rndf() - 0.5f) * 0.7f + pos[2];
        q->p[1] = d2s_ground_height(q->p[0], q->p[2]) - 1.0f;
        q->rx = 0;
        q->ry = (int16_t)(d2s_fx_rand() << 1);
        rx = q->p[0] - pos[0]; rz = q->p[2] - pos[2];
        len = sqrtf(rx * rx + rz * rz);
        inv = len > 0.0f ? 1.0f / (len * 15.0f) : 0.0f;
        rz *= inv; rx *= inv;
        if (d[1] < 0.0f) d[1] = -d[1];
        f = (r - (r < len ? r : len)) / r;
        q->v[0] = (d[0] + rx) * f;
        q->v[1] = f * d[1] * 2.0f;
        q->v[2] = (d[2] + rz) * f;
        if ((int)d2s_fx_rand() % 10 == 0) {
            q->v[0] = clampf(q->v[0], 0.12f); if (q->v[1] > 0.06f) q->v[1] = 0.06f; q->v[2] = clampf(q->v[2], 0.12f);
        } else {
            q->v[0] = clampf(q->v[0], 0.08f); if (q->v[1] > 0.025f) q->v[1] = 0.025f; q->v[2] = clampf(q->v[2], 0.08f);
        }
        q->g = (rndf() * 0.7f + 0.3f) * -0.0002f;
        q->damp = rndf() * 0.05f + 0.9f;
        petal_spins(q);
        q->st = (int16_t)(6000 - (int)((1.0f - f) * -2.0f));
        if (++n > 1) return;
    }
}
/* FUN_001DDD80 (pool B): a foot leaving the ground (low 3 frames ago, high
 * now) on floor 8 sheds up to 3 at the foot, flung by its motion */
static void petal_shed(const float *pos, const float *d)
{
    int i, n = 0;
    if (doa2u_stage_floor_type(D2S_MIYAMA, 0, pos[0], pos[2]) != 8) return;
    for (i = N_PET_A; i < N_PET_A + N_PET_B; i++) {
        Petal *q = &s_pet[i];
        if (q->st >= 1) continue;
        q->p[0] = (rndf() - 0.5f) * 0.1f + pos[0];
        q->p[2] = (rndf() - 0.5f) * 0.1f + pos[2];
        q->p[1] = pos[1] - (rndf() * 0.3f + 0.1f) - 1.0f;
        q->rx = (int16_t)(d2s_fx_rand() << 1);
        q->ry = (int16_t)(d2s_fx_rand() << 1);
        memcpy(q->v, d, 12);
        if ((int)d2s_fx_rand() % 20 == 0) {
            q->v[0] = clampf(q->v[0], 0.05f); if (q->v[1] > 0.06f) q->v[1] = 0.06f; q->v[2] = clampf(q->v[2], 0.05f);
        } else {
            q->v[0] = clampf(q->v[0], 0.03f); if (q->v[1] > 0.025f) q->v[1] = 0.025f; q->v[2] = clampf(q->v[2], 0.03f);
        }
        q->g = (rndf() * 0.7f + 0.3f) * -0.0002f;
        q->damp = rndf() * 0.1f + 0.85f;
        petal_spins(q);
        q->st = (int16_t)((int)d2s_fx_rand() % 5 + 6000);
        if (++n > 2) return;
    }
}
/* MiyamaSpring_SpawnKickedPetals 0x1DE0D0 (the newest trail entry against
 * the oldest; 3 frames back for the lift) */
static void petals_spawn(void)
{
    int f, k, h = s_foot_h;
    for (f = 0; f < 2; f++) {
        if (!d2s_fighter_shown(f)) continue;
        for (k = 0; k < 6; k++) {
            const Foot *e = &s_foot[f][k][h], *o = &s_foot[f][k][(h + 1) % N_TRAIL];
            float d[3];
            if (!o->valid || !e->valid) continue;
            if (!e->low) {
                const Foot *m = &s_foot[f][k][(h + 7) % N_TRAIL];
                if (!m->low) continue;
                d[0] = e->p[0] - m->p[0]; d[1] = e->p[1] - m->p[1]; d[2] = e->p[2] - m->p[2];
                petal_shed(e->p, d);
            } else if (e->dist > 0.5f) {
                d[0] = clampf(e->p[0] - o->p[0], 0.05f);
                d[2] = clampf(e->p[2] - o->p[2], 0.05f);
                d[1] = e->p[1] - o->p[1];
                if (d[1] <= 0.0f) { if (-0.075f < d[1]) d[1] = -0.075f; }
                else if (d[1] > 0.05f) d[1] = 0.05f;
                d[1] *= s_spr_dy[k];
                petal_kick(e->p, d, k);
            }
        }
    }
}
/* MiyamaSpring_ProcessPetals 0x1DC200 */
static void petals_move(void)
{
    int i;
    for (i = 0; i < N_PET_A + N_PET_B; i++) {
        Petal *q = &s_pet[i];
        const float *w;
        float h;
        if (q->st < 0) continue;
        if (q->st >= 6000) { q->st--; continue; }
        w = s_hist[q->delay < N_HIST ? q->delay : 0];
        q->p[0] += w[0] + q->v[0];
        q->p[1] += q->v[1];
        q->p[2] += w[2] + q->v[2];
        h = d2s_ground_height(q->p[0], q->p[2]) - 0.98f;
        q->v[1] += q->g;
        if (q->v[1] > 0.0f) q->v[1] *= q->damp;
        q->v[0] *= q->damp; q->v[2] *= q->damp;
        if (h <= q->p[1]) { q->rx = (int16_t)(q->rx + q->drx); q->ry = (int16_t)(q->ry + q->dry); }
        else { q->p[1] = h; q->st = -1; }
    }
}
/* MiyamaSpring_DrawPetals 0x1DC450: stage * T * RotY * RotX * 0.75, by
 * group with the objects 0x746B78 (DOA2U instances them, 0x287F10 mode 2) */
static void petals_draw(void)
{
    int g, i;
    d2s_set_blend(0x302, 0x303);
    for (g = 0; g < 3; g++)
        for (i = 0; i < N_PET_A + N_PET_B; i++) {
            const Petal *q = &s_pet[i];
            if (q->grp != g || q->st <= 0) continue;
            at_stage();
            d2s_w_translate(q->p[0], q->p[1], q->p[2]);
            d2s_w_rot_y((uint32_t)(int32_t)q->ry);
            d2s_w_rot_x((uint32_t)(int32_t)q->rx);
            d2s_w_scale3(0.75f, 0.75f, 0.75f);
            opaque(s_spr_petal[g]);
        }
    at_stage();
}

/* MiyamaSpring_DrawScenery 0x1DCDB0 (cutscene 0x38's sky swap left out) */
static void spr_obj(uint32_t id, int fade_i, int fade_mode)
{
    float a = fade_mode ? fade(fade_i) : 1.0f;
    if (a < 1.0f) faded(id, a); else opaque(id);
}
static void spring_scenery(void)
{
    const uint16_t *t;
    int i;
    d2s_set_blend(0x302, 0x303);
    at_stage();
    opaque(0x51);
    if ((t = (const uint16_t *)xb(X_SPR_TAB1, 35u * 6u)) != NULL)
        for (i = 0; i < 35; i++, t += 3) spr_obj(t[0], (int16_t)t[1], t[2] == 2 || t[2] == 3);
    at_stage();
    if ((t = (const uint16_t *)xb(X_SPR_TAB2, 19u * 6u)) != NULL)
        for (i = 0; i < 19; i++, t += 3) {
            if (t[2] == 4 || t[2] == 5) {
                at_stage(); d2s_w_rot_y(s_turn[t[2] - 4]); opaque(t[0]); at_stage();
            } else spr_obj(t[0], (int16_t)t[1], t[2] == 2);
        }
    if ((t = (const uint16_t *)xb(X_SPR_TAB3, 37u * 6u)) != NULL)
        for (i = 0; i < 37; i++, t += 3) {
            if (t[2] == 6) {
                d2s_set_blend(0x302, 0x303);
                if (-5.0f < d2s_eye[2] || 0xAAA < (int32_t)d2s_pitch) opaque(t[0]);
            } else spr_obj(t[0], (int16_t)t[1], t[2] == 2 || t[2] == 3);
        }
    at_stage();
    opaque(0x60);
}
static void spring_create(void)   /* CreateStageWork 0x1D9B00 (Tengu's pool left out) */
{
    int16_t fl[6] = { 0 };
    int i;
    rope_setup();
    doa2u_xbe_read(X_SPR_FLAGGED, fl, 12);
    for (i = 0; i < 6; i++) d2s_fx_render_flags(d2s_obj_at((uint32_t)fl[i]), 1, 0);
    d2s_fx_render_flags(d2s_obj_at(0x67), 1, 0);
    d2s_fx_render_flags(d2s_obj_at(0x68), 1, 0);
    for (i = 7; i <= 9; i++) d2s_fx_render_flags(d2s_obj_at((uint32_t)i), 1, 0);
    for (i = 7; i <= 9; i++) scale_spheres(d2s_obj_at((uint32_t)i), 50.0f);
    scale_spheres(d2s_obj_at(0xBF), 5.0f);
    s_obj3_r = d2s_obj_at(7) ? MEMF(d2s_obj_at(7) + 0x5Cu) : 0.0f;
}
/* Init 0x1DE370's spring part (the cutscene particles 0x1DADD0 / 0xE33A20
 * and the cutscene 0x54 path 0x1DB8F0 left out) */
static void spring_init(void)
{
    scatter_setup();
    chains_init();
    foot_reset();
    petals_reset();
}
static int spring_load(void)
{
    uint32_t p;
    int i;
    if (!xb(X_SPR_TAB1, 35u * 6u) || !xb(X_SPR_TAB2, 19u * 6u) || !xb(X_SPR_TAB3, 37u * 6u) || !xb(X_SPR_26, 7u * 36u) ||
        !xb(X_SPR_CLUMPS, N_CLUMP * 8u) || !xb(X_SPR_ITEMS, 56) || !xb(X_SPR_IOFF, 72) || !xb(0x746370u, 0x278u) ||
        !doa2u_xbe_read(X_SPR_BONES, s_spr_bone, 12) || !doa2u_xbe_read(X_SPR_DY, s_spr_dy, 24) ||
        !doa2u_xbe_read(X_SPR_R, s_spr_r, 24) || !doa2u_xbe_read(X_SPR_PETALS, s_spr_petal, 12)) return 0;
    for (s_nchain = 0; s_nchain < N_CHAIN; s_nchain++) {
        if (!doa2u_xbe_read(X_SPR_CHAINS + 4u * (uint32_t)s_nchain, &p, 4) || !p) break;
        if (!chain_load(&s_chain[s_nchain], p)) return 0;
    }
    for (i = 0; i < 3; i++) if (s_spr_petal[i] > 0x27Fu) return 0;
    return s_nchain > 0;
}
/* UpdateAndDraw 0x1DE4D0 (cutscenes 0x45 / 0x54 and Tengu's parts left out) */
static void spring_draw(int live)
{
    int i;
    if (live) foot_record();   /* in MiyamaSpring_SwapCutsceneTextures 0x1DCCE0 */
    if (live) {                /* FUN_001DA7A0 */
        int paused = MEM8(A_PAUSED) == 1;
        s_turn[0] = (s_turn[0] + 2u) & 0xFFFFu; s_turn[1] = (s_turn[1] + 5u) & 0xFFFFu;
        for (i = 0; i < s_nchain; i++) chain_update(&s_chain[i], paused);
    }
    spring_scenery();
    instances(X_SPR_26, 7, 0x26, 0, 1.0f);     /* FUN_001DA720 */
    d2s_set_blend(0x302, 1);                   /* FUN_001D9C80 */
    at_stage();
    opaque(0x67); opaque(0x68);
    d2s_set_blend(0x302, 0x303);
    rope_update(live);
    rope_deform();
    rope_draw();
    /* extra effect 3 (FUN_001DE470), after the fighters: the scatter, the
     * rope faded (rope_draw), the petals */
    scatter_draw();
    if (live) { petals_spawn(); petals_move(); }
    petals_draw();
}

static const uint32_t *season_fog(void);
/* ── winter (MiyamaWinter_*: Init 0x1E2F80, UpdateAndDraw 0x1E3210,
 * CreateStageWork 0x1E01A0) ──────────────────────────────────────────── */
#define X_WIN_TAB1   0x746BA8u   /* 0x52 x {u16 object, s16 fade, u16 mode, s16 sway, x, y, z} */
#define X_WIN_TAB2   0x747210u   /* 0x15 */
#define X_WIN_TAB3   0x7473B8u   /* 0x28 */
#define X_WIN_13     0x7476D8u   /*  7 x {x, y, z, i32 rx, ry, rz, sx, sy, sz}: object 0x13 */
#define X_WIN_FOG    0x7477DCu   /* the fog's r, g, b, start, end */
#define X_WIN_SNOWO  0x7477F8u   /* the snowfall's points: 6 x 4 groups x {x, y, z, w} */
#define X_WIN_SPRAY  0x747980u   /* CreateSnowSprayPool's config */
#define X_WIN_DEFORM 0x747990u   /* CreateDeformGround's config */
#define N_WFLAKE 300
#define N_WSNOW  (N_WFLAKE * 24)
uint32_t xbox_HeapAllocHigh(uint32_t size, uint32_t alignment);
static uint16_t s_wfog_ph[4];    /* 0xE33C24, 28, 2C, 30 (never reset) */
static uint16_t s_wsway_ph[4];   /* 0xE33C34, 38, 3C, 40 (never reset) */
static int s_deform_ok;

/* MiyamaWinter_AnimateFog 0x1DE850: the stage's fog, its colour between
 * 0x7477DC and (172, 183, 207) on two sines, its start pulled in by two
 * more (the phases move unless paused; DOA2U's cutscene branch keeps the
 * fog as it is) */
static void winter_fog(int live)
{
    const uint32_t *row = season_fog();
    float wf[5] = { 0 }, s, t, c[3], st;
    int paused = MEM8(A_PAUSED) == 1, i;
    if (!row || !doa2u_xbe_read(X_WIN_FOG, wf, 20)) return;
    memcpy(s_fog, row, sizeof s_fog);
    if (live && !paused) { s_wfog_ph[3] = (uint16_t)(s_wfog_ph[3] + 0x48); s_wfog_ph[2] = (uint16_t)(s_wfog_ph[2] + 0x7F); }
    s = (d2s_fx_sin16(s_wfog_ph[3]) * 0.75f + d2s_fx_sin16(s_wfog_ph[2]) * 0.25f + 1.0f) * 0.5f;
    t = 1.0f - s;
    c[0] = wf[0] * s + t * 172.0f; c[1] = wf[1] * s + t * 183.0f; c[2] = wf[2] * s + t * 207.0f;
    if (live && !paused) { s_wfog_ph[1] = (uint16_t)(s_wfog_ph[1] + 0x2D8); s_wfog_ph[0] = (uint16_t)(s_wfog_ph[0] + 0x4FA); }
    st = (d2s_fx_sin16(s_wfog_ph[1]) - 1.0f) * 150.0f + (d2s_fx_sin16(s_wfog_ph[0]) - 1.0f) * 100.0f + wf[3];
    for (i = 0; i < 3; i++) memcpy(&s_fog[2 + i], &c[i], 4);
    memcpy(&s_fog[5], &st, 4); memcpy(&s_fog[6], &wf[4], 4);
    d2s_apply_fog(s_fog);
}

/* MiyamaWinter_DrawScenery 0x1E02D0: three tables; entries with a sway
 * flag at stage * T(x, y, z) * a shear (y into x / z) from two sines per
 * column of 8 */
static float s_sway[2][8];
static void winter_zbias(uint32_t v) { PUSH32(esp, v); PUSH32(esp, 0); sub_001DE390(); }   /* D3DDevice_SetRenderState_ZBias */
static void winter_table(uint32_t va, int n, int tab)
{
    const uint8_t *e = xb(va, (uint32_t)n * 20u);
    int i;
    if (!e) return;
    at_stage();
    for (i = 0; i < n; i++, e += 20) {
        uint16_t obj, mode; int16_t fi, sway;
        float a;
        memcpy(&obj, e, 2); memcpy(&fi, e + 2, 2); memcpy(&mode, e + 4, 2); memcpy(&sway, e + 6, 2);
        if (sway) {
            float p[3], *m;
            int k;
            memcpy(p, e + 8, 12);
            d2s_w_translate(p[0], p[1], p[2]);
            m = d2s_w.m;   /* MultiplyWorkMatrixRH: the shear before the work matrix */
            for (k = 0; k < 4; k++) m[4 + k] += s_sway[0][i & 7] * 0.1f * m[k] + s_sway[1][i & 7] * 0.1f * m[8 + k];
        }
        if (tab != 2 && mode >= 5 && mode <= 7) mode = 0;   /* tables 1 and 3: the default */
        if (tab == 2 && mode == 4) mode = 0;
        switch (mode) {
        case 1: d2s_set_blend(0x302, 0x303); opaque(obj); break;
        case 2: d2s_set_blend(0x302, 1); opaque(obj); break;
        case 3: case 4:
            d2s_set_blend(0x302, 0x303);
            a = fade(fi);
            if (a < 1.0f) faded(obj, a); else opaque(obj);
            break;
        case 5:
            d2s_set_blend(0x302, 1);
            a = fade(fi);
            if (a < 1.0f) faded(obj, a); else opaque(obj);
            break;
        case 6: case 7: break;
        case 8:
            d2s_set_blend(0x302, 0x303);
            a = fade(fi);
            winter_zbias(1);
            /* DrawObjectEx(obj, 0x700, 1.0): routing row 7 (0x7B0288 + 7 *
             * 0x20) draws every material there and then, so the whole
             * object takes the bias. opaque() (0x17D900) queued the
             * alpha-word 1-3 materials to the flush, drawn at ZBias 0:
             * the z-fighting (2026-12-12) */
            if (1.0f <= a) d2s_draw_now(obj, 1.0f);
            winter_zbias(0);   /* DOA2U puts back its cached value; DOA3's stages run at 0 */
            break;
        default: d2s_set_blend(0x302, 0x303); opaque(obj); break;
        }
        if (sway) at_stage();
    }
}
static void winter_scenery(int live)
{
    int i;
    if (live && MEM8(A_PAUSED) != 1) {
        s_wsway_ph[3] = (uint16_t)(s_wsway_ph[3] + 0x17E); s_wsway_ph[2] = (uint16_t)(s_wsway_ph[2] + 0xDA);
        s_wsway_ph[1] = (uint16_t)(s_wsway_ph[1] + 0x4C); s_wsway_ph[0] = (uint16_t)(s_wsway_ph[0] + 0x2B);
    }
    for (i = 0; i < 8; i++) {
        uint16_t a = (uint16_t)(i * 0x2000);
        s_sway[0][i] = (d2s_fx_sin16((uint16_t)(a + s_wsway_ph[3])) - 1.0f) * 0.5f + (d2s_fx_sin16((uint16_t)(a + s_wsway_ph[2])) - 1.0f) * 0.3f;
        s_sway[1][i] = (d2s_fx_sin16((uint16_t)(a + s_wsway_ph[1])) - 1.0f) * 0.5f + (d2s_fx_sin16((uint16_t)(a + s_wsway_ph[0])) - 1.0f) * 0.3f;
    }
    winter_table(X_WIN_TAB1, 0x52, 1);
    winter_table(X_WIN_TAB2, 0x15, 2);
    winter_table(X_WIN_TAB3, 0x28, 3);
    d2s_set_blend(0x302, 0x303);
    at_stage();
}

/* the snowfall (MiyamaWinter_InitSnowfall 0x1E0AF0, _ProcessSnowfall
 * 0x1E0CF0, _ProcessSnowfallCameraJump 0x1E12D0 with 0x1E1200, _DrawSnowfall
 * 0x1DEAA0): 300 flakes round the camera, each 6 points in each of 4 groups
 * (world space), put back by White Storm's RespawnWhiteStormUpperSnowFlake
 * 0x1A5320 under y -0.5 (0x1DEA90); after a respawn groups 0 and 2 turn
 * with the age. DOA2U writes object 0xE's vertex buffer; here a buffer of
 * our own drawn as Koku An's (d2s_points_*) after the frame's last list. */
typedef struct { float p[3], v[3], home[3]; int32_t ang; int16_t age; } WFlake;
static WFlake s_wfl[N_WFLAKE];
static uint32_t s_wsnow_buf, s_wsnow_n;
static float s_wcam_t[3], s_wcam_e[3];
static void wsnow_respawn(WFlake *f)
{
    f->p[0] = f->home[0] + d2s_target[0] + 10.0f;
    f->p[1] = rndf() + f->home[1] + d2s_target[1];
    f->p[2] = f->home[2] + d2s_target[2];
    f->v[0] = -0.03f;
    f->v[1] = rndf() * 0.005f - 0.01f;
    f->age = 0;
    f->ang = ((int)d2s_fx_rand() % 3 + 1) * 0xFFFF;
    f->v[2] = -0.005f;
}
static void wsnow_init(void)
{
    int i;
    for (i = 0; i < N_WFLAKE; i++) {
        WFlake *f = &s_wfl[i];
        uint32_t a;
        float r, s, c;
        f->v[0] = -0.05f - (rndf() - 0.5f) * 0.05f;
        f->v[1] = rndf() * 0.005f - 0.03f;
        f->v[2] = rndf() * 0.001f - 0.005f;
        a = (d2s_fx_rand() & 0x7FFFu) << 1;
        r = rndf();
        d2s_sincos16(a, &s, &c);
        f->home[0] = s * r * 20.0f; f->home[1] = 3.0f; f->home[2] = c * r * 20.0f;
        f->p[0] = f->home[0] + d2s_eye[0];
        f->p[1] = rndf() * 5.0f;
        f->p[2] = f->home[2] + d2s_eye[2];
        f->ang = -1; f->age = 0x20;
    }
    memcpy(s_wcam_t, d2s_target, 12); memcpy(s_wcam_e, d2s_eye, 12);
    s_wsnow_n = 0;
}
/* CheckCameraJumped (target 5 or eye 12.5 in a frame) -> 0x1E1200: every
 * flake moved with the target (y by the ground under it), its age 0 */
static void wsnow_camera(void)
{
    float a[3] = { d2s_target[0] - s_wcam_t[0], d2s_target[1] - s_wcam_t[1], d2s_target[2] - s_wcam_t[2] };
    float b[3] = { d2s_eye[0] - s_wcam_e[0], d2s_eye[1] - s_wcam_e[1], d2s_eye[2] - s_wcam_e[2] };
    if (sqrtf(a[0] * a[0] + a[1] * a[1] + a[2] * a[2]) > 5.0f || sqrtf(b[0] * b[0] + b[1] * b[1] + b[2] * b[2]) > 12.5f) {
        float gy = d2s_ground_height(d2s_target[0], d2s_target[2]) - d2s_ground_height(s_wcam_t[0], s_wcam_t[2]);
        int i;
        for (i = 0; i < N_WFLAKE; i++) { s_wfl[i].p[0] += a[0]; s_wfl[i].p[1] += gy; s_wfl[i].p[2] += a[2]; s_wfl[i].age = 0; }
    }
    memcpy(s_wcam_t, d2s_target, 12); memcpy(s_wcam_e, d2s_eye, 12);
}
static void wsnow_frame(void)
{
    const float *off = (const float *)xb(X_WIN_SNOWO, 0x180);
    float *g[4];
    uint32_t n = 0;
    int i, j, k;
    if (!s_wsnow_buf || !off) return;
    for (k = 0; k < 4; k++) g[k] = (float *)XBOX_PTR(s_wsnow_buf + (uint32_t)k * (N_WSNOW / 4) * 16u);
    for (i = 0; i < N_WFLAKE; i++) {
        WFlake *f = &s_wfl[i];
        uint32_t col;
        float s = 0.0f, c = 1.0f;
        int turn = 0;
        if (f->p[1] < -0.5f) wsnow_respawn(f);
        col = f->age < 0x20 ? ((uint32_t)f->age << 26) | 0xFFFFFFu : 0xFFFFFFFFu;
        for (k = 0; k < 3; k++) f->p[k] += f->v[k];
        f->age = (int16_t)(f->age + 1);
        if (f->ang >= 0) {
            if (-0.075f < f->v[0]) f->v[0] -= 0.0007f;
            if (-0.03f < f->v[1]) f->v[1] -= 0.0003f;
            if (-0.005f < f->v[2]) f->v[2] -= 0.0001f;
            d2s_sincos16((uint32_t)(uint8_t)f->age << 8, &s, &c);
            s *= 0.5f;
            turn = 1;
        }
        for (j = 0; j < 6; j++)
            for (k = 0; k < 4; k++) {
                const float *o = off + j * 16 + k * 4;
                float *q = g[k] + (n / 4 + (uint32_t)j) * 4;
                if (turn && (k == 0 || k == 2)) {
                    q[0] = (c * o[0] - o[1] * s) + f->p[0];
                    q[1] = o[1] * c + s * o[0] + f->p[1];
                } else { q[0] = f->p[0] + o[0]; q[1] = o[1] + f->p[1]; }
                q[2] = o[2] + f->p[2];
                memcpy(&q[3], &col, 4);
            }
        n += 24;
    }
    s_wsnow_n = n;
}
/* 0x1DEAA0: the four groups as point sprites (stage textures 8, 9, 10,
 * 10), size 0.064, 2.5..15 by 0.62 / fov, scale A 0.5 B 0 C 1, no z writes */
static void wsnow_draw(void)
{
    static const uint32_t k_tex[4] = { 8, 9, 10, 10 };   /* 0xEAAD40, 44, 48, 48 */
    float f = d2s_point_scale();
    D2SPoints p;
    uint32_t n = s_wsnow_n / 4u, k;
    if (!s_wsnow_buf || !n) return;
    p.size = f * 0.064f; p.min = f * 2.5f; p.max = f * 15.0f;
    p.a = 0.5f; p.b = 0.0f; p.c = 1.0f;
    p.src = 0x302; p.dst = 0x303; p.tex_colour = 1;
    d2s_points_begin(&p);
    for (k = 0; k < 4; k++) d2s_points_draw(d2s_tex_at(k_tex[k]), s_wsnow_buf + k * (N_WSNOW / 4) * 16u, n);
    d2s_points_end();
}

static int spray_anywhere(int floor_type) { (void)floor_type; return 0; }   /* winter's ReturnZero */
static void winter_create(void)   /* CreateStageWork 0x1E01A0 (Tengu's pool, cutscene 0x74's block left out) */
{
    rope_setup();
    s_deform_ok = d2s_deform_setup(X_WIN_DEFORM) > 0;   /* CreateDeformGround */
    d2s_fx_render_flags(d2s_obj_at(0xD), 1, 0);          /* FUN_001DEDE0 */
    d2s_fx_render_flags(d2s_obj_at(1), 1, 0);
    d2s_fx_render_flags(d2s_obj_at(2), 1, 0);
}
static void winter_init(void)     /* Init 0x1E2F80's winter part */
{
    wsnow_init();
    d2s_fx_spray_create(0, X_WIN_SPRAY, spray_anywhere, 0);
    if (s_deform_ok) d2s_deform_reset();   /* FUN_00272060, StartDeformGroundRound */
}
static int winter_load(void)
{
    return xb(X_WIN_TAB1, 0x52u * 20u) && xb(X_WIN_TAB2, 0x15u * 20u) && xb(X_WIN_TAB3, 0x28u * 20u) &&
           xb(X_WIN_13, 7u * 36u) && xb(X_WIN_FOG, 20) && xb(X_WIN_SNOWO, 0x180) && xb(X_WIN_SPRAY, 12);
}
/* UpdateAndDraw 0x1E3210 (cutscene 0x74 and Tengu's parts left out; the
 * light save / restore around the frame 0xE33AA8 changes nothing in a
 * fight) */
static void winter_draw(int live)
{
    int run = live && MEM8(A_PAUSED) != 1;
    winter_fog(live);
    if (run && s_deform_ok) d2s_deform_update();   /* ProcessDeformGroundFrame */
    winter_scenery(live);
    instances(X_WIN_13, 7, 0x13, 0, 1.0f);       /* FUN_001DE7D0 */
    if (live) { wsnow_camera(); wsnow_frame(); }
    if (run) d2s_fx_spray_frame();                /* ProcessSnowSprayFrame */
    rope_update(live);
    rope_deform();
    rope_draw();
    /* extra effect 3 (FUN_001E30A0): the rope faded (rope_draw), the
     * snowfall (mi_late), the spray */
    d2s_fx_spray_draw();
    at_stage();
}

/* ── boot, the frame ──────────────────────────────────────────────────── */
static int tables_load(void)
{
    const uint8_t *f = xb(X_FADES, N_FADES * 16u), *ch = xb(X_CHAIN, 0xB0), *bo = xb(X_CHAIN_BONES, 12u * 12u);
    const uint8_t *g = xb(X_GLOWS, 12u * 16u);
    uint32_t params, rest;
    int i;
    if (!f || !ch || !bo || !g || !xb(X_TAB1, 240) || !xb(X_TAB2, 30) || !xb(X_TAB3, 78) || !xb(X_OBJ1F, 252) ||
        !xb(X_BOLTS, 0xB4) || !xb(X_FLICKER, 9) || !xb(X_FLASH_CURVE, 40) || !xb(X_FLAGGED, 64)) return 0;
    for (i = 0; i < N_FADES; i++) {
        const uint8_t *e = f + i * 16;
        memcpy(&s_fade[i].occ, e, 2); memcpy(&s_fade[i].min, e + 8, 4);
        s_fade[i].area = e[0xD]; s_fade[i].a = 1.0f; s_fade[i].clear = 1;
    }
    for (i = 0; i < 12; i++) memcpy(&s_glow_ph[i], g + i * 16 + 2, 2);
    for (i = 0; i < 3; i++) { s_fog_ph[i] = xi(X_FOG_PHASE + 4u * (uint32_t)i); s_fog_step[i] = xi(X_FOG_PHASE + 12u + 4u * (uint32_t)i); }
    memcpy(s_chain_pos, ch, 12); memcpy(&s_chain_ry, ch + 0xC, 4);
    memcpy(&params, ch + 0x14, 4);
    s_push = xf(X_CHAIN + 0xA8u); s_radius = xf(X_CHAIN + 0xACu);
    s_spacing = xf(params); s_k1 = xf(params + 4); s_k2 = xf(params + 8); s_damp = xf(params + 0xC);
    s_grav = xf(params + 0x10); s_nn = xi(params + 0x14); s_substeps = xi(params + 0x18); s_thresh = xf(params + 0x1C);
    rest = (uint32_t)xi(params + 0x20);
    if (s_nn < 3 || s_nn > N_NODES_MAX || s_spacing <= 0.0f || !doa2u_xbe_read(rest, s_rest, (uint32_t)s_nn * 16u)) return 0;
    for (i = 0; i < 12; i++) { memcpy(&s_bone_id[i], bo + i * 12, 4); memcpy(&s_bone_r[i], bo + i * 12 + 4, 4); memcpy(&s_bone_push[i], bo + i * 12 + 8, 4); }
    s_chain_stride[0] = (uint32_t)xi(X_CHAIN_STRIDE); s_chain_stride[1] = (uint32_t)xi(X_CHAIN_STRIDE + 4);
    return 1;
}

int mi_boot(void)
{
    if (!tables_load()) {
        fprintf(stderr, TAG " its tables could not be read from DOA2.xbe: the stage stays off\n");
        fflush(stderr);
        return 0;
    }
    s_season_ok[MI_DARK] = 1;
    /* fall: its tables and the lens flare (the files need the core's variant support) */
    if (xb(X_FALL_TAB1, 210) && xb(X_FALL_TAB2, 138) && xb(X_FALL_TAB3, 78) && xb(X_FALL_1E, 7u * 36u) &&
        xb(X_FALL_1D, 79u * 36u) && xb(X_FALL_LEAVES, 20) && xb(X_FALL_FOG, 32)) {
        s_flare_ok = d2s_fx_flare_init(&s_flare, X_FALL_SUNS, X_FALL_ELEMS, 0) > 0;
        s_season_ok[MI_FALL] = 1;
        s_kick_ok = doa2u_xbe_read(X_KICK_BONES, s_kick_bone, 12) && doa2u_xbe_read(X_KICK_DY, s_kick_dy, 24) &&
                    doa2u_xbe_read(X_KICK_R, s_kick_r, 24) && s_kick_r[0] > 0.0f;
    }
    s_season_ok[MI_SPRING] = spring_load();
    s_season_ok[MI_WINTER] = winter_load();
    if (s_season_ok[MI_WINTER]) s_wsnow_buf = xbox_HeapAllocHigh(N_WSNOW * 16u, 16);
    fprintf(stderr, TAG " ready: rope %d nodes (spacing %.3f, %d substeps), push %.4f / radius %.2f; seasons ported: dark%s%s%s\n",
            s_nn, s_spacing, s_substeps, s_push, s_radius, s_season_ok[MI_SPRING] ? ", spring" : "",
            s_season_ok[MI_FALL] ? ", fall" : "", s_season_ok[MI_WINTER] ? ", winter" : "");
    fflush(stderr);
    s_season = s_season_next = s_season_ok[MI_FALL] ? MI_FALL : (s_season_ok[MI_SPRING] ? MI_SPRING : MI_WINTER);
    s_ready = 1;
    return 1;
}

/* The season variant (MIYAMA_PORT.md, "Seasons: the core's part").
 * MI_DARK (boss storm) is kept in code but excluded from Stage Select and Random. */
int mi_season(void) { return s_season; }
int mi_season_ported(int season) { return season > MI_DARK && season < MI_SEASONS && s_season_ok[season]; }
unsigned mi_season_doa2u_id(int season) { return season >= 0 && season < MI_SEASONS ? k_season[season].id2u : 0x40u; }
const char *mi_season_name(int season) { return season >= 0 && season < MI_SEASONS ? k_season[season].name : "?"; }
/* the core, before it serves a load of stage 0x55: the season whose files
 * (xpr, env) it serves; an unported season falls back to fall */
static int s_slot_season[2] = { -1, -1 };
static unsigned s_created_epoch[2];
void mi_set_season(int season)
{
    s_season_next = mi_season_ported(season) ? season : MI_FALL;
    s_fog[0] = 0;
}

/* GetStageSurfaceType 0x14A4C0 by season: dark / fall StageProps_Count5
 * (5), spring StageSurfaceSE_MiyamaSpring 0x1D9C40 (floor value 8 -> 9,
 * else 5), winter StageSurfaceSE_Always8 0x1DE7B0 (8, snow) */
int mi_surface(float x, float z)
{
    switch (s_season) {
    case MI_SPRING: return doa2u_stage_floor_type(D2S_MIYAMA, 0, x, z) == 8 ? 9 : 5;
    case MI_WINTER: return 8;
    default: return 5;
    }
}

/* the season's light and fog rows (DOA2U's tables by its id: 0x6C9BF8 +
 * id * 0x140, 0x6C9318 + id * 0x20); dark's are the core's (registered id) */
static const uint32_t *season_lights(void)
{
    const D2SStageTables *t = d2s_tables(D2S_MIYAMA);
    if (s_season == MI_DARK) return t ? t->lights : NULL;
    return (const uint32_t *)doa2u_xbe_at(0x6C9BF8u + k_season[s_season].id2u * 0x140u, 0x140u);
}
static const uint32_t *season_fog(void)
{
    const D2SStageTables *t = d2s_tables(D2S_MIYAMA);
    if (s_season == MI_DARK) return t ? t->fog : NULL;
    return (const uint32_t *)doa2u_xbe_at(0x6C9318u + k_season[s_season].id2u * 0x20u, 0x20u);
}

/* Init (StageWorkReset: a new stage or round): dark 0x1D7840, fall 0x1D8BB0 */
static void stage_init(void)
{
    int i;
    s_fog[0] = 0;
    d2s_fx_srand(k_season[s_season].id2u);   /* the stage's randoms alike each round */
    for (i = 0; i < N_FADES; i++) { s_fade[i].a = 1.0f; s_fade[i].clear = 1; }
    memset(s_hist, 0, sizeof s_hist);               /* Miyama_ClearOffsetHistory */
    s_imp_f[0] = s_imp_f[1] = 0; s_imp_t[0] = s_imp_t[1] = 0;
    s_splat_was[0] = s_splat_was[1] = 0;
    d2s_fx_wind_reset(k_season[s_season].id2u);     /* StageWorkReset -> 0x26B300 */
    if (s_season == MI_DARK) lightning_reset();
    if (s_season == MI_FALL) fall_init();
    if (s_season == MI_SPRING) spring_init();
    if (s_season == MI_WINTER) winter_init();
    chain_matrix();
    rope_reset();
}
/* The KO replay's start: DOA2U's ResetStageFrameFlags 0x14C280 raises the
 * stage work's +0x87 when the battle state turns to REPLAY, which does not
 * run Init (StageWorkReset 0x14C4A0 runs it only on ResetStageData: a load,
 * a round), only each UpdateAndDraw's own +0x87 part:
 *  * fall: MiyamaFall_HandleKickedLeafReset 0x1D8B40 -> 0x1D8510, the kicked
 *    leaves and their trail (also while the replay runs backwards: mi_draw);
 *  * winter: UpdateAndDraw 0x1E3210 on +0x87, FUN_00273C90
 *    (ResetDeformGroundVertices: the snow as loaded, pressed again by the
 *    replayed fighters) and ClearSnowSprayPool 0x26F290 (called at 0x1E3308);
 *  * every season: Miyama_SimulateSpringChain 0x1D68F0 skips that frame;
 *    the Tengu whirl reset (not ported).
 * The impact slots, wind history, fades, lightning, falling leaves, petals,
 * foot trail, snowfall and chain objects carry on as DOA2U's do (ambient, or
 * the replay's records give them). One change for STAGE_IMPORT_GUIDE rule
 * 10: the rope starts the replay at rest (0x1D74A0) instead of carrying the
 * KO's swing into frames before the hit; the replayed impacts swing it. */
static void replay_reset(void)
{
    if (s_season == MI_FALL && s_kick_ok) kick_reset();
    if (s_season == MI_WINTER) { if (s_deform_ok) d2s_deform_reset(); d2s_fx_spray_clear(); }
    rope_reset();
    s_rope_hold = 1;
    if (d2s_test()) { fprintf(stderr, TAG " the KO replay starts (%s): DOA2U's +0x87 part\n", k_season[s_season].name); fflush(stderr); }
}
/* a flagged object's first material keeps the load's render flags (high
 * half 2): a fresh load (even at the same address) has 0 there */
static int needs_create(uint32_t xpr)
{
    uint32_t o = d2s_obj_at(s_season == MI_FALL ? 0x53u : s_season == MI_WINTER ? 0xDu : 0x27u);
    uint32_t g = s_season == MI_DARK ? d2s_obj_at(3) : s_season == MI_SPRING ? d2s_obj_at(7) : 0u;   /* a grown sphere */
    if (xpr != s_loaded_xpr) return 1;
    if (o && MEM32(o + 0x60u) && (MEM32(o + 0x68u) >> 16) != 2u) return 1;
    return g && MEMF(g + 0x5Cu) != s_obj3_r;
}

void mi_draw(int live)
{
    uint32_t slot = MEM8(A_STAGE_BANK_INDEX), xpr = MEM32(A_SLOT_FILES + slot * 12u);
    int fight = d2s_live_fight() || d2s_replay(), cut, reset;
    const uint32_t *fog;
    if (!xpr || !s_ready) return;
    d2s_camera_update();
    d2s_push_matrix();
    d2s_m_copy_from_guest(&d2s_world, A_WORLD_MATRIX);
    d2s_w = d2s_world;
    d2s_w_translate(0.0f, 1.0f, 0.0f);
    s_stage = d2s_w;   /* Miyama_LoadStageBaseMatrix 0x1DE7C0 */
    reset = d2s_take_reset(D2S_MIYAMA);
    {
        unsigned sl = slot & 1u, ep = d2s_slot_epoch(sl);
        int fresh_load = d2s_take_load(D2S_MIYAMA);
        if (fresh_load) { s_loaded_xpr = 0; s_slot_season[sl] = s_season_next; s_created_epoch[sl] = 0; }
        if (s_slot_season[sl] < 0) s_slot_season[sl] = s_season_next;
        s_season = s_slot_season[sl];
        if (ep != s_created_epoch[sl] || needs_create(xpr)) {   /* Lifecycle 1: a load (CreateStageWork), then Init */
            s_loaded_xpr = xpr;
            if (ep != s_created_epoch[sl]) {
                s_created_epoch[sl] = ep;
                if (s_season == MI_FALL) fall_create();
                else if (s_season == MI_SPRING) spring_create();
                else if (s_season == MI_WINTER) winter_create();
                else create_stage_work();
            }
            stage_init();
            fprintf(stderr, TAG " loaded: %s (DOA2U 0x%02X, slot %u)\n", k_season[s_season].name, k_season[s_season].id2u, sl);
            fflush(stderr);
        }
        else if (reset && d2s_replay()) replay_reset();   /* the KO replay's start (d2s.c replay_start) */
        else if (reset) stage_init();
    }
    if (!d2s_fx_wind_mine(k_season[s_season].id2u)) d2s_fx_wind_reset(k_season[s_season].id2u);
    if (s_season == MI_WINTER && !d2s_deform_mine(X_WIN_DEFORM)) s_deform_ok = d2s_deform_setup(X_WIN_DEFORM) > 0;   /* rollback.491: another stage took the shared ground (the Stage Select) */
    if (s_season == MI_WINTER && !d2s_fx_spray_mine(X_WIN_SPRAY)) d2s_fx_spray_create(0, X_WIN_SPRAY, spray_anywhere, 0);
    cut = camera_cut();
    chain_matrix();
    if (s_season == MI_FALL && s_kick_ok && d2s_replay() && d2s_time_step() < 0.0f) kick_reset();   /* 0x1D8B40: while the replay runs backwards (0x8A7ED4) */
    impacts_sync(live);   /* Miyama_SyncChainImpactState 0x1D73B0 */
    if (live && d2s_live_fight()) watch_splats();
    if (fight && live) update_fades(cut);   /* not in the menus (Stage Select reel): opaque there */
    wind_frame(live);
    if (s_season == MI_DARK) {
        lights_and_fog(live);
        glow_objects(live);
        object_tables();
        object_1f();
        scrolled_objects();
        if (live) { lightning_frame(); bolts_tick(); }
        bolts_draw();
        rope_update(live);
        rope_deform();
        rope_draw();
        /* extra effect 1 (0x1D3B80): objects 0x3E-0x43 after the fighters,
         * before their hair; extra effect 5's sky flash (0x1D7A30) last */
        d2s_set_blend(0x302, 0x303);
        at_stage();
        {
            uint32_t id;
            for (id = 0x3E; id <= 0x43; id++) first(id, 1.0f);
        }
        sky_flash();
    } else {
        const uint32_t *l = season_lights();
        if (l) d2s_apply_lights(l, 0);
        if ((fog = season_fog()) != NULL) { memcpy(s_fog, fog, sizeof s_fog); d2s_apply_fog(s_fog); }
        if (s_season == MI_FALL) fall_draw(live, cut);
        else if (s_season == MI_SPRING) spring_draw(live);
        else winter_draw(live);
    }
    if (d2s_test()) {
        static unsigned s_n;
        if (s_n++ % 600u == 0) {
            int i, nb = 0;
            for (i = 0; i < N_BOLTS; i++) nb += s_bolt[i].t != 0;
            fprintf(stderr, TAG " frame (%s): eye %.1f %.1f %.1f, wind %.2f, bolts %d, next %d / %d, rope %s, impacts %u %u\n",
                    k_season[s_season].name, d2s_eye[0], d2s_eye[1], d2s_eye[2], s_wind, nb, s_src_t[0], s_src_t[1],
                    s_rope_on ? "moving" : "still", s_imp_t[0], s_imp_t[1]);
            fflush(stderr);
        }
    }
    d2s_pop_matrix();
}

/* After the scene and the fighters (the core's late hook): dark's extra
 * effect 5 post glow (MiyamaDark_ApplyPostGlow 0x1D7730: SetStageGlowParams
 * {3, 3, 0.05, 0xE32650 = 0.3}, ApplyStageGlow); fall's extra effect 5,
 * the sun's lens flare (0x1D8CF0 -> 0x1D88F0, DrawLensFlare(0x7445C8,
 * 0x744578, 1)); winter's snowfall (extra effect 3, 0x1DEAA0: point
 * sprites, drawn here as Koku An's). */
void mi_late(void)
{
    if (!s_ready || d2s_drawn != D2S_MIYAMA + 1) return;
    if (s_season == MI_DARK) d2s_fx_glow(0.05f, 0.3f, 3u);
    else if (s_season == MI_FALL && s_flare_ok) {
        d2s_push_matrix();
        d2s_w = s_sun_m;
        s_flare.paused = MEM8(A_PAUSED) == 1;
        d2s_fx_flare_draw(&s_flare, 1.0f);
        d2s_pop_matrix();
    }
    else if (s_season == MI_WINTER) wsnow_draw();   /* extra effect 3's snowfall (0x1DEAA0) */
}
