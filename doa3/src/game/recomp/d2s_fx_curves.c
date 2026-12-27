/* DOA2 Ultimate's keyframe curves (DOA2.xbe 0x14AAC0-0x14BF80) and the
 * helpers every d2s_fx module shares. See d2s_fx.h. Users: Danger Zone,
 * Cyclotron, Biolab and the other stages whose doors, lights and props run
 * on dat curves. */
#define RECOMP_GENERATED_CODE
#include "recomp_types.h"
#include <string.h>
#include <math.h>
#include "../doa2u_xbe.h"
#include "d2s_fx.h"

#define A_STAGE_BANK_INDEX D2S_VA(0xC59865u)   /* StageBankIndex: the slot being drawn */
#define A_SLOT_DAT        (D2S_VA(0x5A0D70u) + 4u)   /* rollback.491: the slot's dat from its file entry (12 bytes a slot), set at its load; 0xC590DC is only SetupFloorAndWalls' copy */

/* ── common ───────────────────────────────────────────────────────────── */
uint32_t d2s_fx_dat(void)
{
    uint32_t dat = MEM32(A_SLOT_DAT + (uint32_t)MEM8(A_STAGE_BANK_INDEX) * 12u);
    if (!dat || memcmp((const void *)XBOX_PTR(dat), "LNK", 3)) return 0;
    return dat;
}
/* the LNK header: +8 the section count, +0x10 + 4k section k's offset */
uint32_t d2s_fx_dat_section(unsigned k)
{
    uint32_t dat = d2s_fx_dat();
    if (!dat || k >= MEM32(dat + 8)) return 0;
    return dat + MEM32(dat + 0x10 + 4u * k);
}
/* Core::Math::Random (0x3352A4): the CRT's LCG, kept per thread there */
static uint32_t s_seed = 1;
unsigned d2s_fx_rand(void)
{
    s_seed = s_seed * 0x343FDu + 0x269EC3u;
    return (s_seed >> 16) & 0x7FFFu;
}
void d2s_fx_srand(uint32_t seed) { s_seed = seed; }
float d2s_fx_time_step(void) { return 1.0f; }
float d2s_fx_sin16(int32_t a) { float s, c; d2s_sincos16((uint32_t)a, &s, &c); return s; }
float d2s_fx_cos16(int32_t a) { float s, c; d2s_sincos16((uint32_t)a, &s, &c); return c; }

/* ── curves ───────────────────────────────────────────────────────────── */
/* a key: {value, time} */
#define KV(c, i) MEMF((c)->keys + (uint32_t)(i) * 8u)
#define KT(c, i) MEMF((c)->keys + (uint32_t)(i) * 8u + 4u)

/* FUN_0014AAC0 */
int d2s_fx_curves_load(D2SFxCurveSrc *out, int n, unsigned section)
{
    uint32_t sec = d2s_fx_dat_section(section);
    int i;
    if (!sec) { memset(out, 0, sizeof *out * (size_t)(n > 0 ? n : 0)); return 0; }
    for (i = 0; i < n; i++) {
        uint32_t c = sec + MEM32(sec + 4u * (uint32_t)i);
        out[i].n = (int32_t)MEM32(c);
        out[i].keys = c + 4u;
    }
    return n;
}

/* FUN_0014AB10 */
void d2s_fx_curve_init(D2SFxCurve *c, const D2SFxCurveSrc *src)
{
    c->active = 0;
    c->loop = 0;
    if (!src || !src->keys || src->n < 2) { c->keys = 0; c->nkeys = 0; return; }
    c->keys = src->keys;
    c->nkeys = (int16_t)src->n;
    c->time = 0.0f;
    c->seg_t = 0.0f;
    c->length = (int16_t)(int)KT(c, c->nkeys - 1);
    c->seg = 0;
    c->seg_len = (int16_t)(int)(KT(c, 1) - KT(c, 0));
    c->delta = KV(c, 1) - KV(c, 0);
    c->value = KV(c, 0);
}

/* FUN_0014AB80 */
void d2s_fx_curve_start(D2SFxCurve *c, const D2SFxCurveSrc *src, float t)
{
    int n, next = 0, i;
    float end;
    if (!src || !src->keys || src->n < 2) { c->active = 0; c->keys = 0; c->nkeys = 0; return; }
    if (0.0f <= t) c->active = 1;
    else { c->active = 0; t = 0.0f; }
    c->keys = src->keys;
    c->nkeys = (int16_t)src->n;
    n = c->nkeys;
    end = KT(c, n - 1);
    /* DOA2U's loop wrap here never runs (its test is the wrong way round) */
    if (t >= end) {
        c->seg = (int16_t)(n - 2);
        c->seg_t = KT(c, c->seg + 1) - KT(c, c->seg);
        next = c->seg + 1;
    } else if (t <= 0.0f) {
        c->seg = 0;
        c->seg_t = 0.0f;
        next = 1;
    } else {
        /* the segment holding t (none found: the frame's [esp+0xC]: t's bits,
         * which DOA2U then uses as an index; never reached for valid keys) */
        c->seg = 0;
        c->seg_t = 0.0f;
        next = 1;
        for (i = 0; i < n - 1; i++)
            if (KT(c, i) <= t && t < KT(c, i + 1)) { c->seg = (int16_t)i; c->seg_t = t - KT(c, i); next = i + 1; break; }
    }
    c->delta = KV(c, next) - KV(c, c->seg);
    c->seg_len = (int16_t)(int)(KT(c, next) - KT(c, c->seg));
    c->value = c->seg_len ? (c->seg_t / (float)c->seg_len * c->delta + KV(c, c->seg)) : KV(c, c->seg);
    c->length = (int16_t)(int)KT(c, n - 1);
    if ((float)c->length <= t) {
        float d = (float)c->length - t;
        t = d < -2595.0f ? -2595.0f : d;
    }
    c->time = t;
}

/* FUN_0014ACF0 */
float d2s_fx_curve_left(const D2SFxCurve *c)
{
    if (c->active && c->time < (float)c->length) return c->time;
    return -1.0f;
}

/* the segment at the time, from the first (0x14BD6A) */
static int curve_find(D2SFxCurve *c)
{
    float t = c->time;
    int i = 0, n = c->nkeys;
    if (!c->keys || n < 2) return 0;
    for (i = 0; i < n - 2; i++) if (KT(c, i) <= t && t < KT(c, i + 1)) break;
    c->seg = (int16_t)i;
    c->seg_t = t - KT(c, i);
    c->delta = KV(c, i + 1) - KV(c, i);
    c->seg_len = (int16_t)(int)(KT(c, i + 1) - KT(c, i));
    c->value = c->seg_len ? (c->seg_t / (float)c->seg_len * c->delta + KV(c, i)) : KV(c, i);
    return 1;
}

/* FUN_0014BC40 */
int d2s_fx_curve_step(D2SFxCurve *c, float dt)
{
    float t, st, dir;
    int seg, iter;
    if (!c->active || !c->keys || c->nkeys < 2) return 0;
    if (c->time <= -2595.0f) { c->active = 0; return 0; }
    if (!(0.0f <= c->time)) {
        /* finished: only a negative step (a rewind) brings it back */
        c->time -= dt;
        if (0.0f <= c->time) {
            int n = c->nkeys, k = n - 2;
            c->seg = (int16_t)k;
            c->delta = KV(c, k + 1) - KV(c, k);
            c->value = KV(c, k + 1);
            c->seg_len = (int16_t)(int)(KT(c, k + 1) - KT(c, k));
            c->length = (int16_t)(int)KT(c, n - 1);
            c->time = KT(c, n - 1);
            c->seg_t = (float)c->seg_len;
        }
        return 1;
    }
    t = c->time + dt;
    st = c->seg_t + dt;
    c->time = t;
    c->seg_t = st;
    if (c->loop) {
        if (t < 0.0f) { c->time = (float)c->length + t; return curve_find(c); }
        if ((float)c->length <= t) { c->time = t - (float)c->length; return curve_find(c); }
        if (t == 0.0f) return curve_find(c);
    }
    if (t <= 0.0f) {
    stop:
        c->value = KV(c, 0);
        c->time = 0.0f;
        c->seg_t = 0.0f;
        c->active = 0;
        return 0;
    }
    if ((float)c->length < t) {
        c->value = KV(c, c->nkeys - 1);
        c->time = ((float)c->length - t) - 1.0f;
        return 1;
    }
    if (0.0f <= st && st < (float)c->seg_len) {
        c->value = c->seg_len ? (st / (float)c->seg_len * c->delta + KV(c, c->seg)) : KV(c, c->seg);
        return 1;
    }
    /* walk to the segment holding it: back while st < 0, on while st >= 1 */
    dir = st < 0.0f ? 1.0f : -1.0f;
    for (iter = 0; iter < c->nkeys + 2; iter++) {
        if (dir <= 0.0f) {
            seg = c->seg;
            if (seg + 2 >= c->nkeys) {
                /* past the last key: DOA2U's length here is two values' difference */
                c->value = KV(c, c->nkeys - 1);
                c->time = 0.0f - st;
                c->seg_len = (int16_t)(int)(KV(c, c->nkeys - 1) - KV(c, c->nkeys - 2));
                c->seg_t = (float)c->seg_len;
                return 1;
            }
            st -= (float)c->seg_len;
            seg = ++c->seg;
            c->seg_len = (int16_t)(int)(KT(c, seg + 1) - KT(c, seg));
            if (st < 1.0f) break;
        } else {
            if (c->seg - 1 < 0) goto stop;
            seg = --c->seg;
            c->seg_len = (int16_t)(int)(KT(c, seg + 1) - KT(c, seg));
            st += (float)c->seg_len;
            if (!(st < 0.0f)) break;
        }
    }
    seg = c->seg;
    if (seg < 0) seg = 0;
    if (seg + 1 >= c->nkeys) seg = c->nkeys - 2;
    c->seg = (int16_t)seg;
    c->seg_t = st;
    c->delta = KV(c, seg + 1) - KV(c, seg);
    c->value = c->seg_len ? (st / (float)c->seg_len * c->delta + KV(c, seg)) : KV(c, seg);
    return 1;
}
