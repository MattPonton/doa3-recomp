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
 * stairs' tumbles (d2s_tumble.c).
 *
 * DOA2U draw calls: DrawOpaqueObject -> d2s_draw_opaque; DrawObjectEx(..,
 * 0x700, a) -> d2s_draw_ex; StageFx_DrawPropObject -> d2s_fx_draw_prop. The
 * extra effect slots are queued from the draw, in their order, marked with
 * d2s_draw_slot (guide 26.6d); the lens flare and the glow, which need the finished scene,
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
uint32_t xbox_HeapAllocHigh(uint32_t size, uint32_t alignment);

#define TAG  "[DRAGONHILL]"
#define TAG2 "[DRAGONHILL2]"
#define ST   D2S_DRAGONHILL
#define ST2  D2S_DRAGONHILL_LOWER

/* ── DOA3 ──────────────────────────────────────────────────────────────── */
#define A_STAGE_BANK_INDEX   D2S_VA(0xC59865u)   /* StageBankIndex: the slot being drawn */
#define A_SLOT_FILES         D2S_VA(0x5A0D70u)   /* per slot {xpr, dat, ?} buffers */
#define A_WORLD_MATRIX       D2S_VA(0x5964B0u)
#define A_PAUSED             D2S_VA(0x5A27A0u)   /* 1 in the pause */
#define A_SCENE              D2S_VA(0x598E80u)   /* 1 a fight (intro, rounds, KO, replay) */
#define A_LIGHT_DESCS        D2S_VA(0x9B3048u)   /* DOA3's active light descs, 4 of 0x58 */
#define A_TIER_DONE          D2S_VA(0xC59862u)   /* a tier switch happened this round */
#define A_FALLER             D2S_VA(0x59301Cu)   /* the transition's faller */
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
    d2s_draw_ex(id, 0x100, a);   /* before the fighters' hair (its slot 3 pass: d2s_draw_slot) */
}
/* DrawObjectEx(.., 0x700, a) in the scene pass */
static void ex700(Frame *fr, uint32_t id, float a)
{
    if (!obj_ok(id)) return;
    (void)fr;
    d2s_draw_ex(id, 0x700, a);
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
    if (!d2s_replay()) return d2s_fall_shot();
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
/* ── the upper's scenery that DOA2U builds at run time (2026-12-24) ───────
 * DOA2.xbe's static initialisers 0x343800-0x343D99 build 17 matrices in its
 * BSS (0xE38A10-0xE38E50: 2 + 2 of object 0x80, 13 of object 0x16): calls of
 * WorkMatrixToIdentity, Translate, the turns by radians Z / Y / X, Scale,
 * CopyWorkMatrixToMatrix with their constants pushed. They are run here
 * from its own bytes; inst_draw reads them where DOA2U's tables point. */
#define XU_MATS_CODE   0x343800u
#define XU_MATS_CODE_N 0x5A0u
#define XU_MATS        0xE38A10u
#define NU_MATS        17
static D2SMat s_umats[NU_MATS];
static int s_umats_ok;
static uint32_t rad16(uint32_t bits)
{
    float r;
    memcpy(&r, &bits, 4);
    return (uint32_t)(int32_t)(r * 10430.3783f + (r < 0.0f ? -0.5f : 0.5f));
}
static int up_mats_build(void)
{
    const uint8_t *b = (const uint8_t *)doa2u_xbe_at(XU_MATS_CODE, XU_MATS_CODE_N);
    uint32_t st[16], i = 0, ecx = 0;
    D2SMat save = d2s_w;
    int sp = 0, n = 0, ok = 0;
    if (!b) return 0;
    while (i + 5 <= XU_MATS_CODE_N && n < NU_MATS) {
        uint8_t op = b[i];
        uint32_t v;
        memcpy(&v, b + i + 1, 4);
        if (op == 0x68) { if (sp < 16) st[sp++] = v; i += 5; }
        else if (op == 0x6A) { if (sp < 16) st[sp++] = (uint32_t)(int32_t)(int8_t)b[i + 1]; i += 2; }
        else if (op == 0xB9) { ecx = v; i += 5; }
        else if (op == 0x83 && b[i + 1] == 0xC4) { sp = 0; i += 3; }
        else if (op == 0xCC) i++;
        else if (op == 0xE8 || op == 0xE9) {
            uint32_t to = XU_MATS_CODE + i + 5u + v;
            float f[3] = { 0, 0, 0 };
            if (sp >= 3) { memcpy(&f[0], &st[sp - 1], 4); memcpy(&f[1], &st[sp - 2], 4); memcpy(&f[2], &st[sp - 3], 4); }
            switch (to) {
            case 0x283E50u: w_ident(); sp = 0; break;
            case 0x283FC0u: if (sp < 3) goto out; d2s_w_translate(f[0], f[1], f[2]); break;
            case 0x285570u: if (sp < 1) goto out; d2s_w_rot_z(rad16(st[sp - 1])); break;
            case 0x285450u: if (sp < 1) goto out; d2s_w_rot_y(rad16(st[sp - 1])); break;
            case 0x285330u: if (sp < 1) goto out; d2s_w_rot_x(rad16(st[sp - 1])); break;
            case 0x283D30u: if (sp < 3) goto out; d2s_w_scale3(f[0], f[1], f[2]); break;
            case 0x283ED0u:
                if (ecx < XU_MATS || (ecx - XU_MATS) / 64u >= NU_MATS || (ecx - XU_MATS) % 64u) goto out;
                s_umats[(ecx - XU_MATS) / 64u] = d2s_w;
                n++;
                break;
            default: goto out;
            }
            i += 5;
        } else goto out;
    }
    ok = n == NU_MATS;
out:
    d2s_w = save;
    if (!ok) { fprintf(stderr, TAG " static matrices: stopped at 0x%X (%d of %d)\n", XU_MATS_CODE + i, n, NU_MATS); fflush(stderr); }
    return ok;
}
static const uint8_t *inst_data(uint32_t va, uint32_t len)
{
    if (va >= XU_MATS && va + len <= XU_MATS + NU_MATS * 64u) return s_umats_ok ? (const uint8_t *)s_umats + (va - XU_MATS) : NULL;
    return (const uint8_t *)doa2u_xbe_at(va, len);
}
/* FUN_00267390: an object at a list of instances the entry's occluder picks
 * (records {u16 occ, -, instances, count}, 12 bytes; FUN_00266910): mode 0
 * xyz + the billboard, 1 xyz, 2 xyz + a Y angle, 3 a matrix. The instance
 * lists of DOA2.xbe's data are read where they are, those its start-up code
 * builds from s_umats (inst_data). */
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
        if (!cnt || cnt > 256u || !(data = inst_data(va, cnt * stride))) return;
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

static int up_tid(void) { return MEM8(A_SCENE) == 0 ? 0 : d2s_area(ST); }   /* SetupSubStage: SubStageID = TransitionID */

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
    if (t < 7) return t;
    d2s_trans_row_put(ST, 0, t);   /* LoadsOtherStage: the lower's area 0 */
    return 0;
}
/* FindNearestDragonHillTransitionPoint 0x202F90 (FUN_0014AF60 for the
 * upper), TransitionID 1 only: the faller falls to its hip's x within
 * [-3.8, 3.8], y -10, z 8.726 (the ledge before the tower), from its hip
 * when that is within x [-4.5, 4.5], else from (x clamped, 0.5, 6.0).
 * With either one in a stage-fall throw only the target counts. */
static int up_landing(int f, float *wp, float *tgt)
{
    float b[3], lo = xf(X_JUMP_XMIN), hi = xf(X_JUMP_XMAX);
    if (d2s_tid(ST) != 1) return 0;
    d2s_bone_pos(f & 1, 0, b);
    tgt[0] = clampf(b[0], xf(X_LAND_XMIN), xf(X_LAND_XMAX));
    tgt[1] = xf(X_LAND_Y);
    tgt[2] = xf(X_LAND_Z);
    if (d2s_fall_throw(0) || d2s_fall_throw(1)) return 2;
    if (b[0] >= lo && b[0] <= hi) memcpy(wp, b, sizeof b);
    else { wp[0] = clampf(b[0], lo, hi); wp[1] = xf(X_JUMP_Y); wp[2] = xf(X_JUMP_Z); }
    return 3;
}
/* the upper: areas 0-6 tier 0 (one stage, one space: DOA3's tier byte 0;
 * the core holds the area); TIDs 3 / 5 are stairs (IsStairTransition
 * 0x101D60: the tumble, d2s_tumble.c); fall damage FUN_00101EC0 (TID 1 / 4 / 6
 * 0x28, 3 / 5 0x1E, others DOA3's 20 = DOA2U's 0x14); DOA2U's scripted fall
 * shots (0x64A560 rows of 0x15) */
static const uint8_t k_up_tier_of_area[D2S_AREAS] = { 0, 0, 0, 0, 0, 0, 0, 0, 0 };
static const D2STiers k_up_tiers = {
    k_up_tier_of_area, up_next_area,
    { 0, 40, 0, 30, 40, 30, 40, 0, 0 },
    (1u << 3) | (1u << 5), 0,
    up_landing, 1,
    { { 0, 0 } }, { { 0, 0, 0 } }, { { 0, 0, 0, 0 } }, 0, NULL, NULL,
    { 1, 2, -17.5f }   /* the shaft leads on to T7 (0x1081E9: SubStageID 2, y <= -17.5) */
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
static int s_ufx_sorted;   /* the draw order has been made since (up_fades) */
static void up_fx_init(void)
{
    s_ufx_sorted = 0;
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

/* ── the breakable sections and their pieces (E7, 2026-12-24) ─────────────
 * 7 sections: 4 fences (A: 0x75DC88's {x, y, z, Y angle}) and 3 railings
 * (B: 0x75E078's). DOA2.xbe's static initialiser (0x343570-0x3437FF) makes
 * the records 0x75F598 / 0x75F638 {u16 occluder, u16 TransitionID, x, y, z,
 * angle, width, the two ends}: the places are read from the tables it reads,
 * the occluders and TransitionIDs from its immediates.
 * ProcessDragonHillBreakableSections 0x204140: a fighter going over the wall
 * (WallSplatState 4, DOA3's own) within 4.0 (squared) of a section of the
 * area breaks it: one a round. */
#define NSEC_A 4
#define NSEC   7
#define XU_SEC_A_POS   0x75DC88u
#define XU_SEC_B_POS   0x75E078u
#define XU_SEC_WIDTH   0x4145D4u
#define XU_RUMBLE_SEC  0x2B6u
#define SE_SECTION     0xADu
typedef struct { uint16_t occ, tid; float p[3]; uint32_t ang; float a[2], b[2]; } Section;
static Section s_sec[NSEC];
static int s_sec_broken = -1, s_sec_f = 2;   /* E389C0 / E389C4 */

/* DOA2U's 0x28-byte piece */
typedef struct { float p[3], v[3], g; int16_t rx, rz, vrx, vrz; int8_t delay, on; } Piece;
static Piece s_pa[0x31], s_pb[0x5D], s_pc[0x3A];
static int s_half = -1;                      /* 0x75DC84: the lower fence that fell with section 0 / 1 */
/* a set: groups {u32 places, u16 count, u16 object} of places {x, y, z, s16
 * angle} (16 bytes); the first two sets' places follow one another from
 * `flat` (the pointers are filled at run time) */
typedef struct { Piece *pc; int n; uint32_t groups; int ng; uint32_t flat; } PieceSet;
static const PieceSet k_set_a = { s_pa, 0x31, 0x75DFD8u, 0x14, 0x75DCC8u };
static const PieceSet k_set_b = { s_pb, 0x5D, 0x75E198u, 0x38, 0x75F6F0u };
static const PieceSet k_set_c = { s_pc, 0x3A, 0x75DBC8u, 0x0E, 0 };

/* piece i (within the set; half: 0 / 1 of set C, -1 all): its place and object */
static int piece_at(const PieceSet *s, int half, int i, uint32_t *place, uint32_t *obj)
{
    int g, at = 0, all = 0;
    for (g = 0; g < s->ng; g++) {
        uint32_t r = s->groups + (uint32_t)g * 8u;
        int n = xu16(r + 4), m = half < 0 ? n : n / 2;
        if (i < at + m) {
            int j = i - at + (half > 0 ? m : 0);
            *place = s->flat ? s->flat + (uint32_t)(all + j) * 16u : xu32(r) + (uint32_t)j * 16u;
            *obj = xu16(r + 6);
            return 1;
        }
        at += m; all += n;
    }
    return 0;
}
/* FUN_001FEF10: at their places, off */
static void pieces_reset(const PieceSet *s)
{
    int i, half, n = s->flat ? s->n : s->n / 2;
    for (half = s->flat ? -1 : 0; half < (s->flat ? 0 : 2); half++)
        for (i = 0; i < n; i++) {
            Piece *p = &s->pc[i + (half > 0 ? n : 0)];
            uint32_t at, ob;
            memset(p, 0, sizeof *p);
            p->delay = -1; p->on = -1;
            if (piece_at(s, half, i, &at, &ob)) { p->p[0] = xf(at); p->p[1] = xf(at + 4); p->p[2] = xf(at + 8); }
        }
}
/* FUN_001FFB10 / 0x1FFE80 / 0x1FF7F0: the pieces go, along the section's -z,
 * faster the nearer `from` */
static void pieces_go(Piece *p, int n, const float *from, float base)
{
    int i;
    for (i = 0; i < n; i++, p++) {
        float d[3], k;
        d[0] = p->p[0] - from[0]; d[1] = p->p[1] - from[1]; d[2] = p->p[2] - from[2];
        k = d[0] * d[0] + d[1] * d[1] + d[2] * d[2];
        if (k != 0.0f) k = 1.0f / k;
        if (k > 0.500001f) k = 0.500001f;
        k = k * 0.01f + base;
        p->v[0] = 0.0f; p->v[1] = 0.0f; p->v[2] = -k;
        p->g = -0.002f;
        p->vrx = (int16_t)((irnd() % 0x4B0) * 2 - 0x4B0);
        p->vrz = (int16_t)((irnd() % 0x5DC) * 2 - 0x5DC);
        p->delay = 0; p->on = 1;
    }
}
static void pieces_step(Piece *p, int n)   /* FUN_001FBDA0 */
{
    float s = s_uf.step > 0.0f ? s_uf.step : 0.0f;
    int i, j;
    for (i = 0; i < n; i++, p++) {
        if (p->delay >= 1) { p->delay--; continue; }
        for (j = 0; j < 3; j++) p->p[j] += p->v[j] * s;
        p->rx = (int16_t)(p->rx + (int16_t)(int)((float)p->vrx * s));
        p->rz = (int16_t)(p->rz + (int16_t)(int)((float)p->vrz * s));
        p->v[1] += p->g * s;
    }
}
/* FUN_001FF000: a set at a place (NULL: the stage's space); mode 1 turns
 * each by X its place's angle, then Y, Z its own; mode 0 Y, X, Z */
static void pieces_draw(const PieceSet *s, int half, const float *at, uint32_t ang, int mode)
{
    D2SMat base;
    int i, n = half < 0 ? s->n : s->n / 2;
    d2s_w = s_uf.stage;
    if (at) { d2s_w_translate(at[0], at[1], at[2]); d2s_w_rot_y(ang); }
    base = d2s_w;
    for (i = 0; i < n; i++) {
        const Piece *p = &s->pc[i + (half > 0 ? n : 0)];
        uint32_t pl, ob, a;
        if (p->on <= 0 || !piece_at(s, half, i, &pl, &ob) || !obj_ok(ob)) continue;
        a = (uint32_t)(int32_t)xs16(pl + 0xCu);
        d2s_w = base;
        d2s_w_translate(p->p[0], p->p[1], p->p[2]);
        if (mode) { d2s_w_rot_x(a); d2s_w_rot_y((uint32_t)(int32_t)p->rx); }
        else { d2s_w_rot_y(a); d2s_w_rot_x((uint32_t)(int32_t)p->rx); }
        d2s_w_rot_z((uint32_t)(int32_t)p->rz);
        d2s_draw_opaque(ob);
    }
}

/* the break's dust: 50 puffs of effect objects 0x75D348 (FUN_001FF250 /
 * 0x1FF430 / 0x1FC100: those behind the fighter in slot 1, those before it
 * in slot 3) */
#define XU_DUST_OBJS 0x75D348u
typedef struct { float p[3], v[3], a; int life; uint8_t frame, far_; } Puff;
static Puff s_puff[50];
static int s_puff_f;
static void puffs_go(const float *at, int f)
{
    int i;
    s_puff_f = f & 1;
    for (i = 0; i < 50; i++) {
        Puff *p = &s_puff[i];
        float y = ((float)irnd() / 32768.0f - 0.5f) * 1.42f, r = (float)irnd() / 32768.0f * 0.4f + 0.4f;
        int a = (int)((float)(irnd() % 0x168) * 182.04445f);
        p->p[0] = at[0] + fsin(a) * r;
        p->p[1] = at[1] - 1.0f + y;
        p->p[2] = at[2] + d2s_fx_cos16(a) * r;
        p->v[0] = (p->p[0] - at[0]) * 0.011f; p->v[1] = 0.0f; p->v[2] = (p->p[2] - at[2]) * 0.011f;
        p->a = 0.0f; p->life = irnd() % 10 + 0x28; p->frame = 0; p->far_ = 0;
    }
}
static void puffs_step(void)
{
    float s = s_uf.step > 0.0f ? s_uf.step : 0.0f, dx = px(s_puff_f) - d2s_eye[0], dz = pz(s_puff_f) - d2s_eye[2], d = dx * dx + dz * dz;
    int i, j;
    for (i = 0; i < 50; i++) {
        Puff *p = &s_puff[i];
        float ex, ez;
        if (p->life < 0) continue;
        for (j = 0; j < 3; j++) p->p[j] += p->v[j] * s;
        ex = p->p[0] - d2s_eye[0]; ez = p->p[2] - d2s_eye[2];
        p->far_ = d <= ex * ex + ez * ez;
        if (p->frame < 8) p->frame++;
        p->a = clampf(p->a + (p->life < 10 ? -0.02f : 0.04f) * s, 0.0f, 0.3f);
        p->life--;
    }
}
static void puffs_draw(int far_)
{
    int i;
    for (i = 0; i < 50; i++) {
        const Puff *p = &s_puff[i];
        uint32_t o;
        if (p->life < 0 || p->far_ != far_ || !(p->a > 0.0f) || !(o = d2s_efc_obj(xu16(XU_DUST_OBJS + p->frame * 2u)))) continue;
        d2s_w = s_uf.stage;
        d2s_w_translate(p->p[0], p->p[1], p->p[2]);
        w_mul(&s_uf.bill);
        d2s_w_scale3(0.8f, 0.8f, 1.0f);
        d2s_draw_ex_obj(o, 0x700, p->a);
    }
}

static void sections_reset(void)   /* FUN_00200300 */
{
    int i;
    pieces_reset(&k_set_a); pieces_reset(&k_set_b); pieces_reset(&k_set_c);
    for (i = 0; i < 50; i++) s_puff[i].life = -1;
    s_sec_broken = -1; s_sec_f = 2; s_half = -1;
}
static void sections_boot(void)
{
    /* MOV word ptr [..], imm16 of the initialiser: {occluder, TransitionID} of
     * sections 1-3 and 6; section 0's are in the data, 4 and 5 are {0, 0} */
    static const uint32_t k_imm[NSEC][2] = {
        { 0, 0 }, { 0x34368Fu, 0x343698u }, { 0x3436A9u, 0x3436B2u }, { 0x3436C3u, 0x3436CCu }, { 0, 0 }, { 0, 0 }, { 0x3437CFu, 0x3437D8u },
    };
    int i;
    memset(s_sec, 0, sizeof s_sec);
    for (i = 0; i < NSEC; i++) {
        Section *s = &s_sec[i];
        uint32_t p = i < NSEC_A ? XU_SEC_A_POS + (uint32_t)i * 16u : XU_SEC_B_POS + (uint32_t)(i - NSEC_A) * 16u;
        float w = xf(XU_SEC_WIDTH) * 0.5f, sn, cs;
        if (i == 0) { s->occ = xu16(0x75F598u); s->tid = xu16(0x75F59Au); }
        if (k_imm[i][0]) { s->occ = xu16(k_imm[i][0] + 7u); s->tid = xu16(k_imm[i][1] + 7u); }
        s->p[0] = xf(p); s->p[1] = xf(p + 4); s->p[2] = xf(p + 8); s->ang = xu32(p + 12);
        sn = fsin((int)s->ang + 0x4000); cs = d2s_fx_cos16((int)s->ang + 0x4000);   /* FUN_001FBF00 */
        s->a[0] = s->p[0] + sn * w; s->a[1] = s->p[2] + cs * w;
        s->b[0] = s->p[0] - sn * w; s->b[1] = s->p[2] - cs * w;
    }
}
static float seg_d2(float x, float z, const float *a, const float *b)
{
    float dx = b[0] - a[0], dz = b[1] - a[1], l = dx * dx + dz * dz, t;
    t = l > 0.0f ? clampf(((x - a[0]) * dx + (z - a[1]) * dz) / l, 0.0f, 1.0f) : 0.0f;
    dx = a[0] + dx * t - x; dz = a[1] + dz * t - z;
    return dx * dx + dz * dz;
}
/* FindDragonHillBrokenSection 0x1FC2D0 */
static int section_hit(int *who)
{
    int g, f, i, t = up_tid();
    for (g = 0; g < 2; g++)                       /* the fences, then the railings */
        for (f = 0; f < 2; f++) {
            float best = 4.0f;
            int k = -1;
            if (MEM8(pl(f) + P_SPLAT) != 4) continue;
            for (i = g ? NSEC_A : 0; i < (g ? NSEC : NSEC_A); i++) {
                float d;
                if (s_sec[i].tid != t) continue;
                d = seg_d2(px(f), pz(f), s_sec[i].a, s_sec[i].b);
                if (d < best) { best = d; k = i; }
            }
            if (k >= 0) { *who = f; return k; }
        }
    return -1;
}
/* BreakDragonHillSection 0x200330 */
static void section_break(int k, int f)
{
    static const float k_o[3] = { 0.0f, 0.0f, 0.0f };
    const Section *s;
    float at[3];
    if (k < 0 || k >= NSEC) return;
    s = &s_sec[k];
    s_sec_broken = k; s_sec_f = f > 1 ? 0 : f;
    memcpy(at, s->p, sizeof at);
    if (k < NSEC_A) {
        pieces_go(s_pa, 0x31, k_o, 0.02f);
        at[0] -= fsin((int)s->ang) * 0.8f; at[1] -= 1.3f; at[2] -= d2s_fx_cos16((int)s->ang) * 0.8f;
        if (k < 2) { s_half = k; pieces_go(s_pc + k * 0x1D, 0x1D, k_o, 0.04f); }
    } else {
        float c[3];
        c[0] = xf(0x75FCC0u); c[1] = xf(0x75FCC4u); c[2] = xf(0x75FCC8u);
        pieces_go(s_pb, 0x5D, c, 0.02f);
        at[1] -= 0.8f;
    }
    puffs_go(at, s_sec_f);
    d2s_fx_se_at_fighter(SE_SECTION, s_sec_f);
    if (!d2s_replay()) { d2s_fx_rumble_start(0, XU_RUMBLE_SEC, NULL, 6, 0, 0); d2s_fx_rumble_start(1, XU_RUMBLE_SEC, NULL, 6, 0, 0); }
    if (d2s_test()) { fprintf(stderr, TAG " section %d broken by P%d (area %d)\n", k, s_sec_f + 1, up_tid()); fflush(stderr); }
}
static void sections_step(void)
{
    if (!s_uf.anim) return;
    if (d2s_live_fight()) {
        int f = 0, k;
        if (s_sec_broken < 0 && (k = section_hit(&f)) >= 0) section_break(k, f);
        s_uword = (s_uword & ~0xFC0000u) | ((uint32_t)s_sec_broken & 0xFu) << 18 | ((uint32_t)s_sec_f & 3u) << 22;
    } else if (d2s_replay()) {
        int k = (int)(s_uword >> 18 & 0xFu);
        if (k == 0xF) { if (s_sec_broken >= 0) sections_reset(); }
        else if (k != s_sec_broken) { sections_reset(); section_break(k, (int)(s_uword >> 22 & 3u)); }
    }
    if (s_sec_broken >= 0 && s_sec_broken < NSEC_A) pieces_step(s_pa, 0x31);
    if (s_sec_broken >= NSEC_A) pieces_step(s_pb, 0x5D);
    if (s_half >= 0) pieces_step(s_pc + s_half * 0x1D, 0x1D);
    puffs_step();
}
static int section_shown(const Section *s, const D2SFxEntry *e)
{
    return s->occ == (e ? e->occ : 0xFFFFu) && (up_tid() != 4 || s->tid == 4);
}
/* FUN_001FFD00 (a list callback): the fences of the entry's occluder: 0xA8
 * whole, 0xB1 broken with its pieces */
static void sections_draw(const D2SFxEntry *e)
{
    int i;
    for (i = 0; i < NSEC_A; i++) {
        const Section *s = &s_sec[i];
        if (!section_shown(s, e)) continue;
        if (i == s_sec_broken) pieces_draw(&k_set_a, -1, s->p, s->ang, 1);
        d2s_w = s_uf.stage;
        d2s_w_translate(s->p[0], s->p[1], s->p[2]);
        d2s_w_rot_y(s->ang);
        prop(&s_uz, i == s_sec_broken ? 0xB1u : 0xA8u, e);
    }
}
/* FUN_00200040: the railings: 0x55 / 0x56 with two posts (0x57 / 0x58 at
 * 0x75E0A8) and three parts (0x71 / 0x72 at 0x75E108) */
static void put_at(uint32_t place, uint32_t obj, const D2SFxEntry *e)
{
    d2s_w = s_uf.stage;
    d2s_w_translate(xf(place), xf(place + 4), xf(place + 8));
    d2s_w_rot_y(xu32(place + 12));
    prop(&s_uz, obj, e);
}
static void railings_draw(const D2SFxEntry *e)
{
    int i, j;
    for (i = 0; i < NSEC - NSEC_A; i++) {
        const Section *s = &s_sec[NSEC_A + i];
        uint32_t br = NSEC_A + i == s_sec_broken;
        if (!section_shown(s, e)) continue;
        if (br) pieces_draw(&k_set_b, -1, s->p, s->ang, 1);
        put_at(XU_SEC_B_POS + (uint32_t)i * 16u, 0x55u + br, e);
        for (j = 0; j < 2; j++) put_at(0x75E0A8u + (uint32_t)(i * 2 + j) * 16u, 0x57u + br, e);
        for (j = 0; j < 3; j++) put_at(0x75E108u + (uint32_t)(i * 3 + j) * 16u, 0x71u + br, e);
    }
}
/* FUN_001FF950: the two parts below fences 0 and 1 (0x75DC38): 0xA4 whole,
 * 0xB0 with its pieces when the fence above it went */
static void halves_draw(const D2SFxEntry *e)
{
    int i;
    for (i = 0; i < 2; i++) {
        uint32_t p = 0x75DC38u + (uint32_t)i * 12u;
        d2s_w = s_uf.stage;
        d2s_w_translate(xf(p), xf(p + 4), xf(p + 8));
        prop(&s_uz, i == s_half ? 0xB0u : 0xA4u, e);
        if (i == s_half) pieces_draw(&k_set_c, i, NULL, 0, 1);
    }
}

/* ── the ropes (10 sections, 2026-12-24) ──────────────────────────────────
 * Ends at 0x4442E0 {x, y, z} x 2; groups 0x75F6B0 {u16 occluder, u16
 * TransitionID, u16 count}. ProcessDragonHillRopes 0x200570: the wind and a
 * coupled swing of the two inner points (0x75E358's constants); in area 1 a
 * fighter splatted within 0.6, in areas 4 / 6 a wall hit (0x200530), swings
 * one (0x1FC720). DetectDragonHillRopeSnap 0x2012D0: a full splat (state 3)
 * by rope 0 or 2 breaks it (0x200F80) into its links (0x1FC810 / 0x201460).
 * Drawn (0x200B90) as object 0x77 along the cubic through the ends and the
 * inner points at 0.33 / 0.67 (0x2DC70). */
#define NROPE 10
#define NLINK 32
#define XU_ROPE_ENDS   0x4442E0u
#define XU_ROPE_LONG   0x4443D0u   /* {0, 2}: these can break, sag 0.4 */
#define XU_ROPE_BRACE  0x4443D4u   /* {1, 3}: never found by a hit, 8 links */
#define XU_ROPE_GROUPS 0x75F6B0u
#define XU_ROPE_K      0x75E358u   /* {degrees, keep, back, couple, wind} */
#define XU_ROPE_FROM   0x75E36Cu   /* per breakable rope {x, y, z, -}: its pieces fly away from it */
#define ROPE_OBJ 0x77u
#define SE_ROPE_SWING 0xAEu
#define SE_ROPE_BREAK 0xAFu
typedef struct { float a[3], b[3]; int n, broken, t; float s0, s1, v0, v1, sag; uint16_t occ, tid; } Rope;
typedef struct { float p[3], v[3]; int16_t r[3], vr[3], life; uint8_t hits; } Link;
static Rope s_rope[NROPE];
static Link s_link[NLINK];
static int s_rope_broken, s_rope_f = 2;      /* E38960 / E38961 */
static float s_wind[3];
static int byte2(uint32_t va, int i) { return xu8(va) == i ? 0 : xu8(va + 1) == i ? 1 : -1; }
static void rope_reset(int i)   /* FUN_001FC5A0 */
{
    Rope *r = &s_rope[i];
    int j, g, at = 0;
    memset(r, 0, sizeof *r);
    for (j = 0; j < 3; j++) { r->a[j] = xf(XU_ROPE_ENDS + (uint32_t)(i * 24 + j * 4)); r->b[j] = xf(XU_ROPE_ENDS + (uint32_t)(i * 24 + 12 + j * 4)); }
    r->n = byte2(XU_ROPE_BRACE, i) >= 0 ? 8 : 16;
    r->sag = byte2(XU_ROPE_LONG, i) >= 0 ? 0.4f : 0.2f;
    for (g = 0; g < 4; g++) {
        uint32_t e = XU_ROPE_GROUPS + (uint32_t)g * 12u;
        if (i >= at && i < at + xu16(e + 4)) { r->occ = xu16(e); r->tid = xu16(e + 2); }
        at += xu16(e + 4);
    }
}
static void links_reset(void)
{
    int i;
    for (i = 0; i < NLINK; i++) s_link[i].life = -1;
    s_rope_broken = 0; s_rope_f = 2;
}
static void ropes_reset(void) { int i; for (i = 0; i < NROPE; i++) rope_reset(i); links_reset(); }
/* the rope's 4 points: the ends, the inner two hung by the sag at their swing */
static void rope_points(const Rope *r, float up, float q[4][3])
{
    float d[3], n[3], l, sn, cs, k = xf(XU_ROPE_K) * 182.04445f;
    int j;
    for (j = 0; j < 3; j++) { d[j] = (r->b[j] - r->a[j]) * 0.33f; q[0][j] = r->a[j]; q[3][j] = r->b[j]; }
    q[0][1] += up; q[3][1] += up;
    for (j = 0; j < 3; j++) { q[1][j] = q[0][j] + d[j]; q[2][j] = q[3][j] - d[j]; }
    l = sqrtf(d[0] * d[0] + d[1] * d[1] + d[2] * d[2]);
    if (!(l > 0.0f)) l = 1.0f;
    for (j = 0; j < 3; j++) n[j] = d[j] / l;
    sn = fsin((int)(r->s0 * k)); cs = d2s_fx_cos16((int)(r->s0 * k));
    q[1][0] -= sn * r->sag * n[2]; q[1][2] += sn * r->sag * n[0]; q[1][1] -= cs * r->sag;
    sn = fsin((int)(r->s1 * k)); cs = d2s_fx_cos16((int)(r->s1 * k));
    q[2][0] -= sn * r->sag * n[2]; q[2][2] += sn * r->sag * n[0]; q[2][1] -= cs * r->sag;
}
static void rope_cubic(float q[4][3], float t, float *o)   /* FUN_0002DAA0: through the four, at 0 / 0.33 / 0.67 / 1 */
{
    static const float k_t[4] = { 0.0f, 0.33f, 0.67f, 1.0f };
    int i, j;
    o[0] = o[1] = o[2] = 0.0f;
    for (i = 0; i < 4; i++) {
        float w = 1.0f;
        for (j = 0; j < 4; j++) if (j != i) w *= (t - k_t[j]) / (k_t[i] - k_t[j]);
        for (j = 0; j < 3; j++) o[j] += w * q[i][j];
    }
}
static void vnorm(float *v)
{
    float l = sqrtf(v[0] * v[0] + v[1] * v[1] + v[2] * v[2]);
    if (l > 0.0f) { v[0] /= l; v[1] /= l; v[2] /= l; }
}
static void rope_link(const Frame *fr, Fades *fz, uint32_t ob, const float *a, const float *b, int k, const D2SFxEntry *e)   /* FUN_001FC320 */
{
    float d[3], x[3], y[3], ks = xf(0x443F60u);
    const float *r1, *r2;
    D2SMat m;
    int j;
    for (j = 0; j < 3; j++) d[j] = (b[j] - a[j]) * ks;
    x[0] = -d[2]; x[1] = 0.0f; x[2] = d[0];                       /* d x (0, 1, 0) */
    y[0] = d[1] * x[2] - d[2] * x[1]; y[1] = d[2] * x[0] - d[0] * x[2]; y[2] = d[0] * x[1] - d[1] * x[0];
    vnorm(x); vnorm(y);
    if (k & 1) { r1 = y; r2 = x; }
    else { for (j = 0; j < 3; j++) y[j] = -y[j]; r1 = x; r2 = y; }
    memset(m.m, 0, sizeof m.m);
    m.m[15] = 1.0f;
    for (j = 0; j < 3; j++) { m.m[j] = d[j] * 0.5f; m.m[4 + j] = r1[j]; m.m[8 + j] = r2[j]; }
    d2s_w = fr->stage;
    d2s_w_translate((a[0] + b[0]) * 0.5f, (a[1] + b[1]) * 0.5f, (a[2] + b[2]) * 0.5f);
    w_mul(&m);
    prop(fz, ob, e);
}
static void ropes_draw(const D2SFxEntry *e)   /* FUN_00200B90 */
{
    int i, k, t = up_tid();
    uint16_t occ = e ? e->occ : 0xFFFFu;
    if (e && (!e->enabled || !(e->alpha > 0.0f))) return;
    if (t == 3 || t == 5 || ((t == 4 || t == 6) && fall_camera())) t = 1;
    for (i = 0; i < NROPE; i++) {
        const Rope *r = &s_rope[i];
        float q[4][3], a[3], b[3];
        if (r->broken || r->tid != t || r->occ != occ) continue;
        rope_points(r, 0.0f, q);
        memcpy(a, q[0], sizeof a);
        for (k = 1; k <= r->n; k++) {
            if (k < r->n) rope_cubic(q, (float)k / (float)r->n, b); else memcpy(b, q[3], sizeof b);
            rope_link(&s_uf, &s_uz, ROPE_OBJ, a, b, k - 1, e);
            memcpy(a, b, sizeof a);
        }
    }
}
static float rope_dist(int i, const float *p)   /* FUN_001FC660 */
{
    const Rope *r = &s_rope[i];
    float dy = (r->a[1] + r->b[1]) * 0.5f - p[1], a[2], b[2];
    if (dy < 0.0f) dy = -dy;
    if (dy >= 2.0f) return dy;
    a[0] = r->a[0]; a[1] = r->a[2]; b[0] = r->b[0]; b[1] = r->b[2];
    return sqrtf(seg_d2(p[0], p[2], a, b));
}
static int rope_near(int f, float rad)   /* FindDragonHillRopeNear 0x200470 */
{
    float p[3], d;
    int i, best = -1, t = up_tid();
    d2s_bone_pos(f, 0, p);
    for (i = 0; i < NROPE; i++) {
        if (s_rope[i].tid != t || s_rope[i].broken || byte2(XU_ROPE_BRACE, i) >= 0) continue;
        d = rope_dist(i, p);
        if (d < rad) { rad = d; best = i; }
    }
    return best;
}
static void rope_swing(int i, int f)   /* SwingDragonHillRope 0x1FC720 */
{
    Rope *r = &s_rope[i];
    r->s0 += ((float)irnd() / 32768.0f + 0.5f) * 0.6f; if (r->s0 > 0.9f) r->s0 = 0.9f;
    r->s1 += ((float)irnd() / 32768.0f + 0.5f) * 0.6f; if (r->s1 > 0.9f) r->s1 = 0.9f;
    r->t = 60;
    d2s_fx_se_at_fighter(SE_ROPE_SWING, f);
    if (d2s_test()) { fprintf(stderr, TAG " rope %d swings (P%d, area %d)\n", i, f + 1, up_tid()); fflush(stderr); }
}
static void rope_break(int i, int f)   /* BreakDragonHillRope 0x200F80 */
{
    Rope *r = &s_rope[i];
    float q[4][3], a[3], b[3];
    int k, n = 0, j, w = byte2(XU_ROPE_LONG, i);
    uint32_t from = XU_ROPE_FROM + (uint32_t)(w < 0 ? 0 : w) * 16u;
    s_rope_broken = i; s_rope_f = f & 1;
    r->broken = 1;
    d2s_fx_se_at_fighter(SE_ROPE_BREAK, f & 1);
    if (!d2s_replay()) { d2s_fx_rumble_start(0, 0x88B, NULL, 6, 0, 0); d2s_fx_rumble_start(1, 0x88B, NULL, 6, 0, 0); }
    rope_points(r, 1.0f, q);
    memcpy(a, q[0], sizeof a);
    for (k = 1; k <= 32 && n < NLINK; k++, n++) {
        Link *l = &s_link[n];
        float d[2], len;
        if (k < 32) rope_cubic(q, (float)k / 32.0f, b); else memcpy(b, q[3], sizeof b);
        for (j = 0; j < 3; j++) { l->p[j] = (a[j] + b[j]) * 0.5f; l->r[j] = (int16_t)irnd(); }
        for (j = 0; j < 3; j++) l->vr[j] = (int16_t)(irnd() % 0x1555 - 0xAAA);
        l->hits = 0; l->life = (int16_t)(irnd() % 0x15 + 0x28);
        d[0] = l->p[0] - xf(from); d[1] = l->p[2] - xf(from + 8);
        len = sqrtf(d[0] * d[0] + d[1] * d[1]);
        if (len > 0.0f) { d[0] *= 0.075f / len; d[1] *= 0.075f / len; }
        l->v[0] = ((float)irnd() / 32768.0f - 0.5f) * 0.1f - d[0];
        l->v[2] = ((float)irnd() / 32768.0f - 0.5f) * 0.1f - d[1];
        l->v[1] = (float)irnd() / 32768.0f * 0.075f;
        memcpy(a, b, sizeof a);
    }
    if (d2s_test()) { fprintf(stderr, TAG " rope %d broken by P%d\n", i, s_rope_f + 1); fflush(stderr); }
}
/* FUN_001FCAF0: the floor under area 1's broken ropes: the stairs both sides */
static float link_floor(float x, float z)
{
    float t;
    if (z >= xf(0x4443ECu)) return xf(0x4443F8u);
    if (x > 0.0f) {
        if (x >= xf(0x4444A4u)) return xf(0x4443F8u);
        t = x - xf(0x75FCD4u);
    } else {
        if (x <= xf(0x4443E8u)) return xf(0x4443F8u);
        t = -(x - xf(0x75FCD8u));
    }
    if (t < 0.0f) t = 0.0f;
    t = xf(0x4443F0u) - (float)(int)(t * xf(0x4444A0u)) * xf(0x4443E0u);
    return t < xf(0x4443F4u) ? xf(0x4443F4u) : t;
}
static void links_step(void)   /* FUN_00201460 */
{
    float s = s_uf.step > 0.0f ? s_uf.step : 0.0f;
    int i, j;
    if (s_rope_f == 2) return;
    for (i = 0; i < NLINK; i++) {
        Link *l = &s_link[i];
        float g;
        if (l->life < 0) continue;
        for (j = 0; j < 3; j++) { l->p[j] += l->v[j] * s; l->r[j] = (int16_t)(l->r[j] + (int16_t)(int)((float)l->vr[j] * s)); }
        g = link_floor(l->p[0], l->p[2]) - 1.0f;
        if (l->p[1] <= g) {
            if (l->v[1] < 0.0f) {
                l->p[1] = g; l->hits++;
                l->v[1] *= -0.01f;
                l->r[2] = 0; l->vr[2] = 0; l->vr[0] = 0x4000;
                if (l->v[1] < 0.0001f) { l->v[0] = l->v[1] = l->v[2] = 0.0f; l->vr[0] = l->vr[1] = 0; }
            }
        } else l->v[1] -= s * 0.00375f;
        if (l->hits) l->life = (int16_t)(l->life - (int)(s + 0.701f));
    }
}
static void links_draw(void)   /* FUN_001FCA10 */
{
    int i;
    for (i = 0; i < NLINK; i++) {
        const Link *l = &s_link[i];
        if (l->life <= 0) continue;
        d2s_w = s_uf.stage;
        d2s_w_translate(l->p[0], l->p[1], l->p[2]);
        d2s_w_rot_z((uint32_t)(int32_t)l->r[2]); d2s_w_rot_y((uint32_t)(int32_t)l->r[1]); d2s_w_rot_x((uint32_t)(int32_t)l->r[0]);
        ex700(&s_uf, ROPE_OBJ, l->life < 30 ? (float)l->life / 30.0f : 1.0f);
    }
}
static void ropes_step(void)
{
    float s = s_uf.step > 0.0f ? s_uf.step : 0.0f, keep = xf(XU_ROPE_K + 4), back = xf(XU_ROPE_K + 8), cpl = xf(XU_ROPE_K + 12), wk = xf(XU_ROPE_K + 16);
    int i, f, t = up_tid();
    uint32_t swung = 0;
    if (!s_uf.anim) return;
    d2s_fx_wind_at(s_wind, 0, NULL);
    if (d2s_live_fight()) {
        if (t == 1)
            for (f = 0; f < 2; f++) {
                if (MEM8(pl(f) + P_SPLAT) != 1) continue;
                if ((i = rope_near(f, 0.6f)) >= 0) { if (s_rope[i].t < 57) rope_swing(i, f); break; }
            }
        if (s_rope_f == 2 && t == 1)
            for (f = 0; f < 2; f++) {
                float p[3], d, rad = 0.6f;
                int k, hit = -1;
                if (MEM8(pl(f) + P_SPLAT) != 3) continue;   /* DOA2U also leaves out Tengu's move 0x137: not in DOA3 */
                d2s_bone_pos(f, 0, p);
                for (k = 0; k < 2; k++) { int r = xu8(XU_ROPE_LONG + (uint32_t)k); if (r < NROPE && (d = rope_dist(r, p)) < rad) { rad = d; hit = r; } }
                if (hit >= 0 && !s_rope[hit].broken) { rope_break(hit, f); break; }
            }
        for (i = 0; i < NROPE; i++) if (s_rope[i].t == 60) swung |= 1u << i;
        s_uword = (s_uword & ~0xFFFFu) | ((uint32_t)s_rope_broken & 0xFu) | (uint32_t)s_rope_f << 4 | swung << 6;
    } else if (d2s_replay()) {
        int rf = (int)(s_uword >> 4 & 3u), rb = (int)(s_uword & 0xFu);
        for (i = 0; i < NROPE; i++) if ((s_uword >> (6 + i) & 1u) && s_rope[i].t < 57) rope_swing(i, 0);
        if (rf == 2) { if (s_rope_f != 2) ropes_reset(); }
        else if (s_rope_f == 2 && rb < NROPE) rope_break(rb, rf);
    }
    for (i = 0; i < NROPE; i++) {
        Rope *r = &s_rope[i];
        float n[3], w;
        if ((r->t -= (int)(s + 0.701f)) < 0) r->t = 0;
        if (r->broken || r->tid != t || !(s > 0.0f)) continue;
        n[0] = r->a[0] - r->b[0]; n[1] = r->a[1] - r->b[1]; n[2] = r->a[2] - r->b[2];
        vnorm(n);
        w = n[2] * s_wind[0] + n[1] * s_wind[1] - n[0] * s_wind[2];
        r->v0 = (r->s1 - r->s0) * cpl + r->s0 * back + r->v0 * keep;
        r->v1 = (r->s0 - r->s1) * cpl + r->s1 * back + r->v1 * keep;
        r->v0 += (float)irnd() / 32768.0f * wk * w;
        r->v1 += (float)irnd() / 32768.0f * wk * w;
        r->s0 += r->v0 * s; r->s1 += r->v1 * s;
    }
    links_step();
}

/* ── the hanging lamps (0x75F528: 7 groups of 16 bytes {u16 occluder, u8
 * TransitionID, u16 lamps' locators, u16 bodies' locators, u32 with the
 * holder}) ─────────────────────────────────────────────────────────────
 * FUN_001FDA40 flickers each, FUN_00203990 draws the entry's group: the
 * holder 0x17 and the body 0x19 (FUN_001FDB80 part 0), then its light
 * facing the eye's yaw, additive (part 1). */
#define XU_LAMPS 0x75F528u
#define NLAMPG 7
#define NLAMP  24
typedef struct { int t, per; float v, amp; } Lamp;
static Lamp s_lamp[NLAMPG][NLAMP];
static int lamp_n(int g)
{
    int n = d2s_fx_locator_count(xu16(XU_LAMPS + (uint32_t)g * 16u + 4u), s_uf.k);
    return n < 0 ? 0 : n > NLAMP ? NLAMP : n;
}
static int lamp_period(void) { return (int)((float)irnd() / 32768.0f * 6.0f + 10.0f) + 1; }
static void lamp_reset(Lamp *l) { l->t = (irnd() % 5) * 5; l->per = lamp_period(); l->v = 0.0f; l->amp = 1.0f; }
static void lamp_tick(Lamp *l)   /* FUN_001FDA40 / 0x208370 */
{
    float k = (float)l->t / (float)l->per * 2.0f - 1.0f;
    l->v = (1.0f - k * k) * l->amp;
    if (++l->t >= l->per) {
        float r = (float)irnd() / 32768.0f;
        l->t = 0; l->per = lamp_period();
        l->amp = r * r * 0.1f + 1.0f;
    }
}
static void lamps_reset(void)
{
    static const uint16_t k_glow[] = { 0x18, 0x61, 0x62, 0x63, 0x64 };
    int g, i;
    for (g = 0; g < NLAMPG; g++)
        for (i = 0; i < NLAMP; i++) lamp_reset(&s_lamp[g][i]);
    for (i = 0; i < 5; i++) if (obj_ok(k_glow[i])) d2s_fx_render_flags(d2s_obj_at(k_glow[i]), 1, 0);
}
static void lamps_step(void)
{
    int g, i;
    if (!s_uf.anim) return;
    for (g = 0; g < NLAMPG; g++)
        for (i = 0; i < NLAMP; i++) lamp_tick(&s_lamp[g][i]);
}
static void lamps_draw(const D2SFxEntry *e)
{
    int g, i, n;
    uint16_t occ = e ? e->occ : 0xFFFFu;
    uint32_t r;
    for (g = 0; g < NLAMPG; g++) if (xu16(XU_LAMPS + (uint32_t)g * 16u) == occ) break;
    if (g == NLAMPG || (e && e->hidden)) return;
    r = XU_LAMPS + (uint32_t)g * 16u;
    if (xu8(r + 2) != up_tid()) return;
    n = lamp_n(g);
    for (i = 0; i < n; i++) {
        uint32_t a = d2s_fx_locator(xu16(r + 4), i, s_uf.k), b = d2s_fx_locator(xu16(r + 6), i, s_uf.k);
        D2SMat m;
        if (a && xu32(r + 8)) { d2s_m_copy_from_guest(&m, a); d2s_w = s_uf.stage; w_mul(&m); if (obj_ok(0x17)) d2s_draw_opaque(0x17); }
        if (b) { d2s_m_copy_from_guest(&m, b); d2s_w = s_uf.stage; w_mul(&m); if (obj_ok(0x19)) d2s_draw_opaque(0x19); }
    }
    d2s_set_blend(0x302u, 1u);
    for (i = 0; i < n; i++) {
        uint32_t a = d2s_fx_locator(xu16(r + 4), i, s_uf.k);
        float v = s_lamp[g][i].v, big = v * 0.1f + 0.5f, small_ = v * 0.05f + 0.5f, al = clampf(big, 0.0f, 1.0f);
        D2SMat at;
        int j;
        if (!a) continue;
        d2s_w = s_uf.stage;
        d2s_w_translate(MEMF(a + 0x30u), MEMF(a + 0x34u), MEMF(a + 0x38u));
        d2s_w_rot_y(d2s_yaw);
        at = d2s_w;
        d2s_w_scale3(big, big, 1.0f); late_put(&s_uf, 0x64, 1.0f);
        d2s_w = at; d2s_w_scale3(small_, small_, 1.0f); late_put(&s_uf, 0x18, 1.0f);
        d2s_w = at; d2s_w_scale3(big, big, 1.0f);
        for (j = 0x61; j <= 0x63; j++) late_put(&s_uf, (uint32_t)j, al);
    }
    d2s_set_blend(0x302u, 0x303u);
}

/* ── the far smoke (FUN_001FE780 / 0x1FE460 / 0x1FEDE0) ───────────────────
 * Three columns rising from polylines in the valley (0x75D158 6 points,
 * 0x75D1A0 4, 0x75D1D0 2), a puff each 40 / 65 / 200 frames; run 4000
 * frames ahead at Init. */
typedef struct { float p[3], vy, a, sz; int life; int16_t rz, vrz; } Smoke;
#define NSMOKE 64
static Smoke s_smoke[3][NSMOKE];
static int s_smoke_seg[3];
static void smoke_add(int k, const float *p)
{
    Smoke *q = NULL;
    int i;
    for (i = 0; i < NSMOKE; i++) { if (s_smoke[k][i].life <= 0) { q = &s_smoke[k][i]; break; } if (!q || s_smoke[k][i].life < q->life) q = &s_smoke[k][i]; }
    memset(q, 0, sizeof *q);
    memcpy(q->p, p, sizeof q->p);
    if (k == 0) {
        q->vy = (float)irnd() / 32768.0f * 0.012f + 0.01f;
        q->life = irnd() % 0xDC + 800; if ((irnd() & 0xF) == 0) q->life += 500;
        q->sz = (float)irnd() / 32768.0f * 0.56999004f + 1.000001f;
    } else if (k == 1) {
        q->p[1] -= 35.0f;
        q->vy = (float)irnd() / 32768.0f * 0.015f + 0.022f;
        q->life = irnd() % 0x15E + 2000; if (irnd() % 0xB == 0) q->life += 0x2D0;
        q->sz = (float)irnd() / 32768.0f * 0.46999002f + 2.000001f;
    } else {
        q->p[1] -= 10.0f;
        q->vy = (float)irnd() / 32768.0f * 0.016f + 0.012f;
        q->life = 0x8AC;
        q->sz = (float)irnd() / 32768.0f * 0.66998994f + 0.700001f;
    }
    q->vrz = (int16_t)(((float)irnd() / 32768.0f + 1.0f) * 20.0f);
    q->rz = (int16_t)irnd();
    if (irnd() & 1) q->vrz = (int16_t)-q->vrz;
}
static void smoke_step(int frame, float s)
{
    static const struct { uint32_t line; int n, every; float grow, in, out; } k_s[3] = {
        { 0x75D158u, 6, 0x28, 0.001f, 0.002f, 0.006f }, { 0x75D1A0u, 4, 0x41, 0.002f, 0.001f, 0.003f }, { 0x75D1D0u, 2, 200, 0.001f, 0.001f, 0.003f } };
    int k, i, j;
    if (!(s > 0.0f)) return;
    for (k = 0; k < 3; k++) {
        for (i = 0; i < NSMOKE; i++) {
            Smoke *q = &s_smoke[k][i];
            if (q->life <= 0) continue;
            q->p[1] += q->vy * s;
            q->rz = (int16_t)(q->rz + q->vrz);
            q->sz += k_s[k].grow * s; if (q->sz > 20.1f) q->sz = 20.1f;
            if (q->life < 0x50) { q->a -= k_s[k].out * s; if (q->a <= 0.0f) q->life = -1; }
            else { q->a += k_s[k].in * s; q->life -= (int)(s + 0.701f); }
            q->a = clampf(q->a, 0.0f, 1.0f);
        }
        if (frame % k_s[k].every <= (int)(s - 1.0f)) {
            uint32_t a = k_s[k].line + (uint32_t)s_smoke_seg[k] * 12u;
            float t = (float)irnd() / 32768.0f, p[3];
            for (j = 0; j < 3; j++) { float u = xf(a + (uint32_t)j * 4u), v = xf(a + 12u + (uint32_t)j * 4u); p[j] = (v - u) * t + u; }
            smoke_add(k, p);
            s_smoke_seg[k] = (s_smoke_seg[k] + 1) % (k_s[k].n - 1);
        }
    }
}
static void smoke_reset(void)
{
    int i;
    memset(s_smoke, 0, sizeof s_smoke); memset(s_smoke_seg, 0, sizeof s_smoke_seg);
    for (i = 0; i < 4; i++) if (obj_ok((uint32_t)i)) d2s_fx_render_flags(d2s_obj_at((uint32_t)i), 1, 0);
    for (i = 0; i < 4000; i++) smoke_step(i, 1.0f);
}
static void smoke_draw(void)
{
    int k, i;
    for (k = 0; k < 3; k++)
        for (i = 0; i < NSMOKE; i++) {
            const Smoke *q = &s_smoke[k][i];
            if (q->life <= 0 || (q->p[1] < -70.0f && q->p[0] < 140.0f && q->p[0] > -140.0f)) continue;
            d2s_w = s_uf.stage;
            d2s_w_translate(q->p[0], q->p[1], q->p[2]);
            w_mul(&s_uf.bill);
            d2s_w_rot_z((uint32_t)(int32_t)q->rz);
            d2s_w_scale3(q->sz, q->sz, 1.0f);
            late_put(&s_uf, 1, q->a);
        }
}

/* DOA2U's camera 3 with scripts 0x2C-0x2F is the Stage Select flyby
 * (0x63FC4C: script 0x2C): nothing fades, and a few draws are its own */
static int up_reel(void) { return MEM8(A_SCENE) == 0; }
/* FUN_001FCCA0: the entries drawn at all in the area */
static void up_enables(void)
{
    static const uint8_t k_top[] = { 0, 5, 6 }, k_not6[] = { 16, 17, 18, 19, 21 }, k_not4[] = { 30, 31, 32, 33 };
    int t = up_tid();
    unsigned i;
    if (!s_uz.ok) return;
    for (i = 0; i < sizeof k_top; i++) if (k_top[i] < s_uz.fx.n) s_uz.fx.e[k_top[i]].enabled = (uint8_t)(t == 0 || (t == 1 && fall_camera()));
    for (i = 0; i < sizeof k_not6; i++) if (k_not6[i] < s_uz.fx.n) s_uz.fx.e[k_not6[i]].enabled = (uint8_t)(t != 6);
    for (i = 0; i < sizeof k_not4; i++) if (k_not4[i] < s_uz.fx.n) s_uz.fx.e[k_not4[i]].enabled = (uint8_t)(t != 4);
}
#define XU_LIGHTS_IN 0x75E3A8u   /* FUN_001FCBC0: 4 lights for the rooms */
static void up_lights_in(void)
{
    uint32_t d[4 * 20];
    if (doa2u_xbe_read(XU_LIGHTS_IN, d, sizeof d)) d2s_apply_lights(d, 0);
}
/* the list callbacks that draw an object at a locator group (FUN_001FCC30) */
typedef struct { uint32_t fn, pairs; uint8_t n; uint16_t obj; } LocCall;
static const LocCall k_up_loc[] = {
    { 0x202D80u, 0x75EF54u, 4, 0x6F }, { 0x202DA0u, 0x75EF68u, 3, 0x12D }, { 0x202DC0u, 0x75EF74u, 3, 0x12E },
    { 0x202DE0u, 0x75EF80u, 1, 0x12F }, { 0x202E00u, 0x75EF84u, 1, 0x130 }, { 0x202E20u, 0x75EF88u, 2, 0xE0 },
    { 0x202E40u, 0x75EF98u, 1, 0x108 }, { 0x202E60u, 0x75EFA4u, 1, 0x9B }, { 0x202E80u, 0x75EFA8u, 2, 0xB8 },
    { 0x202EA0u, 0x75EFB8u, 3, 0xB9 }, { 0x202EA0u, 0x75EFB8u, 3, 0xBA }, { 0x202EE0u, 0x75EFC4u, 2, 0x94 },
    { 0x202F00u, 0x75EFCCu, 2, 0x95 }, { 0x202F20u, 0x75EFD4u, 2, 0x75 },
};
/* the other callbacks; 0 when fn is not one of them */
static int up_fx_call2(uint32_t fn, const D2SFxEntry *e, uint32_t arg)
{
    int t = up_tid(), hit = 0;
    unsigned i;
    for (i = 0; i < sizeof k_up_loc / sizeof k_up_loc[0]; i++)
        if (k_up_loc[i].fn == fn) { at_group(&s_uz, &s_uf, e, k_up_loc[i].pairs, k_up_loc[i].n, k_up_loc[i].obj, 3, (uint8_t)arg); hit = 1; }
    if (hit) return 1;
    d2s_w = s_uf.stage;
    switch (fn) {
    case 0x202F40u:   /* object 0x9C by the rooms' lights */
        up_lights_in();
        at_group(&s_uz, &s_uf, e, 0x75EFDCu, 2, 0x9C, 3, (uint8_t)arg);
        lights_restore(&s_uf);
        return 1;
    case 0x203290u:
        if (up_reel() || t == 1) { up_lights_in(); prop(&s_uz, 0xA1, e); lights_restore(&s_uf); }
        return 1;
    case 0x1FCBC0u: up_lights_in(); return 1;
    case 0x1FCC00u: lights_restore(&s_uf); return 1;
    case 0x203340u: if (t == 4) prop(&s_uz, 0xEB, e); return 1;
    case 0x203370u: prop(&s_uz, !up_reel() && t <= 1 ? 0xB5 : 0xB3, e); d2s_w = s_uf.stage; prop(&s_uz, 0xB4, e); return 1;
    case 0x203410u: if (t != 4) prop(&s_uz, 0x0D, e); return 1;
    case 0x2648B0u: { const D2SFxEntry *o = ent(&s_uz, (int)(arg >> 16)); ex700(&s_uf, arg & 0xFFFFu, o ? o->alpha : 1.0f); return 1; }
    case 0x265680u: prop(&s_uz, arg & 0xFFFFu, ent(&s_uz, (int)(arg >> 16))); return 1;
    case 0x1FCD70u: {   /* the falls' light: 5 and 8, additive */
        float a = xf(0x1FCD98u + 1u);
        d2s_set_blend(0x302u, 1u);
        if (obj_ok(5)) d2s_draw_alpha(5, a);
        if (obj_ok(8)) d2s_draw_alpha(8, a);
        d2s_set_blend(0x302u, 0x303u);
        return 1; }
    case 0x1FCDE0u: {   /* 0xB and 0xC at 0x75D1E8, additive by 0x75FCDC / E0 */
        float a = xf(0x1FCE34u + 1u);
        d2s_w_translate(xf(0x75D1E8u), xf(0x75D1ECu), xf(0x75D1F0u));
        d2s_set_blend(0x302u, xu32(0x75FCDCu) ? 1u : 0x303u);
        if (obj_ok(0xB)) d2s_draw_alpha(0xB, a);
        d2s_set_blend(0x302u, xu32(0x75FCE0u) ? 1u : 0x303u);
        if (obj_ok(0xC)) d2s_draw_alpha(0xC, a);
        d2s_set_blend(0x302u, 0x303u);
        return 1; }
    case 0x203990u: lamps_draw(e); return 1;
    case 0x1FF950u: halves_draw(e); return 1;
    case 0x200040u: railings_draw(e); return 1;
    default: return 0;
    }
}
/* FUN_001FF610 / 0x1FF000: 20 posts, object 0xCF at 0x75D520 */
static void posts_draw(void)
{
    uint32_t g = 0x75D660u, at = xu32(g), n = xu16(g + 4u), ob = xu16(g + 6u), i;
    if (n > 64u || !obj_ok(ob)) return;
    for (i = 0; i < n; i++, at += 16u) {
        d2s_w = s_uf.stage;
        d2s_w_translate(xf(at), xf(at + 4), xf(at + 8));
        d2s_w_rot_y((uint32_t)(int32_t)xs16(at + 12));
        d2s_draw_opaque(ob);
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
static void up_fx_run(uint32_t fn, D2SFxEntry *e, uint32_t arg)
{
    unsigned i;
    for (i = 0; i < sizeof k_up_inst / sizeof k_up_inst[0]; i++)
        if (k_up_inst[i].fn == fn) { inst_draw(&s_uz, &s_uf, e, k_up_inst[i].pairs, k_up_inst[i].n, k_up_inst[i].obj, k_up_inst[i].mode); return; }
    switch (fn) {
    case 0x2029A0u: inst_draw(&s_uz, &s_uf, e, 0x75EF20u, 3, 0x96, 2); inst_draw(&s_uz, &s_uf, e, 0x75EF20u, 3, 0x97, 2); break;
    case 0x202AB0u: up_inst_tid(e, 0x75ECE0u, 0x75ECECu, 0x12); break;
    case 0x202B80u: up_inst_tid(e, 0x75ECF8u, 0x75ED04u, 0x13); break;
    case 0x202C50u: up_inst_tid(e, 0x75ED10u, 0x75ED1Cu, 0x14); break;
    case 0x2034A0u: sway_draw_entry(e); break;
    case 0x1FFD00u: sections_draw(e); break;
    case 0x200B90u: ropes_draw(e); break;
    case 0x4BA60u: break;    /* RET */
    default: {
        static uint32_t s_warned;
        if (up_fx_call2(fn, e, arg)) break;
        if (s_warned != fn) { s_warned = fn; fprintf(stderr, TAG " scenery list: callback %08X not ported\n", fn); fflush(stderr); }
        break; }
    }
}
/* DOA2U's callbacks push and pop the work matrix: the objects after one in
 * its list are drawn where those before it were */
static void up_fx_call(uint32_t fn, D2SFxEntry *e, uint32_t arg)
{
    D2SMat w = d2s_w;
    up_fx_run(fn, e, arg);
    d2s_w = w;
}

/* ── the upper: the stage event, the replay ───────────────────────────── */
/* HandleDragonHillUpperWallEvent 0x200530 (FUN_0014A380 from 0x107B60):
 * in areas 4 / 6 a rope within 0.6 of the fighter swings. */
static void up_on_event(int f, int kind, int wall2u)
{
    if (f < 0 || f > 1 || !s_up_inited) return;
    if (d2s_test()) { fprintf(stderr, TAG " event P%d kind %02X wall %d area %d\n", f + 1, kind, wall2u, d2s_area(ST)); fflush(stderr); }
    if ((kind & 0xFF) == D2S_EV_SPLAT || (kind & 0xFF) == D2S_EV_SLAM_WALL) {
        int t = up_tid(), i;
        if ((t == 4 || t == 6) && d2s_live_fight() && (i = rope_near(f, 0.6f)) >= 0) rope_swing(i, f);
    }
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
    s_umats_ok = up_mats_build();
    sections_boot();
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
    };
    unsigned i;
    s_ucounter = 0;
    s_uword = (s_uword & 0xFFBE0020u) | 0xBE0020u;
    for (i = 0; i < sizeof k_nodepth / sizeof k_nodepth[0]; i++)
        if (obj_ok(k_nodepth[i])) d2s_fx_render_flags(d2s_obj_at(k_nodepth[i]), 1, 0);
    sway_init(s_uf.k);
    lamps_reset();
    smoke_reset();
    sections_reset();
    ropes_reset();
    d2s_fx_wind_reset(0x15);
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
 * 0x2C-0x2F (the Stage Select reel: up_reel) or the fall camera 6 / 0x1B (here DOA3's transition state 6
 * while a fighter falls), else ProcessStageFx */
static void up_fades(void)
{
    int i;
    if (!s_uz.ok) return;
    /* the draw order is made by the ordinary update (ProcessStageFx) and
     * starts as zeros (BuildFadeEntryTable 0x264880), i.e. entry 0 for all.
     * DOA2U's stage has run it before a script's camera takes over; the reel
     * here is one from its first frame, so the first frame is an ordinary one */
    if (s_ufx_sorted && (fall_camera() || up_reel())) {
        for (i = 0; i < s_uz.fx.n; i++) {
            D2SFxEntry *e = &s_uz.fx.e[i];
            e->alpha += 0.1f;
            if (e->alpha > 1.0f) e->alpha = 1.0f;
            e->hidden = 0;
        }
        return;
    }
    d2s_fx_sfx_update(&s_uz.fx, d2s_camera_cut(), d2s_camera_index(), &s_uf.stage, NULL);
    s_ufx_sorted = 1;
}

/* DragonHillUpper_UpdateAndDraw 0x204AA0 */
void dh_draw(int live)
{
    static uint32_t s_last_xpr;
    uint32_t xpr = slot_xpr();
    int t, advance, rs;
    if (!xpr || !s_up_ready) return;
    frame_begin(&s_uf, live);
    d2s_fx_locators_build(d2s_fx_dat_section(0), s_uf.k);
    if (d2s_take_load(ST)) s_last_xpr = 0;   /* rollback.490: loaded again at the same address */
    rs = d2s_take_reset(ST);
    if (xpr != s_last_xpr || (rs && !d2s_replay())) { s_last_xpr = xpr; up_init(); }
    if (!d2s_fx_wind_mine(0x1D)) d2s_fx_wind_reset(0x1D);
    advance = !(d2s_replay() && s_urp_loaded == d2s_live_frames);
    d2s_camera_update();
    d2s_push_matrix();
    s_uz.fx.opaque_mode = 1;   /* 0xE56ED0 */
    d2s_w = s_uf.stage;
    t = up_tid();
    /* the updates */
    up_enables();
    if (live) d2s_fx_wind_step(0, 0);
    sway_update();
    lamps_step();
    if (live && advance) smoke_step(s_ucounter, s_uf.step);
    sections_step();
    ropes_step();
    d2s_w = s_uf.stage;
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
    lamps_draw(NULL);
    d2s_w = s_uf.stage;
    entry_obj(&s_uf, &s_uz, 22, 0xEA);
    d2s_w = s_uf.stage;
    if (obj_ok(0xE9)) d2s_draw_opaque(0xE9);
    posts_draw();
    links_draw();
    d2s_w = s_uf.stage;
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
    /* the extra effect slots: slot 1 (0x2043A0: the smoke, the break's dust
     * behind the fighter; the water's glitter 0x202340 is not ported), slot 3
     * (0x1FD000: the lights back, StageFx pass 0, the dust before the fighter) */
    lights_restore(&s_uf);
    d2s_draw_slot(1);
    smoke_draw();
    puffs_draw(1);
    d2s_w = s_uf.stage;
    d2s_draw_slot(3);
    if (s_uz.ok) d2s_fx_sfx_draw(&s_uz.fx, 0);
    puffs_draw(0);
    d2s_draw_slot(-1);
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
static int s_lfallcam;              /* E38F74: the fall camera, up to frame 100 */
static JumpSe s_ljump;
static uint32_t s_ljump_rec[1];
static unsigned s_lrp_loaded = ~0u;
static float s_glow_thr, s_glow_tf;
static unsigned s_glow_div;

/* ── the lower's scenery (2026-12-24) ─────────────────────────────────────
 * What stands in the hall and moves: the candles (0x760E70, 7 groups), the
 * wall's candle groups (0x761088 / 0x760F00, "braziers" below: a hit on
 * the wall beside one blows its candles out), the 8 chains and the two pieces hanging from them
 * (0x760558) that break as a fighter falls past, the shaft's bars that come
 * down after TransitionID 7 (0x760330), the light glows. The
 * torches' fire, its embers and the bursts are further down. */
static float lo_scale(void) { return s_lf.step > 0.0f ? s_lf.step : 0.0f; }
static int lo_count(uint32_t grp, int cap) { int n = d2s_fx_locator_count((int)grp, s_lf.k); return n < 0 ? 0 : n > cap ? cap : n; }
static void lo_se(uint32_t rec)   /* PlayStageSEAtFighter(rec, -1): between the fighters */
{
    float p[3];
    p[0] = (px(0) + px(1)) * 0.5f; p[1] = (py(0) + py(1)) * 0.5f; p[2] = (pz(0) + pz(1)) * 0.5f;
    d2s_se_trigger(rec, p);
}
static void lo_rumble(uint16_t id) { if (!d2s_replay()) { d2s_fx_rumble_start(0, id, NULL, 8, 0, 0); d2s_fx_rumble_start(1, id, NULL, 8, 0, 0); } }
static void lo_nodepth(uint32_t id) { if (obj_ok(id)) d2s_fx_render_flags(d2s_obj_at(id), 1, 0); }
static int lo_at(uint32_t loc)   /* the stage's space times the locator's matrix */
{
    D2SMat m;
    if (!loc) return 0;
    d2s_m_copy_from_guest(&m, loc);
    d2s_w = s_lf.stage; w_mul(&m);
    return 1;
}

/* candles: {u16 occluder, u16 locators, u32, u32 with the halo, u8 n (run
 * time), candles (run time)}; braziers: {u16 occluder, u16 points, u32 n,
 * records (run time)} of 2 x {u16 locators, u16 glow object, ..}, 0x1C */
#define XL_CANDLES 0x760E70u
#define NL_CANDG   7
#define NL_CAND    40
#define XL_BRAZ    0x761088u
#define XL_BRAZ_REC 0x760F00u
#define NL_BRAZ    7
#define NL_BFLAME  24
#define XL_FLAME_OBJS 0x7608B0u    /* by the flame's frame (33) */
#define XL_FLAME_OUT  0x7608F4u    /* 8 more that go without depth */
typedef struct { Lamp l; int st, wait, fr; } BFlame;
static Lamp s_cand[NL_CANDG][NL_CAND];
static int s_cand_n[NL_CANDG];
static BFlame s_bfl[NL_BRAZ][2][NL_BFLAME];
static int s_bfl_n[NL_BRAZ][2], s_braz_out[NL_BRAZ], s_braz_t[NL_BRAZ], s_braz_occ[NL_BRAZ], s_braz_pt[NL_BRAZ][2];

static void candles_reset(void)   /* FUN_002084A0, FUN_0020BB10 (0x208860 x 7) */
{
    static const uint16_t k_nd[] = { 0x01, 0x7F, 0x80, 0x81, 0xC8 };
    int g, h, i, k = 0;
    memset(s_bfl_n, 0, sizeof s_bfl_n); memset(s_braz_out, 0, sizeof s_braz_out); memset(s_braz_t, 0, sizeof s_braz_t);
    for (g = 0; g < NL_CANDG; g++) {
        s_cand_n[g] = lo_count(xu16(XL_CANDLES + (uint32_t)g * 20u + 2u), NL_CAND);
        for (i = 0; i < NL_CAND; i++) lamp_reset(&s_cand[g][i]);
    }
    for (g = 0; g < 4; g++) {
        uint32_t r = XL_BRAZ + (uint32_t)g * 12u, n = xu32(r + 4);
        for (i = 0; i < (int)n && k < NL_BRAZ; i++, k++) {
            s_braz_occ[k] = xu16(r); s_braz_pt[k][0] = xu16(r + 2); s_braz_pt[k][1] = i;
            for (h = 0; h < 2; h++) {
                uint32_t rec = XL_BRAZ_REC + (uint32_t)(k * 2 + h) * 0x1Cu, ob = xu16(rec + 2);
                int j;
                s_bfl_n[k][h] = lo_count(xu16(rec), NL_BFLAME);
                for (j = 0; j < NL_BFLAME; j++) { BFlame *b = &s_bfl[k][h][j]; lamp_reset(&b->l); b->st = 0; b->wait = -1; b->fr = 0; }
                if (ob != 0xFFFFu) lo_nodepth(ob);
            }
        }
    }
    for (; k < NL_BRAZ; k++) s_braz_occ[k] = -1;
    for (i = 0; i < 33; i++) lo_nodepth(xu16(XL_FLAME_OBJS + (uint32_t)i * 2u));
    for (i = 0; i < 8; i++) lo_nodepth(xu16(XL_FLAME_OUT + (uint32_t)i * 2u));
    for (i = 0; i < (int)(sizeof k_nd / sizeof k_nd[0]); i++) lo_nodepth(k_nd[i]);
}
static void brazier_flare(int k)   /* FUN_00206940 */
{
    int j;
    if (s_bfl_n[k][0] == 0 && s_bfl_n[k][1] == 0) return;
    if (!s_braz_out[k]) {
        s_braz_t[k] = 40;
        for (j = 0; j < s_bfl_n[k][0]; j++) { s_bfl[k][0][j].st = 1; s_bfl[k][0][j].wait = irnd() % 21; }
        s_braz_out[k] = 1;
    }
    for (j = 0; j < s_bfl_n[k][1]; j++) { s_bfl[k][1][j].wait = irnd() % 21; s_bfl[k][1][j].fr = irnd() & 15; }
    if (d2s_test()) { fprintf(stderr, TAG2 " brazier %d blown\n", k); fflush(stderr); }
}
static void brazier_near(int f)   /* FlareDragonHillBrazierNearHit 0x208980 */
{
    float p[3];
    int k;
    d2s_bone_pos(f, 0, p);
    for (k = 0; k < NL_BRAZ; k++) {
        uint32_t c = s_braz_occ[k] < 0 ? 0 : d2s_fx_locator(s_braz_pt[k][0], s_braz_pt[k][1], s_lf.k);
        float dx, dz;
        if (!c) continue;
        dx = p[0] - MEMF(c); dz = p[2] - MEMF(c + 8u);
        if (dx * dx + dz * dz < 1.44f) brazier_flare(k);
    }
}
static void candles_step(void)   /* FUN_002085F0, ProcessDragonHillBraziers 0x208A20 */
{
    int g, h, i, n = (int)(lo_scale() + 0.701f);
    for (g = 0; g < NL_CANDG; g++) for (i = 0; i < s_cand_n[g]; i++) lamp_tick(&s_cand[g][i]);
    for (g = 0; g < NL_BRAZ; g++) {
        for (h = 0; h < 2; h++)
            for (i = 0; i < s_bfl_n[g][h]; i++) {
                BFlame *b = &s_bfl[g][h][i];
                if (b->st == 0 || (b->st == 1 && b->wait != 0)) lamp_tick(&b->l);
                if (b->wait > 0 && (b->wait -= n) < 0) b->wait = 0;
                if (b->wait != 0) continue;
                b->fr += n;
                if (b->st == 0) { if (b->fr > 32) { b->wait = -1; b->fr = 0; } }
                else if (b->st < 3) { if (b->fr > 7) { b->st++; b->fr = 0; } }
                else b->fr = 0;
            }
        if ((s_braz_t[g] -= n) < 0) s_braz_t[g] = 0;
    }
}
static void candles_draw(const D2SFxEntry *e)   /* FUN_00206720: the candles (object 0) */
{
    uint16_t occ = e ? e->occ : 0xFFFFu;
    int g, i;
    if (s_lfallcam || (e && !(e->alpha > 0.0f))) return;
    for (g = 0; g < NL_CANDG; g++) {
        uint32_t r = XL_CANDLES + (uint32_t)g * 20u;
        if (xu16(r) != occ) continue;
        for (i = 0; i < s_cand_n[g]; i++)
            if (lo_at(d2s_fx_locator(xu16(r + 2), i, s_lf.k))) { if (!e || e->alpha >= 1.0f) d2s_draw_opaque(0); else d2s_draw_alpha(0, e->alpha); }
    }
}
static void braziers_draw(const D2SFxEntry *e)   /* FUN_00208FA0: each one's glow, then its candles */
{
    int k, h, i;
    if (!e || !(e->alpha > 0.0f)) return;
    d2s_set_blend(0x302u, 1u);
    for (k = 0; k < NL_BRAZ; k++)
        for (h = 0; h < 2 && s_braz_occ[k] == e->occ; h++) {
            uint32_t ob = xu16(XL_BRAZ_REC + (uint32_t)(k * 2 + h) * 0x1Cu + 2u);
            if (ob == 0xFFFFu) continue;
            d2s_w = s_lf.stage;
            ex700(&s_lf, ob, e->alpha * (h == 0 && s_braz_out[k] ? (float)s_braz_t[k] / 40.0f : 1.0f));
        }
    d2s_set_blend(0x302u, 0x303u);
    for (k = 0; k < NL_BRAZ; k++)
        for (h = 0; h < 2 && s_braz_occ[k] == e->occ; h++)
            for (i = 0; i < s_bfl_n[k][h]; i++)
                if (lo_at(d2s_fx_locator(xu16(XL_BRAZ_REC + (uint32_t)(k * 2 + h) * 0x1Cu), i, s_lf.k))) { if (e->alpha >= 1.0f) d2s_draw_opaque(0); else d2s_draw_alpha(0, e->alpha); }
}
static void lo_sprite(uint32_t loc, float up, float s, uint32_t id, float a)   /* at the locator, facing the eye's yaw */
{
    d2s_w = s_lf.stage;
    d2s_w_translate(MEMF(loc + 0x30u), MEMF(loc + 0x34u) + up, MEMF(loc + 0x38u));
    d2s_w_rot_y(d2s_yaw);
    if (s != 1.0f) d2s_w_scale3(s, s, 1.0f);
    late_put(&s_lf, id, a);
}
/* FUN_0020BAA0 / 0x208630, FUN_0020BC10 / 0x209180: the flames, additive;
 * faded = 0 those of the entries at alpha 1 (extra slot 1), 1 the others (3) */
static void flames_draw(int faded)
{
    int g, h, i;
    d2s_set_blend(0x302u, 1u);
    for (g = 0; g < NL_CANDG && !s_lfallcam; g++) {
        uint32_t r = XL_CANDLES + (uint32_t)g * 20u;
        const D2SFxEntry *e = xu16(r) == 0xFFFFu ? &s_lz.dummy : ent(&s_lz, xu16(r));
        if (!e || (e->alpha < 1.0f) != faded || !(e->alpha > 0.0f)) continue;
        for (i = 0; i < s_cand_n[g]; i++) {
            uint32_t a = d2s_fx_locator(xu16(r + 2), i, s_lf.k);
            float v = s_cand[g][i].v, big = clampf(v * 0.1f + 0.5f, 0.0f, 1.0f);
            if (!a) continue;
            lo_sprite(a, 0.0f, v * 0.05f + 0.5f, 1, e->alpha);
            if (xu32(r + 8)) lo_sprite(a, 0.03f, big, 0x81, e->alpha * big);
        }
    }
    for (g = 0; g < NL_BRAZ; g++) {
        const D2SFxEntry *e = s_braz_occ[g] < 0 ? NULL : ent(&s_lz, s_braz_occ[g]);
        if (!e || (e->alpha < 1.0f) != faded || !(e->alpha > 0.0f)) continue;
        for (h = 0; h < 2; h++)
            for (i = 0; i < s_bfl_n[g][h]; i++) {
                const BFlame *b = &s_bfl[g][h][i];
                uint32_t a = d2s_fx_locator(xu16(XL_BRAZ_REC + (uint32_t)(g * 2 + h) * 0x1Cu), i, s_lf.k), j;
                float big = clampf(b->l.v * 0.1f + 0.5f, 0.0f, 1.0f);
                if (!a || b->st == 3) continue;
                if (b->st == 2) { lo_sprite(a, 0.0f, 1.0f, 0xC8, e->alpha); continue; }   /* its last wisp (DOA2U also steps its texture, 0x760904) */
                lo_sprite(a, 0.0f, b->l.v * 0.05f + 0.5f, xu16(XL_FLAME_OBJS + (uint32_t)(b->fr < 33 ? b->fr : 32) * 2u), e->alpha * big);
                for (j = 0x7F; j <= 0x81; j++) lo_sprite(a, 0.03f, big, j, e->alpha * big);
            }
    }
    d2s_set_blend(0x302u, 0x303u);
}
static void lo_glow(uint32_t id, const D2SFxEntry *e, int i)   /* FUN_0020AEE0 / 0x20AF60: additive, by candle i's flicker */
{
    int g;
    for (g = 0; g < NL_CANDG && i >= s_cand_n[g]; g++) i -= s_cand_n[g];
    if (!e || !obj_ok(id) || g == NL_CANDG) return;
    d2s_set_blend(0x302u, 1u);
    d2s_fx_draw_prop(&s_lz.fx, id, e, (s_cand[g][i].v * 0.1f + 0.5f) * e->alpha);
    d2s_set_blend(0x302u, 0x303u);
}

/* the 8 chains (0x67: a pair of ends each; 4 to a hanging piece, the second
 * piece 12 above), object 0xC6 as the upper's ropes */
#define NL_CHAIN 8
#define XL_CHAIN_K 0x7607F8u       /* as XU_ROPE_K */
#define NL_CLINK 80
static Rope s_chain[NL_CHAIN];
static Link s_clink[NL_CLINK];
/* the hanging pieces 0x760558: {u16 locators, u16 object, u32 shrinks, n,
 * matrices (run time)}: 2 of each */
#define XL_HANG 0x760558u
#define NL_HANGG 8
#define NL_HANGN 16
#define SE_HANG_LAND 0xC9u
typedef struct { float p[3], v[3], g, sc; int rx, ry, vx, vy, hits, life; } HPiece;
static HPiece s_hang[NL_HANGG][2][NL_HANGN];
static int s_hang_broken[2], s_hang_landed;
static void chain_reset(int i)   /* FUN_00207C70 */
{
    Rope *r = &s_chain[i];
    uint32_t a = d2s_fx_locator(0x67, (i % 4) * 2, s_lf.k), b = d2s_fx_locator(0x67, (i % 4) * 2 + 1, s_lf.k);
    int j;
    memset(r, 0, sizeof *r);
    if (!a || !b || d2s_fx_locator_count(0x67, s_lf.k) < 8) { r->broken = 1; return; }
    for (j = 0; j < 3; j++) { r->a[j] = MEMF(a + 0x30u + (uint32_t)j * 4u); r->b[j] = MEMF(b + 0x30u + (uint32_t)j * 4u); }
    r->a[1] += (float)(i / 4) * 12.0f; r->b[1] += (float)(i / 4) * 12.0f;
    r->n = 16; r->sag = 0.4f;
}
static void hang_reset(int w)   /* FUN_0020B4E0 */
{
    int g, i;
    s_hang_broken[w] = 0;
    for (g = 0; g < NL_HANGG; g++)
        for (i = 0; i < NL_HANGN; i++) { HPiece *h = &s_hang[g][w][i]; memset(h, 0, sizeof *h); h->sc = 1.0f; }
    for (i = 0; i < 4; i++) chain_reset(w * 4 + i);
}
static void hangs_reset(void)
{
    int i;
    s_hang_landed = 0;
    hang_reset(0); hang_reset(1);
    for (i = 0; i < NL_CLINK; i++) s_clink[i].life = -1;
}
static void embers_burst(int w);
static void embers_drop(int w);
static void splash_put(const float *at);
static int s_hang_t[2];             /* 0x760DC0 / 0x760E20: a broken one's fire goes out in 20 */
static void hang_gone(int w)   /* FUN_00207AF0: broken, nothing left of it */
{
    int g, i;
    s_hang_broken[w] = 1;
    for (g = 0; g < NL_HANGG; g++) for (i = 0; i < NL_HANGN; i++) s_hang[g][w][i].life = -1;
    for (i = 0; i < 4; i++) s_chain[w * 4 + i].broken = 1;
    s_hang_t[w] = 0;
    embers_drop(w);
}
static float rnd1(void) { return (float)irnd() / 32768.0f; }
static void hang_break(int w)   /* FUN_0020C5D0; the chains' links FUN_00206120 */
{
    int g, i, k, j;
    s_hang_broken[w] = 1;
    for (g = 0; g < NL_HANGG; g++)
        for (i = 0; i < NL_HANGN; i++) {
            HPiece *h = &s_hang[g][w][i];
            h->v[0] = (rnd1() - 0.5f) * 0.06f; h->v[1] = 0.0f; h->v[2] = (rnd1() - 0.5f) * 0.06f;
            h->g = -0.00375f;
            h->vx = 700 + irnd() % 700; h->vy = 700 + irnd() % 700;
            h->life = 80 + irnd() % 30;
        }
    for (i = 0; i < 4; i++) {
        Rope *r = &s_chain[w * 4 + i];
        float q[4][3], a[3], b[3];
        if (r->broken) continue;
        r->broken = 1;
        rope_points(r, 0.0f, q);
        memcpy(a, q[0], sizeof a);
        for (k = 1; k <= 10; k++) {   /* 10 links a chain */
            Link *l = &s_clink[(w * 4 + i) * 10 + k - 1];
            if (k < 10) rope_cubic(q, (float)k / 10.0f, b); else memcpy(b, q[3], sizeof b);
            for (j = 0; j < 3; j++) { l->p[j] = (a[j] + b[j]) * 0.5f; l->r[j] = (int16_t)irnd(); l->vr[j] = (int16_t)(irnd() % 0x1555 - 0xAAA); }
            l->hits = 0; l->life = (int16_t)(irnd() % 0x15 + 0x28);
            l->v[0] = (rnd1() - 0.5f) * 0.1f; l->v[2] = (rnd1() - 0.5f) * 0.1f; l->v[1] = rnd1() * 0.075f;
            memcpy(a, b, sizeof a);
        }
    }
    s_hang_t[w] = 20;
    embers_burst(w);
    lo_rumble(0x887);
    lo_se(xu32(0x760DB0u + (uint32_t)w * 0x60u));
    if (d2s_test()) { fprintf(stderr, TAG2 " hanging piece %d broken\n", w); fflush(stderr); }
}
static void hangs_step(void)   /* ProcessDragonHillHangingPieces 0x20C820, FUN_00205DB0, FUN_002063E0 */
{
    float s = lo_scale(), low = 10000.0f, keep = xf(XL_CHAIN_K + 4), back = xf(XL_CHAIN_K + 8), cpl = xf(XL_CHAIN_K + 12), wk = xf(XL_CHAIN_K + 16), wind[3];
    uint32_t at = d2s_fx_locator(0x68, 0, s_lf.k);
    int w, g, i, j;
    for (i = 0; i < 2; i++) if (py(i) > 20.0f && py(i) < low) low = py(i);
    for (w = 0; w < 2 && at; w++) if (!s_hang_broken[w] && low <= MEMF(at + 0x34u) + (float)w * 12.0f) hang_break(w);
    for (g = 0; g < NL_HANGG; g++) {
        uint32_t r = XL_HANG + (uint32_t)g * 16u;
        for (w = 0; w < 2; w++)
            for (i = 0; i < NL_HANGN && s_hang_broken[w]; i++) {
                HPiece *h = &s_hang[g][w][i];
                uint32_t l;
                if (h->life < 0 || !(l = d2s_fx_locator(xu16(r), i < lo_count(xu16(r), NL_HANGN) ? i : 0, s_lf.k))) continue;
                for (j = 0; j < 3; j++) h->p[j] += h->v[j] * s;
                h->v[1] += h->g * s;
                h->rx += (int)((float)h->vx * s); h->ry += (int)((float)h->vy * s);
                if ((h->sc -= 0.02f) < 0.7f) h->sc = 0.7f;
                if (h->v[1] < 0.0f && MEMF(l + 0x34u) + (float)w * 12.0f + h->p[1] < 0.7f) {
                    if (!s_hang_landed) { s_hang_landed = 1; lo_se(SE_HANG_LAND); }
                    h->hits++;
                    h->v[1] *= -0.24f; h->v[0] *= 0.24f; h->v[2] *= 0.24f;
                    h->vx = (int)((float)h->vx * -0.67f); h->vy = (int)((float)h->vy * -0.67f);
                }
                if (h->hits || (i & 1)) h->life -= (int)(s + 0.701f);
            }
    }
    d2s_fx_wind_at(wind, 0, NULL);
    for (i = 0; i < NL_CHAIN; i++) {
        Rope *r = &s_chain[i];
        float n[3], k;
        if (r->broken || !(s > 0.0f)) continue;
        for (j = 0; j < 3; j++) n[j] = r->a[j] - r->b[j];
        vnorm(n);
        k = n[2] * wind[0] - n[0] * wind[2];   /* DOA2U: (z, y, -x) . wind, y as below */
        k += n[1] * wind[1];
        r->v0 = (r->s1 - r->s0) * cpl + r->s0 * back + r->v0 * keep;
        r->v1 = (r->s0 - r->s1) * cpl + r->s1 * back + r->v1 * keep;
        r->v0 += rnd1() * wk * k; r->v1 += rnd1() * wk * k;
        r->s0 += r->v0 * s; r->s1 += r->v1 * s;
    }
    for (i = 0; i < NL_CLINK; i++) {
        Link *l = &s_clink[i];
        if (l->life < 0) continue;
        for (j = 0; j < 3; j++) { l->p[j] += l->v[j] * s; l->r[j] = (int16_t)(l->r[j] + (int16_t)(int)((float)l->vr[j] * s)); }
        if (l->p[1] <= 0.7f) {
            if (l->v[1] < 0.0f) {
                l->hits++;
                l->p[1] = 0.7f; l->v[1] *= -0.01f;
                l->r[2] = 0; l->vr[2] = 0; l->vr[0] = 0x4000;
                if (l->v[1] < 0.0001f) { l->v[0] = l->v[1] = l->v[2] = 0.0f; l->vr[0] = l->vr[1] = 0; }
            }
        } else l->v[1] -= s * 0.00375f;
        if (l->hits || !(i & 1)) l->life--;
    }
}
static void hangs_draw(void)   /* FUN_00205C50, FUN_00207D40, FUN_00206540 */
{
    int g, w, i, k;
    for (g = 0; g < NL_HANGG; g++) {
        uint32_t r = XL_HANG + (uint32_t)g * 16u, ob = xu16(r + 2), l;
        int n = lo_count(xu16(r), NL_HANGN);
        for (w = 0; w < 2; w++)
            for (i = 0; i < n; i++) {
                const HPiece *h = &s_hang[g][w][i];
                D2SMat m;
                if (h->life < 0 || !(l = d2s_fx_locator(xu16(r), i, s_lf.k))) continue;
                d2s_m_copy_from_guest(&m, l);
                d2s_w = s_lf.stage;
                d2s_w_translate(h->p[0], h->p[1] + (float)w * 12.0f, h->p[2]);
                w_mul(&m);
                if (s_hang_broken[w]) {
                    d2s_w_rot_y((uint32_t)h->rx); d2s_w_rot_z((uint32_t)h->ry);
                    if (xu32(r + 4)) d2s_w_scale3(h->sc, h->sc, h->sc);
                }
                late_put(&s_lf, ob, s_hang_broken[w] && h->life <= 20 ? (float)h->life / 20.0f : 1.0f);
            }
    }
    for (i = 0; i < NL_CHAIN; i++) {
        const Rope *r = &s_chain[i];
        float q[4][3], a[3], b[3];
        if (r->broken) continue;
        rope_points(r, 0.0f, q);
        memcpy(a, q[0], sizeof a);
        for (k = 1; k <= r->n; k++) {
            if (k < r->n) rope_cubic(q, (float)k / (float)r->n, b); else memcpy(b, q[3], sizeof b);
            rope_link(&s_lf, &s_lz, 0xC6, a, b, k - 1, NULL);
            memcpy(a, b, sizeof a);
        }
    }
    for (i = 0; i < NL_CLINK; i++) {
        const Link *l = &s_clink[i];
        if (l->life < 0) continue;
        d2s_w = s_lf.stage;
        d2s_w_translate(l->p[0], l->p[1], l->p[2]);
        d2s_w_rot_z((uint32_t)(int32_t)l->r[2]); d2s_w_rot_y((uint32_t)(int32_t)l->r[1]); d2s_w_rot_x((uint32_t)(int32_t)l->r[0]);
        late_put(&s_lf, 0xC6, l->life > 20 ? 1.0f : (float)l->life / 20.0f);
    }
}

/* the shaft's bars after TransitionID 7: 44 groups {u16 locators, u16
 * object, n, first}; they come down once a fighter is below 50.5
 * (ProcessDragonHillLowerArrival 0x20AFD0, 0x2072D0). Each one's first
 * bounce raises the splash 0x2075F0. */
#define XL_BARS 0x760330u
#define NL_BARG 44
#define NL_BARS 160
#define SE_BARS 0xCAu
#define SE_BARS_SPLASH 200u
typedef struct { float p[3], v[3]; int rx, ry, vx, vy, hits, life; } Bar;
static Bar s_bar[NL_BARS];
static int s_nbar, s_bars_down;
static void bars_reset(void)   /* FUN_00207220 */
{
    int g, i;
    s_bars_down = 0; s_nbar = 0;
    memset(s_bar, 0, sizeof s_bar);
    for (g = 0; g < NL_BARG; g++) s_nbar += lo_count(xu16(XL_BARS + (uint32_t)g * 12u), NL_BARS);
    if (s_nbar > NL_BARS) s_nbar = NL_BARS;
    for (i = 0; i < s_nbar; i++) s_bar[i].life = 10;
}
static void bars_step(void)
{
    float s = lo_scale();
    int i, j;
    if (!s_lt7) return;
    if (!s_bars_down) {
        if (d2s_replay() || (py(0) >= 50.5f && py(1) >= 50.5f)) return;
        s_bars_down = 1;
        for (i = 0; i < s_nbar; i++) {
            Bar *b = &s_bar[i];
            b->v[0] = (rnd1() - 0.5f) * 0.06f; b->v[1] = -(rnd1() * 0.08f + 0.14f); b->v[2] = (rnd1() - 0.5f) * 0.06f;
            b->vx = (irnd() % 1500) * 2 - 1500; b->vy = (irnd() % 1200) * 2 - 1200;
            b->life = 70 + irnd() % 50;
        }
        lo_rumble(0x886);
        lo_se(SE_BARS);
        if (d2s_test()) { fprintf(stderr, TAG2 " the shaft's %d bars fall\n", s_nbar); fflush(stderr); }
        return;
    }
    for (i = 0; i < s_nbar; i++) {
        Bar *b = &s_bar[i];
        if (b->life < 0) continue;
        for (j = 0; j < 3; j++) b->p[j] += b->v[j] * s;
        b->rx += (int)((float)b->vx * s); b->ry += (int)((float)b->vy * s);
        b->v[1] -= 0.00375f * s;
        if (b->v[1] < 0.0f && b->p[1] < -48.8f) {
            if (!s_hang_landed) { s_hang_landed = 1; lo_se(SE_BARS_SPLASH); }
            b->v[1] *= -0.21f; b->v[0] *= 0.21f; b->v[2] *= 0.21f;
            if (!b->hits) { float at[3]; at[0] = b->p[0]; at[1] = b->p[1] + 49.8f; at[2] = b->p[2]; splash_put(at); }
            b->hits++;
        }
        if ((i & 3) || b->hits) b->life--;
    }
}
static void bars_draw(void)   /* FUN_002074E0 */
{
    int g, i, at = 0;
    if (!s_lt7) return;
    for (g = 0; g < NL_BARG; g++) {
        uint32_t r = XL_BARS + (uint32_t)g * 12u, ob = xu16(r + 2);
        int n = lo_count(xu16(r), NL_BARS);
        for (i = 0; i < n && at < s_nbar; i++, at++) {
            const Bar *b = &s_bar[at];
            uint32_t l = d2s_fx_locator(xu16(r), i, s_lf.k);
            D2SMat m;
            if (b->life < 0 || !l) continue;
            d2s_m_copy_from_guest(&m, l);
            d2s_w = s_lf.stage;
            d2s_w_translate(b->p[0], b->p[1], b->p[2]);
            w_mul(&m);
            d2s_w_rot_y((uint32_t)b->rx); d2s_w_rot_x((uint32_t)b->ry);
            ex700(&s_lf, ob, b->life < 10 ? (float)b->life * 0.1f : 1.0f);
        }
    }
}

/* the two shafts of light (entries 12 / 13, object 0xDD at 0x5E): each
 * fades by its cylinder (Init 0x20D01E-0x20D0C0) */
static D2SFxCyl s_beam[2];
static void beams_reset(void)
{
    int i;
    for (i = 0; i < 2; i++) {
        uint32_t l = d2s_fx_locator(0x5E, i, s_lf.k);
        D2SFxEntry *e = s_lz.ok && 12 + i < s_lz.fx.n ? &s_lz.fx.e[12 + i] : NULL;
        memset(&s_beam[i], 0, sizeof s_beam[i]);
        if (!l || !e) continue;
        s_beam[i].x = e->px = MEMF(l + 0x30u); s_beam[i].y0 = MEMF(l + 0x34u); s_beam[i].z = e->pz = MEMF(l + 0x38u);
        s_beam[i].y1 = 10.0f; s_beam[i].r = e->radius = 0.5f; s_beam[i].a = 1.0f;
        d2s_fx_sfx_bind_cylinder(&s_lz.fx, 12 + i, &s_beam[i]);
    }
}

/* ── the lower's fire (2026-12-24) ────────────────────────────────────────
 * The 4 torches' fires (*0x760554: {u16 occluder, u16 entry, u16 frame, u8
 * broken, u8 slot, f32 distance, u32 matrix}: 2 on the standing baskets,
 * locators 0x23, 2 on the hanging pieces, locator 0x68 and 12 above), a
 * 42-frame flame each (0x20B2A0) with a glow (0x20AC00), their embers (a
 * pool of 0x800: 0x20B6B0, 0x20B890, 0x2080C0), the burst of a hit on the
 * back wall by a standing torch (0x20BCA0: a flash 0x2094C0, sparks
 * 0x2099A0, smoke 0x209F20) and the splash of the shaft's bars (0x2075F0).
 * GetGameSpeedScale is 1 in a fight at DOA2U's 60 frames. */
#define XL_FIRES       0x760554u   /* -> the 4 records */
#define XL_FIRE_OBJS   0x760280u   /* u16[42]: the standing ones, additive */
#define XL_FIRE_OBJS2  0x7602D8u   /* u16[42]: the hanging ones */
#define FIRE_FRAMES    42
#define XL_EMBER_RGB   0x760810u   /* 32 colours */
#define XL_EMBER_PTS   0x760890u   /* {size, a, b, c, max, min} */
#define EMBER_TEX      81u         /* 0xEAAE64 - 0xEAAD20 */
#define XL_SPARK_PTS   0x760930u
#define SPARK_TEX      50u         /* 0xEAADE8 */
#define XL_BURST_AT    0x7610B8u   /* 2 x {x, y, z, timer} */
#define XL_FLASH_OBJ   0x76092Cu
#define XL_SMOKE_OBJ   0x76094Cu
#define XL_SPLASH_OBJS 0x760540u   /* u16[9]: effect objects */
#define N_EMBER 0x800
#define N_FLASH 70
#define N_SPARK 300
#define N_SMOKE 50
#define N_SPLASH 50
typedef struct { uint16_t occ, ent; int frame, slot; float p[3]; } Fire;
typedef struct { float p[3], v[3], a[3]; int16_t life, start; uint8_t alpha, mode, col, own; } Ember;
typedef struct { float p[3], v[3], drag, a, s, amax, d; int16_t life, rot, vrot; uint8_t slot; } Sheet;
typedef struct { float p[3], v[3], drag; int16_t life; uint8_t col; } Spark;
static Fire s_fire[4];
static int s_nfire;                 /* 0: the tables or the locators are missing */
static uint16_t s_fire_ob[2][FIRE_FRAMES];
static Ember s_ember[N_EMBER];
static Sheet s_flash[N_FLASH], s_smoke2[N_SMOKE];
static Spark s_spark[N_SPARK];
static Puff s_splash[N_SPLASH];
static int s_burst_t[2], s_smoke2_f, s_smoke2_ent;
static uint32_t s_lo_pts_buf;       /* N_EMBER x 16 */
static uint32_t s_ember_rgb[32];
static int lo_whole(void) { return (int)(lo_scale() + 0.701f); }

static void ember_acc(Ember *e)   /* FUN_00208290 */
{
    int k;
    for (k = 0; k < 3; k += 2) {
        float a = (rnd1() - 0.5f) * 0.01f;
        if (fabsf(a + e->v[k]) > 0.015f && a * e->v[k] > 0.0f) a = -a;
        e->a[k] = a;
    }
}
static Ember *ember_emit(const float *at, int mode, int own)   /* FUN_0020B6B0 */
{
    Ember *e = NULL;
    int i;
    for (i = 0; i < N_EMBER; i++) if (s_ember[i].life < 1) { e = &s_ember[i]; break; }
    if (!e) for (e = s_ember, i = 1; i < N_EMBER; i++) if (s_ember[i].life < e->life) e = &s_ember[i];
    e->own = (uint8_t)own; e->mode = (uint8_t)mode;
    e->col = (uint8_t)(irnd() & 31);
    e->alpha = 255;
    e->start = (int16_t)(irnd() % 91);
    e->life = (int16_t)(e->start + irnd() % 16);
    e->p[0] = at[0] + (rnd1() - 0.5f) * 0.6f; e->p[1] = at[1] + 1.0f; e->p[2] = at[2] + (rnd1() - 0.5f) * 0.6f;
    e->v[0] = e->v[2] = 0.0f; e->v[1] = 0.02f;
    e->a[0] = e->a[1] = e->a[2] = 0.0f;
    ember_acc(e);
    return e;
}
static void embers_burst(int w)   /* FUN_0020C250: hanging piece w breaks */
{
    int i;
    if (!s_nfire) return;
    for (i = 0; i < 500; i++) {
        const float *at = s_fire[2 + w].p;
        Ember *e = ember_emit(at, 1, w + 2);
        float r = rnd1() - 0.5f + 0.7f;
        int a = (int)((float)(irnd() % 0x168) * 182.04445f);
        e->p[2] += d2s_fx_cos16(a) * r; e->p[0] += fsin(a) * r;
        e->v[0] = (e->p[0] - at[0]) * 0.03f; e->v[1] = 0.0f; e->v[2] = (e->p[2] - at[2]) * 0.03f;
        e->a[1] = -0.005f;
        e->life = e->start = (int16_t)(20 + irnd() % 20);
        ember_acc(e);
    }
    for (i = 0; i < N_EMBER; i++) { Ember *e = &s_ember[i]; if (e->mode == 0 && e->own == w + 2 && e->life > 30) e->life = 30; }
}
static void embers_drop(int w)   /* of hanging piece w (FUN_00207AF0) */
{
    int i;
    for (i = 0; i < N_EMBER; i++) if (s_ember[i].own == w + 2) s_ember[i].life = -1;
}
static void fires_reset(void)   /* FUN_002079F0, FUN_0020CD20 */
{
    uint32_t r = xu32(XL_FIRES), at = d2s_fx_locator(0x68, 0, s_lf.k);
    int i, j, n = lo_count(0x23, 4);
    memset(s_fire, 0, sizeof s_fire);
    memset(s_ember, 0, sizeof s_ember); memset(s_flash, 0, sizeof s_flash); memset(s_smoke2, 0, sizeof s_smoke2);
    memset(s_spark, 0, sizeof s_spark); memset(s_splash, 0, sizeof s_splash);
    for (i = 0; i < N_EMBER; i++) s_ember[i].life = -1;
    for (i = 0; i < N_FLASH; i++) s_flash[i].life = -1;
    for (i = 0; i < N_SMOKE; i++) s_smoke2[i].life = -1;
    for (i = 0; i < N_SPLASH; i++) s_splash[i].life = -1;
    s_burst_t[0] = s_burst_t[1] = 0; s_hang_t[0] = s_hang_t[1] = 0; s_smoke2_f = 0; s_smoke2_ent = 12;
    s_nfire = 0;
    if (!at || n != 2 || !doa2u_xbe_at(r, 64) || !doa2u_xbe_read(XL_FIRE_OBJS, s_fire_ob[0], sizeof s_fire_ob[0]) ||
        !doa2u_xbe_read(XL_FIRE_OBJS2, s_fire_ob[1], sizeof s_fire_ob[1]) || !doa2u_xbe_read(XL_EMBER_RGB, s_ember_rgb, sizeof s_ember_rgb)) {
        fprintf(stderr, TAG2 " its fires' data is missing (%d standing ones)\n", n); fflush(stderr);
        return;
    }
    for (j = 0; j < 2; j++) for (i = 0; i < FIRE_FRAMES; i++) lo_nodepth(s_fire_ob[j][i]);
    lo_nodepth(xu16(XL_FLASH_OBJ)); lo_nodepth(xu16(XL_SMOKE_OBJ));
    for (i = 0; i < 4; i++) {
        uint32_t l = i < n ? d2s_fx_locator(0x23, i, s_lf.k) : at;
        s_fire[i].occ = xu16(r + (uint32_t)i * 16u); s_fire[i].ent = xu16(r + (uint32_t)i * 16u + 2u);
        s_fire[i].frame = i * 5 % FIRE_FRAMES;
        for (j = 0; j < 3; j++) s_fire[i].p[j] = MEMF(l + 0x30u + (uint32_t)j * 4u);
        if (i >= n) s_fire[i].p[1] += (float)(i - n) * 12.0f;
    }
    s_nfire = 4;
    if (!s_lo_pts_buf) s_lo_pts_buf = xbox_HeapAllocHigh(N_EMBER * 16u, 16u);
    for (i = 0; i < 2; i++)
        for (j = 0; j < 300; j++) {
            const float *q = s_fire[2 + i].p;
            float p[3];
            p[0] = (rnd1() - 0.5f) * 1.2f + q[0]; p[1] = rnd1() * 1.5f + q[1]; p[2] = (rnd1() - 0.5f) * 1.2f + q[2];
            ember_emit(p, 0, i + 2);
        }
    for (i = 0; i < N_EMBER; i++) if (s_ember[i].life >= 0) s_ember[i].life = (int16_t)(s_ember[i].start - lo_whole());
}
static const D2SFxEntry *fire_ent(int i) { return s_fire[i].occ == 0xFFFFu ? &s_lz.dummy : ent(&s_lz, s_fire[i].ent); }
static float eye_d2(float x, float z) { float dx = x - d2s_eye[0], dz = z - d2s_eye[2]; return dx * dx + dz * dz; }

static void sheet_step(Sheet *h, float near2)   /* a sheet of 0x209750 / 0x20A410 */
{
    float s = lo_scale();
    int j;
    if (h->life < 0) return;
    for (j = 0; j < 3; j++) { h->p[j] += h->v[j] * s; h->v[j] -= h->v[j] * h->drag; }
    if (near2 > 0.0f ? eye_d2(h->p[0], h->p[2]) <= near2 : h->d <= 9.0f) { h->a -= 0.2f; h->life = 14; }   /* close to the eye: gone at once */
    h->rot = (int16_t)(h->rot + (int16_t)(int)((float)h->vrot * s));
    h->s += s * 0.008f;
    if (h->life < 15) { if ((h->a -= s * 0.04f) <= 0.0f) { h->a = 0.0f; h->life = -1; } }
    else { h->a += s * 0.08f; h->life = (int16_t)(h->life - lo_whole()); }
    h->a = clampf(h->a, 0.0f, h->amax);
}
static void fires_step(void)
{
    float s = lo_scale(), d, near_;
    int i, j, n = lo_whole(), nb = (int)(s + 0.5f);
    if (!s_nfire) return;
    /* the fires (0x20C4A0) and which slot draws each (0x20D150) */
    d = eye_d2((px(0) + px(1)) * 0.5f, (pz(0) + pz(1)) * 0.5f);
    for (i = 0; i < 4; i++) {
        Fire *f = &s_fire[i];
        const D2SFxEntry *e = fire_ent(i);
        f->slot = i < 2 && d <= eye_d2(f->p[0], f->p[2]);
        if (!(i >= 2 && s_hang_broken[i - 2]) && !(e && f->occ != 0xFFFFu && e->hidden))
            for (j = 0; j < (i < 2 ? 1 : 8); j++) ember_emit(f->p, 0, i);
        f->frame = (f->frame + n) % FIRE_FRAMES;
    }
    for (i = 0; i < 2; i++) { if ((s_hang_t[i] -= n) < 0) s_hang_t[i] = 0; if ((s_burst_t[i] -= n) < 0) s_burst_t[i] = -1; }
    for (i = 0; i < N_EMBER; i++) {   /* FUN_0020B890 */
        Ember *e = &s_ember[i];
        if (e->life < 0) continue;
        if (e->life > e->start) { e->life = (int16_t)(e->life - nb); continue; }
        e->col = (uint8_t)(irnd() & 31);
        for (j = 0; j < 3; j++) {
            e->p[j] += e->v[j] * s;
            e->v[j] += (e->mode ? e->a[j] - e->v[j] * 0.13f : e->a[j]) * s;
        }
        e->alpha = e->life > 15 ? 255 : (uint8_t)(int)((float)e->life / 15.0f * 255.0f);
        if (e->life % 4 == 0) ember_acc(e);
        e->life = (int16_t)(e->life - nb);
    }
    for (i = 0; i < N_FLASH; i++) sheet_step(&s_flash[i], 10.889999f);   /* FUN_00209750 */
    near_ = eye_d2(px(s_smoke2_f), pz(s_smoke2_f));
    for (i = 0; i < N_SMOKE; i++) {   /* FUN_0020A410 */
        Sheet *h = &s_smoke2[i];
        h->d = eye_d2(h->p[0], h->p[2]); h->slot = near_ <= h->d;
        sheet_step(h, 0.0f);
    }
    for (i = 0; i < N_SPARK; i++) {   /* FUN_00209E00 */
        Spark *k = &s_spark[i];
        if (k->life <= 0) continue;
        for (j = 0; j < 3; j++) { k->p[j] += k->v[j] * s; k->v[j] -= k->v[j] * k->drag; }
        k->v[1] -= s * 0.0002f;
        if ((k->life = (int16_t)(k->life - n)) < 0) k->life = 0;
        k->col = (uint8_t)(irnd() & 31);
    }
    d = eye_d2(px(0), pz(0)); near_ = eye_d2(px(1), pz(1)); if (near_ < d) d = near_;
    for (i = 0; i < N_SPLASH; i++) {   /* FUN_00207810 */
        Puff *p = &s_splash[i];
        if (p->life < 0) continue;
        for (j = 0; j < 3; j++) p->p[j] += p->v[j] * s;
        p->far_ = d <= eye_d2(p->p[0], p->p[2]);
        if (p->frame < 8) p->frame++;
        p->a = clampf(p->a + (p->life < 20 ? -0.01f : 0.02f) * s, 0.0f, 0.4f);
        p->life--;
    }
}
static void splash_put(const float *at)   /* FUN_002075F0 */
{
    Puff *p = NULL;
    int i;
    for (i = 0; i < N_SPLASH; i++) if (s_splash[i].life < 1) { p = &s_splash[i]; break; }
    if (!p) for (p = s_splash, i = 1; i < N_SPLASH; i++) if (s_splash[i].life < p->life) p = &s_splash[i];
    p->p[0] = at[0] + (rnd1() - 0.5f) * 0.4f;
    p->p[1] = at[1] + (rnd1() - 0.5f) * 0.42f + 0.21f;
    p->p[2] = at[2] + (rnd1() - 0.5f) * 0.4f;
    p->v[0] = (p->p[0] - at[0]) * 0.011f; p->v[1] = rnd1() * 0.002f; p->v[2] = (p->p[2] - at[2]) * 0.011f;
    p->a = 0.0f; p->life = 60 + irnd() % 20; p->frame = 0;
}
/* a direction turned about y by a, as 0x2099A0 / 0x209F20 turn theirs */
static void burst_dir(const float *d, int a, float *o)
{
    float c = d2s_fx_cos16(a), s = fsin(a);
    o[0] = c * d[0] + s * d[2]; o[2] = c * d[2] - s * d[0];
}
static float rnd2(void) { float r = rnd1(); return r * r; }
static int deg16(int a) { return (int)((float)a * 182.04445f); }
static void burst_go(int k)   /* FUN_0020BCA0's three pools for point k */
{
    float at[3], dir[3], l, o[3], q;
    int i, a, f;
    uint32_t va = XL_BURST_AT + (uint32_t)k * 16u;
    if (!s_nfire) return;
    s_burst_t[k] = 20;
    at[0] = xf(va); at[1] = xf(va + 4u); at[2] = xf(va + 8u);
    /* the flash (0x2094C0) */
    for (i = 0; i < N_FLASH; i++) {
        Sheet *h = &s_flash[i];
        int e = deg16(irnd() % 0x168), z;
        float r = (rnd1() + 1.0f) * 0.1f, c;
        o[1] = fsin(e) * r; c = d2s_fx_cos16(e) * r;
        z = deg16(irnd() % 0x168);
        o[2] = d2s_fx_cos16(z) * c; o[0] = fsin(z) * c;
        q = (rnd1() + 1.0f) * 0.15f;
        h->p[0] = at[0] + o[0]; h->p[1] = o[1] + 1.95f; h->p[2] = at[2] + o[2];
        h->v[0] = o[0] * q; h->v[1] = o[1] * q; h->v[2] = o[2] * q;
        h->drag = (rnd2() + 1.0f) * 0.04f;
        h->a = 0.0f; h->life = (int16_t)(irnd() % 0x24 + 15); h->s = 0.2f;
        h->amax = (rnd1() + 1.0f) * 0.5f;
        h->rot = (int16_t)irnd();
        h->vrot = (int16_t)(((irnd() & 1) ? -1 : 1) * (irnd() % 0x191 + 200));
    }
    /* away from the fighter who hit it (the nearer) */
    f = (at[2] - pz(1)) * (at[2] - pz(1)) + (at[0] - px(1)) * (at[0] - px(1)) < (at[2] - pz(0)) * (at[2] - pz(0)) + (at[0] - px(0)) * (at[0] - px(0));
    dir[0] = at[0] - px(f); dir[1] = 0.0f; dir[2] = at[2] - pz(f);
    l = dir[0] * dir[0] + dir[2] * dir[2];
    if (l != 0.0f) { l = 1.0f / sqrtf(l); dir[0] *= l; dir[2] *= l; }
    /* the sparks (0x2099A0) */
    for (i = 0; i < N_SPARK; i++) {
        Spark *p = &s_spark[i];
        a = deg16((irnd() % 0x6E) * 2 - 0x6E);
        burst_dir(dir, a, o);
        q = rnd2() * 0.3f;
        p->p[0] = o[0] * q + at[0]; p->p[2] = o[2] * q + at[2];
        p->p[1] = ((irnd() & 1) ? -1.0f : 1.0f) * rnd1() * 0.1f + 3.399999f;
        q = rnd2() * 0.096f + 0.05f;
        a = irnd() % 30; if (p->p[1] <= 3.399999f) a = -a;
        a = deg16(a);
        p->v[0] = o[0] * q * d2s_fx_cos16(a); p->v[2] = o[2] * q * d2s_fx_cos16(a); p->v[1] = fsin(a) * q;
        p->drag = rnd2() * 0.041f + 0.029f;
        p->life = (int16_t)(irnd() % 0x33 + 0x18);
        p->col = (uint8_t)(irnd() & 31);
    }
    /* the smoke (0x209F20) */
    s_smoke2_f = f; s_smoke2_ent = s_fire[k].ent;
    for (i = 0; i < N_SMOKE; i++) {
        Sheet *h = &s_smoke2[i];
        a = deg16((irnd() % 0xB4) * 2 - 0xB4);
        burst_dir(dir, a, o);
        q = rnd2() * 0.08f + 0.02f;
        h->p[0] = o[0] * q + at[0]; h->p[2] = o[2] * q + at[2];
        h->p[1] = ((irnd() & 1) ? -1.0f : 1.0f) * rnd1() * 0.1f + 2.3f;
        q = rnd2() * 0.02f + 0.01f;
        a = irnd() % 40; if (h->p[1] <= 2.3f) a = -a;
        a = deg16(a);
        h->v[0] = o[0] * q * d2s_fx_cos16(a); h->v[2] = o[2] * q * d2s_fx_cos16(a); h->v[1] = fsin(a) * q;
        h->drag = (rnd2() + 1.0f) * 0.02f;
        h->a = 0.0f; h->life = (int16_t)(irnd() % 0x24 + 15); h->s = 0.2f;
        h->amax = (rnd1() + 1.0f) * 0.5f;
        h->rot = (int16_t)irnd();
        h->vrot = (int16_t)(((irnd() & 1) ? -1 : 1) * (irnd() % 0x191 + 200));
    }
    if (d2s_test()) { fprintf(stderr, TAG2 " a burst at torch %d\n", k); fflush(stderr); }
}
static void bursts_near(int f)   /* TriggerDragonHillLowerBursts 0x20BCA0 */
{
    float p[3];
    int k;
    d2s_bone_pos(f, 0, p);
    for (k = 0; k < 2; k++) {
        uint32_t va = XL_BURST_AT + (uint32_t)k * 16u;
        float dx = p[0] - xf(va), dz = p[2] - xf(va + 8u);
        if (dx * dx + dz * dz < 1.9599999f) burst_go(k);
    }
}

static void fires_draw(int slot)   /* FUN_0020B2A0 */
{
    uint32_t hl = d2s_fx_locator(0x69, 0, s_lf.k);
    int i;
    for (i = 0; i < s_nfire; i++) {
        const Fire *f = &s_fire[i];
        const D2SFxEntry *e = fire_ent(i);
        if (f->slot != slot || !e) continue;
        d2s_w = s_lf.stage;
        d2s_w_translate(f->p[0], f->p[1], f->p[2]);
        d2s_w_rot_y(d2s_yaw);
        if (i < 2) {
            uint32_t l = d2s_fx_locator(0x6A, i, s_lf.k);
            float v = s_cand[0][i].v;
            d2s_set_blend(0x302u, 1u);
            ex700(&s_lf, s_fire_ob[0][f->frame], e->alpha);
            if (l) {   /* its glow, FUN_0020AC00 */
                float sc = 1.2f - v * 0.20000005f;
                d2s_w = s_lf.stage;
                d2s_w_translate(MEMF(l + 0x30u), MEMF(l + 0x34u), MEMF(l + 0x38u));
                w_mul(&s_lf.bill);
                d2s_w_scale3(sc, sc, 1.0f);
                ex700(&s_lf, 0xD6, (v * 0.1f + 0.5f) * e->alpha);
            }
            d2s_set_blend(0x302u, 0x303u);
        } else {
            float a = s_hang_broken[i - 2] ? (float)s_hang_t[i - 2] / 20.0f : 1.0f;
            if (!(a > 0.0f)) continue;
            ex700(&s_lf, s_fire_ob[1][f->frame], a);
            if (hl) {
                d2s_w = s_lf.stage;
                d2s_w_translate(MEMF(hl + 0x30u), MEMF(hl + 0x34u) + (float)(i - 2) * 12.0f, MEMF(hl + 0x38u));
                d2s_set_blend(0x302u, 1u);
                ex700(&s_lf, 0xD5, a);
                d2s_set_blend(0x302u, 0x303u);
            }
        }
    }
}
static void sheet_draw(const Sheet *h, uint32_t ob, float a)
{
    d2s_w = s_lf.stage;
    d2s_w_translate(h->p[0], h->p[1], h->p[2]);
    w_mul(&s_lf.bill);
    d2s_w_rot_z((uint32_t)(int32_t)h->rot);
    d2s_w_scale3(h->s, h->s, 1.0f);
    ex700(&s_lf, ob, a);
}
static void flash_draw(void)   /* FUN_00206A90 */
{
    uint32_t ob = xu16(XL_FLASH_OBJ);
    int i;
    d2s_set_blend(0x302u, 1u);
    for (i = 0; i < N_FLASH; i++) if (s_flash[i].life >= 0 && s_flash[i].a > 0.0f) sheet_draw(&s_flash[i], ob, s_flash[i].a);
    d2s_set_blend(0x302u, 0x303u);
}
static void smoke2_draw(int slot)   /* FUN_00206D70 */
{
    const D2SFxEntry *e = ent(&s_lz, s_smoke2_ent);
    uint32_t ob = xu16(XL_SMOKE_OBJ);
    int i;
    if (!e || !(e->alpha > 0.0f)) return;
    d2s_set_blend(0x302u, 1u);
    for (i = 0; i < N_SMOKE; i++) { const Sheet *h = &s_smoke2[i]; if (h->life >= 0 && h->slot == slot && h->a > 0.0f) sheet_draw(h, ob, h->a * e->alpha); }
    d2s_set_blend(0x302u, 0x303u);
}
static void splash_draw(int far_)   /* FUN_00205B40 */
{
    int i;
    if (!s_lt7) return;
    for (i = 0; i < N_SPLASH; i++) {
        const Puff *p = &s_splash[i];
        uint32_t o;
        if (p->life < 0 || p->far_ != far_ || !(p->a > 0.0f) || !(o = d2s_efc_obj(xu16(XL_SPLASH_OBJS + (uint32_t)p->frame * 2u)))) continue;
        d2s_w = s_lf.stage;
        d2s_w_translate(p->p[0], p->p[1], p->p[2]);
        w_mul(&s_lf.bill);
        d2s_w_scale3(1.2f, 1.2f, 1.0f);
        d2s_draw_ex_obj(o, 0x700, p->a);
    }
}
static void lo_points(uint32_t params, uint32_t tex, uint32_t n)
{
    D2SPoints pt;
    float f[6];
    if (!n || !doa2u_xbe_read(params, f, sizeof f)) return;
    memset(&pt, 0, sizeof pt);
    pt.size = f[0] * d2s_point_scale(); pt.a = f[1]; pt.b = f[2]; pt.c = f[3]; pt.max = f[4]; pt.min = f[5];
    pt.src = 0x302u; pt.dst = 1u; pt.tex_colour = 0;
    d2s_points_begin(&pt);
    d2s_points_draw(d2s_tex_at(tex), s_lo_pts_buf, n);
    d2s_points_end();
}
static void lo_point(uint32_t n, const float *p, float a, int col)
{
    uint32_t at = s_lo_pts_buf + n * 16u;
    MEMF(at) = p[0]; MEMF(at + 4u) = p[1]; MEMF(at + 8u) = p[2];
    MEM32(at + 12u) = (uint32_t)(int)(a * 255.0f) << 24 | (s_ember_rgb[col & 31] & 0xFFFFFFu);
}
static void embers_draw(void)   /* FUN_002080C0 */
{
    uint32_t n = 0;
    int i;
    if (!s_nfire || !s_lo_pts_buf || (d2s_dbg() & DBG_NOFX)) return;
    for (i = 0; i < N_EMBER; i++) {
        const Ember *e = &s_ember[i];
        float dx, dy, dz;
        if (e->life < 0 || e->life > e->start) continue;
        dx = e->p[0] - d2s_eye[0]; dy = e->p[1] - d2s_eye[1]; dz = e->p[2] - d2s_eye[2];
        lo_point(n++, e->p, clampf(1.0f - (sqrtf(dx * dx + dy * dy + dz * dz) - 10.0f) * 0.05f, 0.2f, 1.0f) * (float)e->alpha / 255.0f, e->col);
    }
    lo_points(XL_EMBER_PTS, EMBER_TEX, n);
}
static void sparks_draw(void)   /* FUN_00206BB0 */
{
    uint32_t n = 0;
    int i;
    if (!s_nfire || !s_lo_pts_buf || (d2s_dbg() & DBG_NOFX)) return;
    for (i = 0; i < N_SPARK; i++) {
        const Spark *k = &s_spark[i];
        if (k->life > 0) lo_point(n++, k->p, k->life < 20 ? (float)k->life / 20.0f : 1.0f, k->col);
    }
    lo_points(XL_SPARK_PTS, SPARK_TEX, n);
}

static void lo_fx_run(uint32_t fn, D2SFxEntry *e, uint32_t arg)
{
    switch (fn) {
    case 0x4BA60u: break;
    case 0x206F30u: lights_restore(&s_lf); break;
    case 0x206720u: candles_draw(e); break;
    case 0x208FA0u: braziers_draw(e); break;
    case 0x20AB20u: at_group(&s_lz, &s_lf, e, 0x760950u, 6, 0xA0, 3, (uint8_t)arg); break;
    case 0x20AB40u: at_group(&s_lz, &s_lf, e, 0x76096Cu, 2, 0xA2, 3, (uint8_t)arg); break;
    case 0x20ABE0u: at_group(&s_lz, &s_lf, e, 0x76098Cu, 2, 0x1A, 3, (uint8_t)arg); break;
    case 0x20AB60u: {   /* {occluder, entry, ..} x 2 at *0x760554 */
        int i;
        for (i = 0; e && i < 2; i++)
            if (xu16(xu32(0x760554u) + (uint32_t)i * 16u) == e->occ && lo_at(d2s_fx_locator(0x5E, i, s_lf.k))) { ex700(&s_lf, 0xDD, e->alpha); break; }
        break; }
    case 0x20AEE0u: lo_glow(arg, e, (int)(arg % 5u)); break;
    case 0x20AF60u: lo_glow(arg, e, 0); break;
    default: {
        static uint32_t s_warned;
        if (s_warned != fn) { s_warned = fn; fprintf(stderr, TAG2 " scenery list: callback %08X not ported\n", fn); fflush(stderr); }
        break; }
    }
}
static void lo_fx_call(uint32_t fn, D2SFxEntry *e, uint32_t arg)
{
    D2SMat w = d2s_w;
    lo_fx_run(fn, e, arg);
    d2s_w = w;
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
    s_lf.k = (int)(MEM8(A_STAGE_BANK_INDEX) & 3u);
    d2s_fx_locators_build(d2s_fx_dat_section(0), s_lf.k);
    if (d2s_test()) { fprintf(stderr, TAG2 " event P%d kind %02X wall %d\n", f + 1, kind, wall2u); fflush(stderr); }
    /* HandleDragonHillLowerWallEvent 0x20C090 */
    if (((kind & 0xFF) == D2S_EV_SPLAT || (kind & 0xFF) == D2S_EV_SLAM_WALL) && d2s_live_fight()) { brazier_near(f); bursts_near(f); }
}
/* the replay (+0x44 .. +0x48): u8 the jump SE's fighter (bits 0-1) and
 * braziers 0-5 blown (2-7), u8 the arrival SE played (0), the hanging pieces
 * broken (1-2), the shaft's bars down (3), brazier 6 (4), a burst just
 * started at torch 0 / 1 (5-6, DOA2U's +0x49), u16 the frame counter */
void dh2_replay(uint8_t *b, int play)
{
    if (!s_lo_inited || !b) return;
    if (!play) {
        uint16_t c = (uint16_t)s_lcounter;
        int k;
        b[0] = s_ljump.who[0] & 3u;
        b[1] = (uint8_t)(s_larrive_done | s_hang_broken[0] << 1 | s_hang_broken[1] << 2 | s_bars_down << 3 | s_braz_out[6] << 4 | (s_burst_t[0] >= 16) << 5 | (s_burst_t[1] >= 16) << 6);
        for (k = 0; k < 6; k++) b[0] |= (uint8_t)(s_braz_out[k] << (2 + k));
        memcpy(b + 2, &c, 2);
        return;
    }
    s_lf.k = (int)(MEM8(A_STAGE_BANK_INDEX) & 3u);
    d2s_fx_locators_build(d2s_fx_dat_section(0), s_lf.k);
    {
        int k;
        for (k = 0; k < 2; k++) {
            int br = b[1] >> (1 + k) & 1;
            if (br && !s_hang_broken[k]) hang_gone(k);   /* it broke before what is shown */
            else if (!br && s_hang_broken[k]) hang_reset(k);
        }
        if ((b[1] >> 3 & 1) && !s_bars_down) { s_bars_down = 1; for (k = 0; k < s_nbar; k++) s_bar[k].life = -1; }
        for (k = 0; k < NL_BRAZ; k++) if ((k < 6 ? b[0] >> (2 + k) : b[1] >> 4) & 1 && !s_braz_out[k]) brazier_flare(k);
        for (k = 0; k < 2; k++) if ((b[1] >> (5 + k) & 1) && s_burst_t[k] < 16) burst_go(k);   /* 0x20BD70 */
    }
    if (s_ljump.who[0] == 2 && (b[0] & 3) < 2) {
        float p[3];
        s_ljump.who[0] = b[0] & 3;
        d2s_bone_pos(b[0] & 1, 0, p);
        d2s_se_trigger(s_ljump_rec[0], p);
    } else if ((b[0] & 3) == 2) s_ljump.who[0] = 2;
    s_larrive_done = b[1] & 1;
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
    candles_reset();
    hangs_reset();
    bars_reset();
    beams_reset();
    fires_reset();
    d2s_fx_wind_reset(0x1E);
    s_lo_inited = 1;
    if (d2s_test()) { fprintf(stderr, TAG2 " init: fades %d, TID %d (arrived by T7: %d)\n", s_lz.fx.n, d2s_tid(ST2), s_lt7); fflush(stderr); }
}

/* the extra effect slots, in DOA3's flush hooks */
static void lo_fx1(void)   /* 0x20C0B0 */
{
    if (!s_lo_inited || d2s_current() != ST2) return;
    d2s_push_matrix();
    fires_draw(1);
    flames_draw(0);
    flash_draw();
    smoke2_draw(1);
    splash_draw(1);
    embers_draw();
    d2s_set_blend(0x302u, 0x303u);
    d2s_pop_matrix();
}
static void lo_fx3(void)   /* 0x20C100: the lights back, StageFx pass 0 */
{
    if (!s_lo_inited || d2s_current() != ST2) return;
    d2s_push_matrix();
    lights_restore(&s_lf);
    splash_draw(0);
    s_lz.fx.opaque_mode = 0;
    d2s_w = s_lf.stage;
    if (s_lz.ok) d2s_fx_sfx_draw(&s_lz.fx, 0);
    fires_draw(0);
    flames_draw(1);
    sparks_draw();
    smoke2_draw(0);
    d2s_set_blend(0x302u, 0x303u);
    d2s_pop_matrix();
}

/* DragonHillLower_UpdateAndDraw 0x20D1F0 */
void dh2_draw(int live)
{
    static uint32_t s_last_xpr;
    uint32_t xpr = slot_xpr();
    int advance, rs;
    if (!xpr || !s_lo_ready) return;
    frame_begin(&s_lf, live);
    d2s_fx_locators_build(d2s_fx_dat_section(0), s_lf.k);
    if (d2s_take_load(ST2)) s_last_xpr = 0;   /* rollback.490: loaded again at the same address */
    rs = d2s_take_reset(ST2);
    if (xpr != s_last_xpr || (rs && !d2s_replay())) { s_last_xpr = xpr; lo_init(); }
    if (!d2s_fx_wind_mine(0x1E)) d2s_fx_wind_reset(0x1E);
    advance = !(d2s_replay() && s_lrp_loaded == d2s_live_frames);
    d2s_camera_update();
    d2s_push_matrix();
    s_lz.fx.opaque_mode = 1;
    d2s_w = s_lf.stage;
    s_lfallcam = fall_camera() && s_lcounter <= 100;
    if (live && advance) {
        d2s_fx_wind_step(0, 0);
        bars_step();
        hangs_step();
        candles_step();
        fires_step();
        d2s_w = s_lf.stage;
    }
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
        if (!s_lfallcam) d2s_fx_sfx_list_plain(&s_lz.fx, XL_LIST_FAR);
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
    candles_draw(NULL);
    hangs_draw();
    bars_draw();
    d2s_w = s_lf.stage;
    if (s_lf.anim && advance) {
        s_lcounter += (int)(s_lf.step + (s_lf.step <= 0.0f ? -0.701f : 0.701f));
        if (s_lcounter < 0) s_lcounter = 0;
    }
    d2s_extra_effect(1, lo_fx1);
    d2s_extra_effect(3, lo_fx3);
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
