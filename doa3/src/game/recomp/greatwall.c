/* DOA2 Ultimate's Great Wall (DOA2U stage 0x35) as DOA3 stage 0x5C: the
 * stage's own code, a port of DOA2.xbe's GreatWall_* functions
 * (0x1C6930-0x1CA72A: GreatWall_UpdateAndDraw 0x1CA460, GreatWall_Init
 * 0x1CA3A0, GreatWall_Lifecycle 0x1C9AA0) on the shared core (d2s.c, the
 * tier machinery d2s_tiers.c, the effect engines d2s_fx_*.c).
 * Every table, constant and draw list is read from the player's DOA2.xbe at
 * run time (guide 0): the stage's static tables are copied host-side at
 * boot, and the three DOA2U functions whose data are code constants (the
 * area graph GetNextTransitionID 0x1441B0, the fall damage 0x101EC0, the
 * jump anchors GreatWall_GetTransitionAnchorPos 0x1C9A20) are evaluated
 * from their own bytes (x86_run). Nothing of DOA2U's data is in this source
 * beyond object ids and addresses.
 * docs/STAGE_IMPORT_GUIDE.md sections 22 / 23, docs/GREATWALL_PORT.md.
 *
 * Spaces: DOA2U's fighter space is DOA3's world; the stage's objects are
 * drawn through s_base (the world, then y + 1: GreatWall_BaseMatrix
 * 0xE30FE0). Gameplay is DOA3's (guide 0.1): the areas, falls, stairs and
 * fall edges go through d2s_tiers (DOA3's DetectStageFall /
 * ProcessStageTransition fed DOA2U's data), the breaks retype the wall in
 * DOA3's ground (d2s_wall_set_type). */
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
#include "greatwall.h"

#define TAG "[GREATWALL]"
#define DOA2U_GREATWALL 0x35u

/* ── DOA3 ──────────────────────────────────────────────────────────────── */
#define A_STAGE_BANK_INDEX D2S_VA(0xC59865u)   /* StageBankIndex: the slot being drawn */
#define A_SLOT_FILES       D2S_VA(0x5A0D70u)   /* per slot {xpr, dat, ?} */
#define A_WORLD_MATRIX     D2S_VA(0x5964B0u)
#define A_PAUSED           D2S_VA(0x5A27A0u)
#define A_TIER_DONE        D2S_VA(0xC59862u)   /* DOA2U's StageTransitionPhase: a transition is on */
#define A_FALLING          D2S_VA(0x9B26BCu)   /* byte a fighter: 1 FALLING, 2 LANDED (DOA2U's FallingState) */
#define A_FALLER           D2S_VA(0x59301Cu)   /* the transition's faller */
#define A_JUMP_START       D2S_VA(0x9B26C4u)   /* the other fighter's jump start {x, y, z, w} (DOA2U 0xDF3BF8) */
#define A_JUMP_START_ON    D2S_VA(0x9B2832u)   /* 0xFF none (DOA2U 0xDF3DBA) */

/* ── DOA2.xbe: Great Wall's tables (GreatWall_* there) ────────────────── */
#define X_SUNS          0x737350u   /* the lens flare's suns (TestLensFlareSuns) */
#define X_FLARE_ELEMS   0x7373A0u   /* its elements (GreatWall_DrawFx737350 0x1C84A0) */
#define X_SE_BY_AREA    0x737508u   /* u32 stage SE record by SubStageID (-1 none) */
#define X_FADES         0x737530u   /* GreatWall_FadeStates: 0x44 x 16 {s16 occluder, -, alpha, min, s8 area, u8 mode, u8 hidden} */
#define N_FADES         0x44
#define X_FADE_LIST     0x737970u   /* GreatWall_FadeObjectList: 0x38 {s16 object, s16 fade} */
#define N_FADE_LIST     0x38
#define X_FADE_LIST2    0x737A50u   /* GreatWall_FadeObjectList2: 0xB */
#define N_FADE_LIST2    0x0B
#define X_INST          0x737A80u   /* 8 x 0x1C {x, y, z, int rx, ry, rz, s16 fade} (GreatWall_DrawInstancedProps) */
#define N_INST          8
#define X_OPAQUE        0x7372C8u   /* 0x43 u16 objects (GreatWall_UpdateAndDraw) */
#define N_OPAQUE        0x43
#define X_GROUPS        0x73C198u   /* GreatWall_BreakGroups: 0x16 x 0x10 {pieces *, s16 n, s16 whole, s16 *objects, s16 fade, -, u8 state} */
#define N_GROUPS        0x16
#define X_KIND_OBJS     0x73C2F8u   /* 5 s16: the particle kinds' objects */
#define X_SWAY          0x73C340u   /* 9 x 0x34 (GreatWall_UpdateSwayObjects 0x1C7C60) */
#define N_SWAY          9
#define X_WIND          0x73C514u   /* {base x, base z, x, z, amplitude, phase, speed, -, int t, int swing, int extra, int timer} */
#define X_FLIPBOOK      0x73C548u   /* 30 s16: the flags' frames */
#define N_FLIP          30
#define X_ANIM          0x73C588u   /* 0x1A x 0x24 the flags (GreatWall_UpdateAnimatedProps 0x1C8040) */
#define N_ANIM          0x1A
#define X_PLACE         0x73C9E4u   /* 9 pointers (by SubStageID) to 5 u32: the flags placed in the area */
#define X_REPEAT1       0x73CA08u   /* 0x1A x 16 {x, y, z, int fade} (GreatWall_DrawRepeatedProps 0x1C8260) */
#define N_REPEAT1       0x1A
#define X_REPEAT2       0x73CBA8u   /* 9 x 0x1C {x, y, z, int rx, ry, rz, int fade} */
#define N_REPEAT2       9
#define X_DUST_BONES    0x73CCA4u   /* 4 s16 bones (GreatWall_SpawnBoneGroundParticles 0x1C96A0) */
#define X_PROP_GROUPS   0x73CEF8u   /* 6 x 8 {records *, s8 n, u8 faded, s16 object} (GreatWall_DrawPropGroups 0x1C8380) */
#define N_PROP_GROUPS   6
#define X_NEXT_AREA_FN  0x1441B0u   /* GetNextTransitionID */
#define X_FALL_DAMAGE_FN 0x101EC0u  /* the stage fall damage by TransitionID */
#define X_ANCHOR_FN     0x1C9A20u   /* GreatWall_GetTransitionAnchorPos */
#define X_AREA2_EDGES   0x440DA8u   /* g_dwGreatWallArea2FallEdgeSets: 4 polyline sets (0x105380, TransitionID 2) */
/* DOA2U's globals the evaluated functions read */
#define X2_TID          0x87D570u   /* TransitionID */
#define X2_SUBSTAGE     0x877C20u   /* SubStageID */
#define X2_SLOT         0x8783A9u   /* CurrentStageSlot */
#define X2_SLOTS        0x87CFA4u   /* LoadedStageSlots */

/* DOA2U object ids (the stage work's XPRObjectPtrs offsets / 4) */
#define O_EFFECT_BASE   75u     /* +300: drawn before the effect surface (DrawObjectEx 0x700) */
#define O_REPEAT1       0x9Cu   /* +0x270 */
#define O_REPEAT2       0x9Du   /* +0x274 */
#define O_INST_A        0x75u   /* +0x1D4 */
#define O_INST_B        0x76u   /* +0x1D8 */
#define O_INST_C        0xC5u   /* +0x314 (instanced, 0x287DD0) */
#define O_TURN          0xBEu   /* +0x2F8 */
#define O_STATIC        0xDDu   /* +0x374 */
#define O_DUST_A        0xDEu   /* +0x378 */
#define O_DUST_B        0xDFu   /* +0x37C */
#define O_DUST_C        0xE0u   /* +0x380 */
#define O_EFFECT        2u      /* +8: the bump-distortion surface (not drawn: docs/GREATWALL_PORT.md 5 #18) */

/* stage SE records (DOA2U's global indices) */
#define SE_TID8_LAND    0x187u
#define SE_LAND         0x1A5u
#define SE_BREAK        0x1A6u

static const void *xa(uint32_t va, uint32_t n) { return doa2u_xbe_at(va, n); }
static uint8_t xu8(uint32_t va) { const uint8_t *p = (const uint8_t *)xa(va, 1); return p ? p[0] : 0; }
static int16_t xs16(uint32_t va) { const uint8_t *p = (const uint8_t *)xa(va, 2); return p ? (int16_t)(p[0] | p[1] << 8) : -1; }
static uint32_t xu32(uint32_t va) { return doa2u_xbe_u32(va); }
static float xf(uint32_t va) { return doa2u_xbe_f32(va); }
static float rnd(void) { return (float)(int)d2s_fx_rand() * 3.0517578e-05f; }   /* Core::Math::Random / 32768 */
static uint32_t ang16(float deg) { return (uint32_t)(int32_t)(deg * 182.04445f) & 0xFFFFu; }

/* ── a straight-line evaluator for DOA2.xbe code whose data are its own
 * constants (the area graph, the fall damage, the jump anchors): the
 * forms those three functions use, on DOA2U's globals as given ───────── */
typedef struct { int tid, area; float x, z; } X86In;
static uint32_t x86_mem8(uint32_t a, const X86In *in)
{
    if (a == X2_TID) return (uint32_t)in->tid & 0xFFu;
    if (a == X2_SUBSTAGE) return (uint32_t)in->area & 0xFFu;
    if (a == X2_SLOT) return 0;
    if (a == X2_SLOTS) return DOA2U_GREATWALL;
    return xu8(a);
}
static uint32_t rd32(const uint8_t *b) { return (uint32_t)b[0] | (uint32_t)b[1] << 8 | (uint32_t)b[2] << 16 | (uint32_t)b[3] << 24; }
#define X86_OUT 0xFFFF0000u   /* EAX = the caller's out pointer */
/* runs from va to its RET: 1 with *ret (EAX) and out[] (bit i of *wrote:
 * out[i] stored through [EAX + 4i]); 0 on a form it does not know */
static int x86_run(uint32_t va, const X86In *in, uint32_t *ret, float *out, int *wrote)
{
    uint32_t r[8] = { 0 }, xmm[8] = { 0 }, ip = va;
    int zf = 0, cf = 0, n;
    if (wrote) *wrote = 0;
    for (n = 0; n < 128; n++) {
        const uint8_t *b = (const uint8_t *)xa(ip, 12);
        if (!b) return 0;
        if (b[0] == 0x0F && b[1] == 0xB6) {                          /* MOVZX r32, r/m8 */
            uint8_t m = b[2];
            int reg = (m >> 3) & 7, mod = m >> 6, rm = m & 7;
            if (mod == 0 && rm == 5) { r[reg] = x86_mem8(rd32(b + 3), in); ip += 7; }
            else if (mod == 2 && rm != 4) { r[reg] = x86_mem8(r[rm] + rd32(b + 3), in); ip += 7; }
            else if (mod == 3 && rm < 4) { r[reg] = r[rm] & 0xFFu; ip += 3; }
            else return 0;
        } else if (b[0] == 0x8A && (b[1] & 0xC7) == 0x05 && ((b[1] >> 3) & 7) < 4) {   /* MOV r8, [m] */
            int reg = (b[1] >> 3) & 7;
            r[reg] = (r[reg] & ~0xFFu) | x86_mem8(rd32(b + 2), in); ip += 6;
        } else if (b[0] == 0xA0) {                                     /* MOV AL, [moffs] */
            r[0] = (r[0] & ~0xFFu) | x86_mem8(rd32(b + 1), in); ip += 5;
        } else if (b[0] == 0x83 && (b[1] >> 6) == 3) {                 /* ADD / SUB / CMP r32, imm8 */
            int op = (b[1] >> 3) & 7, rm = b[1] & 7;
            uint32_t imm = (uint32_t)(int32_t)(int8_t)b[2], v = r[rm], res;
            if (op == 0) { res = v + imm; cf = res < v; }
            else if (op == 5 || op == 7) { res = v - imm; cf = v < imm; }
            else return 0;
            zf = res == 0;
            if (op != 7) r[rm] = res;
            ip += 3;
        } else if (b[0] >= 0x48 && b[0] <= 0x4F) {                     /* DEC r32 (CF kept) */
            r[b[0] - 0x48]--; zf = r[b[0] - 0x48] == 0; ip += 1;
        } else if (b[0] == 0x74 || b[0] == 0x75 || b[0] == 0x76 || b[0] == 0x77 || b[0] == 0x72 || b[0] == 0x73) {
            int t = b[0] == 0x74 ? zf : b[0] == 0x75 ? !zf : b[0] == 0x76 ? (zf || cf) : b[0] == 0x77 ? (!zf && !cf) : b[0] == 0x72 ? cf : !cf;
            ip += 2;
            if (t) ip += (uint32_t)(int32_t)(int8_t)b[1];
        } else if (b[0] == 0x0F && b[1] >= 0x82 && b[1] <= 0x87) {     /* Jcc rel32 */
            int t = b[1] == 0x84 ? zf : b[1] == 0x85 ? !zf : b[1] == 0x86 ? (zf || cf) : b[1] == 0x87 ? (!zf && !cf) : b[1] == 0x82 ? cf : !cf;
            ip += 6;
            if (t) ip += rd32(b + 2);
        } else if (b[0] == 0xE9) { ip += 5 + rd32(b + 1);               /* JMP rel32 */
        } else if (b[0] == 0xEB) { ip += 2 + (uint32_t)(int32_t)(int8_t)b[1];
        } else if (b[0] == 0xFF && b[1] == 0x24 && (b[2] & 7) == 5 && (b[2] >> 6) == 2) {   /* JMP [idx * 4 + disp32] */
            ip = xu32(rd32(b + 3) + r[(b[2] >> 3) & 7] * 4u);
        } else if (b[0] == 0xB0) { r[0] = (r[0] & ~0xFFu) | b[1]; ip += 2;
        } else if (b[0] >= 0xB8 && b[0] <= 0xBF) { r[b[0] - 0xB8] = rd32(b + 1); ip += 5;
        } else if (b[0] == 0x80 && b[1] == 0x3D) {                     /* CMP byte [m], imm8 */
            uint32_t v = x86_mem8(rd32(b + 2), in), imm = b[6];
            zf = v == imm; cf = v < imm; ip += 7;
        } else if (b[0] == 0x0F && b[1] == 0x95 && b[2] == 0xC0) { r[0] = (r[0] & ~0xFFu) | (zf ? 0u : 1u); ip += 3;   /* SETNZ AL */
        } else if (b[0] == 0xFE && b[1] == 0xC8) { uint32_t al = (r[0] - 1u) & 0xFFu; r[0] = (r[0] & ~0xFFu) | al; zf = al == 0; ip += 2;
        } else if (b[0] == 0x24) { r[0] = (r[0] & ~0xFFu) | (r[0] & b[1] & 0xFFu); ip += 2;
        } else if (b[0] == 0x04) { r[0] = (r[0] & ~0xFFu) | ((r[0] + b[1]) & 0xFFu); ip += 2;
        } else if ((b[0] == 0x31 || b[0] == 0x33) && (b[1] & 0xC0) == 0xC0 && ((b[1] >> 3) & 7) == (b[1] & 7)) {
            r[b[1] & 7] = 0; zf = 1; cf = 0; ip += 2;
        } else if (b[0] == 0x8B && b[1] == 0x44 && b[2] == 0x24 && b[3] == 0x04) { r[0] = X86_OUT; ip += 4;
        } else if (b[0] == 0x0F && b[1] == 0x57 && (b[2] >> 6) == 3) {  /* XORPS x, x */
            xmm[(b[2] >> 3) & 7] = 0; ip += 3;
        } else if (b[0] == 0xF3 && b[1] == 0x0F && b[2] == 0x10) {      /* MOVSS xmm, m32 */
            int reg = (b[3] >> 3) & 7;
            if ((b[3] & 0xC7) == 0x05) { xmm[reg] = xu32(rd32(b + 4)); ip += 8; }
            else if ((b[3] & 0xC7) == 0x44 && b[4] == 0x24) { xmm[reg] = b[5] == 4 ? d2s_f2u(in->x) : b[5] == 8 ? d2s_f2u(in->z) : 0; ip += 6; }
            else return 0;
        } else if (b[0] == 0xF3 && b[1] == 0x0F && b[2] == 0x11 && ((b[3] & 0xC7) == 0x00 || (b[3] & 0xC7) == 0x40)) {   /* MOVSS [EAX + d8], xmm */
            int reg = (b[3] >> 3) & 7, d = (b[3] & 0xC7) == 0x40 ? (int)(int8_t)b[4] : 0;
            if (r[0] == X86_OUT && out && d >= 0 && d < 12 && !(d & 3)) { out[d / 4] = d2s_u2f(xmm[reg]); if (wrote) *wrote |= 1 << (d / 4); }
            ip += (b[3] & 0xC7) == 0x40 ? 5u : 4u;
        } else if (b[0] == 0x0F && b[1] == 0x2F) {                     /* COMISS xmm, xmm / m32 */
            int reg = (b[2] >> 3) & 7;
            float a = d2s_u2f(xmm[reg]), c;
            if ((b[2] >> 6) == 3) { c = d2s_u2f(xmm[b[2] & 7]); ip += 3; }
            else if ((b[2] & 0xC7) == 0x05) { c = xf(rd32(b + 3)); ip += 7; }
            else if ((b[2] & 0xC7) == 0x44 && b[3] == 0x24) { c = b[4] == 4 ? in->x : b[4] == 8 ? in->z : 0.0f; ip += 5; }
            else return 0;
            if (a != a || c != c) { zf = cf = 1; }
            else { zf = a == c; cf = a < c; }
        } else if (b[0] == 0xC3) {
            if (ret) *ret = r[0];
            return 1;
        } else {
            static int s_said;
            if (!s_said++) { fprintf(stderr, TAG " x86_run: unknown form %02X %02X %02X at 0x%06X (from 0x%06X)\n", b[0], b[1], b[2], ip, va); fflush(stderr); }
            return 0;
        }
    }
    return 0;
}

/* ── the areas (D2STiers) ─────────────────────────────────────────────── */
static D2STiers s_tiers;
static int s_anchor_ok[D2S_TID_MAX];
static float s_anchor[D2S_TID_MAX][3];
/* GetNextTransitionID 0x1441B0, case 0x35, from its code: area 0 -> 7 /
 * 1 by z, 2 -> 5 / 3 by x, 1 -> 2, 3 -> 4, 5 -> 6, 7 -> 8; 4 / 6 / 8 keep
 * the current TransitionID. TransitionID = the new SubStageID. */
static int gw_next_area(int f, float x, float z, int area, int *tid)
{
    X86In in;
    uint32_t r = 0;
    (void)f;
    in.tid = area; in.area = area; in.x = x; in.z = z;
    if (!x86_run(X_NEXT_AREA_FN, &in, &r, NULL, NULL) || r >= D2S_AREAS) return -1;
    *tid = (int)r;
    return (int)r;
}
/* GreatWall_GetTransitionAnchorPos 0x1C9A20 (called from DOA2U's
 * GetStageTransitionAnchor 0x14B010 inside StartStageTransitionJump):
 * fixed jump starts for TransitionID 3 and 5 (the heads of the lower
 * stairways); all other TIDs return 0 so 0x9B26C4 keeps the fall-start edge. */
static int gw_jump_anchor(int j, float *xyzw)
{
    int tid = d2s_tid(D2S_GREATWALL);
    (void)j;
    if (tid > 0 && tid < D2S_TID_MAX && s_anchor_ok[tid]) {
        xyzw[0] = s_anchor[tid][0];
        xyzw[1] = s_anchor[tid][1];
        xyzw[2] = s_anchor[tid][2];
        xyzw[3] = 0.0f;
        return 1;
    }
    return 0;
}
static void tiers_boot(void)
{
    int t;
    X86In in;
    memset(&s_tiers, 0, sizeof s_tiers);
    s_tiers.next_area = gw_next_area;
    s_tiers.jump_anchor = gw_jump_anchor;
    s_tiers.fall_shots = 1;   /* DOA2U's shots 0x64A560 for (0x35, TID) in DOA3's state 6 */
    s_tiers.stair_tids = 1u << 1 | 1u << 3 | 1u << 5 | 1u << 7;   /* IsStairTransition 0x101D60, case 0x35: the tumble (d2s_tumble.c) */
    memset(&in, 0, sizeof in);
    for (t = 1; t < D2S_TID_MAX; t++) {
        uint32_t r = 0;
        float a[3];
        int w = 0;
        in.tid = t; in.area = t;
        if (x86_run(X_FALL_DAMAGE_FN, &in, &r, NULL, NULL)) s_tiers.fall_damage[t] = (uint8_t)r;
        if (x86_run(X_ANCHOR_FN, &in, &r, a, &w) && r == 1 && w == 7) { s_anchor_ok[t] = 1; memcpy(s_anchor[t], a, sizeof a); }
    }
    s_tiers.edges[2].va = X_AREA2_EDGES; s_tiers.edges[2].n = 4; s_tiers.edges[2].kind = 1;
    d2s_tiers_set(D2S_GREATWALL, &s_tiers);
    if (d2s_test()) {
        fprintf(stderr, TAG " tiers: stair TIDs %04X, fall damage", s_tiers.stair_tids);
        for (t = 1; t < 9; t++) fprintf(stderr, " %u", s_tiers.fall_damage[t]);
        for (t = 1; t < 9; t++) if (s_anchor_ok[t]) fprintf(stderr, ", anchor T%d %.2f %.2f %.2f", t, s_anchor[t][0], s_anchor[t][1], s_anchor[t][2]);
        fprintf(stderr, "\n");
        fflush(stderr);
    }
}

/* ── state ─────────────────────────────────────────────────────────────── */
static int s_ready;
static D2SMat s_base;            /* GreatWall_BaseMatrix 0xE30FE0 */
static D2SMat s_bb;              /* 0xE31150: the camera billboard (yaw, -pitch) */
static int s_area, s_tid_seen = -1;
static int s_victim = 2;         /* 0xE31198: the fighter the stair effects follow (2: both / none, fighter 0's bones) */
static uint32_t s_turn;          /* 0xE3119C */
static int s_live;
static D2SFxFlare s_flare;
static int s_flare_ok;

typedef struct { int16_t occ; float a, min; int8_t area; uint8_t mode, hidden; } Fade;
static Fade s_fade[N_FADES];
typedef struct { int16_t obj, fade; } FadeObj;
static FadeObj s_flist[N_FADE_LIST], s_flist2[N_FADE_LIST2];

typedef struct { float base[2], dir[2], amp, phase, speed; int32_t ph0, ph, angle; float w; } Sway;
static Sway s_sway[N_SWAY];
static struct { float base[2], dir[2], amp, phase, speed; int32_t t, swing, extra, timer; } s_wind;

typedef struct { float pos[3]; int32_t phase; int8_t sway; uint8_t state; int16_t fade, slot, dur, count; } Anim;
static Anim s_anim[N_ANIM];
static int16_t s_flip[N_FLIP];
static int32_t s_place[D2S_AREAS][5];

typedef struct { float p[16]; uint8_t on; } Piece;    /* 0x44 bytes: {base xyz, offset xyz, velocity xyz, rx, ry, rz, spin y, spin z, -, -}, +0x40 on */
typedef struct { Piece *pc; int16_t n, whole, fade; int16_t *obj; uint8_t state; } Group;
static Group s_grp[N_GROUPS];

typedef struct { float alpha, pos[3], vel[3], rx, ry, srx, sry, scale; int16_t life; int8_t bounce, kind; } Part;   /* 0x34 */
#define N_PARTS 60
static Part s_part[N_PARTS];
static int s_nparts;             /* pool +0xC30 */
static int16_t s_kind_obj[5];

typedef struct { float x, y, z; int32_t rot; int16_t fade; } PropRec;
typedef struct { PropRec *r; int8_t n; uint8_t faded; int16_t obj; } PropGroup;
static PropGroup s_pg[N_PROP_GROUPS];
static struct { float p[3]; int32_t fade; } s_rep1[N_REPEAT1];
static struct { float p[3]; int32_t rx, ry, rz, fade; } s_rep2[N_REPEAT2];
static struct { float p[3]; int32_t rx, ry, rz; int16_t fade; } s_inst[N_INST];
static uint16_t s_opaque[N_OPAQUE];
static int16_t s_dust_bones[4];
static int16_t s_land_bones[10];   /* the TID 8 landing's bones: the code's own list (MOV word [ESP + d], imm16 at 0x1CA02E) */
#define X_LAND_BONES 0x1CA02Eu
static int s_dust_cool[4];       /* 0xE31090 */
static uint32_t s_se_area[D2S_AREAS];

/* the breakable battlements: dat section 9 {u32 count, count x 0x18} by area */
typedef struct {
    float c[3];
    int16_t group, wall;
    uint8_t area, broken;
    int first, n;                /* its converted wall pieces (DOA3's definitions) in the area's ground */
    float a[2], b[2];            /* DOA2U's segment ends (x, z) */
} Brk;
#define N_BRK 32
static Brk s_brk[N_BRK];
static int s_nbrk, s_brk_at[D2S_AREAS], s_brk_n[D2S_AREAS];
static int s_pend_f = 2, s_pend_k;   /* GreatWall_PendingBreak {fighter (2 none), record in the area} */
static uint8_t s_landed[2];          /* 0x9B26BC seen */
static int s_land_rec = 0xFF;        /* the TID 8 landing this frame, for the replay (DOA2U's +0x4B) */
static int s_was_replay;
static uint32_t s_other_grid;        /* area 8's Ground::OtherData (dat section 11 = DOA2U's 8) */
static D2SGround s_other;
static int s_other_ok;

static float fade_a(int i) { return i < 0 || i >= N_FADES ? 1.0f : s_fade[i].a; }

/* ── matrices ──────────────────────────────────────────────────────────── */
static void m_ident(D2SMat *m) { memset(m, 0, sizeof *m); m->m[0] = m->m[5] = m->m[10] = m->m[15] = 1.0f; }
static void m_mul(const D2SMat *a, const D2SMat *b, D2SMat *o)   /* o = a * b (row vectors: a first) */
{
    D2SMat t;
    int i, j;
    for (i = 0; i < 4; i++)
        for (j = 0; j < 4; j++)
            t.m[i * 4 + j] = a->m[i * 4] * b->m[j] + a->m[i * 4 + 1] * b->m[4 + j] + a->m[i * 4 + 2] * b->m[8 + j] + a->m[i * 4 + 3] * b->m[12 + j];
    *o = t;
}
static void at_base(void) { d2s_w = s_base; }
static void bone0(int f, float *o) { d2s_bone_pos(f > 1 ? 0 : f, 0, o); }   /* DOA2U BoneWorldPositions[f][0] (f 2 reads fighter 0's copy) */
static void player_pos(int f, float *o) { memcpy(o, (const void *)XBOX_PTR(D2S_PLAYERS + (uint32_t)(f & 1) * 0x68u + 4u), 12); }

/* ── boot: DOA2.xbe's tables, host side ───────────────────────────────── */
static int tables_load(void)
{
    int i, k;
    for (i = 0; i < N_FADES; i++) {
        uint32_t e = X_FADES + (uint32_t)i * 16u;
        s_fade[i].occ = xs16(e);
        s_fade[i].min = xf(e + 8u);
        s_fade[i].area = (int8_t)xu8(e + 12u);
        s_fade[i].mode = xu8(e + 13u);
        s_fade[i].a = 1.0f;
    }
    for (i = 0; i < N_FADE_LIST; i++) { s_flist[i].obj = xs16(X_FADE_LIST + (uint32_t)i * 4u); s_flist[i].fade = xs16(X_FADE_LIST + (uint32_t)i * 4u + 2u); }
    for (i = 0; i < N_FADE_LIST2; i++) { s_flist2[i].obj = xs16(X_FADE_LIST2 + (uint32_t)i * 4u); s_flist2[i].fade = xs16(X_FADE_LIST2 + (uint32_t)i * 4u + 2u); }
    for (i = 0; i < N_INST; i++) {
        uint32_t e = X_INST + (uint32_t)i * 0x1Cu;
        for (k = 0; k < 3; k++) s_inst[i].p[k] = xf(e + (uint32_t)k * 4u);
        s_inst[i].rx = (int32_t)xu32(e + 0xCu); s_inst[i].ry = (int32_t)xu32(e + 0x10u); s_inst[i].rz = (int32_t)xu32(e + 0x14u);
        s_inst[i].fade = xs16(e + 0x18u);
    }
    for (i = 0; i < N_OPAQUE; i++) s_opaque[i] = (uint16_t)xs16(X_OPAQUE + (uint32_t)i * 2u);
    for (i = 0; i < 5; i++) s_kind_obj[i] = xs16(X_KIND_OBJS + (uint32_t)i * 2u);
    for (i = 0; i < N_SWAY; i++) {
        uint32_t e = X_SWAY + (uint32_t)i * 0x34u;
        Sway *w = &s_sway[i];
        w->base[0] = xf(e); w->base[1] = xf(e + 4u); w->dir[0] = xf(e + 8u); w->dir[1] = xf(e + 0xCu);
        w->amp = xf(e + 0x10u); w->phase = xf(e + 0x14u); w->speed = xf(e + 0x18u);
        w->ph0 = (int32_t)xu32(e + 0x1Cu); w->ph = (int32_t)xu32(e + 0x20u); w->angle = (int32_t)xu32(e + 0x24u);
        w->w = xf(e + 0x30u);
    }
    s_wind.base[0] = xf(X_WIND); s_wind.base[1] = xf(X_WIND + 4u);
    s_wind.amp = xf(X_WIND + 0x10u); s_wind.phase = xf(X_WIND + 0x14u); s_wind.speed = xf(X_WIND + 0x18u);
    for (i = 0; i < N_FLIP; i++) s_flip[i] = xs16(X_FLIPBOOK + (uint32_t)i * 2u);
    for (i = 0; i < N_ANIM; i++) {
        uint32_t e = X_ANIM + (uint32_t)i * 0x24u;
        Anim *a = &s_anim[i];
        for (k = 0; k < 3; k++) a->pos[k] = xf(e + (uint32_t)k * 4u);
        a->sway = (int8_t)xu8(e + 0x18u);
        a->fade = xs16(e + 0x1Au);
        if (a->sway < 0 || a->sway >= N_SWAY) a->sway = 0;
    }
    for (i = 0; i < D2S_AREAS; i++) {
        uint32_t p = xu32(X_PLACE + (uint32_t)i * 4u);
        for (k = 0; k < 5; k++) s_place[i][k] = p ? (int32_t)xu32(p + (uint32_t)k * 4u) : -1;
    }
    for (i = 0; i < N_REPEAT1; i++) {
        uint32_t e = X_REPEAT1 + (uint32_t)i * 16u;
        for (k = 0; k < 3; k++) s_rep1[i].p[k] = xf(e + (uint32_t)k * 4u);
        s_rep1[i].fade = (int32_t)xu32(e + 12u);
    }
    for (i = 0; i < N_REPEAT2; i++) {
        uint32_t e = X_REPEAT2 + (uint32_t)i * 0x1Cu;
        for (k = 0; k < 3; k++) s_rep2[i].p[k] = xf(e + (uint32_t)k * 4u);
        s_rep2[i].rx = (int32_t)xu32(e + 0xCu); s_rep2[i].ry = (int32_t)xu32(e + 0x10u); s_rep2[i].rz = (int32_t)xu32(e + 0x14u);
        s_rep2[i].fade = (int32_t)xu32(e + 0x18u);
    }
    for (i = 0; i < 4; i++) s_dust_bones[i] = xs16(X_DUST_BONES + (uint32_t)i * 2u);
    for (i = 0; i < 10; i++) {
        const uint8_t *c = (const uint8_t *)xa(X_LAND_BONES + (uint32_t)i * 7u, 7);
        s_land_bones[i] = c && c[0] == 0x66 && c[1] == 0xC7 && c[2] == 0x44 && c[3] == 0x24 ? (int16_t)(c[5] | c[6] << 8) : -1;
    }
    for (i = 0; i < D2S_AREAS; i++) s_se_area[i] = xu32(X_SE_BY_AREA + (uint32_t)i * 4u);
    for (i = 0; i < N_PROP_GROUPS; i++) {
        uint32_t e = X_PROP_GROUPS + (uint32_t)i * 8u, recs = xu32(e), stride;
        PropGroup *g = &s_pg[i];
        g->n = (int8_t)xu8(e + 4u); g->faded = xu8(e + 5u); g->obj = xs16(e + 6u);
        stride = g->faded ? 20u : 16u;
        if (g->n <= 0 || !recs || !xa(recs, (uint32_t)g->n * stride)) { g->n = 0; continue; }
        g->r = (PropRec *)calloc((size_t)g->n, sizeof(PropRec));
        if (!g->r) return 0;
        for (k = 0; k < g->n; k++) {
            uint32_t q = recs + (uint32_t)k * stride;
            g->r[k].x = xf(q); g->r[k].y = xf(q + 4u); g->r[k].z = xf(q + 8u);
            g->r[k].rot = (int32_t)xu32(q + 12u);
            g->r[k].fade = g->faded ? xs16(q + 16u) : -1;
        }
    }
    for (i = 0; i < N_GROUPS; i++) {
        uint32_t e = X_GROUPS + (uint32_t)i * 16u, pcs = xu32(e), objs = xu32(e + 8u);
        Group *g = &s_grp[i];
        g->n = xs16(e + 4u); g->whole = xs16(e + 6u); g->fade = xs16(e + 0xCu);
        if (g->n <= 0 || !xa(pcs, (uint32_t)g->n * 0x44u) || !xa(objs, (uint32_t)g->n * 2u)) { g->n = 0; continue; }
        g->pc = (Piece *)calloc((size_t)g->n, sizeof(Piece));
        g->obj = (int16_t *)calloc((size_t)g->n, sizeof(int16_t));
        if (!g->pc || !g->obj) return 0;
        for (k = 0; k < g->n; k++) {
            doa2u_xbe_read(pcs + (uint32_t)k * 0x44u, g->pc[k].p, 0x40u);
            g->pc[k].on = xu8(pcs + (uint32_t)k * 0x44u + 0x40u);
            g->obj[k] = xs16(objs + (uint32_t)k * 2u);
        }
    }
    return 1;
}
/* GreatWall_ApplyGroundArea8 0x143340 sets Ground::OtherData (0xE0D668) too:
 * the pool's ground, read for its floor 10 (the TID 8 landing's splash) */
static void other_store(void *ctx, uint32_t va, uint32_t v)
{
    uint32_t *b = (uint32_t *)ctx;
    if (va >= 0xE0D668u && va < 0xE0D668u + 36u) { b[(va - 0xE0D668u) / 4u] = v; b[9] |= 1u << ((va - 0xE0D668u) / 4u); }
}
static void other_boot(void)
{
    uint32_t b[10] = { 0 };
    const D2SGround *g = doa2u_stage_ground(D2S_GREATWALL);
    s_other_ok = 0;
    if (!g || !doa2u_xbe_replay(0x143340u, 0x172u, other_store, b) || b[9] != 0x1FFu) return;
    s_other.cell = d2s_u2f(b[0]); s_other.hscale = d2s_u2f(b[1]); s_other.ref_y = d2s_u2f(b[2]);
    s_other.min_x = d2s_u2f(b[3]); s_other.min_z = d2s_u2f(b[4]); s_other.max_x = d2s_u2f(b[5]); s_other.max_z = d2s_u2f(b[6]);
    s_other.count_x = b[7]; s_other.count_z = b[8];
    s_other_ok = s_other.cell > 0.0f && s_other.count_x && s_other.count_z;
}
/* GetFloorTypeAtXZ(&OtherData, x, z): 15 outside it */
static int other_floor(float x, float z)
{
    uint32_t ix, iz;
    if (!s_other_ok || !s_other_grid || x < s_other.min_x || x > s_other.max_x || z < s_other.min_z || z > s_other.max_z) return 15;
    ix = (uint32_t)((x - s_other.min_x) / s_other.cell); iz = (uint32_t)((z - s_other.min_z) / s_other.cell);
    if (ix >= s_other.count_x || iz >= s_other.count_z) return 15;
    return MEM16(s_other_grid + (ix * s_other.count_z + iz) * 2u) >> 12;
}

/* ── load: the converted dat's break records and their walls ─────────── */
/* DOA2U wall w of area a -> its converted pieces (the converter writes each
 * DOA2U wall as one definition or, cut, as pieces chained through vertices
 * after DOA2U's): first piece, count, the segment's ends */
static int wall_pieces(int a, int w, int *first, float *pa, float *pb)
{
    const D2SGround *g = doa2u_stage_ground(D2S_GREATWALL);
    int k = doa2u_stage_area_section(D2S_GREATWALL, a);
    uint32_t sec, verts, defs, end, nd, nw, nv, i, idx = 0;
    if (!g || k < 0 || !(sec = d2s_fx_dat_section((unsigned)k))) return 0;
    verts = sec + MEM32(sec + 4u); defs = sec + MEM32(sec + 8u); end = sec + MEM32(sec + 0xCu);
    if (defs < verts || end < defs) return 0;
    nd = (end - defs) / 8u; nw = g[a].walls;
    if (nd < nw || (defs - verts) / 8u < nd - nw) return 0;
    nv = (defs - verts) / 8u - (nd - nw);
    for (i = 0; i < nw && idx < nd; i++) {
        uint32_t start = idx, va, vb;
        while (idx < nd && MEM16(defs + idx * 8u + 2u) >= nv) idx++;
        if (idx >= nd) return 0;
        idx++;
        if ((int)i != w) continue;
        va = MEM16(defs + start * 8u); vb = MEM16(defs + (idx - 1u) * 8u + 2u);
        if (va >= nv || vb >= nv) return 0;
        pa[0] = MEMF(verts + va * 8u); pa[1] = MEMF(verts + va * 8u + 4u);
        pb[0] = MEMF(verts + vb * 8u); pb[1] = MEMF(verts + vb * 8u + 4u);
        *first = (int)start;
        return (int)(idx - start);
    }
    return 0;
}
/* GreatWall_LoadParseDataTables 0x1C77E0: section 9 by area */
static void breaks_load(void)
{
    uint32_t sec = d2s_fx_dat_section(9), p;
    int a, i;
    s_nbrk = 0;
    if (!sec) return;
    p = sec;
    for (a = 0; a < D2S_AREAS; a++) {
        uint32_t n = MEM32(p);
        p += 4u;
        s_brk_at[a] = s_nbrk; s_brk_n[a] = 0;
        for (i = 0; i < (int)n && n < 64u; i++, p += 0x18u) {
            Brk *b = &s_brk[s_nbrk];
            if (s_nbrk >= N_BRK) continue;
            memset(b, 0, sizeof *b);
            b->c[0] = MEMF(p); b->c[1] = MEMF(p + 4u); b->c[2] = MEMF(p + 8u);
            b->group = (int16_t)MEM16(p + 0x10u); b->wall = (int16_t)MEM16(p + 0x12u);
            b->area = (uint8_t)a;
            b->n = wall_pieces(a, b->wall, &b->first, b->a, b->b);
            s_nbrk++; s_brk_n[a]++;
        }
    }
    if (d2s_test()) {
        fprintf(stderr, TAG " %d breakable battlements:", s_nbrk);
        for (i = 0; i < s_nbrk; i++) fprintf(stderr, " a%u w%d g%d (%d pieces)", s_brk[i].area, s_brk[i].wall, s_brk[i].group, s_brk[i].n);
        fprintf(stderr, "\n");
        fflush(stderr);
    }
}

/* ── particles (GreatWall_ParticlePools: 60 x 0x34) ───────────────────── */
static void parts_reset(void)   /* GreatWall_ResetParticlePool 0x1C70B0 */
{
    int i;
    memset(s_part, 0, sizeof s_part);
    for (i = 0; i < N_PARTS; i++) { s_part[i].scale = 1.0f; s_part[i].life = -1; }
    s_nparts = 0;
}
/* GreatWall_SpawnParticleBurst 0x1C7480: n - 3 chips and 3 shards from the
 * pool's start, the count set to n */
static void parts_burst(int n, const float *dir, const float *pos, float k)
{
    float d[3], l;
    int i, j = 0;
    parts_reset();
    if (n > N_PARTS) n = N_PARTS;
    s_nparts = n;
    l = sqrtf(dir[0] * dir[0] + dir[1] * dir[1] + dir[2] * dir[2]);
    for (i = 0; i < 3; i++) d[i] = l > 0.0f ? dir[i] * (0.25f / l) : 0.0f;
    for (i = 0; i < n - 3 && j < N_PARTS; i++, j++) {
        Part *q = &s_part[j];
        float r = (rnd() * 0.75f + 0.25f) * k;
        int a = (int)((d2s_fx_rand() & 0x7FFFu) << 1);
        q->pos[0] = d2s_fx_cos16(a) * r + pos[0] + d[0];
        q->pos[1] = d2s_fx_cos16((int)((d2s_fx_rand() & 0x7FFFu) << 1)) * 0.5f + pos[1];
        q->pos[2] = d2s_fx_sin16(a) * r + pos[2] + d[2];
        q->vel[0] = ((rnd() - 0.5f) + d[0]) * 0.125f;
        q->vel[1] = (rnd() * 0.75f + 0.25f) * d[1] * 0.25f;
        q->vel[2] = ((rnd() - 0.5f) + d[2]) * 0.125f;
        q->rx = rnd() * 60.0f; q->ry = rnd() * 20.0f;
        q->srx = rnd() * 2.5f + 0.5f; q->sry = rnd() * 2.5f + 0.5f;
        q->scale = 1.0f; q->alpha = 1.0f; q->life = 0x154; q->bounce = 0;
        q->kind = (int8_t)(d2s_fx_rand() & 3u);
    }
    for (i = 0; i < 3 && j < N_PARTS; i++, j++) {
        Part *q = &s_part[j];
        q->pos[0] = pos[0] - rnd() * d[0]; q->pos[1] = pos[1] - rnd() * d[1]; q->pos[2] = pos[2] - rnd() * d[2];
        q->vel[0] = d[0] * -0.04f; q->vel[1] = 0.0f; q->vel[2] = d[2] * -0.04f;
        q->rx = rnd() * 3.0f;
        q->srx = rnd() * 0.5f + 0.25f;
        q->ry = rnd() * 0.25f + 0.75f;
        q->sry = d2s_u2f(0x3F847AE1u); q->scale = d2s_u2f(0x3F847AE1u);   /* 1.035 (the code's own constant) */
        q->alpha = 1.0f; q->life = 0x154; q->bounce = 0; q->kind = 4;
    }
}
/* GreatWall_SpawnParticles 0x1C8C00: up to n chips in free slots; the stair
 * area's loop SE starts with the first */
static void parts_spawn(const float *dir, const float *pos, float spread, float size, int16_t life, int n)
{
    int i, made = 0;
    for (i = 0; i < N_PARTS && made < n; i++) {
        Part *q = &s_part[i];
        float r;
        int a;
        if (q->life >= 0) continue;
        r = (rnd() * 0.75f + 0.25f) * spread;
        a = (int)((d2s_fx_rand() & 0x7FFFu) << 1);
        q->pos[0] = d2s_fx_cos16(a) * r + pos[0] + dir[0];
        q->pos[1] = d2s_fx_cos16((int)((d2s_fx_rand() & 0x7FFFu) << 1)) * r + pos[1];
        q->pos[2] = d2s_fx_sin16(a) * r + pos[2] + dir[2];
        q->vel[0] = ((rnd() - 0.5f) + 0.25f) * dir[0];
        q->vel[1] = (rnd() * 0.75f + 0.25f) * dir[1];
        q->vel[2] = ((rnd() - 0.5f) + 0.25f) * dir[2];
        q->rx = rnd() * 60.0f; q->ry = rnd() * 20.0f;
        q->srx = rnd() * 2.5f + 0.5f; q->sry = rnd() * 2.5f + 0.5f;
        q->scale = (rnd() * 0.75f + 0.25f) * size;
        q->alpha = 1.0f; q->life = life; q->bounce = 0;
        q->kind = (int8_t)(d2s_fx_rand() & 3u);
        made++;
    }
    if (s_nparts == 0) {
        uint32_t rec = s_area == 1 ? 0x1A9u : (s_area == 3 || s_area == 5) ? 0x1AAu : s_area == 7 ? 0x1A8u : 0u;
        if (rec) d2s_se_trigger(rec, NULL);   /* FUN_0026A770(1, rec) */
    }
    s_nparts += made;
}
static void part_kill(Part *q) { q->life = -1; s_nparts--; }
/* ProcessGreatWallChipParticle 0x1C88F0 (kinds 0-3) */
static void chip_step(Part *q, float st)
{
    float g;
    int fl;
    q->pos[0] += q->vel[0] * st; q->pos[1] += q->vel[1] * st; q->pos[2] += q->vel[2] * st;
    q->vel[1] -= st * 0.00272f;
    q->rx += q->srx * st; q->ry += q->sry * st;
    q->life = (int16_t)(q->life - (int16_t)(int)st);
    fl = doa2u_stage_floor_type(D2S_GREATWALL, s_area, q->pos[0], q->pos[2]);
    if (q->bounce < 0 || fl > 0xE) {
        float ref = doa2u_stage_ground(D2S_GREATWALL) ? doa2u_stage_ground(D2S_GREATWALL)[s_area].ref_y : 0.0f;
        if (q->life < 300) q->bounce = -1;
        if (q->pos[1] < ref - 10.0f) { part_kill(q); return; }
    } else if (q->vel[1] < 0.0f && (g = d2s_ground_height(q->pos[0], q->pos[2]) + 0.015f) > q->pos[1]) {
        q->pos[1] = g;
        if (!(d2s_replay() && st < 0.0f)) {
            if (q->bounce < 3) { q->vel[1] *= -0.5f; q->vel[0] *= 0.85f; q->vel[2] *= 0.85f; }
            else if (q->bounce < 11) { q->vel[1] *= -0.125f; q->vel[0] *= 0.5f; q->vel[2] *= 0.5f; }
            else { q->vel[0] = q->vel[1] = q->vel[2] = 0.0f; q->srx = q->sry = 0.0f; }
            q->srx *= 0.5f; q->sry *= 0.5f;
            q->bounce++;
        } else {   /* played backwards */
            if (q->bounce < 3) { q->vel[1] *= -2.0f; q->vel[0] *= 1.1764705f; q->vel[2] *= 1.1764705f; }
            else { q->vel[1] *= -8.0f; q->vel[0] *= 2.0f; q->vel[2] *= 2.0f; }
            q->srx *= 2.0f; q->sry *= 2.0f;
            q->bounce--;
        }
    }
    if (q->life < 0x28) {
        q->alpha -= st * 0.025f;
        if (q->alpha < 0.0f || q->life < 1) part_kill(q);
    }
}
/* ProcessGreatWallShardParticle 0x1C71F0 (kind 4) */
static void shard_step(Part *q, float st)
{
    const D2SGround *g = doa2u_stage_ground(D2S_GREATWALL);
    float a;
    q->pos[0] += q->vel[0] * st; q->pos[1] += q->vel[1] * st; q->pos[2] += q->vel[2] * st;
    q->rx += q->srx;
    q->vel[1] -= st * 0.00126f;
    if (q->ry < 5.0f) q->ry *= q->sry;
    if (g && q->pos[1] < g[s_area].ref_y - 10.0f) { part_kill(q); return; }
    a = q->alpha * 0.99f;
    q->alpha = a;
    if (a < 0.05f) part_kill(q);
}
static void parts_update(void)   /* GreatWall_UpdateParticlePool 0x1C7130 (its reset: the caller) */
{
    float st = d2s_time_step();
    int i;
    if (!s_nparts) return;
    for (i = 0; i < N_PARTS; i++) {
        if (s_part[i].life < 0) continue;
        if (s_part[i].kind == 4) shard_step(&s_part[i], st); else chip_step(&s_part[i], st);
    }
    if (s_nparts < 0) s_nparts = 0;
}
static void parts_draw(void)     /* GreatWall_DrawParticles 0x1C72E0: DrawGreatWallChipParticle 0x1C7330 / ...ShardParticle 0x1C73F0 */
{
    int i;
    if (!s_nparts) return;
    for (i = 0; i < N_PARTS; i++) {
        const Part *q = &s_part[i];
        uint32_t obj;
        if (q->life < 0 || q->kind < 0 || q->kind > 4 || s_kind_obj[(int)q->kind] < 0) continue;
        obj = (uint32_t)s_kind_obj[(int)q->kind];
        d2s_w = d2s_world;
        d2s_w_translate(q->pos[0], q->pos[1], q->pos[2]);
        if (q->kind == 4) {
            D2SMat t;
            m_mul(&s_bb, &d2s_w, &t);   /* MultiplyWorkMatrixRH(0xE31150) */
            d2s_w = t;
            d2s_w_rot_x(ang16(q->rx));
            d2s_w_scale3(q->ry, q->ry, 1.0f);
            d2s_draw_alpha(obj, q->alpha);
        } else {
            d2s_w_rot_y(ang16(q->ry));
            d2s_w_rot_x(ang16(q->rx));
            d2s_w_scale(q->scale);
            if (q->alpha >= 1.0f) d2s_draw_opaque(obj); else d2s_draw_alpha(obj, q->alpha);
        }
    }
}

/* ── break groups (0x16 at 0x73C198) ──────────────────────────────────── */
static void group_reset(Group *g)   /* GreatWall_ResetBreakGroups 0x1C6B90, one group */
{
    int k;
    g->state = 0;
    for (k = 0; k < g->n; k++) {
        float *p = g->pc[k].p;
        p[3] = p[4] = p[5] = p[6] = p[7] = p[8] = 0.0f;
        p[12] = p[13] = p[14] = p[15] = 0.0f;
    }
}
static void group_start(int gi, const float *dir)   /* GreatWall_StartBreakGroup 0x1C6EE0 */
{
    Group *g;
    int k;
    if (gi < 0 || gi >= N_GROUPS || (g = &s_grp[gi])->state != 0) return;
    g->state = 1;
    for (k = 0; k < g->n; k++) {
        float *p = g->pc[k].p, r = rnd() * 0.75f + 0.25f;
        p[6] = r * dir[0]; p[7] = dir[1] * r * 0.125f; p[8] = dir[2] * r;
        p[3] = p[4] = p[5] = 0.0f;
        p[12] = p[13] = 0.0f;
        p[14] = (rnd() + 1.0f) * 0.5f;
        p[15] = rnd() + 1.0f;
    }
}
static void groups_update(void)   /* GreatWall_UpdateBreakGroups 0x1C6C00 */
{
    const D2SGround *gd = doa2u_stage_ground(D2S_GREATWALL);
    float st = d2s_time_step(), ref = gd ? gd[s_area].ref_y : 0.0f;
    int i, k;
    for (i = 0; i < N_GROUPS; i++) {
        Group *g = &s_grp[i];
        int moving = 0;
        if (g->state != 1) continue;
        for (k = 0; k < g->n; k++) {
            float *p = g->pc[k].p;
            if (!g->pc[k].on || ref - 10.0f > p[4] + p[1]) continue;
            p[3] += p[6] * st; p[4] += p[7] * st; p[5] += p[8] * st;
            p[7] -= st * 0.00272f;
            p[12] += p[14] * st; p[13] += p[15] * st;
            moving++;
        }
        if (!moving) g->state = 2;
    }
}
static void groups_draw(void)   /* GreatWall_DrawBreakGroups 0x1C6D30 */
{
    int i, k;
    for (i = 0; i < N_GROUPS; i++) {
        const Group *g = &s_grp[i];
        float a = fade_a(g->fade);
        if (g->state == 0) {
            if (g->whole < 0) continue;
            at_base();
            if (a < 1.0f) d2s_draw_alpha((uint32_t)g->whole, a); else d2s_draw_opaque((uint32_t)g->whole);
        } else if (g->state == 1) {
            for (k = 0; k < g->n; k++) {
                const float *p = g->pc[k].p;
                if (!g->pc[k].on || g->obj[k] < 0) continue;
                at_base();
                d2s_w_translate(p[3] + p[0], p[4] + p[1], p[5] + p[2]);
                d2s_w_rot_z(ang16(p[13] + p[11]));
                d2s_w_rot_y(ang16(p[12] + p[10]));
                d2s_w_rot_x(ang16(p[9]));
                if (a < 1.0f) d2s_draw_alpha((uint32_t)g->obj[k], a); else d2s_draw_opaque((uint32_t)g->obj[k]);
            }
        }
    }
}

/* ── the breaks ────────────────────────────────────────────────────────── */
/* GreatWall_SelectWallSplatSegment 0x1C93B0: the area's record whose
 * segment spans the fighter (the least dot product of the directions to its
 * ends, <= 0), else the one with the nearest end. DOA2U measures from the
 * wall-hit point 0xDF3BC8; DOA3's fighter position here. */
static void break_select(int f)
{
    float p[3], best = 1.0f, bd = 100000.0f;
    int i, k = -1, n = s_brk_n[s_area], at = s_brk_at[s_area];
    player_pos(f, p);
    for (i = 0; i < n; i++) {
        const Brk *b = &s_brk[at + i];
        float ax = b->a[0] - p[0], az = b->a[1] - p[2], bx = b->b[0] - p[0], bz = b->b[1] - p[2];
        float la = sqrtf(ax * ax + az * az), lb = sqrtf(bx * bx + bz * bz), d;
        if (b->n <= 0) continue;
        d = la > 0.0f && lb > 0.0f ? (ax * bx + az * bz) / (la * lb) : 1.0f;
        if (d < best) { best = d; k = i; if (d == -1.0f) break; }
    }
    if (k < 0 || best > 0.0f) {
        k = -1;
        for (i = 0; i < n; i++) {
            const Brk *b = &s_brk[at + i];
            float la = sqrtf((b->a[0] - p[0]) * (b->a[0] - p[0]) + (b->a[1] - p[2]) * (b->a[1] - p[2]));
            float lb = sqrtf((b->b[0] - p[0]) * (b->b[0] - p[0]) + (b->b[1] - p[2]) * (b->b[1] - p[2]));
            if (b->n <= 0) continue;
            if (la < bd) { bd = la; k = i; }
            if (lb < bd) { bd = lb; k = i; }
        }
    }
    if (k >= 0) { s_pend_f = f; s_pend_k = k; }
}
/* the visible half of a break: its group falls apart, the burst along the push */
static void break_fx(Brk *b, int f, int se)
{
    float mid[4], dir[3], p0[3], p1[3], bp[3], l;
    player_pos(f, p0); player_pos(f ^ 1, p1);   /* GreatWall_GetFighterPushDir 0x1C8EB0: from the other fighter, 0.1 long */
    dir[0] = p0[0] - p1[0]; dir[1] = p0[1] - p1[1]; dir[2] = p0[2] - p1[2];
    l = sqrtf(dir[0] * dir[0] + dir[1] * dir[1] + dir[2] * dir[2]);
    if (l > 0.0f) { dir[0] *= 0.1f / l; dir[1] *= 0.1f / l; dir[2] *= 0.1f / l; }
    bone0(f, bp);
    mid[0] = (b->a[0] + b->b[0]) * 0.5f; mid[1] = bp[1]; mid[2] = (b->a[1] + b->b[1]) * 0.5f; mid[3] = 0.0f;
    group_start(b->group, dir);
    parts_burst(0x19, dir, mid, 0.25f);
    if (se) d2s_se_trigger(SE_BREAK, mid);
}
/* GreatWall_ProcessPendingBreak 0x1C9240. DOA2U lowers the wall's two
 * vertices by 1.0 (a full battlement becomes a low one); DOA3's walls have
 * no height: its converted pieces become DOA3's low wall 0x14 (restored at
 * the round's reset by the core) */
static void break_pending(void)
{
    Brk *b;
    int k, f = s_pend_f;
    if ((f != 0 && f != 1) || s_pend_k < 0 || s_pend_k >= s_brk_n[s_area]) return;
    s_pend_f = 2;
    b = &s_brk[s_brk_at[s_area] + s_pend_k];
    if (b->broken) return;
    b->broken = 1;
    for (k = 0; k < b->n; k++) d2s_wall_set_type(b->first + k, 0x14u);
    break_fx(b, f, 1);
    if (d2s_test()) { fprintf(stderr, TAG " battlement %d of area %d broken by fighter %d (group %d, %d pieces from %d)\n", s_pend_k, s_area, f, b->group, b->n, b->first); fflush(stderr); }
}

/* ── sway (9 at 0x73C340) and the flags (0x1A at 0x73C588) ───────────── */
static int32_t fixed_atan2(float y, float x) { return (int32_t)(atan2f(y, x) * 10430.378f); }   /* Core::Math::Trig::FixedAtan2 0x2836C0 */
static void sway_blend(Sway *w, float k)
{
    int32_t a = (int32_t)(d2s_fx_sin16((int32_t)(w->phase * 182.04445f)) * w->amp * 182.04445f);
    float c = d2s_fx_cos16(a), s = d2s_fx_sin16(a);
    w->dir[0] = c * w->base[0] - s * w->base[1];
    w->dir[1] = c * w->base[1] + s * w->base[0];
    w->dir[0] = (1.0f - k) * s_wind.dir[0] + w->dir[0] * k;
    w->dir[1] = w->dir[1] * k + (1.0f - k) * s_wind.dir[1];
    w->angle = fixed_atan2(0.0f - w->dir[0], 0.0f - w->dir[1]);
}
static void wind_dir(uint32_t a)
{
    float c = d2s_fx_cos16((int32_t)a), s = d2s_fx_sin16((int32_t)a);
    s_wind.dir[0] = s_wind.base[0] * c - s_wind.base[1] * s;
    s_wind.dir[1] = s_wind.base[0] * s + s_wind.base[1] * c;
}
static void sway_init(void)   /* GreatWall_InitSwayObjects 0x1C7A70 */
{
    int i;
    s_wind.phase = rnd() * 360.0f;
    s_wind.t = 0;
    s_wind.swing = (int32_t)(d2s_fx_sin16((int32_t)(s_wind.phase * 182.04445f)) * s_wind.amp * 182.04445f);
    s_wind.extra = 0; s_wind.timer = -1;
    wind_dir((uint32_t)s_wind.swing);
    for (i = 0; i < N_SWAY; i++) {
        Sway *w = &s_sway[i];
        w->phase = rnd() * 360.0f;
        w->ph = w->ph0;
        w->w = (d2s_fx_sin16(w->ph0) + 1.0f) * 0.5f;
        sway_blend(w, w->w);
    }
}
static void sway_update(int reset)   /* GreatWall_UpdateSwayObjects 0x1C7C60 */
{
    float st = d2s_time_step();
    int i, to5;
    if (reset) { s_wind.extra = 0; s_wind.timer = -1; }
    if (!s_live) return;
    s_wind.phase += s_wind.speed * st;
    s_wind.t += (int32_t)(st * 182.04445f);
    s_wind.swing = (int32_t)(d2s_fx_sin16((int32_t)(s_wind.phase * 182.04445f)) * s_wind.amp * 182.04445f);
    /* the transition to TransitionID 5: an extra 35-degree swing (a cosine over a turn) */
    to5 = MEM8(A_TIER_DONE) != 0 && d2s_tid(D2S_GREATWALL) == 5 && s_tid_seen != 5;
    if (to5) s_wind.timer = 0;
    if (to5 || s_wind.timer >= 0) {
        s_wind.timer += (int32_t)(st * 182.04445f);
        if (s_wind.timer >= 0 && s_wind.timer < 0x10000) s_wind.extra = (int32_t)((35.0f - d2s_fx_cos16(s_wind.timer) * 35.0f) * 182.04445f);
        else { s_wind.extra = 0; s_wind.timer = -1; }
    } else { s_wind.extra = 0; s_wind.timer = -1; }
    wind_dir((uint32_t)(s_wind.swing + s_wind.extra) & 0xFFFFu);
    for (i = 0; i < N_SWAY; i++) {
        Sway *w = &s_sway[i];
        float k;
        w->phase += w->speed * st;
        w->ph += (int32_t)((rnd() * 0.01f + 0.01f) * 182.04445f);
        w->w = (d2s_fx_sin16(w->ph & 0xFFFF) + 1.0f) * 0.5f;
        k = w->w;
        if (s_wind.timer >= 0) k = (d2s_fx_cos16(s_wind.timer) + 1.0f) * 0.5f * w->w;
        sway_blend(w, k);
    }
}
static void anim_place(void)
{
    int i, k;
    for (i = 0; i < N_ANIM; i++) {
        s_anim[i].slot = -1;
        for (k = 0; k < 5; k++) if (s_place[s_area][k] == i) { s_anim[i].slot = (int16_t)(k < 4 ? k : 4); break; }
    }
}
static void anim_init(void)   /* GreatWall_InitAnimatedProps 0x1C7F50 (g_bFramesPerSecond: DOA3's 60) */
{
    int i;
    for (i = 0; i < N_ANIM; i++) {
        Anim *a = &s_anim[i];
        a->state = 2;
        a->phase = (int32_t)((d2s_fx_rand() & 0x7FFFu) << 1);
        a->count = (int16_t)(((int)d2s_fx_rand() % (60 * 20)) * i / 0x1A);
        a->dur = 60 * 20;
    }
    anim_place();
    for (i = 0; i < N_FLIP; i++) if (s_flip[i] >= 0) d2s_fx_render_flags(d2s_obj_at((uint32_t)s_flip[i]), 2, 1);
}
static void anim_update(int tid_changed)   /* GreatWall_UpdateAnimatedProps 0x1C8040 */
{
    int i;
    if (tid_changed) anim_place();
    if (!s_live) return;
    for (i = 0; i < N_ANIM; i++) {
        Anim *a = &s_anim[i];
        a->count++;
        a->phase += (int32_t)(d2s_fx_rand() % 9u) + 0x1B;
        if (a->dur > a->count) continue;
        switch (a->state) {
        case 0: a->count = 0; a->dur = 0x28; a->state = 1; break;
        case 1: case 3: a->count = 0; a->dur = 60 * 20; a->state = (uint8_t)((a->state + 1) & 3); break;
        case 2: a->count = 0; a->dur = 60 * 20; a->state = 2; break;
        default: break;
        }
    }
}
static void anim_draw(void)   /* GreatWall_DrawAnimatedProps 0x1C8170 */
{
    int i;
    int32_t obj = -1;   /* DOA2U keeps the last object for a flag not in state 2 */
    for (i = 0; i < N_ANIM; i++) {
        const Anim *a = &s_anim[i];
        float al, b;
        if (a->state == 2) obj = s_flip[(a->count % N_FLIP + N_FLIP) % N_FLIP];
        if (obj < 0) continue;
        at_base();
        d2s_w_translate(a->pos[0], a->pos[1], a->pos[2]);
        d2s_w_rot_y((uint32_t)s_sway[(int)a->sway].angle & 0xFFFFu);
        al = fade_a(a->fade);
        b = a->slot < 0 ? 1.0f : fade_a(a->slot + 8);
        if (b <= al) al = b;
        if (al < 1.0f) d2s_draw_alpha((uint32_t)obj, al); else d2s_draw_opaque((uint32_t)obj);
    }
}

/* ── occlusion fades (GreatWall_UpdateOcclusionFades 0x1C84E0) ────────── */
static int special_cam(void)   /* GreatWall_IsSpecialCamOrOddSubStage 0x1C6930: camera states 6 / 0x1B (the transition's: DOA3's transition on) or a stair area */
{
    return (d2s_replay() ? MEM8(A_TIER_DONE) != 0 : d2s_fall_shot()) || (s_area & 1);
}
static void fades_update(void)
{
    uint32_t sec = d2s_fx_dat_section(10), n;
    float rate = d2s_camera_cut() ? 1.0f : 0.1f, fp[2][3];
    int use[2], f, i, sp = special_cam();
    if (!sec) return;
    n = MEM32(sec + 0x10u);
    for (f = 0; f < 2; f++) {
        if (!d2s_fighter_shown(f)) { fp[f][0] = 0.0f; fp[f][1] = 1.0f; fp[f][2] = 0.0f; use[f] = 0; continue; }
        bone0(f, fp[f]);
        /* a platform's fighter outside the ground (DOA2U: floor over 14 and
         * behind its wall, FindNearestWallForFighter) is left out */
        use[f] = !(!(s_area & 1) && doa2u_stage_floor_type(D2S_GREATWALL, s_area, fp[f][0], fp[f][2]) > 0xE);
    }
    if (!use[0] && !use[1] && d2s_fighter_shown(0) && d2s_fighter_shown(1)) use[0] = use[1] = 1;
    for (i = 0; i < N_FADES; i++) {
        Fade *e = &s_fade[i];
        D2SMat m = s_base;
        float a;
        int test;
        if (i >= 8 && i <= 12) {   /* the flags' boxes follow the flag placed in the area */
            int32_t p = s_place[s_area][i - 8];
            if (p < 0 || p >= N_ANIM) { e->a = 1.0f; e->hidden = 1; continue; }
            d2s_w = s_base;
            d2s_w_translate(s_anim[p].pos[0], s_anim[p].pos[1], s_anim[p].pos[2]);
            d2s_w_rot_y((uint32_t)s_sway[(int)s_anim[p].sway].angle & 0xFFFFu);
            m = d2s_w;
        }
        e->hidden = 1;
        if (sp) test = e->mode != 2;
        else if (e->mode == 1) test = 0;
        else test = e->area < 0 || e->area == s_area;
        if (!test || e->occ < 0 || (uint32_t)e->occ >= n) { e->a = 1.0f; continue; }
        e->hidden = (uint8_t)d2s_occluder_clear(sec + MEM32(sec + 0x14u + (uint32_t)e->occ * 4u), &m, (const float (*)[3])fp, use);
        a = e->a + (e->hidden ? rate : -rate);
        e->a = a > 1.0f ? 1.0f : a < e->min ? e->min : a;
    }
    d2s_w = s_base;
}

/* ── the scenery ───────────────────────────────────────────────────────── */
static void draw_fade_list(const FadeObj *l, int n)   /* GreatWall_DrawFadeObjectList 0x1C6980 / 2 0x1C69F0 */
{
    int i;
    at_base();
    for (i = 0; i < n; i++) {
        float a = fade_a(l[i].fade);
        if (l[i].obj < 0) continue;
        if (l[i].fade < 0 || a >= 1.0f) d2s_draw_opaque((uint32_t)l[i].obj); else d2s_draw_alpha((uint32_t)l[i].obj, a);
    }
}
static void draw_prop_groups(void)   /* GreatWall_DrawPropGroups 0x1C8380 */
{
    int i, k;
    for (i = 0; i < N_PROP_GROUPS; i++) {
        const PropGroup *g = &s_pg[i];
        if (g->obj < 0) continue;
        for (k = 0; k < g->n; k++) {
            float a = fade_a(g->r[k].fade);
            at_base();
            d2s_w_translate(g->r[k].x, g->r[k].y, g->r[k].z);
            d2s_w_rot_y((uint32_t)g->r[k].rot & 0xFFFFu);
            if (!g->faded || g->r[k].fade < 0 || a >= 1.0f) d2s_draw_opaque((uint32_t)g->obj); else d2s_draw_alpha((uint32_t)g->obj, a);
        }
    }
    at_base();
}
static void draw_repeated(void)   /* GreatWall_DrawRepeatedProps 0x1C8260 */
{
    int i;
    for (i = 0; i < N_REPEAT1; i++) {
        float a = fade_a(s_rep1[i].fade);
        at_base();
        d2s_w_translate(s_rep1[i].p[0], s_rep1[i].p[1], s_rep1[i].p[2]);
        if (s_rep1[i].fade < 0 || a >= 1.0f) d2s_draw_opaque(O_REPEAT1); else d2s_draw_alpha(O_REPEAT1, a);
    }
    for (i = 0; i < N_REPEAT2; i++) {
        float a = fade_a(s_rep2[i].fade);
        at_base();
        d2s_w_translate(s_rep2[i].p[0], s_rep2[i].p[1], s_rep2[i].p[2]);
        d2s_w_rot_z((uint32_t)s_rep2[i].rz & 0xFFFFu);
        d2s_w_rot_y((uint32_t)s_rep2[i].ry & 0xFFFFu);
        d2s_w_rot_x((uint32_t)s_rep2[i].rx & 0xFFFFu);
        if (s_rep2[i].fade < 0 || a >= 1.0f) d2s_draw_opaque(O_REPEAT2); else d2s_draw_alpha(O_REPEAT2, a);
    }
    at_base();
}
/* GreatWall_DrawInstancedProps 0x1C6A60: unfaded, the two parts (0x288C00
 * 0x702) and the instanced one at the same place (0x287DD0); faded, all
 * three at the fade's alpha */
static void draw_instanced(void)
{
    int i;
    for (i = 0; i < N_INST; i++) {
        float a = fade_a(s_inst[i].fade);
        at_base();
        d2s_w_translate(s_inst[i].p[0], s_inst[i].p[1], s_inst[i].p[2]);
        d2s_w_rot_z((uint32_t)s_inst[i].rz & 0xFFFFu);
        d2s_w_rot_y((uint32_t)s_inst[i].ry & 0xFFFFu);
        d2s_w_rot_x((uint32_t)s_inst[i].rx & 0xFFFFu);
        if (s_inst[i].fade < 0 || a >= 1.0f) { d2s_draw_opaque(O_INST_A); d2s_draw_opaque(O_INST_B); d2s_draw_opaque(O_INST_C); }
        else { d2s_draw_alpha(O_INST_A, a); d2s_draw_alpha(O_INST_B, a); d2s_draw_alpha(O_INST_C, a); }
    }
    at_base();
}

/* ── the stair dust and the transition events ─────────────────────────── */
/* GreatWall_SpawnBoneGroundParticles 0x1C96A0 (stair areas): one of the
 * listed bones of the followed fighter within 0.2 of the ground kicks up
 * dust and chips, then waits (3 or 6 frames) */
static void bone_dust(int tid_changed)
{
    int i, f = s_victim > 1 ? 0 : s_victim;
    if (!(s_area & 1)) return;
    if (tid_changed) memset(s_dust_cool, 0, sizeof s_dust_cool);
    for (i = 0; i < 4; i++) {
        float p[3], v[3];
        int b = s_dust_bones[i];
        if (s_dust_cool[i]) { s_dust_cool[i]--; continue; }
        if (b < 0) continue;
        d2s_bone_pos(f, b, p);
        if (p[1] - d2s_ground_height(p[0], p[2]) >= 0.2f) continue;
        v[0] = 0.0f; v[1] = (rnd() + 1.0f) * 0.001f; v[2] = 0.0f;
        if (b == 1 || b == 2) d2s_fx_emit_spawn_default(p, v, 3.0f);
        if (b != 1 && b != 2 && b != 7 && b != 0xD) continue;
        v[0] = (rnd() - 0.5f) * 0.3f; v[1] = 0.025f; v[2] = (rnd() - 0.5f) * 0.3f;
        if (b == 2) { parts_spawn(v, p, 0.3f, 0.75f, 0x3C, (int)(d2s_fx_rand() & 3u) + 3); s_dust_cool[i] = 6; }
        else { parts_spawn(v, p, 0.15f, b == 1 ? 0.25f : 0.5f, 0x3C, (int)(d2s_fx_rand() & 3u) + 1); s_dust_cool[i] = 3; }
        return;   /* one a frame */
    }
}
/* the TID 8 landing (DOA2U's FUN_001021E0 -> 0x187, dust and the pool's splash) */
static void land_tid8(int f)
{
    float b0[3], p[4], v[3];
    int i, n;
    bone0(f, b0);
    p[0] = b0[0]; p[1] = b0[1]; p[2] = b0[2]; p[3] = 0.0f;
    d2s_se_trigger(SE_TID8_LAND, p);
    v[0] = v[1] = v[2] = 0.0f;
    for (i = 0; i < 10; i++) {
        float q[3];
        if (s_land_bones[i] < 0) continue;
        d2s_bone_pos(f, s_land_bones[i], q);
        if (q[1] >= -19.9f) d2s_fx_emit_spawn_default(q, v, rnd() + 1.0f);
    }
    for (i = 0; i < 6; i++) {   /* a ring of six at y -19.6, 0.5 out */
        int a = (int)((uint32_t)i * 0x3C0000u / 0x168u);
        float q[3], d[3];
        q[0] = d2s_fx_cos16(a) * 0.5f + b0[0]; q[1] = -19.6f; q[2] = d2s_fx_sin16(a) * 0.5f + b0[2];
        d[0] = d2s_fx_cos16(a) * 0.5f; d[1] = 0.0f; d[2] = d2s_fx_sin16(a) * 0.5f;
        d2s_fx_emit_spawn_default(q, d, 1.0f);
    }
    for (n = (int)(d2s_fx_rand() & 7u) + 3; n; n--) {   /* the pool's splash: over its floor 10 */
        int a = (int)((d2s_fx_rand() & 0x7FFFu) << 1);
        float r = rnd() * rnd() * 5.0f, q[3], d[3];
        q[0] = d2s_fx_cos16(a) * r + b0[0]; q[1] = -19.6f; q[2] = d2s_fx_sin16(a) * r + b0[2];
        if (other_floor(q[0], q[2]) != 10) continue;
        d[0] = (rnd() - 0.5f) * 0.05f; d[1] = (rnd() - 0.5f) * -0.05f; d[2] = (rnd() - 0.5f) * 0.05f;
        parts_spawn(d, q, 0.0f, rnd() * 0.5f + 0.25f, 0xB4, 1);
    }
}
/* GreatWall_UpdateTransitionEvents 0x1C9AF0: in a stair area the loop
 * follows the tumbler and the other fighter's jump down (its first frame)
 * plays the area's record, which follows it; on a platform the tumble's end
 * (DOA2U's AnimDefs 0x22C0 / 0x22C1) plays 0x1A5 at the tumbler; at
 * TransitionID 8 a landing (DOA3's FallingState LANDED, or the end of a
 * tumble that never left the ground) plays 0x187 and the dust. */
static uint8_t s_was_jump[2], s_was_tumble[2];
static int jumping(int f)   /* IsStageTransitionJumpMove 0x102190 */
{
    uint32_t p = D2S_PLAYERS + (uint32_t)f * 0x68u;
    return MEM8(p + 0x33u) == 1u && MEM16(p + 0x2Eu) == 0x39u;
}
static void events(void)
{
    int f, other = (s_victim > 1 ? 0 : s_victim) ^ 1;
    float p[4];
    uint32_t rec = s_area >= 0 && s_area < D2S_AREAS ? s_se_area[s_area] : 0xFFFFFFFFu;
    p[3] = 0.0f;
    if (s_area & 1) {
        uint32_t loop = s_area == 1 ? 0x1A9u : (s_area == 3 || s_area == 5) ? 0x1AAu : 0x1A8u;
        bone0(s_victim, p);
        d2s_se_move(loop, p);
        if (jumping(other) && rec != 0xFFFFFFFFu) {
            bone0(other, p);
            if (!s_was_jump[other]) d2s_se_trigger(rec, p); else d2s_se_move(rec, p);
        }
    } else if (special_cam() && rec != 0xFFFFFFFFu) {
        bone0(other, p);
        d2s_se_move(rec, p);
    }
    for (f = 0; f < 2; f++) {
        uint8_t st = MEM8(A_FALLING + (uint32_t)f), tum = (uint8_t)d2s_tumbling(f);
        int end = tum == 3 && s_was_tumble[f] != 3;
        if (!(s_area & 1)) {
            bone0(f, p);
            if (end) d2s_se_trigger(SE_LAND, p);
            if ((end || (st == 2 && s_landed[f] != 2 && !tum)) && d2s_tid(D2S_GREATWALL) == 8 && s_land_rec == 0xFF) { s_land_rec = f; land_tid8(f); }
        }
        s_landed[f] = st;
        s_was_tumble[f] = tum;
        s_was_jump[f] = (uint8_t)jumping(f);
    }
}

/* ── load, round ───────────────────────────────────────────────────────── */
static void load_init(void)   /* GreatWall_Lifecycle 1 0x1C9AA0 */
{
    uint32_t sec = d2s_fx_dat_section(11);
    d2s_fx_render_flags(d2s_obj_at(O_DUST_A), 1, 0);   /* GreatWall_LoadSetupParticlePool 0x1C7050 */
    d2s_fx_render_flags(d2s_obj_at(O_DUST_B), 1, 0);
    breaks_load();
    s_other_grid = sec ? sec + MEM32(sec + 0xCu) : 0;   /* Ground::OtherData's grid (entry 3) */
}
static void round_init(void)   /* GreatWall_Init 0x1CA3A0 */
{
    int i;
    s_pend_f = 2; s_pend_k = 0;
    for (i = 0; i < s_nbrk; i++) s_brk[i].broken = 0;   /* GreatWall_RestoreDataTableRecords: the core restores the wall types */
    anim_init();
    for (i = 0; i < N_GROUPS; i++) group_reset(&s_grp[i]);
    parts_reset();
    s_turn = 0;
    d2s_fx_render_flags(d2s_obj_at(O_EFFECT), 1, 0);     /* GreatWall_InitEffectEmitter (its surface: see the doc) */
    sway_init();
    if (s_flare_ok) d2s_fx_flare_reset(&s_flare);       /* ResetLensFlareTests(0) */
    for (i = 0; i < N_FADES; i++) s_fade[i].a = 1.0f;
    d2s_fx_render_flags(d2s_obj_at(O_STATIC), 1, 0);
    d2s_fx_emit_init(O_DUST_A, O_DUST_B, O_DUST_C, 1.0f);   /* PrepareGroundDustPool */
    memset(s_dust_cool, 0, sizeof s_dust_cool);
    s_landed[0] = s_landed[1] = 0;
    s_was_jump[0] = s_was_jump[1] = 0;
    s_was_tumble[0] = s_was_tumble[1] = 0;
    s_victim = 2;
    s_tid_seen = d2s_tid(D2S_GREATWALL);
    s_land_rec = 0xFF;
}

/* testing: DOA3_GW_AREA=n puts every round in area n (the fighters on its
 * ground's floor-0 cell nearest its middle); DOA3_GW_BREAK=n breaks the
 * area's first battlement (fighter 0) on the n-th live fight frame */
static void test_area(void)
{
    static int s_want = -2;
    const D2SGround *g;
    float cx, cz, best = 1e9f, bx = 0.0f, bz = 0.0f, y;
    uint32_t ix, iz;
    int f;
    if (s_want == -2) { const char *v = getenv("DOA3_GW_AREA"); s_want = v && *v ? atoi(v) : -1; }
    if (s_want <= 0 || s_want >= D2S_AREAS || d2s_area(D2S_GREATWALL) == s_want || !(g = doa2u_stage_ground(D2S_GREATWALL))) return;
    d2s_set_area(D2S_GREATWALL, s_want);
    g += s_want;
    cx = (g->min_x + g->max_x) * 0.5f; cz = (g->min_z + g->max_z) * 0.5f;
    for (ix = 0; ix < g->count_x; ix++)
        for (iz = 0; iz < g->count_z; iz++) {
            float x = g->min_x + (float)ix * g->cell, z = g->min_z + (float)iz * g->cell, d = (x - cx) * (x - cx) + (z - cz) * (z - cz);
            if (d < best && doa2u_stage_floor_type(D2S_GREATWALL, s_want, x, z) == 0 &&
                doa2u_stage_floor_type(D2S_GREATWALL, s_want, x - 1.0f, z) == 0 && doa2u_stage_floor_type(D2S_GREATWALL, s_want, x + 1.0f, z) == 0) { best = d; bx = x; bz = z; }
        }
    for (f = 0; f < 2; f++) {
        uint32_t p = D2S_PLAYERS + (uint32_t)f * 0x68u;
        float x = bx + (f ? 1.0f : -1.0f);
        y = d2s_ground_height(x, bz);
        MEMF(p + 4) = x; MEMF(p + 8) = y; MEMF(p + 0xC) = bz;
    }
    fprintf(stderr, TAG " test: area %d, fighters at %.2f %.2f\n", s_want, bx, bz);
    fflush(stderr);
}

/* ── the core's entry points ──────────────────────────────────────────── */
int gw_boot(void)
{
    if (!xa(X_GROUPS, N_GROUPS * 16u) || !xa(X_FADES, N_FADES * 16u) || !doa2u_stage_ground(D2S_GREATWALL)) return 0;
    if (!tables_load()) {
        fprintf(stderr, TAG " DOA2.xbe's tables could not be read: the stage is off\n");
        fflush(stderr);
        return 0;
    }
    other_boot();
    s_flare_ok = d2s_fx_flare_init(&s_flare, X_SUNS, X_FLARE_ELEMS, 0);
    tiers_boot();
    s_ready = 1;
    if (d2s_test()) {
        fprintf(stderr, TAG " boot: flare %d (%d suns), pool ground %d (%ux%u), 9 sway, %d flags\n", s_flare_ok, s_flare.nsun, s_other_ok, s_other.count_x, s_other.count_z, N_ANIM);
        fflush(stderr);
    }
    return 1;
}

/* GreatWall_UpdateAndDraw 0x1CA460 */
void gw_draw(int live)
{
    uint32_t slot = MEM8(A_STAGE_BANK_INDEX), xpr = MEM32(A_SLOT_FILES + slot * 12u);
    static uint32_t s_last_xpr;
    int fight = d2s_live_fight(), reset = 0, rs, tid, tid_changed, i;
    if (!xpr || !s_ready) return;
    if (d2s_take_load(D2S_GREATWALL)) s_last_xpr = 0;   /* rollback.490: loaded again at the same address */
    rs = d2s_take_reset(D2S_GREATWALL);
    if (xpr != s_last_xpr) { s_last_xpr = xpr; load_init(); round_init(); reset = 1; }
    else if (rs && !d2s_replay()) { round_init(); reset = 1; }
    else if (rs) { parts_reset(); d2s_fx_emit_reset(); }
    if (!d2s_fx_emit_mine(O_DUST_A)) d2s_fx_emit_init(O_DUST_A, O_DUST_B, O_DUST_C, 1.0f);
    if (reset && d2s_test()) test_area();
    s_live = live && MEM8(A_PAUSED) != 1;
    s_area = d2s_area(D2S_GREATWALL);
    if (s_area < 0 || s_area >= D2S_AREAS) s_area = 0;
    tid = d2s_tid(D2S_GREATWALL);
    tid_changed = s_tid_seen >= 0 && tid != s_tid_seen;
    if (tid_changed) {
        s_pend_f = 2; s_pend_k = 0;
        if (s_area & 1) {   /* 0xE31198: the fighter in the stage fall (DOA3's transition faller) */
            int f = (int8_t)MEM8(A_FALLER);
            s_victim = f == 0 || f == 1 ? f : 2;
        }
    }
    d2s_camera_update();
    d2s_push_matrix();
    d2s_m_copy_from_guest(&d2s_world, A_WORLD_MATRIX);
    d2s_w = d2s_world;
    d2s_w_translate(0.0f, 1.0f, 0.0f);
    s_base = d2s_w;
    m_ident(&d2s_w);
    d2s_w_rot_y(d2s_yaw);
    d2s_w_rot_x((uint32_t)(-(int32_t)d2s_pitch) & 0xFFFFu);
    s_bb = d2s_w;
    sway_update(reset);
    at_base();
    if (s_flare_ok) d2s_fx_flare_occlusion(&s_flare);   /* TestLensFlareSuns 0x2775B0 (the sun's callback cleared) */
    fades_update();
    draw_fade_list(s_flist, N_FADE_LIST);
    draw_fade_list(s_flist2, N_FADE_LIST2);
    if (s_live && fight) break_pending();
    draw_prop_groups();
    at_base();
    for (i = 0; i < N_OPAQUE; i++) d2s_draw_opaque(s_opaque[i]);
    draw_repeated();
    draw_instanced();
    anim_update(tid_changed);
    anim_draw();
    if (s_live) s_turn = (s_turn + 2u) & 0xFFFFu;
    at_base();
    d2s_w_rot_y(s_turn);
    d2s_draw_opaque(O_TURN);
    at_base();
    d2s_draw_opaque(O_STATIC);
    /* the bump-distortion pass (0x26D7C0 / 0x26C980 / 0x26CFE0 on object 2)
     * is not ported (docs/GREATWALL_PORT.md 5 #17-18, Core changes); the
     * object drawn before it is */
    at_base();
    d2s_draw_ex(O_EFFECT_BASE, 0x700, 1.0f);
    if (s_live) groups_update();
    groups_draw();
    if (reset || (tid_changed && (s_area & 1))) parts_reset();
    if (s_live) parts_update();
    parts_draw();
    if (d2s_replay() && !s_was_replay) d2s_fx_emit_reset();   /* entering the replay: ClearGroundDustEmitters */
    s_was_replay = d2s_replay();
    if (s_live) {
        if (!reset) { bone_dust(tid_changed); d2s_fx_emit_ground(); }
        d2s_fx_emit_update();
    }
    d2s_fx_emit_draw();
    if (s_live && fight) events();
    if (d2s_test() && s_live && fight) {   /* testing: DOA3_GW_BREAK=n */
        static int s_at = -1;
        static unsigned s_n;
        if (s_at < 0) { const char *v = getenv("DOA3_GW_BREAK"); s_at = v && *v ? atoi(v) : 0; }
        if (s_at > 0 && ++s_n == (unsigned)s_at && s_brk_n[s_area]) { s_pend_f = 0; s_pend_k = 0; }
    }
    s_tid_seen = tid;
    d2s_pop_matrix();
    if (d2s_test()) {
        static unsigned s_n;
        if ((s_n++ % 600u) == 0) {
            int nb = 0;
            for (i = 0; i < s_nbrk; i++) nb += s_brk[i].broken;
            fprintf(stderr, TAG " frame %u: area %d TID %d, broken %d, particles %d, dust %d, wind %d\n", s_n, s_area, tid, nb, s_nparts, d2s_fx_emit_live(), s_wind.swing);
            fflush(stderr);
        }
    }
}

/* extra effect 5 (GreatWall_DrawFx737350 0x1C84A0): the lens flare after
 * the scene */
void gw_late(void)
{
    if (!s_ready || !s_flare_ok || d2s_current() != D2S_GREATWALL) return;
    d2s_push_matrix();
    at_base();
    s_flare.paused = MEM8(A_PAUSED) == 1;
    d2s_fx_flare_draw(&s_flare, 1.0f);
    d2s_pop_matrix();
}

/* DOA2U's stage event (FUN_0014A380 from 0x107B60): a splat, wall slam, or
 * wall throw on a battlement (DOA2U's 0x1F / 0x20) picks the segment to break */
void gw_event(int f, int kind, int wall2u)
{
    int ev = kind & 0xFF;
    if ((ev != D2S_EV_SPLAT && ev != D2S_EV_SLAM_WALL && ev != D2S_EV_WALL_THROW) || f < 0 || f > 1 || !s_ready) return;
    if (wall2u != 0x1F && wall2u != 0x20) return;
    s_area = d2s_area(D2S_GREATWALL);
    if (s_area < 0 || s_area >= D2S_AREAS) return;
    break_select(f);
}

/* the replay: the battlements' state (DOA2U's +0x44 / +0x45.. of
 * GreatWall_SyncBreakSegments 0x1C8F60) and the TID 8 landing (+0x4B).
 * Played, a battlement breaking falls apart again (its pieces, the burst),
 * one not yet broken stands; the wall types stay the fight's. */
void gw_replay(uint8_t *b, int play)
{
    int i;
    if (!s_ready) return;
    if (!play) {
        for (i = 0; i < s_nbrk && i < 24; i++) if (s_brk[i].broken) b[i >> 3] |= (uint8_t)(1u << (i & 7));
        b[3] = (uint8_t)s_land_rec;
        s_land_rec = 0xFF;
        return;
    }
    for (i = 0; i < s_nbrk && i < 24; i++) {
        int want = (b[i >> 3] >> (i & 7)) & 1;
        Brk *r = &s_brk[i];
        if (want && !r->broken) {
            r->broken = 1;
            if (r->group >= 0 && r->group < N_GROUPS) group_reset(&s_grp[r->group]);
            break_fx(r, s_pend_f == 1 ? 1 : 0, 0);
        } else if (!want && r->broken) {
            r->broken = 0;
            if (r->group >= 0 && r->group < N_GROUPS) group_reset(&s_grp[r->group]);
        }
    }
    if (b[3] < 2) land_tid8(b[3]);
}

/* GetStageSurfaceType 0x14A4C0 has no Great Wall case: surface 0 */
int gw_surface(float x, float z) { (void)x; (void)z; return 0; }
