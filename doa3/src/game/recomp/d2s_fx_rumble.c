/* DOA2 Ultimate's controller rumble for the imported stages (rollback.490).
 *
 * DOA2U's stage code starts a pattern with StartRumble 0x292AC0 (fighter 0-3,
 * pattern id, optional source position, priority, id offset, channel 0-2) and
 * steps it with UpdateRumble 0x292FE0, once a frame:
 *
 *   patterns   RumblePatternTable 0x7BE278 (u32 pointers, 0x427 of them; ids
 *              0x427-0x88F remapped through the u16 table 0x4649F2, anything
 *              else 0x426, ResolveRumblePatternId 0x292930). A pattern is
 *              {u16 duration, u16 left, u16 right} triples ended by a
 *              duration of 0 (stop) or 0xFFFF (start again); each frame
 *              consumes 5 duration units.
 *   channels   3 a fighter; a start replaces a channel unless the channel is
 *              busy with a higher priority. The fighter's motors are the
 *              largest of its channels.
 *   distance   a start with a source position fades the motors by distance
 *              to the fighter for the patterns in the table 0x465B14 ({u16
 *              id, u16, float near, float far}, 2 rows): full inside near,
 *              linear to 0 at far. (DOA2U halves it for a fighter in its
 *              high-jump mount state; DOA3 has no such state: not ported.)
 *
 * DOA3's own path does the rest: RequestFighterRumble 0xBB440 (AL fighter,
 * ESI left, EDX right) is a request for this frame only, which its task
 * ProcessRumbleRequests 0xBB500 hands to the pad when that pad's vibration
 * option is on (tag partners share one, as DOA2U's FUN_00292A20). The core
 * steps this once a live frame (not in the pause, as DOA2U's IsPaused
 * branch) and resets it with the stage. */
#define RECOMP_GENERATED_CODE
#include "recomp_types.h"
#include "gen/recomp_funcs.h"
#include <string.h>
#include <math.h>
#include "../doa2u_xbe.h"
#include "d2s.h"
#include "d2s_fx.h"

#define X_RUMBLE_PATTERNS 0x7BE278u
#define X_RUMBLE_REMAP    0x4649F2u
#define X_RUMBLE_FALLOFF  0x465B14u
#define N_DIRECT          0x427u
#define N_IDS             0x890u
#define ID_NONE           0x426u

typedef struct {
    uint32_t at;          /* the next triple (DOA2.xbe va) */
    uint16_t id, dur, l, r;
    int prio;
    int8_t off;
    uint8_t on, has_pos;
    float pos[3];
} RumbleCh;
static RumbleCh s_ch[4][3];

static uint16_t rd16(uint32_t va)
{
    uint16_t v = 0;
    doa2u_xbe_read(va, &v, 2);
    return v;
}
static uint16_t resolve(uint16_t id, int8_t off)
{
    uint16_t r;
    if (id >= N_IDS) return ID_NONE;
    r = (uint16_t)((id < N_DIRECT ? id : rd16(X_RUMBLE_REMAP + id * 2u)) + off);
    return r < N_DIRECT ? r : ID_NONE;
}
static uint32_t pattern(uint16_t id, int8_t off) { return doa2u_xbe_u32(X_RUMBLE_PATTERNS + resolve(id, off) * 4u); }

void d2s_fx_rumble_reset(void) { memset(s_ch, 0, sizeof s_ch); }

int d2s_fx_rumble_start(int fighter, uint16_t id, const float *pos, int prio, int off, int ch)
{
    RumbleCh *c;
    uint32_t p;
    uint16_t d;
    if (fighter < 0 || fighter > 3 || ch < 0 || ch > 2 || prio >= 9) return 0;
    c = &s_ch[fighter][ch];
    if (c->on && c->prio > prio) return 0;
    memset(c, 0, sizeof *c);
    c->id = ID_NONE;
    if (!(p = pattern(id, (int8_t)off)) || (d = rd16(p)) == 0 || d == 0xFFFFu) return 0;
    c->at = p + 6u;
    c->id = id;
    c->prio = prio;
    c->off = (int8_t)off;
    c->dur = d; c->l = rd16(p + 2u); c->r = rd16(p + 4u);
    c->on = 1;
    if (pos) { c->has_pos = 1; memcpy(c->pos, pos, sizeof c->pos); }
    return 1;
}

/* the fade by distance for the patterns in DOA2U's table; 1 when the
 * pattern has no row */
static float falloff(const RumbleCh *c, int f, int *found)
{
    uint32_t k;
    *found = 0;
    if (f > 1) return 1.0f;   /* DOA2U: fighters 0 and 1 only (bVar7 < 2) */
    for (k = 0; k < 2; k++) {
        uint32_t row = X_RUMBLE_FALLOFF + k * 12u;
        float n, fa, d[3], dist;
        if (rd16(row) != c->id) continue;
        if (!doa2u_xbe_read(row + 4u, &n, 4) || !doa2u_xbe_read(row + 8u, &fa, 4)) return 1.0f;
        *found = 1;
        d[0] = c->pos[0] - MEMF(D2S_PLAYERS + (uint32_t)f * 0x68u + 4u);
        d[1] = c->pos[1] - MEMF(D2S_PLAYERS + (uint32_t)f * 0x68u + 8u);
        d[2] = c->pos[2] - MEMF(D2S_PLAYERS + (uint32_t)f * 0x68u + 0xCu);
        dist = sqrtf(d[0] * d[0] + d[1] * d[1] + d[2] * d[2]);
        if (dist <= n) return 1.0f;
        if (dist >= fa || fa <= n) return 0.0f;
        return (fa - dist) / (fa - n);
    }
    return 1.0f;
}

static void advance(RumbleCh *c)
{
    uint16_t left = 5;
    int guard = 0;
    do {
        uint16_t d = c->dur, nd;
        if (left < d) { c->dur = (uint16_t)(d - left); return; }
        nd = rd16(c->at);
        if (nd == 0) { c->dur = 0; return; }
        if (nd == 0xFFFFu) {
            c->at = pattern(c->id, c->off);
            if (!c->at) { c->dur = 0; return; }
            nd = rd16(c->at);
            if (nd == 0 || nd == 0xFFFFu) { c->dur = 0; return; }
        }
        c->dur = nd; c->l = rd16(c->at + 2u); c->r = rd16(c->at + 4u);
        c->at += 6u;
        left = (uint16_t)(left - d);
    } while (left != 0 && ++guard < 64);
}

void d2s_fx_rumble_step(void)
{
    int f, k;
    for (f = 0; f < 4; f++) {
        uint32_t ml = 0, mr = 0;
        for (k = 0; k < 3; k++) {
            RumbleCh *c = &s_ch[f][k];
            uint32_t l, r;
            if (!c->on) continue;
            if (!c->at || !c->dur) { memset(c, 0, sizeof *c); continue; }
            l = c->l; r = c->r;
            if (c->has_pos) {
                int found;
                float a = falloff(c, f, &found);
                if (found) { l = (uint32_t)((float)l * a + 0.5f); r = (uint32_t)((float)r * a + 0.5f); }
            }
            if (l > ml) ml = l;
            if (r > mr) mr = r;
            advance(c);
        }
        if (ml || mr) {
            uint32_t se = eax, ss = esi, sd = edx;
            SET_LO8(eax, (uint8_t)f); esi = ml; edx = mr;
            PUSH32(esp, 0); sub_000BB440();   /* RequestFighterRumble */
            eax = se; esi = ss; edx = sd;
        }
    }
}
