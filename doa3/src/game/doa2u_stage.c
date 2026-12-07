/* DOA2 Ultimate's Yozakura stage served from memory (rollback.480). See
 * doa2u_stage.h. The formats are written up in docs/YOZAKURA_PORT.md. */
#include "doa2u_stage.h"
#include "doa2u_xbe.h"
#include <windows.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

/* kernel.h (kept out: this file is host-only) */
typedef const unsigned char *(*xbox_vfile_provider)(const char *xbox_path, uint32_t *size);
void xbox_vfile_set_provider(xbox_vfile_provider fn);
const wchar_t *xbox_path_doa2u_dir(void);   /* kernel_path.c: HDD\D_2U */

static uint32_t rd32(const uint8_t *p) { return (uint32_t)p[0] | (uint32_t)p[1] << 8 | (uint32_t)p[2] << 16 | (uint32_t)p[3] << 24; }

/* Yozakura's grounds, from the player's DOA2.xbe: its ground setup
 * (0x140FA0, no arguments, 0x170 bytes up to its RET) only stores
 * constants, as `movss xmm, [constant]` / `movss [field], xmm` and
 * `mov dword [field], imm32`, so those three forms are replayed over its
 * bytes. The fields: the main ground's block 0xE0D690 and the raised one's
 * (the bridge) 0xE0D668, both {cell, height scale, ref y, min x, min z,
 * max x, max z, count x, count z}, and the wall counts 0xE0D65C / 0xE0D6FC. */
#define X_GROUND_SETUP     0x140FA0u
#define X_GROUND_SETUP_LEN 0x170u
static const uint32_t k_ground_block[2] = { 0xE0D690u, 0xE0D668u };
static const uint32_t k_ground_walls[2] = { 0xE0D65Cu, 0xE0D6FCu };
static D2SGround s_ground[2];
static int s_ground_ok = -1;
const D2SGround *doa2u_stage_ground(void)
{
    const uint8_t *b;
    uint32_t xmm[8] = { 0 }, st_at[48], st_v[48], i, k, f;
    int n = 0;
    if (s_ground_ok >= 0) return s_ground_ok ? s_ground : NULL;
    s_ground_ok = 0;
    b = (const uint8_t *)doa2u_xbe_at(X_GROUND_SETUP, X_GROUND_SETUP_LEN);
    if (!b) return NULL;
    for (i = 0; i + 8 <= X_GROUND_SETUP_LEN && n < 48; ) {
        if (b[i] == 0xF3 && b[i + 1] == 0x0F && (b[i + 2] == 0x10 || b[i + 2] == 0x11) && (b[i + 3] & 0xC7) == 0x05) {
            uint32_t r = (b[i + 3] >> 3) & 7, a = rd32(b + i + 4);
            if (b[i + 2] == 0x10) xmm[r] = doa2u_xbe_u32(a);
            else { st_at[n] = a; st_v[n] = xmm[r]; n++; }
            i += 8;
        } else if (b[i] == 0xC7 && b[i + 1] == 0x05 && i + 10 <= X_GROUND_SETUP_LEN) {
            st_at[n] = rd32(b + i + 2); st_v[n] = rd32(b + i + 6); n++;
            i += 10;
        } else i++;
    }
    for (k = 0; k < 2; k++) {
        uint32_t v[9], have = 0, walls = 0, wf = 0;
        for (f = 0; f < 9; f++)
            for (i = 0; i < (uint32_t)n; i++) if (st_at[i] == k_ground_block[k] + f * 4u) { v[f] = st_v[i]; have |= 1u << f; }
        for (i = 0; i < (uint32_t)n; i++) if (st_at[i] == k_ground_walls[k]) { walls = st_v[i]; wf = 1; }
        if (have != 0x1FFu || !wf) return NULL;
        memcpy(&s_ground[k].cell, &v[0], 4);
        memcpy(&s_ground[k].ref_y, &v[2], 4);
        memcpy(&s_ground[k].min_x, &v[3], 4);
        memcpy(&s_ground[k].min_z, &v[4], 4);
        memcpy(&s_ground[k].max_x, &v[5], 4);
        memcpy(&s_ground[k].max_z, &v[6], 4);
        s_ground[k].count_x = v[7];
        s_ground[k].count_z = v[8];
        s_ground[k].walls = walls;
        if (!(s_ground[k].cell > 0.0f) || !(s_ground[k].min_x < s_ground[k].max_x) || !(s_ground[k].min_z < s_ground[k].max_z) ||
            !s_ground[k].count_x || s_ground[k].count_x > 4096 || !s_ground[k].count_z || s_ground[k].count_z > 4096 ||
            walls > 4096)
            return NULL;
    }
    s_ground_ok = 1;
    return s_ground;
}
static void wr32(uint8_t *p, uint32_t v) { p[0] = (uint8_t)v; p[1] = (uint8_t)(v >> 8); p[2] = (uint8_t)(v >> 16); p[3] = (uint8_t)(v >> 24); }

/* ── growable output ────────────────────────────────────────────────────── */
typedef struct { uint8_t *p; size_t n, cap; int bad; } Out;
static void o_res(Out *o, size_t need)
{
    size_t cap;
    uint8_t *q;
    if (o->bad || need <= o->cap) return;
    cap = o->cap ? o->cap : 1u << 16;
    while (cap < need) cap *= 2;
    q = (uint8_t *)realloc(o->p, cap);
    if (!q) { o->bad = 1; return; }
    o->p = q; o->cap = cap;
}
static void o_put(Out *o, const void *d, size_t n) { o_res(o, o->n + n); if (o->bad) return; if (n) memcpy(o->p + o->n, d, n); o->n += n; }
static void o_u32(Out *o, uint32_t v) { uint8_t b[4]; wr32(b, v); o_put(o, b, 4); }
static void o_u16(Out *o, unsigned v) { uint8_t b[2] = { (uint8_t)v, (uint8_t)(v >> 8) }; o_put(o, b, 2); }
static void o_pad(Out *o, size_t a, int fill) { while (!o->bad && o->n % a) { uint8_t b = (uint8_t)fill; o_put(o, &b, 1); } }

#define FAIL(...) do { _snprintf_s(err, errlen, _TRUNCATE, __VA_ARGS__); goto fail; } while (0)
#define NEED(o, k) do { if ((size_t)(o) > n || (size_t)(k) > n - (size_t)(o)) FAIL("truncated at 0x%zX", (size_t)(o)); } while (0)

/* doa2u_convert.c's strips_for: DOA3 draws a strip record's range with a u16
 * byte count, so a long strip is cut where DOAU's own stitching restarts. */
static int strips_for(uint32_t start, uint32_t count, uint32_t stride, uint32_t out[][3], int max)
{
    uint32_t lim = 0xFFFF / stride - 2, s, rest;
    int k = 0;
    if (count <= lim) { out[0][0] = stride * (count + 2); out[0][1] = start; out[0][2] = count; return 1; }
    out[k][0] = stride * (lim + 2); out[k][1] = start; out[k][2] = lim; k++;
    rest = count - lim - 4; s = start + lim + 2;
    while (rest > lim) {
        if (k >= max - 1) return -1;
        out[k][0] = stride * (lim + 2); out[k][1] = s; out[k][2] = lim; k++;
        s += lim + 4; rest -= lim + 4;
    }
    if ((int32_t)rest <= 0) return -1;
    out[k][0] = stride * (rest + 2); out[k][1] = s; out[k][2] = rest; k++;
    return k;
}

/* ── stgNC.xpr ──────────────────────────────────────────────────────────────
 * DOAU object (DOA2.xbe XPRMaterial and the costume converter's reader):
 *   +0x10 sphere, +0x20 + 16k stream k {nv, vb (file offset), ni, ib},
 *   +0xA0 materials until a zero word: {id (bit 0 alpha), size in bytes,
 *   alpha, cull type, sphere, D3DMATERIAL8 (68 bytes), texture count,
 *   specularity (bit 0 lit, bit 1 specular), colour, textures (16 bytes
 *   each), ..., last 16 bytes: u16 stride, u16 stream, start, count, flags
 *   (0 = culled)}.
 * DOA3 object (FUN_00087100, FUN_0017DD20 and the stages on the disc):
 *   +0x10 + 16k stream k, +0x50 sphere, +0x60 materials {0x80000000, size
 *   in dwords, alpha, cull, sphere, mode, D3DMATERIAL8, texture count,
 *   textures, strip count, stream (FUN_0017DD20 puts it in the draw
 *   command: 2 for mode 2), strips {u16 bytes, u16 0, start, count,
 *   0x900 when culled}}, then 0, 0x12345678 and the index buffers.
 * Vertex formats: DOAU stream 0 (stride 0x20, normals) is DOA3's stream 0;
 * DOAU stream 1 (stride 0x18, vertex colours) is DOA3's stream 2, which
 * DOA3 draws with mode 2. Stream-0 materials take mode 0 unlit, 4 lit,
 * 6 lit + specular (every stage on the DOA3 disc pairs them this way). */
static const int k_stream_map[4] = { 0, 2, -1, -1 };

int doa2u_stage_convert_xpr(const uint8_t *d, size_t n, uint8_t **out, size_t *out_n, char *err, size_t errlen)
{
    Out o = { 0 };
    uint32_t dbo, mdlsz, nobj, ntex, res, res_end, i, new_dbo, *obj_at = NULL;
    size_t q;
    if (n < 0x30 || memcmp(d, "XPR0", 4) || memcmp(d + 0x14, "MDL\0", 4)) FAIL("not a DOA2U stage xpr");
    dbo = rd32(d + 8); mdlsz = rd32(d + 0x10); nobj = rd32(d + 0x18); ntex = rd32(d + 0x1C);
    res = 0x14 + mdlsz;
    if (dbo > n || res > dbo || nobj == 0 || nobj > 640) FAIL("xpr header (dbo 0x%X, %u objects)", dbo, nobj);
    /* the resource table: vertex buffers (12 bytes) and textures (20), as they are */
    for (q = res;;) {
        uint32_t cid;
        NEED(q, 4);
        cid = rd32(d + q);
        if (cid == 0xFFFFFFFFu) { q += 4; break; }
        if (cid == 0x00800001u) q += 12;
        else if ((cid & 0x70000u) == 0x40000u) q += 20;
        else FAIL("resource %08X at 0x%zX", cid, q);
    }
    res_end = (uint32_t)q;
    obj_at = (uint32_t *)calloc(nobj, 4);
    if (!obj_at) FAIL("out of memory");
    o_res(&o, n + (1u << 20));
    o_put(&o, d, 0x28);   /* XPR0 header + MDL header, fixed up below */
    for (i = 0; i < nobj; i++) o_u32(&o, 0);
    o_u32(&o, 0);
    for (i = 0; i < nobj; i++) {
        uint32_t ob = rd32(d + 0x28 + 4 * i), m, k, hdr_at, mats_end;
        uint32_t ib_field[4] = { 0 };
        NEED(ob, 0xA0);
        if (memcmp(d + ob, "OBJ\0", 4)) FAIL("object %u is not OBJ", i);
        o_pad(&o, 4, 0);
        hdr_at = (uint32_t)o.n;
        obj_at[i] = hdr_at;
        {   uint8_t h[0x60];
            memset(h, 0, sizeof h);
            memcpy(h, "OBJ\0", 4);
            wr32(h + 4, 1);   /* stage object (DOA3's stages; rewritten when registered) */
            for (k = 0; k < 4; k++) {
                const uint8_t *s = d + ob + 0x20 + 16 * k;
                int t = k_stream_map[k];
                if (!rd32(s)) continue;
                if (t < 0) FAIL("object %u uses DOAU stream %u", i, k);
                wr32(h + 0x10 + 16 * t, rd32(s));                          /* vertices */
                wr32(h + 0x14 + 16 * t, rd32(s + 4) - dbo);                /* rebased below */
                wr32(h + 0x18 + 16 * t, rd32(s + 8));                      /* indices */
            }
            memcpy(h + 0x50, d + ob + 0x10, 16);
            o_put(&o, h, sizeof h);
        }
        for (m = ob + 0xA0;;) {
            uint32_t sz, tc, t, stride, slot, start, count, fl, alpha, cull, mode, st[64][3], rec_at;
            int ns, s;
            NEED(m, 8);
            if (rd32(d + m) == 0) break;
            sz = rd32(d + m + 4);
            if (sz < 0x80) FAIL("object %u: material size 0x%X", i, sz);
            NEED(m, sz);
            tc = rd32(d + m + 0x64);
            if (tc > 4 || 0x70 + 16 * tc > sz - 0x10) FAIL("object %u: %u texture stages", i, tc);
            stride = rd32(d + m + sz - 0x10) & 0xFFFF; slot = rd32(d + m + sz - 0x10) >> 16;
            start = rd32(d + m + sz - 0x0C); count = rd32(d + m + sz - 0x08); fl = rd32(d + m + sz - 0x04);
            if (slot > 1 || !rd32(d + ob + 0x20 + 16 * slot)) FAIL("object %u: material on stream %u", i, slot);
            if (!stride) stride = slot ? 0x18 : 0x20;
            alpha = rd32(d + m) & 1;
            cull = fl ? 0 : 1;
            if (slot == 1) mode = 2;
            else {
                uint32_t spec = rd32(d + m + 0x68);
                mode = (spec & 1) ? ((spec & 2) ? 6 : 4) : 0;
            }
            ns = count ? strips_for(start, count, stride, st, 64) : 0;
            if (ns < 0) FAIL("object %u: strip split", i);
            rec_at = (uint32_t)o.n;
            o_u32(&o, 0x80000000u); o_u32(&o, 0);
            o_u32(&o, alpha); o_u32(&o, cull);
            o_put(&o, d + m + 0x10, 16);
            o_u32(&o, mode);
            o_put(&o, d + m + 0x20, 68);
            o_u32(&o, tc);
            for (t = 0; t < tc; t++) {
                uint8_t r[16];
                memcpy(r, d + m + 0x70 + 16 * t, 16);
                /* DOA3 marks the texture stages of types 1, 3 and 4 with 1
                 * in their second word, and its combiner stages (0x888)
                 * carry 0x400 in the last, where DOAU has 0 */
                if (rd32(r + 4) == 0 && (rd32(r + 8) == 1 || rd32(r + 8) == 3 || rd32(r + 8) == 4)) wr32(r + 4, 1);
                if (rd32(r) == 0x888 && rd32(r + 12) == 0) wr32(r + 12, 0x400);
                o_put(&o, r, 16);
            }
            o_u32(&o, (uint32_t)ns); o_u32(&o, (uint32_t)k_stream_map[slot]);   /* the stream drawn */
            for (s = 0; s < ns; s++) {
                o_u16(&o, st[s][0]); o_u16(&o, 0);
                o_u32(&o, st[s][1]); o_u32(&o, st[s][2]); o_u32(&o, cull ? 0x900u : 0u);
            }
            if (o.bad) FAIL("out of memory");
            wr32(o.p + rec_at + 4, (uint32_t)(o.n - rec_at) / 4);
            m += sz;
        }
        mats_end = (uint32_t)o.n;
        (void)mats_end;
        o_u32(&o, 0); o_u32(&o, 0x12345678u);
        for (k = 0; k < 4; k++) {   /* index buffers, in DOA3 stream order */
            uint32_t src_k, ni, io;
            for (src_k = 0; src_k < 4 && k_stream_map[src_k] != (int)k; src_k++) {}
            if (src_k == 4 || !rd32(d + ob + 0x20 + 16 * src_k)) continue;
            ni = rd32(d + ob + 0x28 + 16 * src_k); io = rd32(d + ob + 0x2C + 16 * src_k);
            NEED(io, 2 * (size_t)ni);
            ib_field[k] = (uint32_t)o.n;
            o_put(&o, d + io, 2 * (size_t)ni);
            o_pad(&o, 4, 0);
        }
        if (o.bad) FAIL("out of memory");
        for (k = 0; k < 4; k++) if (ib_field[k]) wr32(o.p + hdr_at + 0x1C + 16 * k, ib_field[k]);
    }
    o_pad(&o, 4, 0);
    {   uint32_t res_at = (uint32_t)o.n;
        o_put(&o, d + res, res_end - res);
        o_pad(&o, 0x800, 0);
        new_dbo = (uint32_t)o.n;
        o_put(&o, d + dbo, n - dbo);
        if (o.bad) FAIL("out of memory");
        wr32(o.p + 4, (uint32_t)o.n);
        wr32(o.p + 8, new_dbo);
        wr32(o.p + 0x10, res_at - 0x14);
        wr32(o.p + 0x18, nobj);
        wr32(o.p + 0x1C, ntex);
        wr32(o.p + 0x20, 0);
        for (i = 0; i < nobj; i++) {
            uint32_t k;
            wr32(o.p + 0x28 + 4 * i, obj_at[i]);
            for (k = 0; k < 4; k++) {
                uint8_t *s = o.p + obj_at[i] + 0x10 + 16 * k;
                if (rd32(s)) wr32(s + 4, rd32(s + 4) + new_dbo);
            }
        }
    }
    free(obj_at);
    *out = o.p; *out_n = o.n;
    return 1;
fail:
    free(obj_at);
    free(o.p);
    return 0;
}

/* ── sNC_dat.bin ────────────────────────────────────────────────────────────
 * DOAU: u32 offsets of 6 sections. Section 0 is itself 6 offsets (from its
 * own start): main grid, wall vertices (x, y, z), wall definitions, raised
 * grid, its wall vertices, its wall definitions.
 * DOA3's newer stages (CAV, BEA, WOD) keep the dat in an LNK container:
 * "LNK\0", "0100", section count, 0x10, then the sections' offsets from
 * the file's start; the floor setters (0xDAFF0 ...) take section 0 from
 * +0x10 when the count at +8 is non-zero, stage code section k from
 * +0x10 + 4k. The output is one: 7 sections, 6 being the raised ground.
 * DOA3 (SetupFloorAndWalls 0xDBA40): a ground is 4 offsets {grid, wall
 * vertices (x, z), wall definitions (8 bytes, as DOAU's), end}.
 * Wall types: DOA3's stages use 8, 10, 12, 20 and 0xFE; DOAU's Yozakura 16,
 * 18, 23 and 0xFE (the raised ground 13 and 14). 18 (the fences and the
 * buildings) is taken as DOA3's ordinary wall 10, 23 (the trees and the
 * low walls) as 20; the rest as they are. */
static uint8_t wall_type(uint8_t t)
{
    switch (t) {
    case 18: return 10;
    case 23: return 20;
    default: return t;
    }
}
static int ground_out(Out *o, const uint8_t *d, size_t n, uint32_t base, const uint32_t sub[3], uint32_t end,
                      uint32_t cells, uint32_t walls, char *err, size_t errlen)
{
    size_t at = o->n;
    uint32_t i;
    NEED(base + sub[0], 2 * (size_t)cells);
    if (sub[2] < sub[1]) FAIL("dat: wall vertices");
    NEED(base + sub[1], sub[2] - sub[1]);
    NEED(base + sub[2], 8 * (size_t)walls);
    (void)end;
    o_u32(o, 0x10); o_u32(o, 0); o_u32(o, 0); o_u32(o, 0);
    o_put(o, d + base + sub[0], 2 * (size_t)cells);
    o_pad(o, 4, 0);
    if (o->bad) FAIL("out of memory");
    wr32(o->p + at + 4, (uint32_t)(o->n - at));
    /* the wall vertices run up to the definitions (definitions index them
     * with their first two u16s); DOAU keeps (x, y, z), DOA3 (x, z) */
    for (i = 0; i < (sub[2] - sub[1]) / 12; i++) {
        size_t v = base + sub[1] + 12 * (size_t)i;
        o_put(o, d + v, 4);       /* x */
        o_put(o, d + v + 8, 4);   /* z */
    }
    if (o->bad) FAIL("out of memory");
    wr32(o->p + at + 8, (uint32_t)(o->n - at));
    for (i = 0; i < walls; i++) {
        uint8_t w[8];
        memcpy(w, d + base + sub[2] + 8 * (size_t)i, 8);
        w[6] = wall_type(w[6]);
        o_put(o, w, 8);
    }
    if (o->bad) FAIL("out of memory");
    wr32(o->p + at + 12, (uint32_t)(o->n - at));
    return 1;
fail:
    return 0;
}
int doa2u_stage_convert_dat(const uint8_t *d, size_t n, uint8_t **out, size_t *out_n, char *err, size_t errlen)
{
    Out o = { 0 };
    uint32_t top[7], s0, sub[6], i, at[7];
    const D2SGround *k_d2s_ground = doa2u_stage_ground();
    if (!k_d2s_ground) FAIL("the grounds could not be read from %s", DOA2U_XBE_NAME);
    if (n < 0x30) FAIL("not a DOAU stage dat");
    for (i = 0; i < 6; i++) top[i] = rd32(d + 4 * i);
    top[6] = (uint32_t)n;
    if (top[0] != 0x18) FAIL("dat: %u sections", top[0] / 4);
    for (i = 0; i < 6; i++) if (top[i] > top[i + 1] || top[i + 1] > n) FAIL("dat: section %u", i);
    s0 = top[0];
    for (i = 0; i < 6; i++) sub[i] = rd32(d + s0 + 4 * i);
    if (sub[0] != 0x18) FAIL("dat: ground table");
    /* the grids' sizes follow from DOA2.xbe's counts; check them against the file */
    if (sub[1] - sub[0] < 2u * k_d2s_ground[0].count_x * k_d2s_ground[0].count_z ||
        sub[4] - sub[3] < 2u * k_d2s_ground[1].count_x * k_d2s_ground[1].count_z)
        FAIL("dat: grid sizes");
    o_put(&o, "LNK\0" "0100", 8); o_u32(&o, 7); o_u32(&o, 0x10);
    for (i = 0; i < 7; i++) o_u32(&o, 0);
    o_pad(&o, 16, 0);
    at[0] = (uint32_t)o.n;
    {   uint32_t s[3] = { sub[0], sub[1], sub[2] };
        if (!ground_out(&o, d, n, s0, s, sub[3], k_d2s_ground[0].count_x * k_d2s_ground[0].count_z,
                        k_d2s_ground[0].walls, err, errlen)) goto fail;
    }
    for (i = 1; i < 6; i++) {
        o_pad(&o, 16, 0);
        at[i] = (uint32_t)o.n;
        o_put(&o, d + top[i], top[i + 1] - top[i]);
    }
    o_pad(&o, 16, 0);
    at[6] = (uint32_t)o.n;
    {   uint32_t s[3] = { sub[3], sub[4], sub[5] };
        if (!ground_out(&o, d, n, s0, s, top[1] - s0, k_d2s_ground[1].count_x * k_d2s_ground[1].count_z,
                        k_d2s_ground[1].walls, err, errlen)) goto fail;
    }
    if (o.bad) FAIL("out of memory");
    for (i = 0; i < 7; i++) wr32(o.p + 0x10 + 4 * i, at[i]);
    *out = o.p; *out_n = o.n;
    return 1;
fail:
    free(o.p);
    return 0;
}

/* ── datahdd.afs and the provider ─────────────────────────────────────── */
static int hdd_path(wchar_t *p, size_t cap)
{
    const wchar_t *dir = xbox_path_doa2u_dir();
    if (!dir || !dir[0]) return 0;
    return swprintf_s(p, cap, L"%s\\%S", dir, DOA2U_HDD_NAME) > 0;
}
int doa2u_stage_archive_imported(void)
{
    wchar_t p[MAX_PATH];
    WIN32_FILE_ATTRIBUTE_DATA fa;
    if (!hdd_path(p, MAX_PATH) || !GetFileAttributesExW(p, GetFileExInfoStandard, &fa)) return 0;
    return !(fa.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) && fa.nFileSizeHigh == 0 && fa.nFileSizeLow == DOA2U_HDD_SIZE;
}
int doa2u_stage_imported(void) { return doa2u_stage_archive_imported() && doa2u_xbe_imported(); }
int doa2u_stage_remove(char *err, size_t errlen)
{
    wchar_t p[MAX_PATH];
    DWORD le;
    if (!hdd_path(p, MAX_PATH)) { _snprintf_s(err, errlen, _TRUNCATE, "The game's D_2U folder could not be found."); return 0; }
    if (!DeleteFileW(p)) {
        le = GetLastError();
        if (le != ERROR_FILE_NOT_FOUND && le != ERROR_PATH_NOT_FOUND) {
            _snprintf_s(err, errlen, _TRUNCATE, "The stage could not be removed (%s, error %lu).", DOA2U_HDD_NAME, le);
            return 0;
        }
    }
    return doa2u_xbe_remove(err, errlen);
}

static struct { const char *afs_name, *name; uint32_t off, size; uint8_t *data; uint32_t n; int failed; } s_file[3] = {
    { "stage_NC.xpr", D2S_XPR_NAME }, { "sNC_dat.bin", D2S_DAT_NAME },
    { "spStgsel.xpr", "" },   /* DOA2U's Stage Select sprites: not served, read by doa2u_stage_select_art */
};
static CRITICAL_SECTION s_cs;
static int s_ok = -1;

static int find_entries(void)
{
    wchar_t p[MAX_PATH];
    FILE *f;
    uint32_t hdr[2], *tab = NULL, nt[2], i, k;
    char *names = NULL;
    int found = 0;
    if (!hdd_path(p, MAX_PATH) || _wfopen_s(&f, p, L"rb") || !f) return 0;
    if (fread(hdr, 1, 8, f) != 8 || hdr[0] != 0x00534641u || !hdr[1] || hdr[1] > 100000) goto out;
    tab = (uint32_t *)malloc((size_t)hdr[1] * 8 + 8);
    if (!tab || fread(tab, 1, (size_t)hdr[1] * 8 + 8, f) != (size_t)hdr[1] * 8 + 8) goto out;
    nt[0] = tab[hdr[1] * 2]; nt[1] = tab[hdr[1] * 2 + 1];
    if (!nt[0] && tab[0] >= 8) { _fseeki64(f, tab[0] - 8, SEEK_SET); if (fread(nt, 1, 8, f) != 8) goto out; }
    if (!nt[0] || nt[1] < hdr[1] * 0x30u || nt[1] >= 0x1000000u) goto out;
    names = (char *)malloc(nt[1]);
    if (!names || _fseeki64(f, nt[0], SEEK_SET) || fread(names, 1, nt[1], f) != nt[1]) goto out;
    for (k = 0; k < 3; k++)
        for (i = 0; i < hdr[1]; i++)
            if (!_strnicmp(names + 0x30 * i, s_file[k].afs_name, 32)) {
                s_file[k].off = tab[2 * i]; s_file[k].size = tab[2 * i + 1];
                found += k < 2;
                break;
            }
out:
    free(names); free(tab);
    fclose(f);
    return found == 2;
}
static uint8_t *read_entry(int k)
{
    wchar_t p[MAX_PATH];
    FILE *f;
    uint8_t *b;
    if (!s_file[k].size || s_file[k].size > (64u << 20) || !hdd_path(p, MAX_PATH) || _wfopen_s(&f, p, L"rb") || !f) return NULL;
    b = (uint8_t *)malloc(s_file[k].size);
    if (b && (_fseeki64(f, s_file[k].off, SEEK_SET) || fread(b, 1, s_file[k].size, f) != s_file[k].size)) { free(b); b = NULL; }
    fclose(f);
    return b;
}
static const unsigned char *provide(const char *xbox_path, uint32_t *size)
{
    const char *base = xbox_path, *q;
    int k;
    for (q = xbox_path; *q; q++) if (*q == '\\' || *q == '/' || *q == ':') base = q + 1;
    for (k = 0; k < 2; k++) if (!_stricmp(base, s_file[k].name)) break;
    if (k == 2) return NULL;
    EnterCriticalSection(&s_cs);
    if (!s_file[k].data && !s_file[k].failed) {
        uint8_t *raw = read_entry(k), *cv = NULL;
        size_t cn = 0;
        char err[256] = "could not read it from " DOA2U_HDD_NAME;
        int ok = raw && (k == 0 ? doa2u_stage_convert_xpr(raw, s_file[k].size, &cv, &cn, err, sizeof err)
                                : doa2u_stage_convert_dat(raw, s_file[k].size, &cv, &cn, err, sizeof err));
        free(raw);
        if (ok) { s_file[k].data = cv; s_file[k].n = (uint32_t)cn; }
        else s_file[k].failed = 1;
        fprintf(stderr, "[YOZAKURA] %s: %s%s (%u bytes)\n", s_file[k].name, ok ? "converted" : "conversion failed: ",
                ok ? "" : err, ok ? (unsigned)cn : 0u);
        fflush(stderr);
    }
    LeaveCriticalSection(&s_cs);
    if (!s_file[k].data) return NULL;
    *size = s_file[k].n;
    return s_file[k].data;
}
/* ── Stage Select art (DOA2U's own) ─────────────────────────────────────
 * spStgsel.xpr is DOA2U's Stage Select sprite sheet (DOA2.xbe sprite set 5).
 * All of it is read from the player's DOA2.xbe: its Stage Select table
 * (0x6E22A4, 14 rows of 0x18 bytes: +0xD stage id, +0x10 name sprite,
 * +0x14 preview sprite) has Yozakura's row (STAGE_ID_YOZAKURA 0x30); a
 * sprite id is set << 16 | index, a set (g_apMenuSpriteSets 0x686698) an
 * array of 12-byte sprites {u16 x0, y0, x1, y1, u32 set << 16 | texture}.
 * The textures are P8, 8-bit indices swizzled, each with its own 256-entry
 * palette (B, G, R, A). */
#define X_STAGE_SELECT_ROWS  0x6E22A4u
#define X_STAGE_SELECT_COUNT 14u
#define X_SPRITE_SETS        0x686698u
#define X_STAGE_ID_YOZAKURA  0x30u
typedef struct { unsigned x0, y0, x1, y1, tex; } Sprite;
static int xbe_sprite(uint32_t id, Sprite *s)
{
    const uint8_t *e;
    uint32_t set = doa2u_xbe_u32(X_SPRITE_SETS + (id >> 16) * 4u);
    if (!set || !(e = (const uint8_t *)doa2u_xbe_at(set + (id & 0xFFFFu) * 12u, 12))) return 0;
    s->x0 = e[0] | e[1] << 8; s->y0 = e[2] | e[3] << 8; s->x1 = e[4] | e[5] << 8; s->y1 = e[6] | e[7] << 8;
    s->tex = e[8] | e[9] << 8;
    return s->x1 > s->x0 && s->y1 > s->y0 && s->x1 <= 1024 && s->y1 <= 1024;
}
static unsigned swz(unsigned x, unsigned y, unsigned w, unsigned h)
{
    unsigned r = 0, bit = 0, xb = 1, yb = 1;
    while (xb < w || yb < h) {
        if (xb < w) { if (x & xb) r |= 1u << bit; bit++; xb <<= 1; }
        if (yb < h) { if (y & yb) r |= 1u << bit; bit++; yb <<= 1; }
    }
    return r;
}
/* Texture k of an XPR: its texels and palette, P8 of *w x *h. */
static int xpr_p8(const uint8_t *d, size_t n, unsigned k, unsigned *pw, unsigned *ph, const uint8_t **px, const uint8_t **pal)
{
    uint32_t dbo, q = 12, t = 0;
    if (n < 16 || memcmp(d, "XPR0", 4)) return 0;
    dbo = rd32(d + 8);
    while (q + 12 <= dbo) {
        uint32_t c = rd32(d + q);
        if (c == 0xFFFFFFFFu) return 0;
        if ((c & 0x70000u) == 0x40000u) {
            uint32_t fmt, off;
            if (q + 20 > dbo) return 0;
            off = rd32(d + q + 4); fmt = rd32(d + q + 12);
            if (t == k) {
                uint32_t pq = q + 20, poff, w = 1u << ((fmt >> 20) & 15), h = 1u << ((fmt >> 24) & 15);
                if (((fmt >> 8) & 0xFF) != 0x0B) return 0;
                *pw = w; *ph = h;
                if (pq + 12 > dbo || (rd32(d + pq) & 0x70000u) != 0x30000u) return 0;
                poff = rd32(d + pq + 4);
                if ((size_t)dbo + off + (size_t)w * h > n || (size_t)dbo + poff + 1024 > n) return 0;
                *px = d + dbo + off; *pal = d + dbo + poff;
                return 1;
            }
            t++; q += 20;
        } else if ((c & 0x70000u) == 0x30000u) q += 12;
        else return 0;
    }
    return 0;
}
int doa2u_stage_select_art(uint8_t name_a8[D2S_NAME_W * D2S_NAME_H], uint8_t preview_bgra[D2S_PREV_W * D2S_PREV_H * 4])
{
    const uint8_t *px, *pal;
    uint8_t *x;
    unsigned u, v, w, h, r;
    Sprite nm = { 0 }, pv = { 0 };
    int ok = 0;
    if (doa2u_stage_init() != 1 || !s_file[2].size) return 0;
    for (r = 0; r < X_STAGE_SELECT_COUNT; r++) {
        const uint8_t *row = (const uint8_t *)doa2u_xbe_at(X_STAGE_SELECT_ROWS + r * 0x18u, 0x18);
        if (row && row[0xD] == X_STAGE_ID_YOZAKURA) {
            if (!xbe_sprite(rd32(row + 0x10), &nm) || !xbe_sprite(rd32(row + 0x14), &pv)) r = X_STAGE_SELECT_COUNT;
            break;
        }
    }
    if (r == X_STAGE_SELECT_COUNT || !(x = read_entry(2))) return 0;
    memset(name_a8, 0, D2S_NAME_W * D2S_NAME_H);
    memset(preview_bgra, 0, D2S_PREV_W * D2S_PREV_H * 4);
    /* the name ("THE YOZAKURA"): DOA3's names have no "THE", so the last
     * word only (after the widest run of empty columns), right-aligned where
     * DOA3's names end (x 147 of 149) and at most 14 rows as theirs */
    if (xpr_p8(x, s_file[2].size, nm.tex, &w, &h, &px, &pal) && nm.x1 <= w && nm.y1 <= h) {
        unsigned start = nm.x0, gap = 0, run = 0, seen = 0, rows = nm.y1 - nm.y0 < 14 ? nm.y1 - nm.y0 : 14;
        for (u = nm.x0; u < nm.x1; u++) {
            int empty = 1;
            for (v = nm.y0; v < nm.y1 && empty; v++) if (pal[px[swz(u, v, w, h)] * 4 + 3]) empty = 0;
            if (empty) { run++; continue; }
            if (seen && run > gap) { gap = run; start = u; }
            seen = 1; run = 0;
        }
        for (v = 0; v < rows; v++)
            for (u = start; u < nm.x1; u++) {
                unsigned du = u + 148u - nm.x1;
                if (du < D2S_NAME_W) name_a8[v * D2S_NAME_W + du] = pal[px[swz(u, nm.y0 + v, w, h)] * 4 + 3];
            }
        ok |= 1;
    }
    /* the preview, at most 128 x 64 */
    if (xpr_p8(x, s_file[2].size, pv.tex, &w, &h, &px, &pal) && pv.x1 <= w && pv.y1 <= h) {
        for (v = 0; v < pv.y1 - pv.y0 && v < D2S_PREV_H; v++)
            for (u = 0; u < pv.x1 - pv.x0 && u < D2S_PREV_W; u++)
                memcpy(preview_bgra + (v * D2S_PREV_W + u) * 4, pal + px[swz(pv.x0 + u, pv.y0 + v, w, h)] * 4, 4);
        ok |= 2;
    }
    free(x);
    fprintf(stderr, "[YOZAKURA] stage select art from spStgsel.xpr: %s%s\n", ok & 1 ? "name " : "", ok & 2 ? "preview" : "");
    fflush(stderr);
    return ok == 3;
}

int doa2u_stage_init(void)
{
    if (s_ok >= 0) return s_ok;
    s_ok = 0;
    if (!doa2u_stage_imported()) return 0;
    if (!doa2u_xbe_load() || !doa2u_stage_ground()) {
        fprintf(stderr, "[YOZAKURA] %s cannot be read: the stage is off\n", DOA2U_XBE_NAME);
        fflush(stderr);
        return 0;
    }
    if (!find_entries()) {
        fprintf(stderr, "[YOZAKURA] %s: stage_NC.xpr / sNC_dat.bin not found\n", DOA2U_HDD_NAME);
        fflush(stderr);
        return 0;
    }
    InitializeCriticalSection(&s_cs);
    xbox_vfile_set_provider(provide);
    fprintf(stderr, "[YOZAKURA] stage files found in %s (%u + %u bytes)\n", DOA2U_HDD_NAME, s_file[0].size, s_file[1].size);
    fflush(stderr);
    s_ok = 1;
    return 1;
}
