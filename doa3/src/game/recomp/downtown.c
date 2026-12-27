/* DOA2 Ultimate's Downtown (DOA2U stage 0x37) as DOA3 stage 0x53.
 *
 * DOA2.xbe's Downtown code (0x18D9A0-0x192FFF: Init 0x192B90, UpdateAndDraw
 * 0x1929A0, Lifecycle 0x18E3A0, 83 functions, all named Downtown_* in the
 * Ghidra project) hand ported onto DOA3's stage engine. What every imported
 * stage shares (files, Stage Select, the ground, lights, fog, sounds,
 * footsteps, the draw hook) is d2s.c's; DOA2U's StageFx engine (fades,
 * sorted lists, locators, animation tracks) is d2s_fx_stagefx.c's.
 * Research and status: docs/DOWNTOWN_PORT.md; the method:
 * docs/STAGE_IMPORT_GUIDE.md. Offline only.
 *
 * Every table is read from the player's DOA2.xbe (doa2u_xbe_at), never
 * pasted here; the stores of Init (0x192CDA) and of the panel grounds'
 * setups (0x143590 / 0x143650) are replayed from DOA2.xbe's code, and the
 * nine static initialisers of the train sound thresholds (0x343070 +
 * k * 0x70) are read operand by operand from their code.
 *
 * The frame, as Downtown_UpdateAndDraw:
 *   the matrices (stage = world + (0, 1, 0), billboard, eye vector);
 *   the updates (live frames): trains and their sounds, shop windows and
 *   their shards, debris and smoke, floor panels with their debris and
 *   dust, fences, vehicles and their sounds, the dust cloud's props, the
 *   fade overrides around StageFx's update;
 *   the scenery: trains, floor panels, panel debris, list 0x6F89D0, object
 *   0x3B at group 9, list 0x6F8A14, StageFx pass 1, vehicles under their
 *   spot lights;
 *   DOA2U's extra effect slots 0 / 1 / 3: queued from here in that order, 0
 *   and 1 before the fighters' hair and 3 after it (d2s_draw_slot, guide
 *   26.6d).
 *
 * DOA2U draw calls: DrawOpaqueObject -> d2s_draw_opaque (drawn now);
 * DrawObjectEx(.., 0x700, a) -> d2s_draw_ex (the lists keep the blend
 * factors);
 * StageFx_DrawPropObject -> d2s_fx_draw_prop. */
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
#include "downtown.h"

#define TAG "[DOWNTOWN]"
#define ST D2S_DOWNTOWN

/* ── DOA3 ──────────────────────────────────────────────────────────────── */
#define A_STAGE_BANK_INDEX   D2S_VA(0xC59865u)   /* StageBankIndex: the slot being drawn */
#define A_SLOT_FILES         D2S_VA(0x5A0D70u)   /* per slot {xpr, dat, ?} buffers */
#define A_WORLD_MATRIX       D2S_VA(0x5964B0u)
#define A_PAUSED             D2S_VA(0x5A27A0u)   /* 1 in the pause */
#define A_SCENE              D2S_VA(0x598E80u)   /* 1 a fight (intro, rounds, KO, replay) */
#define A_LIGHT_DESCS        D2S_VA(0x9B3048u)   /* DOA3's active light descs, 4 of 0x58 */
/* a Player record (D2S_PLAYERS, 0x68 bytes) */
#define P_X     0x04u
#define P_Z     0x0Cu
#define P_MOVE  0x2Eu   /* u16 move id */
#define P_STATE 0x33u   /* 1 JUMPING */
#define P_SPLAT 0x40u   /* WallSplatState */
#define P_SHOWN 0x52u
#define P_WINS  0x60u   /* rounds won */
#define P_SLAM  0x62u   /* GroundSlamType */
#define A_WALL_THROW D2S_VA(0x9B2898u)
/* DOA3's current ground (SetupFloorAndWalls 0xDBA40's block) */
#define G_MIN_X   D2S_VA(0x9B80E0u)
#define G_MAX_X   D2S_VA(0x9B80E4u)
#define G_CELL    D2S_VA(0x9B80E8u)
#define G_REF_Y   D2S_VA(0x9B80ECu)
#define G_COUNT_X D2S_VA(0x9B80F4u)
#define G_MIN_Z   D2S_VA(0x9B80FCu)
#define G_COUNT_Z D2S_VA(0x9B8100u)
#define G_MAX_Z   D2S_VA(0x9B8108u)
#define G_GRID    D2S_VA(0x9B8110u)

/* ── DOA2.xbe's tables (read where they are; DOA2U addresses) ───────────── */
#define X_FADE_ENTRIES  0x6F8B28u   /* Downtown_FadeTable: 14 entries of 0x38 */
#define N_FADE          14
#define X_SEG_POINTS    0x6F8E38u   /* 10 floor-plan points */
#define N_SEG           10
#define X_FADE_PATCH    0x192CDAu   /* Init's stores into entries 8-10 (+0x18 / +0x1C) */
#define X_FADE_PATCH_N  0x60u
#define X_TRAIN_DIR_Z   0x443518u   /* SetupTrains: the rails' direction (z, x) */
#define X_TRAIN_DIR_X   0x44351Cu
#define X_THR_INIT      0x343070u   /* 9 static initialisers, 0x70 bytes each */
#define A_THR           0xE23E3Cu   /* their 9 floats (0xE23E3C-0xE23E5C) */
#define X_TRAIN_SE      0x6F9370u   /* Downtown_TrainSETable: 2 lanes x 10 x 0x20 */
#define X_WINDOWS       0x6F95F0u   /* 4 x {u16 whole, u16 broken, x, y, z, u8 broken} */
#define X_WIN_NORMAL    0x6F8F00u   /* the windows' facing {x, y, z} */
#define X_SHARD_OBJ     0x6F8EF0u   /* u16 x 7 */
#define X_SMOKE_EFC     0x6F8F0Cu   /* u16 x 9: effect objects (0xEB31A0) */
#define X_PANEL_EXTRA   0x6F8F20u   /* s16 x 17: a whole panel's second object, -1 none */
#define X_PDEBRIS_OBJ   0x6F8F44u   /* u16 x 2 */
#define X_DUST_EFC      0x6F8F48u   /* u16 x 9 */
#define X_FENCE_FRAMES  0x6F8F5Cu   /* u16 x 25: the wobble's object (0-2) by frame */
#define X_FENCES        0x6F9640u   /* 3 x {u16 group, u16 entry, objs, count, state} */
#define X_PANEL_MAP     0x6E2890u   /* s8 x 25: the 5 x 5 cells' panels */
#define X_SEAM_GATE     0x6E2920u   /* BlendPanelSeams on */
#define X_HALF_ONE      0x3C1A40u   /* {0.5, 1.0}: the nearest sampler's rounding and lift (0x146890) */
#define X_VEHICLES      0x6F9160u   /* Downtown_VehicleTable: 2 x 9 dwords */
#define X_VEH_TRACKS    0x6F9080u   /* 5 track records of 0x28 */
#define X_VEH_LIGHTS    0x6F9220u   /* Downtown_VehicleSpotLights: 4 x 20 dwords */
#define X_VEH_SE        0x6F9670u   /* 8 x {record, frame, vehicle, triggered} */
#define X_PROPS         0x6F96F0u   /* 7 x {u16 object, dist, far} */
#define X_VARIANT_OBJ   0x6F9360u   /* u16 x 2 */
#define X_IGNORE_ENT    0x6F9364u   /* u16 x 4: the entries FadeIgnoreOutside writes */
#define X_LIST_PLAIN_A  0x6F89D0u
#define X_LIST_PLAIN_B  0x6F8A14u
#define X_PAIRS_3B      0x6F91F4u   /* {occ, group} x 2 */
#define X_PAIRS_D       0x6F91FCu   /* x 4 */
#define X_PAIRS_E       0x6F920Cu   /* x 2 */
#define X_PAIRS_LAMP    0x6F9214u   /* x 2 */
#define X_PANEL_WHOLE   0x143590u   /* Downtown_SetupPanelGroundWhole (section 4) */
#define X_PANEL_BROKEN  0x143650u   /* Downtown_SetupPanelGroundBroken (section 5) */
#define X_PANEL_SETUP_N 0xBCu
#define X_GROUND_DATA   0xE0D690u   /* Ground::Data, where the setups store */

/* DOA2U's object ids of Downtown's slot (code immediates) */
#define O_CAR        0x45
#define O_CAR_JOINT  0x46
#define O_HEADLIGHT  0x11
#define O_PANEL      0x3C
#define O_PANEL_BRK  0x3D
#define O_BEAM       0x68
#define O_VLIGHT     0x28
#define O_BLINK_A    0x29
#define O_BLINK_B    0x2A
#define O_SIGN       0x38
#define O_GLOW       0x0F
#define O_GLOW_BASE  0x10
#define O_3B         0x3B
#define O_D          0x0D
#define O_E          0x0E
#define O_WDEBRIS    0x52

#define DBG_NOFX     0x80u   /* DOA3_YOZ_DEBUG: no particles */

/* ── small helpers ────────────────────────────────────────────────────── */
static int s_ready, s_inited;
static int s_k;                  /* the slot (locator groups) */
static D2SMat s_stage;           /* 0xE23A20 */
static D2SMat s_bill;            /* 0xE23890: RotY(yaw), RotX(-pitch) */
static float s_eyevec[3];        /* 0xE238D8: normalize(target - eye) */
static uint8_t s_lights[4 * 0x58];   /* 0xE23BE8: the frame's lights */
static int s_anim;               /* !StageAnimFrozen: this frame moves the stage on */
static float s_step;             /* g_flStageFrameStep */
static int s_menu;               /* IsStageMenuBackdrop: not a fight (Stage Select's reel) */
static int s_counter;            /* 0xE23ADC */
static uint32_t s_word;          /* 0xE23D9C: the replay word */
static int s_variant;            /* 0xE23AEC */
static unsigned s_budget;        /* effect objects left this frame (DOA3's last list holds ~760) */
#define FX_BUDGET 420u
static int s_core_events;        /* the core calls dt_event (GuestStage.event wired) */

static float xf(uint32_t va) { return doa2u_xbe_f32(va); }
static uint16_t xu16(uint32_t va) { uint16_t v = 0; doa2u_xbe_read(va, &v, 2); return v; }
static int16_t xs16(uint32_t va) { return (int16_t)xu16(va); }
static int32_t xs32(uint32_t va) { return (int32_t)doa2u_xbe_u32(va); }
/* Core::Math::Random (0x3352A4), Downtown's own stream: a break seeds it
 * from its recorded seed, so the replay throws the same pieces */
static uint32_t s_rng = 1;
static int irnd(void) { s_rng = s_rng * 0x343FDu + 0x269EC3u; return (int)((s_rng >> 16) & 0x7FFFu); }
static uint16_t new_seed(void) { return (uint16_t)((irnd() << 1) ^ irnd()); }
static int16_t q8(float v) { float s = v * 256.0f; s = s > 32767.0f ? 32767.0f : s < -32767.0f ? -32767.0f : s; return (int16_t)(s < 0.0f ? s - 0.5f : s + 0.5f); }
static float dq8(int16_t q) { return (float)q / 256.0f; }
static float frnd(void) { return (float)irnd() * 3.0517578e-05f; }
static float fsin(int a) { return d2s_fx_sin16(a); }
static float fcos(int a) { return d2s_fx_cos16(a); }
static float step_pos(void) { return s_step > 0.0f ? s_step : 0.0f; }
static int istep_dec(void) { return (int)(step_pos() + 0.701f); }   /* (int)(max(step, 0) + 0.701) */
static int obj_ok(uint32_t id) { return id < 0x280u && d2s_obj_at(id) != 0; }
static float px(int f) { return MEMF(D2S_PLAYERS + (uint32_t)f * 0x68u + P_X); }
static float pz(int f) { return MEMF(D2S_PLAYERS + (uint32_t)f * 0x68u + P_Z); }
static float py(int f) { return MEMF(D2S_PLAYERS + (uint32_t)f * 0x68u + 8u); }

static void w_ident(void)
{
    memset(d2s_w.m, 0, sizeof d2s_w.m);
    d2s_w.m[0] = d2s_w.m[5] = d2s_w.m[10] = d2s_w.m[15] = 1.0f;
}
/* MultiplyWorkMatrixRH (0x285240): W = L * W */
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
/* MultiplyWorkMatrixLH (0x285220 -> 0x285180): the rotation rows only,
 * W3 = L3 * W3; the translation kept */
static void w_mul_lh(const D2SMat *l)
{
    float o[12];
    int x, y, z;
    for (x = 0; x < 3; x++)
        for (y = 0; y < 4; y++) {
            float t = 0.0f;
            for (z = 0; z < 3; z++) t += l->m[x * 4 + z] * d2s_w.m[z * 4 + y];
            o[x * 4 + y] = t;
        }
    memcpy(d2s_w.m, o, sizeof o);
}
/* 0x283F00: the rotation rows back to the identity, the translation kept */
static void w_reset_rot(void)
{
    int k;
    for (k = 0; k < 12; k++) d2s_w.m[k] = (k % 5 == 0) ? 1.0f : 0.0f;
}
static void lights_restore(void)
{
    uint32_t k;
    memcpy((void *)XBOX_PTR(A_LIGHT_DESCS), s_lights, sizeof s_lights);
    for (k = 0; k < 4; k++) { PUSH32(esp, k); PUSH32(esp, 0); sub_000BBF20(); esp += 4; }
    PUSH32(esp, 0); sub_00180060();
}
/* an effect object (0x700): there and then in the scene pass, before or
 * after the fighters' hair in a slot's (d2s_draw_slot) */
static void late_put(uint32_t id, float a)
{
    if (!(a > 0.0f) || !s_budget || !obj_ok(id)) return;
    s_budget--;
    d2s_draw_ex(id, 0x700, a);
}
static void late_add(uint32_t id, float a)
{
    d2s_set_blend(0x302, 1);
    late_put(id, a);
    d2s_set_blend(0x302, 0x303);
}
/* DrawObjectEx(.., 0x700, a) in the scene pass */
static void ex700(uint32_t id, float a)
{
    if (!obj_ok(id)) return;
    if (a >= 1.0f) d2s_draw_ex(id, 0x700, a); else late_put(id, a);
}
/* DOA2U's effect objects (efc0.xpr's EFCModelDefinition objects, 0xEB31A0):
 * the core's d2s_efc_obj (2026-12-20; before, the smoke and the dust ran
 * and drew nothing) */
static uint32_t efc_obj(uint16_t id) { return d2s_efc_obj(id); }
static void late_put_efc(uint16_t id, float a)
{
    uint32_t o = efc_obj(id);
    if (!o || !(a > 0.0f) || !s_budget) return;
    s_budget--;
    d2s_draw_ex_obj(o, 0x700, a);
}

/* ── StageFx: the fade table (E21) ─────────────────────────────────────── */
static D2SFx s_fx;
static D2SFxEntry s_dummy;       /* 0xE23A80: always shown */
static D2SFxCyl s_cyl[2];        /* 0xE23DC0 / 0xE23DE0: the vehicles' cylinders */
static int s_fx_ok;
static D2SFxEntry *ent(int i) { return i >= 0 && i < s_fx.n ? &s_fx.e[i] : NULL; }

/* StageFx_DrawPropObject's alpha (0 not drawn) */
static float prop_alpha(const D2SFxEntry *e)
{
    if (!e) return 1.0f;
    if (!e->hidden) return (e->fading && e->alpha < 1.0f) ? e->alpha : 1.0f;
    return e->draw_hidden ? e->alpha : 0.0f;
}
static void prop(uint32_t id, const D2SFxEntry *e)
{
    if (!obj_ok(id)) return;
    d2s_fx_draw_prop(&s_fx, id, e ? e : &s_dummy, (e ? e : &s_dummy)->alpha);
}

static void fx_patch_store(void *ctx, uint32_t va, uint32_t v)
{
    uint32_t o;
    (void)ctx;
    if (va < X_FADE_ENTRIES || va >= X_FADE_ENTRIES + N_FADE * 0x38u) return;
    o = (va - X_FADE_ENTRIES) % 0x38u;
    if ((o == 0x18u || o == 0x1Cu) && (int)((va - X_FADE_ENTRIES) / 0x38u) < s_fx.n)
        memcpy((uint8_t *)&s_fx.e[(va - X_FADE_ENTRIES) / 0x38u] + o, &v, 4);
}
/* Init's part (0x192CDA-0x192DAB): entries 8-10's sort points from its
 * code, entries 12 / 13 the vehicles' cylinders, then BuildFadeEntryTable
 * (section 1, 0x6F8B28, 14, 0x6F8E38, 10, 0) */
static void fx_init(void)
{
    int k;
    memset(&s_fx, 0, sizeof s_fx);
    s_fx_ok = d2s_fx_sfx_init(&s_fx, 1, X_FADE_ENTRIES, N_FADE, X_SEG_POINTS, N_SEG, 0) > 0;
    if (!s_fx_ok) return;
    doa2u_xbe_replay(X_FADE_PATCH, X_FADE_PATCH_N, fx_patch_store, NULL);
    for (k = 0; k < 2; k++) {
        D2SFxEntry *e = ent(12 + k);
        if (!e) continue;
        e->px = s_cyl[k].x; e->pz = s_cyl[k].z; e->radius = s_cyl[k].r;
        d2s_fx_sfx_bind_cylinder(&s_fx, 12 + k, &s_cyl[k]);
    }
    memset(&s_dummy, 0, sizeof s_dummy);
    s_dummy.occ = 0xFFFFu; s_dummy.hidden = 0; s_dummy.alpha = 1.0f; s_dummy.enabled = 1;
}

/* ── trains (E2-E4) ───────────────────────────────────────────────────── */
typedef struct {
    int active;      /* +0x00 */
    float pos;       /* +0x04 */
    float head;      /* +0x08 */
    int dir;         /* +0x0C: +1 / -1 */
    int countdown;   /* +0x10 */
    int gap;         /* +0x14 */
    float thr_a;     /* +0x18 */
    float thr_b;     /* +0x1C */
    int state;       /* +0x20 */
} Train;
static Train s_train[2];         /* 0xE238F0 + lane * 0x24 */
static float s_rail[3];          /* 0xE23D70: the rails' direction, normalized */
static uint32_t s_rail_yaw;      /* 0xE238D0 */
static float s_thr[9];           /* 0xE23E3C-0xE23E5C (static initialisers) */
typedef struct { uint32_t rec, mask, thr_va, cb_trig, cb_hold, done; } TrainSe;
static TrainSe s_tse[2][10];     /* 0x6F9370: the triggered bits (+0x1C) host side */

/* The static initialisers of 0xE23E3C..: v = (b * P.z + a * P.x) / sqrt(d),
 * a / b the rails' direction (0x443518 / 0x44351C), d the PUSHed constant;
 * read from each one's code (checked byte for byte) */
static int thresholds_load(void)
{
    int k;
    float a = xf(X_TRAIN_DIR_Z), b = xf(X_TRAIN_DIR_X);
    for (k = 0; k < 9; k++) {
        uint32_t va = X_THR_INIT + (uint32_t)k * 0x70u, out;
        const uint8_t *c = (const uint8_t *)doa2u_xbe_at(va, 0x62);
        float d, inv, phi, plo;
        if (!c || c[1] != 0x68 || memcmp(c + 0x23, "\xF3\x0F\x59\x0D", 4) || memcmp(c + 0x2B, "\xF3\x0F\x59\x0D", 4) ||
            memcmp(c + 0x36, "\xF3\x0F\x59\x05", 4) || memcmp(c + 0x3E, "\xF3\x0F\x59\x05", 4) || memcmp(c + 0x56, "\xF3\x0F\x11\x0D", 4))
            return 0;
        memcpy(&out, c + 0x5A, 4);
        if (out < A_THR || out > A_THR + 0x20u || (out - A_THR) % 4u) return 0;
        d = d2s_u2f((uint32_t)c[2] | (uint32_t)c[3] << 8 | (uint32_t)c[4] << 16 | (uint32_t)c[5] << 24);
        { uint32_t p; memcpy(&p, c + 0x2F, 4); phi = xf(p); memcpy(&p, c + 0x42, 4); plo = xf(p); }
        inv = 1.0f / sqrtf(d);
        s_thr[(out - A_THR) / 4u] = inv * b * phi + inv * 0.0f * 0.0f + inv * a * plo;
    }
    return 1;
}
static float thr_at(uint32_t va) { return va >= A_THR && va <= A_THR + 0x20u ? s_thr[(va - A_THR) / 4u] : 0.0f; }

static int trains_load(void)
{
    int l, i;
    for (l = 0; l < 2; l++)
        for (i = 0; i < 10; i++) {
            uint32_t r = X_TRAIN_SE + (uint32_t)(l * 10 + i) * 0x20u;
            TrainSe *t = &s_tse[l][i];
            t->rec = doa2u_xbe_u32(r);
            t->mask = doa2u_xbe_u32(r + 0xC);
            t->thr_va = doa2u_xbe_u32(r + 0x10);
            t->cb_trig = doa2u_xbe_u32(r + 0x14);
            t->cb_hold = doa2u_xbe_u32(r + 0x18);
            t->done = 0;
        }
    return s_tse[0][0].rec != 0;
}
static void train_se_clear(int l) { int i; for (i = 0; i < 10; i++) s_tse[l][i].done = 0; }

/* Downtown_SetupTrains (0x18E5E0) */
static void trains_setup(void)
{
    float n;
    int l;
    s_rail[0] = xf(X_TRAIN_DIR_X); s_rail[1] = 0.0f; s_rail[2] = xf(X_TRAIN_DIR_Z);
    n = 1.0f / sqrtf(s_rail[0] * s_rail[0] + s_rail[2] * s_rail[2]);
    s_rail[0] *= n; s_rail[2] *= n; s_rail[1] *= n;
    s_rail_yaw = (uint32_t)(int32_t)(atan2(s_rail[0], s_rail[2]) * (65536.0 / 6.283185307179586)) & 0xFFFFu;   /* FixedAtan2 */
    for (l = 0; l < 2; l++) {
        Train *t = &s_train[l];
        t->active = 0; t->pos = 30.0f; t->head = 0.0f;
        t->dir = l == 1 ? 1 : -1;
        t->state = 0;
        t->thr_a = l ? thr_at(0xE23E5Cu) : thr_at(0xE23E54u);
        t->thr_b = l ? thr_at(0xE23E54u) : thr_at(0xE23E5Cu);
        t->gap = irnd() % 0x579 + 800;
    }
    if (s_menu) { s_train[0].gap = 0xA0; s_train[1].gap = 10000; }   /* the menu backdrop */
    for (l = 0; l < 2; l++) s_train[l].countdown = s_train[l].gap;
}
/* Downtown_UpdateTrains (0x18E7B0) */
static void trains_update(void)
{
    int l, st;
    if (!s_anim) return;
    st = (int)(s_step <= 0.0f ? s_step - 0.5f : s_step + 0.5f);
    for (l = 0; l < 2; l++) {
        Train *t = &s_train[l];
        if (!t->active) {
            t->countdown -= st;
            if (t->countdown < 0 || t->gap < t->countdown) {
                t->active = 1;
                t->pos = t->dir * st < 0 ? 90.0f : -220.0f;
                train_se_clear(l);
            }
        } else {
            t->pos = (float)t->dir * (float)st * 0.7f + t->pos;
            if (t->pos < -220.0f || 90.0f < t->pos) {
                t->pos = t->pos > 90.0f ? 90.0f : -220.0f;
                t->active = 0;
                t->gap = s_menu ? 10000 : irnd() % 0x579 + 800;
                t->countdown = st < 0 ? 0 : t->gap;
                train_se_clear(l);
            }
        }
        t->head = t->dir == 1 ? t->pos + 97.5f : t->pos - 6.5f;
        if (t->active) {
            float d = (float)t->dir;
            if (((t->head - d * 104.0f) - t->thr_b) * d > 0.0f) t->state = 2;
            else if (((t->head - d * 0.0f) - t->thr_a) * d > 0.0f) t->state = 1;
            else t->state = 0;
        }
    }
}
/* Downtown_TrainSECb_6 / _7 (0x18EBB0 / 0x18EC50): the record's emitter
 * along the rails */
static void tse_move_t(const TrainSe *e, float t)
{
    float p[4] = { s_rail[0] * t - 7.4121f, s_rail[1] * t + 9.085f, s_rail[2] * t - 29.2845f, 0.0f };
    d2s_se_move(e->rec, p);
}
static void tse_move_car(const Train *tr, const TrainSe *e, int car)
{
    tse_move_t(e, tr->head - (float)car * 13.0f * (float)tr->dir);
}
/* the table's callbacks (DOA2U code addresses), 1 = mark triggered */
static int tse_call(uint32_t fn, int l, int i)
{
    const Train *tr = &s_train[l], *other = &s_train[l ^ 1];
    TrainSe *e = &s_tse[l][i];
    switch (fn) {
    case 0x191750u: {   /* Cb_0: follow the train by its state */
        float d = (float)tr->dir;
        if (tr->state == 0) tse_move_car(tr, e, 0);
        else if (tr->state == 2) tse_move_car(tr, e, 8);
        else if (tr->state == 1) {
            if (((tr->head - d * 104.0f) - tr->thr_a) * d > 0.0f) tse_move_car(tr, e, 8);
            else tse_move_t(e, tr->thr_a);
        }
        return 0; }
    case 0x191800u:     /* Cb_1: the other lane's entry already sounds, else 1 in 3 */
        if (s_tse[l ^ 1][i].done) return 1;
        if (irnd() % 3 == 0) { d2s_se_trigger(e->rec, NULL); tse_move_car(tr, e, 0); return 1; }
        return 0;
    case 0x191870u: tse_move_car(tr, e, 0); return 0;   /* Cb_2 */
    case 0x18DAB0u: d2s_se_fade_stop(e->rec, 30); return 1;   /* Cb_3 */
    case 0x18DAE0u: if (other->state != 1) d2s_se_trigger(e->rec, NULL); return 1;   /* Cb_4 */
    case 0x18DB10u: if (other->state != 1) d2s_se_fade_stop(e->rec, 30); return 1;   /* Cb_5 */
    default: {
        static uint32_t s_warned;
        if (s_warned != fn) { s_warned = fn; fprintf(stderr, TAG " train SE callback %08X not ported\n", fn); fflush(stderr); }
        return 1; }
    }
}
/* Downtown_UpdateTrainSEs (0x18D9A0) */
static void train_ses_update(void)
{
    int l, i, car;
    if (s_counter <= 1) return;
    for (l = 0; l < 2; l++) {
        const Train *tr = &s_train[l];
        if (!tr->active) continue;
        for (i = 0; i < 10; i++) {
            TrainSe *e = &s_tse[l][i];
            for (car = 0; car < 9; car++) {
                uint32_t bit = 1u << car;
                if (!(e->mask & bit)) continue;
                if (!(e->done & bit)) {
                    if (((tr->head - (float)car * 13.0f * (float)tr->dir) - thr_at(e->thr_va)) * (float)tr->dir > 0.0f) {
                        if (!e->cb_trig) d2s_se_trigger(e->rec, NULL);   /* PlayStageSEAtFighter(rec, -1) */
                        else if (!tse_call(e->cb_trig, l, i)) continue;
                        e->done |= bit;
                    }
                } else if (e->cb_hold) tse_call(e->cb_hold, l, i);
            }
        }
    }
}
/* Downtown_DrawTrains (0x18E9D0) */
static void trains_draw(void)
{
    int l, car;
    for (l = 0; l < 2; l++) {
        const Train *t = &s_train[l];
        if (!t->active) continue;
        d2s_w = s_stage;
        d2s_w_translate(t->pos * s_rail[0] - 7.4121f, 8.0f, t->pos * s_rail[2] - 29.2845f);
        d2s_w_rot_y(s_rail_yaw);
        d2s_w_translate((float)-t->dir * 2.0f, 0.0f, 0.0f);
        for (car = 0; car < 8; car++) {
            if (obj_ok(O_CAR)) d2s_draw_opaque(O_CAR);
            if ((car == 0 && t->dir == -1) || (car == 7 && t->dir == 1)) {
                D2SMat w = d2s_w;
                if (t->dir == 1) d2s_w_rot_y(0x8000);
                d2s_w_translate(-0.8962f, 0.4364f, -6.1791f);
                late_add(O_HEADLIGHT, 1.0f);
                d2s_w_translate(1.7924f, 0.0f, 0.0f);
                late_add(O_HEADLIGHT, 1.0f);
                d2s_w = w;
            }
            if (car < 7) {
                d2s_w_translate(0.0f, 0.0f, 6.5f);
                if (obj_ok(O_CAR_JOINT)) d2s_draw_opaque(O_CAR_JOINT);
                d2s_w_translate(0.0f, 0.0f, 6.5f);
            }
        }
    }
}

/* ── shop windows (E5-E8) ─────────────────────────────────────────────── */
typedef struct { uint16_t obj[2]; float x, y, z; uint8_t broken; } Window;
static Window s_win[4];
typedef struct {
    float p[3], v[3];
    int16_t rz, rx, sz, sx, life, delay;
    uint8_t bounces, kind;
} Piece;                         /* shards / window debris (0x28 bytes in DOA2U) */
static Piece s_shard[7];         /* 0xE23E18 */
static Piece s_wdebris[20];      /* 0xE23D90 */
typedef struct { float p[3], v[3], a; int16_t life; uint8_t stage, far; } Puff;
static Puff s_smoke[30];         /* 0xE23AE8 */
static int s_smoke_f = 2;        /* 0xE23E24: the fighter the smoke's split looks at */
static float s_win_n[3];         /* 0x6F8F00 */
/* the last window break's pieces, for the replay: window, smoke fighter,
 * the break's random seed and the updates since (1-254, 255 long gone) */
static struct { int on; uint8_t w, f, age; uint16_t seed; } s_wfx;

static int windows_load(void)
{
    int i;
    for (i = 0; i < 4; i++) {
        uint32_t r = X_WINDOWS + (uint32_t)i * 0x14u;
        s_win[i].obj[0] = xu16(r); s_win[i].obj[1] = xu16(r + 2);
        s_win[i].x = xf(r + 4); s_win[i].y = xf(r + 8); s_win[i].z = xf(r + 0xC);
    }
    for (i = 0; i < 3; i++) s_win_n[i] = xf(X_WIN_NORMAL + (uint32_t)i * 4u);
    return s_win[0].obj[0] != 0;
}
static void piece_reset(Piece *q) { memset(q, 0, sizeof *q); q->life = -1; q->delay = -1; }
/* Downtown_ResetShopWindows (0x18ECD0)'s pools: shards, debris (0x18DB60), smoke (0x18DC90) */
static void window_pools_reset(void)
{
    int i;
    for (i = 0; i < 7; i++) piece_reset(&s_shard[i]);
    for (i = 0; i < 20; i++) piece_reset(&s_wdebris[i]);
    s_smoke_f = 2;
    for (i = 0; i < 30; i++) { s_smoke[i].life = -1; s_smoke[i].far = 0; }
    s_wfx.on = 0;
}
static void window_reset(int w)   /* Downtown_ResetShopWindows (0x18ECD0) */
{
    s_win[w].broken = 0;
    window_pools_reset();
}
/* Downtown_SpawnWindowDebris (0x18EED0) */
static void window_debris_spawn(const float *c)
{
    int i;
    for (i = 0; i < 20; i++) {
        Piece *q = &s_wdebris[i];
        int a = irnd(), sg = irnd(), ang;
        float r = frnd() * 0.5f + 0.5f, x0 = 0.0f, z0, cs, sn;
        z0 = (float)((sg & 1) * -2 + 1) * r;
        ang = (int)((float)(a % 0x168) * 182.04445f);
        cs = fcos(ang); sn = fsin(ang);
        q->p[2] = cs * z0 - sn * x0;
        q->p[0] = sn * z0 + cs * x0;
        q->p[1] = 0.0f;
        if (s_win_n[1] * q->p[1] + q->p[0] * s_win_n[0] + s_win_n[2] * q->p[2] < 0.0f) { q->p[0] = -q->p[0]; q->p[1] = -q->p[1]; q->p[2] = -q->p[2]; }
        q->p[0] += c[0]; q->p[1] += c[1]; q->p[2] += c[2];
        q->p[1] = ((frnd() - 0.5f) * 2.0f - 1.0f) + q->p[1];
        q->v[0] = (q->p[0] - c[0]) * 0.03f; q->v[1] = 0.0f; q->v[2] = (q->p[2] - c[2]) * 0.03f;
        q->rz = 0; q->rx = 0;
        q->sz = (int16_t)((irnd() % 300) * 2 - 300);
        q->sx = (int16_t)((irnd() % 300) * 2 - 300);
        q->life = (int16_t)(irnd() % 0x15 + 0x32);
        q->delay = (int16_t)(frnd() * 15.0f + 8.0f);
        q->kind = (uint8_t)(irnd() & 1);
        q->bounces = 0;
    }
}
/* Downtown_SpawnWindowSmoke (0x18F360) */
static void window_smoke_spawn(const float *c, int f)
{
    int i;
    s_smoke_f = f;
    for (i = 0; i < 30; i++) {
        Puff *q = &s_smoke[i];
        int ry = irnd(), ang;
        float r = frnd() * 0.4f + 0.4f, dz, x;
        q->p[0] = c[0]; q->p[1] = c[1] - 2.5f; q->p[2] = c[2];
        ang = (int)((float)(irnd() % 0x168) * 182.04445f);
        dz = fcos(ang) * r - fsin(ang) * 0.0f;
        if (dz > 0.0f) dz = -dz;
        x = q->p[0] + fsin(ang) * r + fcos(ang) * 0.0f;
        q->p[1] += ((float)ry * 3.0517578e-05f - 0.5f) * 1.62f;
        q->p[0] = x;
        q->p[2] += dz;
        q->v[0] = (x - c[0]) * 0.011f;
        q->v[1] = frnd() * 0.0001f;
        q->v[2] = (q->p[2] - c[2]) * 0.011f;
        q->a = 0.0f;
        q->life = (int16_t)(irnd() % 0x15 + 0x28);
        q->stage = 0;
    }
}
/* Downtown_BreakShopWindow (0x191890)'s pieces, from s_wfx (the break's
 * window, smoke fighter and seed) */
static void window_fx_spawn(void)
{
    float c[3];
    int i, w = s_wfx.w & 3;
    s_rng = s_wfx.seed;
    c[0] = s_win[w].x; c[1] = s_win[w].y; c[2] = s_win[w].z;
    for (i = 0; i < 7; i++) {
        Piece *q = &s_shard[i];
        uint32_t l = d2s_fx_locator(0xB, i, s_k);
        int ang;
        float vx, vz, cs, sn;
        if (!l) continue;
        q->p[0] = MEMF(l + 0x30) + (float)w * 2.5619f;
        q->p[1] = MEMF(l + 0x34);
        q->p[2] = MEMF(l + 0x38);
        q->v[0] = s_win_n[0] * 0.02f; q->v[1] = s_win_n[1] * 0.02f; q->v[2] = s_win_n[2] * 0.02f;
        ang = (int)((float)((irnd() % 0x46) * 2 - 0x46) * 182.04445f);
        vx = q->v[0]; vz = q->v[2];
        cs = fcos(ang); sn = fsin(ang);
        q->v[2] = cs * vz - sn * vx;
        q->v[0] = sn * vz + cs * vx;
        q->rz = 0; q->rx = 0;
        q->sz = (int16_t)((irnd() % 300) * 2 - 300);
        q->sx = (int16_t)((irnd() % 300) * 2 - 300);
        q->life = (int16_t)(irnd() % 0x15 + 0x3C);
        q->delay = (int16_t)(frnd() * 12.0f + 10.0f);
        q->bounces = 0;
    }
    window_debris_spawn(c);
    window_smoke_spawn(c, s_wfx.f);
}
/* Downtown_BreakShopWindow (0x191890) */
static void window_break(int w)
{
    float c[3], d0, d1;
    int f;
    if (s_win[w].broken) return;
    c[0] = s_win[w].x; c[2] = s_win[w].z;
    s_win[w].broken = 1;
    d1 = (c[2] - pz(1)) * (c[2] - pz(1)) + (c[0] - px(1)) * (c[0] - px(1)) + 0.0f;
    d0 = (c[2] - pz(0)) * (c[2] - pz(0)) + (c[0] - px(0)) * (c[0] - px(0)) + 0.0f;
    f = d1 <= d0;
    s_wfx.on = 1; s_wfx.w = (uint8_t)w; s_wfx.f = (uint8_t)f; s_wfx.age = 0; s_wfx.seed = new_seed();
    window_fx_spawn();
    d2s_fx_se_at_fighter(0x1B2, f);
}
/* Downtown_TryBreakShopWindow (0x192010) */
static void window_try_break(int f)
{
    float x = px(f), z = pz(f), best = 0.5625f;
    int i, w = -1;
    for (i = 0; i < 4; i++) {
        float d = (x - s_win[i].x) * (x - s_win[i].x) + (z - s_win[i].z) * (z - s_win[i].z);
        if (d < best) { w = i; best = d; }
    }
    if (w >= 0) window_break(w);
}
/* a piece's motion (UpdateShopWindows' shards 0x191B70, UpdateWindowDebris 0x18F1A0) */
static void piece_step(Piece *q, float bounce, float drag)
{
    int go = q->delay == 0;
    float g;
    if (q->delay > 0) {
        q->delay = (int16_t)(q->delay - istep_dec());
        go = q->delay == 0;
        if (q->delay < 0) { q->delay = 0; go = 1; }
    }
    if (!go || q->life <= 0) return;
    q->p[0] = s_step * q->v[0] + q->p[0];
    q->p[1] = q->v[1] * s_step + q->p[1];
    q->p[2] = q->v[2] * s_step + q->p[2];
    q->rz = (int16_t)(q->rz + (int16_t)(int)((float)q->sz * s_step));
    q->rx = (int16_t)(q->rx + (int16_t)(int)((float)q->sx * s_step));
    q->v[1] -= s_step * 0.004f;
    g = d2s_ground_height(q->p[0], q->p[2]);
    if (q->v[1] < 0.0f && q->p[1] < g - 1.0f) {
        q->v[1] *= bounce; q->v[0] *= drag; q->v[2] *= drag;
        q->bounces++;
    }
    if (q->bounces) {
        q->life = (int16_t)(q->life - istep_dec());
        if (q->life < 0) q->life = 0;
    }
}
static void windows_update(void)
{
    int i;
    if (!s_anim) return;
    for (i = 0; i < 7; i++) piece_step(&s_shard[i], -0.47f, 0.65f);
}
static void window_debris_update(void)
{
    int i;
    if (!s_anim) return;
    for (i = 0; i < 20; i++) piece_step(&s_wdebris[i], -0.5f, 0.5f);
}
/* Downtown_UpdateWindowSmoke (0x18F560) */
static void window_smoke_update(void)
{
    float ex = d2s_eye[0], ez = d2s_eye[2], fd;
    int i, f = s_smoke_f > 1 ? 1 : s_smoke_f;
    if (!s_anim) return;
    fd = (px(f) - ex) * (px(f) - ex) + (pz(f) - ez) * (pz(f) - ez);
    for (i = 0; i < 30; i++) {
        Puff *q = &s_smoke[i];
        float d;
        if (q->life < 0) continue;
        q->p[0] = q->v[0] * step_pos() + q->p[0];
        q->p[1] = q->v[1] * step_pos() + q->p[1];
        q->p[2] = q->v[2] * step_pos() + q->p[2];
        d = (q->p[0] - ex) * (q->p[0] - ex) + (q->p[2] - ez) * (q->p[2] - ez);
        q->far = fd <= d;
        if (++q->stage > 8) q->stage = 8;
        if (q->life < 20) q->a -= step_pos() * 0.01f; else q->a += step_pos() * 0.02f;
        q->a = q->a > 0.26f ? 0.26f : q->a < 0.0f ? 0.0f : q->a;
        q->life--;
    }
}
/* Downtown_DrawShopWindows (0x18ED40, op 7 of entry 2's list) */
static void windows_draw(const D2SFxEntry *e)
{
    int i;
    D2SMat w = d2s_w;
    for (i = 0; i < 7; i++) {
        const Piece *q = &s_shard[i];
        uint32_t l = d2s_fx_locator(0xB, i, s_k);
        D2SMat m;
        if (q->life <= 0 || !l) continue;
        d2s_w = s_stage;
        d2s_w_translate(q->p[0], q->p[1], q->p[2]);
        d2s_m_copy_from_guest(&m, l);
        w_mul_lh(&m);
        d2s_w_rot_z((uint32_t)(int32_t)q->rz);
        d2s_w_rot_x((uint32_t)(int32_t)q->rx);
        ex700(xu16(X_SHARD_OBJ + (uint32_t)i * 2u), q->life < 20 ? (float)q->life / 20.0f : 1.0f);
    }
    for (i = 0; i < 4; i++) {
        d2s_w = s_stage;
        prop(s_win[i].obj[s_win[i].broken != 0], e);
    }
    d2s_w = w;
}
/* Downtown_DrawWindowDebris (0x18DBC0, slot 0) */
static void window_debris_draw(void)
{
    int i;
    for (i = 0; i < 20; i++) {
        const Piece *q = &s_wdebris[i];
        if (q->life <= 0) continue;
        d2s_w = s_stage;
        d2s_w_translate(q->p[0], q->p[1], q->p[2]);
        d2s_w_rot_y((uint32_t)(int32_t)q->rz);
        d2s_w_rot_x((uint32_t)(int32_t)q->rx);
        late_put((uint32_t)(O_WDEBRIS + (q->kind != 0)), q->life < 20 ? (float)q->life / 20.0f : 1.0f);
    }
}
/* Downtown_DrawWindowSmoke (0x18DD00, slots 1 / 3) */
static void window_smoke_draw(int far)
{
    int i;
    for (i = 0; i < 30; i++) {
        const Puff *q = &s_smoke[i];
        if (q->life < 0 || q->far != (uint8_t)far) continue;
        d2s_w = s_stage;
        d2s_w_translate(q->p[0], q->p[1], q->p[2]);
        w_mul(&s_bill);
        d2s_w_scale3(0.8f, 0.8f, 1.0f);
        late_put_efc(xu16(X_SMOKE_EFC + (uint32_t)q->stage * 2u), q->a);
    }
}

/* ── floor panels (E9-E13) ────────────────────────────────────────────── */
#define N_PANELS 17
static uint32_t s_panels;        /* 0xE23A74: broken bits */
static int s_breaker = 2;        /* 0xE23D50 */
static int s_panel_t = -1;       /* 0xE23D54 */
static float s_panel_y[N_PANELS];   /* 0xE23948 */
static int8_t s_map[25];         /* 0x6E2890 */
static int s_seams;              /* 0x6E2920 */
static float s_half = 0.5f, s_one = 1.0f;   /* 0x3C1A40 / 0x3C1A44 */
typedef struct {
    float cell, hscale, ref, min_x, min_z, max_x, max_z;
    uint32_t nx, nz, grid;
} Ground;
static Ground s_gw, s_gb;        /* 0xE0D6BC / 0xE0D624: the whole / broken panel grounds */
static float s_ref_w, s_ref_b;   /* 0xE0D620 / 0xE0D654: their ref y as set up */
static int s_grounds_ok;

typedef struct { float p[3], v[3]; int16_t ry, rx, sy, sx, life; uint8_t bounces, kind; } Debris;
static Debris s_pdebris[100];    /* 0xE23E30 */
typedef struct { float p[3], v[3], a, s; int16_t life; uint8_t stage, far; } Dust;
static Dust s_dust[80];          /* 0xE239A4 */
static int s_dust_f;             /* 0xE23D8C */
static float s_dust_c[3];        /* 0xE23D80 */
/* the last panel break's pieces, for the replay: the breaker's position
 * (1/256), the break's random seed and the updates since (as s_wfx) */
static struct { int on; uint8_t age; uint16_t seed; int16_t q[3]; } s_pfx;

static int panel_broken(int i) { return (s_panels >> i) & 1u; }

static uint32_t s_ground_va;
static float s_ground_v[9];
static uint32_t s_ground_have;
static void ground_store(void *ctx, uint32_t va, uint32_t v)
{
    (void)ctx;
    if (va >= s_ground_va && va < s_ground_va + 0x24u && !((va - s_ground_va) & 3u)) {
        memcpy(&s_ground_v[(va - s_ground_va) / 4u], &v, 4);
        s_ground_have |= 1u << ((va - s_ground_va) / 4u);
    }
}
/* the panel grounds' parameters: their setups replayed (Ground::Data) */
static int panel_ground_setup(uint32_t va, Ground *g)
{
    uint32_t nx, nz;
    s_ground_va = X_GROUND_DATA; s_ground_have = 0;
    memset(s_ground_v, 0, sizeof s_ground_v);
    doa2u_xbe_replay(va, X_PANEL_SETUP_N, ground_store, NULL);
    if (s_ground_have != 0x1FFu) return 0;
    g->cell = s_ground_v[0]; g->hscale = s_ground_v[1]; g->ref = s_ground_v[2];
    g->min_x = s_ground_v[3]; g->min_z = s_ground_v[4]; g->max_x = s_ground_v[5]; g->max_z = s_ground_v[6];
    memcpy(&nx, &s_ground_v[7], 4); memcpy(&nz, &s_ground_v[8], 4);
    g->nx = nx; g->nz = nz; g->grid = 0;
    return g->cell > 0.0f && g->hscale > 0.0f && nx > 1 && nz > 1 && nx < 4096 && nz < 4096;
}
static int panels_load(void)
{
    int ok = 1;
    ok &= doa2u_xbe_read(X_PANEL_MAP, s_map, sizeof s_map);
    s_seams = xs32(X_SEAM_GATE);
    s_half = xf(X_HALF_ONE); s_one = xf(X_HALF_ONE + 4);
    s_grounds_ok = panel_ground_setup(X_PANEL_WHOLE, &s_gw) && panel_ground_setup(X_PANEL_BROKEN, &s_gb);
    s_ref_w = s_gw.ref; s_ref_b = s_gb.ref;
    if (!s_grounds_ok) { fprintf(stderr, TAG " the panel grounds' setups could not be replayed: no panel heights\n"); fflush(stderr); }
    return ok;
}
/* the grids: dat sections 4 / 5 ({grid offset, ...}, as SetupPanelGround*) */
static int panel_grids(void)
{
    uint32_t a = d2s_fx_dat_section(4), b = d2s_fx_dat_section(5);
    if (!s_grounds_ok || !a || !b) return 0;
    s_gw.grid = a + MEM32(a);
    s_gb.grid = b + MEM32(b);
    return 1;
}
static float cell_h(const Ground *g, uint32_t o) { return (float)(MEM16(g->grid + o * 2u) & 0xFFFu); }
/* the main ground as DOA3 holds it (DOA2U's, converted: same cells) */
static void main_ground(Ground *g)
{
    float sc = d2s_ground_scale();
    g->cell = MEMF(G_CELL); g->ref = MEMF(G_REF_Y);
    g->hscale = sc > 0.0f ? 1.0f / sc : 1024.0f;
    g->min_x = MEMF(G_MIN_X); g->max_x = MEMF(G_MAX_X);
    g->min_z = MEMF(G_MIN_Z); g->max_z = MEMF(G_MAX_Z);
    g->nx = MEM32(G_COUNT_X); g->nz = MEM32(G_COUNT_Z);
    g->grid = MEM32(G_GRID);
}
/* Downtown_PatchPanelHeight (0x1466D0): a panel's cell takes its own
 * ground (whole / broken), at the panel's height, in cell coordinates */
static int panel_patch(Ground *g, float *x, float *z)
{
    float lx, lz;
    int ix, iz, idx, p;
    if (!(-8.0f < *x && *x < 8.0f && -8.0f < *z && *z < 8.0f)) return 0;
    lx = *x + 8.0f; lz = *z + 8.0f;
    ix = (int)(lx * 0.3125f); iz = (int)(lz * 0.3125f);
    if (ix > 4) ix = 4; else if (ix < 0) ix = 0;
    if (iz > 4) iz = 4; else if (iz < 0) iz = 0;
    idx = ix + iz * 5;
    if (s_map[idx] == -1) return 0;
    p = s_map[idx];
    if (p < 0 || p >= N_PANELS) return 0;
    *g = panel_broken(p) ? s_gb : s_gw;
    g->ref = (panel_broken(p) ? s_ref_b : s_ref_w) + s_panel_y[p];
    *x = (lx - (float)ix * 3.2f) - 1.6f;
    *z = (lz - (float)iz * 3.2f) - 1.6f;
    *x = *x > g->max_x ? g->max_x : *x < g->min_x ? g->min_x : *x;
    *z = *z > g->max_z ? g->max_z : *z < g->min_z ? g->min_z : *z;
    return 1;
}
/* SampleHeight 0x146E90's bilinear sample */
static float ground_bilinear(const Ground *g, float x, float z)
{
    float inv = 1.0f / g->cell, fx, fz;
    int ix = (int)((x - g->min_x) * inv), iz = (int)((z - g->min_z) * inv);
    uint32_t o;
    if (ix < 0) ix = 0;
    if (iz < 0) iz = 0;
    if ((uint32_t)ix + 1u >= g->nx) ix = (int)g->nx - 2;
    if ((uint32_t)iz + 1u >= g->nz) iz = (int)g->nz - 2;
    fx = (x - ((float)ix * g->cell + g->min_x)) * inv;
    fz = (z - ((float)iz * g->cell + g->min_z)) * inv;
    o = (uint32_t)ix * g->nz + (uint32_t)iz;
    return ((1.0f - fz) * (1.0f - fx) * cell_h(g, o) + fz * (1.0f - fx) * cell_h(g, o + 1u) +
            cell_h(g, o + g->nz) * (1.0f - fz) * fx + cell_h(g, o + g->nz + 1u) * fz * fx) / g->hscale + g->ref + 1.0f;
}
/* FUN_00146890: the patch, then the nearest cell */
static float ground_nearest(float x, float z)
{
    Ground g;
    float inv;
    int ix, iz;
    main_ground(&g);
    panel_patch(&g, &x, &z);
    if (!g.grid || g.nx < 2 || g.nz < 2) return 1.0f;
    inv = s_one / g.cell;
    ix = (int)((x - g.min_x) * inv + s_half);
    iz = (int)((z - g.min_z) * inv + s_half);
    if (ix < 0) ix = 0; else if ((uint32_t)ix >= g.nx) ix = (int)g.nx - 1;
    if (iz < 0) iz = 0; else if ((uint32_t)iz >= g.nz) iz = (int)g.nz - 1;
    return (float)(int)(MEM16(g.grid + ((uint32_t)ix * g.nz + (uint32_t)iz) * 2u) & 0xFFFu) / g.hscale + g.ref + s_one;
}
/* Downtown_BlendPanelSeams (0x146BF0): within 0.2 of a panel cell's edge,
 * four nearest samples across the edge blended */
static int panel_seams(float x, float z, float *out)
{
    int ix, iz, seam = 0;
    float cx, cz, fx, fz;
    float xa, xb, wx, za, zb, wz, s0, s1, s2, s3;
    if (!(-8.0f < x && x < 8.0f && -8.0f < z && z < 8.0f)) return 0;
    ix = (int)((x + 8.0f) * 0.3125f); iz = (int)((z + 8.0f) * 0.3125f);
    if (ix > 4) ix = 4; else if (ix < 0) ix = 0;
    if (iz > 4) iz = 4; else if (iz < 0) iz = 0;
    if (s_map[ix + iz * 5] == -1) return 0;
    cx = (float)ix * 3.2f; cz = (float)iz * 3.2f;
    fx = (x + 8.0f) - cx; fz = (z + 8.0f) - cz;
    if (fx <= 0.2f) { xb = cx - 7.8f; xa = xb - 0.4f; wx = fx * 5.0f * 0.5f + 0.5f; seam = 1; }
    else if (fx < 3.0f) { xa = xb = (cx + fx) - 8.0f; wx = 0.5f; }
    else { xa = cx - 5.0f; xb = xa + 0.4f; wx = (fx - 3.0f) * 5.0f * 0.5f; seam = 1; }
    if (fz <= 0.2f) { zb = cz - 7.8f; za = zb - 0.4f; wz = fz * 5.0f * 0.5f + 0.5f; }
    else if (fz < 3.0f) { za = zb = (cz + fz) - 8.0f; wz = 0.5f; if (!seam) return 0; }
    else { za = cz - 5.0f; zb = za + 0.4f; wz = (fz - 3.0f) * 5.0f * 0.5f; }
    if (!s_seams) return 0;
    s0 = ground_nearest(xa, za); s1 = ground_nearest(xb, za);
    s2 = ground_nearest(xa, zb); s3 = ground_nearest(xb, zb);
    *out = s3 * wz * wx + s2 * (1.0f - wx) * wz + s1 * (1.0f - wz) * wx + s0 * (1.0f - wz) * (1.0f - wx);
    return 1;
}
int dt_height(float x, float z, float *y)
{
    Ground g;
    if (!s_inited || !y || !panel_grids()) return 0;
    if (!(MEMF(G_MIN_X) <= x && x <= MEMF(G_MAX_X) && MEMF(G_MIN_Z) <= z && z <= MEMF(G_MAX_Z))) return 0;
    if (panel_seams(x, z, y)) return 1;
    if (!panel_patch(&g, &x, &z) || !g.grid) return 0;
    *y = ground_bilinear(&g, x, z);
    return 1;
}

/* Downtown_SpawnPanelDebris (0x18F8A0), at the breaker's (x, z) */
static void panel_debris_spawn(float x, float z)
{
    float g = d2s_ground_height(x, z);
    int i;
    for (i = 0; i < 100; i++) {
        Debris *q = &s_pdebris[i];
        int sg = irnd(), ang;
        float r = frnd() * 0.6f + 0.5f, x0 = 0.0f, z0, cs, sn, k;
        z0 = (float)((sg & 1) * -2 + 1) * r;
        ang = (int)((float)(irnd() % 0x168) * 182.04445f);
        cs = fcos(ang); sn = fsin(ang);
        q->p[0] = 0.0f; q->p[1] = 0.0f;
        q->p[2] = cs * z0 - sn * x0;
        q->p[0] = sn * z0 + cs * x0;
        k = frnd() * 0.008f + 0.01f;
        q->v[0] = k * q->p[0];
        sg = irnd();
        q->v[1] = (float)((sg & 1) * -2 + 1) * (frnd() * 0.03f + 0.03f);
        q->v[2] = q->p[2] * k;
        q->p[0] = x + q->p[0];
        q->p[1] = q->p[1] + (g - 1.0f) + 0.1f;
        q->p[2] = q->p[2] + z;
        q->ry = (int16_t)irnd();
        q->rx = (int16_t)irnd();
        q->sy = (int16_t)((irnd() % 1000) * 2 - 1000);
        q->sx = (int16_t)((irnd() % 3000) * 2 - 3000);
        q->life = (int16_t)(irnd() % 0x1F + 0x3C);
        q->kind = (uint8_t)(irnd() & 1);
        q->bounces = 0;
    }
}
/* Downtown_SpawnPanelDust (0x18FDD0), at the breaker's (x, y, z) */
static void panel_dust_spawn(float x, float y, float z, int f)
{
    int i;
    s_dust_f = f & 0xFF;
    s_dust_c[0] = x; s_dust_c[1] = y; s_dust_c[2] = z;
    for (i = 0; i < 80; i++) {
        Dust *q = &s_dust[i];
        int ry = irnd(), ang;
        float r, cs, sn;
        q->p[0] = x; q->p[1] = y - 1.0f; q->p[2] = z;
        r = frnd() * 0.6f + 0.4f;
        ang = (int)((float)(irnd() % 0x168) * 182.04445f);
        cs = fcos(ang); sn = fsin(ang);
        q->p[1] = q->p[1] + (float)ry * 3.0517578e-05f * 0.12f + 0.11f;
        q->p[0] = q->p[0] + sn * r + cs * 0.0f;
        q->v[0] = (q->p[0] - x) * 0.002f;
        q->p[2] = (cs * r - sn * 0.0f) + q->p[2];
        q->v[1] = frnd() * 0.0002f;
        q->v[2] = (q->p[2] - z) * 0.002f;
        q->a = 0.0f;
        q->life = (int16_t)(irnd() % 0x29 + 0x32);
        q->s = 0.01f;
        q->stage = 0;
    }
}
/* Downtown_BreakFloorPanel (0x192130)'s pieces, from s_pfx and the breaker */
static void panel_fx_spawn(void)
{
    int f = s_breaker > 1 ? 1 : s_breaker;
    s_rng = s_pfx.seed;
    panel_debris_spawn(dq8(s_pfx.q[0]), dq8(s_pfx.q[2]));
    panel_dust_spawn(dq8(s_pfx.q[0]), dq8(s_pfx.q[1]), dq8(s_pfx.q[2]), f);
}
/* Downtown_BreakFloorPanel (0x192130) */
static void panel_break(int i, int f)
{
    int g = f > 1 ? 1 : f;
    s_breaker = f;
    s_panels |= 1u << i;
    s_panel_t = 100;
    s_pfx.on = 1; s_pfx.age = 0; s_pfx.seed = new_seed();
    s_pfx.q[0] = q8(px(g)); s_pfx.q[1] = q8(py(g)); s_pfx.q[2] = q8(pz(g));
    panel_fx_spawn();
    d2s_fx_se_at_fighter(0x1B1, f);
}
/* Downtown_TryBreakFloorPanel (0x192520) */
static void panel_try_break(int f)
{
    int i;
    for (i = 0; i < N_PANELS; i++) {
        uint32_t l = d2s_fx_locator(0x12, i, s_k);
        float dx, dz;
        if (!l || panel_broken(i)) continue;
        dx = fabsf(MEMF(l + 0x30) - px(f)); dz = fabsf(MEMF(l + 0x38) - pz(f));
        if (dx <= 1.1165f && dz <= 1.1165f) panel_break(i, f);
    }
}
/* Downtown_ResetFloorPanels (0x18F740): the panels stay broken over a
 * match's rounds; whole again on its first round and in the menu */
static void panels_reset(void)
{
    int i;
    s_breaker = 2;
    s_panel_t = -1;
    for (i = 0; i < N_PANELS; i++) {
        uint32_t l = d2s_fx_locator(0x12, i, s_k);
        s_panel_y[i] = l ? MEMF(l + 0x34) : 0.0f;
    }
    if ((MEM8(D2S_PLAYERS + P_WINS) != 0 || MEM8(D2S_PLAYERS + 0x68u + P_WINS) != 0) && !s_menu) return;
    s_panels = 0;
}
static void panel_pools_reset(void)
{
    int i;
    memset(s_pdebris, 0, sizeof s_pdebris);
    for (i = 0; i < 100; i++) s_pdebris[i].life = -1;   /* 0x18DDB0 */
    s_dust_f = 0;                                       /* 0x18FD30 */
    memset(s_dust_c, 0, sizeof s_dust_c);
    for (i = 0; i < 80; i++) { s_dust[i].life = -1; s_dust[i].far = 0; }
    s_pfx.on = 0;
}
/* Downtown_UpdatePanelDebris (0x18FB10) */
static void panel_debris_update(void)
{
    float st = step_pos();
    int i;
    if (!s_anim) return;
    for (i = 0; i < 100; i++) {
        Debris *q = &s_pdebris[i];
        float g, z, x;
        if (q->life <= 0) continue;
        q->p[1] = q->v[1] * st + q->p[1];
        z = q->v[2] * st + q->p[2];
        q->ry = (int16_t)(q->ry + (int16_t)(int)((float)q->sy * st));
        x = q->v[0] * st + q->p[0];
        q->rx = (int16_t)(q->rx + (int16_t)(int)((float)q->sx * st));
        q->p[0] = x; q->p[2] = z;
        q->v[1] -= st * 0.004f;
        g = d2s_ground_height(x, z);
        if (q->p[1] < g - 1.0f) {
            float k = q->kind == 1 ? 0.6f : 1.0f;
            q->v[1] = q->v[1] * k * -0.72f;
            q->v[0] = q->v[0] * k * 0.7f;
            q->v[2] = q->v[2] * k * 0.7f;
            q->sy = (int16_t)(int)((float)-(int)q->sy * 0.65f);
            q->bounces++;
            q->sx = (int16_t)(int)((float)-(int)q->sx * 0.65f);
            if ((int)(k * 5.0f) <= (int)q->bounces) {
                q->v[0] = q->v[1] = q->v[2] = 0.0f;
                q->p[1] = g - 1.0f;
            }
        }
        if (q->bounces) {
            q->life = (int16_t)(q->life - istep_dec());
            if (q->life < 0) q->life = 0;
        }
    }
}
/* Downtown_UpdatePanelDust (0x190000) */
static void panel_dust_update(void)
{
    float st = step_pos(), ex = d2s_eye[0], ez = d2s_eye[2], fd;
    int i, f = s_dust_f > 1 ? 1 : s_dust_f;
    if (!s_anim) return;
    fd = (px(f) - ex) * (px(f) - ex) + (pz(f) - ez) * (pz(f) - ez);
    for (i = 0; i < 80; i++) {
        Dust *q = &s_dust[i];
        float d;
        if (q->life < 0) continue;
        q->p[1] = q->v[1] * st + q->p[1];
        q->p[0] = q->v[0] * st + q->p[0];
        q->p[2] = q->v[2] * st + q->p[2];
        d = (q->p[0] - ex) * (q->p[0] - ex) + (q->p[2] - ez) * (q->p[2] - ez);
        q->far = fd <= d;
        if (++q->stage > 8) q->stage = 8;
        if (q->life < 20) {
            q->a -= st * 0.025f;
            if (q->a <= 0.0f) q->life = -1;
        } else {
            float s = st * 0.04f + q->s;
            q->a = st * 0.1f + q->a;
            q->s = s > 0.5f ? 0.5f : s < 0.01f ? 0.01f : s;
            q->life = (int16_t)(q->life - istep_dec());
        }
        q->a = q->a > 0.4f ? 0.4f : q->a < 0.0f ? 0.0f : q->a;
    }
}
/* Downtown_DrawFloorPanels (0x18F7B0) */
static void panels_draw(void)
{
    int i;
    for (i = 0; i < N_PANELS; i++) {
        uint32_t l = d2s_fx_locator(0x12, i, s_k);
        if (!l) continue;
        d2s_w = s_stage;
        d2s_w_translate(MEMF(l + 0x30), MEMF(l + 0x34), MEMF(l + 0x38));
        if (!panel_broken(i)) {
            int16_t x = xs16(X_PANEL_EXTRA + (uint32_t)i * 2u);
            if (obj_ok(O_PANEL)) d2s_draw_opaque(O_PANEL);
            if (x != -1 && obj_ok((uint16_t)x)) { d2s_w = s_stage; d2s_draw_opaque((uint16_t)x); }
        } else if (obj_ok(O_PANEL_BRK)) d2s_draw_opaque(O_PANEL_BRK);
    }
}
/* Downtown_DrawPanelDebris (0x18DE00) */
static void panel_debris_draw(void)
{
    int k, i;
    if (d2s_dbg() & DBG_NOFX) return;
    for (k = 0; k < 2; k++) {
        uint16_t o = xu16(X_PDEBRIS_OBJ + (uint32_t)k * 2u);
        for (i = 0; i < 100; i++) {
            const Debris *q = &s_pdebris[i];
            if (q->kind != (uint8_t)k || q->life <= 0) continue;
            d2s_w = s_stage;
            d2s_w_translate(q->p[0], q->p[1], q->p[2]);
            d2s_w_rot_y((uint32_t)(int32_t)q->ry);
            d2s_w_rot_x((uint32_t)(int32_t)q->rx);
            ex700(o, q->life < 20 ? (float)q->life / 20.0f : 1.0f);
        }
    }
}
/* Downtown_DrawPanelDust (0x18DF80, slots 1 / 3) */
static void panel_dust_draw(int far)
{
    int i;
    for (i = 0; i < 80; i++) {
        const Dust *q = &s_dust[i];
        if (q->life < 0 || q->far != (uint8_t)far) continue;
        d2s_w = s_stage;
        d2s_w_translate(q->p[0], q->p[1], q->p[2]);
        w_mul(&s_bill);
        d2s_w_scale3(q->s, q->s, 1.0f);
        late_put_efc(xu16(X_DUST_EFC + (uint32_t)q->stage * 2u), q->a);
    }
}

/* ── fences (E14) ─────────────────────────────────────────────────────── */
typedef struct { uint32_t loc; uint8_t frame; int16_t timer; } Fence;
static Fence s_fence[64];        /* 0xE238D4 */
static int s_nfence;             /* 0xE23BD0 */
static struct { uint16_t group, key; uint32_t objs; int count, first; } s_fgrp[3];
static int s_fence_f = 2;        /* 0xE238E8 */
static int s_fence_cd;           /* 0xE238E9 */

/* Downtown_InitFences (0x190220) */
static void fences_init(void)
{
    int g, j;
    s_nfence = 0;
    s_fence_cd = 0; s_fence_f = 2;
    for (g = 0; g < 3; g++) {
        uint32_t r = X_FENCES + (uint32_t)g * 0x10u;
        s_fgrp[g].group = xu16(r); s_fgrp[g].key = xu16(r + 2);
        s_fgrp[g].objs = doa2u_xbe_u32(r + 4); s_fgrp[g].count = xs32(r + 8);
        s_fgrp[g].first = s_nfence;
        for (j = 0; j < s_fgrp[g].count && s_nfence < 64; j++, s_nfence++) {
            s_fence[s_nfence].loc = d2s_fx_locator(s_fgrp[g].group, j, s_k);
            s_fence[s_nfence].frame = 0;
            s_fence[s_nfence].timer = -1;
        }
    }
}
/* Downtown_TryWobbleFence (0x1902D0) */
static void fence_try_wobble(int f)
{
    float best = 1.0f, x = px(f), z = pz(f);
    int i, w = -1;
    s_fence_f = f;
    s_fence_cd = 10;
    for (i = 0; i < s_nfence; i++) {
        float dx, dz, d;
        if (!s_fence[i].loc) continue;
        dx = MEMF(s_fence[i].loc + 0x30) - x; dz = MEMF(s_fence[i].loc + 0x38) - z;
        d = dz * dz + dx * dx;
        if (d < best) { w = i; best = d; }
    }
    if (w < 0) return;
    s_fence[w].frame = 0;
    s_fence[w].timer = 25;
    d2s_fx_se_at_fighter(0x1B5, f);
}
/* Downtown_UpdateFences (0x1904E0), the live part */
static void fences_update(void)
{
    int i;
    if (!s_anim) return;
    if (s_step > 0.0f)
        for (i = 0; i < s_nfence; i++) {
            Fence *q = &s_fence[i];
            if (q->timer <= 0) continue;
            q->frame = (uint8_t)(((int)q->frame + 25 + (int)s_step) % 25);
            q->timer = (int16_t)(q->timer - istep_dec());
            if (q->timer < 0) { q->timer = 0; q->frame = 0; }
        }
    if (s_fence_cd > 0) {
        s_fence_cd -= istep_dec();
        if (s_fence_cd < 0) s_fence_cd = 0;
    }
}
/* Downtown_DrawFences (0x190780, op 7 of entries 0-2) */
static void fences_draw(const D2SFxEntry *e)
{
    int g, j;
    D2SMat w = d2s_w;
    uint16_t key = e ? e->occ : 0xFFFFu;
    for (g = 0; g < 3; g++) {
        if (s_fgrp[g].key != key) continue;
        for (j = 0; j < s_fgrp[g].count && s_fgrp[g].first + j < s_nfence; j++) {
            const Fence *q = &s_fence[s_fgrp[g].first + j];
            uint16_t fr = xu16(X_FENCE_FRAMES + (uint32_t)q->frame * 2u);
            d2s_w = s_stage;
            prop(xu16(s_fgrp[g].objs + (uint32_t)(fr + 3 * j) * 2u), e);
        }
    }
    d2s_w = w;
}

/* ── vehicles (E15-E19) ───────────────────────────────────────────────── */
typedef struct {
    uint16_t obj[5];
    float dir[3], dot, frame;    /* +0x08 / +0x18 / +0x1C */
    int countdown;               /* +0x20 */
} Vehicle;
static Vehicle s_veh[2];         /* 0x6F9160 */
static D2SFxTrack s_trk[2][5];   /* 0xE23B08 (a copy of 0x6F9080's) / 0x6F9080 */
static struct { uint32_t rec; int frame, veh, done; } s_vse[8];   /* 0x6F9670 */

static int vehicles_load(void)
{
    int v, k;
    for (v = 0; v < 2; v++) {
        uint32_t objs = doa2u_xbe_u32(X_VEHICLES + (uint32_t)v * 0x24u + 4u);
        for (k = 0; k < 5; k++) s_veh[v].obj[k] = xu16(objs + (uint32_t)k * 2u);
    }
    for (k = 0; k < 8; k++) {
        uint32_t r = X_VEH_SE + (uint32_t)k * 0x10u;
        s_vse[k].rec = doa2u_xbe_u32(r);
        s_vse[k].frame = xs32(r + 4);
        s_vse[k].veh = xs32(r + 8);
    }
    return doa2u_xbe_at(X_VEH_LIGHTS, 4u * 80u) != NULL && s_vse[0].rec != 0;
}
/* Downtown_StopVehicleSEs (0x1908B0): DOA2U stops its 8 sounds by SE id
 * (0x6F91A8); here the 8 records' emitters (the same sounds) */
static void vehicle_ses_stop(void)
{
    int k;
    for (k = 0; k < 8; k++) { s_vse[k].done = 0; d2s_se_fade_stop(s_vse[k].rec, 0); }
}
/* Downtown_InitVehicleTracks (0x190900) */
static void vehicles_init(void)
{
    uint32_t sec = d2s_fx_dat_section(2);
    int v, k;
    memset(s_trk, 0, sizeof s_trk);
    d2s_fx_tracks_layout(X_VEH_TRACKS, s_trk[1], 5);
    if (sec) d2s_fx_tracks_load(sec, s_trk[1], 5);
    memcpy(s_trk[0], s_trk[1], sizeof s_trk[1]);
    vehicle_ses_stop();
    for (v = 0; v < 2; v++) {
        memset(s_veh[v].dir, 0, sizeof s_veh[v].dir);
        s_veh[v].dot = 0.0f; s_veh[v].frame = 0.0f;
        for (k = 0; k < 5; k++) d2s_fx_track_set(&s_trk[v][k], 370.0f);
        s_veh[v].countdown = -1;
    }
    if (s_menu) { s_veh[0].countdown = 0x4B0; s_veh[1].countdown = 0x514; vehicle_ses_stop(); }
}
/* Downtown_AnimateVehicles (0x190A20) */
static void vehicle_animate(int v)
{
    Vehicle *q = &s_veh[v];
    D2SMat w = d2s_w;
    float d;
    int k;
    w_ident();
    d2s_fx_track_apply(&s_trk[v][0]);
    q->dir[0] = -d2s_w.m[8]; q->dir[1] = -d2s_w.m[9]; q->dir[2] = -d2s_w.m[10];   /* (0, 0, -1) through it */
    d2s_w = w;
    d = q->dir[0] * s_eyevec[0] + q->dir[1] * s_eyevec[1] + q->dir[2] * s_eyevec[2];
    q->dot = d <= 0.0f ? 0.0f : d;
    if (!s_anim) return;
    q->frame = q->countdown < 1 ? s_trk[v][0].frame[0] : (float)-q->countdown;
    if (q->countdown != -1) {
        q->countdown -= istep_dec();
        if (q->countdown < 1) {
            for (k = 0; k < 5; k++) d2s_fx_track_set(&s_trk[v][k], 0.0f);   /* FUN_0018E020 */
            q->countdown = -1;
        }
    }
    for (k = 0; k < 5; k++) d2s_fx_track_advance(&s_trk[v][k], s_step);
}
/* Downtown_UpdateVehicles (0x1925D0); rp: a played replay record set them */
static void vehicles_update(int rp)
{
    int v, k;
    if (!rp && !s_menu && s_veh[1].countdown == -1 && 371.0f <= s_veh[1].frame) {
        int r = irnd();
        s_veh[0].countdown = r % 0x191 + 500;
        s_veh[1].countdown = r % 0x191 + 600;
        vehicle_ses_stop();
    }
    for (v = 0; v < 2; v++) {
        float p[3];
        D2SFxEntry *e = ent(12 + v);
        vehicle_animate(v);
        d2s_fx_track_pos(&s_trk[v][0], p);
        s_cyl[v].x = p[0]; s_cyl[v].y0 = p[1] + 1.0f; s_cyl[v].z = p[2] - 1.8f;
        s_cyl[v].pad = 1.0f; s_cyl[v].y1 = 2.5f; s_cyl[v].r = 3.3f;
        if (e) { e->px = s_cyl[v].x; e->pz = s_cyl[v].z; e->radius = 3.3f; }
    }
    if (!s_anim) return;
    for (k = 0; k < 8; k++) {
        float p[4] = { 0.0f, 0.0f, 0.0f, 0.0f };
        int vi = s_vse[k].veh;
        if (vi >= 0 && vi < 2) d2s_fx_track_pos(&s_trk[vi][0], p);
        if (!s_vse[k].done) {
            if (s_vse[k].frame <= (int)s_veh[0].frame) {
                if (vi < 0 || vi > 1) d2s_se_trigger(s_vse[k].rec, NULL);
                else d2s_fx_se_at(s_vse[k].rec, p);   /* TriggerStageSoundAtPoint */
                s_vse[k].done = 1;
            }
        } else if (vi >= 0 && vi < 2) d2s_se_move(s_vse[k].rec, p);
    }
}
/* Downtown_DrawVehicles (0x192790) under Downtown_SetVehicleLights (0x191410) */
static void vehicles_draw(void)
{
    const uint32_t *l = (const uint32_t *)doa2u_xbe_at(X_VEH_LIGHTS, 4u * 80u);
    int v, k;
    if (l) d2s_apply_lights(l, 0);
    for (v = 0; v < 2; v++)
        for (k = 0; k < 5; k++) {
            d2s_w = s_stage;
            d2s_fx_track_apply(&s_trk[v][k]);
            prop(s_veh[v].obj[k], ent(12 + v));
        }
    lights_restore();
}
/* Downtown_DrawHeadlightBeams (0x190B30, slot 0, entry 13) */
static void beams_draw(const D2SFxEntry *e)
{
    int n = d2s_fx_locator_count(0xC, s_k), v, i;
    float a = prop_alpha(e);
    for (v = 0; v < 2; v++) {
        D2SMat m;
        d2s_w = s_stage;
        d2s_fx_track_apply(&s_trk[v][0]);
        m = d2s_w;
        for (i = 0; i < n; i++) {
            uint32_t r = d2s_fx_locator(0xD, i, s_k);
            if (!r) continue;
            d2s_w = m;
            d2s_w_translate(MEMF(r), MEMF(r + 4), MEMF(r + 8));
            late_add(O_BEAM, a);
        }
    }
}
/* Downtown_DrawVehicleLights (0x190CA0, slot 1, entry 13) */
static void vehicle_lights_draw(const D2SFxEntry *e)
{
    int v, i, n;
    float ea = e ? e->alpha : 1.0f, pa = prop_alpha(e);
    for (v = 0; v < 2; v++) {
        D2SMat m;
        d2s_w = s_stage;
        d2s_fx_track_apply(&s_trk[v][0]);
        m = d2s_w;
        n = d2s_fx_locator_count(0xC, s_k);
        for (i = 0; i < n; i++) {
            uint32_t r = d2s_fx_locator(0xC, i, s_k);
            if (!r) continue;
            d2s_w = m;
            d2s_w_translate(MEMF(r), MEMF(r + 4), MEMF(r + 8));
            late_add(O_VLIGHT, ea * s_veh[v].dot);
        }
        if (v == 1) {
            float s = (fsin((int)((float)s_counter * 2000.0f)) + 1.0f) * 0.5f;
            for (i = 0; i < n; i++) {
                uint32_t r = d2s_fx_locator(0xE, i, s_k);
                D2SMat w;
                if (!r) continue;
                d2s_w = m;
                d2s_w_translate(MEMF(r), MEMF(r + 4), MEMF(r + 8));
                w_reset_rot();
                w_mul(&s_bill);
                w = d2s_w;
                d2s_w_scale3(s, s, 1.0f);
                late_add(O_BLINK_A, pa);
                d2s_w = w;
                d2s_w_scale3(1.0f - s, 1.0f - s, 1.0f);
                late_add(O_BLINK_B, pa);
            }
        }
    }
}

/* ── the dust cloud's props (E20) ─────────────────────────────────────── */
static struct { uint16_t obj; float dist; int far; } s_prop[7];   /* 0x6F96F0 */
static int props_load(void)
{
    int i;
    for (i = 0; i < 7; i++) s_prop[i].obj = xu16(X_PROPS + (uint32_t)i * 0xCu);
    return s_prop[0].obj != 0;
}
static void props_reset(void)   /* Downtown_ResetDepthSortedProps (0x18E0E0) */
{
    int i;
    for (i = 0; i < 7; i++) {
        s_prop[i].dist = 0.0f; s_prop[i].far = 0;
        if (obj_ok(s_prop[i].obj)) d2s_fx_render_flags(d2s_obj_at(s_prop[i].obj), 1, 0);
    }
}
static void props_sort(void)    /* Downtown_DrawDepthSortedProps (0x190F90) */
{
    float ex = d2s_eye[0], ez = d2s_eye[2], dx = s_dust_c[0] - ex, dz = s_dust_c[2] - ez;
    int i;
    for (i = 0; i < 7; i++) {
        uint32_t r = d2s_fx_locator(0x19, i, s_k);
        float d;
        if (!r) continue;
        d = (MEMF(r) - ex) * (MEMF(r) - ex) + (MEMF(r + 8) - ez) * (MEMF(r + 8) - ez);
        s_prop[i].dist = d;
        s_prop[i].far = !(d <= dx * dx + dz * dz);
    }
}
static void dust_cloud_draw(int far)   /* Downtown_DrawDustCloud (0x18E120) */
{
    int i;
    d2s_w = s_stage;
    for (i = 0; i < 7; i++)
        if (s_prop[i].far == far) { late_put(s_prop[i].obj, 1.0f); late_put(s_prop[i].obj, 1.0f); }
}

/* ── small scenery (E25-E29) ──────────────────────────────────────────── */
/* Downtown_DrawObject3B (0x18E190): an object at a locator group's
 * matrices (0x267590, mode 3) by the entry's occluder */
static void at_group(const D2SFxEntry *e, uint32_t pairs, int n, uint32_t obj, uint8_t inst)
{
    D2SFxInstDraw d;
    if (!obj_ok(obj)) return;
    memset(&d, 0, sizeof d);
    d.e = e; d.xbe_pairs = pairs; d.npairs = n; d.obj = obj; d.mode = 3;
    d.inst_a = inst; d.base = &s_stage; d.k = s_k;
    d2s_fx_sfx_draw_at_group(&s_fx, &d);
}
/* the same under SetBlendFunc(0x302, 1) (0x191170 / 0x1911B0): blended
 * there and then, or into the last list while faded in the opaque mode
 * (0x400; the list keeps the factors) */
static void at_group_add(const D2SFxEntry *e, uint32_t pairs, int n, uint32_t obj)
{
    D2SFxEntry c;
    float a = prop_alpha(e);
    int om = s_fx.opaque_mode;
    if (!(a > 0.0f) || !obj_ok(obj) || !s_budget) return;
    if (e) c = *e; else { memset(&c, 0, sizeof c); c.occ = 0xFFFFu; c.enabled = 1; }
    c.hidden = 1; c.draw_hidden = 1; c.alpha = a;   /* DrawPropObject's faded path: d2s_draw_alpha */
    s_fx.opaque_mode = om && a < 1.0f;
    d2s_set_blend(0x302, 1);
    at_group(&c, pairs, n, obj, 0);
    d2s_set_blend(0x302, 0x303);
    s_fx.opaque_mode = om;
}
/* Downtown_DrawBlinkingSign (0x191040, slot 1) */
static void sign_draw(void)
{
    int n = d2s_fx_locator_count(0xF, s_k), i;
    float t = 1.0f - (float)(s_counter % 25) * 0.04f, a = ((s_counter / 25) & 1) == 0 ? 1.0f - t * t : t * t;
    for (i = 0; i < n; i++) {
        uint32_t r = d2s_fx_locator(0xF, i, s_k);
        if (!r) continue;
        d2s_w = s_stage;
        d2s_w_translate(MEMF(r), MEMF(r + 4), MEMF(r + 8));
        late_add(O_SIGN, a);
    }
}
/* Downtown_DrawLampGlows (0x1911F0, slot 1; the dummy entry and entry 10) */
static void glows_draw(const D2SFxEntry *e)
{
    int k, n, i;
    if (!e) e = &s_dummy;
    for (k = 0; k < 2; k++) {
        uint16_t occ = xu16(X_PAIRS_LAMP + (uint32_t)k * 4u), grp = xu16(X_PAIRS_LAMP + (uint32_t)k * 4u + 2u);
        if (e->occ != occ) continue;
        n = d2s_fx_locator_count(grp, s_k);
        for (i = 0; i < n; i++) {
            uint32_t r = d2s_fx_locator(grp, i, s_k), ro = d2s_fx_locator_rot(grp, i, s_k), sc = d2s_fx_locator_scale(grp, i, s_k);
            if (!r || !ro || !sc) continue;
            d2s_w = s_stage;
            d2s_w_translate(MEMF(r), MEMF(r + 4), MEMF(r + 8));
            d2s_w_rot_z((uint32_t)(int32_t)(MEMF(ro + 8) * 182.04445f));
            d2s_w_rot_y((uint32_t)(int32_t)(MEMF(ro + 4) * 182.04445f));
            d2s_w_rot_x((uint32_t)(int32_t)(MEMF(ro) * 182.04445f));
            d2s_w_rot_y(d2s_yaw);
            d2s_w_scale3(MEMF(sc), MEMF(sc + 4), MEMF(sc + 8));
            late_add(O_GLOW, e->alpha);
            d2s_w = s_stage;
            d2s_w_translate(MEMF(r), MEMF(r + 4), MEMF(r + 8));
            d2s_w_rot_z((uint32_t)(int32_t)(MEMF(ro + 8) * 182.04445f));
            d2s_w_rot_y((uint32_t)(int32_t)(MEMF(ro + 4) * 182.04445f));
            d2s_w_rot_x((uint32_t)(int32_t)(MEMF(ro) * 182.04445f));
            d2s_w_translate(0.0f, -0.04f, 0.0f);
            d2s_w_scale3(MEMF(sc), MEMF(sc + 4), MEMF(sc + 8));
            late_add(O_GLOW_BASE, e->alpha);
        }
        return;
    }
}

/* the scenery lists' callbacks (DOA2U code the lists name) */
static void fx_call(uint32_t fn, D2SFxEntry *e, uint32_t arg)
{
    switch (fn) {
    case 0x18ED40u: windows_draw(e); break;                          /* Downtown_DrawShopWindows */
    case 0x190780u: fences_draw(e); break;                           /* Downtown_DrawFences */
    case 0x191150u: at_group(e, X_PAIRS_3B, 2, O_3B, (uint8_t)arg); break;   /* _DrawObject3BGroupA */
    case 0x191170u: at_group_add(e, X_PAIRS_D, 4, O_D); break;       /* _DrawObjectDPerGroup */
    case 0x1911B0u: at_group_add(e, X_PAIRS_E, 2, O_E); break;       /* _DrawObjectEPerGroup */
    case 0x191450u:                                                  /* _DrawRandomVariant */
        prop(xu16(X_VARIANT_OBJ + (uint32_t)s_variant * 2u), e);
        break;
    case 0x4BA60u: break;                                            /* RET */
    default: {
        static uint32_t s_warned;
        if (s_warned != fn) { s_warned = fn; fprintf(stderr, TAG " scenery list: callback %08X not ported\n", fn); fflush(stderr); }
        break; }
    }
}

/* ── the fade overrides (E22) ─────────────────────────────────────────── */
/* Downtown_UpdateFadeIgnoreOutside (0x191480): a fighter off the floor
 * (DOA2U floor value > 14) behind a wall is left out of the occluder tests;
 * both out: neither. DOA2U's FindNearestWallForFighter distance <= 0 (behind
 * the wall) is taken as off the converted ground's floor. */
static void fade_ignore(void)
{
    int ig[2] = { 0, 0 }, f, k;
    for (f = 0; f < 2; f++) {
        float b[4] = { 0.0f, 0.0f, 0.0f, 0.0f };
        if (s_menu || !d2s_fighter_shown(f)) continue;
        d2s_bone_pos(f, 0, b);
        if (doa2u_stage_floor_type(ST, 0, b[0], b[2]) > 14) ig[f] = 1;
    }
    if (ig[0] && ig[1]) ig[0] = ig[1] = 0;
    for (k = 0; k < 4; k++) {
        D2SFxEntry *e = ent(xu16(X_IGNORE_ENT + (uint32_t)k * 2u));
        if (e) { e->ignore[0] = (uint8_t)ig[0]; e->ignore[1] = (uint8_t)ig[1]; }
    }
}
/* Downtown_ForceFadeOpaqueOnFreestep (0x1915A0): the eye over the floor and
 * a fighter in the free-step jump (JUMPING, move 0x35): entries 0-3 shown */
static void fade_force(void)
{
    int f, k;
    if (s_menu || doa2u_stage_floor_type(ST, 0, d2s_eye[0], d2s_eye[2]) > 14) return;
    for (f = 0; f < 2; f++) {
        uint32_t p = D2S_PLAYERS + (uint32_t)f * 0x68u;
        if (!d2s_fighter_shown(f) || MEM8(p + P_STATE) != 1 || (MEM16(p + P_MOVE) & 0x7FFFu) != 0x35u) continue;
        for (k = 0; k < 4; k++) {
            D2SFxEntry *e = ent(xu16(X_IGNORE_ENT + (uint32_t)k * 2u));
            if (e) { e->hidden = 0; e->alpha = 1.0f; }
        }
        return;
    }
}

/* ── the stage event (Downtown_OnStageEvent 0x1928C0) ─────────────────── */
static void on_event(int f, int kind, int wall2u)
{
    int k = kind & 0xFF;
    uint32_t slot = MEM8(A_STAGE_BANK_INDEX);
    if (f < 0 || f > 1 || !s_inited || d2s_replay() || !MEM32(A_SLOT_FILES + slot * 12u)) return;   /* a replay's breaks come with its records */
    s_k = (int)(slot & 3u);
    d2s_fx_locators_build(d2s_fx_dat_section(0), s_k);
    if (k == D2S_EV_SLAM_GROUND) panel_try_break(f);
    else if ((k == D2S_EV_SLAM_WALL || k == D2S_EV_SPLAT) && (wall2u == 0x1F || wall2u == 0x20)) {
        window_try_break(f);
        fence_try_wobble(f);
    }
    if (d2s_test()) { fprintf(stderr, TAG " event P%d kind %02X wall %d: panels %05X\n", f + 1, kind, wall2u, s_panels); fflush(stderr); }
}
void dt_event(int f, int kind, int wall2u)
{
    s_core_events = 1;
    on_event(f, kind, wall2u);
}
/* the core's events_frame (d2s.c) while GuestStage.event is not wired: the
 * same state edges, read here (TODO core: k_g's event = dt_event) */
static void events_poll(void)
{
    static uint8_t prev[2][2];
    int f;
    if (s_core_events) return;
    if (!d2s_live_fight() || MEM8(A_PAUSED) == 1) { memset(prev, 0, sizeof prev); return; }
    for (f = 0; f < 2; f++) {
        uint32_t p = D2S_PLAYERS + (uint32_t)f * 0x68u;
        uint8_t slam = (uint8_t)d2s_slam_type(f), splat = MEM8(p + P_SPLAT);
        int w = -1;
        if ((slam && slam != prev[f][0]) || (splat && splat != prev[f][1]))
            w = doa2u_stage_wall_type2u(ST, 0, MEMF(p + P_X), MEMF(p + P_Z), 1.5f, NULL);
        if (slam != prev[f][0] && (slam == 1 || slam == 4)) on_event(f, D2S_EV_SLAM_GROUND | slam << 8, w);
        if (slam != prev[f][0] && slam == 2) on_event(f, D2S_EV_SLAM_WALL, w);
        if (splat != prev[f][1] && splat == 1) on_event(f, D2S_EV_SPLAT, w);
        prev[f][0] = slam; prev[f][1] = splat;
    }
}

/* ── the replay (rule 10) ──────────────────────────────────────────────
 * DOA2U (DOA2.xbe): one word in each replay record, ReplayDataPtr + 0x44,
 * written in INTRO / FIGHT / KO (the played record: DAT_008A7EDC + 0x44):
 * bits 0-16 the panels, 17-18 the breaker, 19-22 the windows, 23-24 the
 * fence wobble's fighter (2 none; named while fewer than 4 frames of the
 * 10-frame cooldown 0xE238E9 have gone). In REPLAY played forwards
 * (Stage_IsReplayPlayback 0x18E360 is 0: 0x8A7ED4 clear) UpdateFloorPanels
 * 0x1921A0 breaks a whole panel whose bit is set (BreakFloorPanel: fresh
 * debris and dust), UpdateShopWindows 0x191B70 a window, UpdateFences
 * 0x1904E0 wobbles the fence nearest the named fighter; either way a broken
 * panel / window whose bit is clear is whole again. StageWork +0x87 (the
 * replay's start, ResetStageFrameFlags 0x14C280) or a backwards frame
 * clears the panels' debris and dust pools and the broken windows' pieces
 * (the windows stay broken); Init / ResetStageState 0x192900 do not run
 * (UpdateAndDraw 0x1929A0 resets for the menu backdrop only, 0xE23AF0). The
 * trains, vehicles and frame counter are not recorded: DOA2U runs them on
 * from the KO by the replay's time step.
 *
 * Here each record gives its frame's state outright (rule 10 asks the
 * fight's frame, also for the trains and vehicles), and nothing is detected
 * again in the replay. Bytes:
 *   0-3   u32 DOA2U's word (bits 0-24) | 25-26 the trains' active bits, 27
 *         the variant prop (Init's random pick), 28-29 the last window
 *         break's window, 30 its smoke fighter, 31 1 = written;
 *   4-7   s16 x 2 the trains' positions (1/64);
 *   8-11  u16 x 2 the vehicles' track frames (whole frames in a fight);
 *   12-13 u16 the frame counter (the sign's and the vehicle lights' blink);
 *   14-19 u16 x 3 wobbling fences, index | timer << 6 | frame << 11 (0xFFFF none);
 *   20-21 u16 the last panel break's seed, 22 the updates since (0 none,
 *         255 long gone), 23 the same for the last window break, 24-25 its seed;
 *   26-31 s16 x 3 the panel breaker's position at the break (1/256).
 * The record is written after the update: a break's record already has its
 * pieces one update on. A played record whose break is not the one shown
 * (another seed or position, or fewer updates: rewinding) throws the
 * pieces again from the seed and steps them on to the record's count, so a
 * break before the replay's first frame shows its pieces where they lie,
 * never thrown again. The slowed replay plays a record on two frames: the
 * second changes nothing. */
#define RP_WRITTEN 0x80000000u
static struct {
    uint8_t b[D2S_REPLAY_BYTES], last[D2S_REPLAY_BYTES];
    int fed, any, applied;
    uint32_t live_panels;        /* the fight's end, put back when the replay ends */
    int live_breaker;
    uint8_t live_win[4];
} s_rp;
static void put16(uint8_t *b, unsigned v) { b[0] = (uint8_t)v; b[1] = (uint8_t)(v >> 8); }
static unsigned get16(const uint8_t *b) { return (unsigned)b[0] | (unsigned)b[1] << 8; }

static uint32_t word_now(void)
{
    uint32_t w = s_word & ~0x1FFFFFFu;
    int i;
    w |= s_panels & 0x1FFFFu;
    w |= (uint32_t)(s_breaker & 3) << 17;
    for (i = 0; i < 4; i++) w |= (uint32_t)(s_win[i].broken & 1) << (19 + i);
    w |= (10 - s_fence_cd < 4) ? (uint32_t)(s_fence_f & 3) << 23 : 0x1000000u;
    return w;
}
/* the pools' updates of a frame, with their breaks' counts */
static void window_fx_update(void)
{
    windows_update();
    window_debris_update();
    window_smoke_update();
    if (s_anim && s_wfx.on && s_wfx.age < 255) s_wfx.age++;
}
static void panel_fx_update(void)
{
    panel_debris_update();
    panel_dust_update();
    if (s_anim && s_pfx.on && s_pfx.age < 255) s_pfx.age++;
}
/* DOA2U's +0x87 at the replay's start (the branches of UpdateFloorPanels /
 * UpdateShopWindows; the core's d2s_take_reset): the pools only */
static void replay_reset(void)
{
    panel_pools_reset();
    window_pools_reset();
    s_rp.applied = 0;
}
void dt_replay(uint8_t *b, int play)
{
    uint32_t w;
    int i, n;
    if (!s_inited || !b) return;
    if (!play) {
        w = (word_now() & 0x1FFFFFFu) | (s_train[0].active ? 1u << 25 : 0u) | (s_train[1].active ? 1u << 26 : 0u) |
            (uint32_t)(s_variant & 1) << 27 | (uint32_t)(s_wfx.w & 3) << 28 | (uint32_t)(s_wfx.f & 1) << 30 | RP_WRITTEN;
        memcpy(b, &w, 4);
        for (i = 0; i < 2; i++) {
            float p = s_train[i].pos * 64.0f, f = s_trk[i][0].frame[0];
            p = p > 32767.0f ? 32767.0f : p < -32767.0f ? -32767.0f : p;
            put16(b + 4 + i * 2, (uint16_t)(int16_t)(p < 0.0f ? p - 0.5f : p + 0.5f));
            put16(b + 8 + i * 2, f <= 0.0f ? 0u : f >= 65535.0f ? 65535u : (unsigned)(f + 0.5f));
        }
        put16(b + 12, (unsigned)s_counter);
        for (i = n = 0; i < s_nfence && n < 3; i++)
            if (s_fence[i].timer > 0)
                put16(b + 14 + 2 * n++, (unsigned)i | (unsigned)(s_fence[i].timer & 31) << 6 | (unsigned)(s_fence[i].frame & 31) << 11);
        for (; n < 3; n++) put16(b + 14 + 2 * n, 0xFFFFu);
        put16(b + 20, s_pfx.seed);
        b[22] = s_pfx.on ? (s_pfx.age ? s_pfx.age : 1) : 0;
        b[23] = s_wfx.on ? (s_wfx.age ? s_wfx.age : 1) : 0;
        put16(b + 24, s_wfx.seed);
        for (i = 0; i < 3; i++) put16(b + 26 + i * 2, (uint16_t)s_pfx.q[i]);
        return;
    }
    memcpy(&w, b, 4);
    if (!(w & RP_WRITTEN)) return;
    if (!s_rp.any) {   /* the replay's first record: the fight's end kept */
        s_rp.live_panels = s_panels;
        s_rp.live_breaker = s_breaker;
        for (i = 0; i < 4; i++) s_rp.live_win[i] = s_win[i].broken;
    }
    memcpy(s_rp.b, b, D2S_REPLAY_BYTES);
    s_rp.fed = s_rp.any = 1;
    /* the panels at once: DOA3's fighter code samples the floor (dt_height)
     * before this frame's draw */
    s_panels = w & 0x1FFFFu;
    s_breaker = (int)(w >> 17) & 3;
}
/* the played record into the stage, in the draw after the reset (the first
 * record comes before the replay start's reset runs) */
static void replay_apply(void)
{
    const uint8_t *b = s_rp.b;
    uint32_t w, keep = s_rng;
    float step = s_step;
    int i, k, anim = s_anim;
    unsigned age;
    if (!s_rp.fed) return;
    s_rp.fed = 0;
    if (s_rp.applied && !memcmp(s_rp.last, b, D2S_REPLAY_BYTES)) return;
    memcpy(s_rp.last, b, D2S_REPLAY_BYTES);
    s_rp.applied = 1;
    memcpy(&w, b, 4);
    s_panels = w & 0x1FFFFu;
    s_breaker = (int)(w >> 17) & 3;
    for (i = 0; i < 4; i++) s_win[i].broken = (uint8_t)((w >> (19 + i)) & 1u);
    s_variant = (int)(w >> 27) & 1;
    for (i = 0; i < 2; i++) {
        s_train[i].active = (int)(w >> (25 + i)) & 1;
        s_train[i].pos = (float)(int16_t)get16(b + 4 + i * 2) / 64.0f;
        s_train[i].head = s_train[i].dir == 1 ? s_train[i].pos + 97.5f : s_train[i].pos - 6.5f;
        for (k = 0; k < 5; k++) d2s_fx_track_set(&s_trk[i][k], (float)get16(b + 8 + i * 2));
    }
    s_counter = (int)get16(b + 12);
    for (i = 0; i < s_nfence; i++) if (s_fence[i].timer > 0) { s_fence[i].timer = 0; s_fence[i].frame = 0; }
    for (k = 0; k < 3; k++) {
        unsigned v = get16(b + 14 + 2 * k);
        if (v == 0xFFFFu || (int)(v & 63u) >= s_nfence) continue;
        s_fence[v & 63u].timer = (int16_t)((v >> 6) & 31u);
        s_fence[v & 63u].frame = (uint8_t)((v >> 11) & 31u);
    }
    /* the breaks' pieces, stepped as the fight's updates did (step 1) */
    s_anim = 1; s_step = 1.0f;
    age = b[22];
    {
        uint16_t seed = (uint16_t)get16(b + 20);
        int16_t q[3];
        for (k = 0; k < 3; k++) q[k] = (int16_t)get16(b + 26 + k * 2);
        if (!age) { if (s_pfx.on) panel_pools_reset(); }
        else {
            if (!s_pfx.on || s_pfx.seed != seed || memcmp(s_pfx.q, q, sizeof q) || s_pfx.age > age) {
                panel_pools_reset();
                s_pfx.on = 1; s_pfx.seed = seed; memcpy(s_pfx.q, q, sizeof q);
                s_pfx.age = 0;
                if (age == 255) {   /* long gone: no pieces; the dust's centre stays (the props' split) */
                    s_pfx.age = 255;
                    s_dust_f = s_breaker > 1 ? 1 : s_breaker;
                    for (k = 0; k < 3; k++) s_dust_c[k] = dq8(q[k]);
                } else panel_fx_spawn();
            }
            while (s_pfx.age < age) panel_fx_update();
        }
    }
    age = b[23];
    {
        uint16_t seed = (uint16_t)get16(b + 24);
        uint8_t ww = (uint8_t)((w >> 28) & 3u), wf = (uint8_t)((w >> 30) & 1u);
        if (!age) { if (s_wfx.on) window_pools_reset(); }
        else {
            if (!s_wfx.on || s_wfx.seed != seed || s_wfx.w != ww || s_wfx.f != wf || s_wfx.age > age) {
                window_pools_reset();
                s_wfx.on = 1; s_wfx.seed = seed; s_wfx.w = ww; s_wfx.f = wf;
                s_wfx.age = 0;
                if (age == 255) { s_wfx.age = 255; s_smoke_f = wf; }
                else window_fx_spawn();
            }
            while (s_wfx.age < age) window_fx_update();
        }
    }
    s_anim = anim; s_step = step;
    s_rng = keep;
    if (d2s_test()) {   /* testing: the record's breaks, on a change */
        static uint32_t s_lw = ~0u;
        if ((w & 0x7FFFFFFu) != s_lw) {
            fprintf(stderr, TAG " replay record: panels %05X breaker %u windows %X fence %u, panel pieces %u, window pieces %u\n",
                    w & 0x1FFFFu, (w >> 17) & 3u, (w >> 19) & 15u, (w >> 23) & 3u, b[22], b[23]);
            fflush(stderr);
            s_lw = w & 0x7FFFFFFu;
        }
    }
}
/* the replay is over: the fight's end again (a skipped replay stopped short
 * of it; the panels last into the next round) */
static void replay_end(void)
{
    int i;
    if (!s_rp.any || d2s_replay()) return;
    s_panels = s_rp.live_panels;
    s_breaker = s_rp.live_breaker;
    for (i = 0; i < 4; i++) s_win[i].broken = s_rp.live_win[i];
    s_rp.any = s_rp.fed = s_rp.applied = 0;
}

/* ── boot, init, the frame ────────────────────────────────────────────── */
static int tables_load(void)
{
    int ok = 1;
    ok &= thresholds_load();
    ok &= trains_load();
    ok &= windows_load();
    ok &= panels_load();
    ok &= vehicles_load();
    ok &= props_load();
    if (!doa2u_xbe_at(X_FADE_ENTRIES, N_FADE * 0x38u) || !doa2u_xbe_at(X_SEG_POINTS, N_SEG * 8u)) ok = 0;
    return ok;
}
int dt_boot(void)
{
    if (!tables_load()) {
        fprintf(stderr, TAG " its tables could not be read from DOA2.xbe\n");
        fflush(stderr);
        return 0;
    }
    s_ready = 1;
    return 1;
}
/* Footsteps: GetStageSurfaceType (0x14A4C0) returns 0 for Downtown */
int dt_surface(float x, float z) { (void)x; (void)z; return 0; }

/* Downtown_BuildFrameMatrices (0x18E4E0) */
static void frame_matrices(void)
{
    float n;
    d2s_m_copy_from_guest(&d2s_world, A_WORLD_MATRIX);
    d2s_w = d2s_world;
    d2s_w_translate(0.0f, 1.0f, 0.0f);
    s_stage = d2s_w;
    w_ident();
    d2s_w_rot_y(d2s_yaw);
    d2s_w_rot_x((uint32_t)(-(int32_t)d2s_pitch) & 0xFFFFu);
    s_bill = d2s_w;
    s_eyevec[0] = d2s_target[0] - d2s_eye[0];
    s_eyevec[1] = d2s_target[1] - d2s_eye[1];
    s_eyevec[2] = d2s_target[2] - d2s_eye[2];
    n = sqrtf(s_eyevec[0] * s_eyevec[0] + s_eyevec[1] * s_eyevec[1] + s_eyevec[2] * s_eyevec[2]);
    if (n > 0.0f) { s_eyevec[0] /= n; s_eyevec[1] /= n; s_eyevec[2] /= n; }
    d2s_w = s_stage;
}
/* Downtown_ResetStageState (0x192900) */
static void reset_state(void)
{
    int w;
    s_counter = 0;
    trains_setup();
    train_se_clear(0); train_se_clear(1);
    for (w = 0; w < 4; w++) window_reset(w);
    panels_reset();
    panel_pools_reset();
    fences_init();
    vehicles_init();
    props_reset();
}
/* Downtown_Init (0x192B90; Lifecycle's BuildStageObjectMatrices 0x2657C0
 * is d2s_fx_locators_build, every frame for the slot) */
static void stage_init(void)
{
    static const uint8_t k_nodepth[] = { 0x11, 0x12, 0x10, 0x0F, 0x0E, 0x0D, 0x28, 0x29, 0x2A, 0x68, 0x38 };
    unsigned i;
    s_counter = 0;
    s_word = 0x15040000u;
    s_rng ^= (uint32_t)d2s_fx_rand() << 16 | d2s_fx_rand();   /* the stream's start varies from fight to fight */
    s_rp.applied = 0;
    for (i = 0; i < sizeof k_nodepth; i++)
        if (obj_ok(k_nodepth[i])) d2s_fx_render_flags(d2s_obj_at(k_nodepth[i]), 1, 0);
    fx_init();
    s_fx.call = fx_call;
    reset_state();
    s_variant = irnd() & 1;
    /* Init's training-mode branch (StopStageSE of 19 SE ids, FUN_0026A6E0 on
     * the vehicle and train records): not ported (DOA3's training mode does
     * not run the stage's SE scripts differently) */
    s_inited = 1;
    if (d2s_test()) {
        fprintf(stderr, TAG " init: fades %d, fences %d, panel grounds %s, thresholds %.2f / %.2f\n",
                s_fx.n, s_nfence, s_grounds_ok ? "ok" : "MISSING", s_thr[6], s_thr[8]);
        fflush(stderr);
    }
}

/* Downtown_UpdateAndDraw (0x1929A0) */
void dt_draw(int live)
{
    uint32_t slot = MEM8(A_STAGE_BANK_INDEX), xpr = MEM32(A_SLOT_FILES + slot * 12u);
    static uint32_t s_last_xpr;
    int rs, rp;
    if (!xpr || !s_ready) return;
    s_k = (int)(slot & 3u);
    d2s_fx_locators_build(d2s_fx_dat_section(0), s_k);   /* Lifecycle message 1 (once a load: the list keeps a flag) */
    s_menu = MEM8(A_SCENE) != 1;
    if (d2s_take_load(ST)) s_last_xpr = 0;   /* rollback.490: loaded again at the same address */
    replay_end();
    rs = d2s_take_reset(ST);
    if (xpr != s_last_xpr || (rs && !(d2s_replay() && s_inited))) { s_last_xpr = xpr; stage_init(); }
    else if (rs) replay_reset();   /* the replay's start: DOA2U's +0x87, not its Init */
    rp = d2s_replay() && s_rp.any;   /* the played records give the state (no records: run on) */
    s_anim = live && !rp;
    s_step = d2s_time_step();
    s_budget = FX_BUDGET;
    d2s_camera_update();
    d2s_push_matrix();
    s_fx.opaque_mode = 1;   /* 0xE56ED0 */
    frame_matrices();
    if (rp) replay_apply();   /* after the camera: the pieces' near / far split looks at the eye */
    memcpy(s_lights, (const void *)XBOX_PTR(A_LIGHT_DESCS), sizeof s_lights);   /* SaveActiveLights */
    if (live) events_poll();
    /* the updates */
    if (!rp) trains_update();
    if (s_anim) train_ses_update();
    window_fx_update();
    panel_fx_update();
    fences_update();
    vehicles_update(rp);
    props_sort();
    fade_ignore();
    if (s_fx_ok) d2s_fx_sfx_update(&s_fx, d2s_camera_cut(), d2s_camera_index(), &s_stage, NULL);
    fade_force();
    /* the scenery */
    trains_draw();
    panels_draw();
    panel_debris_draw();
    d2s_w = s_stage;
    if (s_fx_ok) d2s_fx_sfx_list_plain(&s_fx, X_LIST_PLAIN_A);
    at_group(NULL, X_PAIRS_3B, 2, O_3B, 1);
    d2s_w = s_stage;
    if (s_fx_ok) { d2s_fx_sfx_list_plain(&s_fx, X_LIST_PLAIN_B); d2s_fx_sfx_draw(&s_fx, 1); }
    vehicles_draw();
    if (s_anim) {
        s_counter += (int)(s_step + (s_step <= 0.0f ? -0.701f : 0.701f));
        if (s_counter < 0) s_counter = 0;
    }
    s_word = word_now();
    s_fx.opaque_mode = 0;
    /* the extra effect slots, after the fighters: 0 and 1 before their hair */
    d2s_draw_slot(0);
    beams_draw(ent(13));                  /* slot 0 */
    if (!(d2s_dbg() & DBG_NOFX)) window_debris_draw();
    d2s_draw_slot(1);
    vehicle_lights_draw(ent(13));         /* slot 1 */
    dust_cloud_draw(1);
    panel_dust_draw(1);
    window_smoke_draw(1);
    sign_draw();
    glows_draw(NULL);
    glows_draw(ent(10));
    d2s_draw_slot(3);
    panel_dust_draw(0);                   /* slot 3 */
    dust_cloud_draw(0);
    window_smoke_draw(0);
    d2s_w = s_stage;
    if (s_fx_ok) d2s_fx_sfx_draw(&s_fx, 0);
    d2s_draw_slot(-1);
    d2s_set_blend(0x302, 0x303);
    d2s_pop_matrix();
}
