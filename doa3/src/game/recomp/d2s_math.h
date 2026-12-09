/* The small math helpers DOA2U's stage code uses everywhere (Core::Math,
 * Core::Maths), shared by the stage ports. Static inline: a stage file may
 * still have an older local copy under its own name; move it here when the
 * file is next worked on (STAGE_IMPORT_GUIDE.md 0.3).
 *
 * Conventions (as DOA2U's): row vectors, a point p transformed is p * M,
 * the translation in m[12..14]; 16-bit angles (0x10000 a turn); D2SMat is
 * d2s.h's; the work matrix is d2s_w (d2s_w_translate / _rot_* / _scale).
 *
 * Not here, on purpose:
 *  - random numbers other than Core::Math::Random's shared stream
 *    (d2s_fx_rand): Rayhouse and Yozakura keep their own streams so their
 *    effects draw the same numbers as DOA2U's do there;
 *  - clamps with a stage's own edge rules (Island's clampf(v, hi) clamps to
 *    [0, hi], Yozakura's to [-lim, lim]). */
#ifndef D2S_MATH_H
#define D2S_MATH_H
#include <math.h>
#include <string.h>
#include "d2s_fx.h"

/* ── scalars ─────────────────────────────────────────────────────────── */
/* Core::Math::Random() / 32768: [0, 1) on the shared stream */
static inline float d2s_rndf(void) { return (float)(int)d2s_fx_rand() * 3.0517578e-05f; }
/* Core::Math::Trig::FixedAtan2(y, x): a 16-bit angle */
static inline int32_t d2s_atan16(float y, float x) { return (int32_t)(atan2((double)y, (double)x) * (32768.0 / 3.14159265358979)) & 0xFFFF; }
/* FUN_00283650: acos(c) as a 16-bit angle (__ftol2 of acos * 10430.378) */
static inline int32_t d2s_acos16(float c) { if (c > 1.0f) c = 1.0f; if (c < -1.0f) c = -1.0f; return (int32_t)(acosf(c) * 10430.378f); }
/* degrees to a 16-bit angle, as DOA2U's (int)(d * 182.04445) */
static inline uint32_t d2s_deg16(float d) { return (uint32_t)(int32_t)(d * 182.04445f) & 0xFFFFu; }
static inline float d2s_clampf(float v, float lo, float hi) { return v < lo ? lo : v > hi ? hi : v; }

/* ── 3-vectors ───────────────────────────────────────────────────────── */
static inline void d2s_v3_sub(const float *a, const float *b, float *o) { o[0] = a[0] - b[0]; o[1] = a[1] - b[1]; o[2] = a[2] - b[2]; }
static inline float d2s_v3_dot(const float *a, const float *b) { return a[0] * b[0] + a[1] * b[1] + a[2] * b[2]; }
/* Core::Math::Vectors::CrossProduct(a, b, o): o = a x b (o may be a or b) */
static inline void d2s_v3_cross(const float *a, const float *b, float *o)
{
    float r[3];
    r[0] = a[1] * b[2] - a[2] * b[1]; r[1] = a[2] * b[0] - a[0] * b[2]; r[2] = a[0] * b[1] - a[1] * b[0];
    memcpy(o, r, 12);
}
static inline float d2s_v3_len(const float *v) { return sqrtf(d2s_v3_dot(v, v)); }
static inline float d2s_v3_dist(const float *a, const float *b) { float d[3]; d2s_v3_sub(a, b, d); return d2s_v3_len(d); }
/* Core::Math::Vectors::Normalize: a zero vector is left as it is */
static inline void d2s_v3_norm(float *v) { float l = d2s_v3_len(v); if (l > 0.0f) { v[0] /= l; v[1] /= l; v[2] /= l; } }
/* FUN_002838A0: o = v / |v| (rsqrt), 0 for a zero vector */
static inline void d2s_v3_unit(const float *v, float *o)
{
    float l = d2s_v3_dot(v, v);
    if (l > 0.0f) { l = 1.0f / sqrtf(l); o[0] = v[0] * l; o[1] = v[1] * l; o[2] = v[2] * l; }
    else o[0] = o[1] = o[2] = 0.0f;
}
/* FUN_0014BB90(plane, a, b, c): the plane through a, b, c: n = |(b - a) x
 * (c - a)|, d = -(a . n) */
static inline void d2s_plane3(float *pl, const float *a, const float *b, const float *c)
{
    float e1[3], e2[3];
    d2s_v3_sub(b, a, e1); d2s_v3_sub(c, a, e2);
    d2s_v3_cross(e1, e2, pl);
    d2s_v3_norm(pl);
    pl[3] = -d2s_v3_dot(a, pl);
}
/* FUN_0014A9F0(o, plane, {p, d}): where the line p + t d meets the plane
 * (0 when parallel; DOA2U divides anyway) */
static inline int d2s_plane_line(float *o, const float *pl, const float *p, const float *d)
{
    float den = d2s_v3_dot(pl, d), t;
    if (den == 0.0f) return 0;
    t = -(d2s_v3_dot(pl, p) + pl[3]) / den;
    o[0] = p[0] + d[0] * t; o[1] = p[1] + d[1] * t; o[2] = p[2] + d[2] * t;
    return 1;
}

/* ── 4x4 matrices ────────────────────────────────────────────────────── */
static inline void d2s_m_ident(D2SMat *m) { memset(m, 0, sizeof *m); m->m[0] = m->m[5] = m->m[10] = m->m[15] = 1.0f; }
/* o = a * b (o may be a or b) */
static inline void d2s_m_mul(const D2SMat *a, const D2SMat *b, D2SMat *o)
{
    D2SMat t;
    int i, j;
    for (i = 0; i < 4; i++)
        for (j = 0; j < 4; j++)
            t.m[i * 4 + j] = a->m[i * 4] * b->m[j] + a->m[i * 4 + 1] * b->m[4 + j] + a->m[i * 4 + 2] * b->m[8 + j] + a->m[i * 4 + 3] * b->m[12 + j];
    *o = t;
}
/* MultiplyWorkMatrixRH 0x285240: d2s_w = m * d2s_w (m in the object's space) */
static inline void d2s_w_rh(const D2SMat *m) { d2s_m_mul(m, &d2s_w, &d2s_w); }
/* Core::Math::Matrices::TransformPoint: o = (v, 1) * m, xyz */
static inline void d2s_m_point(const D2SMat *m, const float *v, float *o)
{
    float r[3];
    int j;
    for (j = 0; j < 3; j++) r[j] = v[0] * m->m[j] + v[1] * m->m[4 + j] + v[2] * m->m[8 + j] + m->m[12 + j];
    memcpy(o, r, 12);
}
/* TransformDir4: the 3x3 part */
static inline void d2s_m_dir(const D2SMat *m, const float *v, float *o)
{
    float r[3];
    int j;
    for (j = 0; j < 3; j++) r[j] = v[0] * m->m[j] + v[1] * m->m[4 + j] + v[2] * m->m[8 + j];
    memcpy(o, r, 12);
}
/* (v, 1) * m with the w divide (an unprojection); 0 when w is 0 */
static inline int d2s_m_project(const D2SMat *m, const float *v, float *o)
{
    float r[4];
    int j;
    for (j = 0; j < 4; j++) r[j] = v[0] * m->m[j] + v[1] * m->m[4 + j] + v[2] * m->m[8 + j] + m->m[12 + j];
    if (r[3] == 0.0f) return 0;
    o[0] = r[0] / r[3]; o[1] = r[1] / r[3]; o[2] = r[2] / r[3];
    return 1;
}
/* InvertMatrix / FUN_00284E10: the general inverse (0 singular) */
static inline int d2s_m_inverse(const D2SMat *a, D2SMat *o)
{
    const float *m = a->m;
    float inv[16], det;
    int i;
    inv[0] = m[5] * m[10] * m[15] - m[5] * m[11] * m[14] - m[9] * m[6] * m[15] + m[9] * m[7] * m[14] + m[13] * m[6] * m[11] - m[13] * m[7] * m[10];
    inv[4] = -m[4] * m[10] * m[15] + m[4] * m[11] * m[14] + m[8] * m[6] * m[15] - m[8] * m[7] * m[14] - m[12] * m[6] * m[11] + m[12] * m[7] * m[10];
    inv[8] = m[4] * m[9] * m[15] - m[4] * m[11] * m[13] - m[8] * m[5] * m[15] + m[8] * m[7] * m[13] + m[12] * m[5] * m[11] - m[12] * m[7] * m[9];
    inv[12] = -m[4] * m[9] * m[14] + m[4] * m[10] * m[13] + m[8] * m[5] * m[14] - m[8] * m[6] * m[13] - m[12] * m[5] * m[10] + m[12] * m[6] * m[9];
    inv[1] = -m[1] * m[10] * m[15] + m[1] * m[11] * m[14] + m[9] * m[2] * m[15] - m[9] * m[3] * m[14] - m[13] * m[2] * m[11] + m[13] * m[3] * m[10];
    inv[5] = m[0] * m[10] * m[15] - m[0] * m[11] * m[14] - m[8] * m[2] * m[15] + m[8] * m[3] * m[14] + m[12] * m[2] * m[11] - m[12] * m[3] * m[10];
    inv[9] = -m[0] * m[9] * m[15] + m[0] * m[11] * m[13] + m[8] * m[1] * m[15] - m[8] * m[3] * m[13] - m[12] * m[1] * m[11] + m[12] * m[3] * m[9];
    inv[13] = m[0] * m[9] * m[14] - m[0] * m[10] * m[13] - m[8] * m[1] * m[14] + m[8] * m[2] * m[13] + m[12] * m[1] * m[10] - m[12] * m[2] * m[9];
    inv[2] = m[1] * m[6] * m[15] - m[1] * m[7] * m[14] - m[5] * m[2] * m[15] + m[5] * m[3] * m[14] + m[13] * m[2] * m[7] - m[13] * m[3] * m[6];
    inv[6] = -m[0] * m[6] * m[15] + m[0] * m[7] * m[14] + m[4] * m[2] * m[15] - m[4] * m[3] * m[14] - m[12] * m[2] * m[7] + m[12] * m[3] * m[6];
    inv[10] = m[0] * m[5] * m[15] - m[0] * m[7] * m[13] - m[4] * m[1] * m[15] + m[4] * m[3] * m[13] + m[12] * m[1] * m[7] - m[12] * m[3] * m[5];
    inv[14] = -m[0] * m[5] * m[14] + m[0] * m[6] * m[13] + m[4] * m[1] * m[14] - m[4] * m[2] * m[13] - m[12] * m[1] * m[6] + m[12] * m[2] * m[5];
    inv[3] = -m[1] * m[6] * m[11] + m[1] * m[7] * m[10] + m[5] * m[2] * m[11] - m[5] * m[3] * m[10] - m[9] * m[2] * m[7] + m[9] * m[3] * m[6];
    inv[7] = m[0] * m[6] * m[11] - m[0] * m[7] * m[10] - m[4] * m[2] * m[11] + m[4] * m[3] * m[10] + m[8] * m[2] * m[7] - m[8] * m[3] * m[6];
    inv[11] = -m[0] * m[5] * m[11] + m[0] * m[7] * m[9] + m[4] * m[1] * m[11] - m[4] * m[3] * m[9] - m[8] * m[1] * m[7] + m[8] * m[3] * m[5];
    inv[15] = m[0] * m[5] * m[10] - m[0] * m[6] * m[9] - m[4] * m[1] * m[10] + m[4] * m[2] * m[9] + m[8] * m[1] * m[6] - m[8] * m[2] * m[5];
    det = m[0] * inv[0] + m[1] * inv[4] + m[2] * inv[8] + m[3] * inv[12];
    if (det == 0.0f) return 0;
    det = 1.0f / det;
    for (i = 0; i < 16; i++) o->m[i] = inv[i] * det;
    return 1;
}
/* the camera billboard (0x14C770 / 0x14DB30's 0xE0DB40: identity, rotate y
 * by the yaw, x by -pitch) for DOA2U's camera-facing sprites */
static inline void d2s_m_billboard(D2SMat *o)
{
    D2SMat s = d2s_w;
    d2s_m_ident(&d2s_w);
    d2s_w_rot_y(d2s_yaw);
    d2s_w_rot_x((uint32_t)(-(int32_t)d2s_pitch) & 0xFFFFu);
    *o = d2s_w;
    d2s_w = s;
}
#endif
