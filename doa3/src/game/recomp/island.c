/* DOA2 Ultimate's Island (DOA2U stage 0x31) as DOA3 stage 0x54: the
 * stage's own code, a port of DOA2.xbe's Island (0x1672A0-0x16D000: the
 * update / draw 0x16CD40, its Init 0x16C510, its lifecycle 0x16CFE0) and
 * of the static initialisers that build its tables (0x3414A0-0x342B24).
 * Every table, constant and draw list is read from the player's DOA2.xbe
 * at run time (guide 0); nothing of DOA2U's data is in this source.
 * docs/STAGE_IMPORT_GUIDE.md section 22, docs/ISLAND_PORT.md.
 *
 * Spaces: DOA2U's fighter space is DOA3's world (the identity); the stage's
 * objects are drawn through s_stage (the world, then y + 1: DOA2U's
 * 0xE15100). DOA2U's BSS the static initialisers fill (0xE15000-0xE16600:
 * palms, fronds, coconut places, hammocks) is a host shadow here (s_bss). */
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
#include "island.h"

uint32_t xbox_HeapAllocHigh(uint32_t size, uint32_t alignment);

#define TAG "[ISLAND]"
#define DOA2U_ISLAND 0x31u

#define A_STAGE_BANK_INDEX D2S_VA(0xC59865u)   /* StageBankIndex: the slot being drawn */
#define A_SLOT_FILES       D2S_VA(0x5A0D70u)   /* per slot {xpr, dat, ?} */
#define A_WORLD_MATRIX     D2S_VA(0x5964B0u)
#define A_PAUSED           D2S_VA(0x5A27A0u)   /* 1 in the pause */
#define A_HURT_TYPES       D2S_VA(0x5A2818u)   /* DOA3: a fighter's 16 hurt sphere types {a, b}, 0x20 a fighter */
#define A_HURT_POS         D2S_VA(0x598C80u)   /* DOA3: their positions, 16 bytes each, 0x100 a fighter */
#define A_RINGS            D2S_VA(0x9BB908u)   /* DOA3's water module: 12 bone-height rings, 0xF8 each */

/* ── DOA2.xbe: Island's tables ─────────────────────────────────────────── */
#define X_DRAWLIST      0x6ECCB0u   /* g_awIsland_DrawList: the stage (ExecuteUnfadedDrawList) */
#define X_PARTLIST      0x6ECFD8u   /* g_awIsland_ParticleDrawList (extra effect 3) */
#define X_FADES         0x6ED068u   /* 8 fade entries, 0x38 each */
#define X_FADE_NEAR     0x6ED228u   /* 8 floats: an entry is near while the eye is above */
#define X_PALM_FADE_MAP 0x6ED248u   /* 6 u16: palm i's fade entry */
#define X_SCROLL_PAIRS  0x6ED2A0u   /* 5 x 2 u16 objects */
#define X_FLIP_TEX      0x6ED2B8u   /* u32[32] stage texture by frame */
#define X_FLIP_OBJS     0x6ED338u   /* u16[16] */
#define X_FLIP_TEX2     0x6ED358u   /* u32[32] for object 0x117 */
#define X_PALM_DESC     0x6ED420u   /* {u16 objects[16], +0x20 palms, +0x24 6, +0x28 frond groups, ..} */
#define X_PALM_SHADOWS  0x6ED4A0u   /* 6 {cam, u16 fade, u16 object} */
#define X_COCO_GROUPS   0x6ED620u   /* 6 {records, count} */
#define X_COCO_GROUP_ID 0x6ED650u   /* 6 bytes */
#define X_BIRD_PATHS    0x6ED658u   /* 2 x 0x34 */
#define X_BIRD_OBJS     0x6ED6C0u   /* 39 u16 */
#define X_SUN           0x6ED710u   /* the sun {x, y, z, w} */
#define X_FLARE_ELEMS   0x6ED720u   /* g_abIsland_LensFlareDesc: 14 x 0x18 */
#define X_CHAIN_IDS     0x6ED888u   /* 2 u32 */
#define X_GLINT_PTS     0x6ED950u   /* point params */
#define X_DROP_PTS      0x6ED96Cu
#define X_SPLASH_BONES  0x6ED988u   /* 6 bytes */
#define X_DROP_OBJS     0x6ED990u   /* u16[2] */
#define X_DROP_TEX      0x6ED994u   /* u16[2] */
#define X_LIGHTS_A      0x6ED998u   /* 4 x 0x50 */
#define X_LIGHTS_PALM   0x6EDAD8u   /* 4 x 0x50 */
#define X_FOG_B         0x6EDC18u
#define X_FOG_C         0x6EDC38u
#define X_FADE_INST     0x6EDC58u   /* group 2's fade list */
#define X_INST1_OBJS    0x6EDC68u   /* u16[6] */
#define X_INST0_OBJS    0x6EDC74u
#define X_INST1_IDX     0x6EDC80u   /* bytes */
#define X_INST0_IDX     0x6EDCC8u
#define X_GRID          0x6EDD10u   /* the hammock's wave grid / its chain desc */
#define X_SUNS          0x6EDDA0u   /* the flare's suns */
#define X_SHORE         0x6EDDF0u   /* 11 x {u16 obj x4, float k, ..} */
#define X_DEFORM        0x6EDEA0u   /* g_abIsland_DeformConfig */
#define X_COCO_DAMP     0x6EDEDCu   /* 1/3 */
#define X_SPRAY_CFG     0x6ED3F4u   /* g_abIsland_SprayConfig */
#define X_SPRAY_BLOCKS  0x7AE140u   /* Island's spray blocks */
#define X_SPRAY_KINDS   0x7AE19Cu
#define X_SPRAY_LINES   0x7ADF48u
#define X_SWAY          0x7912D0u   /* the palms' sway constants */
#define X_CHAIN_PARAMS  0x442CF8u
#define X_SHORE_K       0x6ED298u   /* {0.4, 0.6} */
#define X_GLINT_CIRCLES 0x6ED254u   /* 2 x {x, y, z, r} (Island_SpawnSunGlints reads them from 0x6ED260, the radius) */
#define X_INIT_FADE_PTS 0x16C510u   /* Island_Init: entry 0 / 1's sort points are immediates in its code */
#define X_SINIT         0x3414A0u   /* the static initialisers */
#define X_SINIT_END     0x342B25u

/* DOA2U's BSS the initialisers fill */
#define BSS_LO   0xE14000u
#define BSS_SIZE 0x3000u
#define B_PALMS   0xE15450u   /* 6 x 0x90 {matrix, +0x40 type, +0x50 the swayed matrix} */
#define B_CHAINS  0xE15FB0u   /* 2 x 0x70 */

static const void *xa(uint32_t va, uint32_t n) { return doa2u_xbe_at(va, n); }
static uint16_t xu16(uint32_t va) { const uint8_t *p = (const uint8_t *)xa(va, 2); return p ? (uint16_t)(p[0] | p[1] << 8) : 0xFFFFu; }
static uint32_t xu32(uint32_t va) { return doa2u_xbe_u32(va); }
static float xf(uint32_t va) { return doa2u_xbe_f32(va); }
static uint8_t xu8(uint32_t va) { const uint8_t *p = (const uint8_t *)xa(va, 1); return p ? p[0] : 0; }

/* ── state ─────────────────────────────────────────────────────────────── */
static uint8_t s_bss[BSS_SIZE];
static int s_ready;              /* isl_boot read the tables */
static D2SMat s_stage;           /* 0xE15100 */
static D2SMat s_bb;              /* 0xE14FF0: the camera billboard (yaw, -pitch) */
static float s_camdir[3];        /* 0xE15078 */
static D2SFx s_fx;               /* the fades (BuildFadeEntryTable(2, 0x6ED068, 8, ..)) */
static float s_fade_near[8];
static int32_t s_count;          /* 0xE150E0: the frame counter */
static int32_t s_palm_t, s_palm_t2;   /* 0x6ED450 / 0x6ED454 */
static D2SMat s_anchor[6];       /* 0xE154A0 + i * 0x90: palm i swayed */
static float s_lean[6][4];       /* 0xE153E8: the leaning trunks' tops */
static int s_slot;
static int s_live;               /* this frame moves the stage on */
static D2SFxFlare s_flare;
static int s_flare_ok;
static uint32_t s_pts_buf;       /* guest: point sprites (2000 x 16 bytes) */

static float *bss_f(uint32_t va) { return (float *)(s_bss + (va - BSS_LO)); }
static uint8_t *bss_p(uint32_t va) { return s_bss + (va - BSS_LO); }
static int in_bss(uint32_t va, uint32_t n) { return va >= BSS_LO && va + n <= BSS_LO + BSS_SIZE; }

/* ── matrices ──────────────────────────────────────────────────────────── */
static void mmul(const D2SMat *a, const D2SMat *b, D2SMat *o)   /* o = a * b (row vectors: a first) */
{
    D2SMat t;
    int i, j;
    for (i = 0; i < 4; i++)
        for (j = 0; j < 4; j++)
            t.m[i * 4 + j] = a->m[i * 4] * b->m[j] + a->m[i * 4 + 1] * b->m[4 + j] + a->m[i * 4 + 2] * b->m[8 + j] + a->m[i * 4 + 3] * b->m[12 + j];
    *o = t;
}
/* MultiplyWorkMatrixRH 0x285240: W = M * W */
static void w_rh(const D2SMat *m) { mmul(m, &d2s_w, &d2s_w); }
/* MultiplyWorkMatrixLH 0x285220 (MultiplyMatrices 0x285180): W's rows 0-2 =
 * M's 3x3 * W's rows 0-2; the translation row stays */
static void w_lh(const D2SMat *m)
{
    D2SMat t = d2s_w;
    int i, j;
    for (i = 0; i < 3; i++)
        for (j = 0; j < 4; j++)
            t.m[i * 4 + j] = m->m[i * 4] * d2s_w.m[j] + m->m[i * 4 + 1] * d2s_w.m[4 + j] + m->m[i * 4 + 2] * d2s_w.m[8 + j];
    d2s_w = t;
}
static void m_ident(D2SMat *m) { memset(m, 0, sizeof *m); m->m[0] = m->m[5] = m->m[10] = m->m[15] = 1.0f; }
static void m_from(D2SMat *m, const float *f) { memcpy(m->m, f, 64); }
static void at_stage(void) { d2s_w = s_stage; }
static float sin16(int32_t a) { return d2s_fx_sin16(a); }
static float cos16(int32_t a) { return d2s_fx_cos16(a); }
static unsigned rnd(void) { return d2s_fx_rand(); }
static float rndf(void) { return (float)(int)rnd() * 3.0517578e-05f; }
/* Core::Math::Trig::FixedAtan2(y, x): a 16-bit angle */
static int32_t atan16(float y, float x) { return (int32_t)(atan2((double)y, (double)x) * (32768.0 / 3.14159265358979)) & 0xFFFF; }
static int32_t ftol(float f) { return (int32_t)f; }

/* draws: DOA2U's DrawObjectEx(0x700, a) and its additive blend */
static void ex700(uint32_t id, float a) { d2s_draw_ex(id, 0x700, a); }
static void additive(uint32_t id, float a)
{
    if (a <= 0.0f) return;
    d2s_set_blend(0x302, 1);
    d2s_draw_ex(id, 0x700, a);
    d2s_set_blend(0x302, 0x303);
}
static uint16_t palm_obj(unsigned k) { return xu16(X_PALM_DESC + k * 2u); }

/* lights and fogs */
static void lights_base(void)
{
    const D2SStageTables *t = d2s_tables(D2S_ISLAND);
    if (t) d2s_apply_lights(t->lights, 0);
}
static void lights_set(uint32_t va)
{
    const uint32_t *src = (const uint32_t *)xa(va, 4u * 0x50u);
    if (src) d2s_apply_lights(src, 0);
}
static void fog_stage(void)
{
    const D2SStageTables *t = d2s_tables(D2S_ISLAND);
    if (t) d2s_apply_fog(t->fog);
}
static void fog_at(uint32_t va)
{
    const uint32_t *f = (const uint32_t *)xa(va, 32);
    if (f) d2s_apply_fog(f);
}

/* ── the static initialisers (0x3414A0-0x342B24) ──────────────────────────
 * MSVC's dynamic initialisers of Island's globals: work-matrix calls
 * (identity 0x283E50, translate 0x283FC0, rotations in radians about z / y
 * / x 0x285570 / 0x285450 / 0x285330, scale 0x283D30, copy to [ECX]
 * 0x283ED0) and stores. Run here on the bytes of DOA2.xbe into s_bss. */
static void rot_rad(int i, int j, float r)
{
    float s = sinf(r), c = cosf(r);
    int k;
    for (k = 0; k < 4; k++) {
        float ri = d2s_w.m[i * 4 + k], rj = d2s_w.m[j * 4 + k];
        d2s_w.m[i * 4 + k] = c * ri + s * rj;
        d2s_w.m[j * 4 + k] = c * rj - s * ri;
    }
}
static uint32_t rd32(const uint8_t *p) { return (uint32_t)p[0] | (uint32_t)p[1] << 8 | (uint32_t)p[2] << 16 | (uint32_t)p[3] << 24; }
static uint32_t sinit_load(uint32_t a) { if (in_bss(a, 4)) { uint32_t v; memcpy(&v, bss_p(a), 4); return v; } return xu32(a); }
static void sinit_store(uint32_t a, uint32_t v, unsigned n) { if (in_bss(a, n)) memcpy(bss_p(a), &v, n); }
static int sinit_run(void)
{
    uint32_t len = X_SINIT_END - X_SINIT, i, gpr[8] = { 0 }, xmm[8] = { 0 }, stk[64];
    const uint8_t *b = (const uint8_t *)xa(X_SINIT, len);
    int sp = 0, calls = 0;
    if (!b) return 0;
    memset(s_bss, 0, sizeof s_bss);
    m_ident(&d2s_w);
#define ARG(k) d2s_u2f(sp > (k) ? stk[sp - 1 - (k)] : 0u)
    for (i = 0; i < len; ) {
        const uint8_t *p = b + i;
        uint32_t left = len - i;
        if (p[0] == 0x68 && left >= 5) { if (sp < 64) stk[sp++] = rd32(p + 1); i += 5; }
        else if (p[0] == 0x6A && left >= 2) { if (sp < 64) stk[sp++] = (uint32_t)(int32_t)(int8_t)p[1]; i += 2; }
        else if (p[0] >= 0x50 && p[0] <= 0x57) { if (sp < 64) stk[sp++] = gpr[p[0] - 0x50]; i++; }
        else if (p[0] >= 0x58 && p[0] <= 0x5F) { if (sp > 0) gpr[p[0] - 0x58] = stk[--sp]; i++; }
        else if ((p[0] == 0xE8 || p[0] == 0xE9) && left >= 5) {
            uint32_t to = X_SINIT + i + 5u + rd32(p + 1);
            calls++;
            switch (to) {
            case 0x283E50u: m_ident(&d2s_w); break;
            case 0x283FC0u: d2s_w_translate(ARG(0), ARG(1), ARG(2)); break;
            case 0x283D30u: d2s_w_scale3(ARG(0), ARG(1), ARG(2)); break;
            case 0x285570u: rot_rad(0, 1, ARG(0)); break;
            case 0x285450u: rot_rad(2, 0, ARG(0)); break;
            case 0x285330u: rot_rad(1, 2, ARG(0)); break;
            case 0x283ED0u: if (in_bss(gpr[1], 64)) memcpy(bss_p(gpr[1]), d2s_w.m, 64); break;
            default:
                fprintf(stderr, TAG " static init: unknown call 0x%X at 0x%X\n", to, X_SINIT + i);
                return 0;
            }
            if (p[0] == 0xE9) sp = 0;   /* a tail jump: the function's end */
            i += 5;
        }
        else if (p[0] == 0x83 && p[1] == 0xC4 && left >= 3) { sp -= p[2] / 4; if (sp < 0) sp = 0; i += 3; }
        else if (p[0] >= 0xB8 && p[0] <= 0xBF && left >= 5) { gpr[p[0] - 0xB8] = rd32(p + 1); i += 5; }
        else if ((p[0] == 0x89 || p[0] == 0x8B) && (p[1] & 0xC7) == 0x05 && left >= 6) {
            uint32_t r = (p[1] >> 3) & 7, a = rd32(p + 2);
            if (p[0] == 0x89) sinit_store(a, gpr[r], 4); else gpr[r] = sinit_load(a);
            i += 6;
        }
        else if (p[0] == 0xA3 && left >= 5) { sinit_store(rd32(p + 1), gpr[0], 4); i += 5; }
        else if (p[0] == 0xA1 && left >= 5) { gpr[0] = sinit_load(rd32(p + 1)); i += 5; }
        else if (p[0] == 0xC7 && p[1] == 0x05 && left >= 10) { sinit_store(rd32(p + 2), rd32(p + 6), 4); i += 10; }
        else if (p[0] == 0x66 && p[1] == 0xC7 && p[2] == 0x05 && left >= 9) { sinit_store(rd32(p + 3), (uint32_t)(p[7] | p[8] << 8), 2); i += 9; }
        else if ((p[0] == 0x31 || p[0] == 0x33) && (p[1] & 0xC0) == 0xC0 && ((p[1] >> 3) & 7) == (p[1] & 7)) { gpr[p[1] & 7] = 0; i += 2; }
        else if (p[0] == 0xF3 && p[1] == 0xAB) {   /* REP STOSD */
            while (gpr[1]) { sinit_store(gpr[7], gpr[0], 4); gpr[7] += 4; gpr[1]--; }
            i += 2;
        }
        else if (p[0] == 0xF3 && p[1] == 0x0F && (p[2] == 0x10 || p[2] == 0x11) && (p[3] & 0xC7) == 0x05 && left >= 8) {
            uint32_t r = (p[3] >> 3) & 7, a = rd32(p + 4);
            if (p[2] == 0x10) xmm[r] = sinit_load(a); else sinit_store(a, xmm[r], 4);
            i += 8;
        }
        else if (p[0] == 0x0F && p[1] == 0x57 && (p[2] & 0xC0) == 0xC0) { xmm[(p[2] >> 3) & 7] = 0; i += 3; }
        else if (p[0] == 0xC3) { sp = 0; i++; }
        else if (p[0] == 0xCC || p[0] == 0x90) i++;
        else if (p[0] == 0x8D && p[1] == 0x24 && p[2] == 0x24) i += 3;   /* LEA ESP,[ESP] (padding) */
        else {
            fprintf(stderr, TAG " static init: unknown opcode %02X %02X at 0x%X\n", p[0], p[1], X_SINIT + i);
            return 0;
        }
    }
#undef ARG
    return calls > 300;
}

/* ── the fades (StageFx with Island's own pass split) ──────────────────── */
static void fx_call(uint32_t fn, D2SFxEntry *e, uint32_t arg);
/* Island_DrawSortedObjectsPass 0x1686E0: the 8 entries nearest first; an
 * entry is near while faded or the eye is above its height 0x6ED228 */
static void sorted_pass(int pass)
{
    int i;
    if (!s_fx.ok) return;
    for (i = 0; i < 8 && i < s_fx.n; i++) {
        int k = s_fx.order[i] & 63;
        D2SFxEntry *e = &s_fx.e[k];
        int near = e->alpha < 1.0f || (0.0f < s_fade_near[k] && s_fade_near[k] < d2s_eye[1]);
        if (!near == pass) { at_stage(); d2s_fx_sfx_list(&s_fx, e->list, e); }
    }
    at_stage();
}

/* ── the palms (0x169040 -> the shared tree draw 0x266120) ─────────────── */
static D2SMat palm_matrix(int i) { D2SMat m; m_from(&m, bss_f(B_PALMS + (uint32_t)i * 0x90u)); return m; }
static int palm_type(int i) { int32_t t; memcpy(&t, bss_p(B_PALMS + (uint32_t)i * 0x90u + 0x40u), 4); return t; }
/* the sway: palm i's swayed matrix (also the coconuts' anchor) */
static void palm_sway(int i)
{
    const int32_t *k = (const int32_t *)xa(X_SWAY, 0x24);
    D2SMat sway, palm = palm_matrix(i);
    int32_t t = s_palm_t;
    if (!k) return;
    m_ident(&sway);
    {
        float e4, e8, a, b;
        memcpy(&e4, &k[5], 4); memcpy(&e8, &k[6], 4);
        a = (sin16(k[4] * t) + 1.0f) * 0.5f * e8;
        b = (sin16(k[3] * t - (int32_t)palm.m[12] * k[1]) + 1.0f) * 0.5f * e4;
        sway.m[4] = b + a;   /* m21 */
    }
    d2s_w = s_stage;
    w_rh(&palm);
    w_rh(&sway);
    s_anchor[i] = d2s_w;
}
static void palm_draw(int i, const D2SFxEntry *e)
{
    const int32_t *k = (const int32_t *)xa(X_SWAY, 0x44);
    float a = e ? e->alpha : 1.0f;
    int type = palm_type(i), j;
    uint32_t grp, recs, n, t0, t1;
    uint16_t o;
    if (!k || type < 0 || type > 2) return;
    palm_sway(i);
    lights_set(X_LIGHTS_PALM);
    d2s_w = s_anchor[i];
    t0 = (uint32_t)k[11 + type];   /* 0x7912FC */
    t1 = (uint32_t)k[14 + type];   /* 0x791308 */
    if ((o = palm_obj(t0)) != 0xFFFFu) ex700(o, a);
    if ((o = palm_obj(t1)) != 0xFFFFu) ex700(o, a);
    grp = xu32(X_PALM_DESC + 0x28u) + (uint32_t)type * 8u;
    recs = xu32(grp); n = xu32(grp + 4);
    for (j = 0; j < (int)n && j < 32; j++) {
        uint32_t r = recs + (uint32_t)j * 0x50u, idx, obj, q;
        int32_t ang, rz;
        D2SMat fm;
        float bs[3], w[3];
        if (!in_bss(r, 0x50)) break;
        m_from(&fm, bss_f(r));
        memcpy(&idx, bss_p(r + 0x40u), 4);
        memcpy(&ang, bss_p(r + 0x44u), 4);
        d2s_w = s_anchor[i];
        w_rh(&fm);
        if (idx != 6 && idx != 11) continue;
        idx++;
        o = palm_obj(idx);
        obj = o != 0xFFFFu ? d2s_obj_at(o) : 0;
        if (!obj) continue;
        bs[0] = MEMF(obj + 0x50u); bs[1] = MEMF(obj + 0x54u); bs[2] = MEMF(obj + 0x58u) + 0.5f;
        d2s_to_world(&d2s_w, bs, w);
        rz = ftol(sin16(k[0] * s_palm_t - ftol((float)k[1] * w[0])) * (float)k[2]);
        d2s_w_rot_y((uint32_t)(-ang) & 0xFFFFu);
        d2s_w_rot_z((uint32_t)rz & 0xFFFFu);
        d2s_w_rot_y((uint32_t)ang & 0xFFFFu);
        for (q = 0; q < 4; q++) if ((o = palm_obj(idx + q)) != 0xFFFFu) ex700(o, a);
    }
    lights_base();
    at_stage();
}
/* Island_ComputeAnchorPoints 0x1690D0: the trunks' tops (0, 4.73, 1.64)
 * turned by each palm's rotation (the leaning palms' colliders) */
static void lean_init(void)
{
    int i;
    for (i = 0; i < 6; i++) {
        D2SMat m = palm_matrix(i);
        float v[3] = { 0.0f, 4.730012f, 1.64f };
        m.m[12] = m.m[13] = m.m[14] = 0.0f;
        d2s_to_world(&m, v, s_lean[i]);
        s_lean[i][3] = 0.0f;
    }
}

/* ── the hammocks (0x167CC0 / 0x169700 / 0x169780 / 0x16BC90) ───────────── */
typedef struct { uint16_t phase; float rot[3]; int32_t gust; float k; uint8_t on; } Chain;
static Chain s_chain[2];
static void chain_init(void)
{
    int i;
    for (i = 0; i < 2; i++) {
        memset(&s_chain[i], 0, sizeof s_chain[i]);
        s_chain[i].phase = (uint16_t)(i * 0xAA);
        s_chain[i].k = 1.0f;
        s_chain[i].on = 1;
    }
}
/* Island_UpdateSwayObject(0xE15FB0, 2) */
static void chain_update(void)
{
    const int32_t *p = (const int32_t *)xa(X_CHAIN_PARAMS, 13 * 4);
    float f[13];
    int i, ax;
    if (!p) return;
    memcpy(f, p, sizeof f);
    for (i = 0; i < 2; i++) {
        Chain *c = &s_chain[i];
        int32_t ph;
        if (!c->on) continue;
        if (p[7]) c->phase = (uint16_t)(((int32_t)c->phase + 1 + p[7]) % p[7]);
        ph = c->phase;
        for (ax = 0; ax < 3; ax++) {
            if (!p[ax]) continue;
            {
                float s = sin16((((ph % p[ax]) * 0x168) / p[ax]) * 0x10000 / 0x168);
                if (ax == 0) { float g = c->k - 1.0f; if (g < 0.0f) g = 0.0f; c->rot[0] = (g + f[3]) * s; }
                else c->rot[ax] = s * f[3 + ax];
            }
        }
        if (c->k == 1.0f && p[9] && (int)(rnd() % (unsigned)p[9]) == 0) c->gust = p[8];
        if (c->gust < 1) {
            c->k -= f[12];
            if (c->k < 1.0f) c->k = 1.0f;
        } else {
            c->gust--;
            c->k += f[11];
            if (c->k > f[10]) c->k = f[10];
        }
    }
}
static void chain_draw(int i, float a)
{
    D2SMat m;
    int32_t o4 = (int32_t)xu32(X_GRID + 4u), o8 = (int32_t)xu32(X_GRID + 8u);
    if (!s_chain[i].on) return;
    m_from(&m, bss_f(B_CHAINS + (uint32_t)i * 0x70u));
    d2s_w = s_stage;
    w_rh(&m);
    d2s_w_rot_y((uint32_t)(int32_t)(s_chain[i].rot[1] * 182.04445f) & 0xFFFFu);
    d2s_w_rot_x((uint32_t)(int32_t)(s_chain[i].rot[0] * 182.04445f) & 0xFFFFu);
    d2s_w_rot_z((uint32_t)(int32_t)(s_chain[i].rot[2] * 182.04445f) & 0xFFFFu);
    if (o4 != -1) ex700((uint32_t)o4, a);
    ex700((uint32_t)o8, a);
    at_stage();
}

/* ── the hammock's cloth (the wave grid 0x16AE50 / 0x1698A0 / 0x169980 /
 * 0x167EC0 on object 0x109's vertices) ─────────────────────────────────── */
typedef struct { uint16_t v[12]; float rec[10][3]; uint8_t nb[4]; int32_t ang; float h; } Cell;   /* 0x9C bytes in DOA2U */
static Cell *s_cells;
static int s_ncells, s_grid_ok;
static float s_grid_k = 1.0f;    /* desc [0x15] */
static int32_t s_grid_gust;      /* desc [0x16] */
static uint32_t s_grid_vb;       /* the vertex data (guest) */
static uint32_t s_grid_stride;
static int32_t gd(unsigned k) { return (int32_t)xu32(X_GRID + k * 4u); }
static float gdf(unsigned k) { return xf(X_GRID + k * 4u); }
static void grid_build(void)
{
    uint32_t obj = d2s_obj_at((uint32_t)gd(2)), vb = 0, ib = 0, nv, ni, data, idata, i;
    int cols = gd(4), rows = gd(5), stream = gd(0xB), maxv = 11, k;
    float cw = gdf(6), ch = gdf(7), mx = 1e7f, mz = 1e7f;
    s_grid_ok = 0;
    free(s_cells); s_cells = NULL;
    if (!obj || cols <= 0 || rows <= 0 || cols * rows > 250 || (stream != 0 && stream != 1)) return;
    nv = d2s_fx_stream_vb(obj, (unsigned)stream, &vb);
    ni = d2s_fx_stream_ib(obj, (unsigned)stream, &ib);
    if (!nv || !ni || !vb || !ib || nv > 0x10000u || ni > 0x40000u) return;
    data = MEM32(vb + 4u) & 0x03FFFFFFu;
    idata = MEM32(ib + 4u) & 0x03FFFFFFu;
    if (!data || !idata) return;
    s_grid_stride = stream == 0 ? 0x20u : 0x18u;
    s_ncells = cols * rows;
    s_cells = (Cell *)calloc((size_t)s_ncells + 1, sizeof(Cell));
    if (!s_cells) return;
    for (k = 0; k <= s_ncells; k++) s_cells[k].v[0] = 0xFFFFu;
    for (i = 0; i < nv; i++) {
        float x = MEMF(data + i * s_grid_stride), z = MEMF(data + i * s_grid_stride + 8u);
        if (x < mx) mx = x;
        if (z < mz) mz = z;
    }
    for (i = 0; i < ni; i++) {
        uint16_t vi = MEM16(idata + i * 2u);
        uint32_t va = data + (uint32_t)vi * s_grid_stride;
        float x, z;
        int cx, cz, c, n;
        if (vi >= nv) continue;
        x = MEMF(va); z = MEMF(va + 8u);
        cx = (int)((x - mx) / cw); cz = (int)((z - mz) / ch);
        c = cols * cz + cx;
        if (c < 0 || c >= s_ncells) continue;
        for (n = 0; n < maxv && s_cells[c].v[n] != 0xFFFFu; n++) if (s_cells[c].v[n] == vi) break;
        if (n >= maxv || s_cells[c].v[n] == vi || n == maxv - 1) continue;
        s_cells[c].v[n] = vi; s_cells[c].v[n + 1] = 0xFFFFu;
        s_cells[c].rec[n][0] = MEMF(va + 4u);
        s_cells[c].rec[n][1] = (x - mx) - (float)cx * cw;
        s_cells[c].rec[n][2] = (z - mz) - (float)cz * ch;
    }
    for (k = 0; k < 3; k++) s_cells[s_ncells].nb[k] = (uint8_t)s_ncells;
    { int cx, cz; for (cz = 0; cz < rows; cz++)
        for (cx = 0; cx < cols; cx++) {
            Cell *c = &s_cells[cz * cols + cx];
            for (k = 0; k < 3; k++) {
                int nx = cx, nz = cz;
                if (k == 0) nx = cx - 1; else if (k == 1) nx = cx + 1; else nz = cz - 1;
                c->nb[k] = (uint8_t)((nx >= 0 && nx <= cols - 1 && nz >= 0 && nz <= rows - 1) ? cols * nz + nx : s_ncells);
            }
        } }
    s_grid_vb = data;
    s_grid_ok = 1;
}
static void grid_reset(void)
{
    int c, n;
    s_grid_k = 1.0f;   /* Island_InitPathAnimStates: 0x6EDD64 = 1, 0x6EDD68 = 0 */
    s_grid_gust = 0;
    if (!s_grid_ok) return;
    for (c = 0; c < s_ncells; c++) {
        s_cells[c].ang = 0; s_cells[c].h = 0.0f;
        for (n = 0; n < 10 && s_cells[c].v[n] != 0xFFFFu; n++)
            MEMF(s_grid_vb + (uint32_t)s_cells[c].v[n] * s_grid_stride + 4u) = s_cells[c].rec[n][0];
    }
}
static void grid_wave(void)
{
    int cols = gd(4), rows = gd(5), r0 = gd(0), col, row;
    float k7 = gdf(7), kc = gdf(0xC), kd = gdf(0xD), ke = gdf(0xE);
    int32_t kf = gd(0xF);
    for (col = 0; col < cols; col++) {
        int32_t prev_ang = 0;
        float prev_h = gdf(9), f;
        for (row = r0; row < rows; row++) {
            Cell *c = &s_cells[cols * row + col];
            if (row == 0) f = 0.0f;
            else if (r0 == row) f = (float)row * k7;
            else f = k7;
            c->ang = ftol(sin16(ftol(((float)(kf * col - s_count) + (float)row * ke) * kc)) * kd * s_grid_k);
            c->h = sin16(prev_ang) * f + prev_h;
            prev_ang = c->ang; prev_h = c->h;
        }
    }
    if (s_grid_k == 1.0f && gd(0x11) && (int)(rnd() % (unsigned)gd(0x11)) == 0) s_grid_gust = ftol((float)gd(0x10) + 0.5f);
    if (s_grid_gust < 1) {
        s_grid_k -= gdf(0x14);
        if (s_grid_k < 1.0f) s_grid_k = 1.0f;
    } else {
        s_grid_gust--;
        s_grid_k += gdf(0x13);
        if (s_grid_k > gdf(0x12)) s_grid_k = gdf(0x12);
    }
}
static void grid_update(void)
{
    int c, n;
    if (!s_grid_ok) return;
    if (s_live) grid_wave();
    for (c = 0; c < s_ncells; c++) {
        const Cell *me = &s_cells[c];
        for (n = 0; n < 10 && me->v[n] != 0xFFFFu; n++) {
            const float *r = me->rec[n];
            const Cell *a = me->nb[0] != s_ncells ? &s_cells[me->nb[0]] : me;
            const Cell *b = me->nb[1] != s_ncells ? &s_cells[me->nb[1]] : me;
            const Cell *d = me->nb[2] != s_ncells ? &s_cells[me->nb[2]] : b;
            float f0 = (a->h - me->h) * r[1] + me->h;
            float f1 = (d->h - b->h) * r[1] + b->h;
            MEMF(s_grid_vb + (uint32_t)me->v[n] * s_grid_stride + 4u) = (f1 - f0) * r[2] + f0 + r[0];
        }
    }
}

/* ── the coconuts (0x169250 / 0x16C840 / 0x16B2F0 / 0x169540 / 0x169380) ── */
typedef struct {
    float loc[3];
    int8_t grp, idx, attached, target, launched, landed;
    int8_t fell;      /* prev holds a place of this round's fall (released here; the replay's fallback) */
    int16_t timer;
    float pos[4], vel[4], prev[4];
} Coco;
static Coco s_coco[12];
static int s_ncoco;
static uint32_t coco_rec(int grp, int idx) { return xu32(X_COCO_GROUPS + (uint32_t)grp * 8u) + (uint32_t)idx * 0x40u; }
/* FUN_00264F30 on DOA3's hurt spheres: the first of type {1, 1} (the head) */
static int head_pos(int f, float *o)
{
    int i;
    for (i = 0; i < 16; i++)
        if (MEM8(A_HURT_TYPES + (uint32_t)f * 0x20u + (uint32_t)i * 2u) == 1 && MEM8(A_HURT_TYPES + (uint32_t)f * 0x20u + (uint32_t)i * 2u + 1u) == 1) {
            uint32_t a = A_HURT_POS + ((uint32_t)f * 16u + (uint32_t)i) * 16u;
            o[0] = MEMF(a); o[1] = MEMF(a + 4u); o[2] = MEMF(a + 8u);
            return 1;
        }
    return 0;
}
static void head_or_bone(int f, float *o) { if (!head_pos(f, o)) d2s_bone_pos(f, 1, o); }
/* FUN_00266490: fighter f shown, not a replay, its head within r (x, z) of p */
static int near_head(int f, const float *p, float r)
{
    float h[3], dx, dz;
    if (f < 0 || f > 1 || !d2s_fighter_shown(f) || d2s_replay() || !head_pos(f, h)) return 0;
    dx = h[0] - p[0]; dz = h[2] - p[2];
    return dx * dx + dz * dz < r * r;
}
static void coco_init(void)
{
    int g, i, n = 0;
    memset(s_coco, 0, sizeof s_coco);
    for (g = 0; g < 6 && n < 12; g++) {
        int grp = xu8(X_COCO_GROUP_ID + (uint32_t)g), cnt = (int)xu32(X_COCO_GROUPS + (uint32_t)grp * 8u + 4u);
        for (i = 0; i < cnt && n < 12; i++, n++) {
            uint32_t r = coco_rec(grp, i);
            s_coco[n].grp = (int8_t)grp;
            s_coco[n].idx = (int8_t)i;
            if (in_bss(r, 0x40)) memcpy(s_coco[n].loc, bss_f(r + 0x30u), 12);
        }
    }
    s_ncoco = n;
    for (i = 0; i < 12; i++) {
        s_coco[i].attached = 1;
        s_coco[i].timer = -1;
        s_coco[i].target = -1;
        s_coco[i].launched = s_coco[i].landed = s_coco[i].fell = 0;
    }
}
/* Island_StartPropReaction 0x169310 */
static void coco_shake(int grp)
{
    int i;
    for (i = 0; i < 12; i++) {
        Coco *c = &s_coco[i];
        if (!c->attached || c->grp != grp) continue;
        c->launched = c->landed = 0;
        c->target = -1;
        c->timer = (int16_t)(1000 % 60 + 60);   /* 1000 % fps + fps */
        return;
    }
}
static void palm_top(int g, float *o) { D2SMat m = palm_matrix(g); o[0] = m.m[12]; o[1] = m.m[13]; o[2] = m.m[14]; }
/* Island_ReleasePropTowardFighter 0x16B2F0 */
static void coco_release(int k)
{
    Coco *c = &s_coco[k];
    const float *p0 = (const float *)(uintptr_t)XBOX_PTR(D2S_PLAYERS + 4u), *p1 = (const float *)(uintptr_t)XBOX_PTR(D2S_PLAYERS + 0x68u + 4u);
    float top[3], h[3];
    int f, grp = c->grp >= 0 && c->grp < 6 ? c->grp : 0;
    d2s_to_world(&s_anchor[grp], c->loc, c->pos);
    f = (c->pos[2] - p1[2]) * (c->pos[2] - p1[2]) + (c->pos[0] - p1[0]) * (c->pos[0] - p1[0]) <=
        (c->pos[2] - p0[2]) * (c->pos[2] - p0[2]) + (c->pos[0] - p0[0]) * (c->pos[0] - p0[0]);
    palm_top(grp, top);
    if (!near_head(f, top, 2.5f)) {
        f ^= 1;
        if (!near_head(f, top, 2.5f)) f = -1;
    }
    c->target = (int8_t)f;
    c->attached = 0;
    c->fell = 1;
    memcpy(c->prev, c->pos, 16);
    c->vel[1] = 0.0f;
    if (f < 0) { c->vel[0] = c->vel[2] = 0.0f; return; }
    head_or_bone(f, h);
    c->vel[0] = (h[0] - c->pos[0]) * 0.05f;
    c->vel[2] = (h[2] - c->pos[2]) * 0.05f;
}
/* Island_LaunchPropEntry 0x169540 */
static void coco_launch(Coco *c)
{
    float top[3];
    c->launched = 1;
    c->vel[1] = 0.0f;
    palm_top(c->grp, top);
    c->vel[0] = (top[0] - c->pos[0]) * 0.013888889f;
    c->vel[2] = (top[2] - c->pos[2]) * 0.013888889f;
    d2s_se_trigger(0x102u, c->pos);
}
/* FUN_00266550: a shown fighter's bone within 0.25 */
static int bones_near(const float *p)
{
    int f, b;
    for (f = 0; f < 2; f++) {
        if (!d2s_fighter_shown(f)) continue;
        for (b = 0; b < 15; b++) {
            float q[3], dx, dy, dz;
            d2s_bone_pos(f, b, q);
            dx = p[0] - q[0]; dy = p[1] - q[1]; dz = p[2] - q[2];
            if (dx * dx + dy * dy + dz * dz < 0.0625f) return f;
        }
    }
    return -1;
}
/* Island_UpdateProps 0x16C840 (live frames, not replays) */
static void coco_update(void)
{
    float damp = xf(X_COCO_DAMP);
    int i;
    for (i = 0; i < 12; i++) {
        Coco *c = &s_coco[i];
        if (c->attached) continue;
        if (c->target >= 0) {
            float top[3], h[3], v[2], d[2], l, dl;
            palm_top(c->grp, top);
            if (!near_head(c->target, top, 2.5f)) { c->vel[0] *= damp; c->vel[2] *= damp; c->target = -1; }
            if (c->target >= 0) {
                head_or_bone(c->target, h);
                v[0] = c->vel[0]; v[1] = c->vel[2];
                d[0] = h[0] - c->pos[0]; d[1] = h[2] - c->pos[2];
                l = sqrtf(v[0] * v[0] + v[1] * v[1]);
                dl = sqrtf(d[0] * d[0] + d[1] * d[1]);
                if (dl > 0.0f) { c->vel[0] = d[0] * l / dl; c->vel[2] = d[1] * l / dl; }
            }
        }
        if (c->target < 0 && !c->launched && !c->landed && bones_near(c->pos) != -1) coco_launch(c);
        c->pos[0] += c->vel[0]; c->pos[1] += c->vel[1]; c->pos[2] += c->vel[2];
        memcpy(c->prev, c->pos, 16);
        {
            float g = d2s_ground_height(c->pos[0], c->pos[2]);
            if (g < c->pos[1]) c->vel[1] += -0.006f;
            else {
                c->pos[1] = g;
                c->vel[0] = c->vel[1] = c->vel[2] = 0.0f;
                c->target = -1;
                if (!c->landed) d2s_se_trigger(0x103u, c->pos);
                c->landed = 1;
            }
        }
    }
    for (i = 0; i < 12; i++) {
        Coco *c = &s_coco[i];
        if (c->timer >= 0) c->timer--;
        if (c->timer == 0) coco_release(i);
    }
}
/* Island_DrawProps 0x169380: object 0xD8, with its palm's fade */
static void coco_draw(void)
{
    int i;
    s_fx.opaque_mode = 1;   /* DAT_00e56ed0 = 1 through UpdateAndDraw */
    for (i = 0; i < 12; i++) {
        const Coco *c = &s_coco[i];
        uint16_t fe = xu16(X_PALM_FADE_MAP + (uint32_t)c->grp * 2u);
        D2SFxEntry one, *e = &one;
        D2SMat rec;
        uint32_t r = coco_rec(c->grp, c->idx);
        if (!in_bss(r, 0x40)) continue;
        m_from(&rec, bss_f(r));
        memset(&one, 0, sizeof one);
        one.occ = 0xFFFFu; one.alpha = 1.0f; one.enabled = 1;
        if (fe != 0xFFFFu && c->attached && fe < (uint16_t)s_fx.n) e = &s_fx.e[fe];
        if (!c->attached) {
            m_ident(&d2s_w);
            d2s_w_translate(c->pos[0], c->pos[1] + 0.1f, c->pos[2]);
            w_lh(&s_anchor[c->grp & 7]);
            w_lh(&rec);
        } else {
            d2s_w = s_anchor[c->grp & 7];
            w_rh(&rec);
        }
        d2s_fx_draw_prop(&s_fx, 0xD8u, e, e->alpha);
    }
    s_fx.opaque_mode = 0;
    at_stage();
}
/* the props interface: the 6 trunks (Island_GetPropCollider 0x169190) on
 * DOA3's collider: the leaning ones (type 1) as DOA3's Beach gives its own
 * (+0x24 = 1, the trunk's top at +0x28) */
static int isl_prop_count(void) { return d2s_current() == D2S_ISLAND && s_ready ? 6 : -1; }
static int isl_prop_collider(unsigned i, uint32_t out)
{
    D2SMat m;
    float x, z;
    if (i >= 6) return 0;
    m = palm_matrix((int)i);
    x = m.m[12]; z = m.m[14];
    MEMF(out + 0x00) = x;
    MEMF(out + 0x04) = d2s_ground_height(x, z);
    MEMF(out + 0x08) = z;
    MEMF(out + 0x10) = 0.3f;
    MEMF(out + 0x14) = 7.0f;
    MEMF(out + 0x18) = 0.3f;
    if (palm_type((int)i) == 1) {
        MEM32(out + 0x24) = 1;
        MEMF(out + 0x28) = s_lean[i][0];
        MEMF(out + 0x2C) = s_lean[i][1];
        MEMF(out + 0x30) = s_lean[i][2];
    } else {
        MEM32(out + 0x24) = 0;
        MEMF(out + 0x28) = 0.0f;
        MEMF(out + 0x2C) = 7.0f;
        MEMF(out + 0x30) = 0.0f;
    }
    return 1;
}
static void isl_prop_impact(unsigned i, unsigned f)
{
    (void)f;
    if (i < 6 && !d2s_fx_menu_backdrop() && d2s_live_fight()) coco_shake((int)i);   /* not in cutscenes / the menu */
    if (d2s_test()) { fprintf(stderr, TAG " palm %u hit (fighter %u)\n", i, f); fflush(stderr); }
}
const D2SProps isl_props = { isl_prop_count, isl_prop_collider, NULL, isl_prop_impact, 0u };
/* DOA2U's head hit (0x14A490 -> Island_TryLaunchPropForFighter 0x16BC10):
 * a falling coconut that reached its fighter's head. The reach is DOA3's
 * Beach's (0x3 at its head sphere: gameplay is DOA3's, guide 0.1); DOA2U's
 * 0.25 is not used. */
#define HEAD_R 0.3f
int isl_head_hit(int f)
{
    int i;
    if (!s_ready || !s_ncoco || d2s_current() != D2S_ISLAND) return 0;
    for (i = 0; i < 12; i++) {
        Coco *c = &s_coco[i];
        float h[3], dx, dy, dz;
        if (c->attached || c->launched || c->landed || c->target != f) continue;
        if (!head_pos(f, h)) return 0;
        dx = h[0] - c->pos[0]; dy = h[1] - c->pos[1]; dz = h[2] - c->pos[2];
        if (sqrtf(dx * dx + dy * dy + dz * dz) < HEAD_R) {
            coco_launch(c);
            if (d2s_test()) { fprintf(stderr, TAG " coconut %d on fighter %d's head\n", i, f); fflush(stderr); }
            return 1;
        }
    }
    return 0;
}
/* ── the KO replay (D2S_REPLAY_BYTES) ──────────────────────────────────
 * Island_SyncPropStatesWithReplay 0x16B530 (from UpdateAndDraw after
 * Island_UpdateProps). Live (INTRO / FIGHT / KO / OVER 1-3) it packs each
 * coconut's {attached, landed, launched} (Island_PropStates + i * 0x48:
 * +0x0E / +0x11 / +0x10), 3 bits each, five to a u16, into ReplayData +0x54
 * and the last moving coconut's index / place (+0x18..) into +0x44 /
 * +0x48..+0x50. In REPLAY (and OVER 4) it unpacks them into every coconut:
 * a moving one (neither attached nor landed) is put at the record's place,
 * interpolated to the next record (DAT_008a7edc -> DAT_008a7c98 by the
 * play position's fraction), whichever coconut it is; a landed one at its
 * own +0x38 (the place of its last update: where it lay at the fight's end,
 * as a coconut falls once a round). It plays SE 0x102 when a record turns
 * launched on, 0x103 when one turns landed on (not while the replay runs
 * backwards, 0x8A7ED4, or after a jump, 0x8A7BE1), and stops 0x1E1 / 0x1E2
 * when they turn off. Island_UpdateProps (the falls, the palm-hit release
 * and the head launch) does not run in replays; nor here (coco_update is a
 * fight frame's, isl_head_hit is off in replays: d2s_head_hit).
 * Here: the record is written after the stage's update (d2s_replay_save),
 * kept, and given back at each replay draw (coco_replay_apply, after the
 * replay start's reset, which reaches the draw after the first record).
 * Two moving coconuts are kept (DOA2U one), the first one's velocity too:
 * DOA2U's interpolation to the next record is its place + velocity *
 * fraction (DOA3's 0x5CD23C; the record's velocity is the one its next
 * update moves it by), floored on the ground. Bytes: 0-4 the 36 bits
 * (coconut i at bit 3i: attached 1, landed 2, launched 4), 5 1 = written,
 * 6 / 7 the moving coconuts A (DOA2U's: the last in index order) / B
 * (0xFF none), 8-19 A's place (floats), 20-25 A's velocity (s16 / 8192),
 * 26-31 B's place (s16 / 256; Island is within x -69..67, z -41..54). */
#define A_REPLAY_FRAC D2S_VA(0x5CD23Cu)   /* DOA3 ReplayPlayFrame 0x99D00: the play position's fraction past the played record */
#define A_REPLAY_JUMP D2S_VA(0x5CD235u)   /* DOA3: the replay jumped this frame (0x9A1B0) */
static struct { uint8_t b[D2S_REPLAY_BYTES]; int fed, any; } s_rp;
static void rp_put16(uint8_t *p, float v, float k)
{
    float f = v * k;
    int32_t i = f >= 32767.0f ? 32767 : f <= -32768.0f ? -32768 : (int32_t)(f < 0.0f ? f - 0.5f : f + 0.5f);
    p[0] = (uint8_t)i; p[1] = (uint8_t)((uint32_t)i >> 8);
}
static float rp_get16(const uint8_t *p, float k) { return (float)(int16_t)(uint16_t)(p[0] | p[1] << 8) / k; }
void isl_replay(uint8_t *b, int play)
{
    int i, k;
    if (!s_ready) return;
    if (!play) {
        uint64_t bits = 0;
        int a = -1, bb = -1;
        memset(b, 0, D2S_REPLAY_BYTES);
        for (i = 0; i < 12; i++) {
            const Coco *c = &s_coco[i];
            bits |= (uint64_t)((c->attached ? 1u : 0u) | (c->landed ? 2u : 0u) | (c->launched ? 4u : 0u)) << (3 * i);
            if (!c->attached && !c->landed) { bb = a; a = i; }
        }
        for (i = 0; i < 5; i++) b[i] = (uint8_t)(bits >> (8 * i));
        b[5] = 1;
        b[6] = (uint8_t)(a < 0 ? 0xFF : a);
        b[7] = (uint8_t)(bb < 0 ? 0xFF : bb);
        if (a >= 0) {
            memcpy(b + 8, s_coco[a].pos, 12);
            for (k = 0; k < 3; k++) rp_put16(b + 20 + k * 2, s_coco[a].vel[k], 8192.0f);
        }
        if (bb >= 0) for (k = 0; k < 3; k++) rp_put16(b + 26 + k * 2, s_coco[bb].pos[k], 256.0f);
        return;
    }
    /* the logic's played record: kept for the draw (the slowed replay plays
     * a record on two frames: the apply is the same each time) */
    if (b[5] != 1) return;
    memcpy(s_rp.b, b, D2S_REPLAY_BYTES);
    s_rp.fed = 1;
}
/* SE 0x102 / 0x103 as the sync plays them; d2s_se_trigger is silent in
 * replays (the core's: docs/ISLAND_PORT.md section 11) */
static void replay_se(uint32_t rec, const float *pos)
{
    d2s_se_trigger(rec, pos);
    if (d2s_test()) { fprintf(stderr, TAG " replay: SE %X at %.2f %.2f %.2f\n", rec, pos[0], pos[1], pos[2]); fflush(stderr); }
}
static void coco_replay_apply(void)
{
    const uint8_t *b = s_rp.b;
    uint64_t bits = 0;
    int i, k, a, bb, fwd;
    float frac, apos[3] = { 0.0f, 0.0f, 0.0f }, g;
    if (!d2s_replay()) { s_rp.fed = s_rp.any = 0; return; }
    if (!s_rp.fed) return;
    a = b[6] < 12 ? b[6] : -1;
    bb = b[7] < 12 && b[7] != b[6] ? b[7] : -1;
    frac = MEMF(A_REPLAY_FRAC);
    if (!(frac > 0.0f && frac < 1.0f)) frac = 0.0f;
    for (i = 0; i < 5; i++) bits |= (uint64_t)b[i] << (8 * i);
    fwd = d2s_time_step() >= 0.0f && !MEM8(A_REPLAY_JUMP);
    if (a >= 0) {
        memcpy(apos, b + 8, 12);
        for (k = 0; k < 3; k++) apos[k] += rp_get16(b + 20 + k * 2, 8192.0f) * frac;
        g = d2s_ground_height(apos[0], apos[2]);
        if (apos[1] < g) apos[1] = g;
    }
    if (d2s_test()) {   /* testing: the record's coconuts, on a change */
        static uint64_t s_last = ~0ull;
        if (bits != s_last) {
            fprintf(stderr, TAG " replay record: coconuts %09llX, moving %d / %d\n", (unsigned long long)bits, a, bb);
            fflush(stderr);
            s_last = bits;
        }
    }
    for (i = 0; i < 12; i++) {
        Coco *c = &s_coco[i];
        unsigned v = (unsigned)(bits >> (3 * i)) & 7u;
        int was_launched = c->launched, was_landed = c->landed;
        c->attached = (int8_t)(v & 1u);
        c->landed = (int8_t)((v >> 1) & 1u);
        c->launched = (int8_t)((v >> 2) & 1u);
        if (c->attached) continue;
        if (!c->fell) {   /* no fall of this round here (a replay of another): under its place on the palm */
            d2s_to_world(&s_anchor[c->grp & 7], c->loc, c->prev);
            c->prev[1] = d2s_ground_height(c->prev[0], c->prev[2]);
            c->prev[3] = 1.0f;
            c->fell = 1;
        }
        if (c->landed) memcpy(c->pos, c->prev, 16);
        else if (i == bb) for (k = 0; k < 3; k++) c->pos[k] = rp_get16(b + 26 + k * 2, 256.0f);
        else if (a >= 0) memcpy(c->pos, apos, 12);   /* A, or (DOA2U) any other moving one */
        if (s_rp.any && fwd) {
            if (c->launched && !was_launched) replay_se(0x102u, c->pos);
            if (c->landed && !was_landed) replay_se(0x103u, c->pos);
        }
    }
    s_rp.any = 1;
}

/* ── the birds (0x1676C0 / 0x1695D0 / 0x1678D0) ────────────────────────── */
typedef struct { uint32_t path; int32_t ang; float fr, fy, speed; int32_t frame; float amp; int32_t bob, bobspd; } Bird;
static Bird s_bird[20];
static void birds_init(void)
{
    int i;
    for (i = 0; i < 20; i++) {
        Bird *b = &s_bird[i];
        b->path = X_BIRD_PATHS + (uint32_t)((i / 10) & 1) * 0x34u;
        b->frame = i % 39;
        b->fr = rndf();
        b->fy = rndf();
        b->speed = rndf() + 0.5f;
        b->ang = (int32_t)((rnd() & 0x7FFFu) << 1);
        b->amp = rndf();
        b->bob = (int32_t)((rnd() & 0x7FFFu) << 1);
        b->bobspd = (int32_t)(rnd() % 0xB6u);
    }
}
static int32_t bird_next(const Bird *b, const float *p, float step)
{
    int32_t mul;
    memcpy(&mul, &p[12], 4);
    return ftol(((cos16(b->ang << 1) + 1.0f) * 0.5f * p[6] + p[7]) * (float)mul * b->speed * step + (float)b->ang);
}
/* Island_UpdateCirclingObjects 0x1695D0. In REPLAY (and OVER 4) its own
 * path: the replay's step (GetStageTimeStep 0x14B2A0: d2s_time_step, < 0
 * rewinding) moves the frame and the bob by its whole frames, the angle by
 * the step, so the birds slow with the replay's ramp and fly back with it */
static void birds_update(void)
{
    int i, rp = d2s_replay();
    float st = rp ? d2s_time_step() : 1.0f;
    int32_t ist = (int32_t)st;
    for (i = 0; i < 20; i++) {
        Bird *b = &s_bird[i];
        const float *p = (const float *)xa(b->path, 0x34);
        if (!p) continue;
        if (rp) {
            b->frame = (ist % 39 + 39 + b->frame) % 39;
            b->bob += ist * b->bobspd;
            b->ang = bird_next(b, p, st);
            continue;
        }
        b->frame = (b->frame + 1) % 39;
        b->ang = bird_next(b, p, 1.0f);
        b->bob += b->bobspd;
    }
}
static void bird_point(const Bird *b, const float *p, int32_t ang, float y, float *o)
{
    float r = (p[9] - p[8]) * b->fr + p[8], v[3], w[3];
    int32_t yr;
    D2SMat m;
    memcpy(&yr, &p[5], 4);
    v[0] = sin16(ang) * r * p[4]; v[1] = y; v[2] = cos16(ang) * r;
    m_ident(&m);
    d2s_w = m; d2s_w_rot_y((uint32_t)yr & 0xFFFFu); m = d2s_w;
    d2s_to_world(&m, v, w);
    o[0] = p[0] + w[0]; o[1] = y; o[2] = p[2] + w[2];
}
static void birds_draw(void)
{
    int i;
    for (i = 0; i < 20; i++) {
        const Bird *b = &s_bird[i];
        const float *p = (const float *)xa(b->path, 0x34);
        float a[3], n[3], y;
        int32_t h;
        uint16_t o;
        if (!p) continue;
        y = p[10] + sin16(b->bob) * b->amp + (p[11] - p[10]) * b->fy;
        bird_point(b, p, b->ang, y, a);
        bird_point(b, p, bird_next(b, p, 1.0f), y, n);
        h = atan16(a[2] - n[2], n[0] - a[0]);
        o = xu16(X_BIRD_OBJS + (uint32_t)b->frame * 2u);
        at_stage();
        d2s_w_translate(a[0], a[1], a[2]);
        d2s_w_rot_y((uint32_t)(h + 0x4000) & 0xFFFFu);
        if (o != 0xFFFFu) d2s_draw_opaque(o);
    }
    at_stage();
}

/* ── the flipbook, the scrolling pairs, the shoreline ──────────────────── */
/* Island_UpdateAnimTexObjects 0x1672F0 */
static void flip_update(void)
{
    uint32_t f = (uint32_t)s_count & 31u, t = xu32(X_FLIP_TEX + f * 4u), t2 = xu32(X_FLIP_TEX2 + f * 4u), k;
    for (k = 0; k < 16; k++) {
        uint16_t o = xu16(X_FLIP_OBJS + k * 2u);
        if (o != 0xFFFFu) d2s_fx_set_texture(d2s_obj_at(o), 1, d2s_tex_at(t));
    }
    d2s_fx_set_texture(d2s_obj_at(0x117), 1, d2s_tex_at(t2));
}
/* DOA2U moves texture coordinates with D3DTS_TEXTURE0 per draw; DOA3's
 * lists cannot, so the vertices' v moves (d2s_fx_uv_scroll by the change) */
#define N_VOFF 0x280
static float s_voff[N_VOFF];
static void set_voff(uint32_t id, float v)
{
    if (id >= N_VOFF || v == s_voff[id]) return;
    d2s_fx_uv_scroll(d2s_obj_at(id), 0.0f, v - s_voff[id]);
    s_voff[id] = v;
}
/* Island_DrawTexScrollObjects 0x168C30 */
static void scroll_draw(void)
{
    uint32_t k;
    for (k = 0; k < 5; k++) {
        uint16_t o0 = xu16(X_SCROLL_PAIRS + k * 4u), o1 = xu16(X_SCROLL_PAIRS + k * 4u + 2u);
        int32_t ang = ((int32_t)(k * 0x154u) + s_count) * 0x46 % 0x7FFF;
        float c = cos16(ang), a0 = 1.0f - (c <= 0.0f ? -c : c), a1 = 0.0f;
        if (a0 > 1.0f) a0 = 1.0f; else if (a0 < 0.0f) a0 = 0.0f;
        if (ang - 0x3FFF >= 1) { a1 = sin16((ang - 0x3FFF) * 2); if (a1 > 1.0f) a1 = 1.0f; else if (a1 < 0.0f) a1 = 0.0f; }
        set_voff(o0, c * -0.25f);
        set_voff(o1, c * -0.25f);
        at_stage();
        ex700(o0, a0);
        ex700(o1, a1);
    }
    at_stage();
}
/* Island_DrawShorelineWaves 0x167260 -> FUN_00281530 for the 11 groups
 * (Island_InitObjectGroups 0x168AC0: [4] 0.5, [5] 0.25, [7] the table's,
 * [8] additive, [9] / [10] 0x6ED298 / 0x6ED29C) */
static float clampf(float v, float hi) { return hi < v ? hi : (v < 0.0f ? 0.0f : v); }
static void shore_pair(uint16_t first_lo, uint16_t first_hi, float k7, float a, float b, float hi9, float hi10)
{
    /* a: the wave's alpha, b: its counterpart's term */
    (void)hi9;
    if (b < 0.0f) {
        additive(first_hi, a);
        b = clampf(b + a, hi10);
        additive(first_lo, b);
    } else {
        additive(first_lo, a);
        b = clampf(a - b, hi10);
        additive(first_hi, b);
    }
    (void)k7;
}
static void shore_draw(void)
{
    float k9 = xf(X_SHORE_K), k10 = xf(X_SHORE_K + 4u);
    uint32_t g;
    for (g = 0; g < 11; g++) {
        uint32_t e = X_SHORE + g * 16u;
        uint16_t o1 = xu16(e), o3 = xu16(e + 2u), o0 = xu16(e + 4u), o2 = xu16(e + 6u);
        float k7 = xf(e + 8u), k4 = 0.5f, k5 = 0.25f, s, a, b;
        int32_t t = (int32_t)(g * 13u) + s_count, ang = (int32_t)(k4 * 182.04445f) * t & 0xFFFF;
        s = sin16(ang);
        /* the first pair: v + 0.25 sin */
        set_voff(o1, k5 * s); set_voff(o3, k5 * s);
        a = (s + 0.5f) * k7;
        if (0.0f < a) a = a * a;
        a = clampf(a, k9);
        b = cos16(ang) * k7 + cos16(ang) * k7;
        at_stage();
        shore_pair(o1, o3, k7, a, b, k9, k10);
        /* the second: v - 0.25 sin */
        set_voff(o0, -k5 * s); set_voff(o2, -k5 * s);
        a = -k7 * (s - 0.5f);
        if (0.0f < a) a = a * a;
        a = clampf(a, k9);
        b = -k7 * cos16(ang) + -k7 * cos16(ang);
        at_stage();
        shore_pair(o0, o2, k7, a, b, k9, k10);
    }
    at_stage();
}

/* ── the sun glints (0x16BF20 / 0x169F30 / 0x169B20 / 0x16A390) ─────────── */
#define N_GLINT 2000
typedef struct { float p[4], sx, sy, smax, a, amax, lat; int16_t rot; int32_t life; } Glint;
static Glint *s_glint;
static float s_glint_k, s_gdir[3], s_gperp[2], s_gspot[2];
static float s_cos_cone;
static int glint_free(void)
{
    int i, best = 0;
    int32_t m = 0x7FFFFFFF;
    for (i = 0; i < N_GLINT; i++) if (s_glint[i].life < 1) return i;
    for (i = 0; i < N_GLINT; i++) if (s_glint[i].life < m) { m = s_glint[i].life; best = i; }
    return best;
}
static void glint_spawn(void)
{
    const float *circ = (const float *)xa(X_GLINT_CIRCLES, 32);
    int n;
    for (n = 0; n < 40; n++) {
        Glint *g = &s_glint[glint_free()];
        float r, l, r2, q[3];
        int ft;
        g->p[0] = s_gspot[0]; g->p[2] = s_gspot[1];
        r = (rndf() - 0.5f) * 2.0f;
        l = r * (r <= 0.0f ? -r : r) * 40.399994f;
        g->lat = l;
        g->p[0] += l * s_gdir[0]; g->p[2] += l * s_gdir[2];
        r2 = (rndf() - 0.5f) * 2.0f;
        r2 = (r2 <= 0.0f ? -r2 : r2) * r2 * 4.0f * sin16(ftol(l * 2110.7f)) * 0.7f;
        g->p[0] += s_gperp[0] * r2; g->p[2] += s_gperp[1] * r2;
        q[0] = g->p[0]; q[1] = 0.0f; q[2] = g->p[2];
        ft = doa2u_stage_floor_type(D2S_ISLAND, 0, q[0], q[2]);
        if (ft == 15 && circ) {
            int c, in = 0;
            for (c = 0; c < 2; c++) {
                float dx = circ[c * 4] - g->p[0], dz = circ[c * 4 + 2] - g->p[2];
                if (dx * dx + dz * dz < circ[c * 4 + 3] * circ[c * 4 + 3]) in = 1;
            }
            if (!in) ft = 6;
        }
        if (ft != 6) { g->life = -1; continue; }
        g->p[1] = d2s_ground_height(g->p[0], g->p[2]) + 0.24f;
        g->p[3] = 1.0f;
        g->life = (int32_t)(rnd() % 11u + 14u);
        g->amax = rndf() * 0.59999996f + 0.1f;
        g->smax = rndf() * (2.700001f - 0.5f) + 0.5f;
        g->sx = 0.02f;
        r = rndf();
        g->sy = r * r * 0.050000004f + 0.1f;
        g->rot = (int16_t)(int32_t)((float)(int16_t)(rnd() % 0x168u) * 182.04445f);
        g->a = 0.0f;
    }
}
static void glint_update(int move)
{
    const float *sun = (const float *)xa(X_SUN, 16);
    float d[3], l, dot;
    int i;
    if (!s_glint || !sun) return;
    d[0] = sun[0] - d2s_eye[0];
    d[2] = sun[2] - d2s_eye[2];
    d[1] = (0.0f - sun[1]) - d2s_eye[1];
    l = d[0] * d[0] + d[1] * d[1] + d[2] * d[2];
    if (l != 0.0f) { l = 1.0f / sqrtf(l); d[0] *= l; d[1] *= l; d[2] *= l; }
    dot = d[2] * s_camdir[2] + d[1] * s_camdir[1] + d[0] * s_camdir[0];
    s_glint_k = dot - s_cos_cone <= 0.0001f ? 0.0f : (dot - s_cos_cone) / (1.0f - s_cos_cone);
    memcpy(s_gdir, d, 12);
    s_gperp[1] = cos16(0x4000) * d[2] - sin16(0x4000) * d[0];
    s_gperp[0] = cos16(0x4000) * d[0] + sin16(0x4000) * d[2];
    s_gspot[0] = d[0] * 50.699997f + d2s_eye[0];
    s_gspot[1] = d[2] * 50.699997f + d2s_eye[2];
    if (!move) return;
    glint_spawn();
    for (i = 0; i < N_GLINT; i++) {
        Glint *g = &s_glint[i];
        if (g->life <= 0) continue;
        g->a += 10 < g->life ? 0.06f : -0.06f;
        g->a = g->a <= g->amax ? (g->a < 0.0f ? 0.0f : g->a) : g->amax;
        g->sx *= 1.7f;
        if (g->sx > g->smax) g->sx = g->smax;
        if (--g->life < 0) g->life = 0;
    }
}
static void glint_reset(void)
{
    int i;
    if (!s_glint) return;
    for (i = 0; i < N_GLINT; i++) { memset(&s_glint[i], 0, sizeof s_glint[i]); s_glint[i].life = -1; }
    for (i = 0; i < 200; i++) glint_update(1);
}
static void points_params(uint32_t va, D2SPoints *pt)
{
    const float *p = (const float *)xa(va, 28);
    float f = d2s_point_scale();
    memset(pt, 0, sizeof *pt);
    if (!p) return;
    pt->size = p[0] * f; pt->a = p[1]; pt->b = p[2]; pt->c = p[3];
    pt->max = p[4]; pt->min = p[5];
    pt->src = 0x302; pt->dst = 1; pt->tex_colour = 1;
}
static void glint_draw(void)
{
    D2SPoints pt;
    uint32_t n = 0;
    int i;
    if (!s_glint || !(0.0f < s_glint_k)) return;
    for (i = 0; i < N_GLINT; i++) {
        const Glint *g = &s_glint[i];
        if (g->life <= 0) continue;
        if (g->smax < 2.1f || g->lat >= 0.0f) {
            if (s_pts_buf && n < 2000u) {
                uint32_t at = s_pts_buf + n * 16u, a = (uint32_t)ftol(s_glint_k * g->a * 255.0f) & 0xFFu;
                MEMF(at) = g->p[0]; MEMF(at + 4) = g->p[1]; MEMF(at + 8) = g->p[2];
                MEM32(at + 12) = (a << 24) | 0xFFFFFFu;
                n++;
            }
        } else {
            m_ident(&d2s_w);
            d2s_w_translate(g->p[0], g->p[1], g->p[2]);
            w_rh(&s_bb);
            d2s_w_scale3(g->sx, g->sy * g->sx, 1.0f);
            d2s_w_rot_z((uint32_t)(int32_t)g->rot & 0xFFFFu);
            additive(0x14C, g->a * s_glint_k);
        }
    }
    if (n) {
        points_params(X_GLINT_PTS, &pt);
        d2s_points_begin(&pt);
        d2s_points_draw(d2s_tex_at(0x67), s_pts_buf, n);
        d2s_points_end();
    }
    at_stage();
}

/* ── the splash rings and droplets (0x16BFA0 / 0x16A560 / 0x16C360 /
 * 0x1680A0; 0x16AA30 / 0x1682F0 / 0x1683E0) ───────────────────────────── */
typedef struct { float p[3], v[3], a, amax, s, sy; int16_t life, rot; int8_t spin; } Ring;
typedef struct { float p[3], v[3], s, a; uint16_t type; int16_t life; } Drop;
static Ring s_ring[100];
static Drop s_drop[200];
static float s_bone_now[2][6][3], s_bone_prev[2][6][3];
static int s_bones_ok;
static int floor2u(float x, float z) { return doa2u_stage_floor_type(D2S_ISLAND, 0, x, z); }
static int wet(int t) { return t == 6 || t == 9 || t == 5; }
static void rings_spawn(const float *c)
{
    int n;
    for (n = 0; n < 12; n++) {
        int i, best = 0;
        int16_t m = 0x7FFF;
        Ring *r;
        float d, s, co;
        int32_t a;
        for (i = 0; i < 100 && s_ring[i].life >= 1; i++) ;
        if (i >= 100) { for (i = 0; i < 100; i++) if (s_ring[i].life < m) { m = s_ring[i].life; best = i; } i = best; }
        r = &s_ring[i];
        {
            float ry = rndf();
            d = rndf() * 0.02f + 0.04f;
            a = (int32_t)((float)(int)(rnd() % 0x168u) * 182.04445f);
            co = cos16(a); s = sin16(a);
            r->p[0] = s * d + co * 0.0f + c[0];
            r->p[1] = c[1] + ((ry - 0.5f) * 0.0f - 0.15f);
            r->p[2] = (co * d - s * 0.0f) + c[2];
        }
        r->v[1] = rndf() * 0.004f + 0.012f;
        d = rndf() * 0.01f + 0.1f;
        r->v[0] = (r->p[0] - c[0]) * d;
        r->v[2] = (r->p[2] - c[2]) * d;
        r->a = 0.2f;
        { float q = rndf(); r->amax = q * q * 0.7f + 0.3f; }
        r->life = (int16_t)(rnd() % 0x1Fu + 0xF);
        r->s = 0.5f;
        r->sy = rndf() * 0.0f + 0.3f;
        r->spin = (rnd() & 1u) ? -1 : 1;
        r->rot = 0;
    }
}
static void drops_spawn(const float *c, const float *v, int count)
{
    float l = v[0] * v[0] + v[1] * v[1] + v[2] * v[2];
    if (1e-05f < l) l = sqrtf(l);
    while (count-- > 0) {
        int i, best = 0;
        int16_t m = 0x7FFF;
        Drop *d;
        float sp;
        int32_t a1, a2;
        for (i = 0; i < 200 && s_drop[i].life >= 1; i++) ;
        if (i >= 200) { for (i = 0; i < 200; i++) if (s_drop[i].life < m) { m = s_drop[i].life; best = i; } i = best; }
        d = &s_drop[i];
        sp = (rndf() + 0.4f) * l;
        memcpy(d->p, c, 12);
        memcpy(d->v, v, 12);
        d->type = (uint16_t)(rnd() & 1u);
        a1 = (int32_t)(rnd() << 1);
        a2 = (int32_t)(rnd() << 1);
        d->v[0] = cos16(a1) * sin16(a2) * sp + d->v[0];
        d->v[1] = sin16(a1) * sp + d->v[1];
        d->v[2] = cos16(a1) * cos16(a2) * sp + d->v[2];
        d->s = (rndf() - 0.5f) * 1.4f + 0.4f;
        d->a = (rnd() & 1u) ? 0.3f : 1.0f;
        rnd();
        d->life = 20;
    }
}
/* the max of the bone's height ring over the last second (FUN_0027DB10 ->
 * 0x27D710 on DOA3's own rings) */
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
    float off[2] = { 0.0f, 0.0f };
    int f, j;
    if (!ids) return;
    for (f = 0; f < 2; f++) {
        for (j = 0; j < 6; j++) { memcpy(s_bone_prev[f][j], s_bone_now[f][j], 12); d2s_bone_pos(f, ids[j], s_bone_now[f][j]); }
        /* DOA2U lowers Tengu's crossing line by 0.1; Tengu is not in DOA3 */
    }
    if (!s_bones_ok) { memcpy(s_bone_prev, s_bone_now, sizeof s_bone_now); s_bones_ok = 1; return; }
    for (f = 0; f < 2; f++) {
        if (!d2s_fighter_shown(f)) continue;
        for (j = 0; j < 6; j++) {
            const float *b = s_bone_now[f][j], *p = s_bone_prev[f][j];
            float c[3];
            if (wet(floor2u(p[0], p[2])) && 1.1f < b[1] + off[f] && p[1] + off[f] <= 1.1f) {
                c[0] = b[0]; c[1] = 1.1f; c[2] = b[2];
                rings_spawn(c);
            }
            if (wet(floor2u(b[0], b[2])) && b[1] + off[f] < 1.1f && 1.1f < p[1] + off[f]) {
                float h = (ring_max(f, j) - 1.1f) + off[f] + 1.0f, v[3], l;
                c[0] = b[0]; c[1] = 1.1f; c[2] = b[2];
                if (1.2f < h) {
                    v[0] = b[0] - p[0]; v[2] = b[2] - p[2]; v[1] = 0.0f;
                    l = sqrtf(v[0] * v[0] + v[2] * v[2]);
                    if (0.075f < l) { v[0] *= 0.075f / l; v[2] *= 0.075f / l; }
                    v[0] *= 0.33f; v[1] = (h * 0.0625f * 0.1f + 0.05f) * 0.33f; v[2] *= 0.33f;
                    l = sqrtf(v[0] * v[0] + v[1] * v[1] + v[2] * v[2]);
                    if (0.12f < l) { l = 0.12f / l; v[0] *= l; v[1] *= l; v[2] *= l; }
                    drops_spawn(c, v, (int)((h * 0.125f + 1.0f) * 64.0f));
                    c[1] = 1.10001f;
                    rings_spawn(c);
                }
            }
        }
    }
}
static void splash_update(void)
{
    int i;
    splash_spawn();
    for (i = 0; i < 100; i++) {
        Ring *r = &s_ring[i];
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
        Drop *d = &s_drop[i];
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
    s_bones_ok = 0;
}
static void rings_draw(void)
{
    int i;
    for (i = 0; i < 100; i++) {
        const Ring *r = &s_ring[i];
        if (r->life <= 0) continue;
        m_ident(&d2s_w);
        d2s_w_translate(r->p[0], r->p[1], r->p[2]);
        w_rh(&s_bb);
        d2s_w_rot_z((uint32_t)(int32_t)r->rot & 0xFFFFu);
        d2s_w_scale3(r->s, r->sy * r->s, 1.0f);
        additive(0x163, r->a);
    }
    at_stage();
}
static void drops_draw(void)
{
    int t, i;
    for (t = 0; t < 2; t++) {
        uint32_t n = 0;
        for (i = 0; i < 200; i++) {
            const Drop *d = &s_drop[i];
            if (d->type != t || d->life <= 0) continue;
            if (t == 0) {
                if (s_pts_buf && n < 2000u) {
                    uint32_t at = s_pts_buf + n * 16u, a = (uint32_t)ftol(d->a * 255.0f) & 0xFFu;
                    MEMF(at) = d->p[0]; MEMF(at + 4) = d->p[1]; MEMF(at + 8) = d->p[2];
                    MEM32(at + 12) = (a << 24) | 0xFFFFFFu;
                    n++;
                }
            } else {
                m_ident(&d2s_w);
                d2s_w_translate(d->p[0], d->p[1], d->p[2]);
                w_rh(&s_bb);
                d2s_w_scale3(d->s, d->s, 1.0f);
                additive(xu16(X_DROP_OBJS + (uint32_t)t * 2u), d->a);
            }
        }
        if (n) {
            D2SPoints pt;
            points_params(X_DROP_PTS, &pt);
            d2s_points_begin(&pt);
            d2s_points_draw(d2s_tex_at(xu16(X_DROP_TEX + (uint32_t)t * 2u)), s_pts_buf, n);
            d2s_points_end();
        }
    }
    at_stage();
}

/* ── the sand spray: the shared pool 0x26F290-0x271E00 in mode 1
 * (CreateSnowSprayPool(1, 0x6ED3F4, Island_IsSprayFloor)) ─────────────────
 * TODO d2s_fx: move to shared (kokuan.c keeps mode 0's copy). As kokuan.c's
 * port of the emit logic (0x270040) with mode 1's differences: an emit of
 * kind 0 is kind 1 (0x26F920), puffs rise 0.0003 (0x26FD40), they fade *
 * 0.975 and grow * 1.02 (Island's growth), no clumps are drawn (0x26F350),
 * the blocks are 0x7AE140's; the floor test Island_IsSprayFloor 0x169010
 * blocks DOA2U's floor values 5 / 6 / 8 / 9 / 15 (water and the wet shore:
 * the sand sprays). Drawn by 0x26F720: puffs (type 5+) the config's object
 * 5 at their alpha, streaks (3 / 4) its objects 3 / 4 at 0.75, each facing
 * the camera (0x26F5C0 / 0x26F680). The wind's push (GetWindAt) is
 * DOA2U's own (Island's wind block). */
#define N_SPRAY_G 60
typedef struct { float p[3], sx, sy, v[3], a; int type; } SprayP;
typedef struct { float floor; int age, n; SprayP q[7]; } SprayG;
static SprayG s_spray[N_SPRAY_G];
static int s_spray_head, s_spray_count;
static float s_spray_t294[2][3], s_spray_t27c[2][3];
static float s_sb_now[2][15][3], s_sb_prev[2][15][3];
static uint8_t s_sp_state[2], s_sp_mount[2], s_sp_splat[2];
static int s_spray_bones_ok;
static void spray_reset(void)
{
    memset(s_spray, 0, sizeof s_spray);
    memset(s_spray_t294, 0, sizeof s_spray_t294);
    memset(s_spray_t27c, 0, sizeof s_spray_t27c);
    s_spray_head = s_spray_count = 0;
    s_spray_bones_ok = 0;
}
static float v3len(const float *v) { return sqrtf(v[0] * v[0] + v[1] * v[1] + v[2] * v[2]); }
static void v3setlen(float *v, float l) { float n = v3len(v); if (n > 0.0f) { v[0] *= l / n; v[1] *= l / n; v[2] *= l / n; } }
static void v3cross(const float *a, const float *b, float *o)
{
    o[0] = a[1] * b[2] - a[2] * b[1]; o[1] = a[2] * b[0] - a[0] * b[2]; o[2] = a[0] * b[1] - a[1] * b[0];
}
/* 0x26F920 */
static void spray_emit(int blk, const float *pos, const float *dir, int kind, float scale)
{
    const float *P;
    const uint8_t *kl;
    uint32_t pa, la;
    SprayG *g;
    float len, maxl, up[3] = { 0.0f, 1.0f, 0.0f }, s1[3], s2[3], u[3], n, fl;
    int i, cnt, nk;
    pa = xu32(X_SPRAY_BLOCKS + (uint32_t)blk * 4u);
    P = (const float *)xa(pa, 28);
    if (!P || ((const uint32_t *)P)[6] == 0) return;
    if (kind == 0) kind = 1;   /* mode 1 */
    kl = (const uint8_t *)xa(X_SPRAY_KINDS + (uint32_t)kind * 8u, 5);
    if (!kl) return;
    memcpy(&la, kl, 4); nk = (int8_t)kl[4];
    if (nk <= 0 || !xa(la, (uint32_t)nk)) return;
    g = &s_spray[s_spray_head];
    if (++s_spray_count > N_SPRAY_G) s_spray_count = N_SPRAY_G;
    s_spray_head = (s_spray_head + 1) % N_SPRAY_G;
    n = kind == 2 ? (rnd(), 1.0f) : (float)(rnd() % 3 + 3);
    n = (scale + 1.0f) * 0.5f * n;
    if (n >= 7.0f) n = 7.0f;
    cnt = (int)(int8_t)(int)n;
    len = v3len(dir);
    maxl = P[1] * P[0];
    if (maxl < len) len = maxl; else if (len < 0.0f) len = 0.0f;
    v3cross(up, dir, s1); v3setlen(s1, 1.0f);
    v3cross(s1, dir, s2); v3setlen(s2, 1.0f);
    memcpy(u, dir, 12); if (v3len(u) > 0.0f) v3setlen(u, 1.0f); else u[0] = u[1] = u[2] = 0.0f;
    g->age = 0;
    fl = d2s_ground_height(pos[0], pos[2]);
    g->floor = fl - 0.15f - 1.0f;
    g->n = cnt;
    for (i = 0; i < cnt; i++) {
        SprayP *q = &g->q[i];
        int r = (int)rnd(), span = (int)(P[4] * 182.04445f), t;
        float fac, ca, sa, r1, r2, f2, sz;
        uint32_t ang;
        q->a = P[2];
        memcpy(q->p, pos, 12);
        t = (int8_t)((const uint8_t *)xa(la, (uint32_t)nk))[r % nk];
        q->type = t;
        fac = t < 5 ? 1.0f : 0.5f;
        ang = span > 0 ? (uint32_t)((r % span) - (span >> 1)) & 0xFFFFu : 0u;
        d2s_sincos16(ang, &sa, &ca);
        ca *= len;
        r1 = rndf() * sa * len;
        r2 = rndf() * sa * len * 0.75f;
        q->v[0] = u[0] * ca + s1[0] * r1 + r2 * s2[0];
        q->v[1] = s1[1] * r1 + u[1] * ca + r2 * s2[1];
        q->v[2] = s1[2] * r1 + u[2] * ca + r2 * s2[2];
        f2 = (rndf() + 1.0f) * 0.5f * fac;
        q->v[0] *= f2; q->v[1] *= f2 * 0.8f; q->v[2] *= f2;
        sz = (rndf() * 0.7f + 0.3f) * scale * P[3];
        q->sx = sz; q->sy = sz * 0.8f;
    }
}
static float sp_h(const float *b) { return b[1] - d2s_ground_height(b[0], b[2]); }
static void sp_at(float *e, const float *b, float dy) { e[0] = b[0]; e[1] = b[1] - 1.0f + dy; e[2] = b[2]; }
/* Island_IsSprayFloor 0x169010 returns 1 (blocked) on water: the sand sprays */
static int sp_on_sand(const float *b) { int t = floor2u(b[0], b[2]); return !(t == 6 || t == 9 || t == 5 || t == 15 || t == 8); }
static void sp_ring(int f, int blk, int both)
{
    const float *a = s_sb_now[f][0], *b = s_sb_now[f][2];
    float d[3] = { a[0] - b[0], a[1] - b[1], a[2] - b[2] }, m[3], e[3], v[3];
    uint32_t a1 = 0, a2 = 0;
    int k;
    for (k = 0; k < 3; k++) m[k] = d[k] * 0.5f + b[k];
    if (v3len(d) > 0.0f) v3setlen(d, 1.0f);
    e[1] = m[1] - 1.0f - 0.001f;
    for (k = 0; a2 < 0x20000u; k++, a2 += 0x4000u, a1 += 0x2000u) {
        float s1, c1, s2, c2, cx, cz, rr;
        d2s_sincos16(a2 & 0xFFFFu, &s2, &c2);
        d2s_sincos16(a1 & 0xFFFFu, &s1, &c1);
        rr = (c2 * 0.25f + 0.75f) * 0.5f;
        cx = c1 * d[0] - s1 * d[2];
        cz = s1 * d[0] + c1 * d[2];
        e[0] = m[0] + rr * cx; e[2] = m[2] + rr * cz;
        v[0] = -(rr * cx * 0.0001f); v[2] = -(rr * cz * 0.0001f); v[1] = 0.06f;
        if (k & 3) spray_emit(blk, e, v, 1, 1.0f);
        if (both) spray_emit(blk, e, v, 2, 1.0f);
    }
}
/* 0x270040: the emit logic, a live frame (kokuan.c's spray_triggers) */
static void spray_triggers(void)
{
    const int16_t *lines = (const int16_t *)xa(X_SPRAY_LINES, 6);
    int f, j, li;
    if (!lines) return;
    for (f = 0; f < 2; f++)
        for (j = 0; j < 15; j++) { memcpy(s_sb_prev[f][j], s_sb_now[f][j], 12); d2s_bone_pos(f, j, s_sb_now[f][j]); }
    if (!s_spray_bones_ok) { memcpy(s_sb_prev, s_sb_now, sizeof s_sb_now); s_spray_bones_ok = 1; }
    for (f = 0; f < 2; f++) {
        uint32_t p = D2S_PLAYERS + (uint32_t)f * 0x68u;
        uint8_t st = MEM8(p + 0x33), mount = MEM8(p + 0x4B), splat = MEM8(p + 0x40);
        uint16_t mv = MEM16(p + 0x2E);
        if (!d2s_fighter_shown(f)) goto next;
        for (li = 0; li < 3; li++) {
            int bl = lines[li] & 15;
            const float *b0 = s_sb_now[f][bl], *b1 = s_sb_prev[f][bl];
            float d[3] = { b0[0] - b1[0], b0[1] - b1[1], b0[2] - b1[2] }, l = v3len(d), h0, h1, hl, e[3], v[3];
            float *t294 = &s_spray_t294[f][li], *t27c = &s_spray_t27c[f][li];
            if (l < 0.0002f) continue;
            h0 = sp_h(b0); h1 = sp_h(b1);
            hl = sqrtf(d[0] * d[0] + d[2] * d[2]);
            if (!sp_on_sand(b0) && !(*t27c > 0.0f)) continue;
            if (li < 2) {
                if (*t294 <= 0.0f) {
                    if (mount == 1) continue;
                    sp_at(e, b0, -0.001f);
                    memcpy(v, d, 12);
                    if ((mv == 3 || mv == 0x10 || mv == 5) && hl >= 0.05f) {
                        v[0] = -v[0]; v[2] = -v[2]; v[1] = 0.03f;
                        spray_emit(1, e, v, 2, 1.0f);
                        *t294 = 2.0f;
                    } else if (mv == 6) {
                        v[0] = -v[0]; v[2] = -v[2]; v[1] = 0.025f;
                        spray_emit(2, e, v, 1, 1.0f);
                        *t294 = 3.0f;
                    } else if ((mv == 1 || mv == 4 || (mv >= 0x41 && mv <= 0x68)) && hl >= 0.08f) {
                        e[0] += 0.1f; v[1] = -v[1]; v3setlen(v, 0.045f); v[1] = 0.03f;
                        spray_emit(0, e, v, 1, 1.0f);
                    } else if (mv == 2 || mv == 0xC || mv == 0xF) {
                        continue;
                    } else if (mv >= 0x15 && mv <= 0x2C && h0 < 0.15f && l >= 0.02f) {
                        e[0] += 0.1f; v[1] = -v[1]; v3setlen(v, 0.045f); v[1] = 0.03f;
                        spray_emit(3, e, v, 1, 1.0f);
                        *t294 = 2.0f;
                    } else if ((h0 > 0.25f && h1 <= 0.25f) || *t27c > 0.0f) {
                        float step, cntf, t;
                        int kind;
                        v[0] *= 0.75f; v[1] *= 0.75f * 0.5f; v[2] *= 0.75f;
                        if (*t27c <= 0.0f) *t27c = st == 0x09 ? 1.0f : 4.0f;
                        kind = st == 0x01 ? 1 : ((int)*t27c % 2);
                        if (kind < 0) kind = -kind;
                        step = st == 0x09 ? 0.15f : 0.07f;
                        cntf = floorf(l / step);
                        if (cntf > 5.0f) cntf = 5.0f;
                        for (t = 0.0f; t < cntf; t += 1.0f) {
                            float k = t / cntf;
                            e[0] = k * d[0] + b1[0]; e[1] = (d[1] * k + b1[1]) - 1.0f - 0.001f; e[2] = k * d[2] + b1[2];
                            spray_emit(4, e, v, kind, 1.0f);
                        }
                    } else if (h0 > 0.25f || h1 <= 0.25f || hl <= 0.05f) {
                        if ((mv < 0x15 || mv > 0x2C) && h0 < 0.25f && h1 < 0.25f && hl >= 0.075f) {
                            if (l > 0.2f) { v[0] *= 0.2f / l; v[1] *= 0.2f / l; v[2] *= 0.2f / l; }
                            v[1] = -v[1]; v3setlen(v, 0.045f); e[0] += 0.1f; v[1] = 0.03f;
                            spray_emit(6, e, v, 1, 1.0f);
                        }
                    } else {
                        e[1] = b0[1] - 1.0f + 0.005f; v[1] = 0.03f;
                        spray_emit(5, e, v, 1, 1.0f);
                    }
                }
                if (*t294 > 0.0f) *t294 -= 1.0f;
                if (*t294 < 0.0f) *t294 = 0.0f;
                if (*t27c > 0.0f) *t27c -= 1.0f;
                if (*t27c < 0.0f) *t27c = 0.0f;
            } else {
                if (*t294 <= 0.0f) {
                    sp_at(e, b0, -0.001f);
                    v[0] = d[0]; v[1] = d[1] * 0.1f; v[2] = d[2];
                    if (!(st == 0x09 && s_sp_state[f] == 0x09 && mount != 3 && (s_sp_mount[f] == 2 || s_sp_mount[f] == 0) && h0 < 0.5f && l > 0.05f)) {
                        if ((h0 <= 0.35f && h1 > 0.35f) || (st == 0x0F && s_sp_state[f] != 0x0F)) sp_ring(f, 10, 1);
                        else if (splat == 1 && s_sp_splat[f] != 1) spray_emit(11, e, v, 2, 1.0f);
                    } else {
                        float cntf = floorf(l * 50.0f), t;
                        if (cntf > 16.0f) cntf = 16.0f;
                        v[0] *= 0.025f; v[2] *= 0.025f; v[1] = 0.035f;
                        for (t = 0.0f; t < cntf; t += 1.0f) {
                            float k = t / cntf;
                            e[0] = k * d[0] + b0[0]; e[1] = (k * d[1] + b0[1]) - 1.0f - 0.01f; e[2] = k * d[2] + b0[2];
                            spray_emit(8, e, v, 1, 1.0f);
                        }
                        *t294 = 1.0f;
                    }
                }
                if (*t294 > 0.0f) *t294 -= 1.0f;
                if (*t294 < 0.0f) *t294 = 0.0f;
            }
        }
    next:
        s_sp_state[f] = MEM8(p + 0x33); s_sp_mount[f] = MEM8(p + 0x4B); s_sp_splat[f] = MEM8(p + 0x40);
    }
}
/* 0x26FD40 (mode 1), with the wind's push (GetWindAt(0, origin)) */
static void spray_move(void)
{
    float w[3] = { 0.0f, 0.0f, 0.0f }, o[3] = { 0.0f, 0.0f, 0.0f };
    int gi, i;
    d2s_fx_wind_at(w, 0, o);
    for (gi = 0; gi < s_spray_count; gi++) {
        SprayG *g = &s_spray[gi];
        int dead = 0;
        if (!g->n || g->age < 0) continue;
        g->age++;
        for (i = 0; i < g->n; i++) {
            SprayP *q = &g->q[i];
            if (q->a <= 0.0f) { dead++; continue; }
            q->p[0] += q->v[0]; q->p[1] += q->v[1]; q->p[2] += q->v[2];
            if (q->type < 5) {
                q->v[1] -= 0.00272f;
                if (q->type < 3) {
                    float k = (1.0f - q->sx) * (1.0f - q->sx);
                    q->v[0] += w[0] * 0.02f * k; q->v[2] += w[2] * 0.02f * k;
                } else { q->v[0] += w[0] * 0.05f; q->v[2] += w[2] * 0.05f; }
                if (q->p[1] < g->floor) { q->a = -1.0f; dead++; }
            } else {
                q->v[1] += -0.0003f;
                q->v[0] += w[0] * 0.05f; q->v[2] += w[2] * 0.05f;
                q->a *= 0.975f;
                if (q->p[1] < g->floor - 0.5f || q->a < 0.05f) { q->a = -1.0f; dead++; }
                else { q->sx *= 1.02f; q->sy *= 1.02f; }
            }
        }
        if (dead == g->n) { g->n = 0; g->age = -1; }
    }
}
/* 0x26F350's matrices (0x26F5C0 / 0x26F680) and 0x26F720's draws */
static void spray_draw(void)
{
    uint16_t o3 = xu16(X_SPRAY_CFG + 6u), o4 = xu16(X_SPRAY_CFG + 8u), o5 = xu16(X_SPRAY_CFG + 10u);
    D2SMat bb;
    int pass, gi, i, puffs = 0;
    m_ident(&bb);
    d2s_w = bb; d2s_w_rot_y(d2s_yaw); d2s_w_rot_x((uint32_t)(-(int32_t)d2s_pitch) & 0xFFFFu); bb = d2s_w;
    d2s_set_blend(0x302, 0x303);
    for (pass = 0; pass < 3; pass++)
        for (gi = 0; gi < s_spray_count; gi++) {
            const SprayG *g = &s_spray[gi];
            for (i = 0; i < g->n; i++) {
                const SprayP *q = &g->q[i];
                if (q->a <= 0.0f || q->type <= 2) continue;
                if ((pass == 0 && q->type < 5) || (pass == 1 && q->type != 3) || (pass == 2 && q->type != 4)) continue;
                at_stage();
                d2s_w_translate(q->p[0], q->p[1], q->p[2]);
                w_rh(&bb);
                if (q->type >= 5) {
                    if (puffs >= 60) continue;
                    d2s_w_rot_z(((uint32_t)g->age * 0x5Bu) & 0xFFFFu);
                    d2s_w_scale3(q->sx, q->sy, 1.0f);
                    ex700(o5, q->a);
                    puffs++;
                } else {
                    d2s_w_rot_z(((uint32_t)g->age * 0x71Cu) & 0xFFFFu);
                    d2s_w_scale3(0.15f * q->sx, 0.15f * q->sx, 1.0f);
                    ex700(q->type == 3 ? o3 : o4, 0.75f);
                }
            }
        }
    at_stage();
}

/* ── the water (DOA3's module, as its Beach: d2s_fx_water) ─────────────── */
/* Island_GetWaterHeight 0x167390 and Island_IsLowCellTypeAt 0x168E50 */
static float isl_water_height(float x, float z) { (void)x; (void)z; return 1.1f; }
static int isl_low_cell(float x, float z)
{
    int t = floor2u(x, z);
    return (t == 5 || t == 6 || t == 9) && d2s_ground_height(x, z) <= 1.1f;
}
static uint32_t s_wcb_h, s_wcb_low;

/* ── the callbacks of DOA2U's draw lists ───────────────────────────────── */
static void inst_group(int g, uint32_t objs, uint32_t idx)
{
    int n = d2s_fx_locator_count(g, s_slot & 3), i;
    for (i = 0; i < n; i++) {
        uint32_t r = d2s_fx_locator(g, n - 1 - i, s_slot & 3);
        D2SMat m;
        if (!r) continue;
        d2s_m_copy_from_guest(&m, r);
        d2s_w = s_stage;
        w_rh(&m);
        ex700(xu16(objs + (uint32_t)xu8(idx + (uint32_t)i) * 2u), 1.0f);
    }
    at_stage();
}
static void fx_call(uint32_t fn, D2SFxEntry *e, uint32_t arg)
{
    (void)arg;
    switch (fn) {
    case 0x16AD30u: inst_group(1, X_INST1_OBJS, X_INST1_IDX); break;   /* Island_DrawInstancesGroup1 */
    case 0x16ADC0u: inst_group(0, X_INST0_OBJS, X_INST0_IDX); break;   /* Island_DrawInstancesGroup0 */
    case 0x168670u: fog_at(X_FOG_C); break;                            /* Island_ApplyFogC */
    case 0x168650u: fog_at(X_FOG_B); break;                            /* Island_ApplyFogB */
    case 0x168630u: fog_stage(); break;                                /* Island_ApplyStageFog */
    case 0x168EC0u: {                                                  /* Island_DrawLitObjects */
        static const uint16_t k_lit[10] = { 0x10A, 0x10C, 0x10E, 0x110, 0x112, 0x10B, 0x10D, 0x10F, 0x111, 0x113 };
        int i;
        at_stage();
        lights_set(X_LIGHTS_A);
        for (i = 0; i < 10; i++) d2s_draw_opaque(k_lit[i]);
        lights_base();
        break;
    }
    case 0x16B1B0u: break;   /* Island_DrawPalmShadows: the render-to-texture is not ported (docs/ISLAND_PORT.md) */
    case 0x16ACD0u: {        /* Island_DrawInstanceFade */
        uint32_t r = e ? d2s_fx_locator(2, e->occ != 0, s_slot & 3) : 0;
        D2SMat m;
        if (!r) break;
        d2s_m_copy_from_guest(&m, r);
        d2s_w = s_stage;
        w_rh(&m);
        d2s_fx_sfx_list(&s_fx, X_FADE_INST, e);
        break;
    }
    case 0x16BC90u: {        /* Island_DrawMatchingObjectChains */
        int i;
        for (i = 0; i < 2; i++)
            if (e && (uint32_t)e->occ == xu32(X_CHAIN_IDS + (uint32_t)i * 4u)) chain_draw(i, e->alpha);
        break;
    }
    case 0x169040u: {        /* Island_DrawPalmTreeForFade */
        int i;
        for (i = 0; e && i < 6; i++) {
            uint16_t fe = xu16(X_PALM_FADE_MAP + (uint32_t)i * 2u);
            if (fe < (uint16_t)s_fx.n && s_fx.e[fe].occ == e->occ) { palm_draw(i, e); break; }
        }
        break;
    }
    case 0x16A250u: break;   /* Island_DrawSunStreak: the menu backdrop / cutscenes only */
    case 0x167260u: shore_draw(); break;
    case 0x168C30u: scroll_draw(); break;
    case 0x16A390u: glint_draw(); break;
    default:
        if (d2s_test()) { static int s_n; if (s_n++ < 8) fprintf(stderr, TAG " draw list: callback 0x%X not ported\n", fn); }
        break;
    }
    at_stage();
}

/* ── load / round ──────────────────────────────────────────────────────── */
static void render_flags(uint32_t id) { d2s_fx_render_flags(d2s_obj_at(id), 1, 0); }
/* Island_Lifecycle 1 / 3 and Island_Init's per-load parts */
static void load_init(void)
{
    uint32_t k;
    s_slot = MEM8(A_STAGE_BANK_INDEX);
    d2s_fx_locators_build(d2s_fx_dat_section(0), s_slot & 3);
    d2s_deform_setup(X_DEFORM);
    memset(s_voff, 0, sizeof s_voff);
    for (k = 0xEC; k <= 0xF3; k++) render_flags(k);   /* Island_SetupSlotObjectsAndRenderTex */
    render_flags(0x11A);
    for (k = 0; k < 11; k++) {                          /* Island_InitObjectGroups */
        uint32_t e = X_SHORE + k * 16u, j;
        for (j = 0; j < 4; j++) { uint32_t o = d2s_obj_at(xu16(e + j * 2u)); d2s_fx_set_texcoord(o, 1, 4); d2s_fx_render_flags(o, 1, 0); }
    }
    for (k = 0; k < 10; k++) { uint32_t o = d2s_obj_at(xu16(X_SCROLL_PAIRS + k * 2u)); d2s_fx_set_texcoord(o, 1, 4); d2s_fx_render_flags(o, 1, 0); }
    for (k = 0; k < 16; k++) render_flags(xu16(X_FLIP_OBJS + k * 2u));   /* Island_InitAnimTexObjectFlags */
    render_flags(0x117);
    for (k = 0; k < 14; k++) render_flags(xu32(X_FLARE_ELEMS + k * 0x18u));
    render_flags(0x163); render_flags(0x164);
    render_flags(0x14B); render_flags(0x14C);
    render_flags(xu16(X_DROP_OBJS)); render_flags(xu16(X_DROP_OBJS + 2u));
    for (k = 3; k < 6; k++) render_flags(xu16(X_SPRAY_CFG + k * 2u));   /* CreateSnowSprayPool */
    grid_build();
    if (d2s_test()) {
        fprintf(stderr, TAG " load: slot %d, locators %d / %d / %d, wave grid %s (%d cells), water callbacks %08X / %08X\n",
                s_slot, d2s_fx_locator_count(0, s_slot & 3), d2s_fx_locator_count(1, s_slot & 3), d2s_fx_locator_count(2, s_slot & 3),
                s_grid_ok ? "on" : "off", s_ncells, s_wcb_h, s_wcb_low);
        fflush(stderr);
    }
}
/* Island_Init 0x16C510: a round */
static void round_init(void)
{
    const uint8_t *code = (const uint8_t *)xa(X_INIT_FADE_PTS, 0x330);
    int i;
    s_count = 0;
    d2s_fx_sfx_init(&s_fx, 2, X_FADES, 8, 0, 0, 0);
    s_fx.call = fx_call;
    s_fx.draw_reversed = 0;   /* FUN_002648A0(0) */
    /* entry 0 / 1's sort points: the immediates of Init's MOV [0x6ED080..], imm */
    if (code) {
        uint32_t i2;
        for (i2 = 0; i2 + 10 <= 0x330; i2++)
            if (code[i2] == 0xC7 && code[i2 + 1] == 0x05) {
                uint32_t a = rd32(code + i2 + 2), v = rd32(code + i2 + 6);
                if (a >= X_FADES && a < X_FADES + 8u * 0x38u && ((a - X_FADES) % 0x38u == 0x18u || (a - X_FADES) % 0x38u == 0x1Cu)) {
                    D2SFxEntry *e = &s_fx.e[(a - X_FADES) / 0x38u];
                    if ((a - X_FADES) % 0x38u == 0x18u) e->px = d2s_u2f(v); else e->pz = d2s_u2f(v);
                }
            }
    }
    for (i = 0; i < 6; i++) {
        uint16_t fe = xu16(X_PALM_FADE_MAP + (uint32_t)i * 2u);
        D2SMat m = palm_matrix(i);
        if (fe < 8) { s_fx.e[fe].px = m.m[12]; s_fx.e[fe].pz = m.m[14]; }
    }
    for (i = 0; i < 8; i++) s_fade_near[i] = xf(X_FADE_NEAR + (uint32_t)i * 4u);
    d2s_fx_water_init(s_wcb_h, s_wcb_low, 0);   /* 0x27D7E0 (0 / 1), 0x27FCD0, 0x27EE10, the callbacks */
    d2s_fx_water_reset();
    d2s_deform_reset();
    spray_reset();
    for (i = 0; i < 6; i++) palm_sway(i);
    s_palm_t = s_palm_t2 = 0;   /* Island_BindRenderTexToObjects */
    coco_init();
    birds_init();
    chain_init();
    grid_reset();
    glint_reset();
    splash_reset();
    d2s_fx_wind_reset(DOA2U_ISLAND);
    if (s_flare_ok) d2s_fx_flare_reset(&s_flare);
}
/* The KO replay's start (d2s.c replay_start: DOA2U's StageWork +0x87, which
 * ResetStageFrameFlags 0x14C280 raises when the battle state turns to
 * REPLAY). Island_Init does not run there (StageWorkReset 0x14C4A0 runs on
 * ResetStageData only); Island's frame resets on +0x87: the water module
 * (FUN_0027c9c0 / FUN_0027d490 in UpdateAndDraw: d2s_fx_water_reset), the
 * splash rings (Island_UpdateAdditiveParticles 0x16C360) and the droplets
 * (Island_UpdateBallisticParticles 0x1682F0). The rest carries on as at the
 * KO: the coconuts (each record gives theirs, coco_replay_apply; a landed
 * one keeps its landing place), the footprints, the palms, birds,
 * hammocks, glints and fades. Here also the sand spray and the bone
 * histories of the splash and spray (rule 10: the fight's last spray is no
 * part of the replay's first frame; DOA2U's other spray stages clear theirs
 * on +0x87, its Island does not). */
static void replay_reset(void)
{
    d2s_fx_water_reset();
    splash_reset();
    spray_reset();
    if (d2s_test()) { fprintf(stderr, TAG " the KO replay starts: water, splashes and spray cleared (DOA2U +0x87)\n"); fflush(stderr); }
}

int isl_boot(void)
{
    if (!doa2u_xbe_at(X_DRAWLIST, 4) || !xa(X_SINIT, X_SINIT_END - X_SINIT)) return 0;
    if (!sinit_run()) {
        fprintf(stderr, TAG " DOA2.xbe's static initialisers could not be run: the stage is off\n");
        fflush(stderr);
        return 0;
    }
    lean_init();
    s_glint = (Glint *)calloc(N_GLINT, sizeof(Glint));
    s_pts_buf = xbox_HeapAllocHigh(2000u * 16u, 16);
    s_wcb_h = d2s_guest_fn_f(isl_water_height);
    s_wcb_low = d2s_guest_fn_i(isl_low_cell);
    s_cos_cone = cos16(0x1C71);
    s_flare_ok = d2s_fx_flare_init(&s_flare, X_SUNS, X_FLARE_ELEMS, 0);
    if (s_flare_ok) {   /* the sun's place: the initialiser 0x342730 copies 0x6ED710 into it */
        const float *p = (const float *)xa(X_SUN, 12);
        if (p) memcpy(s_flare.sun[0].pos, p, 12);
        s_flare.sun[0].w = 0.0f;
        s_flare.nsun = 1;
    }
    s_ready = s_glint != NULL;
    if (d2s_test()) {
        D2SMat m = palm_matrix(0);
        fprintf(stderr, TAG " boot: palms at %.2f %.2f %.2f .., flare %d\n", m.m[12], m.m[13], m.m[14], s_flare_ok);
        fflush(stderr);
    }
    return s_ready;
}

/* Island_UpdateStageMatrices 0x168810 */
static void stage_matrices(void)
{
    float d[3], l;
    d2s_m_copy_from_guest(&d2s_world, A_WORLD_MATRIX);
    d2s_w = d2s_world;
    d2s_w_translate(0.0f, 1.0f, 0.0f);
    s_stage = d2s_w;
    m_ident(&d2s_w);
    d2s_w_rot_y(d2s_yaw);
    d2s_w_rot_x((uint32_t)(-(int32_t)d2s_pitch) & 0xFFFFu);
    s_bb = d2s_w;
    d[0] = d2s_target[0] - d2s_eye[0]; d[1] = d2s_target[1] - d2s_eye[1]; d[2] = d2s_target[2] - d2s_eye[2];
    l = sqrtf(d[0] * d[0] + d[1] * d[1] + d[2] * d[2]);
    if (l > 0.0f) { d[0] /= l; d[1] /= l; d[2] /= l; }
    memcpy(s_camdir, d, 12);
}

/* Island_UpdateAndDraw 0x16CD40 */
void isl_draw(int live)
{
    uint32_t slot = MEM8(A_STAGE_BANK_INDEX), xpr = MEM32(A_SLOT_FILES + slot * 12u);
    static uint32_t s_last_xpr;
    int fight = d2s_live_fight(), cut, rs;
    if (!xpr || !s_ready) return;
    d2s_camera_update();
    d2s_push_matrix();
    stage_matrices();
    s_slot = slot;
    d2s_fx_locators_build(d2s_fx_dat_section(0), s_slot & 3);
    if (d2s_take_load(D2S_ISLAND)) s_last_xpr = 0;   /* rollback.490: loaded again at the same address */
    rs = d2s_take_reset(D2S_ISLAND);
    if (xpr != s_last_xpr) { s_last_xpr = xpr; load_init(); round_init(); }
    else if (rs) { if (d2s_replay()) replay_reset(); else round_init(); }
    if (!d2s_deform_mine(X_DEFORM)) d2s_deform_setup(X_DEFORM);   /* rollback.491: another stage took the shared ground (the Stage Select) */
    if (!d2s_fx_water_mine(D2S_ISLAND)) d2s_fx_water_init(s_wcb_h, s_wcb_low, 0);
    if (!d2s_fx_wind_mine(DOA2U_ISLAND)) d2s_fx_wind_reset(DOA2U_ISLAND);
    coco_replay_apply();   /* the KO replay: the played record's coconuts (Island_SyncPropStatesWithReplay) */
    s_live = live;
    lights_base();
    fog_stage();
    if (live) {
        flip_update();
        d2s_deform_update();                           /* ProcessDeformGroundFrame */
        /* ProcessSnowSprayFrame: EmitFighterSnowSpray 0x270040 emits in the
         * replay too, from the replayed bones, not while it runs backwards */
        if (fight || (d2s_replay() && d2s_time_step() >= 0.0f)) spray_triggers();
        else if (d2s_replay()) s_spray_bones_ok = 0;   /* no rewound step taken as a move */
        spray_move();
        s_palm_t++; s_palm_t2++;
        if (fight && !d2s_replay()) coco_update();     /* Island_UpdateProps */
        birds_update();
        chain_update(); chain_update();                /* twice, as DOA2U */
        d2s_fx_wind_step(0, 0);
        d2s_fx_water_update();
        glint_update(1);
        splash_update();
    } else glint_update(0);
    grid_update();
    at_stage();
    if (s_flare_ok) d2s_fx_flare_occlusion(&s_flare);   /* TestLensFlareSuns 0x2775B0 */
    cut = d2s_camera_cut();
    d2s_fx_sfx_update(&s_fx, cut, d2s_camera_index(), &s_stage, NULL);   /* ProcessStageFx */
    /* the stage */
    at_stage();
    d2s_fx_sfx_list_plain(&s_fx, X_DRAWLIST);
    coco_draw();
    birds_draw();
    if (live) s_count++;
    /* extra effects 0, 1, 3 (5, the flare: isl_late) */
    lights_base(); fog_stage();
    d2s_draw_slot(0);
    sorted_pass(1);                                    /* Island_DrawCallback_SortedObjectsNear */
    lights_base(); fog_stage();
    d2s_fx_water_draw();                               /* 0x27CC10 / 0x27F150 */
    lights_base(); fog_stage();
    at_stage();
    d2s_draw_slot(3);
    d2s_fx_sfx_list_plain(&s_fx, X_PARTLIST);          /* Island_DrawCallback_Particles */
    spray_draw();
    rings_draw();
    drops_draw();
    sorted_pass(0);
    d2s_draw_slot(-1);
    lights_base();
    d2s_pop_matrix();
    if (d2s_test()) {
        static unsigned s_n;
        if ((s_n++ % 600u) == 0) {
            int nc = 0, nr = 0, nd = 0, ng = 0, k;
            for (k = 0; k < 12; k++) nc += !s_coco[k].attached;
            for (k = 0; k < 100; k++) nr += s_ring[k].life > 0;
            for (k = 0; k < 200; k++) nd += s_drop[k].life > 0;
            for (k = 0; s_glint && k < N_GLINT; k++) ng += s_glint[k].life > 0;
            fprintf(stderr, TAG " frame %u: coconuts down %d, rings %d, drops %d, glints %d (k %.2f), spray groups %d, fades %.2f %.2f %.2f\n",
                    s_n, nc, nr, nd, ng, s_glint_k, s_spray_count, s_fx.e[0].alpha, s_fx.e[1].alpha, s_fx.e[2].alpha);
            fflush(stderr);
        }
    }
}

/* extra effect 5 (Island_DrawCallback_FogEffect): the lens flare, after the
 * scene (Island_CheckEffectCondition is 1 outside DOA2U's menu backdrop) */
void isl_late(void)
{
    if (!s_ready || !s_flare_ok || d2s_current() != D2S_ISLAND) return;
    d2s_push_matrix();
    at_stage();
    fog_stage();
    s_flare.paused = MEM8(A_PAUSED) == 1;
    d2s_fx_flare_draw(&s_flare, 1.0f);
    d2s_pop_matrix();
}

/* StageSurfaceSE_Island 0x168A50: DOA2U's floor value -> the footstep surface */
int isl_surface(float x, float z)
{
    int t = floor2u(x, z);
    if (t == 5 || t == 6 || t == 9 || t == 15) return 6;
    if (t == 8) return 0;
    return 10;
}
