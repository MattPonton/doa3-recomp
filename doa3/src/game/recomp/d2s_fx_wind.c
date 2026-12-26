/* DOA2 Ultimate's stage wind (DOA2.xbe 0x26B110-0x26BBE0). See d2s_fx.h.
 * Every stage has a block at 0x7ADB80[DOA2U stage id] (0x34 bytes; the
 * stages without wind point at an empty one), read from the player's
 * DOA2.xbe:
 *   +0x00 bias            +0x04 u8 wave A's type
 *   +0x08 A amplitude     +0x0C s16 A period
 *   +0x10 A amplitude's random part   +0x14 s16 A period's random part
 *   +0x16 u8 wave B's type            +0x18 B amplitude  +0x1C s16 B period
 *   +0x1E elevation, +0x20 azimuth, +0x22 elevation swing, +0x24 its
 *   period, +0x26 azimuth swing, +0x28 its period (16-bit angles)
 *   +0x2A / +0x2C calm time (base, random part): 0 0 never calm
 *   +0x2E / +0x30 gust time (base, random part)
 * Users: Yozakura (its own copy in yozakura.c, kept), Koku An, Island,
 * Miyama, White Storm, Safari, Great Wall, ... */
#define RECOMP_GENERATED_CODE
#include "recomp_types.h"
#include <string.h>
#include <math.h>
#include "../doa2u_xbe.h"
#include "d2s_fx.h"

#define X_WIND_BLOCKS 0x7ADB80u   /* u32 block by DOA2U stage id */
#define X_WIN_SCALE   0x7ADD10u   /* 2 x {u16 stage, -, float scale}: the win pose's (0x26B740) */

static struct {
    uint8_t state, none, type_a, type_b;   /* 0xE5AE50 (0 calm, 1 blowing), 0xE5AE51, 0xE5AE52, 0xE5AE53 */
    int16_t a_period, a_period_rand, a_period_cur, a_t, b_period, b_t;   /* 0xE5AE54.. */
    float bias, a_amp, a_amp_rand, a_amp_cur, b_amp;                       /* 0xE5AE60.. */
    uint16_t el0, az0, el_amp; int16_t el_t, el_period;
    uint16_t az_amp; int16_t az_t, az_period;
    int16_t calm, calm_rand, gust, gust_rand, timer, limit;               /* 0xE5AE88.. */
    float ring[64][3];   /* 0xE5AA40 (16 bytes an entry there) */
    unsigned head;       /* 0xE5AE44 */
    float blast;         /* 0xE5AE48 */
    int blast_n;         /* 0xE5AE4C */
    int blast_on;        /* DOA2U 0x87D234 */
    float blast_src[3];  /* DOA2U 0x879CE0 */
    unsigned stage;
    int owner;
} W = { 0, 1, 0, 0, 0, 0, 0, 0, 0, 0, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, { { 0 } }, 0, 0.0f, 0, 0, { 0 }, 0, -1 };

static int16_t rmod(int16_t m) { return m ? (int16_t)((int)d2s_fx_rand() % (int)m) : 0; }

/* FUN_0026B360(type, amp, t, period) */
float d2s_fx_wind_wave(int type, float amp, int t, int period)
{
    int16_t p = (int16_t)period, half;
    int32_t a;
    float s;
    if (p == 0) return 0.0f;
    switch (type) {
    case 0: return 0.0f;
    case 1: return (d2s_fx_cos16((0x10000 / p) * (int16_t)t + 0x8000) + 1.0f) * amp * 0.5f;
    case 2:   /* a ramp up and down */
        half = (int16_t)(p / 2);
        if (half == 0) return amp;
        if (!((int16_t)t < half)) t = p - t - 1;
        return (float)(int16_t)t / (float)half * amp;
    case 3:
        s = d2s_fx_sin16((0x10000 / p) * (int16_t)t);
        return (s <= 0.0f ? -s : s) * amp;
    case 4:
        s = d2s_fx_cos16((0x10000 / p) * (int16_t)t);
        return (1.0f - (s <= 0.0f ? -s : s)) * amp;
    case 5:
        a = ((0x10000 / p) * t - 0x8000) & 0xFFFF;
        if (a < 0x8000) return 0.0f;
        return (d2s_fx_cos16(a) + 1.0f) * amp * 0.5f;
    case 6:
        half = (int16_t)(p / 2);
        return (int16_t)t <= half ? amp : 0.0f;
    default: return amp;
    }
}

/* FUN_0026B530 */
static int tri(float amp, int t, int period)
{
    int half = period / 2;
    if (!half) return 0;
    if (half <= t) t = period - t - 1;
    return (int)(((float)t / (float)half - 0.5f) * amp);
}

static int16_t rd16(uint32_t va) { int16_t v = 0; doa2u_xbe_read(va, &v, 2); return v; }
static uint8_t rd8(uint32_t va) { uint8_t v = 0; doa2u_xbe_read(va, &v, 1); return v; }

/* FUN_0026B130 (a block DOA2.xbe cannot give, BSS, reads as zeros) */
void d2s_fx_wind_set_block(uint32_t b)
{
    W.owner = d2s_current();
    if (!b) {
        W.state = 0; W.type_a = W.type_b = 0; W.none = 1; W.bias = 0.0f;
        W.calm = W.calm_rand = W.gust = W.gust_rand = W.timer = W.limit = 0;
        W.blast = 0.0f; W.blast_n = 0; W.blast_on = 0;
        memset(W.ring, 0, sizeof W.ring); W.head = 0;
        return;
    }
    W.state = 1;
    W.none = 0;
    W.bias = doa2u_xbe_f32(b);
    W.type_a = rd8(b + 4);
    W.a_period = rd16(b + 0xC);
    W.a_period_rand = rd16(b + 0x14);
    W.a_period_cur = (int16_t)(W.a_period + rmod(W.a_period_rand));
    W.a_t = 0;
    W.a_amp = doa2u_xbe_f32(b + 8);
    W.a_amp_rand = doa2u_xbe_f32(b + 0x10);
    W.a_amp_cur = (float)(int)d2s_fx_rand() * 3.0517578e-05f * W.a_amp_rand + W.a_amp;
    W.type_b = rd8(b + 0x16);
    W.b_period = rd16(b + 0x1C);
    W.b_t = 0;
    W.b_amp = doa2u_xbe_f32(b + 0x18);
    W.el0 = (uint16_t)rd16(b + 0x1E);
    W.az0 = (uint16_t)rd16(b + 0x20);
    W.el_amp = (uint16_t)rd16(b + 0x22);
    W.el_t = 0;
    W.el_period = rd16(b + 0x24);
    W.az_amp = (uint16_t)rd16(b + 0x26);
    W.az_t = 0;
    W.az_period = rd16(b + 0x28);
    W.calm = rd16(b + 0x2A);
    W.calm_rand = rd16(b + 0x2C);
    W.gust = rd16(b + 0x2E);
    W.gust_rand = rd16(b + 0x30);
    W.timer = 0;
    W.limit = W.gust_rand ? (int16_t)(W.gust + rmod(W.gust_rand)) : W.gust;
}

/* FUN_0026B300 */
void d2s_fx_wind_reset(unsigned doa2u_stage)
{
    W.stage = doa2u_stage;
    W.owner = d2s_current();
    d2s_fx_wind_set_block(doa2u_xbe_u32(X_WIND_BLOCKS + doa2u_stage * 4u));
    W.blast = 0.0f;
    memset(W.ring, 0, sizeof W.ring);
    W.head = 0;
    W.blast_n = 0;
    W.blast_on = 0;
}
int d2s_fx_wind_mine(unsigned doa2u_stage)
{
    return W.owner >= 0 && W.owner == d2s_current() && W.stage == doa2u_stage;
}

/* FUN_0026B740: 1 in a fight; a win pose on a stage of 0x7ADD10 takes its
 * scale (cutscenes, 0x7ADD20, are not ported) */
static float wind_scale(int win_pose)
{
    int i;
    if (!win_pose) return 1.0f;
    for (i = 0; i < 2; i++)
        if ((uint16_t)rd16(X_WIN_SCALE + (uint32_t)i * 8u) == W.stage) return doa2u_xbe_f32(X_WIN_SCALE + (uint32_t)i * 8u + 4u);
    return 1.0f;
}

void d2s_fx_wind_blast(const float *pos)
{
    W.blast_on = 1;
    memcpy(W.blast_src, pos, sizeof W.blast_src);
}

/* FUN_0026B810 (the blast's part is 0x26B580, its tail) */
void d2s_fx_wind_step(int paused, int win_pose)
{
    if (W.none || paused) return;
    if (W.state == 0) {
        float *r = W.ring[W.head];
        r[0] = r[1] = r[2] = 0.0f;
        W.head = (W.head + 1) & 63u;
        if (W.calm != 0 || W.calm_rand != 0) {
            W.timer++;
            if (!(W.timer < W.limit)) {
                W.timer = 0;
                W.limit = (int16_t)(rmod(W.calm_rand) + W.calm);
                W.state = 1;
                W.a_t = 0;
                W.b_t = 0;
            }
        }
    } else if (W.state == 1) {
        float s = d2s_fx_wind_wave(W.type_a, W.a_amp_cur, W.a_t, W.a_period_cur) +
                  d2s_fx_wind_wave(W.type_b, W.b_amp, W.b_t, W.b_period) + W.bias, *r;
        int el, az;
        if (s < 0.0f) s = 0.0f;
        s *= wind_scale(win_pose);
        if (!(++W.a_t < W.a_period_cur)) {
            W.a_t = 0;
            W.a_period_cur = (int16_t)(W.a_period + rmod(W.a_period_rand));
            W.a_amp_cur = (float)(int)d2s_fx_rand() * 3.0517578e-05f * W.a_amp_rand + W.a_amp;
        }
        if (!(++W.b_t < W.b_period)) W.b_t = 0;
        el = tri((float)W.el_amp, W.el_t, W.el_period) + W.el0;
        az = tri((float)W.az_amp, W.az_t, W.az_period) + W.az0;
        if (!(++W.el_t < W.el_period)) W.el_t = 0;
        if (!(++W.az_t < W.az_period)) W.az_t = 0;
        r = W.ring[W.head];
        r[0] = d2s_fx_cos16(el) * d2s_fx_sin16(az) * s;
        r[1] = d2s_fx_sin16(el) * s;
        r[2] = d2s_fx_cos16(el) * d2s_fx_cos16(az) * s;
        W.head = (W.head + 1) & 63u;
        if (W.gust != 0 || W.gust_rand != 0) {
            W.timer++;
            if (!(W.timer < W.limit)) {
                if (0.001f < s) W.timer--;   /* the gust ends only in a lull */
                else {
                    W.timer = 0;
                    W.limit = (int16_t)(rmod(W.gust_rand) + W.gust);
                    W.state = 0;
                }
            }
        }
    }
    /* 0x26B580: an explosion's push, 30 frames */
    if (!W.blast_on) {
        if (W.blast_n == 0) { W.blast = 0.0f; return; }
        if (W.blast_n < 11) { W.blast = (float)W.blast_n * 0.030000001f; W.blast_n--; return; }
    } else W.blast_n = 30;
    W.blast = (1.0f - (float)(W.blast_n - 10) * 0.05f) * 0.3f;
    W.blast = d2s_fx_wind_wave(1, W.blast, W.blast_n & 3, 3) + 0.05f;
    W.blast_n--;
    W.blast_on = 0;
}

/* FUN_0026BB80 (+ FUN_0026B640, the blast away from its source) */
void d2s_fx_wind_at(float *out, int delay, const float *pos)
{
    unsigned i;
    if (W.none) { out[0] = out[1] = out[2] = 0.0f; return; }
    out[0] = out[1] = out[2] = 0.0f;
    if (W.blast != 0.0f && pos) {
        float d[3], l, k;
        d[0] = pos[0] - W.blast_src[0]; d[1] = pos[1] - W.blast_src[1]; d[2] = pos[2] - W.blast_src[2];
        l = sqrtf(d[2] * d[2] + d[1] * d[1] + d[0] * d[0]);
        k = l != 0.0f ? W.blast / l : W.blast;
        out[0] = k * d[0]; out[1] = k * d[1]; out[2] = k * d[2];
    }
    i = (W.head - (unsigned)delay - 1u) & 63u;
    out[0] += W.ring[i][0];
    out[1] += W.ring[i][1];
    out[2] += W.ring[i][2];
}
