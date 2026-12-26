/* DOA2 Ultimate's baked-motion player for stage actors (DOA2.xbe
 * 0xE1820-0xE3370: start 0xE1820, blend 0xE18C0, queue 0xE1970, step
 * 0xE19B0, draws 0xE28B0 / 0xE1E60, 0xE2F60 / 0xE3170 / 0xE2600, herds
 * 0xE2120 / 0xE1B50, 0xE2AC0 / 0xE2D00 / 0xE2360; matrix blend 0x285B40).
 * See d2s_fx.h. Users: Safari's animals (Safari_CreateActors 0x24B180,
 * Safari_ProcessActors 0x24D920), Suspension Bridge's animals (0x221D30),
 * the stage props of Aquarium. Only stage code calls it (DOA2U's fighters
 * have their own decoder); DOA3 has no copy (no 0x7C-byte player with
 * +0x6C = -1 / +0x70 / +0x74 = 0 in its gen; DOA3's 0xE1820 is inside its
 * leaf spawner 0xE16A0).
 *
 * A motion (guest): +0 frame count, +4 -, +8 the frames, each (bones + 1)
 * float3: the root's translation, then per part its rotation {x, y, z}
 * (radians; applied z, y, x). A part's translation is the actor's offset
 * table's (float4 a part); its children are the children table's list
 * (guest pointers to -1-ended int lists, [0] the root's). While a blend
 * runs (+0x74 counting down from +0x70) a part is the matrix blend of the
 * old frame and the new motion's frame (+0x78 + +0x70 - +0x74), at
 * 1 - +0x74 / +0x70 (0x285B40: the relative rotation's axis and angle,
 * the translation lerped). Part +0x4C gets +0x48 (a 16-bit angle) more Y
 * (the head turning). */
#define RECOMP_GENERATED_CODE
#include "recomp_types.h"
#include <string.h>
#include <math.h>
#include <stdio.h>
#include "../doa2u_stage.h"
#include "d2s_fx.h"

uint32_t xbox_HeapAllocHigh(uint32_t size, uint32_t alignment);

typedef char motion_size_check[sizeof(D2SFxMotion) == 0x7C ? 1 : -1];

/* FUN_000E1820(player, motion, frame, loop {start, end}, loops, bones, children, id) */
void d2s_fx_motion_start(D2SFxMotion *p, uint32_t mot, int32_t frame, const int16_t *loop,
                         int32_t loops, int32_t bones, uint32_t children, int32_t id)
{
    int32_t n, i;
    if (id < 0 || !mot) return;
    n = (int32_t)MEM32(mot);
    p->frames = n;
    if (n < frame) frame = n ? frame % n : 0;
    if (frame < 2) { p->frame = 1; i = 0; }
    else { p->frame = frame; i = frame - 1; }
    p->bones = bones;
    p->cur = mot + (uint32_t)((bones + 1) * i * 3 + 2) * 4u;
    p->mot = mot;
    p->children = children;
    p->loop_start = loop[0];
    p->loop_end = loop[1];
    p->loops = loops;
    p->next_id = -1;
    p->blend_len = 0;
    p->blend = 0;
    p->id = id;
}

/* FUN_000E18C0: the same, blended over `frames` from the frame playing */
void d2s_fx_motion_blend(D2SFxMotion *p, uint32_t mot, int32_t frame, const int16_t *loop,
                         int32_t loops, int32_t bones, uint32_t children, int32_t id, int32_t frames)
{
    int32_t left, n;
    if (id < 0) return;
    left = p->frames - p->frame;
    if (left == 0) { d2s_fx_motion_start(p, mot, frame, loop, loops, bones, children, id); return; }
    p->mot = mot;
    p->next_loop_start = loop[0];
    p->next_loop_end = loop[1];
    p->next_loops = loops;
    p->next_id = id;
    p->blend = p->blend_len = frames < left ? frames : left;
    n = (int32_t)MEM32(mot) - p->blend_len;
    if (n < frame) {
        if (n != 0) { p->next_start = frame % n; return; }
        frame = 0;
    }
    p->next_start = frame;
}

/* FUN_000E1970: the motion to play when this one ends (none queued yet) */
void d2s_fx_motion_queue(D2SFxMotion *p, uint32_t mot, const int16_t *loop, int32_t loops, int32_t id)
{
    if (id < 0) return;
    if (p->next_id < 0 || p->next_id == 0xFF) {
        p->mot = mot;
        p->next_loop_start = loop[0];
        p->next_loop_end = loop[1];
        p->next_loops = loops;
        p->next_id = id;
    }
}

static void take_next(D2SFxMotion *p)
{
    p->loop_start = p->next_loop_start;
    p->loop_end = p->next_loop_end;
    p->loops = p->next_loops;
    p->id = p->next_id;
    p->next_id = -1;
}

/* FUN_000E19B0(players, n): a frame on (back while DOA2U's replay rewinds) */
void d2s_fx_motion_step(D2SFxMotion *p, int n, int rewind)
{
    for (; n > 0; n--, p++) {
        int32_t f;
        if (!p->mot || !p->cur) continue;
        if (!rewind) {
            if (p->blend != 0 && --p->blend == 0) {
                p->frame = p->blend_len + p->next_start;
                p->frames = (int32_t)MEM32(p->mot);
                p->cur = p->mot + (uint32_t)((p->bones + 1) * (p->blend_len + p->next_start - 1) * 3 + 2) * 4u;
                take_next(p);
            }
            f = p->frame + 1;
            if (f == p->loop_end && p->loops != 0) {
                f = p->loop_start;
                p->cur += (uint32_t)((f - p->loop_end) * (p->bones + 1) * 12);
                p->loops--;
            }
            if (p->frames < f) {
                p->frame = 1;
                p->frames = (int32_t)MEM32(p->mot);
                p->cur = p->mot + 8u;
                take_next(p);
            } else {
                p->frame = f;
                p->cur += (uint32_t)(p->bones * 12 + 12);
            }
        } else {
            if (p->blend != 0) {
                if (p->blend == p->blend_len) p->blend_len = p->blend = 0;
                else p->blend++;
            }
            if (p->frame - 1 == 0) {
                int32_t c = (int32_t)MEM32(p->mot);
                p->frame = p->frames = c;
                p->cur = p->mot + (uint32_t)((p->bones + 1) * (c - 1) * 3 + 2) * 4u;
                take_next(p);
            } else {
                p->frame--;
                p->cur -= (uint32_t)(p->bones * 12 + 12);
            }
        }
    }
}

/* ── the pose ───────────────────────────────────────────────────────────
 * DOA2U's float rotations (0x285330 / 0x285450 / 0x285570) on d2s_w */
static void rot_rows(int i, int j, float a)
{
    float s = sinf(a), c = cosf(a);
    int k;
    for (k = 0; k < 4; k++) {
        float ri = d2s_w.m[i * 4 + k], rj = d2s_w.m[j * 4 + k];
        d2s_w.m[i * 4 + k] = c * ri + s * rj;
        d2s_w.m[j * 4 + k] = c * rj - s * ri;
    }
}
static void rot_zyx(uint32_t r, float twist)
{
    rot_rows(0, 1, MEMF(r + 8u));
    rot_rows(2, 0, MEMF(r + 4u) + twist);
    rot_rows(1, 2, MEMF(r));
}
static void mul(float *o, const float *a, const float *b)   /* o = a b */
{
    float r[16];
    int i, k;
    for (i = 0; i < 4; i++)
        for (k = 0; k < 4; k++)
            r[i * 4 + k] = a[i * 4] * b[k] + a[i * 4 + 1] * b[4 + k] + a[i * 4 + 2] * b[8 + k] + a[i * 4 + 3] * b[12 + k];
    memcpy(o, r, sizeof r);
}
/* FUN_00285B40: d2s_w = a turned toward b by t (FUN_002859C0), the
 * translation lerped */
static void blend(const D2SMat *a, const D2SMat *b, float t)
{
    float w[16], ax[3], c, s, l, ang, r[16], x, y, z, k;
    memcpy(w, a->m, sizeof w);
    { float q; q = w[1]; w[1] = w[4]; w[4] = q; q = w[2]; w[2] = w[8]; w[8] = q; q = w[6]; w[6] = w[9]; w[9] = q; }
    mul(w, w, b->m);
    ax[0] = w[6] - w[9]; ax[1] = w[8] - w[2]; ax[2] = w[1] - w[4];
    c = ((w[10] + w[5] + w[0]) - 1.0f) * 0.5f;
    l = sqrtf(ax[0] * ax[0] + ax[1] * ax[1] + ax[2] * ax[2]);
    if (l > 0.0f) { ax[0] /= l; ax[1] /= l; ax[2] /= l; }
    ang = atan2f(l * 0.5f, c) * t;
    s = sinf(ang); c = cosf(ang);
    x = ax[0]; y = ax[1]; z = ax[2]; k = 1.0f - c;
    memset(r, 0, sizeof r);
    r[0] = x * k * x + c;     r[1] = x * k * y + z * s; r[2] = x * k * z - y * s;
    r[4] = y * k * x - z * s; r[5] = y * k * y + c;     r[6] = y * k * z + x * s;
    r[8] = z * k * x + y * s; r[9] = z * k * y - x * s; r[10] = z * k * z + c;
    r[15] = 1.0f;
    mul(d2s_w.m, a->m, r);
    d2s_w.m[12] = (b->m[12] - a->m[12]) * t + a->m[12];
    d2s_w.m[13] = (b->m[13] - a->m[13]) * t + a->m[13];
    d2s_w.m[14] = (b->m[14] - a->m[14]) * t + a->m[14];
}

/* part `part` of p on `parent` (NULL: the root, d2s_w as it is; its
 * translation the frame's); tw: the actor whose +0x48 / +0x4C turn it */
static void pose(const D2SFxMotion *p, const D2SFxMotion *tw, uint32_t offs, int part, const D2SMat *parent)
{
    float twist = 0.0f;
    uint32_t r = (uint32_t)(part * 3 + 3) * 4u;
    D2SMat base, a, b;
    if (!p->cur || !p->mot) return;
    if (parent && tw->twist_part == part) twist = (float)tw->twist * 9.58738e-05f;
    base = parent ? *parent : d2s_w;
    d2s_w = base;
    if (parent) d2s_w_translate(MEMF(offs + (uint32_t)part * 16u), MEMF(offs + (uint32_t)part * 16u + 4u), MEMF(offs + (uint32_t)part * 16u + 8u));
    else d2s_w_translate(MEMF(p->cur), MEMF(p->cur + 4u), MEMF(p->cur + 8u));
    rot_zyx(p->cur + r, twist);
    if (p->blend == 0 || p->blend_len <= 0) return;
    a = d2s_w;
    {
        uint32_t f = p->mot + 8u + (uint32_t)(((p->next_start - p->blend) + p->blend_len) * (p->bones + 1) * 12);
        d2s_w = base;
        if (parent) d2s_w_translate(MEMF(offs + (uint32_t)part * 16u), MEMF(offs + (uint32_t)part * 16u + 4u), MEMF(offs + (uint32_t)part * 16u + 8u));
        else d2s_w_translate(MEMF(f), MEMF(f + 4u), MEMF(f + 8u));
        rot_zyx(f + r, twist);
        b = d2s_w;
    }
    blend(&a, &b, 1.0f - (float)p->blend / (float)p->blend_len);
}

void d2s_fx_motion_part(const D2SFxMotion *p, uint32_t offsets, int part, const D2SMat *parent, D2SMat *out)
{
    D2SMat saved = d2s_w;
    pose(p, p, offsets, part, parent);
    *out = d2s_w;
    d2s_w = saved;
}

/* the actor's place: identity, its position, Y turn (and X, Z) */
static int root_base(const D2SFxMotion *p, const float *sphere, int xz)
{
    memset(&d2s_w, 0, sizeof d2s_w);
    d2s_w.m[0] = d2s_w.m[5] = d2s_w.m[10] = d2s_w.m[15] = 1.0f;
    d2s_w.m[12] = p->pos[0]; d2s_w.m[13] = p->pos[1]; d2s_w.m[14] = p->pos[2];
    if (sphere) {
        float c[3] = { sphere[0] + p->pos[0], sphere[1] + p->pos[1], sphere[2] + p->pos[2] };
        if (!d2s_sphere_visible(c, sphere[3])) return 0;
    }
    d2s_w_rot_y((uint32_t)p->rot_y);
    if (xz) { d2s_w_rot_x((uint32_t)p->rot_x); d2s_w_rot_z((uint32_t)p->rot_z); }
    return 1;
}

typedef struct {
    const D2SFxMotion *tw;      /* the children lists and turn (DOA2U: the first actor's) */
    uint32_t offs;
    const int32_t *objs, *joints;
    D2SFxMotionAlpha fn;        /* 0xE1E60's alpha callback, or */
    float a;                    /* 0xE2600's alpha */
    int mode;                   /* 0 callback (0x700), 1 alpha (0x400), 2 herd (opaque, no joints), 3 herd + joints */
} Draw;

static void (*s_sink)(uint32_t id, float a);
void d2s_fx_motion_sink(void (*fn)(uint32_t obj_id, float a)) { s_sink = fn; }
static void put(const Draw *d, int32_t id, int joint, float a)
{
    if (id < 0) return;
    if (s_sink) { if (a > 0.0f) s_sink((uint32_t)id, a); return; }
    if (d->mode == 1) {
        if (a == 1.0f) d2s_draw_opaque((uint32_t)id);
        else d2s_draw_alpha((uint32_t)id, a);      /* 0x400 / 0x401 */
    } else if (a == 1.0f) d2s_draw_opaque((uint32_t)id);   /* DrawOpaqueObject, 0x288C00(.., 1), 0x287DD0 */
    else d2s_draw_ex((uint32_t)id, 0x700, a);      /* 0x700 / 0x701 */
    (void)joint;
}

static float alpha_of(const Draw *d, int32_t id)
{
    if (d->mode == 0) return d->fn ? d->fn((uint32_t)id) : 1.0f;
    if (d->mode == 1) return d->a;
    return 1.0f;
}

/* 0xE1E60 / 0xE2600 / 0xE1B50 / 0xE2360: part `part` and its children.
 * A joint object is skinned between BlendMatrices {the part, the parent at
 * the part's offset} (0xE1E10, D3DRS_VERTEXBLEND): joint_begin. */
/* 2026-12-24: DOA3's object draw has no vertex blend, and an object is drawn
 * several times a frame (a herd) from lists run later, so each draw gets its
 * own vertices: p * w + p * (B * A^-1) * (1 - w) in the part's space, in the
 * slot's scratch (the drawn memory must be under 64 MB), through its own
 * vertex buffer header (never freed: the device keeps the last one set).
 * The object's stream pointer is changed only while it is drawn: both the
 * immediate draw and the lists copy it. */
#define N_VBH 1024u
static uint32_t s_jr_off, s_jr_size, s_jr_at, s_vbh, s_vbh_at;
static unsigned s_jr_frame = ~0u;
static int s_jr_owner = -1;
void d2s_fx_motion_joint_room(uint32_t off, uint32_t size)
{
    s_jr_off = off; s_jr_size = size; s_jr_owner = d2s_current(); s_jr_at = 0; s_jr_frame = d2s_live_frames;
}
static uint32_t joint_begin(uint32_t o, const D2SMat *a, const D2SMat *b)
{
    uint32_t nv, vb, src, bytes, at, h, i;
    float r[3][3], t[3], d[3];
    int j, k;
    if (!o || MEM32(o + 0x28u) != DOA2U_OBJ_WEIGHTS || !s_jr_size || s_jr_owner != d2s_current()) return 0;
    if (s_jr_frame != d2s_live_frames) { s_jr_at = 0; s_jr_frame = d2s_live_frames; }
    nv = MEM32(o + 0x10u); vb = MEM32(o + 0x14u);
    if (!nv || !vb || nv > 0x1000u) return 0;
    bytes = (nv * 0x20u + 0x7Fu) & ~0x7Fu;
    if (bytes > s_jr_size) return 0;
    if (s_jr_at + bytes > s_jr_size) s_jr_at = 0;
    at = d2s_slot_scratch(s_jr_off, s_jr_size);
    if (!s_vbh) {
        s_vbh = xbox_HeapAllocHigh(N_VBH * 16u, 16);
        for (i = 0; s_vbh && i < N_VBH; i++) {
            MEM32(s_vbh + i * 16u) = MEM32(vb) & ~0x780000u;   /* not the device's own count */
            MEM32(s_vbh + i * 16u + 4u) = MEM32(s_vbh + i * 16u + 8u) = 0;
        }
    }
    if (!at || !s_vbh) return 0;
    at += s_jr_at; s_jr_at += bytes;
    h = s_vbh + (s_vbh_at++ % N_VBH) * 16u;
    MEM32(h + 4u) = at;
    /* B in A's space (both rigid; row vectors) */
    for (k = 0; k < 3; k++) d[k] = b->m[12 + k] - a->m[12 + k];
    for (j = 0; j < 3; j++) {
        t[j] = d[0] * a->m[j * 4] + d[1] * a->m[j * 4 + 1] + d[2] * a->m[j * 4 + 2];
        for (k = 0; k < 3; k++) r[j][k] = b->m[j * 4] * a->m[k * 4] + b->m[j * 4 + 1] * a->m[k * 4 + 1] + b->m[j * 4 + 2] * a->m[k * 4 + 2];
    }
    src = MEM32(vb + 4u) & 0x03FFFFFFu;
    for (i = 0; i < nv; i++) {
        const float *p = (const float *)XBOX_PTR(src + i * 0x20u);
        float *q = (float *)XBOX_PTR(at + i * 0x20u), w = MEMF(src + nv * 0x20u + i * 4u), v = 1.0f - w;
        for (k = 0; k < 3; k++) {
            q[k] = p[k] * w + (p[0] * r[0][k] + p[1] * r[1][k] + p[2] * r[2][k] + t[k]) * v;
            q[3 + k] = p[3 + k] * w + (p[3] * r[0][k] + p[4] * r[1][k] + p[5] * r[2][k]) * v;
        }
        q[6] = p[6]; q[7] = p[7];
    }
    MEM32(o + 0x14u) = h;
    return vb;
}
static void joint_end(uint32_t o, uint32_t vb) { if (vb) MEM32(o + 0x14u) = vb; }
static void draw_part(const Draw *d, const D2SFxMotion *p, int part, const D2SMat *parent, int depth)
{
    D2SMat m;
    uint32_t list;
    if (depth >= 32 || part < 0 || part >= p->bones) return;
    pose(p, d->tw, d->offs, part, parent);
    m = d2s_w;
    put(d, d->objs[part], 0, alpha_of(d, d->objs[part]));
    if (d->joints && d->joints[part] >= 0 && d->mode != 2) {
        uint32_t o = d2s_obj_at((uint32_t)d->joints[part]), vb;
        D2SMat b;
        d2s_w = *parent;
        d2s_w_translate(MEMF(d->offs + (uint32_t)part * 16u), MEMF(d->offs + (uint32_t)part * 16u + 4u), MEMF(d->offs + (uint32_t)part * 16u + 8u));
        b = d2s_w;
        vb = joint_begin(o, &m, &b);
        d2s_w = m;
        put(d, d->joints[part], 1, alpha_of(d, d->joints[part]));
        joint_end(o, vb);
        d2s_w = m;
    }
    list = d->tw->children ? MEM32(d->tw->children + (uint32_t)part * 4u) : 0u;
    if (list) {
        int32_t c;
        int guard = 0;
        for (; guard < 64 && (c = (int32_t)MEM32(list)) != -1; list += 4u, guard++) draw_part(d, p, c, &m, depth + 1);
    }
}

static void draw_root(const Draw *d, const D2SFxMotion *p)
{
    D2SMat m;
    uint32_t list;
    if (!p->mot || !p->cur || p->bones <= 0) return;
    pose(p, d->tw, d->offs, 0, NULL);
    m = d2s_w;
    put(d, d->objs[0], 0, alpha_of(d, d->objs[0]));
    list = d->tw->children ? MEM32(d->tw->children) : 0u;
    if (list) {
        int32_t c;
        int guard = 0;
        for (; guard < 64 && (c = (int32_t)MEM32(list)) != -1; list += 4u, guard++) draw_part(d, p, c, &m, 1);
    }
}

/* FUN_000E28B0: alpha per object from fn (1: opaque) */
void d2s_fx_motion_draw_cb(const D2SFxMotion *p, uint32_t offsets, const int32_t *objs, const int32_t *joints,
                           const float *sphere, D2SFxMotionAlpha fn)
{
    D2SMat saved = d2s_w;
    Draw d = { p, offsets, objs, joints, fn, 1.0f, 0 };
    if (root_base(p, sphere, 0)) draw_root(&d, p);
    d2s_w = saved;
}

/* FUN_000E2F60 (xz 0) / FUN_000E3170 (xz 1: the X and Z turns too) */
void d2s_fx_motion_draw(const D2SFxMotion *p, uint32_t offsets, const int32_t *objs, const int32_t *joints,
                        const float *sphere, float alpha, int xz)
{
    D2SMat saved = d2s_w;
    Draw d = { p, offsets, objs, joints, NULL, alpha, 1 };
    if (root_base(p, sphere, xz)) draw_root(&d, p);
    d2s_w = saved;
}

/* FUN_000E2120 (joints NULL) / FUN_000E2AC0 (xz 0) / FUN_000E2D00 (xz 1):
 * actors sharing one skeleton and objects, opaque (DOA2U instances them,
 * 0x287DD0; the children lists and the head turn are the first actor's) */
void d2s_fx_motion_draw_herd(D2SFxMotion *const *ps, int n, uint32_t offsets, const int32_t *objs,
                             const int32_t *joints, const float *sphere, int xz)
{
    D2SMat saved = d2s_w;
    Draw d = { n > 0 ? ps[0] : NULL, offsets, objs, joints, NULL, 1.0f, joints ? 3 : 2 };
    int i;
    for (i = 0; i < n; i++)
        if (root_base(ps[i], sphere, joints ? xz : 0)) draw_root(&d, ps[i]);
    d2s_w = saved;
}
