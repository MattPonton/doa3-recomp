/* rollback.487: DOA2 Ultimate's multi-area stages on DOA3's own tier
 * machinery (STAGE_IMPORT_GUIDE.md 23). The shared core's part of it:
 *
 *   tables   the tier-partner table 0x2FF818 relocated to a byte for every
 *            id (DOA3's 0x4E bytes, 0xFF for the rest, the imported pairs'
 *            entries); TransitionDefinitions 0x21FC58 relocated with the
 *            imported stages' rows (DOA2U's 0x6A7E98 rows and their
 *            ExtraInfo copied to guest memory);
 *   switch   0xDBCC0 (the next area: the stage's GetNextTransitionID),
 *            0xA8370 (ExtraInfo indexed by the area, not the tier byte),
 *            0xA68C0 (DOA2U's fall damage where DOA3 has none),
 *            0xA1F00 (the stage's landing point), 0x21DD0 (DOA2U's scripted
 *            fall shots), 0xA6F80 (the jump anchors), 0xA72A0 (DOA2U's
 *            immediate switch), 0xA96A0 (no stage-fall throws per area);
 *   frame    the fall edges (a FALLING fighter held inside DOA2U's edges)
 *            and the stair transitions (IsStairTransition 0x101D60: the
 *            faller tumbles down, d2s_tumble.c).
 *
 * DOA3's tier byte 0xC59863 stays 0 / 1; the real area is d2s_area. A
 * stage describes itself once with d2s_tiers_set (d2s.h D2STiers). Koku An
 * keeps its own copies of the fall code (kokuan.c, the template of the
 * shared ones here) and registers nothing: its behaviour is unchanged. */
#define RECOMP_GENERATED_CODE
#include "recomp_types.h"
#include "gen/recomp_funcs.h"
#include "d2s.h"
#include "kokuan.h"
#include "../doa2u_xbe.h"
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

uint32_t xbox_HeapAllocHigh(uint32_t size, uint32_t alignment);

#define A_TIER       D2S_VA(0xC59863u)
#define A_TIER_PREV  D2S_VA(0xC59864u)
#define A_TIER_DONE  D2S_VA(0xC59862u)
#define A_PAUSED     D2S_VA(0x5A27A0u)
#define A_FALLING    D2S_VA(0x9B26BCu)   /* byte a fighter: DOA2U's FallingState FALLING */
#define A_FALLER     D2S_VA(0x59301Cu)   /* the transition's faller (DOA2U TransitionState) */
#define A_AIR_VX     D2S_VA(0x5CE7D8u)
#define A_AIR_VZ     D2S_VA(0x5CE764u)
#define A_LANDING    D2S_VA(0x5CE8CCu)   /* {x, ground y, z} 0x10 a fighter (AirTargetPositions) */
#define X_TRANS_2U   0x6A7E98u   /* DOA2U's TransitionDefinitions: 0xC-byte rows {id, type, -, ExtraInfo *, drop} */
#define X_SHOTS      0x64A560u   /* DOA2U's scripted transition shots {script, keyframes, stage, TID, fighter} */
#define EXTRA_SIZE   0x14u

uint32_t g_tier_partner = 0x2FF818u, g_tier_partner_last = 0x4Du, g_trans_defs = 0x21FC58u;

static const D2STiers *s_t[D2S_COUNT];
static int s_tid[D2S_COUNT], s_prev_tid[D2S_COUNT], s_prev[D2S_COUNT];
static int s_pend_stage = -1, s_pend_from = -1, s_pend_area;
static int8_t s_lower_of[D2S_COUNT];   /* the stage is the lower of this upper, -1 none */

void d2s_area_put(int s, int a);   /* d2s.c */
void d2s_tiers_switched(void);

static const char *tag(int s) { return doa2u_stage_info(s)->tag; }
static int partner(int s)
{
    const D2SStageInfo *in = doa2u_stage_info(s);
    if (in->lower_id) return doa2u_stage_find(in->lower_id);
    return s_lower_of[s];
}
static int tiered(int s) { return s >= 0 && s < D2S_COUNT && (s_t[s] || s_lower_of[s] >= 0); }

void d2s_tiers_set(int s, const D2STiers *t) { if (s >= 0 && s < D2S_COUNT) s_t[s] = t; }
int d2s_tid(int s) { return s >= 0 && s < D2S_COUNT ? s_tid[s] : 0; }
int d2s_prev_tid(int s) { return s >= 0 && s < D2S_COUNT ? s_prev_tid[s] : 0; }
void d2s_tid_test(int s, int tid) { if (s >= 0 && s < D2S_COUNT && tid >= 0 && tid < D2S_TID_MAX) s_tid[s] = tid; }   /* testing */
int d2s_prev_area(int s) { return s >= 0 && s < D2S_COUNT ? s_prev[s] : 0; }
int d2s_tier_of_area(int s, int a)
{
    if (s >= 0 && s < D2S_COUNT && s_t[s] && s_t[s]->tier_of_area && a >= 0 && a < D2S_AREAS) return s_t[s]->tier_of_area[a];
    return a > 0;
}
void d2s_tiers_set_area(int s, int a)
{
    (void)a;
    if (s >= 0 && s < D2S_COUNT) s_prev[s] = d2s_area(s);
}

/* ── the tables (at d2s_names_init, once the stages booted) ──────────── */
static const uint8_t *xb(uint32_t va, uint32_t n) { return (const uint8_t *)doa2u_xbe_at(va, n); }
static int s_rebase_test;   /* DOA3_D2S_REBASE_TEST: DOA3's own pairs re-based by an offset (hand test) */
static float s_rb[3];
static int s_rb_rot;
static uint32_t extra_copy_doa3(uint32_t va, unsigned rows)
{
    uint32_t g = xbox_HeapAllocHigh(rows * EXTRA_SIZE, 16), i;
    if (!g) return va;
    memcpy((void *)XBOX_PTR(g), (const void *)XBOX_PTR(va), rows * EXTRA_SIZE);
    for (i = 0; i < rows; i++) {
        uint32_t r = g + i * EXTRA_SIZE;
        MEMF(r) += s_rb[0]; MEMF(r + 4) += s_rb[1]; MEMF(r + 8) += s_rb[2];
        MEM16(r + 0xC) = (uint16_t)(MEM16(r + 0xC) + s_rb_rot);
    }
    return g;
}
static void trans_defs_build(void)
{
    uint32_t n3 = 0, nimp = 0, t, i, at;
    uint8_t rows[D2S_COUNT][12];
    uint32_t extra[D2S_COUNT];
    int s;
    {
        const char *v = getenv("DOA3_D2S_REBASE_TEST");
        if (v && *v && sscanf(v, "%f,%f,%f,%d", &s_rb[0], &s_rb[1], &s_rb[2], &s_rb_rot) >= 3) s_rebase_test = 1;
    }
    while (n3 < 64 && MEM8(D2S_VA(0x21FC58u) + n3 * 12u) != 0xFFu) n3++;
    for (s = 0; s < D2S_COUNT; s++) {
        const D2SStageInfo *in = doa2u_stage_info(s);
        uint32_t k;
        if (!d2s_ready(s) || !tiered(s)) continue;
        for (k = 0; k < 128; k++) {
            const uint8_t *r = xb(X_TRANS_2U + k * 12u, 12);
            if (!r || r[0] == 0xFFu) { k = 128; break; }
            if (r[0] == in->doa2u_id && (k > 0 || in->doa2u_id == 0)) break;
        }
        memset(rows[nimp], 0, 12);
        rows[nimp][0] = in->doa3_id;
        rows[nimp][1] = 2;   /* none in DOA2U: the same space (DOA3's type 2: SetupFloorAndWalls only) */
        extra[nimp] = 0;
        if (k < 128) {
            const uint8_t *r = xb(X_TRANS_2U + k * 12u, 12);
            uint32_t src;
            memcpy(rows[nimp], r, 12);
            rows[nimp][0] = in->doa3_id;
            memcpy(&src, r + 4, 4);
            if (src) {   /* ExtraInfo: a row per DOA2U SubStageID (as many as the stage has areas, padded) */
                const uint8_t *e = xb(src, D2S_AREAS * EXTRA_SIZE);
                uint32_t g = xbox_HeapAllocHigh(D2S_AREAS * EXTRA_SIZE, 16);
                if (g) {
                    memset((void *)XBOX_PTR(g), 0, D2S_AREAS * EXTRA_SIZE);
                    if (e) memcpy((void *)XBOX_PTR(g), e, (size_t)(in->areas > 1 ? in->areas : 2) * EXTRA_SIZE);
                    extra[nimp] = g;
                }
            }
        }
        fprintf(stderr, "[%s] transition row: stage 0x%02X type %u, drop %.2f, ExtraInfo %s (DOA2U %s)\n", tag(s), in->doa3_id,
                rows[nimp][1], d2s_u2f((uint32_t)rows[nimp][8] | rows[nimp][9] << 8 | rows[nimp][10] << 16 | (uint32_t)rows[nimp][11] << 24),
                extra[nimp] ? "copied" : "none", k < 128 ? "row" : "no row: type 2");
        nimp++;
    }
    if (!nimp && !s_rebase_test) return;
    if (!(t = xbox_HeapAllocHigh((n3 + nimp + 1) * 12u, 16))) return;
    memcpy((void *)XBOX_PTR(t), (const void *)XBOX_PTR(D2S_VA(0x21FC58u)), n3 * 12u);
    if (s_rebase_test)   /* Lost World 0x36 / 0x40, DOATEC 0x35 / 0x3C: their rows re-based */
        for (i = 0; i < n3; i++) {
            uint32_t r = t + i * 12u, id = MEM8(r), va = MEM32(r + 4);
            if ((id == 0x36 || id == 0x40 || id == 0x35 || id == 0x3C) && va) {
                MEM32(r + 4) = extra_copy_doa3(va, 12);
                fprintf(stderr, "[DOA2U STAGES] re-base test: stage 0x%02X's ExtraInfo + (%.2f %.2f %.2f), rotation +0x%04X\n", id, s_rb[0], s_rb[1], s_rb[2], s_rb_rot & 0xFFFF);
            }
        }
    for (i = 0; i < nimp; i++) {
        at = t + (n3 + i) * 12u;
        memcpy((void *)XBOX_PTR(at), rows[i], 12);
        MEM32(at + 4) = extra[i];
    }
    memset((void *)XBOX_PTR(t + (n3 + nimp) * 12u), 0, 12);
    MEM8(t + (n3 + nimp) * 12u) = 0xFFu;
    g_trans_defs = t;
    fprintf(stderr, "[DOA2U STAGES] TransitionDefinitions: DOA3's %u rows and %u imported at 0x%08X\n", n3, nimp, t);
}
void d2s_tiers_boot(void)
{
    uint32_t t = xbox_HeapAllocHigh(0x100u, 16);
    int s;
    for (s = 0; s < D2S_COUNT; s++) s_lower_of[s] = -1;
    for (s = 0; s < D2S_COUNT; s++) {
        const D2SStageInfo *in = doa2u_stage_info(s);
        int l = in->lower_id ? doa2u_stage_find(in->lower_id) : -1;
        if (l >= 0) s_lower_of[l] = (int8_t)s;
    }
    if (t) {
        /* DOA3's 0x4E bytes (lower tiers 0xFE, uppers their lower's id, others
         * 0xFF); every other id none (0xFF): ids 0x4E+ read the character
         * table after it until now (0x57 -> 7, 0x58 -> 8: a TST partner) */
        memcpy((void *)XBOX_PTR(t), (const void *)XBOX_PTR(D2S_VA(0x2FF818u)), 0x4Eu);
        memset((void *)XBOX_PTR(t + 0x4Eu), 0xFF, 0x100u - 0x4Eu);
        for (s = 0; s < D2S_COUNT; s++) {
            const D2SStageInfo *in = doa2u_stage_info(s);
            int l = in->lower_id ? doa2u_stage_find(in->lower_id) : -1;
            if (!d2s_ready(s) || !in->lower_id) continue;
            if (l < 0 || !d2s_ready(l)) {
                fprintf(stderr, "[%s] its lower tier 0x%02X is not ready: no pair\n", tag(s), in->lower_id);
                continue;
            }
            MEM8(t + in->doa3_id) = in->lower_id;
            MEM8(t + in->lower_id) = 0xFEu;
            fprintf(stderr, "[%s] tier pair: 0x%02X (upper) / 0x%02X (lower, %s)\n", tag(s), in->doa3_id, in->lower_id, tag(l));
        }
        g_tier_partner = t;
        g_tier_partner_last = 0xFFu;
        fprintf(stderr, "[DOA2U STAGES] tier-partner table at 0x%08X (0x100 ids)\n", t);
    }
    trans_defs_build();
    fflush(stderr);
}

/* DOA2U's GetTransitionData 0x100E50 indexes ExtraInfo by the TransitionID,
 * the core's copies by the area. Where a transition's id is not the area it
 * leads to (Aerial Gardens; Dragon Hill's T7 / T8 to the lower tier), the
 * stage's next_area puts the transition's row at that area's index before
 * DOA3 reads it (0xA8370 / 0xA8510 and row_swaps: the re-base, LoadsOther),
 * in both stages' copies. */
void d2s_trans_row_put(int s, int na, int tid)
{
    const D2SStageInfo *in = doa2u_stage_info(s);
    uint32_t src = 0, r, k;
    const uint8_t *row;
    if (na < 0 || na >= D2S_AREAS || tid < 0 || tid >= D2S_TID_MAX) return;
    for (k = 0; k < 128; k++) {
        const uint8_t *p = xb(X_TRANS_2U + k * 12u, 12);
        if (!p || p[0] == 0xFFu) return;
        if (p[0] == in->doa2u_id && (k > 0 || in->doa2u_id == 0)) { memcpy(&src, p + 4, 4); break; }
    }
    if (!src || !(row = xb(src + (uint32_t)tid * EXTRA_SIZE, EXTRA_SIZE))) return;
    for (k = 0; k < 2; k++) {
        uint32_t id = k == 0 ? in->doa3_id : in->lower_id;
        if (k == 1 && !in->lower_id) {   /* a lower stage: its upper's id */
            int u;
            for (u = 0; u < D2S_COUNT; u++) if (doa2u_stage_info(u)->lower_id == in->doa3_id) break;
            if (u == D2S_COUNT) break;
            id = doa2u_stage_info(u)->doa3_id;
        }
        for (r = g_trans_defs; MEM8(r) != 0xFFu && r < g_trans_defs + 64u * 12u; r += 12u)
            if (MEM8(r) == id && MEM32(r + 4)) { memcpy((void *)XBOX_PTR(MEM32(r + 4) + (uint32_t)na * EXTRA_SIZE), row, EXTRA_SIZE); break; }
    }
}

/* ── the switch ──────────────────────────────────────────────────────── */
static uint32_t trans_row(uint32_t id)
{
    uint32_t r;
    for (r = g_trans_defs; MEM8(r) != 0xFFu && r < g_trans_defs + 64u * 12u; r += 12u) if (MEM8(r) == id) return r;
    return 0;
}
/* the row's ExtraInfo for area a swaps banks (+0xE: 0xA8510's partner switch) */
static int row_swaps(int s, int a)
{
    uint32_t r = trans_row(doa2u_stage_info(s)->doa3_id), e;
    if (!r || MEM8(r + 1) == 2 || !(e = MEM32(r + 4)) || a < 0 || a >= D2S_AREAS) return 0;
    return MEM8(e + (uint32_t)a * EXTRA_SIZE + 0xEu) == 1;
}
static void faller_xz(uint32_t f, float *x, float *z)
{
    if (f <= 1) { *x = MEMF(D2S_PLAYERS + f * 0x68u + 4u); *z = MEMF(D2S_PLAYERS + f * 0x68u + 0xCu); }
    else { *x = MEMF(D2S_VA(0x5A26C4u)); *z = MEMF(D2S_VA(0x5964F4u)); }   /* as 0xDBCC0: the camera's target */
}
static int next_of(int s, uint32_t f, int *tid)
{
    const D2STiers *t = s_t[s];
    float x, z;
    int a = d2s_area(s), na;
    *tid = 1;
    if (!t || !t->next_area) return a == 0 ? 1 : 0;
    faller_xz(f, &x, &z);
    na = t->next_area((int)f, x, z, a, tid);
    if (*tid < 0 || *tid >= D2S_TID_MAX) *tid = 0;
    return na;
}
/* +0x10 of an ExtraInfo row. DOA2U's 0x102DC0: the faller is put at the row's
 * position, not turned, and the other fighter, the targets and the camera move
 * by as much (Dragon Hill's T8, {0, 50, 0} over the hall). DOA3's 0xA8370 took
 * it for its own +0x10, Lorelei's turning floor (0x1197F0): the other fighter
 * went some 25 to a side. Given here to DOA3's code as the plain offset it
 * comes to; the ground heights and 0x9B2834 get the row's own y after it. */
static int s_put;
static float s_put_y, s_put_dy;
static void row_put_faller(int s, int a, uint32_t f)
{
    uint32_t r = trans_row(doa2u_stage_info(s)->doa3_id), e;
    float sign;
    int k;
    s_put = 0;
    if (!r || MEM8(r + 1) == 2 || !(e = MEM32(r + 4)) || a < 0 || a >= D2S_AREAS) return;
    e += (uint32_t)a * EXTRA_SIZE;
    if (!MEM8(e + 0x10u)) return;
    MEM8(e + 0x10u) = 0; MEM16(e + 0xCu) = 0;
    if (f > 1) f = 0;
    sign = MEM8(r + 1) == 0 ? -1.0f : 1.0f;   /* type 0 takes the position off, 1 adds it */
    s_put_y = MEMF(e + 4u);
    s_put_dy = s_put_y - MEMF(D2S_PLAYERS + f * 0x68u + 8u);
    for (k = 0; k < 3; k++) MEMF(e + (uint32_t)k * 4u) = sign * (MEMF(e + (uint32_t)k * 4u) - MEMF(D2S_PLAYERS + f * 0x68u + 4u + (uint32_t)k * 4u));
    s_put = 1;
}
static void row_put_after(void)   /* after 0xA8510 */
{
    int f;
    if (!s_put) return;
    s_put = 0;
    MEMF(D2S_VA(0x9B2834u)) = s_put_y;
    for (f = 0; f < 2; f++) MEMF(D2S_VA(0x5CE7F0u) + (uint32_t)f * 4u) += s_put_y - s_put_dy;   /* StoredGroundHeights */
}
static void s_fc_stop(void);
static unsigned s_fall_no;     /* transitions so far (a fall camera shot, an anchor and a throw's move belong to one) */
static float s_leave[2][3];    /* both fighters' bone 0 at the last switch, before the re-base (d2s_leave_pos) */
/* 0xDBCC0 (EAX the faller, 2+ none): DOA2U's 0x145010, GetNextTransitionID
 * then SetupSubStage, for an imported stage: the area the stage's rule
 * gives (held host-side), DOA3's tier byte its tier, StageMode by 0xA8460
 * (DOA3's default 0 for an imported id). 1 = done. */
int d2s_tier_next(uint32_t f)
{
    int s = d2s_current(), na, tid, tgt;
    if (s < 0 || !s_t[s]) return 0;
    na = next_of(s, f, &tid);
    if (na < 0) return 0;
    tgt = row_swaps(s, na) && partner(s) >= 0 ? partner(s) : s;
    if (na >= D2S_AREAS || doa2u_stage_area_section(tgt, na) < 0) {
        fprintf(stderr, "[%s] transition to area %d of %s: no such ground, kept\n", tag(s), na, tag(tgt));
        na = d2s_area(tgt);
    }
    d2s_bone_pos(0, 0, s_leave[0]); d2s_bone_pos(1, 0, s_leave[1]);
    MEM8(A_TIER_PREV) = MEM8(A_TIER);
    MEM8(A_TIER) = (uint8_t)d2s_tier_of_area(tgt, na);
    s_pend_stage = tgt; s_pend_from = s; s_pend_area = na;
    s_prev_tid[s] = s_prev_tid[tgt] = s_tid[s];
    s_tid[s] = s_tid[tgt] = tid;
    row_put_faller(s, na, f);
    d2s_tiers_switched();
    PUSH32(esp, 0); sub_000A8460();
    fprintf(stderr, "[%s] transition %d: area %d -> %s area %d (tier byte %u)\n", tag(s), tid, d2s_area(s), tag(tgt), na, MEM8(A_TIER));
    fflush(stderr);
    return 1;
}
/* 0xA8370 (gen hand edit): the ExtraInfo row index */
int d2s_trans_index(int tier)
{
    int s = d2s_current();
    if (s < 0 || !tiered(s)) return tier;
    if (s_pend_from == s && s_pend_stage >= 0) return s_pend_area;
    return d2s_area(s);
}
/* d2s_after_floor (d2s.c) for a stage that is not Koku An: the area of this
 * SetupFloorAndWalls. 1 a transition's own (no Init, no SE reset), 2 a
 * transition into the pair's other stage (its Init runs), 0 otherwise. A
 * tiered stage's round starts on its top area, as DOA3's do (0x76DD0 zeroes
 * the tier byte; guide 0.1: no carry-over). */
/* no transition is under way (the menus): a fight quit between the switch
 * and the next floor setup left it pending, and the next fight's first floor
 * took it for its own */
void d2s_tiers_cancel(void) { s_pend_stage = s_pend_from = -1; s_fc_stop(); }
int d2s_tiers_floor(int s)
{
    if (s_pend_stage == s) {
        int from = s_pend_from;
        s_prev[s] = from == s ? d2s_area(s) : d2s_area(from);
        d2s_area_put(s, s_pend_area);
        s_pend_stage = s_pend_from = -1;
        return from == s ? 1 : 2;
    }
    s_pend_stage = s_pend_from = -1;
    if (!tiered(s)) return 0;
    if (MEM8(A_TIER) == 0 && s_lower_of[s] < 0) {
        int d2s_test_area(int s);   /* d2s.c: DOA3_YOZTEST_AREA's (0 in play) */
        int ta = d2s_test_area(s);
        d2s_area_put(s, ta);
        /* testing: the tier byte a fall into that area would have left */
        if (ta) MEM8(A_TIER) = (uint8_t)d2s_tier_of_area(s, ta);
        if (!d2s_replay()) { s_tid[s] = 0; s_prev_tid[s] = 0; }
    }
    return 0;
}
void d2s_tiers_replay(int s, int area, int play) { (void)s; (void)area; (void)play; }

/* 0xA68C0 (gen hand edit, ECX the fighter): DOA2U's FUN_00101EC0 by TID
 * where the stage gave one; -1 = DOA3's (its default 20 = DOA2U's 0x14) */
int d2s_fall_damage(uint32_t f)
{
    int s = d2s_current(), tid;
    (void)f;
    if (s < 0 || !s_t[s]) return -1;
    tid = s_tid[s];
    return tid > 0 && tid < D2S_TID_MAX && s_t[s]->fall_damage[tid] ? s_t[s]->fall_damage[tid] : -1;
}
#define P_ROT        0x14u
#define P_ROT_TARGET 0x1Cu
#define P_MOVE       0x2Eu
#define ST_THROWING  4u     /* Player.State; 6 holding */
#define ST_HOLDING   6u
#define ST_THROWN    0xAu
#define ST_HELD      0xBu
/* DOA3's CheckStageFallThrowRequirement 0xA96A0 (DOA2U's
 * AnotherMoveRequirementThing 0x104310, the same kinds): f throws or is
 * thrown by one of the stage-fall throws (0x2D3CD8). Kind 1 is the throw's
 * start on the ground (row +4), kind 5 its fall (row +6), the move of the
 * switch and of the landing. 2026-12-23: only kind 1 was asked, so a throw
 * over a cliff was taken for two ordinary falls. */
static int fall_throw_kind(int f, uint32_t kind)
{
    uint32_t sa = eax, sb = ebx, sc = ecx, sd = edx, ss = esi, sdi = edi, sp = esp, r;
    if (f < 0 || f > 1) return 0;
    PUSH32(esp, kind); PUSH32(esp, (uint32_t)f);
    PUSH32(esp, 0); sub_000A96A0();
    r = eax & 0xFFu;
    esp = sp;
    eax = sa; ebx = sb; ecx = sc; edx = sd; esi = ss; edi = sdi;
    return r != 0;
}
int d2s_fall_throw(int f) { return fall_throw_kind(f, 1u) || fall_throw_kind(f, 5u); }
/* the fighter who throws the other over the edge, -1 none (0x1020D0 for either) */
static int fall_thrower(void)
{
    int f;
    for (f = 0; f < 2; f++) {
        uint8_t st = MEM8(D2S_PLAYERS + (uint32_t)f * 0x68u + 0x33u);
        if (d2s_fall_throw(f) && !(st == ST_THROWN || st == ST_HELD)) return f;
    }
    return -1;
}
/* DOA3's FUN_000A3120 (EDX the fighter, the target height pushed; ST0):
 * the frames until fighter f's fall reaches height y (DOA2U FUN_000F3820) */
static float fall_time(uint32_t f, float y)
{
    uint32_t sd = edx, sp = esp;
    float t;
    edx = f;
    PUSH32(esp, d2s_f2u(y));
    PUSH32(esp, 0); sub_000A3120();
    t = (float)g_fp_stack[g_fp_top & 7]; g_fp_top++;
    esp = sp; edx = sd;
    return t;
}
/* both fighters as the switch left them, before 0xA1F00's common prediction:
 * near a wall it moves them, and turns or slows the air velocity */
static struct { float pos[2][3], vx[2], vz[2], land[2][3]; uint32_t rot[2], rot_t[2]; uint8_t nomove[2]; } s_lp;
void d2s_leave_pos(int f, float *o) { memcpy(o, s_leave[f & 1], 12); }
void d2s_landing_pre(void)
{
    uint32_t f, i;
    for (f = 0; f < 2; f++) {
        uint32_t q = D2S_PLAYERS + f * 0x68u;
        for (i = 0; i < 3; i++) { s_lp.pos[f][i] = MEMF(q + 4u + i * 4u); s_lp.land[f][i] = MEMF(A_LANDING + f * 0x10u + i * 4u); }
        s_lp.vx[f] = MEMF(A_AIR_VX + f * 4u); s_lp.vz[f] = MEMF(A_AIR_VZ + f * 4u);
        s_lp.rot[f] = MEM32(q + P_ROT); s_lp.rot_t[f] = MEM32(q + P_ROT_TARGET);
        s_lp.nomove[f] = MEM8(D2S_VA(0x9B2544u) + f);
    }
}
static void landing_undo(void)
{
    uint32_t f, i;
    for (f = 0; f < 2; f++) {
        uint32_t q = D2S_PLAYERS + f * 0x68u;
        for (i = 0; i < 3; i++) { MEMF(q + 4u + i * 4u) = s_lp.pos[f][i]; MEMF(A_LANDING + f * 0x10u + i * 4u) = s_lp.land[f][i]; }
        MEMF(A_AIR_VX + f * 4u) = s_lp.vx[f]; MEMF(A_AIR_VZ + f * 4u) = s_lp.vz[f];
        MEM32(q + P_ROT) = s_lp.rot[f]; MEM32(q + P_ROT_TARGET) = s_lp.rot_t[f];
        MEM8(D2S_VA(0x9B2544u) + f) = s_lp.nomove[f];
    }
}
/* 0xAB770 (EAX the distance's place, ECX the angle's; x, z pushed): the wall
 * nearest to a point, its number / type past 7 for a real one */
static int wall_near(float x, float z, uint32_t *ang, float *dist)
{
    uint32_t sa = eax, sb = ebx, sc = ecx, sd = edx, ss = esi, sdi = edi, sp = esp, o;
    int r;
    esp -= 8u; o = esp;
    MEM32(o) = 0; MEMF(o + 4u) = 1.0e6f;
    PUSH32(esp, d2s_f2u(z)); PUSH32(esp, d2s_f2u(x));
    eax = o + 4u; ecx = o;
    PUSH32(esp, 0); sub_000AB770();
    r = (int32_t)eax; *ang = MEM32(o); *dist = MEMF(o + 4u);
    eax = sa; ebx = sb; ecx = sc; edx = sd; esi = ss; edi = sdi; esp = sp;
    return r;
}
/* 0xF63F0's end for a landing within 1.0 of a wall, as DOA3's 0xA1F00 has
 * it: the fall (and the other fighter in its own) is moved off the wall by
 * the shortfall; with a jump start set its velocity turns away from there */
static void landing_off_wall(uint32_t f, float t)
{
    uint32_t p = D2S_PLAYERS + f * 0x68u, q = D2S_PLAYERS + (f ^ 1u) * 0x68u, l = A_LANDING + f * 0x10u, m = A_LANDING + (f ^ 1u) * 0x10u, a;
    float x = MEMF(l), z = MEMF(l + 8u), dx = MEMF(A_AIR_VX + f * 4u) * t, dz = MEMF(A_AIR_VZ + f * 4u) * t, d;
    double r;
    if (wall_near(x, z, &a, &d) <= 7 || !(d - 1.0f <= 0.0f)) return;
    r = (double)(int32_t)a * 9.58738e-05;
    x -= (float)sin(r) * (d - 1.0f);
    z -= (float)cos(r) * (d - 1.0f);
    if (MEM8(D2S_VA(0x9B2832u)) != 0xFFu) {
        double w = atan2((double)x - MEMF(D2S_VA(0x9B26C4u)), (double)z - MEMF(D2S_VA(0x9B26CCu))) - atan2((double)dx, (double)dz);
        float s = (float)sin(w), k = (float)cos(w), vx = MEMF(A_AIR_VX + f * 4u), vz = MEMF(A_AIR_VZ + f * 4u), dx0 = dx;
        MEMF(A_AIR_VX + f * 4u) = k * vx + s * vz;
        MEMF(A_AIR_VZ + f * 4u) = k * vz - s * vx;
        dx = k * dx + s * dz;
        dz = k * dz - s * dx0;
    }
    dx = x - dx - MEMF(p + 4u);
    dz = z - dz - MEMF(p + 0xCu);
    if (MEM8(q + 0x50u) == 1u) {
        MEMF(q + 4u) = MEMF(q + 4u) + dx; MEMF(q + 0xCu) = MEMF(q + 0xCu) + dz;
        MEMF(m) = MEMF(m) + dx; MEMF(m + 8u) = MEMF(m + 8u) + dz;
        MEM8(D2S_VA(0x9B2544u) + (f ^ 1u)) = 1;
    }
    MEMF(p + 4u) = MEMF(p + 4u) + dx; MEMF(p + 0xCu) = MEMF(p + 0xCu) + dz;
    MEM8(D2S_VA(0x9B2544u) + f) = 1;
    MEMF(l) = x; MEMF(l + 8u) = z;
    MEMF(l + 4u) = d2s_ground_height(x, z);
    if (d2s_test()) { fprintf(stderr, "[%s] landing: wall at %.2f, moved %.2f %.2f, lands %.2f %.2f %.2f\n", tag(d2s_current()), d, dx, dz, x, MEMF(l + 4u), z); fflush(stderr); }
}
/* after 0xA1F00 (EAX the fighter, once at the fall's start): DOA2U's
 * stage-fall setup 0xF55A0 over DOA3's prediction, as DOA3's own stage
 * cases in 0xA1F00 do (Lorelei, DOATEC HK). The stage's FUN_0014AF60 gives
 * the mode: bit 0 the fighter is put at its waypoint, bit 1 it falls to the
 * target; the air velocity is the target's distance over the time to land
 * at its height (0xA3120 = DOA2U 0xF3820), the facing along it (back
 * turned unless DOA3's strike orientation 0x45 is a back one: DOA2U's
 * STRIKE_ORIENTATION rule), and the landing 0x5CE8CC (AirTargetPositions,
 * the jumper's aim) the target. The jump (move 0x39, DOA2U
 * IsStageTransitionJumpMove) is DOA3's. A stage-fall throw is DOA3's too,
 * on every stage (the user, 2026-12-23: borrow DOA3's cliff throw handling,
 * as in Lost World): 0xA1D70 drops the pair straight down at -0.3 and
 * 0xA1F00's common prediction lands it, moving both off a wall within 1.0.
 * DOA2U's own target for the pair (0xF55A0's kind 5 case) is not used: it
 * moved them several units in mid-fall. */
#define P_ORIENT     0x45u
/* 0xF55A0's own targets (its switch on the stage, 0xF5A6C), where neither
 * the stage nor the table has one. Dragon Hill's TransitionID 2 (0xF57EA):
 * down the middle of the shaft, 0.5 to a side when both fall */
static int landing_by_stage(uint32_t f, float *tgt)
{
    int s = d2s_current();
    uint32_t p = D2S_PLAYERS + f * 0x68u, q = D2S_PLAYERS + (f ^ 1u) * 0x68u;
    if (d2s_current_doa2u_id() != 0x15 || s_tid[s] != 2) return 0;
    tgt[0] = 0.0f; tgt[1] = doa2u_xbe_f32(0x43E818u); tgt[2] = doa2u_xbe_f32(0x43E814u);   /* -17.225, 17.4 */
    if (MEM8(q + 0x50u) == 1u) tgt[0] = MEMF(p + 4u) > MEMF(q + 4u) ? 0.5f : -0.5f;
    return 2;
}
void d2s_landing(uint32_t f)
{
    int s = d2s_current(), mode, row = 0;
    uint32_t q = D2S_PLAYERS + f * 0x68u;
    float wp[3] = { 0 }, tgt[3] = { 0 }, t, vx, vz, x0 = 0, y0 = 0, z0 = 0;
    if (s < 0 || !s_t[s] || f > 1) return;
    if (MEM16(q + P_MOVE) == 0x39u) return;
    if (d2s_fall_throw((int)f)) {
        if (d2s_test()) {
            fprintf(stderr, "[%s] landing: stage-fall throw (tid %d), DOA3's: fighter %u at %.2f %.2f %.2f -> %.2f %.2f %.2f, land %.2f %.2f %.2f, v %.3f %.3f\n", tag(s), s_tid[s], f,
                    s_lp.pos[f][0], s_lp.pos[f][1], s_lp.pos[f][2], MEMF(q + 4u), MEMF(q + 8u), MEMF(q + 0xCu),
                    MEMF(A_LANDING + f * 0x10u), MEMF(A_LANDING + f * 0x10u + 4u), MEMF(A_LANDING + f * 0x10u + 8u), MEMF(A_AIR_VX + f * 4u), MEMF(A_AIR_VZ + f * 4u));
            fflush(stderr);
        }
        return;
    }
    mode = s_t[s]->landing ? s_t[s]->landing((int)f, wp, tgt) : 0;
    /* DOA2U asks its table 0x69EED8 where the stage has no answer: onto a
     * stair, a start and a target (d2s_tumble.c) */
    if (!(mode & 3) && (row = d2s_tumble_place(s_lp.pos[f], wp, tgt)) != 0) mode = 3;
    if (!(mode & 3)) mode = landing_by_stage(f, tgt);
    if (!(mode & 3)) return;
    landing_undo();
    if (d2s_test()) { x0 = MEMF(q + 4); y0 = MEMF(q + 8); z0 = MEMF(q + 0xC); }
    if (mode & 1) {
        MEMF(q + 4) = wp[0];
        MEMF(q + 8) = wp[1];
        MEMF(q + 0xC) = wp[2];
        MEM8(D2S_VA(0x9B2544u) + f) = 1;   /* DOA2U's NoMove (DOA3's 0xA6F80 / 0xA1F00 set it so) */
    }
    if (mode & 2) {
        uint8_t o = MEM8(q + P_ORIENT);
        uint32_t r;
        t = fall_time(f, tgt[1]);
        if (!(t > 0.0f)) t = 1.0f;
        vx = (tgt[0] - MEMF(q + 4)) / t;
        vz = (tgt[2] - MEMF(q + 0xC)) / t;
        MEMF(A_AIR_VX + f * 4u) = vx;
        MEMF(A_AIR_VZ + f * 4u) = vz;
        r = (uint32_t)(int32_t)(atan2(-(double)vz, (double)vx) * 10430.378);
        if (o != 1 && o != 4 && o != 6 && o != 9 && o != 0xB) r += 0x8000u;
        r &= 0xFFFFu;
        MEM32(q + P_ROT_TARGET) = r;
        MEM32(q + P_ROT) = r;
        MEMF(A_LANDING + f * 0x10u) = tgt[0];
        MEMF(A_LANDING + f * 0x10u + 4u) = row ? d2s_ground_height(tgt[0], tgt[2]) : tgt[1];   /* 0xF63F0's own end */
        MEMF(A_LANDING + f * 0x10u + 8u) = tgt[2];
        if (row) landing_off_wall(f, t);
        if (d2s_test()) {
            fprintf(stderr, "[%s] landing: fighter %u (tid %d, mode %d) at %.2f %.2f %.2f -> %.2f %.2f %.2f, target %.2f %.2f %.2f in %.1f frames, v %.3f %.3f, rot %04X\n",
                    tag(s), f, s_tid[s], mode, x0, y0, z0, MEMF(q + 4), MEMF(q + 8), MEMF(q + 0xC), tgt[0], tgt[1], tgt[2], t, vx, vz, r);
            fflush(stderr);
        }
    }
}
/* IsStairTransition 0x101D60 of the TransitionID in force: the fighters are
 * on a stair (its area), not on their way to one */
int d2s_stair_now(void)
{
    int s = d2s_current();
    return s >= 0 && s_t[s] && s_tid[s] > 0 && s_tid[s] < D2S_TID_MAX && (s_t[s]->stair_tids >> s_tid[s] & 1u);
}
/* 0xA72A0 (gen hand edit before the drop test of cases 0 / 1): DOA2U
 * 0x108200 (0x1083CC..0x108472) does not switch while the faller throws and
 * is not in a stage-fall throw's fall move (kind 5) yet. DOA3 has no such
 * wait: over a short drop (Safari) it switched in the throw's start move, and
 * the pair stopped on the stair. Only onto a stair; elsewhere the throws are
 * DOA3's own */
int d2s_switch_waits(void)
{
    int s = d2s_current(), tid, f = (int8_t)MEM8(D2S_VA(0x9B243Eu));
    uint8_t st;
    if (s < 0 || !s_t[s] || f < 0 || f > 1) return 0;
    st = MEM8(D2S_PLAYERS + (uint32_t)f * 0x68u + 0x33u);
    if ((st != ST_THROWING && st != ST_HOLDING) || fall_throw_kind(f, 5u)) return 0;
    if (next_of(s, (uint32_t)f, &tid) < 0) return 0;
    return s_t[s]->stair_tids >> tid & 1u;
}
/* 0xA8510 moves the fighters, their velocities and the jump's start into the
 * new area's space, but not the landing targets 0x5CE8CC; DOA2U's 0x102DC0
 * moves those too. The turn and the offset are the ones fighter 0 was given */
void d2s_landing_rebase(int after)
{
    static float s_p[3];
    static uint32_t s_rot;
    static int s_stage = -1;
    uint32_t f, turn;
    float c, s, dx, dy, dz;
    if (!after) {
        s_stage = d2s_current();
        for (f = 0; f < 3; f++) s_p[f] = MEMF(D2S_PLAYERS + 4u + f * 4u);
        s_rot = MEM32(D2S_PLAYERS + P_ROT);
        return;
    }
    if (s_stage < 0) return;
    row_put_after();
    turn = (MEM32(D2S_PLAYERS + P_ROT) - s_rot) & 0xFFFFu;
    c = (float)cos((double)turn / 10430.378); s = (float)sin((double)turn / 10430.378);
    dx = MEMF(D2S_PLAYERS + 4u) - (c * s_p[0] + s * s_p[2]);
    dy = MEMF(D2S_PLAYERS + 8u) - s_p[1];
    dz = MEMF(D2S_PLAYERS + 0xCu) - (c * s_p[2] - s * s_p[0]);
    if (!turn && dx == 0.0f && dy == 0.0f && dz == 0.0f) return;
    for (f = 0; f < 2; f++) {
        uint32_t l = A_LANDING + f * 0x10u;
        float x = MEMF(l), z = MEMF(l + 8u);
        MEMF(l) = c * x + s * z + dx; MEMF(l + 4u) = MEMF(l + 4u) + dy; MEMF(l + 8u) = c * z - s * x + dz;
    }
}
/* DOA2U DetectStageFall 0x107FD0, after both fighters (0x1081E9..0x108253):
 * the faller of the last transition is down to y in the stage's passage area:
 * 0x102DC0 once more, no velocity across, StageTransitionPhase 1. DOA3's
 * 0xA77B0 has no such case (recomp_manual.c does the switch) */
int d2s_pass_through(void)
{
    int s = d2s_current();
    uint32_t f = MEM8(A_FALLER);
    if (s < 0 || !s_t[s] || !s_t[s]->pass.on || f > 1u) return 0;
    return d2s_area(s) == s_t[s]->pass.area && MEMF(D2S_PLAYERS + f * 0x68u + 8u) <= s_t[s]->pass.y;
}
/* DOA2U 0x108200 (0x108650), asked after a switch 0xA8510: it led onto a
 * stair while either fighter is in the fall of a stage-fall throw (0x6A8210
 * +6, kind 5): the switch is made once more, so the pair goes past the stair
 * to the area below and there is no tumble (the user, 2026-12-24) */
int d2s_stair_throw(void) { return d2s_stair_now() && (fall_throw_kind(0, 5u) || fall_throw_kind(1, 5u)); }
/* 0xA72A0 (gen hand edit in the drop test of cases 0 / 1): DOA2U's
 * immediate switch (0x108200: no wait for the drop): out of a stair area
 * (2026-12-24: the TransitionID in force, not the one to be taken; the fall
 * onto the stair has its drop), or a TID the stage names */
int d2s_immediate_switch(void)
{
    int s = d2s_current(), tid, f = (int8_t)MEM8(D2S_VA(0x9B243Eu));
    if (s < 0 || !s_t[s] || f < 0 || f > 1) return 0;
    if (next_of(s, (uint32_t)f, &tid) < 0) return 0;
    return d2s_stair_now() || (s_t[s]->immediate_tids >> tid & 1u);
}
int d2s_stage_fall_throw_off(void)
{
    int s = d2s_current(), a;
    if (d2s_test()) {   /* testing: DOA3_D2S_CLIFFTHROW=row makes Hayabusa's throw the stage-fall throw of that row (0x2D3CD8), here at its wall check */
        const char *v = getenv("DOA3_D2S_CLIFFTHROW");
        uint32_t f, r = D2S_VA(0x2D3CD8u) + (v && *v ? (uint32_t)atoi(v) % 4u : 0u) * 0x18u;
        for (f = 0; v && *v && f < 2; f++) {
            uint32_t p = D2S_PLAYERS + f * 0x68u;
            if ((MEM8(p + 0x33u) != ST_THROWING && MEM8(p + 0x33u) != 6u) || MEM8(p + 1u) != MEM8(r)) continue;
            {   /* once a throw: not over the row's own moves (+2 start, +4, +6 its fall, +8 its landing) */
                uint32_t m = MEM16(p + P_MOVE);
                if (m == MEM16(r + 2u) || m == MEM16(r + 4u) || m == MEM16(r + 6u) || m == MEM16(r + 8u)) continue;
            }
            fprintf(stderr, "[%s] probe: fighter %u's throw %03X made %03X at %.2f %.2f rot %04X\n", tag(s), f, MEM16(p + P_MOVE), MEM16(r + 2u), MEMF(p + 4u), MEMF(p + 0xCu), MEM32(p + P_ROT) & 0xFFFFu);
            fflush(stderr);
            MEM16(p + P_MOVE) = MEM16(r + 2u);
            MEM16(D2S_PLAYERS + (f ^ 1u) * 0x68u + P_MOVE) = (uint16_t)(MEM16(r + 2u) + 1u);
        }
    }
    if (d2s_test()) {   /* testing: DOA3_D2S_THROW="char,move" (hex) makes that character's next throws this one, here at their wall check */
        static int s_c = -2;
        static unsigned s_m;
        uint32_t f;
        if (s_c == -2) { const char *v = getenv("DOA3_D2S_THROW"); unsigned c; s_c = v && sscanf(v, "%x,%x", &c, &s_m) == 2 ? (int)c : -1; }
        for (f = 0; s_c >= 0 && f < 2; f++) {
            uint32_t p = D2S_PLAYERS + f * 0x68u;
            if (MEM8(p + 0x33u) != ST_THROWING || MEM8(p + 1u) != (uint8_t)s_c || MEM16(p + P_MOVE) == s_m) continue;
            fprintf(stderr, "[%s] probe: fighter %u's throw %03X made %03X at %.2f %.2f\n", s >= 0 ? tag(s) : "?", f, MEM16(p + P_MOVE), s_m, MEMF(p + 4u), MEMF(p + 0xCu));
            MEM16(p + P_MOVE) = (uint16_t)s_m;
            MEM16(D2S_PLAYERS + (f ^ 1u) * 0x68u + P_MOVE) = (uint16_t)(s_m + 1u);
        }
    }
    if (s < 0 || !s_t[s]) return 0;
    a = d2s_area(s);
    return a >= 0 && a < 16 && (s_t[s]->cliff_throws_off >> a & 1u);
}

/* ── the jump anchors (DOA2U GetStageTransitionAnchor 0x14B010 / 0x1027B0) ── */
int d2s_transition_active(void)
{
    int s = d2s_current(), tid;
    if (s < 0 || !s_t[s] || MEM8(A_TIER_DONE) != 1) return 0;
    tid = s_tid[s];
    return tid > 0 && tid < D2S_TID_MAX && (s_t[s]->jump_anchor || s_t[s]->jump_anchors[tid].n);
}
/* Called from StartStageTransitionJump (0xA6F80 loc_000A7180) only when
 * fighter j is actually starting its jump down, matching DOA2U 0x1027B0
 * (0x102B76..0x102C80): a stage's anchor overrides 0x9B26C4 and sets
 * 0x9B2832 = j; when a stage has no anchor for this transition (returns 0),
 * 0x9B26C4 / 0x9B2832 are left untouched so SaveFallStartAnchor's cliff edge
 * stays in force. */
void d2s_jump_anchor_for(uint32_t j)
{
    int s, tid, i, k = 0;
    const float *a;
    float x, z, best = 1e6f;
    uint32_t n;
    if (j > 1u) return;
    if (nk_transition_active()) { nk_jump_anchor(j); return; }
    s = d2s_current();
    if (s < 0 || !s_t[s] || MEM8(A_TIER_DONE) != 1) return;
    tid = s_tid[s];
    if (s_t[s]->jump_anchor) {
        float v[4] = { 0 };
        if (!s_t[s]->jump_anchor((int)j, v)) return;
        for (i = 0; i < 4; i++) MEMF(D2S_VA(0x9B26C4u) + (uint32_t)i * 4u) = v[i];
        MEM8(D2S_VA(0x9B2832u)) = (uint8_t)j;
        if (d2s_test()) { fprintf(stderr, "[%s] jump anchor: fighter %u at %.2f %.2f %.2f -> %.2f %.2f %.2f (tid %d)\n", tag(s), j,
                                  MEMF(D2S_PLAYERS + j * 0x68u + 4u), MEMF(D2S_PLAYERS + j * 0x68u + 8u), MEMF(D2S_PLAYERS + j * 0x68u + 0xCu), v[0], v[1], v[2], tid); fflush(stderr); }
        return;
    }
    n = tid > 0 && tid < D2S_TID_MAX ? s_t[s]->jump_anchors[tid].n : 0;
    if (!n || !(a = (const float *)xb(s_t[s]->jump_anchors[tid].va, n * 16u))) return;
    if (MEM8(D2S_VA(0x9B2832u)) != 0xFFu) { x = MEMF(D2S_VA(0x9B26C4u)); z = MEMF(D2S_VA(0x9B26CCu)); }
    else { uint32_t p = D2S_PLAYERS + (uint32_t)MEM8(A_FALLER) % 2u * 0x68u; x = MEMF(p + 4); z = MEMF(p + 0xC); }
    for (i = 0; i < (int)n; i++) {
        float dx = a[i * 4] - x, dz = a[i * 4 + 2] - z, d = sqrtf(dx * dx + dz * dz);
        if (d < best) { best = d; k = i; }
    }
    for (i = 0; i < 4; i++) MEMF(D2S_VA(0x9B26C4u) + (uint32_t)i * 4u) = a[k * 4 + i];
    MEM8(D2S_VA(0x9B2832u)) = (uint8_t)j;
}
/* DOA2U InitStageTransitionJump 0xF39E0 (0xF3A29..0xF3A53): on Suspension
 * Bridge jumping off the bridge deck (PreviousTransitionID == 0), initial
 * vertical speed is -20.0 * 0.006 (DOA2.xbe 0x43E804) instead of 10.0 * 0.006. */
float d2s_jump_vy_scale(void)
{
    if (d2s_current() == D2S_SUSPBRIDGE && s_prev_tid[D2S_SUSPBRIDGE] == 0)
        return doa2u_xbe_f32(0x43E804u);
    return 0.0f;
}

/* ── the fall camera of every imported stage (Koku An's too): DOA2U's own,
 * ProcessScriptedStageCamera 0x32A90, in DOA3's transition state 6
 * (FUN_00021DD0). Rows 0x64A560 {script, keyframes, stage, TID, fighter},
 * -1 any; the first group of matches, one picked at random; the last row
 * (-1, -1, -1) is what DOA2U shows where a stage has none of its own.
 * Keyframe (0x5C) {u8 channel A[4] {kind 0 look-at / 1 position / 2 angles,
 * source, offset mode, every frame}, f32 a[3], da[3], u8 B[4], b[3], db[3],
 * u8 mode (0x34510: 0 position from the look-at, 1 as they are, 2 look-at
 * from the position), u8 roll[4], roll, droll, u8 fov[4], fov, dfov, u8
 * end[4] (+1 no smoothing on leaving), f32 end value}. ─────────────── */
#define CAM_KF 0x5Cu
static struct {
    uint32_t cam;
    int on, kf, n, f, stage;
    uint8_t script[8 * CAM_KF];
    float v[2][3], roll, fov, dist;
    int rx, ry;
    unsigned no, seen;            /* the fall (s_fall_no); the last frame the shot ran */
    uint8_t mode0, fresh;
    uint32_t d3_cam;              /* a stage-fall throw: DOA3's own shots run on this camera, */
    unsigned d3_no;               /* for the whole of this fall */
} s_fc;
static float cam_kf(int i) { float r; memcpy(&r, s_fc.script + s_fc.kf * CAM_KF + i * 4, 4); return r; }
static const uint8_t *cam_b(int i) { return s_fc.script + s_fc.kf * CAM_KF + i * 4; }
static void cam_load(void)
{
    int i;
    for (i = 0; i < 3; i++) { s_fc.v[0][i] = cam_kf(1 + i); s_fc.v[1][i] = cam_kf(8 + i); }
    s_fc.roll = cam_kf(0x10); s_fc.fov = cam_kf(0x13);
}
static float hip_y(int f) { float b[3]; d2s_bone_pos(f, 0, b); return b[1]; }
static int in_stage_fall(int f) { return MEM8(D2S_PLAYERS + (uint32_t)f * 0x68u + 0x50u) != 0; }
static int cam_point(int src, float *o)
{
    int f = s_fc.f, g = f ^ 1;
    uint32_t pf = D2S_PLAYERS + (uint32_t)f * 0x68u, pg = D2S_PLAYERS + (uint32_t)g * 0x68u;
    switch (src) {
    case 2: o[0] = o[1] = o[2] = 0.0f; return 1;
    case 3: o[0] = MEMF(A_LANDING + (uint32_t)f * 0x10u); o[2] = MEMF(A_LANDING + 8u + (uint32_t)f * 0x10u);
            o[1] = d2s_ground_height(o[0], o[2]); return 1;
    case 4: o[0] = MEMF(pf + 4); o[1] = hip_y(f); o[2] = MEMF(pf + 0xC); return 1;
    case 5: o[0] = MEMF(pg + 4); o[1] = hip_y(g); o[2] = MEMF(pg + 0xC); return 1;
    case 6: o[0] = (MEMF(pf + 4) + MEMF(pg + 4)) * 0.5f; o[1] = (hip_y(f) + hip_y(g)) * 0.5f;
            o[2] = (MEMF(pf + 0xC) + MEMF(pg + 0xC)) * 0.5f; return 1;
    }
    return 0;
}
static float ang(int a) { return (float)a * (6.2831853f / 65536.0f); }
static int cam_rot(int f) { return (int)MEM32(D2S_PLAYERS + (uint32_t)f * 0x68u + 0x14u); }
/* Fighters::AngleBetween, turned to look from the faller: atan2(-dz, dx) from
 * P1 to P2 (the x = cos, z = -sin convention), half a turn on when P1 falls */
static int cam_between(void)
{
    float dx = MEMF(D2S_PLAYERS + 0x68u + 4u) - MEMF(D2S_PLAYERS + 4u), dz = MEMF(D2S_PLAYERS + 0x68u + 0xCu) - MEMF(D2S_PLAYERS + 0xCu);
    return (int)(atan2f(-dz, dx) * 10430.378f) + (s_fc.f == 0 ? 0x8000 : 0);
}
/* ApplyScriptedCameraOffset 0x2F7F0: a channel's offset v on its point o. 1 as
 * it is; 2 / 3 / 4 turned by the angle between the two, the other fighter's
 * facing, the faller's */
static void cam_offset(int mode, const float *v, float *o)
{
    float a;
    if (mode == 1) { o[0] += v[0]; o[1] += v[1]; o[2] += v[2]; return; }
    if (mode < 2 || mode > 4) return;
    a = ang(mode == 2 ? cam_between() : cam_rot(mode == 3 ? s_fc.f ^ 1 : s_fc.f));
    o[0] -= cosf(a) * v[0]; o[1] += v[1]; o[2] += sinf(a) * v[2];
}
/* FUN_00146360: how far (x, z) is from the line at the foot of the stairs
 * this transition leads to; -1 where the area has none. The lines are made
 * at start-up (DOA2.xbe 0x3411B0 / 0x341210 / 0x3413E0 / 0x341440) from a
 * point and a normal {stage, area, x, z, normal's z, normal's x} */
static float cam_foot(int id, int area, float x, float z)
{
    static const struct { uint8_t id, area; float x, z, nz, nx; } k[] = {
        { 0x35, 1, -2.0f, -26.5f, 0.98418332f, 0.17715305f }, { 0x35, 3, -7.0f, -50.0f, 0.82012697f, -0.57218158f },
        { 0x35, 5, 32.5f, -42.375f, 0.16909790f, 0.98559926f }, { 0x35, 7, 6.0f, 34.515f, -0.98479062f, 0.17374529f },
        { 0x00, 1, -0.5f, 13.75f, -0.97287917f, 0.23131390f }, { 0x39, 2, -4.75f, 7.25f, 1.0f, 0.0f },
        { 0x32, 1, -4.0f, -6.0f, 1.0f, 0.0f },
    };
    unsigned i;
    for (i = 0; i < sizeof k / sizeof *k; i++)
        if (k[i].id == id && k[i].area == area) return fabsf((z - k[i].z) * k[i].nz + (x - k[i].x) * k[i].nx);
    return -1.0f;
}
/* DOA2U's "camera state 0x1B": a fall shot is on the screen */
int d2s_fall_shot(void)
{
    if (d2s_replay() || d2s_live_frames - s_fc.seen > 1u) return 0;
    return (s_fc.on && s_fc.no == s_fall_no) || (s_fc.d3_cam && s_fc.d3_no == s_fall_no);
}
static void s_fc_stop(void) { s_fc.on = 0; s_fc.cam = 0; s_fc.d3_cam = 0; }
static void cam_back(uint32_t cam)
{
    uint32_t r[6] = { eax, ecx, edx, ebx, esi, edi };
    ecx = cam; PUSH32(esp, 0); sub_000232F0();
    eax = r[0]; ecx = r[1]; edx = r[2]; ebx = r[3]; esi = r[4]; edi = r[5];
}
int d2s_fall_camera(uint32_t cam)
{
    float pos[3], look[3], o[3], dist;
    int rx, ry, ch, i, first = 0, adv = 0, s = d2s_current();
    uint8_t mode;
    if (s < 0 || !(tiered(s) || s == D2S_KOKUAN)) return 0;
    /* a stage-fall throw has DOA3's own shots (0x21ED0: straight down, so a
     * camera circling the pair as it drops, then a cut to the landing from
     * above; the user, 2026-12-23). Chosen where the shot starts and kept to
     * the end of the fall: the landing move is no longer the falling one. */
    if (s_fc.d3_cam == cam && s_fc.d3_no == s_fall_no) { s_fc.seen = d2s_live_frames; return 0; }
    if ((MEM8(cam + 0xAC2u) || s_fc.cam != cam) && fall_thrower() >= 0) {
        s_fc.d3_cam = cam; s_fc.d3_no = s_fall_no; s_fc.on = 0; s_fc.cam = 0; s_fc.seen = d2s_live_frames;
        MEM8(cam + 0xAC2u) = 1;   /* 0x21DD0 / 0x21ED0 set their shot up on the first frame */
        if (d2s_test()) { fprintf(stderr, "[%s] fall camera: stage-fall throw, DOA3's own shots\n", tag(s)); fflush(stderr); }
        return 0;
    }
    if (s_fc.cam == cam && s_fc.no == s_fall_no && !s_fc.on) {
        if (MEM8(cam + 0xAC2u)) cam_back(cam);
        return 1;
    }
    s_fc.seen = d2s_live_frames;
    if (MEM8(cam + 0xAC2u) && s_fc.cam == cam && s_fc.no == s_fall_no && s_fc.on) {
        MEM8(cam + 0xABEu) = 0; MEM8(cam + 0xAC4u) = 0;
    } else if (MEM8(cam + 0xAC2u) || s_fc.cam != cam || s_fc.stage != s) {   /* or the stage changed under the shot (0x3C8D0 at 0x3D2F0..0x3D309 asks for 0x1B again: Dragon Hill's T2, then T7) */
        const uint8_t *t = xb(X_SHOTS, 0xA8u * 20u);
        uint32_t pick[3];
        int n = 0, tid = s == D2S_KOKUAN ? nk_fall_tid(MEM8(A_FALLER) & 1) : s_tid[s], id2u = doa2u_stage_info(s)->doa2u_id;
        if (s_fc.on && s_fc.cam == cam) MEM8(cam + 0xABDu) = s_fc.mode0;   /* cut into: as the shot found it */
        s_fc.cam = 0; s_fc.on = 0;
        if (!t) return 0;
        s_fc.f = MEM8(A_FALLER) & 1;
        /* the rows with a fighter are its stage-fall throws' (0x1020D0),
         * which have DOA3's shots here */
        for (i = 0; i < 0xA8 && n < 3; i++) {
            int32_t e[5], g[5];
            memcpy(e, t + i * 20, 20);
            if (!((e[2] < 0 || e[2] == id2u) && (e[3] < 0 || e[3] == tid) && e[4] < 0)) continue;
            if (n) { memcpy(g, t + pick[0] * 20, 20); if (g[2] != e[2] || g[3] != e[3] || g[4] != e[4]) break; }
            if (e[1] > 0 && e[1] <= 8) pick[n++] = (uint32_t)i;
        }
        if (!n) return 0;
        {
            int32_t e[5];
            const uint8_t *sc;
            unsigned at = d2s_live_frames % (unsigned)n;
            if (d2s_test()) { const char *v = getenv("DOA3_D2S_SHOT"); if (v && *v) at = (unsigned)atoi(v) % (unsigned)n; }   /* testing: which one */
            memcpy(e, t + pick[at] * 20, 20);
            if (!(sc = xb((uint32_t)e[0], (uint32_t)e[1] * CAM_KF))) return 0;
            memcpy(s_fc.script, sc, (size_t)e[1] * CAM_KF);
            s_fc.n = e[1];
            fprintf(stderr, "[%s] fall camera: TID %d, faller %d, shot %08X (%d of %d)\n", tag(s), tid, s_fc.f, (unsigned)e[0],
                    (int)at + 1, n);
            fflush(stderr);
        }
        s_fc.cam = cam; s_fc.on = 1; s_fc.kf = 0; s_fc.fresh = 0; s_fc.no = s_fall_no; s_fc.stage = s;
        s_fc.rx = s_fc.ry = 0; s_fc.dist = 0.0f;
        cam_load();
        {
            uint32_t r[6] = { eax, ecx, edx, ebx, esi, edi };
            eax = cam; PUSH32(esp, 0); sub_00029570();
            eax = r[0]; ecx = r[1]; edx = r[2]; ebx = r[3]; esi = r[4]; edi = r[5];
        }
        s_fc.mode0 = MEM8(cam + 0xABDu);
        MEM8(cam + 0xABEu) = 0; MEM8(cam + 0xAC4u) = 0;
        /* 0x32A90's flags (DOA2U +0xA90 / 91 / 92 / 94, +0xB25), as DOA3's own
         * scripted shots set them: the eye may come close to its target and
         * stand in a wall, it stays over the ground, the target is left alone */
        MEM8(cam + 0xA30u) = 0; MEM8(cam + 0xA31u) = 0; MEM8(cam + 0xA32u) = 1; MEM8(cam + 0xA34u) = 0; MEM8(cam + 0xAC5u) = 0;
        first = 1;
    }
    if (s_fc.fresh) { s_fc.fresh = 0; first = 1; }   /* a new keyframe reads every channel once (0x32A90) */
    for (i = 0; i < 3; i++) { pos[i] = MEMF(cam + (uint32_t)i * 4u); look[i] = MEMF(cam + 0x10u + (uint32_t)i * 4u); }
    for (ch = 0; ch < 2; ch++) {
        const uint8_t *c = cam_b(ch * 7);
        float *v = s_fc.v[ch];
        if (c[3] != 1 && !first) continue;
        if (c[0] == 0 || c[0] == 1) {
            float *dst = c[0] == 0 ? look : pos;
            if (!cam_point(c[1], o)) continue;
            cam_offset(c[2], v, o);
            dst[0] = o[0]; dst[1] = o[1]; dst[2] = o[2];
        } else if (c[0] == 2) {
            int base;
            if (c[1] == 2) base = 0;
            else if (c[1] == 7) base = cam_between();
            else if (c[1] == 8) base = cam_rot(s_fc.f ^ 1);
            else if (c[1] == 9) base = cam_rot(s_fc.f);
            else continue;
            s_fc.rx = (int)(v[0] * 182.04445f); s_fc.ry = (int)(v[1] * 182.04445f) + base; s_fc.dist = v[2];
        }
    }
    if (d2s_test()) {
        static int s_n; static unsigned s_no;
        if (first) { s_n = 0; s_no = s_fc.no; }
        if (s_no == s_fc.no && s_n++ < 6) {
            fprintf(stderr, "[%s] fall camera frame %d: at %.2f %.2f %.2f -> %.2f %.2f %.2f, faller y %.2f hip %.2f, jumper y %.2f hip %.2f\n", tag(s), s_n,
                    pos[0], pos[1], pos[2], look[0], look[1], look[2], MEMF(D2S_PLAYERS + (uint32_t)s_fc.f * 0x68u + 8u), hip_y(s_fc.f),
                    MEMF(D2S_PLAYERS + (uint32_t)(s_fc.f ^ 1) * 0x68u + 8u), hip_y(s_fc.f ^ 1));
            fflush(stderr);
        }
    }
    rx = s_fc.rx; ry = s_fc.ry; dist = s_fc.dist;
    {
        const uint8_t *r = cam_b(0xF), *fv = cam_b(0x12);
        if ((r[1] == 1 || first) && r[0] > 1) MEMF(cam + 0x34u) = s_fc.roll * 0.017453292f;
        if ((fv[1] == 1 || first) && fv[0] > 1) MEMF(cam + 0x30u) = s_fc.fov * 0.017453292f;
    }
    for (i = 0; i < 3; i++) { s_fc.v[0][i] += cam_kf(4 + i); s_fc.v[1][i] += cam_kf(0xB + i); }
    s_fc.fov += cam_kf(0x14); s_fc.roll += cam_kf(0x11);
    mode = cam_b(0xE)[0];
    if (mode == 0) {
        float h = cosf(ang(rx)) * dist;
        pos[0] = look[0] + sinf(ang(ry)) * h; pos[1] = look[1] + sinf(ang(rx)) * dist; pos[2] = look[2] + cosf(ang(ry)) * h;
    } else if (mode == 2) {
        float h = cosf(ang(rx)) * dist;
        look[1] = pos[1] - sinf(ang(rx)) * dist; look[0] = pos[0] - sinf(ang(ry)) * h; look[2] = pos[2] - cosf(ang(ry)) * h;
    }
    for (i = 0; i < 3; i++) { MEMF(cam + (uint32_t)i * 4u) = pos[i]; MEMF(cam + 0x10u + (uint32_t)i * 4u) = look[i]; }
    {
        MEM8(cam + 0xABEu) = 0; MEM8(cam + 0xAC4u) = 0;
        MEM8(cam + 0xABDu) = mode <= 2 ? mode : 1;
        if (mode != 0 && mode != 2) {
            float dx = pos[0] - look[0], dy = pos[1] - look[1], dz = pos[2] - look[2], h = sqrtf(dx * dx + dz * dz);
            ry = (int)(atan2f(dx, dz) * 10430.378f);
            rx = (int)(atan2f(dy, h > 0.0f ? h : 1.0f) * 10430.378f);
            dist = sqrtf(dx * dx + dy * dy + dz * dz);
        }
        MEM32(cam + 0x20u) = (uint32_t)rx; MEM32(cam + 0x24u) = (uint32_t)ry; MEMF(cam + 0x2Cu) = dist;
    }
    {
        const uint8_t *e = cam_b(0x15);
        float val = cam_kf(0x16), y;
        switch (e[0]) {
        case 1: case 2: case 3:
            y = e[0] == 1 ? hip_y(s_fc.f) : e[0] == 2 ? hip_y(s_fc.f ^ 1) : (hip_y(0) + hip_y(1)) * 0.5f;
            adv = val > y; break;
        case 4: adv = in_stage_fall(s_fc.f); break;
        case 5: adv = in_stage_fall(s_fc.f ^ 1); break;
        case 6: { uint32_t p = D2S_PLAYERS + (uint32_t)(s_fc.f ^ 1) * 0x68u; adv = MEM8(p + 0x33) == 1 && MEM16(p + 0x2E) == 0x39u; } break;
        default: {   /* the two near the ground at the other fighter, and that one at the foot of the stairs, where there are any */
            uint32_t pg = D2S_PLAYERS + (uint32_t)(s_fc.f ^ 1) * 0x68u;
            float gx = MEMF(pg + 4u), gz = MEMF(pg + 0xCu);
            adv = cam_foot(doa2u_stage_info(s)->doa2u_id, d2s_area(s), gx, gz) < 1.0f
               && (MEMF(D2S_PLAYERS + 8u) + MEMF(D2S_PLAYERS + 0x68u + 8u)) * 0.5f - d2s_ground_height(gx, gz) < 2.0f;
        } break;
        }
        if (adv) {
            if (++s_fc.kf < s_fc.n) { cam_load(); s_fc.fresh = 1; }
            else {
                s_fc.on = 0;
                MEM8(cam + 0xABEu) = e[1] ? 0 : 1;
                MEM8(cam + 0xABDu) = s_fc.mode0;
                cam_back(cam);
            }
        }
    }
    return 1;
}

/* ── the frame: fall edges and stairs ─────────────────────────────────── */
/* a faller `pen` past an edge whose outward normal is (nx, nz) is put back on
 * it; on an air trajectory (0xA28C0) moving into the edge, that part of its
 * air velocity is reflected at half speed (0x105380's type 0x19) */
static void edge_hold(uint32_t p, int f, float nx, float nz, float pen)
{
    uint32_t sv[4] = { eax, ecx, edx, edi };
    float vx = MEMF(A_AIR_VX + (uint32_t)f * 4u), vz = MEMF(A_AIR_VZ + (uint32_t)f * 4u), n = nx * vx + nz * vz;
    int air;
    MEMF(p + 4) -= pen * nx;
    MEMF(p + 0xC) -= pen * nz;
    edi = (uint32_t)f;
    PUSH32(esp, 0); sub_000A28C0();
    air = LO8(eax) != 0;
    eax = sv[0]; ecx = sv[1]; edx = sv[2]; edi = sv[3];
    if (air && n > 0.0f) {
        MEMF(A_AIR_VX + (uint32_t)f * 4u) = vx - 1.5f * n * nx;
        MEMF(A_AIR_VZ + (uint32_t)f * 4u) = vz - 1.5f * n * nz;
    }
}
/* the point past a single segment within its extent (TestFallEdgeSegment
 * 0x101500; the first one hit counts, QueryFallEdgeShapes 0x101620) */
static int edge_push(uint32_t p, int f, float ax, float az, float bx, float bz)
{
    float dx = bx - ax, dz = bz - az, len = sqrtf(dx * dx + dz * dz), sn, cs, px, pz, along, pen;
    if (len < 1e-6f) return 0;
    sn = dx / len; cs = dz / len;
    px = MEMF(p + 4) - ax; pz = MEMF(p + 0xC) - az;
    along = sn * px + cs * pz;
    pen = cs * px - sn * pz;
    if (along < 0.0f || along > len || pen <= 0.0f) return 0;
    edge_hold(p, f, cs, -sn, pen);
    return 1;
}
/* fighter f (its Player record p) against n polyline sets at DOA2.xbe `va`,
 * DOA2U's QueryBoundaryPolylines 0x105080: only the segment NEAREST to the
 * fighter over all the sets counts, and it holds the fighter when that one is
 * passed (or, off a segment's end, past the corner its neighbour makes).
 * 2026-12-23: until now every segment was tested alone, at any distance, so
 * a faller going through the opening between two sets was thrown onto a
 * segment 4.5 away (Aerial Gardens' basin). 1 held. */
int d2s_fall_edge_sets(uint32_t p, int f, uint32_t va, unsigned n)
{
    const uint8_t *sets = xb(va, n * 8u);
    float x = MEMF(p + 4), z = MEMF(p + 0xC), best = 3.4028235e+38f, nx = 0, nz = 0;
    unsigned i, k;
    int in = 0;
    if (!sets) return 0;
    for (i = 0; i < n; i++) {
        uint32_t pts; unsigned c = sets[i * 8u + 4];
        const float *q;
        memcpy(&pts, sets + i * 8u, 4);
        if (c < 2 || !(q = (const float *)xb(pts, c * 8u))) continue;
        for (k = 0; k + 1 < c; k++) {
            const float *a = q + k * 2, *b = a + 2;
            float px = x - a[0], pz = z - a[1], dx = b[0] - a[0], dz = b[1] - a[1];
            float cross = px * dz - pz * dx, dot = pz * dz + px * dx, l2 = dx * dx + dz * dz, d, ux, uz;
            int hit;
            if (dot < 0.0f) {
                hit = k > 0 && cross > 0.0f && (a[1] - a[-1]) * dx - (a[0] - a[-2]) * dz < 0.0f;
                d = sqrtf(px * px + pz * pz);
                ux = px; uz = pz;
            } else if (dot > l2) {
                hit = k + 2 < c && cross > 0.0f && (b[2] - b[0]) * dz - (b[3] - b[1]) * dx < 0.0f;
                px = x - b[0]; pz = z - b[1];
                d = sqrtf(px * px + pz * pz);
                ux = px; uz = pz;
            } else {
                hit = cross > 0.0f;
                d = l2 > 0.0f ? fabsf(cross) / sqrtf(l2) : 0.0f;
                ux = dz; uz = -dx;
            }
            if (!(d < best)) continue;
            best = d; in = hit;
            if (hit) {
                float l = sqrtf(ux * ux + uz * uz);
                if (l > 0.0f) { nx = ux / l; nz = uz / l; } else in = 0;
            }
        }
    }
    if (!in) return 0;
    edge_hold(p, f, nx, nz, best);
    if (d2s_test()) { fprintf(stderr, "[%s] fall edge: fighter %d held, %.2f past it at %.2f %.2f\n", tag(d2s_current()), f, best, x, z); fflush(stderr); }
    return 1;
}
/* calls fn(a, b) for each segment of an area's edge data (kind 0 segments,
 * kind 1 polyline sets); stops at a non-zero return */
static int edges_walk(uint32_t va, unsigned n, int kind, int (*fn)(void *ctx, const float *a, const float *b), void *ctx)
{
    unsigned i, k;
    if (!va || !n) return 0;
    if (kind == 0) {
        const float *e = (const float *)xb(va, n * 16u);
        if (!e) return 0;
        for (i = 0; i < n; i++) if (fn(ctx, e + i * 4, e + i * 4 + 2)) return 1;
        return 0;
    }
    {
        const uint8_t *sets = xb(va, n * 8u);
        if (!sets) return 0;
        for (i = 0; i < n; i++) {
            uint32_t pts; unsigned c = sets[i * 8u + 4];
            const float *p;
            memcpy(&pts, sets + i * 8u, 4);
            if (c < 2 || !(p = (const float *)xb(pts, c * 8u))) continue;
            for (k = 0; k + 1 < c; k++) if (fn(ctx, p + k * 2, p + k * 2 + 2)) return 1;
        }
    }
    return 0;
}
typedef struct { uint32_t p; int f; } PushCtx;
static int push_cb(void *ctx, const float *a, const float *b)
{
    PushCtx *c = (PushCtx *)ctx;
    return edge_push(c->p, c->f, a[0], a[1], b[0], b[1]);
}
static int cross_cb(void *ctx, const float *a, const float *b)
{
    const float *q = (const float *)ctx;   /* {x, z} */
    float dx = b[0] - a[0], dz = b[1] - a[1], len = sqrtf(dx * dx + dz * dz), along, pen;
    if (len < 1e-6f) return 0;
    along = (dx * (q[0] - a[0]) + dz * (q[1] - a[1])) / len;
    pen = (dz * (q[0] - a[0]) - dx * (q[1] - a[1])) / len;
    return along >= 0.0f && along <= len && pen > 0.0f;
}
/* testing (rollback.495): DOA3_D2S_HIT="n,vx,vz,ax,az" a fall in a real
 * fight on any imported stage, after kokuan.c's DOA3_NK_HIT: from the
 * n-th live frame P1 (the victim) is put at (vx, vz) and P2 at (ax, az),
 * again every 150 frames until a fall starts; P1's pad is left idle, so the
 * CPU knocks it about. Each frame is logged; screenshots follow the fall
 * and the run ends 300 frames after it (DOA3_D2S_HIT_LEN). A fall is a change of stage or of
 * area from the one the probe started in (DOA3_YOZTEST_AREA picks it).
 * DOA3_D2S_HIT2="vx,vz,ax,az" a second fall in the same round: once the
 * first transition is over, the fighters are put there and the probe runs
 * again from the new stage and area (Aerial Gardens' ring -> garden ->
 * lower stage). */
void d3d8_screenshot_request(void);
/* neutral or moving, no wall reaction, not falling, not on an air trajectory */
static int probe_idle(uint32_t f)
{
    uint32_t p = D2S_PLAYERS + f * 0x68u, sv[4] = { eax, ecx, edx, edi };
    uint8_t st = MEM8(p + 0x33);
    int air;
    if (st > 2 || MEM8(p + 0x40) || MEM8(A_FALLING + f)) return 0;
    edi = f;
    PUSH32(esp, 0); sub_000A28C0();
    air = LO8(eax) != 0;
    eax = sv[0]; ecx = sv[1]; edx = sv[2]; edi = sv[3];
    return !air;
}
/* testing: what DOA3's wall rules answer for each wall type on this stage */
static void wall_rules_log(int s)
{
    static const uint8_t k[5] = { 0x0A, 0x0C, 0x0D, 0x14, 0x18 };
    uint32_t sv[4] = { eax, ecx, edx, esp };
    int i;
    for (i = 0; i < 5; i++) {
        int full, find, thr0, thr1;
        eax = k[i]; PUSH32(esp, 0); sub_000AB240(); full = LO8(eax);
        eax = k[i]; PUSH32(esp, 0); sub_000AB2E0(); find = LO8(eax);
        ecx = k[i]; edx = 0; PUSH32(esp, 0); sub_000AB380(); thr0 = LO8(eax);
        ecx = k[i]; edx = 1; PUSH32(esp, 0); sub_000AB380(); thr1 = LO8(eax);
        fprintf(stderr, "[%s] wall rules: type %02X full splat %d, full for searches %d, wall throws: ordinary %d, low-wall %d%s\n",
                tag(s), k[i], full, find, thr0, thr1, esp != sv[3] ? " (STACK)" : "");
    }
    eax = sv[0]; ecx = sv[1]; edx = sv[2]; esp = sv[3];
    fprintf(stderr, "[%s] wall rules: throws over the rails %d\n", tag(s), d2s_rail_stage());
    fflush(stderr);
}
static void hit_probe(int s, int live)
{
    static int s_at = -1, s_t = -1, s_fell = -1, s_s0 = -1, s_a0, s_two, s_put;   /* s_two: 1 a second fall asked, 2 under way */
    static int s_every = 20, s_len = 300;
    static float s_p[4], s_p2[4];
    int f;
    if (s_at < 0) {
        const char *v = getenv("DOA3_D2S_HIT"), *v2 = getenv("DOA3_D2S_HIT2");
        s_at = 0;
        if (v && *v && sscanf(v, "%d,%f,%f,%f,%f", &s_at, &s_p[0], &s_p[1], &s_p[2], &s_p[3]) != 5) s_at = 0;
        v = getenv("DOA3_D2S_HIT_SHOTS"); if (v && atoi(v) > 0) s_every = atoi(v);   /* frames between shots */
        v = getenv("DOA3_D2S_HIT_LEN"); if (v && atoi(v) > 0) s_len = atoi(v);   /* frames after the fall */
        s_two = v2 && *v2 && sscanf(v2, "%f,%f,%f,%f", &s_p2[0], &s_p2[1], &s_p2[2], &s_p2[3]) == 4;
    }
    if (s_two == 1 && s_fell >= 0 && live && s_t - s_fell >= 60 && !MEM8(A_TIER_DONE) && !MEM8(A_FALLING) && !MEM8(A_FALLING + 1u)) {
        s_two = 2; s_fell = -1; s_s0 = s; s_a0 = d2s_area(s);
        memcpy(s_p, s_p2, sizeof s_p);
        fprintf(stderr, "[%s] probe: second fall from area %d (tier byte %u) at %d\n", tag(s), s_a0, MEM8(A_TIER), s_t);
    }
    if (s_at <= 0 || (!live && s_fell < 0)) return;
    if (s_t < 0) {
        static int s_live;
        if (++s_live < s_at) return;
        s_t = 0; s_s0 = s; s_a0 = d2s_area(s);
        wall_rules_log(s);
    }
    if (s_fell < 0)
        for (f = 0; f < 2; f++)
            if ((MEM8(D2S_PLAYERS + (uint32_t)f * 0x68u + 0x40u) == 4 && !d2s_danger_stage()) || MEM8(A_FALLING + (uint32_t)f) || MEM8(A_TIER_DONE) ||
                s != s_s0 || d2s_area(s) != s_a0) {
                const char *v = getenv("DOA3_D2S_HP");   /* the falling P1's health: 1, and the landing is the KO (the replay then has the fall) */
                s_fell = s_t; fprintf(stderr, "[%s] probe: a fall began at %d\n", tag(s), s_t);
                if (v && *v) MEM16(D2S_PLAYERS + 0x20u) = (uint16_t)atoi(v);
            }
    /* asked every 150 frames, done once both stand on the ground: a fighter
     * hit or in the air is never moved */
    if (s_fell < 0 && s_t % 150 == 0) s_put = 3;
    if (s_fell < 0 && s_put > 0 && probe_idle(0) && probe_idle(1)) {
        s_put--;
        MEMF(D2S_PLAYERS + 4u) = s_p[0]; MEMF(D2S_PLAYERS + 0xCu) = s_p[1];
        MEMF(D2S_PLAYERS + 0x68u + 4u) = s_p[2]; MEMF(D2S_PLAYERS + 0x68u + 0xCu) = s_p[3];
    }
    d2s_test_analog = 0; d2s_test_buttons = 0;
    {   /* DOA3_D2S_PAD=bits (hex): P1 holds those analog buttons between the moves (4 the guard, so the CPU throws) */
        static int s_pad = -1;
        if (s_pad < 0) { const char *v = getenv("DOA3_D2S_PAD"); s_pad = v && *v ? (int)strtoul(v, NULL, 16) : 0; }
        if (s_pad && s_fell < 0 && s_put <= 0 && s_t % 150 >= 10 && s_t % 150 < 140) d2s_test_analog = (unsigned char)s_pad;
    }
    if (s_fell >= 0 || s_t % 30 == 0 || MEM8(D2S_PLAYERS + 0x40u) || MEM8(D2S_PLAYERS + 0xA8u) || MEM8(D2S_VA(0x9B2568u)) || MEM8(D2S_VA(0x9B2569u))) {
        char line[1024];
        int n = snprintf(line, sizeof line, "[%s] probe %4d: done %u tier %u area %d tid %d faller %u bank %u |", tag(s), s_t,
                         MEM8(A_TIER_DONE), MEM8(A_TIER), d2s_area(s), s_tid[s], MEM8(A_FALLER), MEM8(D2S_VA(0xC59865u)));
        for (f = 0; f < 2; f++) {
            uint32_t p = D2S_PLAYERS + (uint32_t)f * 0x68u;
            n += snprintf(line + n, sizeof line - (size_t)n, " P%d mv %04X wall %02X hw %u ov %u %6.2f %5.2f %6.2f splat %u st %02X 50:%u 51:%02X fl %u |", f + 1,
                          MEM16(p + P_MOVE), MEM8(D2S_VA(0x9B2894u) + (uint32_t)f), MEM8(D2S_VA(0x9B2568u) + (uint32_t)f), MEM8(D2S_VA(0x9B270Cu) + (uint32_t)f),
                          MEMF(p + 4), MEMF(p + 8), MEMF(p + 0xC), MEM8(p + 0x40), MEM8(p + 0x33), MEM8(p + 0x50), MEM8(p + 0x51),
                          MEM8(A_FALLING + (uint32_t)f));
            n += snprintf(line + n, sizeof line - (size_t)n, " land %.2f %.2f %.2f v %.3f %.3f |", MEMF(A_LANDING + f * 0x10u), MEMF(A_LANDING + f * 0x10u + 4u),
                          MEMF(A_LANDING + f * 0x10u + 8u), MEMF(A_AIR_VX + (uint32_t)f * 4u), MEMF(A_AIR_VZ + (uint32_t)f * 4u));
        }
        fprintf(stderr, "%s\n", line);
        fflush(stderr);
    }
    if (s_fell >= 0 && s_t - s_fell < s_len && (s_t - s_fell) % s_every == 0) d3d8_screenshot_request();
    ++s_t;
    if ((s_fell >= 0 && s_t - s_fell >= s_len) || s_t >= (s_two ? 6000 : 3000)) { fprintf(stderr, "[%s] probe done; exiting\n", tag(s)); d2s_test_exit(); }
}

static void stair_foot(int s, int a);
void d2s_tiers_frame(int live)
{
    int s = d2s_current(), a, f;
    const D2STiers *t;
    if (d2s_test() && s >= 0) hit_probe(s, live);   /* 2026-12-20: any imported stage (a wall test on a single-tier one runs its 3000 frames) */
    if (s < 0 || !(t = s_t[s]) || !live || MEM8(A_PAUSED) == 1 || !d2s_live_fight()) return;
    a = d2s_area(s);
    if (a < 0 || a >= D2S_AREAS) return;
    /* the fall edges: a FALLING fighter is held inside them until its fall ends */
    if (t->edges[a].n && !MEM8(A_TIER_DONE))
        for (f = 0; f < 2; f++) {
            PushCtx c;
            if (MEM8(A_FALLING + (uint32_t)f) != 1) continue;
            c.p = D2S_PLAYERS + (uint32_t)f * 0x68u; c.f = f;
            if (t->edges[a].kind == 1) d2s_fall_edge_sets(c.p, f, t->edges[a].va, t->edges[a].n);
            else if (edges_walk(t->edges[a].va, t->edges[a].n, 0, push_cb, &c) && d2s_test()) { fprintf(stderr, "[%s] fall edge: fighter %d held\n", tag(s), f); fflush(stderr); }
        }
    /* the stairs: a fighter past the area's stair edge switches the area at
     * once (DOA2U IsStairTransition 0x101D60: no fall, no drop wait) */
    if (t->stairs[a].n)
        for (f = 0; f < 2; f++) {
            float q[2];
            q[0] = MEMF(D2S_PLAYERS + (uint32_t)f * 0x68u + 4u); q[1] = MEMF(D2S_PLAYERS + (uint32_t)f * 0x68u + 0xCu);
            if (!edges_walk(t->stairs[a].va, t->stairs[a].n, 1, cross_cb, q)) continue;
            s_tid[s] = t->stairs[a].tid;
            s_fall_no++;
            fprintf(stderr, "[%s] stair transition %d: fighter %d, area %d -> %d\n", tag(s), t->stairs[a].tid, f, a, t->stairs[a].to);
            fflush(stderr);
            d2s_set_area(s, t->stairs[a].to);
            break;
        }
    stair_foot(s, a);
}
/* DOA2U 0x10EBE0's stair case: a throw that ended on the stair with both
 * fighters at its foot (floor type 6 / 7) goes on to the next area, no fall.
 * DOA2U asks it on its stair throws' landing move, which DOA3 has none of:
 * here whenever nobody is falling or tumbling */
static void stair_foot(int s, int a)
{
    int f, na, tid;
    if (MEM8(A_TIER_DONE) || !d2s_stair_now()) return;
    for (f = 0; f < 2; f++) {
        uint32_t p = D2S_PLAYERS + (uint32_t)f * 0x68u;
        int t = doa2u_stage_floor_type(s, a, MEMF(p + 4u), MEMF(p + 0xCu));
        if ((t != 6 && t != 7) || MEM8(p + 0x50u) || MEM8(A_FALLING + (uint32_t)f) || d2s_tumbling(f)) return;
    }
    na = next_of(s, 0, &tid);
    if (na < 0 || na >= D2S_AREAS || na == a || row_swaps(s, na) || doa2u_stage_area_section(s, na) < 0) return;
    fprintf(stderr, "[%s] both at the stair's foot: transition %d, area %d -> %d\n", tag(s), tid, a, na);
    fflush(stderr);
    s_tid[s] = tid;
    d2s_set_area(s, na);
}
/* a transition began: a new fall camera shot may start */
void d2s_tiers_switched(void) { s_fall_no++; }
