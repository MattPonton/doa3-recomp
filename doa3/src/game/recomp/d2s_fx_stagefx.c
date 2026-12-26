/* DOA2 Ultimate's StageFx engine (DOA2.xbe 0x2647B0-0x2678F0, with
 * ProcessCylinderOccluderFades 0x14B690 and StageFx_DrawPropObject
 * 0x1FCF00). See d2s_fx.h. Users: Downtown, Island, Biolab (DOA2U also
 * Dragon Hill and Crimson).
 *
 * What it does, as DOA2U:
 *  - init (0x2647B0): a table of 0x38-byte fade entries and the segment
 *    points of the floor plan the entries sort by;
 *  - update (0x2677D0): each entry's occluder hides a displayed fighter
 *    (bone 0) from the eye (0x2648F0: a PVX of the dat (0x14B4D0) or an
 *    upright cylinder (0x14B690)); its alpha moves 0.1 a frame toward its
 *    minimum or 1 (a camera cut snaps it); then the draw order: entries by
 *    bucket (their sort mode) far to near (0x265720), the point entries put
 *    in front of the first segment entry whose segment their sight line
 *    (or tangents, with a radius) crosses (0x266F10, 0x2659A0), the rest
 *    last;
 *  - passes (0x266E50): 0 the faded entries (alpha < 1, DOA2U draws it from
 *    an effect slot after the fighters), 1 the others; each entry's draw list
 *    (0x2652F0), or a list drawn unfaded (0x265490);
 *  - instancing at locator groups (0x267590 / 0x266990 / 0x2650F0), the
 *    locator lists (BuildStageObjectMatrices 0x2657C0 and accessors), the
 *    animation tracks (0x264BC0, 0x265C10, 0x265DA0, 0x265BC0, 0x265BF0) and
 *    the stage SE helpers (0x266850, 0x2668A0).
 * Draws: DrawObjectEx(.., 0x700, 1), DrawOpaqueObject and 0x288C00(..,
 * 0x702) are DOA3's stage draw (d2s_draw_opaque); faded and blended draws
 * DOA3's DrawStageObject (d2s_draw_alpha), as in kokuan.c. */
#define RECOMP_GENERATED_CODE
#include "recomp_types.h"
#include <stdio.h>
#include <string.h>
#include <math.h>
#include "../doa2u_xbe.h"
#include "d2s_fx.h"

/* ── occluders ────────────────────────────────────────────────────────── */
static void sub3(const float *a, const float *b, float *o) { o[0] = a[0] - b[0]; o[1] = a[1] - b[1]; o[2] = a[2] - b[2]; }
static float dot3(const float *a, const float *b) { return a[0] * b[0] + a[1] * b[1] + a[2] * b[2]; }
static void cross3(const float *a, const float *b, float *o)
{
    o[0] = a[1] * b[2] - a[2] * b[1]; o[1] = a[2] * b[0] - a[0] * b[2]; o[2] = a[0] * b[1] - a[1] * b[0];
}
static float dist3(const float *a, const float *b) { float d[3]; sub3(a, b, d); return sqrtf(dot3(d, d)); }
/* the segment p0-p1 through the triangle (as d2s.c's) */
static int seg_tri(const float *p0, const float *p1, const float *a, const float *b, const float *c)
{
    float e1[3], e2[3], d[3], h[3], q[3], t0[3], det, u, v, t;
    sub3(b, a, e1); sub3(c, a, e2); sub3(p1, p0, d);
    cross3(d, e2, h);
    det = dot3(e1, h);
    if (det > -1e-8f && det < 1e-8f) return 0;
    sub3(p0, a, t0);
    u = dot3(t0, h) / det;
    if (u < 0.0f || u > 1.0f) return 0;
    cross3(t0, e1, q);
    v = dot3(d, q) / det;
    if (v < 0.0f || u + v > 1.0f) return 0;
    t = dot3(e2, q) / det;
    return t >= 0.0f && t <= 1.0f;
}
/* FUN_0014B4D0(eye, fighter, centre, radius, occluder): 1 when the
 * occluder ({.., +8 vertices, +0xC triangles, +0x10 centre, +0x1C radius},
 * stage space by m) does not cross the sight line eye -> fighter */
static int pvx_clear(uint32_t occ, const D2SMat *m, const float *eye, const float *fp)
{
    uint32_t vb = occ + MEM32(occ + 8), tb = occ + MEM32(occ + 0xC), nv = MEM32(vb), nt = MEM32(tb), i;
    float c[3], cl[3], r = MEMF(occ + 0x1C), d[3], e[3], dd, t, q[3];
    memcpy(cl, (const void *)XBOX_PTR(occ + 0x10), 12);
    d2s_to_world(m, cl, c);
    sub3(fp, eye, d); sub3(c, eye, e);
    dd = dot3(d, d);
    t = dd > 0.0f ? dot3(e, d) / dd : 0.0f;
    q[0] = eye[0] + d[0] * t; q[1] = eye[1] + d[1] * t; q[2] = eye[2] + d[2] * t;
    if (dist3(q, c) > r) return 1;
    if (dist3(eye, fp) + r < dist3(eye, c)) return 1;
    if (nv > 256 || nt > 512) return 1;
    for (i = 0; i < nt; i++) {
        float tr[3][3];
        int k;
        for (k = 0; k < 3; k++) {
            uint32_t ix = MEM32(tb + 4 + i * 12u + k * 4u);
            float v[3];
            if (ix >= nv) return 1;
            memcpy(v, (const void *)XBOX_PTR(vb + 4 + ix * 12u), 12);
            d2s_to_world(m, v, tr[k]);
        }
        if (seg_tri(eye, fp, tr[0], tr[1], tr[2])) return 0;
    }
    return 1;
}

/* ── ProcessCylinderOccluderFades 0x14B690 ─────────────────────────────── */
static int inv4(const float *m, float *o)
{
    float t[16], det;
    int i;
    t[0] = m[5]*m[10]*m[15] - m[5]*m[11]*m[14] - m[9]*m[6]*m[15] + m[9]*m[7]*m[14] + m[13]*m[6]*m[11] - m[13]*m[7]*m[10];
    t[4] = -m[4]*m[10]*m[15] + m[4]*m[11]*m[14] + m[8]*m[6]*m[15] - m[8]*m[7]*m[14] - m[12]*m[6]*m[11] + m[12]*m[7]*m[10];
    t[8] = m[4]*m[9]*m[15] - m[4]*m[11]*m[13] - m[8]*m[5]*m[15] + m[8]*m[7]*m[13] + m[12]*m[5]*m[11] - m[12]*m[7]*m[9];
    t[12] = -m[4]*m[9]*m[14] + m[4]*m[10]*m[13] + m[8]*m[5]*m[14] - m[8]*m[6]*m[13] - m[12]*m[5]*m[10] + m[12]*m[6]*m[9];
    t[1] = -m[1]*m[10]*m[15] + m[1]*m[11]*m[14] + m[9]*m[2]*m[15] - m[9]*m[3]*m[14] - m[13]*m[2]*m[11] + m[13]*m[3]*m[10];
    t[5] = m[0]*m[10]*m[15] - m[0]*m[11]*m[14] - m[8]*m[2]*m[15] + m[8]*m[3]*m[14] + m[12]*m[2]*m[11] - m[12]*m[3]*m[10];
    t[9] = -m[0]*m[9]*m[15] + m[0]*m[11]*m[13] + m[8]*m[1]*m[15] - m[8]*m[3]*m[13] - m[12]*m[1]*m[11] + m[12]*m[3]*m[9];
    t[13] = m[0]*m[9]*m[14] - m[0]*m[10]*m[13] - m[8]*m[1]*m[14] + m[8]*m[2]*m[13] + m[12]*m[1]*m[10] - m[12]*m[2]*m[9];
    t[2] = m[1]*m[6]*m[15] - m[1]*m[7]*m[14] - m[5]*m[2]*m[15] + m[5]*m[3]*m[14] + m[13]*m[2]*m[7] - m[13]*m[3]*m[6];
    t[6] = -m[0]*m[6]*m[15] + m[0]*m[7]*m[14] + m[4]*m[2]*m[15] - m[4]*m[3]*m[14] - m[12]*m[2]*m[7] + m[12]*m[3]*m[6];
    t[10] = m[0]*m[5]*m[15] - m[0]*m[7]*m[13] - m[4]*m[1]*m[15] + m[4]*m[3]*m[13] + m[12]*m[1]*m[7] - m[12]*m[3]*m[5];
    t[14] = -m[0]*m[5]*m[14] + m[0]*m[6]*m[13] + m[4]*m[1]*m[14] - m[4]*m[2]*m[13] - m[12]*m[1]*m[6] + m[12]*m[2]*m[5];
    t[3] = -m[1]*m[6]*m[11] + m[1]*m[7]*m[10] + m[5]*m[2]*m[11] - m[5]*m[3]*m[10] - m[9]*m[2]*m[7] + m[9]*m[3]*m[6];
    t[7] = m[0]*m[6]*m[11] - m[0]*m[7]*m[10] - m[4]*m[2]*m[11] + m[4]*m[3]*m[10] + m[8]*m[2]*m[7] - m[8]*m[3]*m[6];
    t[11] = -m[0]*m[5]*m[11] + m[0]*m[7]*m[9] + m[4]*m[1]*m[11] - m[4]*m[3]*m[9] - m[8]*m[1]*m[7] + m[8]*m[3]*m[5];
    t[15] = m[0]*m[5]*m[10] - m[0]*m[6]*m[9] - m[4]*m[1]*m[10] + m[4]*m[2]*m[9] + m[8]*m[1]*m[6] - m[8]*m[2]*m[5];
    det = m[0] * t[0] + m[1] * t[4] + m[2] * t[8] + m[3] * t[12];
    if (fabsf(det) < 1e-12f) return 0;
    for (i = 0; i < 16; i++) o[i] = t[i] / det;
    return 1;
}
static void unproject(const float *ivp, float x, float y, float *o)
{
    float r[4];
    int j;
    for (j = 0; j < 4; j++) r[j] = x * ivp[j] + y * ivp[4 + j] + ivp[12 + j];
    if (fabsf(r[3]) < 1e-9f) r[3] = 1.0f;
    o[0] = r[0] / r[3]; o[1] = r[1] / r[3]; o[2] = r[2] / r[3];
}
static int in_cyl(const D2SFxCyl *c, const float *p)
{
    float dx = p[0] - c->x, dz = p[2] - c->z;
    return p[1] > c->y0 && p[1] < c->y1 && sqrtf(dx * dx + dz * dz) < c->r;
}
/* hidden while the eye or a near-plane corner (NDC +-1.25 through the
 * inverse view-projection 0x87A900) is inside, or (fighters) the line from
 * one of them to a shown fighter's bone 0 crosses it on the vertical plane
 * through its axis square to the line; alpha -+ 0.1 (cut: 1), 0..1 */
void d2s_fx_cyl_fades(D2SFxCyl *cyls, int n, int fighters, int cut)
{
    float vp[16], ivp[16], src[3][3], bone[2][3], rate = cut ? 1.0f : 0.1f;
    int shown[2], i, j, k, s, f;
    for (i = 0; i < 4; i++)
        for (j = 0; j < 4; j++) {
            float t = 0.0f;
            for (k = 0; k < 4; k++) t += d2s_view[i * 4 + k] * d2s_proj[k * 4 + j];
            vp[i * 4 + j] = t;
        }
    memcpy(src[0], d2s_eye, 12);
    if (inv4(vp, ivp)) { unproject(ivp, -1.25f, -1.25f, src[1]); unproject(ivp, 1.25f, 1.25f, src[2]); }
    else { memcpy(src[1], d2s_eye, 12); memcpy(src[2], d2s_eye, 12); }
    (void)fighters;   /* DOA2U leaves the fighters out only in cutscenes (none here) */
    for (f = 0; f < 2; f++) { shown[f] = d2s_fighter_shown(f); if (shown[f]) d2s_bone_pos(f, 0, bone[f]); }
    for (i = 0; i < n; i++) {
        D2SFxCyl *c = &cyls[i];
        int hid = 0;
        for (s = 0; s < 3 && !hid; s++) {
            const float *p = src[s];
            if (in_cyl(c, p)) { hid = 1; break; }
            for (f = 0; f < 2 && !hid; f++) {
                float d[3], h[3], l, off, a, den, t, q[3];
                if (!shown[f]) continue;
                d[0] = bone[f][0] - p[0]; d[1] = bone[f][1] - p[1]; d[2] = bone[f][2] - p[2];
                l = sqrtf(d[0] * d[0] + d[1] * d[1] + d[2] * d[2]);
                if (l < 1e-6f) continue;
                d[0] /= l; d[1] /= l; d[2] /= l;
                l = sqrtf(d[0] * d[0] + d[2] * d[2]);
                if (l < 1e-6f) continue;
                h[0] = d[0] / l; h[1] = 0.0f; h[2] = d[2] / l;
                off = -(h[0] * c->x + h[2] * c->z);
                a = h[0] * p[0] + h[2] * p[2] + off;
                if ((h[0] * bone[f][0] + h[2] * bone[f][2] + off) * a > 0.0f) continue;
                den = h[0] * d[0] + h[2] * d[2];
                if (fabsf(den) < 1e-9f) continue;
                t = -a / den;
                q[0] = p[0] + d[0] * t; q[1] = p[1] + d[1] * t; q[2] = p[2] + d[2] * t;
                if (in_cyl(c, q)) hid = 1;
            }
        }
        c->hidden = (uint32_t)hid;
        c->a += hid ? -rate : rate;
        if (c->a > 1.0f) c->a = 1.0f;
        if (c->a < 0.0f) c->a = 0.0f;
    }
}

/* ── init / update ────────────────────────────────────────────────────── */
int d2s_fx_sfx_init(D2SFx *s, unsigned section, uint32_t xbe_entries, int n, uint32_t xbe_points, int npoints, uint32_t arg6)
{
    int i;
    memset(s, 0, sizeof *s);
    if (n < 0 || n > 50 || npoints < 0 || npoints > 64) return 0;   /* 0xE56ED8..0xE57060: 50 sort nodes */
    if (n && !doa2u_xbe_read(xbe_entries, s->e, (uint32_t)n * 0x38u)) return 0;
    if (npoints && !doa2u_xbe_read(xbe_points, s->seg_pts, (uint32_t)npoints * 8u)) return 0;
    s->section = section;
    s->n = n;
    s->nseg = npoints;
    s->arg6 = arg6;
    s->draw_reversed = 1;
    s->eye_x = d2s_eye[0];
    s->eye_z = d2s_eye[2];
    for (i = 0; i < n; i++) {
        s->e[i].alpha = 1.0f;
        s->e[i].enabled = 1;
        s->e[i].ignore[0] = s->e[i].ignore[1] = 0;
    }
    s->ok = 1;
    return 1;
}
void d2s_fx_sfx_bind_cylinder(D2SFx *s, int i, D2SFxCyl *c) { if (i >= 0 && i < 64) s->cyl[i] = c; }

/* FUN_002648F0 */
static void occluder_tests(D2SFx *s, const D2SMat *stage)
{
    uint32_t sec = d2s_fx_dat_section(s->section), noc = sec ? MEM32(sec + 0x10) : 0;
    float fp[2][3];
    int shown[2], i, f;
    for (f = 0; f < 2; f++) { shown[f] = d2s_fighter_shown(f); d2s_bone_pos(f, 0, fp[f]); }
    for (i = 0; i < s->n; i++) {
        D2SFxEntry *e = &s->e[i];
        e->hidden = 0;
        if (e->occ & 0x8000u) {
            D2SFxCyl *c = s->cyl[i];
            if (c) { d2s_fx_cyl_fades(c, 1, 1, 0); e->hidden = (uint8_t)c->hidden; }
            continue;
        }
        if (!sec || e->occ >= noc) continue;
        for (f = 0; f < 2; f++)
            if (shown[f] && !e->ignore[f] && !e->hidden)
                e->hidden |= (uint8_t)!pvx_clear(sec + MEM32(sec + 0x14u + (uint32_t)e->occ * 4u), stage, d2s_eye, fp[f]);
    }
}

/* FUN_00266A10: squared distance (x, z) from the eye to segment a-b */
static float seg_dist2(float ex, float ez, const float *a, const float *b)
{
    float dz = b[1] - a[1], dx = b[0] - a[0], l2 = dz * dz + dx * dx, ux = dx, uz = dz, px, pz, t, wx, wz;
    float fx = ex - a[0], fz = ez - a[1], proj, d1, d2;
    if (l2 != 0.0f) { float k = 1.0f / sqrtf(l2); ux = k * dx; uz = k * dz; }
    proj = fz * uz + fx * ux;
    px = a[0] + ux * proj; pz = a[1] + uz * proj;
    if (dx != 0.0f) t = (px - a[0]) / dx;
    else if (dz != 0.0f) t = (pz - a[1]) / dz;
    else goto ends;
    if (0.0f <= t && t <= 1.0f) {
        wx = ex - px; wz = ez - pz;
        return wz * wz + wx * wx;
    }
ends:
    d1 = fz * fz + fx * fx;
    d2 = (ez - b[1]) * (ez - b[1]) + (ex - b[0]) * (ex - b[0]);
    return d1 < d2 ? d1 : d2;
}

/* sort lists: DOA2U's nodes {next, u16 entry} from a 50-node pool */
typedef struct Node { struct Node *next; int idx; } Node;
static Node s_pool[50];
static int s_pool_n;
static Node *s_bucket[3];

/* FUN_00265720: each bucket far to near */
static void buckets(D2SFx *s)
{
    int i;
    s_pool_n = 0;
    s_bucket[0] = s_bucket[1] = s_bucket[2] = NULL;
    for (i = 0; i < s->n; i++) {
        uint32_t b = s->e[i].sort;
        Node **prev, *node, *nn;
        if (b > 2) b = 2;   /* DOA2U indexes 0xE57130 + sort * 8 (0..2) */
        prev = &s_bucket[b];
        node = *prev;
        if (node) {
            for (;;) {
                if (s->e[node->idx].key <= s->e[i].key) break;
                prev = &node->next;
                if (!node->next) break;
                node = node->next;
            }
        }
        if (s_pool_n >= 50) return;
        nn = &s_pool[s_pool_n++];
        nn->idx = i;
        nn->next = *prev;
        *prev = nn;
    }
}

static int side(const float *o, const float *u, const float *v)
{
    return 0.0f <= (u[0] - o[0]) * (v[1] - o[1]) - (u[1] - o[1]) * (v[0] - o[0]);
}
/* the sight line eye -> q crosses segment a-b */
static int crosses(const float *eye, const float *q, const float *a, const float *b)
{
    return side(a, b, eye) != side(a, b, q) && side(q, eye, b) != side(q, eye, a);
}
/* FUN_002659A0: the tangent points from the eye to the circle */
static int tangents(float *out, const float *c, float r, const float *eye)
{
    float d2 = (c[1] - eye[1]) * (c[1] - eye[1]) + (c[0] - eye[0]) * (c[0] - eye[0]), d = d2, t, dx, dz, l;
    int a;
    if (1e-05f < d) d = sqrtf(d);
    if (!(r <= d)) return 0;
    t = d * d - r * r;
    if (1e-05f < t) t = sqrtf(t);
    a = (int)(float)(acos((double)(t / d)) * 10430.378);
    dx = c[0] - eye[0]; dz = c[1] - eye[1];
    l = dz * dz + dx * dx;
    if (l != 0.0f) { l = 1.0f / sqrtf(l); dx *= l; dz *= l; }
    dx *= t; dz *= t;
    out[0] = d2s_fx_cos16(a) * dx - d2s_fx_sin16(a) * dz + eye[0];
    out[1] = d2s_fx_sin16(a) * dx + d2s_fx_cos16(a) * dz + eye[1];
    out[2] = d2s_fx_cos16(-a) * dx - d2s_fx_sin16(-a) * dz + eye[0];
    out[3] = d2s_fx_sin16(-a) * dx + d2s_fx_cos16(-a) * dz + eye[1];
    return 1;
}

/* FUN_00266F10: the point entries into the segment entries' order */
static void sort_default(D2SFx *s)
{
    float eye[2] = { s->eye_x, s->eye_z };
    Node *n8, *next, **prev, *n9, *last;
    buckets(s);
    for (n8 = s_bucket[1]; n8; n8 = next) {
        const D2SFxEntry *e12 = &s->e[n8->idx];
        next = n8->next;
        prev = &s_bucket[0];
        for (n9 = *prev; n9; prev = &n9->next, n9 = n9->next) {
            const D2SFxEntry *e13 = &s->e[n9->idx];
            const float *p2, *p3;
            float q[2], t[4];
            if (e13->sort != 0) continue;
            p2 = s->seg_pts[e13->seg_a & 63];
            p3 = s->seg_pts[e13->seg_b & 63];
            if (0.0f < e12->radius) {
                q[0] = e12->px; q[1] = e12->pz;
                if (tangents(t, q, e12->radius, eye) && (crosses(eye, t, p2, p3) || crosses(eye, t + 2, p2, p3))) break;
            } else {
                q[0] = e12->px; q[1] = e12->pz;
                if (crosses(eye, q, p2, p3)) break;
            }
        }
        n8->next = *prev;
        *prev = n8;
    }
    if (!s_bucket[0]) { s_bucket[0] = s_bucket[2]; return; }
    for (last = s_bucket[0]; last->next; last = last->next) {}
    if (s_bucket[2]) {
        Node *t = s_bucket[2];
        while (t->next) t = t->next;
        t->next = last->next;
        last->next = s_bucket[2];
    }
}

static D2SFxSortB s_sort_b;

/* FUN_002677D0 */
void d2s_fx_sfx_update(D2SFx *s, int cut, int cam_index, const D2SMat *stage, void (*sort)(D2SFx *))
{
    Node *nd;
    int i;
    if (!s->ok) return;
    s->eye_x = d2s_eye[0];
    s->eye_z = d2s_eye[2];
    occluder_tests(s, stage);
    for (i = 0; i < s->n; i++) {
        D2SFxEntry *e = &s->e[i];
        float a = e->alpha + (e->hidden ? -0.1f : 0.1f);
        if (a > 1.0f) a = 1.0f;
        else if (a < e->min_alpha) a = e->min_alpha;
        e->alpha = a;
        /* DOA2U keeps the camera index per entry: a camera change snaps the first one */
        if (cut || cam_index != s->cam_index) e->alpha = e->hidden ? e->min_alpha : 1.0f;
        s->cam_index = cam_index;
    }
    for (i = 0; i < s->n; i++) {
        D2SFxEntry *e = &s->e[i];
        if (e->sort == 0) e->key = seg_dist2(s->eye_x, s->eye_z, s->seg_pts[e->seg_a & 63], s->seg_pts[e->seg_b & 63]);
        else if (e->sort == 1) e->key = (e->pz - s->eye_z) * (e->pz - s->eye_z) + (e->px - s->eye_x) * (e->px - s->eye_x);
        else e->key = 0.0f;
    }
    if (s_sort_b) {   /* d2s_fx_sfx_update_b: the stage's sort sees the buckets */
        D2SFxBuckets b;
        int k;
        memset(&b, 0, sizeof b);
        buckets(s);
        for (k = 0; k < 3; k++)
            for (nd = s_bucket[k]; nd && b.n[k] < 64; nd = nd->next) b.idx[k][b.n[k]++] = (uint16_t)nd->idx;
        s_sort_b(s, &b);
        memset(s->order, 0, sizeof s->order);
        for (i = 0; i < b.nout && i < 64 && i < s->n; i++) {
            int x = b.out[i] < (unsigned)s->n ? b.out[i] : 0;
            s->order[i] = (uint16_t)x;
            s->e[x].order = (uint8_t)(s->n - i - 1);
        }
        return;
    }
    if (sort) sort(s);
    else sort_default(s);
    memset(s->order, 0, sizeof s->order);
    for (i = 0, nd = s_bucket[0]; nd && i < 64; nd = nd->next, i++) {
        s->order[i] = (uint16_t)nd->idx;
        s->e[nd->idx].order = (uint8_t)(s->n - i - 1);
    }
}

/* as d2s_fx_sfx_update with a sort that is given the three buckets (each
 * far to near, as 0x265720 leaves them in 0xE57130) and writes the draw
 * order (DOA2U's custom sorts, Biolab_SortTransparents) */
void d2s_fx_sfx_update_b(D2SFx *s, int cut, int cam_index, const D2SMat *stage, D2SFxSortB sort)
{
    s_sort_b = sort;
    d2s_fx_sfx_update(s, cut, cam_index, stage, NULL);
    s_sort_b = NULL;
}

/* ── an effects render list: DOA3's faded draws (DrawStageObject 0x17DD20)
 * go to the list at 0xB58A78's end; between begin and end they go to ours
 * instead, run when the stage says (DOA3's 0x180730), so a burst of many
 * objects does not fill the frame's last list (0xAD8A78). */
#define A_LIST_END   0xB58A78u
#define LIST_OBJ     0x400u     /* an object's room (kokuan.c's reflection list) */
uint32_t xbox_HeapAllocHigh(uint32_t size, uint32_t alignment);
void sub_00180730_gen(void);
int d2s_fx_list_create(D2SFxList *l, unsigned objects)
{
    memset(l, 0, sizeof *l);
    if (!objects) return 0;
    l->size = objects * LIST_OBJ;
    l->base = xbox_HeapAllocHigh(l->size, 16);
    if (!l->base) { l->size = 0; return 0; }
    l->end = l->base;
    l->frame = ~0u;
    return 1;
}
void d2s_fx_list_reset(D2SFxList *l)
{
    if (!l || !l->base || l->open) return;
    l->end = l->base;
    l->frame = ~0u;
}
void d2s_fx_list_begin(D2SFxList *l)
{
    if (!l->base || l->open) return;
    if (l->frame != d2s_live_frames) { l->end = l->base; l->frame = d2s_live_frames; }
    l->saved = MEM32(A_LIST_END);
    MEM32(A_LIST_END) = l->end;
    l->open = 1;
}
void d2s_fx_list_end(D2SFxList *l)
{
    if (!l->open) return;
    l->end = MEM32(A_LIST_END);
    MEM32(A_LIST_END) = l->saved;
    l->open = 0;
}
int d2s_fx_list_room(const D2SFxList *l)
{
    uint32_t at = l->open ? MEM32(A_LIST_END) : (l->frame == d2s_live_frames ? l->end : l->base);
    return l->base && at + LIST_OBJ <= l->base + l->size;
}
void d2s_fx_list_run(D2SFxList *l)
{
    if (!l->base || l->open || l->end == l->base) return;
    if (l->frame != d2s_live_frames) { l->end = l->base; return; }
    PUSH32(esp, l->end);
    eax = l->base;
    PUSH32(esp, 0); sub_00180730_gen();
    esp += 4;
    l->end = l->base;
}

/* ── draws ───────────────────────────────────────────────────────────── */
static void ex700(uint32_t id, float a) { d2s_draw_ex(id, 0x700, a); }   /* before the fighters' hair (d2s.c) */
static void additive(uint32_t id, float a)
{
    d2s_set_blend(0x302, 1);
    d2s_draw_ex(id, 0x700, a);
    d2s_set_blend(0x302, 0x303);
}

/* StageFx_DrawPropObject 0x1FCF00 */
void d2s_fx_draw_prop(D2SFx *s, uint32_t id, const D2SFxEntry *e, float a)
{
    if (!e->hidden) {
        if (!e->fading || 1.0f <= a) { d2s_draw_opaque(id); return; }   /* DrawObjectEx 0x700 / DrawOpaqueObject */
    } else if (!e->draw_hidden) return;
    if (s && s->opaque_mode) d2s_draw_alpha(id, a);   /* DrawObjectEx 0x400 */
    else ex700(id, a);
}
/* FUN_00265280: as above, depth writes off while faded (0x1BDB70 / 0x402) */
static void draw_nz(D2SFx *s, uint32_t id, const D2SFxEntry *e)
{
    float a = e->alpha;
    uint32_t obj = d2s_obj_at(id);
    if (!e->hidden) {
        if (!e->fading || 1.0f <= a) { d2s_draw_opaque(id); return; }
    } else if (!e->draw_hidden) return;
    /* DOA2U turns depth writes off around this one draw (0x40300 /
     * 0x402); DOA3's list cannot per draw: drawn as a faded draw */
    (void)s; (void)obj;
    ex700(id, a);
}

static D2SFxEntry s_dummy;
static void list_run(D2SFx *s, uint32_t va, D2SFxEntry *e, int plain)
{
    const uint8_t *p;
    int guard = 0;
    while (va && guard++ < 4096) {
        uint16_t op, id;
        uint32_t fn, arg, idx;
        if (!(p = (const uint8_t *)doa2u_xbe_at(va, 4))) return;
        op = (uint16_t)(p[0] | p[1] << 8);
        id = (uint16_t)(p[2] | p[3] << 8);
        if (op == 9) return;
        switch (op) {
        case 0:
            if (plain) d2s_draw_opaque(id); else d2s_fx_draw_prop(s, id, e, e->alpha);
            break;
        case 1:
            if (plain) { d2s_set_blend(0x302, 1); d2s_draw_opaque(id); d2s_set_blend(0x302, 0x303); }
            else {
                /* DrawPropObject under ONE / ONE-ish blending: DOA3's list keeps the factors */
                if (!e->hidden && (!e->fading || e->alpha >= 1.0f)) additive(id, 1.0f);
                else if (!e->hidden || e->draw_hidden) additive(id, e->alpha);
            }
            break;
        case 2:
            if (plain) d2s_draw_opaque(id); else draw_nz(s, id, e);
            break;
        case 3: ex700(id, plain ? 1.0f : e->alpha); break;
        case 4: additive(id, plain ? 1.0f : e->alpha); break;
        case 5: {
            uint32_t obj = d2s_obj_at(id);
            float a = plain ? 1.0f : e->alpha;
            /* DOA2U: the object once without depth writes, then with; DOA3's
             * list reads the material when it runs, so both draws take the
             * second state: drawn once */
            d2s_fx_render_flags(obj, 2, 0);
            ex700(id, a);
            break;
        }
        case 6: case 7:
            if (!(p = (const uint8_t *)doa2u_xbe_at(va, 12))) return;
            memcpy(&fn, p + 4, 4); memcpy(&arg, p + 8, 4);
            if (s && s->call) {
                if (op == 6) s->call(fn, NULL, arg);
                else if (plain) {
                    memset(&s_dummy, 0, sizeof s_dummy);
                    s_dummy.occ = 0xFFFFu; s_dummy.enabled = 1; s_dummy.alpha = 1.0f;
                    s->call(fn, &s_dummy, arg);
                } else s->call(fn, e, arg);
            }
            va += 12;
            continue;
        case 8:
            if (plain) return;   /* 0x265490 has no op 8 (it would loop) */
            if (!(p = (const uint8_t *)doa2u_xbe_at(va, 16))) return;
            memcpy(&idx, p + 4, 4); memcpy(&fn, p + 8, 4); memcpy(&arg, p + 12, 4);
            if (s && s->call && idx < (uint32_t)s->n) s->call(fn, &s->e[idx], arg);
            va += 16;
            continue;
        default: break;
        }
        va += 4;
    }
}
void d2s_fx_sfx_list(D2SFx *s, uint32_t xbe_list, D2SFxEntry *e) { if (e) list_run(s, xbe_list, e, 0); }
void d2s_fx_sfx_list_plain(D2SFx *s, uint32_t xbe_list)
{
    D2SMat w = d2s_w;
    list_run(s, xbe_list, NULL, 1);
    d2s_w = w;
}

/* FUN_00266E50 */
void d2s_fx_sfx_draw(D2SFx *s, int pass)
{
    D2SMat w = d2s_w;
    int i;
    if (!s->ok) return;
    d2s_set_blend(0x302, 0x303);
    for (i = 0; i < s->n; i++) {
        int k = (pass == 1 && s->draw_reversed) ? s->order[s->n - 1 - i] : s->order[i];
        D2SFxEntry *e = &s->e[k & 63];
        if (!e->enabled) continue;
        if (pass == 0) { if (e->alpha < 1.0f) list_run(s, e->list, e, 0); }
        else if (pass != 1 || 1.0f <= e->alpha) list_run(s, e->list, e, 0);
        d2s_w = w;
    }
    d2s_set_blend(0x302, 0x303);
    d2s_w = w;
}

/* ── locators: BuildStageObjectMatrices 0x2657C0 ───────────────────────── */
static struct { uint32_t ptr; int owner, ngroups; unsigned slot, epoch; } s_loc[4];   /* 0xE57074 + k * 0x10 */
void d2s_fx_locators_build(uint32_t list, int k)
{
    uint32_t g, rec;
    int n, i, j;
    unsigned slot;
    D2SMat w = d2s_w;
    if (!list || k < 0 || k > 3) return;
    n = (int)MEM32(list);
    if (n < 0 || n > 4096) return;
    if (MEM32(list + 4) == 0) {
        g = list + 0x10;
        rec = ((uint32_t)n * 12u + 0xFu & ~0xFu) + g;
        MEM32(list + 4) = 1;
        MEM32(list + 0xC) = g;
        for (i = 0; i < n; i++, g += 12) {
            MEM32(g) = rec;
            for (j = 0; j < (int)MEM32(g + 4); j++, rec += 0x40) {
                float v[9];
                if (MEM32(g + 8) != 0) continue;
                memcpy(v, (const void *)XBOX_PTR(rec), sizeof v);
                memset(d2s_w.m, 0, sizeof d2s_w.m);
                d2s_w.m[0] = d2s_w.m[5] = d2s_w.m[10] = d2s_w.m[15] = 1.0f;
                d2s_w_translate(v[0], v[1], v[2]);
                d2s_w_rot_z((uint32_t)(int32_t)(v[5] * 182.04445f));
                d2s_w_rot_y((uint32_t)(int32_t)(v[4] * 182.04445f));
                d2s_w_rot_x((uint32_t)(int32_t)(v[3] * 182.04445f));
                d2s_w_scale3(v[6], v[7], v[8]);
                memcpy((void *)XBOX_PTR(rec), d2s_w.m, 64);
            }
        }
    }
    slot = MEM8(0xC59865u) & 1u;
    s_loc[k].ptr = MEM32(list + 0xC);
    s_loc[k].owner = d2s_current();
    s_loc[k].ngroups = n;
    s_loc[k].slot = slot;
    s_loc[k].epoch = d2s_slot_epoch(slot);
    d2s_w = w;
}
static int loc_valid(int group, int k)
{
    int idx = k & 3;
    unsigned slot = MEM8(0xC59865u) & 1u;
    return s_loc[idx].ptr != 0 && s_loc[idx].owner == d2s_current() &&
           s_loc[idx].slot == slot && s_loc[idx].epoch == d2s_slot_epoch(slot) &&
           group >= 0 && group < s_loc[idx].ngroups;
}
int d2s_fx_locator_count(int group, int k)
{
    return loc_valid(group, k) ? (int)MEM32(s_loc[k & 3].ptr + (uint32_t)group * 12u + 4u) : 0;
}
uint32_t d2s_fx_locator(int group, int i, int k)
{
    int n;
    if (!loc_valid(group, k)) return 0;
    n = (int)MEM32(s_loc[k & 3].ptr + (uint32_t)group * 12u + 4u);
    if (i < 0 || i >= n) return 0;
    return (uint32_t)i * 0x40u + MEM32(s_loc[k & 3].ptr + (uint32_t)group * 12u);
}
uint32_t d2s_fx_locator_rot(int group, int i, int k) { uint32_t r = d2s_fx_locator(group, i, k); return r ? r + 0xC : 0; }
uint32_t d2s_fx_locator_scale(int group, int i, int k) { uint32_t r = d2s_fx_locator(group, i, k); return r ? r + 0x18 : 0; }

/* FUN_00267590 (+ 0x266990, 0x2650F0: the batch is the same draws) */
void d2s_fx_sfx_draw_at_group(D2SFx *s, const D2SFxInstDraw *d)
{
    const D2SFxEntry *e = d->e;
    D2SMat w = d2s_w, base;
    const uint8_t *pr = NULL;
    uint16_t key = e ? e->occ : 0xFFFFu;
    int i, j, n;
    uint32_t grp;
    float a = e ? e->alpha : 1.0f;
    if (e && (!e->enabled || e->alpha <= 0.0f)) return;
    for (i = 0; i < d->npairs; i++) {
        pr = (const uint8_t *)doa2u_xbe_at(d->xbe_pairs + (uint32_t)i * 4u, 4);
        if (!pr) return;
        if ((uint16_t)(pr[0] | pr[1] << 8) == key) break;
    }
    if (i >= d->npairs || !pr) return;
    grp = (uint32_t)(pr[2] | pr[3] << 8);
    n = d2s_fx_locator_count((int)grp, d->k);
    base = d->base ? *d->base : d2s_w;
    for (j = 0; j < n; j++) {
        uint32_t m = d2s_fx_locator((int)grp, j, d->k);
        if (!m) continue;
        d2s_w = base;
        if (d->mode == 0) {
            d2s_w_translate(MEMF(m + 0x30), MEMF(m + 0x34), MEMF(m + 0x38));
            d2s_w_rot_y(d2s_yaw); d2s_w_rot_x(d2s_pitch);
        } else if (d->mode == 1) {
            d2s_w_translate(MEMF(m + 0x30), MEMF(m + 0x34), MEMF(m + 0x38));
        } else {
            D2SMat r, o;
            int x, y, z;
            d2s_m_copy_from_guest(&r, m);
            for (x = 0; x < 4; x++)
                for (y = 0; y < 4; y++) {
                    float t = 0.0f;
                    for (z = 0; z < 4; z++) t += r.m[x * 4 + z] * d2s_w.m[z * 4 + y];
                    o.m[x * 4 + y] = t;
                }
            d2s_w = o;
        }
        if (!(d->inst_a || d->inst_b) || n <= 1) {
            if (e) d2s_fx_draw_prop(s, d->obj, e, a);
            else d2s_draw_opaque(d->obj);
        } else ex700(d->obj, a);   /* 0x2650F0: the batch, opaque at alpha 1, else blended */
    }
    d2s_w = w;
}

/* ── animation tracks ─────────────────────────────────────────────────── */
void d2s_fx_tracks_layout(uint32_t xbe_table, D2SFxTrack *t, int nt)
{
    int i, c;
    for (i = 0; i < nt; i++) {
        uint32_t slots = doa2u_xbe_u32(xbe_table + (uint32_t)i * 0x28u);
        for (c = 0; c < 6; c++) t[i].has[c] = slots && doa2u_xbe_u32(slots + (uint32_t)c * 4u) != 0;
    }
}
/* FUN_00264BC0 */
void d2s_fx_tracks_load(uint32_t src, D2SFxTrack *t, int nt)
{
    int total = (int)MEM32(src), done = 0, i = 0, c = 0;
    uint32_t p = src + 4;
    while (done < total && i < nt) {
        if (t[i].has[c]) {
            t[i].ch[c].n = (int32_t)MEM32(p);
            t[i].ch[c].vals = p + 4;
            p += 4u + 4u * MEM32(p);
            done++;
        }
        if (++c > 5) { c = 0; i++; }
    }
}
static float chan(const D2SFxTrackChan *ch, int has, float f)
{
    int i;
    if (!has || !ch->vals) return 0.0f;
    i = (int)f;
    if (ch->n - 1 < i) i = ch->n - 1;
    else if (i < 0) i = 0;
    return MEMF(ch->vals + (uint32_t)i * 4u);
}
/* FUN_00265C10 */
void d2s_fx_track_apply(const D2SFxTrack *t)
{
    d2s_w_translate(chan(&t->ch[0], t->has[0], t->frame[0]), chan(&t->ch[1], t->has[1], t->frame[1]),
                    chan(&t->ch[2], t->has[2], t->frame[2]));
    if (t->has[5]) d2s_w_rot_z((uint32_t)(int32_t)(chan(&t->ch[5], 1, t->frame[5]) * 182.04445f));
    if (t->has[4]) d2s_w_rot_y((uint32_t)(int32_t)(chan(&t->ch[4], 1, t->frame[4]) * 182.04445f));
    if (t->has[3]) d2s_w_rot_x((uint32_t)(int32_t)(chan(&t->ch[3], 1, t->frame[3]) * 182.04445f));
}
void d2s_fx_track_pos(const D2SFxTrack *t, float *o)   /* FUN_00265DA0 */
{
    o[0] = chan(&t->ch[0], t->has[0], t->frame[0]);
    o[1] = chan(&t->ch[1], t->has[1], t->frame[1]);
    o[2] = chan(&t->ch[2], t->has[2], t->frame[2]);
}
void d2s_fx_track_advance(D2SFxTrack *t, float df) { int c; for (c = 0; c < 6; c++) t->frame[c] += df; }
void d2s_fx_track_set(D2SFxTrack *t, float f) { int c; for (c = 0; c < 6; c++) t->frame[c] = f; }

/* ── stage SEs ────────────────────────────────────────────────────────── */
/* FUN_00266850: DOA2U moves the record's emitter to the fighter's bone 0
 * (fighters 0 / 1) and triggers it; another fighter value triggers it
 * where it is, which d2s_se_trigger cannot (it needs a position). */
void d2s_fx_se_at_fighter(uint32_t rec, int f)
{
    float p[4] = { 0.0f, 0.0f, 0.0f, 0.0f };
    if (f < 0 || f > 1) return;
    d2s_bone_pos(f, 0, p);
    d2s_se_trigger(rec, p);
}
void d2s_fx_se_at(uint32_t rec, const float *pos)   /* FUN_002668A0 */
{
    float p[4] = { pos[0], pos[1], pos[2], 0.0f };
    d2s_se_trigger(rec, p);
}
int d2s_fx_menu_backdrop(void) { return 0; }
