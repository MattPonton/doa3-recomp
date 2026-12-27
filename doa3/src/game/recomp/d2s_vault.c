/* d2s_vault.c - DOA2U's vault over a post (splat row 9) on the imported stages.
 *
 * DOA2U's StartWallSplatReactions 0x107550, for a fighter hit or thrown
 * toward a wall (DangerZoneStateBak HIT_TOWARDS_WALL / THROWN_TOWARDS_WALL)
 * whose splat is not an over-the-wall fall (state 4 where 0x101B80 allows
 * it), not a prop's (g_aiFighterHitPropIndex < 0) and not a side hit
 * (g_abWallImpactPending 1 with 0xDF3E18 set): on a wall of type 0x22 the
 * splat row is 9 (GetWallSplatMoveId), the moves 0x23B..0x23E (front /
 * back, standing / airborne). The fighter vaults over the wall: its height
 * is put on the ground under it (SampleHeight), FallingState FALLING (so
 * the splat's turn to the wall and the wall-point snap are skipped), and
 * the fall that follows is the stage's (the tier below where there is one:
 * Aerial Gardens' balcony posts, its only 0x22 walls).
 *
 * DOA3 has no such rule; its row 9 (0x2D3C90: 0x4254 / 0x4255 / 0x4252 /
 * 0x4253) is Azuchi Castle's over-the-wall reaction (0xA7990, read at
 * 0xA7DA1), never used on an imported stage. Those four moves carry DOA2U's
 * here: their common-move entries (0x2C94E0, FUN_000AE660 / FUN_000B12A0)
 * become DOA2U's (HitAnimProperty 0x6AFBE0, the same 16-byte layout: AnimDef
 * 0x22CB..0x22CE, end states 0x55 / 0x58, PlayerState 9, no juggle) while
 * an imported stage is loaded. Their AnimDefs and motions are DOA2U's own
 * (anime_cm.bin / comon.mot in datahdd.afs), copied at boot after DOA3's
 * relocation (0x83510) into DOA3's common slots 0x2CB..0x2CE, which DOA3
 * leaves as its dummy. The AnimDefs are converted as DOA3 did its shared
 * ones (measured over the 525 both games have): the rumble opcodes 0x74 /
 * 0x86 (2 args each) are dropped, the rest kept. */
#define RECOMP_GENERATED_CODE
#include "recomp_types.h"
#include "gen/recomp_funcs.h"
#include "d2s.h"
#include "../doa2u_xbe.h"
#include "../doa2u_stage.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

uint32_t xbox_HeapAllocHigh(uint32_t size, uint32_t alignment);

#define X_SPLAT_ROWS   0x440E88u   /* DOA2U g_awWallSplatMoves, 8 bytes a row */
#define X_HIT_PROPS    0x6AFBE0u   /* DOA2U HitAnimProperty: 16 bytes a move, from 0x1E */
#define VAULT_ROW      9u
#define D3_SPLAT_ROWS  D2S_VA(0x2D3C48u)   /* DOA3 g_awWallSplatMoves */
#define D3_ANIME_CM    D2S_VA(0x5A0CE4u)   /* -> anime_cm.bin; after 0x83510 its u32 0 -> the 0x400 AnimDefs */
#define D3_COMON_MOT   D2S_VA(0x5A0CE0u)   /* -> comon.mot: the motion table (0-ended) */
#define MOT_PTRS       44u         /* a motion's channel pointers (SetupAnimationPointers 0xE48E0) */
#define A_HIT_PROP     D2S_VA(0x9B2458u)   /* int a fighter: g_aiFighterHitPropIndex */
#define A_DZ_STATE     D2S_VA(0x9B25BCu)   /* byte a fighter: DangerZoneStateBak (2 hit, 4 thrown toward the wall) */
#define A_IMPACT       D2S_VA(0x9B2568u)   /* g_abWallImpactPending */
#define A_SIDE_HIT     D2S_VA(0x9B2890u)   /* DOA2U 0xDF3E18 */
#define A_WALL_POINT   D2S_VA(0x9B2694u)   /* {x, ?, z} 0x10 a fighter (DOA2U 0xDF3BC8) */
#define A_WALL_TYPE    D2S_VA(0x5CC720u)   /* DOA3's type of the wall hit */
#define A_FALLING      D2S_VA(0x9B26BCu)   /* DOA2U FallingState FALLING */
#define A_CLOSE_SPLAT  D2S_VA(0x9B25A4u)   /* DOA3's close splat once in a row (0xA7EA7) */
#define P_AIR          0x36u       /* UseAirborneHitReaction (0xABBA0) */
#define P_ORIENT       0x45u       /* strike orientation: 1 / 4 / 6 / 9 / 0xB back-facing */
#define P_MOVE         0x2Eu
#define VAULT_REACH    0.25f       /* the wall point to DOA2U's wall */

static int s_ok;
static uint16_t s_carrier[4];      /* DOA3's row 9 */
static uint32_t s_entries;         /* guest: DOA2U's 4 entries */
static uint8_t s_was_close[2];

static uint32_t rd32(const uint8_t *p) { return (uint32_t)p[0] | (uint32_t)p[1] << 8 | (uint32_t)p[2] << 16 | (uint32_t)p[3] << 24; }
static uint32_t rd16(const uint8_t *p) { return (uint32_t)p[0] | (uint32_t)p[1] << 8; }

/* DOA2U AnimDef at `off` in anime_cm.bin -> DOA3's halfwords in out[]
 * (count *n); its motion ids into mot[] (*nm). Only the opcodes whose DOA3
 * meaning was matched are taken: 0 none on anything else. */
int d2s_anim_convert(const uint8_t *am, uint32_t an, uint32_t off, uint16_t *out, int cap, int *n, uint16_t *mot, int *nm)
{
    int k = 0, i, argc, keep;
    *n = *nm = 0;
    for (;;) {
        uint32_t op;
        if (off + 2 > an) return 0;
        op = rd16(am + off);
        if (op == 0xFFFFu) break;
        switch (op) {
        case 0x00: argc = 2; keep = 1; break;   /* motion, frame */
        case 0x01: case 0x02: case 0x03: case 0x0C: case 0x12: case 0x14: case 0x1F: case 0x20: case 0x32: case 0x52: argc = 1; keep = 1; break;
        case 0x07: case 0x0E: case 0x0F: case 0x1C: case 0x2C: argc = 0; keep = 1; break;
        case 0x4D: argc = 2; keep = 1; break;
        case 0x74: case 0x86: argc = 2; keep = 0; break;   /* rumble: DOA3 has none in an AnimDef */
        default: return 0;
        }
        if (off + 2u + 2u * (uint32_t)argc > an) return 0;
        if (op == 0x00 && *nm < 4) mot[(*nm)++] = (uint16_t)rd16(am + off + 2);
        if (keep) {
            if (k + 1 + argc >= cap) return 0;
            out[k++] = (uint16_t)op;
            for (i = 0; i < argc; i++) out[k++] = (uint16_t)rd16(am + off + 2 + 2 * i);
        }
        off += 2u + 2u * (uint32_t)argc;
    }
    out[k++] = 0xFFFFu;
    *n = k;
    return 1;
}
/* DOA2U's motion m of comon.mot into DOA3's common slot m (its dummy until
 * now): the motion's channel streams [lowest pointer, pointer table + 44)
 * copied and the pointers rebased; 1 done or already there */
int d2s_anim_motion(const uint8_t *mo, uint32_t mn, uint32_t m, uint32_t *done, int cap, int *nd)
{
    uint32_t tab = MEM32(D3_COMON_MOT), e, lo = 0xFFFFFFFFu, hi, g, i, p;
    int j;
    for (j = 0; j < *nd; j++) if (done[j] == m) return 1;
    if (*nd >= cap || !tab || (m + 1u) * 4u > mn || MEM32(tab + m * 4u) != MEM32(tab)) return 0;   /* not DOA3's dummy (entry 0's) */
    e = rd32(mo + m * 4u);
    if (e < 8u || e + MOT_PTRS * 4u > mn) return 0;
    for (i = 0; i < MOT_PTRS; i++) { p = rd32(mo + e + i * 4u); if (p >= e) return 0; if (p < lo) lo = p; }
    hi = e + MOT_PTRS * 4u;
    if (lo < 8u || hi - lo > 0x10000u) return 0;
    if (!(g = xbox_HeapAllocHigh(hi - lo, 16))) return 0;
    memcpy(XBOX_PTR(g), mo + lo, hi - lo);
    for (i = 0; i < MOT_PTRS; i++) MEM32(g + (e - lo) + i * 4u) = g + (rd32(mo + e + i * 4u) - lo);
    MEM32(tab + m * 4u) = g + (e - lo);
    done[(*nd)++] = m;
    return 1;
}
void d2s_vault_boot(void)
{
    const uint8_t *row, *ent;
    uint8_t *am = NULL, *mo = NULL;
    uint32_t an = 0, mn = 0, atab, k, g, mdone[8];
    uint16_t def[4][64], mot[4];
    int dn[4], nm, nd = 0, i;
    s_ok = 0;
    if (!doa2u_xbe_imported() || !(row = (const uint8_t *)doa2u_xbe_at(X_SPLAT_ROWS + VAULT_ROW * 8u, 8))) return;
    atab = MEM32(D3_ANIME_CM) ? MEM32(MEM32(D3_ANIME_CM)) : 0;
    if (!atab || !MEM32(D3_COMON_MOT)) return;
    am = doa2u_hdd_file("anime_cm.bin", &an);
    mo = doa2u_hdd_file("comon.mot", &mn);
    if (!am || !mo || an < 8u + 0x1000u) goto out;
    for (k = 0; k < 4; k++) {   /* everything checked before anything is written */
        uint32_t m2 = rd16(row + k * 2u), ad, idx;
        if (m2 < 0x1Eu || !(ent = (const uint8_t *)doa2u_xbe_at(X_HIT_PROPS + (m2 - 0x1Eu) * 16u, 16))) goto out;
        ad = rd16(ent);
        idx = ad & 0x3FFu;
        if ((ad & 0xFC00u) != 0x2000u || !d2s_anim_convert(am, an, rd32(am + 8u + idx * 4u), def[k], 64, &dn[k], mot, &nm) || !nm) goto out;
        for (i = 0; i < nm; i++) if (!d2s_anim_motion(mo, mn, mot[i], mdone, 8, &nd)) goto out;
        if (MEM16(MEM32(atab + idx * 4u)) != 0xFFFFu) goto out;   /* DOA3's slot is its dummy (0xFFFF) */
    }
    if (!(s_entries = xbox_HeapAllocHigh(4u * 16u, 16))) goto out;
    for (k = 0; k < 4; k++) {
        uint32_t m2 = rd16(row + k * 2u), idx;
        ent = (const uint8_t *)doa2u_xbe_at(X_HIT_PROPS + (m2 - 0x1Eu) * 16u, 16);
        idx = rd16(ent) & 0x3FFu;
        memcpy(XBOX_PTR(s_entries + k * 16u), ent, 16);
        if (!(g = xbox_HeapAllocHigh((uint32_t)dn[k] * 2u, 4))) goto out;
        for (i = 0; i < dn[k]; i++) MEM16(g + (uint32_t)i * 2u) = def[k][i];
        MEM32(atab + idx * 4u) = g;
        s_carrier[k] = MEM16(D3_SPLAT_ROWS + VAULT_ROW * 8u + k * 2u);
    }
    s_ok = 1;
out:
    fprintf(stderr, "[DOA2U STAGES] the vault over a post (splat row 9): %s (moves %04X %04X %04X %04X, %d motions)\n",
            s_ok ? "imported" : "not imported", s_carrier[0], s_carrier[1], s_carrier[2], s_carrier[3], nd);
    fflush(stderr);
    free(am); free(mo);
}
int d2s_vault_entry(uint32_t move, uint32_t *entry)
{
    uint32_t k;
    if (!s_ok || move < 0x4252u || move > 0x4255u || d2s_current() < 0) return 0;
    for (k = 0; k < 4; k++) if (move == s_carrier[k]) { *entry = s_entries + k * 16u; return 1; }
    return 0;
}

int d2s_vault_check(uint32_t f)
{
    int s = d2s_current(), w;
    uint32_t q = D2S_PLAYERS + f * 0x68u;
    uint8_t st, dz;
    float d = 0;
    if (!s_ok || s < 0 || f > 1) return 0;
    st = MEM8(q + 0x40u); dz = MEM8(A_DZ_STATE + f);
    if ((st != 1 && st != 4) || (dz != 2 && dz != 4) || MEM8(A_FALLING + f)) return 0;
    if (d2s_secondary() || (st == 4 && d2s_fall_over_allowed())) return 0;
    if ((int32_t)MEM32(A_HIT_PROP + f * 4u) >= 0) return 0;
    if (MEM8(A_IMPACT + f) == 1 && MEM8(A_SIDE_HIT + f)) return 0;
    w = doa2u_stage_wall_type2u(s, d2s_area(s), MEMF(A_WALL_POINT + f * 0x10u), MEMF(A_WALL_POINT + f * 0x10u + 8u), VAULT_REACH, &d);
    if (d2s_test())
        fprintf(stderr, "[%s] vault check: fighter %u splat %u dz %u at %.2f %.2f, wall point %.2f %.2f: DOA2U wall %02X (%.2f), DOA3 %u\n",
                doa2u_stage_info(s)->tag, f, st, dz, MEMF(q + 4u), MEMF(q + 0xCu), MEMF(A_WALL_POINT + f * 0x10u),
                MEMF(A_WALL_POINT + f * 0x10u + 8u), w & 0xFF, d, MEM32(A_WALL_TYPE + f * 4u));
    if (w != 0x22) return 0;
    s_was_close[f] = MEM8(A_CLOSE_SPLAT + (f ^ 1u));
    MEM8(A_FALLING + f) = 1;   /* before DOA3's 0xA7990: its turn to the wall and wall-point snap are skipped, as DOA2U's */
    return 1;
}
/* SetMoveID 0xADFE0: EDI the fighter, the move pushed */
static void set_move(uint32_t f, uint32_t move)
{
    uint32_t sa = eax, sb = ebx, sc = ecx, sd = edx, ss = esi, sdi = edi, sp = esp;
    edi = f;
    PUSH32(esp, move);
    PUSH32(esp, 0); sub_000ADFE0();
    esp = sp;
    eax = sa; ebx = sb; ecx = sc; edx = sd; esi = ss; edi = sdi;
}
void d2s_vault_start(uint32_t f)
{
    uint32_t q = D2S_PLAYERS + f * 0x68u, k;
    uint8_t o = MEM8(q + P_ORIENT);
    k = (o == 1 || o == 4 || o == 6 || o == 9 || o == 0xB ? 1u : 0u) + (MEM8(q + P_AIR) ? 2u : 0u);
    set_move(f, s_carrier[k]);   /* over DOA3's row 0 / 7 / close splat */
    MEMF(q + 8u) = d2s_ground_height(MEMF(q + 4u), MEMF(q + 0xCu));
    MEM8(A_FALLING + f) = 1;
    MEM8(A_CLOSE_SPLAT + (f ^ 1u)) = s_was_close[f];
    if (d2s_test()) {
        fprintf(stderr, "[%s] vault: fighter %u move %04X (row 9 #%u) at %.2f %.2f %.2f\n", doa2u_stage_info(d2s_current())->tag, f,
                s_carrier[k], k, MEMF(q + 4u), MEMF(q + 8u), MEMF(q + 0xCu));
        fflush(stderr);
    }
}
