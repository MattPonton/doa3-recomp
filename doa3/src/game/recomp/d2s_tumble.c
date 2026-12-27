/* d2s_tumble.c - DOA2U's stair tumble on the imported stages.
 *
 * DOA2U's stair transitions (IsStairTransition 0x101D60: Safari's outcrop,
 * Shrine's stairway, Great Wall's stairways, ...) do not end where the
 * faller lands: it goes on down the slope in moves of its own until it is
 * at the foot, and the other fighter jumps down when it nearly is there.
 *
 *   0x234..0x237  the start, by how the fall was landed (AnimDef 0x22BC..F)
 *   0x23A         the long roll, over and over the slope (0x22C2)
 *   0x238 / 0x239 the end, face up / down (0x22C0 / 0x22C1), into the
 *                 ordinary lying moves (end states 6 / 7)
 *
 * All seven are hit reactions (PlayerState 9). The rules, by DOA2U function:
 *   0x106480  the landing handler: on a stair TransitionID a landed faller
 *             starts the tumble; over floor type 7 (the slope's foot) the
 *             next transition begins; one lying on the slope tumbles again
 *             (d2s_tumble_landing, before DOA3's 0xAB540);
 *   0x108200  the switch out of a stair area waits for no drop
 *             (d2s_immediate_switch, d2s_tiers.c), and who is then more than
 *             1.0 over the new ground falls (d2s_tumble_switched);
 *             a stage-fall throw skips the stair and the tumble: the switch
 *             onto it goes straight on to the area below, where the pair
 *             lands (d2s_stair_throw, d2s_tiers.c, in 0xA8510);
 *   0xF6A20   a tumbler over the new ground lands whatever its height
 *             (d2s_tumble_lands, 0xA2800);
 *   0xF55A0   a faller onto the slope starts at the nearest point of the
 *             table 0x69EED8 and falls to that point's target
 *             (d2s_tumble_place, in d2s_landing);
 *   0xF63F0   a tumbler off the slope lands 1.6 further on, by the list
 *             0xF2BF0 (d2s_tumble_landing_point, 0xA1F00);
 *   0x1027B0  the other's jump: once the tumbler is within the stair's
 *             reach (0x6E27E8) of floor 7 (d2s_tumble_jump, 0xA6F80);
 *   0x10CF8F  damage: the stage's fall damage for the start's first hit, 1
 *             for each other, never the last health (d2s_tumble_damage,
 *             0xAE290);
 *   0x115CE0  the combo goes on over the stair (0xB5090);
 *   0x107550  no wall splats on a stair (0xA7990);
 *   0xE952D   the body is not tilted to the slope (0x98180).
 *
 * DOA3 has none of it. The moves come as the vault's do (d2s_vault.c): the
 * AnimDefs and motions out of the player's DOA2U files into DOA3's empty
 * common slots at boot, and seven DOA3 common moves carry DOA2U's entries
 * while an imported stage is loaded: 0x4258..0x425A and 0x425C..0x425F,
 * played only by the fall and splat reactions of Lorelei, Azuchi Castle and
 * DOATEC (rows 15-17 of 0x2D3C48 and what they end in). DOA3's end-state
 * table 0x2CBFD0 has other moves at 0xBA / 0xAD, so what follows a tumble
 * move is answered here (0xABF50). */
#define RECOMP_GENERATED_CODE
#include "recomp_types.h"
#include "gen/recomp_funcs.h"
#include "d2s.h"
#include "../doa2u_xbe.h"
#include "../doa2u_stage.h"
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

uint32_t xbox_HeapAllocHigh(uint32_t size, uint32_t alignment);

#define X_HIT_PROPS    0x6AFBE0u   /* DOA2U HitAnimProperty: 16 bytes a move, from 0x1E */
#define X_REACH        0x6E27E8u   /* {f32 reach, u16 stage, u16 TransitionID}, 0xFFFF ends (FUN_00144EA0) */
#define X_PLACE_ROWS   0x69EED8u   /* {u8 stage, u8 TransitionID (0xFF any), u16, u32 points, u32 n}; a point = start xyz0, target xyz0 */
#define N_PLACE_ROWS   22u
#define D3_ANIME_CM    D2S_VA(0x5A0CE4u)
#define D3_COMON_MOT   D2S_VA(0x5A0CE0u)
#define M2_FIRST       0x234u
#define N_MOVES        7
#define A_FALLING      D2S_VA(0x9B26BCu)   /* DOA2U FallingState: 1 falling, 2 landed */
#define A_FALLER       D2S_VA(0x59301Cu)
#define A_TRANS        D2S_VA(0x9B243Eu)   /* TransitionState, 0xFF none */
#define A_TIER_DONE    D2S_VA(0xC59862u)   /* StageTransitionPhase */
#define A_NO_LAND      D2S_VA(0x9B273Cu)
#define A_FALL_REACT   D2S_VA(0x9B2730u)
#define A_DZ_STATE     D2S_VA(0x9B25BCu)   /* DangerZoneStateBak: 3 the freefall's */
#define A_DMG_INDEX    D2S_VA(0x9B2574u)
#define A_FACE_COUNT   D2S_VA(0x9B23D4u)
#define A_AIR_VY       D2S_VA(0x5CE8C0u)
#define A_LANDING      D2S_VA(0x5CE8CCu)
#define A_INTERACT     D2S_VA(0x5CB674u)   /* StageInteractionEnabled */
#define P_ROT          0x14u
#define P_HEALTH       0x20u
#define P_MOVE         0x2Eu
#define P_STATE        0x33u
#define P_FACE_DOWN    0x35u
#define P_FOLLOW       0x3Bu       /* CanFollowUp */
#define P_SPLAT        0x40u
#define P_JUMPING      0x46u
#define P_FALL         0x50u       /* InStageFall: 1 falling, 2 landed */
#define P_COMBO        0x5Cu       /* IsOpponentStunned (DOA2U InCombo) */
#define ST_UNHOLDABLE  9u
#define ST_LYING       0xCu
#define TUMBLE_PAST    1.6f        /* 0x1027B0's and 0xF63F0's */

/* DOA2U moves 0x234..0x23A on DOA3's */
static const uint16_t k_carrier[N_MOVES] = { 0x4258, 0x4259, 0x425A, 0x425C, 0x425D, 0x425E, 0x425F };
static int s_ok;
static uint32_t s_entries;

static uint32_t rd32(const uint8_t *p) { return (uint32_t)p[0] | (uint32_t)p[1] << 8 | (uint32_t)p[2] << 16 | (uint32_t)p[3] << 24; }
static uint32_t rd16(const uint8_t *p) { return (uint32_t)p[0] | (uint32_t)p[1] << 8; }
static const char *tag(void) { int s = d2s_current(); return s >= 0 ? doa2u_stage_info(s)->tag : "?"; }
static uint32_t pl(uint32_t f) { return D2S_PLAYERS + (f & 1u) * 0x68u; }

void d2s_tumble_boot(void)
{
    static uint16_t def[N_MOVES][512];
    uint8_t *am = NULL, *mo = NULL;
    uint32_t an = 0, mn = 0, atab, k, g, mdone[16];
    uint16_t mot[4];
    int dn[N_MOVES], nm, nd = 0, i;
    const char *why = "";
    s_ok = 0;
    if (!doa2u_xbe_imported()) return;
    atab = MEM32(D3_ANIME_CM) ? MEM32(MEM32(D3_ANIME_CM)) : 0;
    if (!atab || !MEM32(D3_COMON_MOT)) return;
    am = doa2u_hdd_file("anime_cm.bin", &an);
    mo = doa2u_hdd_file("comon.mot", &mn);
    if (!am || !mo || an < 8u + 0x1000u) { why = ": no DOA2U animation files"; goto out; }
    for (k = 0; k < N_MOVES; k++) {   /* everything checked before an AnimDef is put in */
        const uint8_t *ent = (const uint8_t *)doa2u_xbe_at(X_HIT_PROPS + (M2_FIRST + k - 0x1Eu) * 16u, 16);
        uint32_t ad, idx;
        if (!ent || ent[3] != ST_UNHOLDABLE) { why = ": a move entry is not as expected"; goto out; }
        ad = rd16(ent);
        idx = ad & 0x3FFu;
        if ((ad & 0xFC00u) != 0x2000u || !d2s_anim_convert(am, an, rd32(am + 8u + idx * 4u), def[k], 512, &dn[k], mot, &nm) || !nm) { why = ": an AnimDef could not be converted"; goto out; }
        for (i = 0; i < nm; i++) if (!d2s_anim_motion(mo, mn, mot[i], mdone, 16, &nd)) { why = ": a motion could not be copied"; goto out; }
        if (MEM16(MEM32(atab + idx * 4u)) != 0xFFFFu) { why = ": an AnimDef slot is taken"; goto out; }
    }
    if (!(s_entries = xbox_HeapAllocHigh(N_MOVES * 16u, 16))) goto out;
    for (k = 0; k < N_MOVES; k++) {
        const uint8_t *ent = (const uint8_t *)doa2u_xbe_at(X_HIT_PROPS + (M2_FIRST + k - 0x1Eu) * 16u, 16);
        memcpy(XBOX_PTR(s_entries + k * 16u), ent, 16);
        if (!(g = xbox_HeapAllocHigh((uint32_t)dn[k] * 2u, 4))) goto out;
        for (i = 0; i < dn[k]; i++) MEM16(g + (uint32_t)i * 2u) = def[k][i];
        MEM32(atab + (rd16(ent) & 0x3FFu) * 4u) = g;
    }
    s_ok = 1;
out:
    fprintf(stderr, "[DOA2U STAGES] the stair tumble (moves 0x234-0x23A): %s%s (%d motions)\n", s_ok ? "imported" : "not imported", why, nd);
    fflush(stderr);
    free(am); free(mo);
}
int d2s_tumble_entry(uint32_t move, uint32_t *entry)
{
    uint32_t k;
    if (!s_ok || move < 0x4258u || move > 0x425Fu || d2s_current() < 0) return 0;
    for (k = 0; k < N_MOVES; k++) if (move == k_carrier[k]) { *entry = s_entries + k * 16u; return 1; }
    return 0;
}
/* the DOA2U tumble move of fighter f, 0 none */
static uint32_t move2u(uint32_t f)
{
    uint32_t k, m;
    if (!s_ok || f > 1 || d2s_current() < 0 || MEM8(pl(f) + P_STATE) != ST_UNHOLDABLE) return 0;
    m = MEM16(pl(f) + P_MOVE);
    for (k = 0; k < N_MOVES; k++) if (m == k_carrier[k]) return M2_FIRST + k;
    return 0;
}
/* DOA2U FUN_0010BB40: 0 no tumble, 1 its start, 2 the long roll, 3 its end */
int d2s_tumbling(int f)
{
    uint32_t m = f < 0 ? 0 : move2u((uint32_t)f);
    return !m ? 0 : m < 0x238u ? 1 : m == 0x23Au ? 2 : 3;
}
int d2s_tumble_ready(void) { return s_ok; }

/* SetMoveID 0xADFE0: EDI the fighter, the move pushed; the chain into the
 * current move's end state 0xB9A40: EAX the fighter */
typedef struct { uint32_t a, b, c, d, s, di, sp; } Regs;
static Regs regs_get(void) { Regs r = { eax, ebx, ecx, edx, esi, edi, esp }; return r; }
static void regs_put(const Regs *r) { eax = r->a; ebx = r->b; ecx = r->c; edx = r->d; esi = r->s; edi = r->di; esp = r->sp; }
static void set_move(uint32_t f, uint32_t move)
{
    Regs r = regs_get();
    edi = f;
    PUSH32(esp, move);
    PUSH32(esp, 0); sub_000ADFE0();
    regs_put(&r);
}
static void chain(uint32_t f)
{
    Regs r = regs_get();
    eax = f;
    PUSH32(esp, 0); sub_000B9A40();
    regs_put(&r);
}
static uint32_t end_state(uint32_t f)   /* 0xB1220, ECX the fighter */
{
    Regs r = regs_get();
    uint32_t v;
    ecx = f;
    PUSH32(esp, 0); sub_000B1220();
    v = eax & 0xFFu;
    regs_put(&r);
    return v;
}
static int floor_at(float x, float z)
{
    int s = d2s_current();
    return doa2u_stage_floor_type(s, d2s_area(s), x, z);
}
static void start(uint32_t f, uint32_t m2)
{
    set_move(f, k_carrier[m2 - M2_FIRST]);
    MEM8(pl(f ^ 1u) + P_COMBO) = 1;
    if (d2s_test()) {
        fprintf(stderr, "[%s] tumble: fighter %u starts %03X (%04X) at %.2f %.2f %.2f, rot %04X, floor %d\n", tag(), f, m2, k_carrier[m2 - M2_FIRST],
                MEMF(pl(f) + 4u), MEMF(pl(f) + 8u), MEMF(pl(f) + 0xCu), MEM32(pl(f) + P_ROT) & 0xFFFFu, floor_at(MEMF(pl(f) + 4u), MEMF(pl(f) + 0xCu)));
        fflush(stderr);
    }
}

/* a fighter lying on the slope: its back turned down it (the ground
 * normal's way, 0xEB590), the tumble from there */
static void from_lying(uint32_t f)
{
    const float e = 0.25f;
    uint32_t p = pl(f);
    float x = MEMF(p + 4u), z = MEMF(p + 0xCu), nx, nz;
    MEM8(p + P_FALL) = 2;
    MEM8(A_FALLING + f) = 2;
    nx = d2s_ground_height(x - e, z) - d2s_ground_height(x + e, z);
    nz = d2s_ground_height(x, z - e) - d2s_ground_height(x, z + e);
    MEM32(p + P_ROT) = ((uint32_t)(int32_t)(atan2(-(double)nz, (double)nx) * 10430.378) - 0x8000u) & 0xFFFFu;
    start(f, 0x234u);
}
/* DOA2U's landing handler 0x106480, its stair cases, before DOA3's 0xAB540
 * (the same handler without them). 1 done: the caller only runs 0xAB490 */
int d2s_tumble_landing(uint32_t f)
{
    uint32_t p = pl(f), q = pl(f ^ 1u);
    float x, z;
    if (!s_ok || f > 1 || !d2s_stair_now()) return 0;
    if (MEM8(p + P_FOLLOW) == 1) return 0;
    x = MEMF(p + 4u); z = MEMF(p + 0xCu);
    if (MEM8(p + P_FALL) != 2) {
        /* one that came to lie on the slope (another way than by its fall) */
        if (MEM8(A_INTERACT + f) == 1 || MEM8(p + P_FOLLOW) == 2 || MEM8(p + P_STATE) != ST_LYING) return 0;
        from_lying(f);
        return 1;
    }
    if (MEM8(p + P_STATE) != ST_UNHOLDABLE) return 0;
    MEM8(A_FALLING + f) = 2;
    if (floor_at(x, z) == 7) {   /* the slope's foot: on to the next area */
        MEM8(A_TRANS) = MEM8(A_FALLER);
        MEM8(p + P_FALL) = 1;
        if (MEM8(q + P_FALL) == 2) MEM8(q + P_FALL) = 1;
        if (d2s_test()) { fprintf(stderr, "[%s] tumble: fighter %u at the foot %.2f %.2f %.2f (move %03X)\n", tag(), f, x, MEMF(p + 8u), z, move2u(f)); fflush(stderr); }
    } else {
        uint32_t m2 = 0;
        MEM8(p + P_FALL) = 2;
        switch (end_state(f)) {   /* FUN_0010EB00 */
        case 0x55: case 0x5D: case 0x79: case 0xD3: m2 = 0x234u; break;
        case 0x58: case 0x5E: case 0x7A: case 0xD4: m2 = 0x235u; break;
        case 0x57: case 0x7C: case 0xD5: m2 = 0x237u; break;
        case 0x56: case 0x7B: case 0xD6: m2 = 0x236u; break;
        }
        if (m2) { chain(f); start(f, m2); }
    }
    MEM8(p + P_JUMPING) = 0;
    return 1;
}
/* 0xABF50 (EDI the fighter): the move after a tumble move, as DOA2U's
 * end-state table has it. 1: CurrentMove set, a common move */
int d2s_tumble_next(uint32_t f)
{
    uint32_t m = move2u(f), n;
    if (!m || m == 0x238u || m == 0x239u) return 0;   /* 6 / 7: DOA3's own */
    n = m == 0x23Au ? (MEM8(pl(f) + P_FACE_DOWN) ? 0x239u : 0x238u) : 0x23Au;
    MEM16(pl(f) + P_MOVE) = k_carrier[n - M2_FIRST];
    MEM16(A_FACE_COUNT + f * 2u) = 0;
    if (d2s_test()) { fprintf(stderr, "[%s] tumble: fighter %u %03X -> %03X at %.2f %.2f %.2f\n", tag(), f, m, n, MEMF(pl(f) + 4u), MEMF(pl(f) + 8u), MEMF(pl(f) + 0xCu)); fflush(stderr); }
    return 1;
}
/* 0xA2800 (the fighter's step in the air): DOA2U 0xF6A20 lands a tumbler of
 * a transition at once. Asked before the step (its speed is of the step) */
int d2s_tumble_lands(uint32_t f)
{
    int8_t t = (int8_t)MEM8(A_TRANS);
    return d2s_tumbling((int)f) && MEMF(A_AIR_VY + f * 4u) <= 0.0f && (t < 0 || t >= 2) && !MEM8(A_NO_LAND + f);
}
/* FUN_000F55A0's points (FUN_000F37D0, FUN_000F4B50): the nearest one's
 * start and target for the fighter at pos on this stage and TransitionID */
static const uint8_t *place_row(uint32_t *n)
{
    int s = d2s_current();
    uint32_t j;
    if (s < 0) return NULL;
    for (j = 0; j < N_PLACE_ROWS; j++) {
        const uint8_t *r = (const uint8_t *)doa2u_xbe_at(X_PLACE_ROWS + j * 12u, 12);
        if (!r) return NULL;
        if (r[0] != doa2u_stage_info(s)->doa2u_id || (r[1] != 0xFFu && (int)r[1] != d2s_tid(s))) continue;
        *n = rd32(r + 8);
        return *n && *n <= 16u ? (const uint8_t *)doa2u_xbe_at(rd32(r + 4), *n * 32u) : NULL;
    }
    return NULL;
}
int d2s_tumble_place(const float *pos, float *start_, float *target)
{
    uint32_t n, i, k = 0;
    const uint8_t *p = place_row(&n);
    float best = 3.4028235e38f;
    if (!p) return 0;
    for (i = 0; i < n; i++) {
        float v[3], d;
        memcpy(v, p + i * 32u, 12);
        d = sqrtf((v[0] - pos[0]) * (v[0] - pos[0]) + (v[1] - pos[1]) * (v[1] - pos[1]) + (v[2] - pos[2]) * (v[2] - pos[2]));
        if (d < best) { best = d; k = i; }
    }
    memcpy(start_, p + k * 32u, 12);
    memcpy(target, p + k * 32u + 16u, 12);
    return 1;
}
/* FUN_000F2BF0: the TransitionIDs off a slope whose landing is 1.6 on */
static int landing_past(uint32_t id, int tid)
{
    switch (id) {
    case 0x0A: case 0x0B: return tid == 3;
    case 0x12: case 0x1B: case 0x3F: case 0x40: case 0x41: return tid == 1;
    case 0x15: return tid == 4 || tid == 6;
    case 0x1F: return tid == 1 || tid == 3;
    case 0x32: case 0x34: return tid == 2;
    case 0x35: return tid == 2 || tid == 4 || tid == 6 || tid == 8;
    case 0x39: return tid == 3;
    case 0x3D: return tid == 2 || tid == 4 || tid == 6;
    }
    return 0;
}
/* after 0xA1F00: DOA2U 0xF63F0's 1.6 past the landing for a tumbler */
void d2s_tumble_landing_point(uint32_t f)
{
    uint32_t l = A_LANDING + f * 0x10u;
    int t = d2s_tumbling((int)f);
    double a;
    if ((t != 1 && t != 2) || !landing_past((uint32_t)doa2u_stage_info(d2s_current())->doa2u_id, d2s_tid(d2s_current()))) return;
    a = (double)(MEM32(pl(f) + P_ROT) & 0xFFFFu) / 10430.378;
    MEMF(l) = MEMF(l) - (float)cos(a) * TUMBLE_PAST;
    MEMF(l + 8u) = MEMF(l + 8u) + (float)sin(a) * TUMBLE_PAST;
    MEMF(l + 4u) = d2s_ground_height(MEMF(l), MEMF(l + 8u));
}
/* FUN_00144EA0: how far before floor 7 the other fighter jumps */
static float reach(int s)
{
    uint32_t i, id = (uint32_t)doa2u_stage_info(s)->doa2u_id;
    for (i = 0; i < 64; i++) {
        const uint8_t *r = (const uint8_t *)doa2u_xbe_at(X_REACH + i * 8u, 8);
        if (!r || rd16(r + 4) == 0xFFFFu) break;
        if (rd16(r + 4) == id && rd16(r + 6) == (uint32_t)d2s_tid(s)) return doa2u_xbe_f32(X_REACH + i * 8u);
    }
    return 0.0f;
}
/* 0xA6F80 (the jumper j), DOA2U 0x1027B0's stair case. 1: no jump yet */
int d2s_tumble_jump(uint32_t j)
{
    uint32_t t = j ^ 1u, l = A_LANDING + t * 0x10u;
    float r, dx, dz, x, z;
    double a;
    if (!s_ok || j > 1 || !d2s_stair_now()) return 0;
    if (d2s_fall_throw((int)j)) return 1;
    if (!d2s_tumbling((int)t)) return 1;
    a = (double)(MEM32(pl(t) + P_ROT) & 0xFFFFu) / 10430.378;
    dx = -(float)cos(a); dz = (float)sin(a);   /* the way it tumbles: its back */
    r = reach(d2s_current());
    x = MEMF(pl(t) + 4u); z = MEMF(pl(t) + 0xCu);
    if (floor_at(x + dx * r, z + dz * r) != 7) return 1;
    if (!(MEM8(pl(j) + P_STATE) == 1 && MEM16(pl(j) + P_MOVE) == 0x39u)) {
        MEMF(l) = x + dx * (r + TUMBLE_PAST);
        MEMF(l + 8u) = z + dz * (r + TUMBLE_PAST);
        MEMF(l + 4u) = d2s_ground_height(MEMF(l), MEMF(l + 8u));
        if (d2s_test()) { fprintf(stderr, "[%s] tumble: fighter %u jumps after fighter %u (%.2f %.2f, reach %.1f) to %.2f %.2f %.2f\n", tag(), j, t, x, z, r, MEMF(l), MEMF(l + 4u), MEMF(l + 8u)); fflush(stderr); }
    }
    return 0;
}
/* after the tier switch 0xA8510 out of a stair area: DOA2U 0x108200's fall
 * for who is over the new ground */
void d2s_tumble_switched(void)
{
    uint32_t f;
    for (f = 0; f < 2; f++) {
        uint32_t p = pl(f);
        if (MEM8(p + P_FALL) != 1 || !(MEMF(p + 8u) - d2s_ground_height(MEMF(p + 4u), MEMF(p + 0xCu)) > 1.0f)) continue;
        MEM8(A_FALL_REACT + f) = 0;
        {
            Regs r = regs_get();
            edi = f;
            PUSH32(esp, 0); sub_000A92C0();
            regs_put(&r);
        }
        if (d2s_test()) { fprintf(stderr, "[%s] tumble: fighter %u falls off the stair's end, move %04X at %.2f %.2f %.2f\n", tag(), f, MEM16(p + P_MOVE), MEMF(p + 4u), MEMF(p + 8u), MEMF(p + 0xCu)); fflush(stderr); }
    }
}
/* 0xAE290 (GetMoveDamage of fighter f), DOA2U 0x10CF8F's freefall case
 * (danger zone state 3, which holds over the whole tumble): 0 not it (DOA3's
 * answer); 1 the start's first hit, the stage's fall damage (DOA3's answer
 * too); 2 the 1 of each later hit. 1 / 2 kept off the last health by
 * d2s_tumble_cap */
int d2s_tumble_damage(uint32_t f)
{
    int t = d2s_tumbling((int)f);
    if (!t) return 0;
    if (MEM8(A_DZ_STATE + f) != 3) {
        if (d2s_test()) { fprintf(stderr, "[%s] tumble: fighter %u hit, danger zone state %u (health %u)\n", tag(), f, MEM8(A_DZ_STATE + f), MEM16(pl(f) + P_HEALTH)); fflush(stderr); }
        return 0;
    }
    return t == 1 && MEM8(A_DMG_INDEX + f) == 1 ? 1 : 2;
}
uint32_t d2s_tumble_cap(uint32_t f, uint32_t dmg)
{
    uint32_t h = MEM16(pl(f) + P_HEALTH);
    if (h && dmg >= h) dmg = h - 1u;
    if (d2s_test()) { fprintf(stderr, "[%s] tumble: fighter %u hit for %u (health %u, hit %u)\n", tag(), f, dmg, h, MEM8(A_DMG_INDEX + f)); fflush(stderr); }
    return dmg;
}
