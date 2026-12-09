/* DOA2 Ultimate's Dragon Hill (DOA2U stages 0x15 upper / 0x1E lower) as DOA3
 * stages 0x62 / 0x63, a tier pair.
 *
 * DOA2.xbe's Dragon Hill code (upper 0x1FBBE0-0x2059C0: Init 0x204520,
 * UpdateAndDraw 0x204AA0, Lifecycle 0x205860; lower 0x2059D0-0x20D770: Init
 * 0x20CEA0, UpdateAndDraw 0x20D1F0) hand ported onto DOA3's stage engine.
 * What every imported stage shares (files, Stage Select, the ground, lights,
 * fog, sounds, footsteps, the draw hook) is d2s.c's; the areas and the tier
 * pair are d2s_tiers.c's (D2STiers below); DOA2U's StageFx engine (fades,
 * sorted lists, locators) and the lens flare are d2s_fx's.
 * Research and status: docs/DRAGONHILL_PORT.md; the method:
 * docs/STAGE_IMPORT_GUIDE.md. Offline only.
 *
 * Every table is read from the player's DOA2.xbe (doa2u_xbe_*), never
 * pasted here; Init's stores into the fade table (0x204662) are replayed
 * from DOA2.xbe's code.
 *
 * Gameplay defers to DOA3 (guide 0.1): the falls, the over-the-wall falls,
 * the cliff throws are DOA3's own, fed DOA2U's data (the next area 0x203170,
 * the fall damage 0x101EC0, the landing 0x202F90, the move boundaries
 * 0x105380 through the core). DOA2U's own rule only where DOA3 has none: the
 * stair bottoms (dh_stairs).
 *
 * DOA2U draw calls: DrawOpaqueObject -> d2s_draw_opaque; DrawObjectEx(..,
 * 0x700, a) -> opaque at a >= 1, else d2s_draw_alpha; StageFx_DrawPropObject
 * -> d2s_fx_draw_prop. The extra effect slots (after the fighters in DOA2U)
 * are queued into DOA3's last render list from the draw, in their order, as
 * downtown.c's; the lens flare and the glow, which need the finished scene,
 * run from the late hook. */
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
#include "dragonhill.h"

#define TAG  "[DRAGONHILL]"
#define TAG2 "[DRAGONHILL2]"
#define ST   D2S_DRAGONHILL
#define ST2  D2S_DRAGONHILL_LOWER

/* ── DOA3 ──────────────────────────────────────────────────────────────── */
#define A_STAGE_BANK_INDEX   0xC59865u   /* StageBankIndex: the slot being drawn */
#define A_SLOT_FILES         0x5A0D70u   /* per slot {xpr, dat, ?} buffers */
#define A_WORLD_MATRIX       0x5964B0u
#define A_PAUSED             0x5A27A0u   /* 1 in the pause */
#define A_SCENE              0x598E80u   /* 1 a fight (intro, rounds, KO, replay) */
#define A_LIGHT_DESCS        0x9B3048u   /* DOA3's active light descs, 4 of 0x58 */
#define A_TIER_DONE          0xC59862u   /* a tier switch happened this round */
#define A_FALLER             0x59301Cu   /* the transition's faller */
/* a Player record (D2S_PLAYERS, 0x68 bytes) */
#define P_X       0x04u
#define P_Y       0x08u
#define P_Z       0x0Cu
#define P_MOVE    0x2Eu   /* u16 move id */
#define P_STATE   0x33u   /* 1 JUMPING */
#define P_SPLAT   0x40u   /* WallSplatState */
#define P_INFALL  0x50u   /* DOA2U's InStageFall (Fighter +0x54) */
#define P_SLAM    0x62u   /* GroundSlamType */

/* ── DOA2.xbe: the shared rules this file feeds DOA3 (DOA2U addresses) ─── */
/* FindNearestDragonHillTransitionPoint 0x202F90 */
#define X_LAND_XMAX    0x444494u   /* 3.8 */
#define X_LAND_XMIN    0x444490u   /* -3.8 */
#define X_LAND_Y       0x444194u   /* -10 */
#define X_LAND_Z       0x44447Cu   /* 8.726 */
#define X_JUMP_XMIN    0x444488u   /* -4.5 */
#define X_JUMP_XMAX    0x44448Cu   /* 4.5 */
#define X_JUMP_Y       0x3C1A40u   /* 0.5 */
#define X_JUMP_Z       0x3C2BDCu   /* 6.0 */
/* IsStageTransitionJumpMove 0x102190: JUMPING and move 0x33 / 0x34 or 0x37
 * (the CMP immediates) */
#define X_JUMP_MOVE_A  0x1021B1u
#define X_JUMP_MOVE_B  0x1021B6u
#define X_JUMP_MOVE_C  0x1021BBu

/* ── the upper tier's tables ──────────────────────────────────────────── */
#define XU_FADES       0x75C650u   /* the fade table: 40 entries of 0x38 */
#define NU_FADES       40
#define XU_SEG_POINTS  0x75CF10u   /* 16 floor-plan points */
#define NU_SEG         16
#define XU_FADE_PATCH  0x204662u   /* Init's stores into entries 12 / 13 (+0x18 / +0x1C) */
#define XU_FADE_PATCH_N 0x42u
#define XU_LIST_A      0x75BFF0u   /* ExecuteUnfadedDrawList: always */
#define XU_LIST_B      0x75C048u   /* TID != 6 */
#define XU_LIST_C      0x75C050u   /* TID != 6 */
#define XU_LIST_D      0x75C060u   /* TID != 4 */
#define XU_LIST_E      0x75C068u   /* after pass 1 */
#define XU_SWAY        0x75F420u   /* 11 swaying-object groups of 0x18 */
#define NU_SWAY        11
#define XU_SUNS        0x75CFA0u
#define XU_FLARE       0x75D008u
#define XU_GLARE       0x75CFF0u   /* FUN_00276B80's {int object, .., +0x10 sx, +0x14 sy} */
#define XU_JUMP_SE     0x75F6E0u   /* u32 records {T1, other} */
#define XU_FALL_SE_REC 0xACu       /* PlayDragonHillFallSE's record (an immediate of 0x1FD0E0) */

/* ── the lower tier's tables ──────────────────────────────────────────── */
#define XL_FADES       0x75FF70u   /* 14 entries */
#define NL_FADES       14
#define XL_LIST_FAR    0x75FCFCu   /* not in the fall camera */
#define XL_LIST_A      0x75FD18u
#define XL_LIST_B      0x75FD40u
#define XL_LIST_C      0x75FD48u
#define XL_LIST_T7     0x75FD50u   /* arrived by TransitionID 7 */
#define XL_LIST_T8     0x75FD60u
#define XL_LIGHTS_A    0x760998u   /* 0x20ACE0: 4 lights of 20 dwords (flared by the hanging pieces) */
#define XL_LIGHTS_B    0x760AD8u   /* 0x20AE10 */
#define XL_GLOW_THR    0x4446F0u   /* Init's StageSlot_InitDownsampleTarget {4, 4, 0.1315, 1.0} */
#define XL_GLOW_TF     0x3C1A44u
#define XL_GLOW_DIV    0x20CF17u   /* MOV EAX, 4 */
#define XL_ARRIVE_REC  0xCDu       /* the arrival SE (205) */

#define DBG_NOFX       0x80u       /* DOA3_YOZ_DEBUG: no particles */

/* ── small helpers ────────────────────────────────────────────────────── */
static float xf(uint32_t va) { return doa2u_xbe_f32(va); }
static uint32_t xu32(uint32_t va) { return doa2u_xbe_u32(va); }
static uint16_t xu16(uint32_t va) { uint16_t v = 0; doa2u_xbe_read(va, &v, 2); return v; }
static int16_t xs16(uint32_t va) { return (int16_t)xu16(va); }
static int32_t xs32(uint32_t va) { return (int32_t)doa2u_xbe_u32(va); }
static uint8_t xu8(uint32_t va) { uint8_t v = 0; doa2u_xbe_read(va, &v, 1); return v; }
static int irnd(void) { return (int)d2s_fx_rand(); }
static float fsin(int a) { return d2s_fx_sin16(a); }
static int obj_ok(uint32_t id) { return id < 0x280u && d2s_obj_at(id) != 0; }
static uint32_t pl(int f) { return D2S_PLAYERS + (uint32_t)f * 0x68u; }
static float px(int f) { return MEMF(pl(f) + P_X); }
static float py(int f) { return MEMF(pl(f) + P_Y); }
static float pz(int f) { return MEMF(pl(f) + P_Z); }
static int in_fall(int f) { return MEM8(pl(f) + P_INFALL) != 0; }
static float clampf(float v, float lo, float hi) { return v < lo ? lo : v > hi ? hi : v; }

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
static int mat_zero(const D2SMat *m)
{
    int i;
    for (i = 0; i < 16; i++) if (m->m[i] != 0.0f) return 0;
    return 1;
}

/* the state of one tier's frame */
typedef struct {
    int k;                  /* the slot (locator groups) */
    D2SMat stage;           /* E386D0 / E38F30: World * T(0, 1, 0) */
    D2SMat bill;            /* E38580 / E38E60: RotY(yaw), RotX(-pitch) */
    uint8_t lights[4 * 0x58];   /* SaveActiveLights */
    int anim;               /* !StageAnimFrozen */
    float step;             /* g_flStageFrameStep */
    unsigned budget;        /* effect objects left this frame */
} Frame;
#define FX_BUDGET 360u

static void frame_begin(Frame *fr, int live)
{
    uint32_t slot = MEM8(A_STAGE_BANK_INDEX);
    fr->k = (int)(slot & 3u);
    fr->anim = live;
    fr->step = d2s_time_step();
    fr->budget = FX_BUDGET;
    d2s_m_copy_from_guest(&d2s_world, A_WORLD_MATRIX);
    d2s_w = d2s_world;
    d2s_w_translate(0.0f, 1.0f, 0.0f);
    fr->stage = d2s_w;
    w_ident();
    d2s_w_rot_y(d2s_yaw);
    d2s_w_rot_x((uint32_t)(-(int32_t)d2s_pitch) & 0xFFFFu);
    fr->bill = d2s_w;
    d2s_w = fr->stage;
    memcpy(fr->lights, (const void *)XBOX_PTR(A_LIGHT_DESCS), sizeof fr->lights);
}
static void lights_restore(const Frame *fr)
{
    uint32_t k;
    memcpy((void *)XBOX_PTR(A_LIGHT_DESCS), fr->lights, sizeof fr->lights);
    for (k = 0; k < 4; k++) { PUSH32(esp, k); PUSH32(esp, 0); sub_000BBF20(); esp += 4; }
    PUSH32(esp, 0); sub_00180060();
}
static void late_put(Frame *fr, uint32_t id, float a)
{
    if (!(a > 0.0f) || !fr->budget || !obj_ok(id)) return;
    fr->budget--;
    d2s_draw_alpha(id, a > 1.0f ? 1.0f : a);
}
/* DrawObjectEx(.., 0x700, a) in the scene pass */
static void ex700(Frame *fr, uint32_t id, float a)
{
    if (!obj_ok(id)) return;
    if (a >= 1.0f) d2s_draw_opaque(id); else late_put(fr, id, a);
}
/* the slot's xpr: 0 none (not loaded) */
static uint32_t slot_xpr(void)
{
    uint32_t slot = MEM8(A_STAGE_BANK_INDEX);
    return MEM32(A_SLOT_FILES + slot * 12u);
}
/* DOA2U's camera 6 / 0x1B (the fall's transition camera): DOA3 runs its own
 * transition state 6 with DOA2U's shots (d2s_tiers.c) while a fighter is in
 * its stage fall */
static int fall_camera(void)
{
    return (in_fall(0) || in_fall(1)) && MEM8(A_TIER_DONE) != 0;
}

/* ── StageFx (both tiers) ─────────────────────────────────────────────── */
typedef struct {
    D2SFx fx;
    D2SFxEntry dummy;       /* DOA2U's local "always shown" entry */
    int ok;
} Fades;
static D2SFxEntry *ent(Fades *f, int i) { return f->ok && i >= 0 && i < f->fx.n ? &f->fx.e[i] : NULL; }
static void dummy_init(D2SFxEntry *d)
{
    memset(d, 0, sizeof *d);
    d->occ = 0xFFFFu; d->alpha = 1.0f; d->enabled = 1;
}
static void prop(Fades *f, uint32_t id, const D2SFxEntry *e)
{
    if (!obj_ok(id)) return;
    if (!e) e = &f->dummy;
    d2s_fx_draw_prop(&f->fx, id, e, e->alpha);
}
/* an object faded by an entry, as UpdateAndDraw's inline draws (entry
 * fields +0x2A hidden, +0xC drawn hidden, +0xD fading, +0x30 alpha):
 * hidden -> only when drawn hidden, faded -> DrawObjectEx(0x700 / 0x400, a),
 * else opaque */
static void entry_obj(Frame *fr, Fades *f, int i, uint32_t id)
{
    const D2SFxEntry *e = ent(f, i);
    float a;
    if (!e) { ex700(fr, id, 1.0f); return; }
    if (e->hidden) { if (!e->draw_hidden) return; a = e->alpha; }
    else a = (e->fading && e->alpha < 1.0f) ? e->alpha : 1.0f;
    ex700(fr, id, a);
}
/* FUN_00267590 (DrawStageFxAtLocators): an object at every locator of the
 * group the entry's occluder picks, mode 3 (the locators' matrices) */
static void at_group(Fades *f, const Frame *fr, const D2SFxEntry *e, uint32_t pairs, int n, uint32_t obj, int mode, uint8_t inst)
{
    D2SFxInstDraw d;
    if (!obj_ok(obj)) return;
    memset(&d, 0, sizeof d);
    d.e = e; d.xbe_pairs = pairs; d.npairs = n; d.obj = obj; d.mode = mode;
    d.inst_a = inst; d.base = &fr->stage; d.k = fr->k;
    d2s_fx_sfx_draw_at_group(&f->fx, &d);
}
/* FUN_00267390: an object at a list of instances the entry's occluder picks
 * (records {u16 occ, -, instances, count}, 12 bytes; FUN_00266910): mode 0
 * xyz + the billboard, 1 xyz, 2 xyz + a Y angle, 3 a matrix. The instance
 * lists of DOA2.xbe's data are read where they are; one that is not in
 * DOA2.xbe's image (filled at run time) is skipped. */
static void inst_draw(Fades *f, const Frame *fr, const D2SFxEntry *e, uint32_t pairs, int n, uint32_t obj, int mode)
{
    const D2SFxEntry *pe = e ? e : &f->dummy;
    uint32_t stride = mode == 3 ? 64u : mode == 2 ? 16u : 12u;
    int k, i;
    if (!pe->enabled || !(pe->alpha > 0.0f) || !obj_ok(obj)) return;
    for (k = 0; k < n; k++) {
        uint32_t r = pairs + (uint32_t)k * 12u, va, cnt;
        const uint8_t *data;
        if (xu16(r) != pe->occ) continue;
        va = xu32(r + 4); cnt = xu32(r + 8);
        if (!cnt || cnt > 256u || !(data = (const uint8_t *)doa2u_xbe_at(va, cnt * stride))) return;
        for (i = 0; i < (int)cnt; i++) {
            const uint8_t *p = data + (uint32_t)i * stride;
            float v[3];
            memcpy(v, p, 12);
            d2s_w = fr->stage;
            switch (mode) {
            case 0: d2s_w_translate(v[0], v[1], v[2]); w_mul(&fr->bill); break;
            case 1: d2s_w_translate(v[0], v[1], v[2]); break;
            case 2: { uint32_t a; memcpy(&a, p + 12, 4); d2s_w_translate(v[0], v[1], v[2]); d2s_w_rot_y(a); break; }
            default: { D2SMat m; memcpy(m.m, p, 64); w_mul(&m); break; }
            }
            d2s_fx_draw_prop(&f->fx, obj, pe, pe->alpha);
        }
        return;
    }
}

/* ══ the upper tier ═══════════════════════════════════════════════════ */
static int s_up_ready, s_up_inited;
static Frame s_uf;
static Fades s_uz;
static int s_ucounter;              /* E389BC */
static uint32_t s_uword;            /* E386C8: the record word (+0x44) */
static D2SFxFlare s_uflare;
static int s_uflare_ok;
static int s_ucore_events;
static unsigned s_urp_loaded = ~0u;

static int up_tid(void) { return d2s_area(ST); }   /* SetupSubStage: SubStageID = TransitionID */

/* ── the tiers: D2STiers of both stages ───────────────────────────────── */
/* StageTransition_SelectByFighterZone 0x203170 (from GetNextTransitionID
 * 0x1441B0): the next TransitionID by the faller's x, z; T1-T6 are the
 * upper's areas of the same number, T7 / T8 the lower tier (its area 0;
 * the row swaps the stage banks) */
static int zone_tid(float x, float z, int area)
{
    switch (area) {
    case 0: return z >= -2.0f ? 1 : 8;
    case 1:
        if (x <= -4.5f || x >= 3.8f || z >= 3.6f) {
            if (x <= 0.0f) return (x - -5.845f) * -0.84500027f - (z - 13.055f) * 0.862f >= 0.0f ? 5 : 2;
            return (x - 4.848f) * 0.6569996f - (z - 12.187f) * 0.5289998f >= 0.0f ? 3 : 2;
        }
        return 8;
    case 2: return 7;
    case 3: return 4;
    case 5: return 6;
    default: return 8;
    }
}
static int up_next_area(int f, float x, float z, int area, int *tid)
{
    int t;
    (void)f;
    t = zone_tid(x, z, area);
    *tid = t;
    return t >= 7 ? 0 : t;
}
/* FindNearestDragonHillTransitionPoint 0x202F90 (FUN_0014AF60 for the
 * upper): in TransitionID 1 the faller lands at its hip's x within
 * [-3.8, 3.8], y -10, z 8.726; else DOA3's prediction. DOA2U's stage-fall
 * throws (FUN_001020D0: its move table 0x6A8210) keep the prediction: DOA3's
 * own throws decide those. */
static int up_landing(int f, float *xyz)
{
    float b[3];
    if (up_tid() != 1 && d2s_tid(ST) != 1) return 0;
    d2s_bone_pos(f & 1, 0, b);
    xyz[0] = clampf(b[0], xf(X_LAND_XMIN), xf(X_LAND_XMAX));
    xyz[1] = xf(X_LAND_Y);
    xyz[2] = xf(X_LAND_Z);
    return 1;
}
/* the same function's other point: the other fighter's jump starts at the
 * faller's hip when its x is within [-4.5, 4.5], else at (x clamped, 0.5,
 * 6.0). DOA2U has no anchor table for the stage (GetStageTransitionAnchor
 * 0x14B010); D2STiers takes anchors only as tables, so the core needs a
 * callback for this (docs/DRAGONHILL_PORT.md, "Core changes needed"): this
 * is it, ready (1 with xyz set). */
int dh_jump_start(int faller, float *xyz)
{
    float b[3], lo = xf(X_JUMP_XMIN), hi = xf(X_JUMP_XMAX);
    if (d2s_tid(ST) != 1) return 0;
    d2s_bone_pos(faller & 1, 0, b);
    if (b[0] >= lo && b[0] <= hi) { xyz[0] = b[0]; xyz[1] = b[1]; xyz[2] = b[2]; return 1; }
    xyz[0] = clampf(b[0], lo, hi);
    xyz[1] = xf(X_JUMP_Y);
    xyz[2] = xf(X_JUMP_Z);
    return 1;
}
/* the upper: areas 0-6 tier 0 (one stage, one space: DOA3's tier byte 0;
 * the core holds the area); TIDs 3 / 5 are stairs (IsStairTransition
 * 0x101D60: the switch at once); fall damage FUN_00101EC0 (TID 1 / 4 / 6
 * 0x28, 3 / 5 0x1E, others DOA3's 20 = DOA2U's 0x14); DOA2U's scripted fall
 * shots (0x64A560 rows of 0x15) */
static const uint8_t k_up_tier_of_area[D2S_AREAS] = { 0, 0, 0, 0, 0, 0, 0, 0, 0 };
static const D2STiers k_up_tiers = {
    k_up_tier_of_area, up_next_area,
    { 0, 40, 0, 30, 40, 30, 40, 0, 0 },
    (1u << 3) | (1u << 5), 0,
    up_landing, 1,
    { { 0, 0 } }, { { 0, 0, 0 } }, { { 0, 0, 0, 0 } }, 0, NULL
};
/* the lower: one area, tier 1; no exits; fall damage FUN_00101EC0 (TID 7
 * 70, else 60); the fall shots of 0x1E (T7's) */
static const uint8_t k_lo_tier_of_area[D2S_AREAS] = { 1, 1, 1, 1, 1, 1, 1, 1, 1 };
static int lo_next_area(int f, float x, float z, int area, int *tid)
{
    (void)f; (void)x; (void)z; (void)area;
    *tid = 0;
    return -1;   /* DOA2U's lower has no transition: DOA3's own rule (none for a lower id) */
}
static const D2STiers k_lo_tiers = {
    k_lo_tier_of_area, lo_next_area,
    { 0, 60, 60, 60, 60, 60, 60, 70, 60 },
    0, 0,
    NULL, 1,
    { { 0, 0 } }, { { 0, 0, 0 } }, { { 0, 0, 0, 0 } }, 0, NULL
};

/* the stair bottoms: HandleStageFallThrowMoves 0x10EBE0 switches from a
 * stair area (TID 3 / 5, IsStairTransition) to the next (TID 4 / 6, 0x203170)
 * once both fighters stand on the stair's bottom (DOA2U floor 6 / 7), on its
 * stair-fall throw's landing move. DOA3 has no stairs: the switch is made
 * when both fighters are there (the move left out: DOA3's throws are its
 * own). The bottom's ground is the next area's at the same height (area 3's
 * floor 7 at -28.404, area 4's -28.405; 5 / 6 -28.404 / -28.478), so no
 * fighter moves. */
static void dh_stairs(void)
{
    int a = d2s_area(ST), f, ok = 1;
    if ((a != 3 && a != 5) || !d2s_live_fight() || MEM8(A_PAUSED) == 1) return;
    for (f = 0; f < 2 && ok; f++) {
        int t = doa2u_stage_floor_type(ST, a, px(f), pz(f));
        if (t != 6 && t != 7) ok = 0;
        if (in_fall(f)) ok = 0;
    }
    if (!ok) return;
    fprintf(stderr, TAG " stair bottom: area %d -> %d (TransitionID %d)\n", a, a + 1, zone_tid(0.0f, 0.0f, a));
    fflush(stderr);
    d2s_set_area(ST, a + 1);
}

/* ── the upper's fades (E21) ──────────────────────────────────────────── */
static void up_fx_patch(void *ctx, uint32_t va, uint32_t v)
{
    uint32_t o;
    (void)ctx;
    if (va < XU_FADES || va >= XU_FADES + NU_FADES * 0x38u) return;
    o = (va - XU_FADES) % 0x38u;
    if ((int)((va - XU_FADES) / 0x38u) < s_uz.fx.n)
        memcpy((uint8_t *)&s_uz.fx.e[(va - XU_FADES) / 0x38u] + o, &v, 4);
}
static void up_fx_init(void)
{
    s_uz.ok = d2s_fx_sfx_init(&s_uz.fx, 1, XU_FADES, NU_FADES, XU_SEG_POINTS, NU_SEG, 0) > 0;
    dummy_init(&s_uz.dummy);
    if (s_uz.ok) doa2u_xbe_replay(XU_FADE_PATCH, XU_FADE_PATCH_N, up_fx_patch, NULL);
}

/* ── the swaying objects (11 groups, 0x75F420) ────────────────────────────
 * Per group {u16 locator group, u16 occluder, -, model, params, instances,
 * count}; per instance (FUN_001FD190 at Init) the locator, a phase, three
 * angles (degrees), a gust timer and amplitude. FUN_001FD230 swings each by
 * sines of its params' periods, with random gusts; FUN_001FD450 draws the
 * model's objects (+4, +8; +0xC through the model's matrix) at the locator.
 * A model whose matrix is all zero in DOA2.xbe draws nothing there (DOA2U's
 * MultiplyWorkMatrixRH with it). */
typedef struct { uint32_t loc; int phase; float rx, ry, rz; uint32_t model, params; int on, gust; float amp; } SwayInst;
#define SWAY_MAX 32
typedef struct { uint16_t group, occ; uint32_t model, params; int n; SwayInst in[SWAY_MAX]; } SwayGroup;
static SwayGroup s_sway[NU_SWAY];
static void sway_init(int k)
{
    int g, i;
    for (g = 0; g < NU_SWAY; g++) {
        SwayGroup *sg = &s_sway[g];
        uint32_t r = XU_SWAY + (uint32_t)g * 0x18u;
        sg->group = xu16(r); sg->occ = xu16(r + 2); sg->model = xu32(r + 8); sg->params = xu32(r + 0xC);
        sg->n = d2s_fx_locator_count(sg->group, k);
        if (sg->n < 0) sg->n = 0;
        if (sg->n > SWAY_MAX) sg->n = SWAY_MAX;
        for (i = 0; i < sg->n; i++) {
            SwayInst *s = &sg->in[i];
            memset(s, 0, sizeof *s);
            s->loc = d2s_fx_locator(sg->group, i, k);
            s->params = sg->params; s->model = sg->model;
            s->phase = (int)(int16_t)(xs16(sg->params + 0x18u) * i);
            s->amp = 1.0f; s->on = 1;
        }
    }
}
static float sway_wave(int t, int period) { return fsin((((t % period) * 0x168) / period) * 0x10000 / 0x168); }
static void sway_update(void)
{
    int g, i;
    if (!s_uf.anim) return;
    for (g = 0; g < NU_SWAY; g++)
        for (i = 0; i < s_sway[g].n; i++) {
            SwayInst *s = &s_sway[g].in[i];
            uint32_t p = s->params;
            int32_t per0, per1, per2, cyc;
            int t;
            if (!s->on || !s->loc) continue;
            if (p == 0x444098u && MEMF(s->loc + 0x18u) > 0.99f) p = 0x4440CCu;   /* an upright one: the other params (an immediate pair of 0x1FD230) */
            cyc = xs32(p + 0x1Cu);
            if (cyc <= 0) continue;
            s->phase = (int)((uint32_t)(s->phase & 0xFFFF) + (uint32_t)(int)s_uf.step + (uint32_t)cyc) % cyc;
            t = (int)((float)s->phase + 0.5f);
            per0 = xs32(p); per1 = xs32(p + 4); per2 = xs32(p + 8);
            if (per0) { float a = s->amp - 1.0f; if (a < 0.0f) a = 0.0f; s->rx = (a + xf(p + 0xC)) * sway_wave(t, per0); }
            if (per1) s->ry = sway_wave(t, per1) * xf(p + 0x10);
            if (per2) s->rz = sway_wave(t, per2) * xf(p + 0x14);
            if ((int)s_uf.step == 1) {
                int32_t chance = xs32(p + 0x24);
                if (s->amp == 1.0f && chance && irnd() % chance == 0) s->gust = xs32(p + 0x20);
                if (s->gust < 1) {
                    s->amp -= xf(p + 0x30) * s_uf.step;
                    if (s->amp < 1.0f) s->amp = 1.0f;
                } else {
                    s->gust--;
                    s->amp += xf(p + 0x2C) * s_uf.step;
                    if (s->amp > xf(p + 0x28)) s->amp = xf(p + 0x28);
                }
            }
        }
}
static void sway_draw(int g, const D2SFxEntry *e)
{
    SwayGroup *sg = &s_sway[g];
    int i;
    if (!sg->n || !sg->in[0].on) return;
    for (i = 0; i < sg->n; i++) {
        SwayInst *s = &sg->in[i];
        int32_t oa = xs32(s->model + 4), ob = xs32(s->model + 8), oc = xs32(s->model + 0xC);
        D2SMat loc, mm;
        if (!s->loc) continue;
        d2s_m_copy_from_guest(&loc, s->loc);
        d2s_w = s_uf.stage;
        w_mul(&loc);
        d2s_w_rot_y((uint32_t)(int32_t)(s->ry * 182.04445f));
        d2s_w_rot_x((uint32_t)(int32_t)(s->rx * 182.04445f));
        d2s_w_rot_z((uint32_t)(int32_t)(s->rz * 182.04445f));
        if (oa != -1) prop(&s_uz, (uint32_t)oa, e);
        prop(&s_uz, (uint32_t)ob, e);
        if (oc == -1 || !doa2u_xbe_read(s->model + 0x60u, mm.m, 64) || mat_zero(&mm)) continue;
        d2s_w_translate(0.0f, 0.0f, 0.0f);   /* the model's +0x54, zeroed by FUN_001FD190 */
        w_mul(&mm);
        prop(&s_uz, (uint32_t)oc, e);
    }
}
/* FUN_002034A0 (a list callback): the groups of the entry's occluder */
static void sway_draw_entry(const D2SFxEntry *e)
{
    int g;
    uint16_t occ = e ? e->occ : 0xFFFFu;
    for (g = 0; g < NU_SWAY; g++) if (s_sway[g].occ == occ) sway_draw(g, e);
}

/* ── the upper's sounds ───────────────────────────────────────────────── */
/* PlayDragonHillFallSE 0x1FD0E0: in TransitionID 3 / 5 (the stair tumble)
 * the first fighter whose InStageFall turns on gets record 0xAC, which then
 * follows it for the round */
static int s_fall_se_f = -1;
static uint8_t s_prev_fall[2];
static void up_fall_se(void)
{
    int f;
    if (s_fall_se_f < 0) {
        int t = up_tid();
        if (t == 3 || t == 5)
            for (f = 0; f < 2; f++)
                if (!s_prev_fall[f] && in_fall(f)) {
                    float p[3]; p[0] = px(f); p[1] = py(f); p[2] = pz(f);
                    d2s_se_trigger(XU_FALL_SE_REC, p);
                    s_fall_se_f = f;
                    break;
                }
    }
    for (f = 0; f < 2; f++) s_prev_fall[f] = (uint8_t)in_fall(f);
    if (s_fall_se_f >= 0) { float p[3]; p[0] = px(s_fall_se_f); p[1] = py(s_fall_se_f); p[2] = pz(s_fall_se_f); d2s_se_move(XU_FALL_SE_REC, p); }
}
/* IsStageTransitionJumpMove 0x102190: JUMPING and DOA2U's jump moves; in
 * DOA3 the other fighter's jump down (0xA6F80) also sets InStageFall when it
 * takes the fighter over the edge, which counts too */
static int jump_move(int f)
{
    uint16_t m = (uint16_t)(MEM16(pl(f) + P_MOVE) & 0x7FFFu);
    if (MEM8(pl(f) + P_STATE) != 1) return 0;
    return m == xu8(X_JUMP_MOVE_A) || m == xu8(X_JUMP_MOVE_B) || m == xu8(X_JUMP_MOVE_C);
}
static int transition_jumper(int f)
{
    int faller = (int)(MEM8(A_FALLER) & 1u);
    if (!MEM8(A_TIER_DONE) || f == faller) return 0;
    return jump_move(f) || in_fall(f);
}
/* PlayDragonHillUpperJumpSE 0x202550 / the lower's 0x20A960: the other
 * fighter's jump: record rec[slot] at it, following its hip; a slot once a
 * round (2 = free) */
typedef struct { uint8_t who[2]; } JumpSe;
static void jump_se(JumpSe *j, const uint32_t *rec, int nrec, int slot)
{
    int f, i;
    if (j->who[slot] == 2 && d2s_live_fight())
        for (f = 0; f < 2; f++)
            if (transition_jumper(f)) {
                float b[3];
                j->who[slot] = (uint8_t)f;
                d2s_bone_pos(f, 0, b);
                d2s_se_trigger(rec[slot], b);
                break;
            }
    for (i = 0; i < nrec; i++)
        if (j->who[i] != 2) { float b[3]; d2s_bone_pos(j->who[i] & 1, 0, b); d2s_se_move(rec[i], b); }
}
static JumpSe s_ujump;
static uint32_t s_ujump_rec[2];

/* ── the lens flare and the sun's glare (extra slot 5, 0x1FD060) ──────── */
/* FUN_00276B80(glare, suns, 0.8): the sun's object pulled 0.8 of the way
 * from the eye, facing it, scaled (+0x10, +0x14), blended CONSTANT x
 * strength (the occlusion ratio by the fade, as the flare's) and ONE */
static void up_glare(void)
{
    const D2SFxSun *u = &s_uflare.sun[0];
    float s, c[3], p[3], k = 0.8f;
    uint32_t obj, col;
    int j;
    if (!s_uflare.nsun || !(u->fade > 0.0f) || !s_uflare.pix[0][0]) return;
    s = ((float)s_uflare.pix[0][1] / (float)s_uflare.pix[0][0] - 0.25f) * 2.857143f;
    s = clampf(s, 0.0f, 1.0f) * u->fade;
    col = (uint32_t)(int)(s * 255.0f);
    if ((int)col <= 0 || !(obj = d2s_obj_at((uint32_t)xs32(XU_GLARE)))) return;
    d2s_to_world(&s_uf.stage, u->pos, c);
    for (j = 0; j < 3; j++) p[j] = (c[j] - d2s_eye[j]) * k + d2s_eye[j];
    col = ((col | 0xFFFFFF00u) << 8 | col) << 8 | col;
    d2s_set_rs(0x4034Cu, col);   /* D3DRS_BLENDCOLOR (the Xbox's push-buffer state) */
    d2s_set_blend(0x8001u, 1u);
    d2s_w = d2s_world;
    d2s_w_translate(p[0], p[1], p[2]);
    d2s_w_rot_y(d2s_yaw);
    d2s_w_rot_x((uint32_t)-(int32_t)d2s_pitch);
    d2s_w_scale3(xf(XU_GLARE + 0x10u), xf(XU_GLARE + 0x14u), 1.0f);
    d2s_w_apply();
    d2s_draw_stage_object(obj);
    d2s_set_rs(0x4034Cu, 0);
    d2s_set_blend(0x302u, 0x303u);
}

/* ── the upper's UV scrolls (17 calls of ScrollXPRObjectUVs) ──────────────
 * {object, axis, the constant's address} from UpdateAndDraw's code
 * (0x204BBB-0x204DFC; 0x14 / 0x30 share 0x44402C) */
static const struct { uint16_t obj; uint8_t v; uint32_t k; } k_uv[] = {
    { 0x12C, 0, 0x444018u }, { 0x12A, 0, 0x44401Cu }, { 0x12B, 0, 0x44401Cu },
    { 0x10C, 1, 0x44451Cu }, { 0x10E, 1, 0x442B90u }, { 0x005, 1, 0x44402Cu },
    { 0x008, 1, 0x444030u }, { 0x006, 1, 0x44415Cu }, { 0x009, 1, 0x444274u },
    { 0x007, 1, 0x44403Cu }, { 0x00A, 1, 0x444040u }, { 0x00B, 1, 0x444044u },
    { 0x00C, 1, 0x44402Cu }, { 0x10D, 1, 0x444518u }, { 0x10F, 1, 0x444514u },
    { 0x110, 1, 0x442BA8u }, { 0x111, 1, 0x444510u },
};
static void up_uv(void)
{
    unsigned i;
    if (!s_uf.anim) return;
    for (i = 0; i < sizeof k_uv / sizeof k_uv[0]; i++) {
        float d = s_uf.step * xf(k_uv[i].k);
        if (!obj_ok(k_uv[i].obj)) continue;
        d2s_fx_uv_scroll(d2s_obj_at(k_uv[i].obj), k_uv[i].v ? 0.0f : d, k_uv[i].v ? d : 0.0f);
    }
}

/* ── the breakable sections (E7) ──────────────────────────────────────────
 * FUN_001FFD00 (a list callback): the 4 fence sections of records 0x75F598
 * ({u16 occluder, u16 TransitionID, ..}, 0x28 bytes) whose occluder is the
 * entry's (in TID 4 only those of TID 4): object 0xA8 (UpdateAndDraw's
 * 0x2C4 / 4 - 9) at 0x75DC88's {x, y, z, Y angle}, the broken one 0xB1.
 * The break itself (ProcessDragonHillBreakableSections 0x204140: WallSplatState
 * 4 within 4.0, debris sets 0x1FFB10 / 0x1FFE80, SE 0xAD) is not ported:
 * the sections stay whole (docs/DRAGONHILL_PORT.md). */
#define XU_SECTIONS    0x75F598u
#define XU_SECTION_POS 0x75DC88u
static int s_section_broken = -1;   /* E385C8 */
static void sections_draw(const D2SFxEntry *e)
{
    int i, t = up_tid();
    uint16_t occ = e ? e->occ : 0xFFFFu;
    for (i = 0; i < 4; i++) {
        uint32_t r = XU_SECTIONS + (uint32_t)i * 0x28u, p = XU_SECTION_POS + (uint32_t)i * 16u;
        if (xu16(r) != occ || (t == 4 && xu16(r + 2) != 4)) continue;
        d2s_w = s_uf.stage;
        d2s_w_translate(xf(p), xf(p + 4), xf(p + 8));
        d2s_w_rot_y(xu32(p + 12));
        prop(&s_uz, i == s_section_broken ? 0xB1u : 0xA8u, e);
    }
}

/* ── the upper's list callbacks and instanced draws ──────────────────────
 * FUN_002027C0 .. FUN_00202D20: FUN_00267390 calls {records, count, object,
 * mode}; 0x2029A0 two (0x96 then 0x97); 0x202AB0 / B80 / C50 by TransitionID */
typedef struct { uint32_t fn, pairs; uint8_t n, mode; uint16_t obj; } InstCall;
static const InstCall k_up_inst[] = {
    { 0x2027C0u, 0x75EDA4u, 2, 2, 0x87 }, { 0x202820u, 0x75EC98u, 2, 2, 0x9D },
    { 0x202880u, 0x75EE80u, 2, 2, 0x86 }, { 0x2028E0u, 0x75EED8u, 2, 2, 0x70 },
    { 0x202940u, 0x75ECB0u, 2, 2, 0xBB }, { 0x202A50u, 0x75ECC8u, 2, 3, 0x80 },
    { 0x202D20u, 0x75ED4Cu, 2, 2, 0x85 },
};
static void up_inst_tid(const D2SFxEntry *e, uint32_t pa, uint32_t pb, uint32_t obj)
{
    int t = up_tid();
    if (t != 6) {
        inst_draw(&s_uz, &s_uf, e, pa, 1, obj, 2);
        if (t == 4) return;
    }
    inst_draw(&s_uz, &s_uf, e, pb, 1, obj, 2);
}
static void up_fx_call(uint32_t fn, D2SFxEntry *e, uint32_t arg)
{
    unsigned i;
    (void)arg;
    for (i = 0; i < sizeof k_up_inst / sizeof k_up_inst[0]; i++)
        if (k_up_inst[i].fn == fn) { inst_draw(&s_uz, &s_uf, e, k_up_inst[i].pairs, k_up_inst[i].n, k_up_inst[i].obj, k_up_inst[i].mode); return; }
    switch (fn) {
    case 0x2029A0u: inst_draw(&s_uz, &s_uf, e, 0x75EF20u, 3, 0x96, 2); inst_draw(&s_uz, &s_uf, e, 0x75EF20u, 3, 0x97, 2); break;
    case 0x202AB0u: up_inst_tid(e, 0x75ECE0u, 0x75ECECu, 0x12); break;
    case 0x202B80u: up_inst_tid(e, 0x75ECF8u, 0x75ED04u, 0x13); break;
    case 0x202C50u: up_inst_tid(e, 0x75ED10u, 0x75ED1Cu, 0x14); break;
    case 0x2034A0u: sway_draw_entry(e); break;
    case 0x1FFD00u: sections_draw(e); break;
    case 0x200B90u: break;   /* the ropes' draw: not ported (docs, inventory) */
    case 0x4BA60u: break;    /* RET */
    default: {
        static uint32_t s_warned;
        if (s_warned != fn) { s_warned = fn; fprintf(stderr, TAG " scenery list: callback %08X not ported\n", fn); fflush(stderr); }
        break; }
    }
}

/* ── the upper: the stage event, the replay ───────────────────────────── */
/* HandleDragonHillUpperWallEvent 0x200530 (FUN_0014A380 from 0x107B60):
 * in areas 4 / 6 a rope within 0.6 of the fighter swings. The ropes are not
 * ported yet (docs/DRAGONHILL_PORT.md): the event is wired and logged. */
static void up_on_event(int f, int kind, int wall2u)
{
    if (f < 0 || f > 1 || !s_up_inited) return;
    if (d2s_test()) { fprintf(stderr, TAG " event P%d kind %02X wall %d area %d\n", f + 1, kind, wall2u, d2s_area(ST)); fflush(stderr); }
}
void dh_event(int f, int kind, int wall2u)
{
    s_ucore_events = 1;
    up_on_event(f, kind, wall2u);
}
/* the replay (DOA2U ReplayData +0x44 / +0x47): u32 the record word, u8 the
 * jump SE's fighters, u8 the fall SE's fighter + 1, u16 the frame counter */
void dh_replay(uint8_t *b, int play)
{
    if (!s_up_inited || !b) return;
    if (!play) {
        uint16_t c = (uint16_t)s_ucounter;
        memcpy(b, &s_uword, 4);
        b[4] = (uint8_t)((s_ujump.who[0] & 3) | (s_ujump.who[1] & 3) << 2);
        b[5] = (uint8_t)(s_fall_se_f + 1);
        memcpy(b + 6, &c, 2);
        return;
    }
    memcpy(&s_uword, b, 4);
    {   /* PlayDragonHillUpperJumpSE's replay branch: a slot taken in the record starts its SE */
        int i;
        for (i = 0; i < 2; i++) {
            uint8_t w = (uint8_t)((b[4] >> (i * 2)) & 3);
            if (s_ujump.who[i] == 2 && w != 2) {
                float p[3];
                s_ujump.who[i] = w;
                d2s_bone_pos(w & 1, 0, p);
                d2s_se_trigger(s_ujump_rec[i], p);
            } else if (w == 2) s_ujump.who[i] = 2;
        }
    }
    { uint16_t c; memcpy(&c, b + 6, 2); s_ucounter = c; }
    s_urp_loaded = d2s_live_frames;
}

/* ── the upper: boot, Init, the frame ─────────────────────────────────── */
static int up_tables(void)
{
    int ok = 1;
    if (!doa2u_xbe_at(XU_FADES, NU_FADES * 0x38u) || !doa2u_xbe_at(XU_SEG_POINTS, NU_SEG * 8u)) ok = 0;
    if (!doa2u_xbe_at(XU_SWAY, NU_SWAY * 0x18u) || !doa2u_xbe_at(XU_JUMP_SE, 8)) ok = 0;
    s_ujump_rec[0] = xu32(XU_JUMP_SE); s_ujump_rec[1] = xu32(XU_JUMP_SE + 4);
    return ok;
}
int dh_boot(void)
{
    if (!up_tables()) {
        fprintf(stderr, TAG " its tables could not be read from DOA2.xbe\n");
        fflush(stderr);
        return 0;
    }
    s_uflare_ok = d2s_fx_flare_init(&s_uflare, XU_SUNS, XU_FLARE, 0) > 0;
    d2s_tiers_set(ST, &k_up_tiers);
    s_up_ready = 1;
    return 1;
}
/* StageSurfaceSE_DragonHillUpper 0x1FBBE0: TransitionID 1 -> 3, else 0 */
int dh_surface(float x, float z) { (void)x; (void)z; return up_tid() == 1 ? 3 : 0; }

/* DragonHillUpper_Init 0x204520 (the parts ported; Lifecycle's
 * BuildStageObjectMatrices is d2s_fx_locators_build, each frame) */
static void up_init(void)
{
    static const uint16_t k_nodepth[] = {
        0xEE, 0xDF, 0x8A, 0x102, 0x8C, 0x92, 0xE4, 0x1A, 0x10A, 0x1B, 0x1C, 0xE6, 0x18, 300, 0x12A, 299,
        0x10C, 0x10E, 0x10D, 0x10F, 0x110, 0x111, 0x73, 0x74, 5, 8, 6, 9, 7, 10, 0xB, 0xC,
        0x135, 0x136, 0x137, 0x138, 0x10,                 /* + the palm shadow's receivers, FUN_00204480's 0x10 */
        0x60, 0x61, 0x62, 0x63, 0x64,                     /* FUN_001FD900 (+0x60 .. +400 / 4) */
    };
    unsigned i;
    s_ucounter = 0;
    s_uword = (s_uword & 0xFFBE0020u) | 0xBE0020u;
    for (i = 0; i < sizeof k_nodepth / sizeof k_nodepth[0]; i++)
        if (obj_ok(k_nodepth[i])) d2s_fx_render_flags(d2s_obj_at(k_nodepth[i]), 1, 0);
    sway_init(s_uf.k);
    up_fx_init();
    s_uz.fx.call = up_fx_call;
    s_ujump.who[0] = s_ujump.who[1] = 2;
    s_fall_se_f = -1;
    s_prev_fall[0] = (uint8_t)in_fall(0); s_prev_fall[1] = (uint8_t)in_fall(1);
    if (s_uflare_ok) d2s_fx_flare_reset(&s_uflare);   /* ResetLensFlareTests(0) */
    s_up_inited = 1;
    if (d2s_test()) { fprintf(stderr, TAG " init: fades %d, area %d, TID %d\n", s_uz.fx.n, d2s_area(ST), d2s_tid(ST)); fflush(stderr); }
}

/* the fades: forced in (+0.1 a frame) under DOA2U's camera 3 scripts
 * 0x2C-0x2F or the fall camera 6 / 0x1B (here DOA3's transition state 6
 * while a fighter falls), else ProcessStageFx */
static void up_fades(void)
{
    int i;
    if (!s_uz.ok) return;
    if (fall_camera()) {
        for (i = 0; i < s_uz.fx.n; i++) {
            D2SFxEntry *e = &s_uz.fx.e[i];
            e->alpha += 0.1f;
            if (e->alpha > 1.0f) e->alpha = 1.0f;
            e->hidden = 0;
        }
        return;
    }
    d2s_fx_sfx_update(&s_uz.fx, d2s_camera_cut(), d2s_camera_index(), &s_uf.stage, NULL);
}

/* DragonHillUpper_UpdateAndDraw 0x204AA0 */
void dh_draw(int live)
{
    static uint32_t s_last_xpr;
    uint32_t xpr = slot_xpr();
    int t, advance;
    if (!xpr || !s_up_ready) return;
    frame_begin(&s_uf, live);
    d2s_fx_locators_build(d2s_fx_dat_section(0), s_uf.k);
    if (d2s_take_load(ST)) s_last_xpr = 0;   /* rollback.490: loaded again at the same address */
    if (d2s_take_reset(ST) || xpr != s_last_xpr) { s_last_xpr = xpr; up_init(); }
    advance = !(d2s_replay() && s_urp_loaded == d2s_live_frames);
    d2s_camera_update();
    d2s_push_matrix();
    s_uz.fx.opaque_mode = 1;   /* 0xE56ED0 */
    d2s_w = s_uf.stage;
    if (live) dh_stairs();
    t = up_tid();
    /* the updates */
    sway_update();
    if (s_uflare_ok) { d2s_w = s_uf.stage; d2s_fx_flare_occlusion(&s_uflare); }   /* TestLensFlareSuns(0x75CFA0) */
    if (live) {
        up_fall_se();
        jump_se(&s_ujump, s_ujump_rec, 2, t != 1);
    }
    up_uv();
    up_fades();
    /* the scenery */
    at_group(&s_uz, &s_uf, NULL, 0x75EF44u, 1, 0x10, 3, 1);
    at_group(&s_uz, &s_uf, NULL, 0x75EF48u, 1, 0x10, 3, 1);
    at_group(&s_uz, &s_uf, NULL, 0x75EF4Cu, 1, 0x11, 3, 1);
    at_group(&s_uz, &s_uf, NULL, 0x75EF50u, 1, 0x11, 3, 1);
    inst_draw(&s_uz, &s_uf, NULL, 0x75ECC8u, 2, 0x80, 3);
    up_inst_tid(NULL, 0x75ECE0u, 0x75ECECu, 0x12);
    up_inst_tid(NULL, 0x75ECF8u, 0x75ED04u, 0x13);
    up_inst_tid(NULL, 0x75ED10u, 0x75ED1Cu, 0x14);
    inst_draw(&s_uz, &s_uf, NULL, 0x75ED28u, 1, 0x16, 3);
    at_group(&s_uz, &s_uf, NULL, 0x75EF9Cu, 1, 0x69, 3, 1);
    at_group(&s_uz, &s_uf, NULL, 0x75EFA0u, 1, 0x6A, 3, 1);
    at_group(&s_uz, &s_uf, NULL, 0x75EF64u, 1, 0xCE, 3, 1);
    at_group(&s_uz, &s_uf, NULL, 0x75EF88u, 2, 0xE0, 3, 1);
    at_group(&s_uz, &s_uf, NULL, 0x75EF90u, 1, 0xCC, 3, 1);
    at_group(&s_uz, &s_uf, NULL, 0x75EF94u, 1, 0xCD, 3, 1);
    at_group(&s_uz, &s_uf, NULL, 0x75EFB0u, 1, 0x15, 3, 1);
    if (t == 5 || t == 6) at_group(&s_uz, &s_uf, NULL, 0x75EFB4u, 1, 0x15, 3, 1);
    { int g; for (g = 0; g < NU_SWAY; g++) if (s_sway[g].occ == 0xFFFFu) sway_draw(g, NULL); }
    d2s_w = s_uf.stage;
    entry_obj(&s_uf, &s_uz, 22, 0xEA);
    d2s_w = s_uf.stage;
    if (obj_ok(0xE9)) d2s_draw_opaque(0xE9);
    if (s_uz.ok) {
        d2s_fx_sfx_list_plain(&s_uz.fx, XU_LIST_A);
        if (t != 6) {
            d2s_fx_sfx_list_plain(&s_uz.fx, XU_LIST_B);
            d2s_w = s_uf.stage; entry_obj(&s_uf, &s_uz, 29, 0x0E);
            d2s_w = s_uf.stage; entry_obj(&s_uf, &s_uz, 28, 0xFA);
            d2s_w = s_uf.stage;
            d2s_fx_sfx_list_plain(&s_uz.fx, XU_LIST_C);
        }
        if (t != 4) d2s_fx_sfx_list_plain(&s_uz.fx, XU_LIST_D);
        d2s_w = s_uf.stage;
        d2s_fx_sfx_draw(&s_uz.fx, 1);
        d2s_w = s_uf.stage; entry_obj(&s_uf, &s_uz, 26, 0xF4);
        d2s_w = s_uf.stage;
        d2s_fx_sfx_list_plain(&s_uz.fx, XU_LIST_E);
    }
    d2s_w = s_uf.stage;
    if (obj_ok(0x82)) d2s_draw_opaque(0x82);
    if (obj_ok(0x84)) d2s_draw_opaque(0x84);
    if (t == 3 || t == 4) {
        /* RenderPalmShadowTexture into the 256 x 256 target (E38994) and the
         * four receivers 0x135-0x138 with it at 0.65: the target is not made
         * here (no render-to-texture for a stage object yet); the receivers
         * keep their own texture (docs, inventory) */
        unsigned i;
        d2s_w = s_uf.stage;
        for (i = 0x135; i <= 0x138; i++) late_put(&s_uf, i, 0.65f);
    }
    if (s_uf.anim && advance) {
        s_ucounter += (int)(s_uf.step + (s_uf.step <= 0.0f ? -0.701f : 0.701f));
        if (s_ucounter < 0) s_ucounter = 0;
    }
    s_uz.fx.opaque_mode = 0;
    /* the extra effect slots, after the fighters (DOA3's last list): slot 1
     * (0x2043A0: far objects 0x202340, particles 0x1FEDE0 / 0x1FC100: not
     * ported), slot 3 (0x1FD000: the lights back, StageFx pass 0) */
    lights_restore(&s_uf);
    d2s_w = s_uf.stage;
    if (s_uz.ok) d2s_fx_sfx_draw(&s_uz.fx, 0);
    d2s_set_blend(0x302, 0x303);
    d2s_pop_matrix();
}
/* extra slot 5 (0x1FD060): the sun's glare and the lens flare, after the
 * scene */
void dh_late(void)
{
    if (!s_up_ready || !s_uflare_ok || d2s_current() != ST) return;
    d2s_push_matrix();
    d2s_w = s_uf.stage;
    s_uflare.paused = MEM8(A_PAUSED) == 1;
    d2s_fx_flare_draw(&s_uflare, 1.0f);
    up_glare();
    d2s_pop_matrix();
}

/* ══ the lower tier ═══════════════════════════════════════════════════ */
static int s_lo_ready, s_lo_inited;
static Frame s_lf;
static Fades s_lz;
static int s_lcounter;              /* E38F8C */
static int s_lt7;                   /* E38ECC: arrived by TransitionID 7 */
static int s_larrive_done;          /* E38FB0 */
static JumpSe s_ljump;
static uint32_t s_ljump_rec[1];
static unsigned s_lrp_loaded = ~0u;
static float s_glow_thr, s_glow_tf;
static unsigned s_glow_div;

static void lo_fx_call(uint32_t fn, D2SFxEntry *e, uint32_t arg)
{
    (void)e; (void)arg;
    switch (fn) {
    case 0x4BA60u: break;
    default: {
        static uint32_t s_warned;
        if (s_warned != fn) { s_warned = fn; fprintf(stderr, TAG2 " scenery list: callback %08X not ported\n", fn); fflush(stderr); }
        break; }
    }
}
/* FUN_0020ACE0 / 0x20AE10: the stage's light tables (20-dword descs) */
static void lo_lights(uint32_t va)
{
    uint32_t d[4 * 20];
    if (!doa2u_xbe_read(va, d, sizeof d)) return;
    d2s_apply_lights(d, 0);
}

void dh2_event(int f, int kind, int wall2u)
{
    if (f < 0 || f > 1 || !s_lo_inited) return;
    if (d2s_test()) { fprintf(stderr, TAG2 " event P%d kind %02X wall %d\n", f + 1, kind, wall2u); fflush(stderr); }
}
/* the replay (+0x46 arrival, +0x47 the jump SE): u8 the jump SE's fighter,
 * u8 the arrival SE played, u16 the frame counter */
void dh2_replay(uint8_t *b, int play)
{
    if (!s_lo_inited || !b) return;
    if (!play) {
        uint16_t c = (uint16_t)s_lcounter;
        b[0] = s_ljump.who[0];
        b[1] = (uint8_t)s_larrive_done;
        memcpy(b + 2, &c, 2);
        return;
    }
    if (s_ljump.who[0] == 2 && b[0] != 2 && b[0] < 2) {
        float p[3];
        s_ljump.who[0] = b[0];
        d2s_bone_pos(b[0] & 1, 0, p);
        d2s_se_trigger(s_ljump_rec[0], p);
    } else if (b[0] == 2) s_ljump.who[0] = 2;
    s_larrive_done = b[1];
    { uint16_t c; memcpy(&c, b + 2, 2); s_lcounter = c; }
    s_lrp_loaded = d2s_live_frames;
}

int dh2_boot(void)
{
    if (!doa2u_xbe_at(XL_FADES, NL_FADES * 0x38u)) {
        fprintf(stderr, TAG2 " its tables could not be read from DOA2.xbe\n");
        fflush(stderr);
        return 0;
    }
    s_glow_thr = xf(XL_GLOW_THR); s_glow_tf = xf(XL_GLOW_TF); s_glow_div = xu32(XL_GLOW_DIV);
    if (s_glow_div == 0 || s_glow_div > 16) s_glow_div = 4;
    s_ljump_rec[0] = xu32(0x7610D8u);   /* DAT_007610D8: the lower's jump record */
    d2s_tiers_set(ST2, &k_lo_tiers);
    s_lo_ready = 1;
    return 1;
}
/* GetStageSurfaceType (0x14A4C0) has no case for 0x1E: 0 */
int dh2_surface(float x, float z) { (void)x; (void)z; return 0; }

/* DragonHillLower_Init 0x20CEA0 (the parts ported) */
static void lo_init(void)
{
    static const uint16_t k_nodepth[] = { 0xD5, 0xD6, 0xD7, 0xD8, 0xD9 };
    unsigned i;
    s_lcounter = 0;
    s_lt7 = d2s_tid(ST2) == 7 || d2s_tid(ST) == 7;
    s_larrive_done = 0;
    s_ljump.who[0] = s_ljump.who[1] = 2;
    s_lz.ok = d2s_fx_sfx_init(&s_lz.fx, 1, XL_FADES, NL_FADES, 0, 0, 0) > 0;   /* points E38EE0: set at run time, 1 */
    dummy_init(&s_lz.dummy);
    s_lz.fx.call = lo_fx_call;
    for (i = 0; i < sizeof k_nodepth / sizeof k_nodepth[0]; i++)
        if (obj_ok(k_nodepth[i])) d2s_fx_render_flags(d2s_obj_at(k_nodepth[i]), 1, 0);
    s_lo_inited = 1;
    if (d2s_test()) { fprintf(stderr, TAG2 " init: fades %d, TID %d (arrived by T7: %d)\n", s_lz.fx.n, d2s_tid(ST2), s_lt7); fflush(stderr); }
}

/* DragonHillLower_UpdateAndDraw 0x20D1F0 */
void dh2_draw(int live)
{
    static uint32_t s_last_xpr;
    uint32_t xpr = slot_xpr();
    int fallcam, advance;
    if (!xpr || !s_lo_ready) return;
    frame_begin(&s_lf, live);
    d2s_fx_locators_build(d2s_fx_dat_section(0), s_lf.k);
    if (d2s_take_load(ST2)) s_last_xpr = 0;   /* rollback.490: loaded again at the same address */
    if (d2s_take_reset(ST2) || xpr != s_last_xpr) { s_last_xpr = xpr; lo_init(); }
    advance = !(d2s_replay() && s_lrp_loaded == d2s_live_frames);
    d2s_camera_update();
    d2s_push_matrix();
    s_lz.fx.opaque_mode = 1;
    d2s_w = s_lf.stage;
    fallcam = fall_camera() && s_lcounter <= 100;   /* E38F74 */
    if (live) {
        jump_se(&s_ljump, s_ljump_rec, 1, 0);
        /* the arrival: record 0xCD once, after a transition, outside a cutscene */
        if (MEM8(A_TIER_DONE) && !s_larrive_done && s_lcounter > 0) {
            float p[3]; p[0] = (px(0) + px(1)) * 0.5f; p[1] = (py(0) + py(1)) * 0.5f; p[2] = (pz(0) + pz(1)) * 0.5f;
            d2s_se_trigger(XL_ARRIVE_REC, p);   /* PlayStageSEAtFighter(0xCD, -1) */
            s_larrive_done = 1;
        }
    }
    if (s_lz.ok) {
        d2s_fx_sfx_update(&s_lz.fx, d2s_camera_cut(), d2s_camera_index(), &s_lf.stage, NULL);
        if (fall_camera()) { int i; for (i = 0; i < s_lz.fx.n; i++) { s_lz.fx.e[i].hidden = 0; s_lz.fx.e[i].alpha = 1.0f; } }
        d2s_w = s_lf.stage;
        d2s_fx_sfx_draw(&s_lz.fx, 1);
        if (!fallcam) d2s_fx_sfx_list_plain(&s_lz.fx, XL_LIST_FAR);
        d2s_fx_sfx_list_plain(&s_lz.fx, XL_LIST_A);
        lo_lights(XL_LIGHTS_A);
        d2s_w = s_lf.stage;
        d2s_fx_sfx_list_plain(&s_lz.fx, XL_LIST_B);
        lo_lights(XL_LIGHTS_B);
        d2s_w = s_lf.stage;
        d2s_fx_sfx_list_plain(&s_lz.fx, XL_LIST_C);
        lights_restore(&s_lf);
        d2s_w = s_lf.stage;
        d2s_fx_sfx_list_plain(&s_lz.fx, s_lt7 ? XL_LIST_T7 : XL_LIST_T8);
    }
    /* FUN_00206EC0: DrawStageFxAtLocators, mode 3 */
    at_group(&s_lz, &s_lf, NULL, 0x760950u, 6, 0xA0, 3, 1);
    at_group(&s_lz, &s_lf, NULL, 0x760968u, 1, 0xA1, 3, 1);
    at_group(&s_lz, &s_lf, NULL, 0x760974u, 1, 0xA5, 3, 1);
    at_group(&s_lz, &s_lf, NULL, 0x760978u, 1, 0x97, 3, 1);
    at_group(&s_lz, &s_lf, NULL, 0x76097Cu, 1, 0xC2, 3, 1);
    at_group(&s_lz, &s_lf, NULL, 0x760980u, 1, 0xC3, 3, 1);
    at_group(&s_lz, &s_lf, NULL, 0x760988u, 1, 0xEC, 3, 1);
    if (s_lf.anim && advance) {
        s_lcounter += (int)(s_lf.step + (s_lf.step <= 0.0f ? -0.701f : 0.701f));
        if (s_lcounter < 0) s_lcounter = 0;
    }
    s_lz.fx.opaque_mode = 0;
    /* extra slot 3 (0x20C100): the lights back, StageFx pass 0 */
    lights_restore(&s_lf);
    d2s_w = s_lf.stage;
    if (s_lz.ok) d2s_fx_sfx_draw(&s_lz.fx, 0);
    d2s_set_blend(0x302, 0x303);
    d2s_pop_matrix();
}
/* extra slot 5 (0x2059F0): ApplyStageGlow(1) with Init's downsample target
 * {4, 4, 0.1315, 1.0} */
void dh2_late(void)
{
    if (!s_lo_ready || d2s_current() != ST2) return;
    d2s_fx_glow(s_glow_thr, s_glow_tf, s_glow_div);
}
