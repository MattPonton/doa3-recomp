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
 *            area switches at once, no fall).
 *
 * DOA3's tier byte 0xC59863 stays 0 / 1; the real area is d2s_area. A
 * stage describes itself once with d2s_tiers_set (d2s.h D2STiers). Koku An
 * keeps its own copies of the fall code (kokuan.c, the template of the
 * shared ones here) and registers nothing: its behaviour is unchanged. */
#define RECOMP_GENERATED_CODE
#include "recomp_types.h"
#include "gen/recomp_funcs.h"
#include "d2s.h"
#include "../doa2u_xbe.h"
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

uint32_t xbox_HeapAllocHigh(uint32_t size, uint32_t alignment);

#define A_TIER       0xC59863u
#define A_TIER_PREV  0xC59864u
#define A_TIER_DONE  0xC59862u
#define A_PAUSED     0x5A27A0u
#define A_FALLING    0x9B26BCu   /* byte a fighter: DOA2U's FallingState FALLING */
#define A_FALLER     0x59301Cu   /* the transition's faller (DOA2U TransitionState) */
#define A_AIR_VX     0x5CE7D8u
#define A_AIR_VZ     0x5CE764u
#define A_LANDING    0x5CE8CCu   /* {x, ground y, z} 0x10 a fighter (AirTargetPositions) */
#define X_TRANS_2U   0x6A7E98u   /* DOA2U's TransitionDefinitions: 0xC-byte rows {id, type, -, ExtraInfo *, drop} */
#define X_SHOTS      0x64A560u   /* DOA2U's scripted transition shots {script, keyframes, stage, TID, fighter} */
#define EXTRA_SIZE   0x14u

uint32_t g_tier_partner = 0x2FF818u, g_tier_partner_last = 0x4Du, g_trans_defs = 0x21FC58u;

static const D2STiers *s_t[D2S_COUNT];
static int s_tid[D2S_COUNT], s_prev[D2S_COUNT];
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
    while (n3 < 64 && MEM8(0x21FC58u + n3 * 12u) != 0xFFu) n3++;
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
    memcpy((void *)XBOX_PTR(t), (const void *)XBOX_PTR(0x21FC58u), n3 * 12u);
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
        memcpy((void *)XBOX_PTR(t), (const void *)XBOX_PTR(0x2FF818u), 0x4Eu);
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
    else { *x = MEMF(0x5A26C4u); *z = MEMF(0x5964F4u); }   /* as 0xDBCC0: the camera's target */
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
    MEM8(A_TIER_PREV) = MEM8(A_TIER);
    MEM8(A_TIER) = (uint8_t)d2s_tier_of_area(tgt, na);
    s_pend_stage = tgt; s_pend_from = s; s_pend_area = na;
    s_tid[s] = s_tid[tgt] = tid;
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
        d2s_area_put(s, 0);
        if (!d2s_replay()) s_tid[s] = 0;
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
/* after 0xA1F00 (EAX the fighter): DOA2U's FUN_0014AF60, the stage's
 * landing point, over DOA3's prediction */
void d2s_landing(uint32_t f)
{
    int s = d2s_current();
    float p[3];
    if (s < 0 || !s_t[s] || !s_t[s]->landing || f > 1) return;
    if (!s_t[s]->landing((int)f, p)) return;
    MEMF(A_LANDING + f * 0x10u) = p[0];
    MEMF(A_LANDING + f * 0x10u + 4u) = p[1];
    MEMF(A_LANDING + f * 0x10u + 8u) = p[2];
}
/* 0xA72A0 (gen hand edit in the drop test of cases 0 / 1): DOA2U's
 * immediate switch (0x108200: no wait for the drop) for the TID the switch
 * would take, or a stair TID */
int d2s_immediate_switch(void)
{
    int s = d2s_current(), tid, f = (int8_t)MEM8(0x9B243Eu);
    if (s < 0 || !s_t[s] || f < 0 || f > 1) return 0;
    if (next_of(s, (uint32_t)f, &tid) < 0) return 0;
    return ((s_t[s]->immediate_tids | s_t[s]->stair_tids) >> tid) & 1u;
}
int d2s_stage_fall_throw_off(void)
{
    int s = d2s_current(), a;
    if (s < 0 || !s_t[s]) return 0;
    a = d2s_area(s);
    return a >= 0 && a < 16 && (s_t[s]->cliff_throws_off >> a & 1u);
}

/* ── the jump anchors (DOA2U GetStageTransitionAnchor 0x14B010) ─────── */
int d2s_transition_active(void)
{
    int s = d2s_current(), tid;
    if (s < 0 || !s_t[s] || MEM8(A_TIER_DONE) != 1) return 0;
    tid = s_tid[s];
    return tid > 0 && tid < D2S_TID_MAX && s_t[s]->jump_anchors[tid].n;
}
void d2s_jump_anchor(void)
{
    int s = d2s_current(), tid, i, k = 0;
    const float *a;
    float x, z, best = 1e6f;
    uint32_t n;
    if (s < 0 || !s_t[s]) return;
    tid = s_tid[s];
    n = tid > 0 && tid < D2S_TID_MAX ? s_t[s]->jump_anchors[tid].n : 0;
    if (!n || !(a = (const float *)xb(s_t[s]->jump_anchors[tid].va, n * 16u))) { MEM8(0x9B2832u) = 0xFFu; return; }
    if (MEM8(0x9B2832u) != 0xFFu) { x = MEMF(0x9B26C4u); z = MEMF(0x9B26CCu); }
    else { uint32_t p = D2S_PLAYERS + (uint32_t)MEM8(A_FALLER) % 2u * 0x68u; x = MEMF(p + 4); z = MEMF(p + 0xC); }
    for (i = 0; i < (int)n; i++) {
        float dx = a[i * 4] - x, dz = a[i * 4 + 2] - z, d = sqrtf(dx * dx + dz * dz);
        if (d < best) { best = d; k = i; }
    }
    for (i = 0; i < 4; i++) MEMF(0x9B26C4u + (uint32_t)i * 4u) = a[k * 4 + i];
    MEM8(0x9B2832u) = 0;
}

/* ── the fall camera: DOA2U's scripted shots (kokuan.c nk_fall_camera,
 * generalised to any stage's 0x64A560 rows: stage, TID and fighter keys,
 * -1 any; the first group of matches, one picked at random) ───────── */
#define CAM_KF 0x5Cu
static struct {
    uint32_t cam;
    int on, kf, n, f, stage;
    uint8_t script[8 * CAM_KF];
    float v[2][3], roll, fov, dist;
    int rx, ry;
    unsigned no;
    uint8_t mode0;
} s_fc;
static unsigned s_fall_no;   /* transitions so far (a shot belongs to one) */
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
    if (s < 0 || !s_t[s] || !s_t[s]->fall_shots) return 0;
    if (s_fc.cam == cam && s_fc.no == s_fall_no && !s_fc.on) {
        if (MEM8(cam + 0xAC2u)) cam_back(cam);
        return 1;
    }
    if (MEM8(cam + 0xAC2u) && s_fc.cam == cam && s_fc.no == s_fall_no && s_fc.on) {
        MEM8(cam + 0xABEu) = 0; MEM8(cam + 0xAC4u) = 0;
    } else if (MEM8(cam + 0xAC2u) || s_fc.cam != cam) {
        const uint8_t *t = xb(X_SHOTS, 0xA8u * 20u);
        uint32_t pick[3];
        int n = 0, tid = s_tid[s], id2u = doa2u_stage_info(s)->doa2u_id, ch_id;
        s_fc.cam = 0; s_fc.on = 0;
        if (!t) return 0;
        s_fc.f = MEM8(A_FALLER) & 1;
        ch_id = MEM8(D2S_PLAYERS + (uint32_t)s_fc.f * 0x68u + 1u);   /* DOA3's character ids follow DOA2U's FIGHTER_ID */
        for (i = 0; i < 0xA8 && n < 3; i++) {
            int32_t e[5], g[5];
            memcpy(e, t + i * 20, 20);
            if (!((e[2] < 0 || e[2] == id2u) && (e[3] < 0 || e[3] == tid) && (e[4] < 0 || e[4] == ch_id))) continue;
            if (e[2] < 0 && e[3] < 0 && e[4] < 0) break;   /* the catch-all row: DOA3's own shot then */
            if (n) { memcpy(g, t + pick[0] * 20, 20); if (g[2] != e[2] || g[3] != e[3] || g[4] != e[4]) break; }
            if (e[1] > 0 && e[1] <= 8) pick[n++] = (uint32_t)i;
        }
        if (!n) return 0;
        {
            int32_t e[5];
            const uint8_t *sc;
            memcpy(e, t + pick[d2s_live_frames % (unsigned)n] * 20, 20);
            if (!(sc = xb((uint32_t)e[0], (uint32_t)e[1] * CAM_KF))) return 0;
            memcpy(s_fc.script, sc, (size_t)e[1] * CAM_KF);
            s_fc.n = e[1];
            fprintf(stderr, "[%s] fall camera: TID %d, faller %d, shot %08X (%d of %d)\n", tag(s), tid, s_fc.f, (unsigned)e[0],
                    (int)(d2s_live_frames % (unsigned)n) + 1, n);
            fflush(stderr);
        }
        s_fc.cam = cam; s_fc.on = 1; s_fc.kf = 0; s_fc.no = s_fall_no; s_fc.stage = s;
        s_fc.rx = s_fc.ry = 0; s_fc.dist = 0.0f;
        cam_load();
        {
            uint32_t r[6] = { eax, ecx, edx, ebx, esi, edi };
            eax = cam; PUSH32(esp, 0); sub_00029570();
            eax = r[0]; ecx = r[1]; edx = r[2]; ebx = r[3]; esi = r[4]; edi = r[5];
        }
        s_fc.mode0 = MEM8(cam + 0xABDu);
        MEM8(cam + 0xABEu) = 0; MEM8(cam + 0xAC4u) = 0;
        first = 1;
    }
    for (i = 0; i < 3; i++) { pos[i] = MEMF(cam + (uint32_t)i * 4u); look[i] = MEMF(cam + 0x10u + (uint32_t)i * 4u); }
    for (ch = 0; ch < 2; ch++) {
        const uint8_t *c = cam_b(ch * 7);
        float *v = s_fc.v[ch];
        if (c[3] != 1 && !first) continue;
        if (c[0] == 0 || c[0] == 1) {
            float *dst = c[0] == 0 ? look : pos;
            if (!cam_point(c[1], o)) continue;
            if (c[2] == 1) { o[0] += v[0]; o[1] += v[1]; o[2] += v[2]; }
            dst[0] = o[0]; dst[1] = o[1]; dst[2] = o[2];
        } else if (c[0] == 2) {
            int base;
            if (c[1] == 2) base = 0;
            else if (c[1] == 8) base = (int)MEM32(D2S_PLAYERS + ((s_fc.f & 1) ? 0u : 0x68u) + 0x14u);
            else if (c[1] == 9) base = (int)MEM32(D2S_PLAYERS + ((s_fc.f & 1) ? 0x68u : 0u) + 0x14u);
            else if (c[1] == 7) {   /* the angle between the fighters */
                float dx = MEMF(D2S_PLAYERS + 0x68u + 4u) - MEMF(D2S_PLAYERS + 4u), dz = MEMF(D2S_PLAYERS + 0x68u + 0xCu) - MEMF(D2S_PLAYERS + 0xCu);
                base = (int)(atan2f(dx, dz) * 10430.378f);
            } else continue;
            s_fc.rx = (int)(v[0] * 182.04445f); s_fc.ry = (int)(v[1] * 182.04445f) + base; s_fc.dist = v[2];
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
        }
        if (adv) {
            if (++s_fc.kf < s_fc.n) cam_load();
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
/* push a point out across a segment (a, b) when on its positive side
 * within its extent (Koku An's fall edges, 0x105380); 1 pushed */
static int edge_push(uint32_t p, int f, float ax, float az, float bx, float bz)
{
    float dx = bx - ax, dz = bz - az, len = sqrtf(dx * dx + dz * dz), sn, cs, px, pz, along, pen;
    if (len < 1e-6f) return 0;
    sn = dx / len; cs = dz / len;
    px = MEMF(p + 4) - ax; pz = MEMF(p + 0xC) - az;
    along = sn * px + cs * pz;
    pen = cs * px - sn * pz;
    if (along < 0.0f || along > len || pen <= 0.0f) return 0;
    MEMF(p + 4) -= pen * cs;
    MEMF(p + 0xC) += pen * sn;
    {   /* a fighter on an air trajectory (0xA28C0) moving into the edge: that part of its air velocity reflected at half speed */
        uint32_t sv[4] = { eax, ecx, edx, edi };
        float vx = MEMF(A_AIR_VX + (uint32_t)f * 4u), vz = MEMF(A_AIR_VZ + (uint32_t)f * 4u), n = cs * vx - sn * vz;
        int air;
        edi = (uint32_t)f;
        PUSH32(esp, 0); sub_000A28C0();
        air = LO8(eax) != 0;
        eax = sv[0]; ecx = sv[1]; edx = sv[2]; edi = sv[3];
        if (air && n > 0.0f) {
            MEMF(A_AIR_VX + (uint32_t)f * 4u) = vx - 1.5f * n * cs;
            MEMF(A_AIR_VZ + (uint32_t)f * 4u) = vz + 1.5f * n * sn;
        }
    }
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
typedef struct { uint32_t p; int f, pushed; } PushCtx;
static int push_cb(void *ctx, const float *a, const float *b)
{
    PushCtx *c = (PushCtx *)ctx;
    c->pushed |= edge_push(c->p, c->f, a[0], a[1], b[0], b[1]);
    return 0;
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
 * and the run ends 300 frames after it. */
void d3d8_screenshot_request(void);
static void hit_probe(int s, int live)
{
    static int s_at = -1, s_t = -1, s_fell = -1, s_s0 = -1;
    static float s_p[4];
    int f;
    if (s_at < 0) {
        const char *v = getenv("DOA3_D2S_HIT");
        s_at = 0;
        if (v && *v && sscanf(v, "%d,%f,%f,%f,%f", &s_at, &s_p[0], &s_p[1], &s_p[2], &s_p[3]) != 5) s_at = 0;
    }
    if (s_at <= 0 || (!live && s_fell < 0)) return;
    if (s_t < 0) {
        static int s_live;
        if (++s_live < s_at) return;
        s_t = 0; s_s0 = s;
    }
    if (s_fell < 0)
        for (f = 0; f < 2; f++)
            if ((MEM8(D2S_PLAYERS + (uint32_t)f * 0x68u + 0x40u) == 4 && !d2s_danger_stage()) || MEM8(A_FALLING + (uint32_t)f) || MEM8(A_TIER_DONE) ||
                s != s_s0 || d2s_area(s) != 0) { s_fell = s_t; fprintf(stderr, "[%s] probe: a fall began at %d\n", tag(s), s_t); }
    if (s_fell < 0 && s_t % 150 < 3) {
        MEMF(D2S_PLAYERS + 4u) = s_p[0]; MEMF(D2S_PLAYERS + 0xCu) = s_p[1];
        MEMF(D2S_PLAYERS + 0x68u + 4u) = s_p[2]; MEMF(D2S_PLAYERS + 0x68u + 0xCu) = s_p[3];
    }
    d2s_test_analog = 0; d2s_test_buttons = 0;
    if (s_fell >= 0 || s_t % 30 == 0) {
        char line[512];
        int n = snprintf(line, sizeof line, "[%s] probe %4d: done %u tier %u area %d tid %d faller %u bank %u |", tag(s), s_t,
                         MEM8(A_TIER_DONE), MEM8(A_TIER), d2s_area(s), s_tid[s], MEM8(A_FALLER), MEM8(0xC59865u));
        for (f = 0; f < 2; f++) {
            uint32_t p = D2S_PLAYERS + (uint32_t)f * 0x68u;
            n += snprintf(line + n, sizeof line - (size_t)n, " P%d %6.2f %5.2f %6.2f splat %u st %02X 50:%u 51:%02X fl %u |", f + 1,
                          MEMF(p + 4), MEMF(p + 8), MEMF(p + 0xC), MEM8(p + 0x40), MEM8(p + 0x33), MEM8(p + 0x50), MEM8(p + 0x51),
                          MEM8(A_FALLING + (uint32_t)f));
        }
        fprintf(stderr, "%s\n", line);
        fflush(stderr);
    }
    if (s_fell >= 0 && s_t - s_fell < 300 && (s_t - s_fell) % 20 == 0) d3d8_screenshot_request();
    ++s_t;
    if ((s_fell >= 0 && s_t - s_fell >= 300) || s_t >= 3000) { fprintf(stderr, "[%s] probe done; exiting\n", tag(s)); d2s_test_exit(); }
}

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
            c.p = D2S_PLAYERS + (uint32_t)f * 0x68u; c.f = f; c.pushed = 0;
            edges_walk(t->edges[a].va, t->edges[a].n, t->edges[a].kind, push_cb, &c);
            if (c.pushed && d2s_test()) { fprintf(stderr, "[%s] fall edge: fighter %d held\n", tag(s), f); fflush(stderr); }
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
}
/* a transition began: a new fall camera shot may start */
void d2s_tiers_switched(void) { s_fall_no++; }
