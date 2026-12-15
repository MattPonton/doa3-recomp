/* DOA2 Ultimate character XPR + CAT -> DOA3 layout (1.0.4). See
 * doa2u_convert.h. A line-for-line port of doa2u_work/tools/doau2doa3.py
 * (its comments explain the formats); the names follow the Python so the
 * two can be read side by side. All math is in double, in the Python's
 * order, so the output bytes match it. */
#include "doa2u_convert.h"
#include <math.h>
#include <setjmp.h>
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

/* ── memory: one arena per conversion, freed at the end ─────────────────── */
typedef struct Chunk { struct Chunk *next; size_t used, cap; } Chunk;
typedef struct Ctx {
    Chunk *chunks;
    jmp_buf jb;
    char *err; size_t errlen;
    char *log; size_t loglen, logat;
} Ctx;

static void fail(Ctx *c, const char *fmt, ...)
{
    va_list ap;
    va_start(ap, fmt);
    if (c->err && c->errlen) vsnprintf(c->err, c->errlen, fmt, ap);
    va_end(ap);
    longjmp(c->jb, 1);
}
static void logf_(Ctx *c, const char *fmt, ...)
{
    va_list ap;
    int k;
    if (!c->log || c->logat + 2 >= c->loglen) return;
    va_start(ap, fmt);
    k = vsnprintf(c->log + c->logat, c->loglen - c->logat, fmt, ap);
    va_end(ap);
    if (k > 0) c->logat += (size_t)k < c->loglen - c->logat ? (size_t)k : c->loglen - c->logat - 1;
}
/* 2.0.1.15: the standard 4 MB chunks are kept for the next conversion
 * instead of freed (a conversion works in about 20 MB: fresh memory from
 * the system costs a page fault and a zero fill on every first touch, a
 * third of a conversion's time). Only the game thread converts. */
#define ARENA_CHUNK ((size_t)4 << 20)
static Chunk *s_spare;
static void *amalloc(Ctx *c, size_t n)
{
    Chunk *h = c->chunks;
    uint8_t *p;
    n = (n + 15) & ~(size_t)15;
    if (!h || h->used + n > h->cap) {
        size_t cap = n > ARENA_CHUNK ? n : ARENA_CHUNK;
        if (cap == ARENA_CHUNK && s_spare) { h = s_spare; s_spare = h->next; }
        else h = (Chunk *)malloc(sizeof(Chunk) + 16 + cap);
        if (!h) fail(c, "out of memory");
        h->next = c->chunks; h->used = 0; h->cap = cap;
        c->chunks = h;
    }
    p = (uint8_t *)(h + 1) + 16 + h->used;
    p = (uint8_t *)(((uintptr_t)p) & ~(uintptr_t)15);
    h->used += n;
    return p;
}
static void afree_all(Ctx *c)
{
    while (c->chunks) {
        Chunk *n = c->chunks->next;
        if (c->chunks->cap == ARENA_CHUNK) { c->chunks->next = s_spare; s_spare = c->chunks; }
        else free(c->chunks);   /* a one-off larger chunk */
        c->chunks = n;
    }
}

/* growable byte buffer (arena) */
typedef struct { uint8_t *p; size_t n, cap; } Buf;
static void bres(Ctx *c, Buf *b, size_t need)
{
    if (need <= b->cap) return;
    {
        size_t cap = b->cap ? b->cap : 64;
        uint8_t *q;
        while (cap < need) cap *= 2;
        q = (uint8_t *)amalloc(c, cap);
        if (b->n) memcpy(q, b->p, b->n);
        b->p = q; b->cap = cap;
    }
}
static void bput(Ctx *c, Buf *b, const void *d, size_t n)
{
    bres(c, b, b->n + n);
    if (n) memcpy(b->p + b->n, d, n);
    b->n += n;
}
static void bfill(Ctx *c, Buf *b, int v, size_t n) { bres(c, b, b->n + n); memset(b->p + b->n, v, n); b->n += n; }
static void bu8(Ctx *c, Buf *b, unsigned v) { uint8_t x = (uint8_t)v; bput(c, b, &x, 1); }
static void bu16(Ctx *c, Buf *b, unsigned v) { uint8_t x[2] = { (uint8_t)v, (uint8_t)(v >> 8) }; bput(c, b, x, 2); }
static void bu32(Ctx *c, Buf *b, uint32_t v)
{
    uint8_t x[4] = { (uint8_t)v, (uint8_t)(v >> 8), (uint8_t)(v >> 16), (uint8_t)(v >> 24) };
    bput(c, b, x, 4);
}
static void bf32(Ctx *c, Buf *b, double v) { float f = (float)v; bput(c, b, &f, 4); }
static void bpad(Ctx *c, Buf *b, size_t a, int fill) { while (b->n % a) bu8(c, b, (unsigned)fill); }

/* little-endian access (the target is little-endian too) */
static uint32_t U32p(const uint8_t *p) { return (uint32_t)p[0] | (uint32_t)p[1] << 8 | (uint32_t)p[2] << 16 | (uint32_t)p[3] << 24; }
static uint16_t U16p(const uint8_t *p) { return (uint16_t)(p[0] | p[1] << 8); }
static void W32p(uint8_t *p, uint32_t v) { p[0] = (uint8_t)v; p[1] = (uint8_t)(v >> 8); p[2] = (uint8_t)(v >> 16); p[3] = (uint8_t)(v >> 24); }
static void W16p(uint8_t *p, unsigned v) { p[0] = (uint8_t)v; p[1] = (uint8_t)(v >> 8); }
static double F32p(const uint8_t *p) { float f; memcpy(&f, p, 4); return (double)f; }
static void WF32p(uint8_t *p, double v) { float f = (float)v; memcpy(p, &f, 4); }

/* bounds-checked reads of an input blob */
typedef struct { const uint8_t *p; size_t n; } Blob;
static void need(Ctx *c, const Blob *b, size_t o, size_t n)
{
    if (o > b->n || n > b->n - o) fail(c, "truncated data (offset 0x%zX)", o);
}
static uint32_t U32(Ctx *c, const Blob *b, size_t o) { need(c, b, o, 4); return U32p(b->p + o); }
static uint16_t U16(Ctx *c, const Blob *b, size_t o) { need(c, b, o, 2); return U16p(b->p + o); }
static uint8_t U8(Ctx *c, const Blob *b, size_t o) { need(c, b, o, 1); return b->p[o]; }
static double F32(Ctx *c, const Blob *b, size_t o) { need(c, b, o, 4); return F32p(b->p + o); }

/* numpy's summation: a reduce adds the first element to the pairwise sum
 * of the rest (umath loops.c), so a 3-vector is a0 + (a1 + a2) */
static double np_pairwise(const double *a, size_t n)
{
    size_t i;
    if (n < 8) {
        double res = 0.;
        for (i = 0; i < n; i++) res += a[i];
        return res;
    }
    if (n <= 128) {
        double r[8], res;
        int j;
        for (j = 0; j < 8; j++) r[j] = a[j];
        for (i = 8; i < n - (n % 8); i += 8) for (j = 0; j < 8; j++) r[j] += a[i + j];
        res = ((r[0] + r[1]) + (r[2] + r[3])) + ((r[4] + r[5]) + (r[6] + r[7]));
        for (; i < n; i++) res += a[i];
        return res;
    } else {
        size_t n2 = n / 2;
        n2 -= n2 % 8;
        return np_pairwise(a, n2) + np_pairwise(a + n2, n - n2);
    }
}
static double np_sum(const double *a, size_t n) { return n ? a[0] + np_pairwise(a + 1, n - 1) : 0.0; }
static double np_sq3(const double d[3]) { double q[3] = { d[0] * d[0], d[1] * d[1], d[2] * d[2] }; return np_sum(q, 3); }

/* Python round(): half to even */
static double pyround(double x) { return nearbyint(x); }

/* ── decryption (doau_crypt.py) ─────────────────────────────────────────── */
typedef struct { uint32_t mt[624]; int i; } MT;
static void mt_init(MT *m, uint32_t s)
{
    int i;
    m->mt[0] = s;
    for (i = 1; i < 624; i++) m->mt[i] = 0x6C078965u * (m->mt[i - 1] ^ (m->mt[i - 1] >> 30)) + (uint32_t)i;
    m->i = 624;
}
static uint32_t mt_next(MT *m)
{
    uint32_t y;
    if (m->i >= 624) {   /* the same twist, split so no index wraps (2.0.1.15) */
        uint32_t *t = m->mt;
        int k;
        for (k = 0; k < 227; k++) {
            y = (t[k] & 0x80000000u) | (t[k + 1] & 0x7FFFFFFFu);
            t[k] = t[k + 397] ^ (y >> 1) ^ ((0u - (y & 1)) & 0x9908B0DFu);
        }
        for (; k < 623; k++) {
            y = (t[k] & 0x80000000u) | (t[k + 1] & 0x7FFFFFFFu);
            t[k] = t[k - 227] ^ (y >> 1) ^ ((0u - (y & 1)) & 0x9908B0DFu);
        }
        y = (t[623] & 0x80000000u) | (t[0] & 0x7FFFFFFFu);
        t[623] = t[396] ^ (y >> 1) ^ ((0u - (y & 1)) & 0x9908B0DFu);
        m->i = 0;
    }
    y = m->mt[m->i++];
    y ^= y >> 11;
    y ^= (y << 7) & 0x9D2C5680u;
    y ^= (y << 15) & 0xEFC60000u;
    y ^= y >> 18;
    return y;
}
int doa2u_decrypt(uint8_t *d, size_t n, int is_cat)
{
    const uint32_t magic = is_cat ? 0x20u : 0x30525058u;
    const size_t start = is_cat ? 0x14 : 0x0C;
    size_t words, i;
    uint32_t key;
    MT *m;
    if (n < start + 4) return 0;
    key = U32p(d) ^ magic;
    words = (n - start) / 4;
    if (is_cat) {
        size_t lim = U32p(d + 0x10) / 4;
        if (lim < words) words = lim;
    }
    m = (MT *)malloc(sizeof(MT));
    if (!m) return 0;
    mt_init(m, key);
    for (i = 0; i < words; i++) {   /* whole words: the target is little-endian too */
        uint32_t w;
        memcpy(&w, d + start + 4 * i, 4);
        w ^= mt_next(m) + 0x31415926u;
        memcpy(d + start + 4 * i, &w, 4);
    }
    free(m);
    W32p(d, magic);
    return 1;
}

/* ── model data ─────────────────────────────────────────────────────────── */
typedef struct {
    uint32_t tag;
    uint8_t sphere[16];
    uint8_t cols[68];
    uint32_t tc, k68, key;
    uint8_t (*tex)[16];
    uint16_t stride, slot;
    uint32_t start, count, fl;
    int cull, glow;
} Mat;
typedef struct {
    uint32_t wpv;
    uint8_t sphere[16];
    Mat *mats; size_t nmats;
    Buf verts, verts_raw;          /* 32 bytes a vertex */
    double *weights; size_t nweights, capweights;
    uint16_t *idx; size_t nidx;
} Obj;
typedef struct { int kind; uint8_t b[20]; } Res;   /* kind 'V' (12 bytes) / 'T' (20) */
typedef struct {
    Obj *objs; size_t nobj;
    Res *res; size_t nres;
    Buf data;
    uint32_t dbo;
} Xpr;

typedef struct { uint16_t obj, mat; uint32_t key; uint8_t v[68]; uint8_t mode; } Shader;
typedef struct { uint8_t mode; uint32_t key; uint16_t obj, mat; } GlowTarget;
typedef struct { int bone, obj; } Pair2;
typedef struct {
    Blob raw;
    uint32_t sa, sb, sc, sd;
    int main_[15], low[15];
    int has_special, specialL, specialR;
    int has_eyeL, has_eyeR, eyeL, eyeR;
    Pair2 extra[64]; int nextra;
    Pair2 rigid[64]; int nrigid;     /* unskinned extra objects: merged into main[bone] (tin07) */
    uint8_t shadow[15]; int nshadow;
    uint8_t fx[4]; int nfx;   /* rb316: section A type 7, the effect objects */
    /* rb317: section A type 4, texture animations (Zack's chest screen) */
    struct { int obj, n, step; uint8_t tex[64]; } anim[4]; int nanim;
    int trk[4], trv[4], ntr;   /* texture renumbering (reflection) */
    Shader *shaders; int nshaders;
    int hair[256]; int nhair;
    Pair2 joints[64]; int njoints;   /* (obj, bone1) */
    int has_glow;
    uint8_t g_times[256]; int g_nk; uint8_t g_interp, g_cycle;
    uint8_t (*g_keys)[68];
    GlowTarget *g_targets; int g_ntargets;
    int has_reflect; uint32_t reflect, reflect_out;
    /* knee fill: [0] thigh 6 -> knee 7, [1] thigh 12 -> knee 13 */
    int kf_on[2], kf_mo[2], kf_ko[2]; int *kf_remap[2]; size_t kf_n[2];
    /* synthesized leg joints: bodies */
    Buf synth[8]; int nsynth;
    uint8_t obj_opaque[256];   /* every material opaque (DOAU tag bit 0 clear) */
} Cat;

typedef struct {
    Ctx *c;
    double skel[15][3];
    double eye3[2][3];   /* rb326: DOA3's eye origins in the head's frame */
    /* rb375: DOA3 / DOAU length of the upper arm [side][0] and of the
     * forearm [side][1]; has_arm 0 when the skeletons agree */
    double arm_scale[2][2]; int has_arm;
    int hip_blend;   /* rb377: D2ConvertIn.doau_hip_blend */
    int skirt_grow;  /* rb396: D2ConvertIn.skirt_grow */
    int hand_point;  /* rb415: D2ConvertIn.hand_point */
    const Xpr *xsrc; /* rb415: the parsed DOAU XPR (its hand meshes' triangles) */
    const int *hand_map; int hand_map_n;
    Blob ref;
    uint32_t *glow_offs; size_t nglow, capglow;
    size_t glow_chk_at;   /* CAT offset of the GLW2 check word, 0 if none */
    /* build_xpr's layout: each object's header and vertex data file offsets
     * (a type-1 chain's +0x44 vertex anchor is rewritten from them) */
    uint32_t *obj_hdr, *obj_vb; size_t nobj_l;
    const uint32_t *src_wpv;    /* DOAU vertex weights per object (stride) */
} Conv;

static int in_hair(const Cat *C, int o)
{
    int i;
    for (i = 0; i < C->nhair; i++) if (C->hair[i] == o) return 1;
    return 0;
}

/* ── DOAU CAT ───────────────────────────────────────────────────────────── */
static void parse_doau_cat(Conv *v, Cat *C, Blob c)
{
    Ctx *x = v->c;
    uint32_t o;
    struct { uint32_t t, off; } pairs[256];
    int np = 0, i, k;
    memset(C, 0, sizeof *C);
    C->raw = c;
    if (U32(x, &c, 0) != 0x20) fail(x, "not a decrypted DOAU cat");
    C->sa = U32(x, &c, 4); C->sb = U32(x, &c, 8); C->sc = U32(x, &c, 12); C->sd = U32(x, &c, 16);
    for (i = 0; i < 15; i++) { C->main_[i] = -1; C->low[i] = -1; }
    o = C->sa;
    for (;;) {
        uint32_t a = U32(x, &c, o), b = U32(x, &c, o + 4);
        o += 8;
        if (a == 0) break;
        if (b != 0xFFFFFFFFu) {
            if (np >= 256) fail(x, "cat: too many section A entries");
            pairs[np].t = b; pairs[np].off = a; np++;
        }
    }
    for (i = 0; i < np; i++) if (pairs[i].t == 13) { C->has_reflect = 1; C->reflect = pairs[i].off; break; }
    C->shaders = (Shader *)amalloc(x, sizeof(Shader) * 512);
    for (i = 0; i < np; i++) {
        uint32_t t = pairs[i].t, p = pairs[i].off + 0x14;
        if (t == 1 || t == 9) {
            for (;;) {
                int bid = U8(x, &c, p), bone = U8(x, &c, p + 1), obj = U8(x, &c, p + 2);
                if (bid == 0) break;
                p += 3;
                if (t == 9) {
                    if (bone < 15) C->low[bone] = obj;   /* others draw nothing in DOA3 */
                } else if (bid == 1) {
                    if (bone == 0x80) { C->specialL = obj; C->has_special |= 1; }
                    else if (bone == 0x81) { C->specialR = obj; C->has_special |= 2; }
                    else if (bone == 17) { C->eyeL = obj; C->has_eyeL = 1; }
                    else if (bone == 21) { C->eyeR = obj; C->has_eyeR = 1; }
                    else if (bone <= 14) C->main_[bone] = obj;
                    else logf_(x, "  [cat] unhandled bone %d obj %d\n", bone, obj);
                } else if (bid == 2) {
                    bone = bone == 7 ? 12 : bone == 8 ? 7 : bone == 9 ? 13 : bone;
                    if (C->nextra >= 64) fail(x, "cat: too many extra entries");
                    C->extra[C->nextra].bone = bone; C->extra[C->nextra].obj = obj; C->nextra++;
                } else logf_(x, "  [cat] unhandled entry %d %d %d\n", bid, bone, obj);
            }
        } else if (t == 4) {
            /* rb317: 8-byte entries (DOA2.xbe 0x67022 / FUN_0005b340): flags
             * (0x80: another entry follows; 0x40: 2 frames a step, else 3),
             * a counter, the object, the texture count, and the offset (from
             * section A) of its texture numbers. Each step the object's
             * texture list[k] becomes list[k + 1], wrapping. */
            for (;;) {
                int b0 = U8(x, &c, p), ob = U8(x, &c, p + 2), nt = U8(x, &c, p + 3), k;
                uint32_t lo = U32(x, &c, p + 4) + 0x14;
                if (C->nanim < 4 && nt > 0 && nt <= 64) {
                    C->anim[C->nanim].obj = ob; C->anim[C->nanim].n = nt;
                    C->anim[C->nanim].step = (b0 & 0x40) ? 2 : 3;
                    for (k = 0; k < nt; k++) C->anim[C->nanim].tex[k] = U8(x, &c, lo + (uint32_t)k);
                    C->nanim++;
                } else logf_(x, "  [cat] texture animation on obj %d dropped (%d textures)\n", ob, nt);
                if (!(b0 & 0x80)) break;
                p += 8;
            }
        } else if (t == 7) {
            /* rb316: the objects the character's effects draw, up to 0xFE
             * (Kasumi's taunt petals, Ryu's Izuna Drop leaves): DOA3's 0xF7
             * group (sub_00049410: 4 slots at 0x5843B4 + player * 4) */
            int k, n7 = 0;
            for (k = 0; k < 16 && U8(x, &c, p + k) != 0xFE; k++) {
                if (C->nfx < 4) C->fx[C->nfx++] = U8(x, &c, p + k);
                n7++;
            }
            if (n7 > 4) logf_(x, "  [cat] %d effect objects, DOA3 holds 4\n", n7);
        } else if (t == 5) {
            if (U8(x, &c, p) != 0xF0) fail(x, "cat: shadow list");
            need(x, &c, p + 1, 15);
            memcpy(C->shadow, c.p + p + 1, 15); C->nshadow = 15;
        } else if (t == 3) {
            while (U8(x, &c, p) >= 1 && U8(x, &c, p) <= 3) {
                Shader *s;
                if (C->nshaders >= 512) fail(x, "cat: too many shader records");
                s = &C->shaders[C->nshaders++];
                s->key = U32(x, &c, p + 4); s->obj = U16(x, &c, p + 8); s->mat = U16(x, &c, p + 10);
                need(x, &c, p + 12, 68);
                memcpy(s->v, c.p + p + 12, 68);
                s->mode = c.p[p];
                p += 80;
            }
        } else if (t == 11 && !C->has_glow) {
            uint32_t tl = U32(x, &c, p), kt = U32(x, &c, p + 4), km = U32(x, &c, p + 8), q;
            int nk = U8(x, &c, p + 12);
            C->g_interp = U8(x, &c, p + 13); C->g_cycle = U8(x, &c, p + 14);
            C->g_targets = (GlowTarget *)amalloc(x, sizeof(GlowTarget) * 256);
            q = tl + 0x14;
            while (U8(x, &c, q) != 0xFF) {
                GlowTarget *g;
                if (C->g_ntargets >= 256) fail(x, "cat: too many glow targets");
                g = &C->g_targets[C->g_ntargets++];
                g->mode = U8(x, &c, q); g->key = U32(x, &c, q + 4); g->obj = U16(x, &c, q + 8); g->mat = U16(x, &c, q + 10);
                q += 12;
            }
            C->g_nk = nk;
            need(x, &c, kt + 0x14, (size_t)nk);
            memcpy(C->g_times, c.p + kt + 0x14, (size_t)nk);
            C->g_keys = (uint8_t (*)[68])amalloc(x, 68 * (size_t)(nk ? nk : 1));
            for (k = 0; k < nk; k++) { need(x, &c, km + 0x14 + 0x44 * k, 68); memcpy(C->g_keys[k], c.p + km + 0x14 + 0x44 * k, 68); }
            C->has_glow = 1;
        }
    }
    o = C->sb;
    for (;;) {
        uint32_t t = U32(x, &c, o), off = U32(x, &c, o + 4);
        o += 8;
        if (t == 0xFF) break;
        if (t == 3) {
            int h = U16(x, &c, C->sb + off), j, dup = 0;
            for (j = 0; j < C->nhair; j++) dup |= C->hair[j] == h;
            if (!dup && C->nhair < 256) C->hair[C->nhair++] = h;
        }
    }
    for (i = 0;; i++) {
        uint32_t p = U32(x, &c, C->sd + 4 * i), w;
        if (p == 0) break;
        if (p <= 1) continue;
        w = U32(x, &c, C->sd + p + 8);
        if ((w >> 24) != 0xFC) {
            if (C->njoints >= 64) fail(x, "cat: too many joints");
            C->joints[C->njoints].obj = (int)(w & 0xFF); C->joints[C->njoints].bone = (int)((w >> 8) & 0xFF); C->njoints++;
        }
    }
}

/* ── DOAU XPR ───────────────────────────────────────────────────────────── */
static void parse_doau_xpr(Conv *v, Xpr *X, Blob d)
{
    Ctx *x = v->c;
    uint32_t mdl, q;
    size_t i, nobj;
    memset(X, 0, sizeof *X);
    if (d.n < 0x28 || memcmp(d.p, "XPR0", 4)) fail(x, "not a decrypted DOAU xpr");
    X->dbo = U32(x, &d, 8); mdl = U32(x, &d, 16); nobj = U32(x, &d, 24);
    if (nobj > 255) fail(x, "xpr: %zu objects", nobj);
    X->nobj = nobj;
    X->objs = (Obj *)amalloc(x, sizeof(Obj) * (nobj ? nobj : 1));
    memset(X->objs, 0, sizeof(Obj) * (nobj ? nobj : 1));
    for (i = 0; i < nobj; i++) {
        Obj *ob = &X->objs[i];
        uint32_t o = U32(x, &d, 0x28 + 4 * i), m, nv, vo, ni, io, st, k;
        size_t nm = 0;
        need(x, &d, o, 0xA0);
        if (memcmp(d.p + o, "OBJ\0", 4)) fail(x, "xpr: object %zu", i);
        ob->wpv = U32(x, &d, o + 4);
        memcpy(ob->sphere, d.p + o + 0x10, 16);
        for (k = 1; k < 4; k++) if (U32(x, &d, o + 0x20 + 16 * k)) fail(x, "obj %zu uses more than slot 0", i);
        for (m = o + 0xA0; U32(x, &d, m) != 0; m += U32(x, &d, m + 4)) {
            if (U32(x, &d, m + 4) < 0x80) fail(x, "xpr: material size");
            nm++;
        }
        ob->mats = (Mat *)amalloc(x, sizeof(Mat) * (nm ? nm : 1));
        ob->nmats = nm;
        for (m = o + 0xA0, k = 0; k < nm; k++) {
            uint32_t sz = U32(x, &d, m + 4), t;
            Mat *mt = &ob->mats[k];
            memset(mt, 0, sizeof *mt);
            need(x, &d, m, sz);
            mt->stride = U16(x, &d, m + sz - 0x10); mt->slot = U16(x, &d, m + sz - 0x0E);
            mt->start = U32(x, &d, m + sz - 0x0C); mt->count = U32(x, &d, m + sz - 0x08); mt->fl = U32(x, &d, m + sz - 0x04);
            mt->tc = U32(x, &d, m + 0x64);
            mt->tag = U32(x, &d, m);
            memcpy(mt->sphere, d.p + m + 0x10, 16);
            memcpy(mt->cols, d.p + m + 0x20, 68);
            mt->k68 = U32(x, &d, m + 0x68); mt->key = U32(x, &d, m + 0x6C);
            if (mt->tc > 16) fail(x, "xpr: %u texture stages", mt->tc);
            mt->tex = (uint8_t (*)[16])amalloc(x, 16 * (mt->tc ? mt->tc : 1));
            for (t = 0; t < mt->tc; t++) {
                uint8_t *s = mt->tex[t];
                need(x, &d, m + 0x70 + 16 * t, 16);
                memcpy(s, d.p + m + 0x70 + 16 * t, 16);
                if (U32p(s + 4) == 0 && U32p(s + 8) == 1) W32p(s + 4, 1);   /* fix_slot */
            }
            /* rb376: DOA3's materials have at most 3 stages (base, env, the
             * 0x888 combiner stage). hel10's sandal (objs 7/20) has a 4th: its
             * base texture again as an added stage. DOA3 set that material up
             * as texture only (no lighting) and its next 1-stage materials
             * kept that combiner, so every part drawn after the sandals came
             * out unlit (hel10 / hel11's bright skin, which one depending on
             * draw order). Keep the first stage and the last two. */
            if (mt->tc > 3) {
                memmove(mt->tex[1], mt->tex[mt->tc - 2], 32);
                logf_(x, "  obj %zu mat %u: %u texture stages, the middle %u dropped\n", i, k, mt->tc, mt->tc - 3);
                mt->tc = 3;
            }
            mt->cull = mt->fl ? 0 : 1;
            m += sz;
        }
        nv = U32(x, &d, o + 0x20); vo = U32(x, &d, o + 0x24); ni = U32(x, &d, o + 0x28); io = U32(x, &d, o + 0x2C);
        st = 0x20 + 4 * ob->wpv;
        need(x, &d, vo, (size_t)st * nv);
        for (k = 0; k < nv; k++) {
            const uint8_t *b = d.p + vo + (size_t)st * k;
            bput(x, &ob->verts, b, 12);
            bput(x, &ob->verts, b + 12 + 4 * ob->wpv, 20);
            if (ob->wpv) {
                if (ob->nweights == ob->capweights) {
                    size_t cap = ob->capweights ? ob->capweights * 2 : 256;
                    double *w = (double *)amalloc(x, sizeof(double) * cap);
                    if (ob->nweights) memcpy(w, ob->weights, sizeof(double) * ob->nweights);
                    ob->weights = w; ob->capweights = cap;
                }
                ob->weights[ob->nweights++] = F32p(b + 12);
            }
        }
        bput(x, &ob->verts_raw, ob->verts.p, ob->verts.n);
        need(x, &d, io, 2 * (size_t)ni);
        ob->idx = (uint16_t *)amalloc(x, 2 * (size_t)(ni ? ni : 1));
        for (k = 0; k < ni; k++) ob->idx[k] = U16p(d.p + io + 2 * k);
        ob->nidx = ni;
    }
    X->res = (Res *)amalloc(x, sizeof(Res) * 1024);
    for (q = mdl + 0x14;;) {
        uint32_t cid = U32(x, &d, q);
        Res *r;
        if (cid == 0xFFFFFFFFu) break;
        if (X->nres >= 1024) fail(x, "xpr: too many resources");
        r = &X->res[X->nres++];
        memset(r, 0, sizeof *r);
        if (cid == 0x00800001u) { r->kind = 'V'; need(x, &d, q, 12); memcpy(r->b, d.p + q, 12); q += 12; }
        else if ((cid & 0x70000u) == 0x40000u) { r->kind = 'T'; need(x, &d, q, 20); memcpy(r->b, d.p + q, 20); q += 20; }
        else fail(x, "resource %08X", cid);
    }
    if (X->dbo > d.n) fail(x, "xpr: data block");
    bput(x, &X->data, d.p + X->dbo, d.n - X->dbo);
}

/* ── reflection ─────────────────────────────────────────────────────────── */
static uint32_t swz(uint32_t xx, uint32_t y, uint32_t n)
{
    uint32_t i = 0, b, bits = 0;
    while ((1u << (bits + 1)) <= n) bits++;   /* n.bit_length() - 1 */
    for (b = 0; b < bits; b++) i |= ((xx >> b) & 1) << (2 * b) | ((y >> b) & 1) << (2 * b + 1);
    return i;
}
static void apply_reflection(Conv *v, Xpr *X, Cat *C)
{
    Ctx *x = v->c;
    size_t T[1024], nT = 0, i, j, k;
    uint32_t a, b, n = 0, src[2];
    uint8_t newh[2][20], old21[20], old22[20];
    int rk[4], rv[4], nr = 0;
    if (!C->has_reflect) return;
    a = C->reflect >> 16; b = C->reflect & 0xFFFF;
    for (i = 0; i < X->nres; i++) if (X->res[i].kind == 'T') T[nT++] = i;
    if (nT <= 0x22 || a >= nT || b >= nT) {
        logf_(x, "  WARNING: reflection textures 0x%X/0x%X: the costume has %zu textures, 0x23 are needed\n", a, b, nT);
        return;
    }
    src[0] = a; src[1] = b;
    for (k = 0; k < 2; k++) {
        uint8_t h[20];
        uint32_t off, fmt, nn, yy, xx;
        uint8_t *out;
        memcpy(h, X->res[T[src[k]]].b, 20);
        off = U32p(h + 4); fmt = U32p(h + 12);
        if (((fmt >> 8) & 0xFF) != 0x06 || ((fmt >> 20) & 0xF) != ((fmt >> 24) & 0xF)) {
            logf_(x, "  WARNING: reflection texture 0x%X is not square ARGB (format %08X)\n", src[k], fmt);
            return;
        }
        nn = 1u << ((fmt >> 20) & 0xF);
        out = (uint8_t *)amalloc(x, 256 * 256 * 4);
        for (yy = 0; yy < 256; yy++)
            for (xx = 0; xx < 256; xx++) {
                size_t q = off + 4 * (size_t)swz(xx * nn / 256, yy * nn / 256, nn);
                if (q + 4 > X->data.n) fail(x, "reflection texture outside the data");
                memcpy(out + 4 * (size_t)swz(xx, yy, 256), X->data.p + q, 4);
            }
        while (X->data.n % 0x1000) bu8(x, &X->data, 0);
        W32p(h + 4, (uint32_t)X->data.n);
        W32p(h + 12, (fmt & 0x00FFFFFFu & ~0x00F00000u) | 0x00800000u | 0x08000000u);
        bput(x, &X->data, out, 256 * 256 * 4);
        memcpy(newh[k], h, 20);
    }
    memcpy(old21, X->res[T[0x21]].b, 20); memcpy(old22, X->res[T[0x22]].b, 20);
    memcpy(X->res[T[a]].b, old21, 20); memcpy(X->res[T[0x21]].b, newh[0], 20);
    memcpy(X->res[T[b]].b, old22, 20); memcpy(X->res[T[0x22]].b, newh[1], 20);
    {   /* remap = {a: 0x21, 0x21: a, b: 0x22, 0x22: b} (later keys win) */
        int keys[4] = { (int)a, 0x21, (int)b, 0x22 }, vals[4] = { 0x21, (int)a, 0x22, (int)b }, q, r;
        for (q = 0; q < 4; q++) {
            for (r = 0; r < nr && rk[r] != keys[q]; r++) {}
            if (r == nr) { rk[nr] = keys[q]; rv[nr] = vals[q]; nr++; } else rv[r] = vals[q];
        }
    }
    for (i = 0; i < X->nobj; i++)
        for (j = 0; j < X->objs[i].nmats; j++) {
            Mat *m = &X->objs[i].mats[j];
            uint8_t (*tex)[16] = (uint8_t (*)[16])amalloc(x, 16 * (m->tc ? m->tc : 1));
            uint32_t t;
            for (t = 0; t < m->tc; t++) {
                int r, id = (int)U32p(m->tex[t]);
                memcpy(tex[t], m->tex[t], 16);
                for (r = 0; r < nr; r++) if (rk[r] == id) { W32p(tex[t], (uint32_t)rv[r]); n++; break; }
            }
            m->tex = tex;
        }
    for (i = 0; i < (size_t)nr; i++) { C->trk[i] = rk[i]; C->trv[i] = rv[i]; }
    C->ntr = nr;
    C->reflect_out = 0x00210022u;
    logf_(x, "  reflection: textures 0x%X/0x%X -> 0x21/0x22 (256x256), %u stages renumbered\n", a, b, n);
}

/* ── bone frames ────────────────────────────────────────────────────────── */
typedef double M3[3][3];
static const M3 kIdent = { { 1, 0, 0 }, { 0, 1, 0 }, { 0, 0, 1 } };
static const M3 kLimb[15] = {
    [4]  = { { 0, 0, 1 }, { 0, 1, 0 }, { -1, 0, 0 } },
    [6]  = { { 0, 0, 1 }, { -1, 0, 0 }, { 0, -1, 0 } },
    [7]  = { { 0, 0, -1 }, { -1, 0, 0 }, { 0, 1, 0 } },
    [8]  = { { 0, 0, -1 }, { 0, 1, 0 }, { 1, 0, 0 } },
    [10] = { { 0, 0, -1 }, { 0, 1, 0 }, { 1, 0, 0 } },
    [12] = { { 0, 0, -1 }, { 1, 0, 0 }, { 0, -1, 0 } },
    [13] = { { 0, 0, 1 }, { 1, 0, 0 }, { 0, 1, 0 } },
    [14] = { { 0, 0, 1 }, { 0, 1, 0 }, { -1, 0, 0 } },
};
static int is_limb(int b) { return b == 4 || b == 6 || b == 7 || b == 8 || b == 10 || b == 12 || b == 13 || b == 14; }
/* rb305: DOAU -> DOA3 frame of bone b (identity for the other bones), for
 * the recomp's type-5 write turn */
void doa2u_limb_frame(int b, float R[9])
{
    int i, j;
    for (i = 0; i < 3; i++) for (j = 0; j < 3; j++)
        R[3 * i + j] = (float)(b >= 0 && b < 15 && is_limb(b) ? kLimb[b][i][j] : (i == j));
}
static const double (*limb_R(int b))[3] { return is_limb(b) ? kLimb[b] : NULL; }
static const double (*bone_R(int b))[3]
{
    if (b == 19) b = 4; else if (b == 20) b = 10;
    return is_limb(b) ? kLimb[b] : kIdent;
}
static void rot3(const double R[3][3], double xx, double y, double z, double o[3])
{
    int i;
    for (i = 0; i < 3; i++) o[i] = R[i][0] * xx + R[i][1] * y + R[i][2] * z;
}
static void rotate_vert(const double R[3][3], const uint8_t *in, uint8_t *out)
{
    double p[3], q[3];
    int k;
    rot3(R, F32p(in), F32p(in + 4), F32p(in + 8), p);
    rot3(R, F32p(in + 12), F32p(in + 16), F32p(in + 20), q);
    if (out != in) memcpy(out + 24, in + 24, 8);
    for (k = 0; k < 3; k++) { WF32p(out + 4 * k, p[k]); WF32p(out + 12 + 4 * k, q[k]); }
}
static void rotate_sphere(const double R[3][3], uint8_t *sp)
{
    double p[3];
    int k;
    rot3(R, F32p(sp), F32p(sp + 4), F32p(sp + 8), p);
    for (k = 0; k < 3; k++) WF32p(sp + 4 * k, p[k]);
}
static void matmul3(const double A[3][3], const double B[3][3], double O[3][3])
{
    int r, cc, k;
    for (r = 0; r < 3; r++)
        for (cc = 0; cc < 3; cc++) {
            double s = 0;
            for (k = 0; k < 3; k++) s = s + A[r][k] * B[k][cc];
            O[r][cc] = s;
        }
}
static void transpose3(const double M[3][3], double O[3][3])
{
    int r, cc;
    for (r = 0; r < 3; r++) for (cc = 0; cc < 3; cc++) O[r][cc] = M[cc][r];
}

/* obj -> bone, last writer wins (obj_bones) */
static void obj_bones(const Cat *C, int ob[256])
{
    int b, i;
    for (i = 0; i < 256; i++) ob[i] = -1;
    for (b = 0; b < 15; b++) if (C->main_[b] >= 0) ob[C->main_[b]] = b;
    for (b = 0; b < 15; b++) if (C->low[b] >= 0) ob[C->low[b]] = b;
    if (C->has_special) { ob[C->specialL] = 4; ob[C->specialR] = 10; }
    for (i = 0; i < C->nextra; i++) ob[C->extra[i].obj] = C->extra[i].bone;
    for (i = 0; i < C->nrigid; i++) ob[C->rigid[i].obj] = C->rigid[i].bone;
    for (i = 0; i < C->njoints; i++) ob[C->joints[i].obj] = C->joints[i].bone;
}
static void mm3(const double A[3][3], const double B[3][3], double O[3][3])
{
    int i, j;
    for (i = 0; i < 3; i++) for (j = 0; j < 3; j++) O[i][j] = A[i][0] * B[0][j] + A[i][1] * B[1][j] + A[i][2] * B[2][j];
}
static void rot_axis(int axis, double t, double O[3][3])
{
    double c = cos(t), s_ = sin(t);
    int i, j;
    for (i = 0; i < 3; i++) for (j = 0; j < 3; j++) O[i][j] = i == j;
    if (axis == 0) { O[1][1] = c; O[1][2] = -s_; O[2][1] = s_; O[2][2] = c; }
    else if (axis == 1) { O[0][0] = c; O[0][2] = s_; O[2][0] = -s_; O[2][2] = c; }
    else { O[0][0] = c; O[0][1] = -s_; O[1][0] = s_; O[1][1] = c; }
}
#define D2_PI 3.14159265358979323846
static void chain_frame(int mode, const double d[3], double O[3][3])
{
    double h = sqrt(d[0] * d[0] + d[2] * d[2]), A[3][3], Bm[3][3];
    if (mode == 2) { rot_axis(1, atan2(d[0], d[2]) + D2_PI, A); rot_axis(0, atan2(d[1], h) + (D2_PI / 2), Bm); }
    else { rot_axis(1, atan2(d[0], d[2]) - (D2_PI / 2), A); rot_axis(2, atan2(d[1], h) + (D2_PI / 2), Bm); }
    mm3(A, Bm, O);
}
/* rb313: F(R d0)^T R F(d0), entries near -1/0/1 snapped */
static void euler_turn(int mode, const double R[3][3], const double d0in[3], double Q[3][3])
{
    double d0[3], d1[3], F0[3][3], F1[3][3], F1t[3][3], T[3][3];
    int i, j;
    if (sqrt(d0in[0] * d0in[0] + d0in[1] * d0in[1] + d0in[2] * d0in[2]) < 1e-6) { d0[0] = 0.0; d0[1] = -1.0; d0[2] = 0.0; }
    else { d0[0] = d0in[0]; d0[1] = d0in[1]; d0[2] = d0in[2]; }
    chain_frame(mode, d0, F0);
    rot3(R, d0[0], d0[1], d0[2], d1);
    chain_frame(mode, d1, F1);
    for (i = 0; i < 3; i++) for (j = 0; j < 3; j++) F1t[i][j] = F1[j][i];
    mm3(F1t, R, T);
    mm3(T, (const double (*)[3])F0, Q);
    for (i = 0; i < 3; i++) for (j = 0; j < 3; j++) {
        double x = Q[i][j];
        Q[i][j] = fabs(x) < 1e-9 ? 0.0 : fabs(x - 1) < 1e-9 ? 1.0 : fabs(x + 1) < 1e-9 ? -1.0 : x;
    }
}
/* rb373/375: Helena's and Ryu's DOA3 elbows sit lower on the arm than
 * DOAU's (Helena: upper arm 0.2707, forearm 0.2261 against 0.2484 / 0.2484;
 * the wrist lands in the same place). DOAU's arm meshes are built around its
 * own elbow. rb373 moved the forearm points by the elbow difference (the
 * wrist joint had sat 2.2 cm inside the hand), which left the elbow bending
 * 2.2 cm away from the meshes' crease. Now each arm segment is stretched
 * along its axis (DOAU x) to DOA3's length: upper-arm points (bones 8/14)
 * by DOA3 / DOAU upper arm, forearm points (bones 4/10, the elbow-origin
 * twist bones 24/25, and the wrist-origin 28/29 before their offset) by
 * DOA3 / DOAU forearm. Shoulder, elbow and wrist land on DOA3's joints. */
static const float kDoauElbow[25] = {
    [0] = 0.2743f, [1] = 0.2540f, [2] = 0.2621f, [3] = 0.3150f, [4] = 0.2743f,
    [5] = 0.2397f, [6] = 0.2156f, [7] = 0.2484f, [8] = 0.2743f, [9] = 0.2743f,
    [12] = 0.2156f, [13] = 0.2397f, [21] = 0.2470f, [24] = 0.2743f,
};
static const float kDoauHand[25] = {   /* DOA2.xbe's skeleton row 5 (forearm length) */
    [0] = 0.2612f, [1] = 0.2429f, [2] = 0.2668f, [3] = 0.2745f, [4] = 0.2743f,
    [5] = 0.2397f, [6] = 0.2156f, [7] = 0.2484f, [8] = 0.2743f, [9] = 0.2743f,
    [12] = 0.2156f, [13] = 0.2397f, [21] = 0.2470f, [24] = 0.2743f,
};
static void arm_setup(Conv *v, int fid)
{
    int sd;
    if (fid < 0 || fid >= 25 || kDoauElbow[fid] == 0.0f) return;
    for (sd = 0; sd < 2; sd++) {
        double ue = sd ? -(double)kDoauElbow[fid] : (double)kDoauElbow[fid];
        double uh = sd ? -(double)kDoauHand[fid] : (double)kDoauHand[fid];
        const double *d4 = v->skel[sd ? 10 : 4], *d5 = v->skel[sd ? 11 : 5];
        v->arm_scale[sd][0] = d4[0] / ue;
        v->arm_scale[sd][1] = d5[0] / uh;
        if (fabs(v->arm_scale[sd][0] - 1.0) > 1e-5 || fabs(v->arm_scale[sd][1] - 1.0) > 1e-5) v->has_arm = 1;
    }
    if (v->has_arm)
        logf_(v->c, "  arms stretched to DOA3's: upper arm x%.4f, forearm x%.4f\n", v->arm_scale[0][0], v->arm_scale[0][1]);
}
/* the x scale for points in DOAU bone b's frame (1 = none) */
static double arm_x(const Conv *v, int b)
{
    if (!v->has_arm) return 1.0;
    switch (b) {
    case 8: return v->arm_scale[0][0];
    case 14: return v->arm_scale[1][0];
    case 4: case 24: case 28: return v->arm_scale[0][1];
    case 10: case 25: case 29: return v->arm_scale[1][1];
    }
    return 1.0;
}
static void arm_obj(Obj *obj, double sx)
{
    size_t k, j;
    for (k = 0; k < obj->verts.n; k += 32) WF32p(obj->verts.p + k, F32p(obj->verts.p + k) * sx);
    WF32p(obj->sphere, F32p(obj->sphere) * sx);
    for (j = 0; j < obj->nmats; j++) WF32p(obj->mats[j].sphere, F32p(obj->mats[j].sphere) * sx);
}
static void apply_frames(Conv *v, Xpr *X, Cat *C)
{
    int ob[256], o;
    size_t k, j;
    double cq[256][3][3];   /* rb311: chain objects' turns */
    uint8_t hq[256] = { 0 };
    if (C->has_special && C->has_special != 3) fail(v->c, "cat: forearm objects");
    obj_bones(C, ob);
    {   /* rb311: type-1 chains whose +0x4C list names objects (not 0xFFFE /
         * 0xFFFF, which mean vertex offsets): DOAU FUN_00050100 draws each
         * object rigidly at its segment, in the chain bone's frame (bas03's
         * calf feathers, objects 8-11 / 47-50 on the shins, sat turned 90
         * degrees). Such an object no group places takes the chain's bone. */
        const uint8_t *B = C->raw.p + C->sb;
        size_t bn = C->sc - C->sb, i;
        uint8_t claimed[256] = { 0 };
        for (i = 0; 8 * i + 8 <= bn; i++) {
            uint32_t t = U32p(B + 8 * i), r = U32p(B + 8 * i + 4), h;
            int mode, segs, seg = 0;
            size_t q;
            if (t == 0xFF) break;
            if (t != 1 || !r || (size_t)r + 0x50 > bn) continue;
            h = U32p(B + r + 0x4C);
            if (!h || (size_t)h + 2 > bn || U16p(B + h) == 0xFFFE || U16p(B + h) == 0xFFFF) continue;
            mode = B[r + 3]; segs = B[r];   /* the runtime record's byte 2 (sub_0003BCE0 swaps 2 and 3) */
            for (q = h; seg < segs && q + 2 <= bn; ) {
                unsigned w = U16p(B + q), obi;
                q += 2;
                if (mode == 1 && w == 0xFFFD) continue;
                obi = w & 0x0FFF;
                if (obi < 256 && ob[obi] < 0 && !claimed[obi]) {   /* the first chain naming it decides */
                    claimed[obi] = 1;
                    if (is_limb(B[r + 1]) && (size_t)obi < X->nobj) {
                        if (mode == 2 || mode == 3) {
                            /* rb313: modes 2 / 3 draw each object in F(d) = Ry(a) Rx(b)
                             * (a = atan2(dx, dz) + pi, b = atan2(dy, |dxz|) + pi/2) or
                             * Ry(a) Rz(b) (a = atan2(dx, dz) - pi/2, b = atan2(dy, |dxz|)
                             * + pi/2), d the segment in the bone's frame (DOA3's
                             * sub_0017D1F0/2E0/3A0 post-multiply standard rotations).
                             * DOAU authors at its rest hang d0 (the record's +0x24,
                             * else -y); DOA3 hangs along R d0: F(R d0)^T R F(d0).
                             * Lei Fang's ankle bows (mode 3). */
                            double d0[3];
                            d0[0] = F32p(B + r + 0x24); d0[1] = F32p(B + r + 0x28); d0[2] = F32p(B + r + 0x2C);
                            euler_turn(mode, kLimb[B[r + 1]], d0, cq[obi]);
                            hq[obi] = 1;
                            logf_(v->c, "  chain object %u drawn at limb bone %d, mode %d: turned\n", obi, B[r + 1], mode);
                        } else if (mode != 1)
                            logf_(v->c, "  chain object %u at limb bone %d, mode %d: left as DOAU has it\n", obi, B[r + 1], mode);
                        else {
                            /* mode 1 draws each object in its segment's frame
                             * (rotate X, then Z, from the segment direction in
                             * the bone's frame, as sub_0003D900's vertex chains):
                             * the rb303 turn M R, M the frame for R(-y)
                             * (rb311's R alone left the feathers sticking out) */
                            const double (*R)[3] = kLimb[B[r + 1]];
                            double ay[3], zz[3], xx[3], zn, M[3][3];
                            int i2, j2;
                            rot3(R, 0.0, 1.0, 0.0, ay);
                            zn = sqrt(ay[1] * ay[1] + ay[2] * ay[2]);
                            if (zn >= 1e-6) {
                                zz[0] = 0.0; zz[1] = -ay[2] / zn; zz[2] = ay[1] / zn;
                                xx[0] = ay[1] * zz[2] - ay[2] * zz[1];
                                xx[1] = ay[2] * zz[0] - ay[0] * zz[2];
                                xx[2] = ay[0] * zz[1] - ay[1] * zz[0];
                                for (j2 = 0; j2 < 3; j2++) { M[0][j2] = xx[j2]; M[1][j2] = ay[j2]; M[2][j2] = zz[j2]; }
                                for (i2 = 0; i2 < 3; i2++) for (j2 = 0; j2 < 3; j2++)
                                    cq[obi][i2][j2] = M[i2][0] * R[0][j2] + M[i2][1] * R[1][j2] + M[i2][2] * R[2][j2];
                                hq[obi] = 1;
                                logf_(v->c, "  chain object %u drawn at limb bone %d: turned\n", obi, B[r + 1]);
                            }
                        }
                    }
                }
                if (mode == 1 && (w & 0x8000)) continue;
                seg++;
            }
        }
    }
    for (o = 0; o < 256; o++) {
        const double (*R)[3];
        Obj *obj;
        if (hq[o]) R = (const double (*)[3])cq[o];
        else if (ob[o] < 0 || !(R = limb_R(ob[o]))) continue;
        if ((size_t)o >= X->nobj) fail(v->c, "cat names object %d of %zu", o, X->nobj);
        obj = &X->objs[o];
        if (!hq[o] && arm_x(v, ob[o]) != 1.0) arm_obj(obj, arm_x(v, ob[o]));
        for (k = 0; k < obj->verts.n; k += 32) rotate_vert(R, obj->verts.p + k, obj->verts.p + k);
        rotate_sphere(R, obj->sphere);
        for (j = 0; j < obj->nmats; j++) rotate_sphere(R, obj->mats[j].sphere);
    }
}

/* rb326: the eyes. Each eye object is in its eye bone's frame (DOAU bones
 * 17/21, a ball around the origin), and DOA3 puts that origin where its own
 * skeleton table says (rows 15/16). Leifang's and Kasumi's eyes sit
 * elsewhere in DOA2U (Leifang's 5.6 mm farther forward: hers looked sunk
 * into her head from the side); the others are the same. The eyes move by
 * the difference, so they land where DOA2U had them. DOA2.xbe's eye rows,
 * by FIGHTER_ID. */
static const float kDoauEye[25][3] = {
    [0] = { 0.0305f, 0.1342f, 0.0860f },  [1] = { 0.0291f, 0.1195f, 0.0718f },
    [2] = { 0.0300f, 0.1207f, 0.0910f },  [3] = { 0.0323f, 0.1138f, 0.0669f },
    [4] = { 0.0305f, 0.1170f, 0.0960f },  [5] = { 0.0302f, 0.1113f, 0.0775f },
    [6] = { 0.0302f, 0.1515f, 0.0890f },  [7] = { 0.0287f, 0.1188f, 0.0767f },
    [8] = { 0.0333f, 0.1128f, 0.0805f },  [9] = { 0.0320f, 0.2197f, 0.1168f },
    [12] = { 0.0308f, 0.1178f, 0.0619f }, [13] = { 0.0295f, 0.1102f, 0.0759f },
    [21] = { 0.0290f, 0.1030f, 0.0803f }, [24] = { 0.0314f, 0.1349f, 0.0812f },
};
static void eye_origins(Conv *v, Xpr *X, Cat *C, int fid)
{
    int e, k, a;
    if (fid < 0 || fid >= 25 || kDoauEye[fid][1] == 0.0f) return;
    for (e = 0; e < 2; e++) {
        int has = e ? C->has_eyeR : C->has_eyeL, o = e ? C->eyeR : C->eyeL;
        double d[3];
        Obj *ob;
        size_t j;
        if (!has || (e && C->has_eyeL && C->eyeL == o)) continue;
        if (v->eye3[e][1] == 0.0) continue;   /* no DOA3 row */
        for (a = 0; a < 3; a++) {
            double u = (double)kDoauEye[fid][a];
            if (e && a == 0) u = -u;
            d[a] = u - v->eye3[e][a];
        }
        if (fabs(d[0]) < 1e-5 && fabs(d[1]) < 1e-5 && fabs(d[2]) < 1e-5) continue;
        if ((size_t)o >= X->nobj) continue;
        ob = &X->objs[o];
        for (j = 0; j < ob->verts.n; j += 32)
            for (a = 0; a < 3; a++) WF32p(ob->verts.p + j + 4 * a, F32p(ob->verts.p + j + 4 * a) + d[a]);
        for (a = 0; a < 3; a++) WF32p(ob->sphere + 4 * a, F32p(ob->sphere + 4 * a) + d[a]);
        for (j = 0; j < ob->nmats; j++)
            for (a = 0; a < 3; a++) WF32p(ob->mats[j].sphere + 4 * a, F32p(ob->mats[j].sphere + 4 * a) + d[a]);
        logf_(v->c, "  eye obj %d: DOA2U's eye origin, moved %+.4f %+.4f %+.4f\n", o, d[0], d[1], d[2]);
    }
}

/* ── knee fill / leg joints ─────────────────────────────────────────────── */
static void obj_push_vert(Conv *v, Obj *ob, const uint8_t raw[32], const double R[3][3])
{
    uint8_t rv[32];
    bput(v->c, &ob->verts_raw, raw, 32);
    rotate_vert(R, raw, rv);
    bput(v->c, &ob->verts, rv, 32);
    if (ob->nweights == ob->capweights) {
        size_t cap = ob->capweights ? ob->capweights * 2 : 256;
        double *w = (double *)amalloc(v->c, sizeof(double) * cap);
        if (ob->nweights) memcpy(w, ob->weights, sizeof(double) * ob->nweights);
        ob->weights = w; ob->capweights = cap;
    }
    ob->weights[ob->nweights++] = 0.0;
}
static void prep_knee_fill(Conv *v, Xpr *X, Cat *C)
{
    static const int tb_kb[2][2] = { { 6, 7 }, { 12, 13 } };
    int s;
    for (s = 0; s < 2; s++) {
        int tb = tb_kb[s][0], kb = tb_kb[s][1], mo = C->main_[tb], ko = -1, i, added = 0;
        double worst = 0.0;
        const double *off = v->skel[kb];
        Obj *M, *K;
        size_t nK, nm;
        double *Kp;
        for (i = 0; i < C->nextra; i++) if (C->extra[i].bone == kb) ko = C->extra[i].obj;
        if (mo < 0 || ko < 0) continue;
        if ((size_t)mo >= X->nobj || (size_t)ko >= X->nobj) fail(v->c, "knee objects");
        M = &X->objs[mo]; K = &X->objs[ko];
        if (!M->nmats) continue;
        nK = K->verts_raw.n / 32;
        Kp = (double *)amalloc(v->c, sizeof(double) * 3 * (nK ? nK : 1));
        for (i = 0; i < (int)nK; i++) { int a; for (a = 0; a < 3; a++) Kp[3 * i + a] = F32p(K->verts_raw.p + 32 * i + 4 * a); }
        if (!nK) fail(v->c, "knee joint object has no vertices");
        nm = M->verts_raw.n / 32;
        C->kf_remap[s] = (int *)amalloc(v->c, sizeof(int) * (nm ? nm : 1));
        C->kf_n[s] = nm;
        for (i = 0; i < (int)nm; i++) {
            const uint8_t *vr = M->verts_raw.p + 32 * i;
            double q[3], bd = 0, d;
            int a, j, best = 0;
            for (a = 0; a < 3; a++) q[a] = F32p(vr + 4 * a) - off[a];
            for (j = 0; j < (int)nK; j++) {
                double sm = 0;
                for (a = 0; a < 3; a++) { double t = q[a] - Kp[3 * j + a]; sm = sm + t * t; }
                if (j == 0 || sm < bd) { bd = sm; best = j; }
            }
            {
                double sm = 0;
                for (a = 0; a < 3; a++) { double t = q[a] - Kp[3 * best + a]; sm = sm + t * t; }
                d = pow(sm, 0.5);
            }
            if (d <= 0.001) { C->kf_remap[s][i] = best; continue; }
            if (d > 0.05) { worst = d; break; }
            {
                uint8_t raw[32];
                for (a = 0; a < 3; a++) WF32p(raw + 4 * a, q[a]);
                memcpy(raw + 12, vr + 12, 20);
                obj_push_vert(v, K, raw, bone_R(kb));
                C->kf_remap[s][i] = (int)(K->verts.n / 32) - 1;
                added++;
            }
        }
        if (worst > 0.05) {
            logf_(v->c, "  knee fill obj %d: a corner is %.3f from obj %d, left alone\n", mo, worst, ko);
            continue;
        }
        C->kf_on[s] = 1; C->kf_mo[s] = mo; C->kf_ko[s] = ko;
        logf_(v->c, "  knee fill obj %d -> knee joint obj %d (%d corners added riding the thigh)\n", mo, ko, added);
    }
}

/* the "%.5f" text of round(c, 5), with -0 folded into 0 (as Python's == does) */
static void round5(double c, char out[48])
{
    snprintf(out, 48, "%.5f", c);
    if (out[0] == '-') {
        const char *p = out + 1;
        int zero = 1;
        for (; *p; p++) if (*p != '0' && *p != '.') zero = 0;
        if (zero) memmove(out, out + 1, strlen(out));
    }
}
typedef struct { int s16; char key[3][48]; double pos[3], nrm[3]; uint32_t *offs; size_t n, cap; } LegGroup;

static void synth_leg_joint(Conv *v, Xpr *X, int obj, int b1, int b2, Buf *body, int *ngroups)
{
    Ctx *x = v->c;
    Obj *ob;
    const double (*R1)[3] = bone_R(b1), (*R2)[3] = bone_R(b2);
    const double *off = v->skel[b1];
    LegGroup *G;
    size_t ng = 0, cap = 64, i, nv;
    double r6[3] = { 0, 0, 0 }, r7[3], B[3][3], T2[3][3];
    size_t *order;
    Buf M = { 0 }, A = { 0 };
    int cur = -1, r, cc;
    if ((size_t)obj >= X->nobj) fail(x, "leg object");
    ob = &X->objs[obj];
    G = (LegGroup *)amalloc(x, sizeof(LegGroup) * cap);
    nv = ob->verts_raw.n / 32;
    if (ob->nweights < nv) nv = ob->nweights;   /* zip() */
    for (i = 0; i < nv; i++) {
        const uint8_t *vr = ob->verts_raw.p + 32 * i;
        double xx = F32p(vr), y = F32p(vr + 4), z = F32p(vr + 8), nx = F32p(vr + 12), ny = F32p(vr + 16), nz = F32p(vr + 20);
        double pw = 1 - ob->weights[i], pos[3], nrm[3];
        int s16, k;
        size_t g;
        char key[3][48];
        if (!v->hip_blend) {   /* rb377: unless the costume keeps DOAU's hip weights */
            /* rb394 (Matt and Gultigargar, fade tests on the bare-thighed
             * costumes: 5/10/15 then 15/20/25%): 0.25 (was 0.15, tuned on
             * aya00) */
            pw = (pw - 0.25) / (1 - 0.25);
            if (pw < 0.0) pw = 0.0;
        }
        s16 = (int)pyround(16 * pw);
        if (s16 <= 0) continue;
        if (s16 >= 16) { rot3(R2, xx + off[0], y + off[1], z + off[2], pos); rot3(R2, nx, ny, nz, nrm); }
        else { rot3(R1, xx, y, z, pos); rot3(R1, nx, ny, nz, nrm); }
        for (k = 0; k < 3; k++) round5(pos[k], key[k]);
        for (g = 0; g < ng; g++)
            if (G[g].s16 == s16 && !strcmp(G[g].key[0], key[0]) && !strcmp(G[g].key[1], key[1]) && !strcmp(G[g].key[2], key[2])) break;
        if (g == ng) {
            if (ng == cap) {
                LegGroup *n2 = (LegGroup *)amalloc(x, sizeof(LegGroup) * cap * 2);
                memcpy(n2, G, sizeof(LegGroup) * cap); G = n2; cap *= 2;
            }
            memset(&G[g], 0, sizeof G[g]);
            G[g].s16 = s16; memcpy(G[g].key, key, sizeof key);
            memcpy(G[g].pos, pos, sizeof pos); memcpy(G[g].nrm, nrm, sizeof nrm);
            ng++;
        }
        if (G[g].n == G[g].cap) {
            size_t c2 = G[g].cap ? G[g].cap * 2 : 8;
            uint32_t *o2 = (uint32_t *)amalloc(x, 4 * c2);
            if (G[g].n) memcpy(o2, G[g].offs, 4 * G[g].n);
            G[g].offs = o2; G[g].cap = c2;
        }
        G[g].offs[G[g].n++] = (uint32_t)(32 * i);
    }
    rot3(R2, off[0], off[1], off[2], r7);
    transpose3(R2, T2);
    matmul3(R1, T2, B);
    /* sorted(groups, key=(s16 != 16, s16)), stable */
    order = (size_t *)amalloc(x, sizeof(size_t) * (ng ? ng : 1));
    for (i = 0; i < ng; i++) {
        size_t j = i;
        int ki0 = G[i].s16 != 16, ki1 = G[i].s16;
        while (j > 0) {
            int kj0 = G[order[j - 1]].s16 != 16, kj1 = G[order[j - 1]].s16;
            if (kj0 > ki0 || (kj0 == ki0 && kj1 > ki1)) { order[j] = order[j - 1]; j--; } else break;
        }
        order[j] = i;
    }
    for (r = 0; r < 3; r++) {
        for (cc = 0; cc < 3; cc++) bf32(x, &M, cc == r ? 1.0 : 0.0);
        bf32(x, &M, 0.0);
        for (cc = 0; cc < 3; cc++) bf32(x, &M, B[r][cc]);
        bf32(x, &M, 0.0);
    }
    {
        const double *pts[4] = { r6, r7, r7, r6 };
        for (r = 0; r < 4; r++) { for (cc = 0; cc < 3; cc++) bf32(x, &M, pts[r][cc]); bf32(x, &M, 1.0); }
    }
    for (i = 0; i < ng; i++) {
        LegGroup *g = &G[order[i]];
        size_t k;
        for (cc = 0; cc < 3; cc++) bf32(x, &M, g->pos[cc]);
        bf32(x, &M, 1.0);
        for (cc = 0; cc < 3; cc++) bf32(x, &M, g->nrm[cc]);
        bf32(x, &M, 0.0);
        if (g->s16 != cur) {
            if (cur != -1) bu32(x, &A, 0xFFFFFFFFu);
            bu32(x, &A, (uint32_t)g->s16); cur = g->s16;
        }
        for (k = 0; k < g->n; k++) bu32(x, &A, g->offs[k]);
        bu32(x, &A, 0xFFFFFFFFu);
    }
    bu32(x, &A, 0xFFFFFFFFu); bu32(x, &A, 0);
    memset(body, 0, sizeof *body);
    bu32(x, body, (uint32_t)(0x10 + M.n)); bu32(x, body, 0x10);
    bu32(x, body, (uint32_t)obj | (uint32_t)b1 << 8 | (uint32_t)b2 << 16 | 1u << 24); bu32(x, body, 0);
    bput(x, body, M.p, M.n); bput(x, body, A.p, A.n);
    *ngroups = (int)ng;
}

/* ── build XPR ──────────────────────────────────────────────────────────── */
typedef struct { Mat m; const uint8_t *s; } NewMat;
typedef struct { NewMat *p; size_t n, cap; } NewMats;
static void nm_push(Ctx *x, NewMats *v, const Mat *m, const uint8_t *s)
{
    if (v->n == v->cap) {
        size_t cap = v->cap ? v->cap * 2 : 16;
        NewMat *p = (NewMat *)amalloc(x, sizeof(NewMat) * cap);
        if (v->n) memcpy(p, v->p, sizeof(NewMat) * v->n);
        v->p = p; v->cap = cap;
    }
    v->p[v->n].m = *m; v->p[v->n].s = s; v->n++;
}
typedef struct { uint16_t *p; size_t n, cap; } IdxV;
static void iv_push(Ctx *x, IdxV *v, uint16_t k)
{
    if (v->n == v->cap) {
        size_t cap = v->cap ? v->cap * 2 : 256;
        uint16_t *p = (uint16_t *)amalloc(x, 2 * cap);
        if (v->n) memcpy(p, v->p, 2 * v->n);
        v->p = p; v->cap = cap;
    }
    v->p[v->n++] = k;
}
static void glow_push(Conv *v, uint32_t o)
{
    if (v->nglow == v->capglow) {
        size_t cap = v->capglow ? v->capglow * 2 : 16;
        uint32_t *p = (uint32_t *)amalloc(v->c, 4 * cap);
        if (v->nglow) memcpy(p, v->glow_offs, 4 * v->nglow);
        v->glow_offs = p; v->capglow = cap;
    }
    v->glow_offs[v->nglow++] = o;
}

/* strips_for: up to 16 strips (sp, start, count) */
static int strips_for(Ctx *x, uint32_t start, uint32_t count, uint32_t stride, uint32_t out[][3], int max)
{
    uint32_t lim = 0xFFFF / stride - 2, P0, rest, s;
    int n = 0;
    if (count <= lim) { out[0][0] = stride * (count + 2); out[0][1] = start; out[0][2] = count; return 1; }
    P0 = lim;
    out[n][0] = stride * (P0 + 2); out[n][1] = start; out[n][2] = P0; n++;
    rest = count - P0 - 4; s = start + P0 + 2;
    while (rest > lim) {
        if (n >= max - 1) fail(x, "too many strips");
        out[n][0] = stride * (lim + 2); out[n][1] = s; out[n][2] = lim; n++;
        s += lim + 4; rest -= lim + 4;
    }
    if ((int32_t)rest <= 0) fail(x, "strip split");
    out[n][0] = stride * (rest + 2); out[n][1] = s; out[n][2] = rest; n++;
    return n;
}
static void sphere_union(const uint8_t a[16], const uint8_t b[16], uint8_t out[16])
{
    double ax = F32p(a), ay = F32p(a + 4), az = F32p(a + 8), ar = F32p(a + 12);
    double bx = F32p(b), by = F32p(b + 4), bz = F32p(b + 8), br = F32p(b + 12);
    double d = pow((bx - ax) * (bx - ax) + (by - ay) * (by - ay) + (bz - az) * (bz - az), 0.5);
    double r, t;
    if (d + br <= ar) { memmove(out, a, 16); return; }
    if (d + ar <= br) { memmove(out, b, 16); return; }
    r = (d + ar + br) / 2;
    t = (r - ar) / d;
    WF32p(out, ax + (bx - ax) * t); WF32p(out + 4, ay + (by - ay) * t); WF32p(out + 8, az + (bz - az) * t); WF32p(out + 12, r);
}
static int mat_key_eq(const NewMat *a, const NewMat *b)
{
    const uint8_t *ca = a->s ? a->s : a->m.cols, *cb = b->s ? b->s : b->m.cols;
    uint32_t t;
    if ((a->m.tag & 1) != (b->m.tag & 1) || a->m.cull != b->m.cull || a->m.tc != b->m.tc || a->m.glow != b->m.glow) return 0;
    if (memcmp(ca, cb, 68)) return 0;
    for (t = 0; t < a->m.tc; t++) if (memcmp(a->m.tex[t], b->m.tex[t], 16)) return 0;
    return 1;
}
static void merge_materials(Ctx *x, NewMats *mats, const uint16_t *idx, size_t nidx, NewMats *out, IdxV *new_idx)
{
    size_t *grp = (size_t *)amalloc(x, sizeof(size_t) * (mats->n ? mats->n : 1));
    size_t *order = (size_t *)amalloc(x, sizeof(size_t) * (mats->n ? mats->n : 1));
    size_t ng = 0, i, j, k;
    memset(out, 0, sizeof *out);
    memset(new_idx, 0, sizeof *new_idx);
    for (i = 0; i < mats->n; i++) {
        /* rb341, again in rollback.368: a blended material joins only the
         * material right before it. The cards are layered by draw order;
         * merging Ein's outer texture-3 layer into the fourth draw put it
         * under the cards after it, which then failed the depth test where
         * its see-through texels had written depth (the stepped strand in
         * his fringe; DOA3's kte01 draws texture 3 again last). */
        if (mats->p[i].m.tag & 1) {
            j = ng;
            if (i && grp[i - 1] == ng - 1 && mat_key_eq(&mats->p[order[ng - 1]], &mats->p[i])) j = ng - 1;
        } else
            for (j = 0; j < ng; j++) if (mat_key_eq(&mats->p[order[j]], &mats->p[i])) break;
        if (j == ng) order[ng++] = i;
        grp[i] = j;
    }
    for (j = 0; j < ng; j++) {
        IdxV seq = { 0 };
        uint8_t sphere[16];
        int have = 0;
        NewMat m2;
        for (i = 0; i < mats->n; i++) {
            const Mat *m = &mats->p[i].m;
            size_t a0 = m->start, a1 = (size_t)m->start + m->count + 2;
            if (grp[i] != j) continue;
            if (a1 > nidx) a1 = nidx;   /* idx[start:start+count+2] */
            if (a0 > a1) a0 = a1;
            if (seq.n) {
                uint16_t last = seq.p[seq.n - 1];
                if (a0 >= a1) fail(x, "empty material strip");
                iv_push(x, &seq, last); iv_push(x, &seq, idx[a0]);
                if (seq.n % 2) iv_push(x, &seq, idx[a0]);
            }
            for (k = a0; k < a1; k++) iv_push(x, &seq, idx[k]);
            if (!have) { memcpy(sphere, m->sphere, 16); have = 1; }
            else sphere_union(sphere, m->sphere, sphere);
        }
        m2 = mats->p[order[j]];
        m2.m.start = (uint32_t)new_idx->n;
        m2.m.count = (uint32_t)(seq.n - 2);
        memcpy(m2.m.sphere, sphere, 16);
        for (k = 0; k < seq.n; k++) iv_push(x, new_idx, seq.p[k]);
        nm_push(x, out, &m2.m, m2.s);
    }
}

/* rb322: an object drawn by a type-9 particle record (its u16 at +0), or the
 * quad right after it (zac02 / zac06: 12 red, 13 green): DOA3's own (zac02
 * objects 13 / 14) carry bit 0 of the record's first word and 6 at +0x20.
 * Without them DOAU's specular tint (0.1, 0, 0, power 50) was added over the
 * sprite's black background: a lit square on the antennae. */
static int fx9_sprite(const Cat *C, const Xpr *X, int obj)
{
    const uint8_t *B = C->raw.p + C->sb;
    size_t n = C->sc > C->sb ? C->sc - C->sb : 0, i;
    for (i = 0; 8 * i + 8 <= n; i++) {
        uint32_t t = (uint32_t)B[8 * i] | ((uint32_t)B[8 * i + 1] << 8) | ((uint32_t)B[8 * i + 2] << 16) | ((uint32_t)B[8 * i + 3] << 24);
        uint32_t o = (uint32_t)B[8 * i + 4] | ((uint32_t)B[8 * i + 5] << 8) | ((uint32_t)B[8 * i + 6] << 16) | ((uint32_t)B[8 * i + 7] << 24);
        int ob;
        if (t == 0xFF) break;
        if (t != 9 || o + 2 > n) continue;
        ob = B[o] | (B[o + 1] << 8);
        if (obj == ob) return 1;
        if (obj == ob + 1 && (size_t)obj < X->nobj && X->objs[obj].verts.n / 32 == 4) return 1;
    }
    return 0;
}
static uint8_t *build_xpr(Conv *v, Xpr *X, Cat *C, size_t *out_n)
{
    Ctx *x = v->c;
    size_t n = X->nobj, i, j, k;
    const uint8_t ***sh;
    NewMats *newmats;
    Buf *vbufs;
    IdxV *ibufs;
    Buf data = { 0 }, res = { 0 }, out = { 0 };
    size_t *vb_rel, tex_old = X->data.n, tex_delta;
    int *live;
    uint32_t cursor, mdl_end, dbo, nT = 0;
    Buf *blobs;
    uint32_t *obj_off;
    int nsh = 0;

    sh = (const uint8_t ***)amalloc(x, sizeof(void *) * (n ? n : 1));
    for (i = 0; i < n; i++) {
        sh[i] = (const uint8_t **)amalloc(x, sizeof(void *) * (X->objs[i].nmats ? X->objs[i].nmats : 1));
        for (j = 0; j < X->objs[i].nmats; j++) sh[i][j] = NULL;
    }
    for (k = 0; k < (size_t)C->nshaders; k++) {
        const Shader *s = &C->shaders[k];
        if (s->mode == 1) {
            if (s->obj < n && s->mat < X->objs[s->obj].nmats) { sh[s->obj][s->mat] = s->v; X->objs[s->obj].mats[s->mat].key = s->key; }
            continue;
        }
        for (i = 0; i < n; i++) {
            if (s->mode != 3 && !(i == s->obj && s->obj < n)) continue;
            for (j = 0; j < X->objs[i].nmats; j++) if (X->objs[i].mats[j].key == s->key) sh[i][j] = s->v;
        }
    }
    for (i = 0; i < n; i++) for (j = 0; j < X->objs[i].nmats; j++) nsh += sh[i][j] != NULL;
    logf_(x, "  shader records: %d, materials recolored: %d\n", C->nshaders, nsh);
    v->nglow = 0;
    if (C->has_glow) {
        int ng = 0, t;
        for (t = 0; t < C->g_ntargets; t++) {
            const GlowTarget *g = &C->g_targets[t];
            if (g->mode == 1) {
                if (g->obj < n && g->mat < X->objs[g->obj].nmats) {
                    X->objs[g->obj].mats[g->mat].key = g->key; X->objs[g->obj].mats[g->mat].glow = 1; ng++;
                }
                continue;
            }
            for (i = 0; i < n; i++) {
                if (g->mode != 3 && !(i == g->obj && g->obj < n)) continue;
                for (j = 0; j < X->objs[i].nmats; j++) if (X->objs[i].mats[j].key == g->key) { X->objs[i].mats[j].glow = 1; ng++; }
            }
        }
        logf_(x, "  animated material: %d keys, blend %d, cycle %d, %d material(s)\n", C->g_nk, C->g_interp, C->g_cycle, ng);
    }
    for (k = 0; k < (size_t)C->nshadow; k++) {
        Obj *o;
        if (C->shadow[k] >= n) fail(x, "shadow object %d", C->shadow[k]);
        o = &X->objs[C->shadow[k]];
        for (j = 0; j < o->nmats; j++) {
            Mat *m = &o->mats[j];
            static const float sc[17] = { 0, 0, 0, 1, 1, 1, 1, 1, 1, 1, 1, 0, 0, 0, 0, 0, 0 };
            if (m->tc != 0) continue;
            m->tc = 1;
            m->tex = (uint8_t (*)[16])amalloc(x, 16);
            W32p(m->tex[0], 0x888); W32p(m->tex[0] + 4, 0); W32p(m->tex[0] + 8, 5); W32p(m->tex[0] + 12, 0x400);
            memcpy(m->cols, sc, 68);
        }
    }
    newmats = (NewMats *)amalloc(x, sizeof(NewMats) * (n ? n : 1));
    vbufs = (Buf *)amalloc(x, sizeof(Buf) * (n ? n : 1));
    ibufs = (IdxV *)amalloc(x, sizeof(IdxV) * (n ? n : 1));
    for (i = 0; i < n; i++) {
        memset(&newmats[i], 0, sizeof newmats[i]);
        for (j = 0; j < X->objs[i].nmats; j++) nm_push(x, &newmats[i], &X->objs[i].mats[j], sh[i][j]);
        memset(&vbufs[i], 0, sizeof vbufs[i]);
        bput(x, &vbufs[i], X->objs[i].verts.p, X->objs[i].verts.n);
        memset(&ibufs[i], 0, sizeof ibufs[i]);
        for (k = 0; k < X->objs[i].nidx; k++) iv_push(x, &ibufs[i], X->objs[i].idx[k]);
    }
    for (k = 0; k < 2; k++) {
        int mo = C->kf_mo[k], ko = C->kf_ko[k];
        size_t base_i;
        if (!C->kf_on[k]) continue;
        base_i = ibufs[ko].n;
        for (j = 0; j < ibufs[mo].n; j++) {
            uint16_t q = ibufs[mo].p[j];
            if (q >= C->kf_n[k]) fail(x, "knee fill index");
            iv_push(x, &ibufs[ko], (uint16_t)C->kf_remap[k][q]);
        }
        for (j = 0; j < newmats[mo].n; j++) {
            Mat m2 = newmats[mo].p[j].m;
            m2.start = m2.start + (uint32_t)base_i;
            /* keep the thigh's shader record (Ayane's leggings share one
             * keyed tint with the knee; without it the filler triangles
             * drew brighter, Matt's rb286 shot) */
            nm_push(x, &newmats[ko], &m2, newmats[mo].p[j].s);
        }
        newmats[mo].n = 0;
    }
    for (k = 0; k < (size_t)C->nrigid; k++) {   /* unskinned leg pieces: into the bone's main object */
        int eo = C->rigid[k].obj, mo = C->main_[C->rigid[k].bone];
        size_t base_v = vbufs[mo].n / 32, base_i = ibufs[mo].n;
        bput(x, &vbufs[mo], X->objs[eo].verts.p, X->objs[eo].verts.n);
        for (j = 0; j < ibufs[eo].n; j++) iv_push(x, &ibufs[mo], (uint16_t)(ibufs[eo].p[j] + base_v));
        for (j = 0; j < newmats[eo].n; j++) {
            Mat m2 = newmats[eo].p[j].m;
            m2.start = m2.start + (uint32_t)base_i;
            nm_push(x, &newmats[mo], &m2, newmats[eo].p[j].s);
        }
        newmats[eo].n = 0;
        logf_(x, "  merged obj %d (%zu verts, weights dropped) into obj %d\n", eo, X->objs[eo].verts.n / 32, mo);
    }

    /* rollback.367: the head's copies of the hair cards culled, as DOA3's
     * own Ein (kte01 / kte02: cull 1). Its traces: the hair object draws
     * double-sided without depth writes, then the head's copies with depth
     * writes and back faces culled. Ours drew those copies double-sided, so
     * a card's back wrote depth over the cards behind it: card-shaped
     * patches from behind and the side. A copy: a blended material outside
     * the hair objects whose first texture a hair object's blended material
     * uses; cull 1 with DOAU's strip winding (0x900, as its culled sheets). */
    {   size_t hc = 0, o2, q2, h2, r2;
        for (o2 = 0; o2 < n; o2++) {
            if (in_hair(C, (int)o2)) continue;
            for (q2 = 0; q2 < newmats[o2].n; q2++) {
                Mat *m = &newmats[o2].p[q2].m;
                int card = 0;
                if (!(m->tag & 1) || !m->tc || m->cull) continue;
                for (h2 = 0; h2 < n && !card; h2++) {
                    if (!in_hair(C, (int)h2)) continue;
                    for (r2 = 0; r2 < newmats[h2].n && !card; r2++) {
                        const Mat *hm = &newmats[h2].p[r2].m;
                        if ((hm->tag & 1) && hm->tc && !memcmp(hm->tex[0], m->tex[0], 4)) card = 1;
                    }
                }
                if (card) { m->cull = 1; hc++; }
            }
        }
        if (hc) logf_(x, "  hair cards culled outside the hair: %zu material(s)\n", hc);
    }

    /* data block */
    for (k = 0; k < X->nres; k++) if (X->res[k].kind == 'T' && U32p(X->res[k].b + 4) < tex_old) tex_old = U32p(X->res[k].b + 4);
    for (k = 0; k < X->nres; k++) if (X->res[k].kind == 'V' && U32p(X->res[k].b + 4) >= tex_old) fail(x, "vertex data after the textures");
    vb_rel = (size_t *)amalloc(x, sizeof(size_t) * (n ? n : 1));
    live = (int *)amalloc(x, sizeof(int) * (n ? n : 1));
    for (i = 0; i < n; i++) live[i] = newmats[i].n != 0;
    for (i = 0; i < n; i++) if (live[i]) { bpad(x, &data, 0x80, 0); vb_rel[i] = data.n; bput(x, &data, vbufs[i].p, vbufs[i].n); }
    for (i = 0; i < n; i++) if (!live[i]) { bpad(x, &data, 0x80, 0); vb_rel[i] = data.n; bput(x, &data, vbufs[i].p, vbufs[i].n); }
    bpad(x, &data, 0x80, 0);
    tex_delta = data.n - tex_old;
    bput(x, &data, X->data.p + tex_old, X->data.n - tex_old);
    bpad(x, &data, 0x800, 0xAD);

    /* MDL */
    blobs = (Buf *)amalloc(x, sizeof(Buf) * (n ? n : 1));
    obj_off = (uint32_t *)amalloc(x, 4 * (n ? n : 1));
    cursor = (uint32_t)(0x28 + 4 * n + 4);
    for (i = 0; i < n; i++) {
        size_t nv = vbufs[i].n / 32;
        NewMats merged;
        IdxV idx;
        Buf mats_b = { 0 }, blob = { 0 };
        long alpha_min = -1, opaque_max = -1;
        uint32_t a, b, ib_off;
        uint8_t oh[0x60];
        int sprite = fx9_sprite(C, X, (int)i);
        if (sprite) logf_(x, "  obj %d: particle sprite material (DOA3's zac02 flags)\n", (int)i);
        merge_materials(x, &newmats[i], ibufs[i].p, ibufs[i].n, &merged, &idx);
        newmats[i] = merged;
        for (j = 0; j < merged.n; j++) {
            const Mat *m = &merged.p[j].m;
            const uint8_t *s = merged.p[j].s;
            uint32_t stride = m->stride ? m->stride : 0x20, st5[64][3], wnd = m->cull ? 0x900u : 0u, flags0, alpha;
            int ns = strips_for(x, m->start, m->count, stride, st5, 64), q;
            Buf rec = { 0 };
            alpha = m->tag & 1;
            flags0 = (alpha ? 1u : 0u) | (in_hair(C, (int)i) ? 0x20000u : 0u);
            bu32(x, &rec, sprite ? 0x80000001u : 0x80000000u); bu32(x, &rec, 0);
            bu32(x, &rec, flags0); bu32(x, &rec, (uint32_t)m->cull);
            bput(x, &rec, m->sphere, 16); bu32(x, &rec, sprite ? 6u : 0u);
            bput(x, &rec, s ? s : m->cols, 68);
            bu32(x, &rec, m->tc);
            for (q = 0; q < (int)m->tc; q++) bput(x, &rec, m->tex[q], 16);
            bu32(x, &rec, (uint32_t)ns); bu32(x, &rec, 0);
            for (q = 0; q < ns; q++) { bu16(x, &rec, st5[q][0]); bu16(x, &rec, 0); bu32(x, &rec, st5[q][1]); bu32(x, &rec, st5[q][2]); bu32(x, &rec, wnd); }
            W32p(rec.p + 4, (uint32_t)(rec.n / 4));
            if (m->glow) glow_push(v, cursor + 0x60 + (uint32_t)mats_b.n + 0x24);
            bput(x, &mats_b, rec.p, rec.n);
            if (ns) {
                size_t u0 = st5[0][1], u1 = u0, t;
                for (q = 0; q < ns; q++) u1 += st5[q][2] + 2;
                if (u1 > idx.n) u1 = idx.n;
                for (t = u0; t < u1; t++) {
                    long w = idx.p[t];
                    if (alpha) { if (alpha_min < 0 || w < alpha_min) alpha_min = w; }
                    else if (w > opaque_max) opaque_max = w;
                }
            }
        }
        if (alpha_min >= 0 && opaque_max < alpha_min) { a = (uint32_t)alpha_min; b = (uint32_t)(nv - (size_t)alpha_min); }
        else { a = (uint32_t)nv; b = 0; }
        ib_off = cursor + 0x60 + (uint32_t)mats_b.n + 8;
        memset(oh, 0, sizeof oh);
        memcpy(oh, "OBJ\0", 4);
        W16p(oh + 0xC, a); W16p(oh + 0xE, b);
        W32p(oh + 0x10, (uint32_t)nv); W32p(oh + 0x14, 0); W32p(oh + 0x18, (uint32_t)idx.n); W32p(oh + 0x1C, ib_off);
        memcpy(oh + 0x50, X->objs[i].sphere, 16);
        bput(x, &blob, oh, 0x60);
        bput(x, &blob, mats_b.p, mats_b.n);
        bfill(x, &blob, 0, 8);
        for (k = 0; k < idx.n; k++) bu16(x, &blob, idx.p[k]);
        bpad(x, &blob, 4, 0);
        obj_off[i] = cursor;
        blobs[i] = blob;
        cursor += (uint32_t)blob.n;
    }
    mdl_end = cursor;
    {
        size_t vi = 0;
        for (k = 0; k < X->nres; k++) {
            uint8_t b[20];
            if (X->res[k].kind == 'V') {
                memcpy(b, X->res[k].b, 12);
                if (vi >= n) fail(x, "more vertex buffers than objects");
                W32p(b + 4, (uint32_t)vb_rel[vi]); vi++;
                bput(x, &res, b, 12);
            } else {
                memcpy(b, X->res[k].b, 20);
                W32p(b + 4, (uint32_t)(U32p(b + 4) + tex_delta));
                bput(x, &res, b, 20);
                nT++;
            }
        }
        bu32(x, &res, 0xFFFFFFFFu);
        if (vi != n) fail(x, "vertex buffers do not match the objects");
    }
    dbo = (uint32_t)((mdl_end + res.n + 0x7FF) & ~(size_t)0x7FF);
    for (i = 0; i < n; i++) W32p(blobs[i].p + 0x14, dbo + (uint32_t)vb_rel[i]);
    v->obj_hdr = (uint32_t *)amalloc(x, 4 * (n ? n : 1));
    v->obj_vb = (uint32_t *)amalloc(x, 4 * (n ? n : 1));
    {   uint32_t *wp = (uint32_t *)amalloc(x, 4 * (n ? n : 1));
        for (i = 0; i < n; i++) { v->obj_hdr[i] = obj_off[i]; v->obj_vb[i] = dbo + (uint32_t)vb_rel[i]; wp[i] = X->objs[i].wpv; }
        v->src_wpv = wp;
    }
    v->nobj_l = n;
    bu32(x, &out, 0x30525058u); bu32(x, &out, 0); bu32(x, &out, dbo); bu32(x, &out, 0x80000000u);
    bu32(x, &out, mdl_end - 0x14); bu32(x, &out, 0x004C444Du); bu32(x, &out, (uint32_t)n); bu32(x, &out, nT);
    bu32(x, &out, 0); bu32(x, &out, (uint32_t)n);
    for (i = 0; i < n; i++) bu32(x, &out, obj_off[i]);
    bu32(x, &out, 0);
    for (i = 0; i < n; i++) bput(x, &out, blobs[i].p, blobs[i].n);
    if (out.n != mdl_end) fail(x, "xpr layout");
    bput(x, &out, res.p, res.n);
    bpad(x, &out, 0x800, 0xAD);
    if (out.n != dbo) fail(x, "xpr data offset");
    bput(x, &out, data.p, data.n);
    W32p(out.p + 4, (uint32_t)out.n);
    if (out.n > 0x200000) logf_(x, "  WARNING: XPR is %zu bytes, over the 2 MiB character buffer\n", out.n);
    *out_n = out.n;
    return out.p;
}

/* ── morphs (section C) ─────────────────────────────────────────────────── */
static int q16(double val)
{
    double r = pyround(val * 32767);
    if (r > 32767) r = 32767;
    if (r < -32767) r = -32767;
    return (int)r;
}
typedef struct { int n; int *data; } Tgt;   /* per vertex: 3 ints */
/* enc_channel: vidx[nv]; base[nv*3]; targets[nt][nv*3] (unclamped deltas) */
static void enc_channel(Ctx *x, const int *vidx, size_t nv, const int *base, int **targets, int nt, Buf *out, int *ngroups)
{
    size_t *gid = (size_t *)amalloc(x, sizeof(size_t) * (nv ? nv : 1));
    size_t *rep = (size_t *)amalloc(x, sizeof(size_t) * (nv ? nv : 1));
    size_t ng = 0, i, g, w = (size_t)(3 * (1 + nt));
    int *keys = (int *)amalloc(x, sizeof(int) * w * (nv ? nv : 1));
    Buf L = { 0 };
    uint32_t offs0, off;
    int j;
    size_t hcap = 16, hs, *slot, *cnt, *first, *last, *nxt;
    /* 2.0.1.15: the groups (in first-seen order) are found through a hash
     * of the key, and each group's vertices through a list (both were
     * scans: of every group so far, of every vertex per group) */
    while (hcap < 2 * nv) hcap *= 2;
    slot = (size_t *)amalloc(x, sizeof(size_t) * hcap);
    for (hs = 0; hs < hcap; hs++) slot[hs] = (size_t)-1;
    for (i = 0; i < nv; i++) {
        int *k = keys + w * i, t;
        uint32_t h = 0x811C9DC5u;
        for (t = 0; t < 3; t++) k[t] = base[3 * i + t];
        for (j = 0; j < nt; j++)
            for (t = 0; t < 3; t++) {
                int val = targets[j][3 * i + t];
                k[3 + 3 * j + t] = val > 32767 ? 32767 : val < -32767 ? -32767 : val;
            }
        for (g = 0; g < w; g++) { h ^= (uint32_t)k[g]; h *= 0x01000193u; }
        for (hs = h & (hcap - 1);; hs = (hs + 1) & (hcap - 1)) {
            if (slot[hs] == (size_t)-1) { slot[hs] = ng; rep[ng] = i; g = ng++; break; }
            if (!memcmp(keys + w * rep[slot[hs]], k, sizeof(int) * w)) { g = slot[hs]; break; }
        }
        gid[i] = g;
    }
    cnt = (size_t *)amalloc(x, sizeof(size_t) * (ng ? ng : 1));
    first = (size_t *)amalloc(x, sizeof(size_t) * (ng ? ng : 1));
    last = (size_t *)amalloc(x, sizeof(size_t) * (ng ? ng : 1));
    nxt = (size_t *)amalloc(x, sizeof(size_t) * (nv ? nv : 1));
    for (g = 0; g < ng; g++) cnt[g] = 0;
    for (i = 0; i < nv; i++) {
        g = gid[i];
        nxt[i] = (size_t)-1;
        if (cnt[g]++) nxt[last[g]] = i; else first[g] = i;
        last[g] = i;
    }
    for (g = 0; g < ng; g++) {
        bu16(x, &L, (unsigned)cnt[g]);
        for (i = first[g]; i != (size_t)-1; i = nxt[i]) bu16(x, &L, (unsigned)vidx[i]);
    }
    bu16(x, &L, 0);
    memset(out, 0, sizeof *out);
    bu32(x, out, (uint32_t)nt);
    offs0 = (uint32_t)(4 * (2 + nt + 1));
    bu32(x, out, offs0);
    off = offs0 + (uint32_t)L.n;
    bu32(x, out, off);
    for (j = 0; j < nt; j++) { off += (uint32_t)(6 * ng); bu32(x, out, off); }
    bput(x, out, L.p, L.n);
    for (j = 0; j <= nt; j++)
        for (g = 0; g < ng; g++) {
            const int *k = keys + w * rep[g] + 3 * j;
            bu16(x, out, (unsigned)(k[0] & 0xFFFF)); bu16(x, out, (unsigned)(k[1] & 0xFFFF)); bu16(x, out, (unsigned)(k[2] & 0xFFFF));
        }
    *ngroups = (int)ng;
}

typedef struct { int ok, n; size_t G; int16_t *base; int16_t **t; } RefChan;
/* DOA3 aya00's LNK table 2 (morph parameters), for a reference costume
 * without one: DOA3's Hitomi costume 00 has no LNK at all (doau2doa3.py
 * DOA3_AYA_LNK_T2, its fallback) */
static const uint8_t kAyaLnkT2[856] = {
    0x05,0x00,0x00,0x00,0x18,0x00,0x00,0x00,0x80,0x00,0x00,0x00,0xe8,0x00,0x00,0x00,0x18,0x02,0x00,0x00,
    0x48,0x03,0x00,0x00,0x03,0x00,0x00,0x00,0x18,0x00,0x00,0x00,0x03,0x00,0x00,0x00,0x00,0x00,0x00,0x00,
    0xff,0xff,0xff,0xff,0xff,0xff,0xff,0xff,0xff,0xff,0xff,0xff,0xff,0xff,0xff,0xff,0xff,0xff,0xff,0xff,
    0xff,0xff,0xff,0xff,0x01,0x00,0x00,0x00,0x02,0x00,0x00,0x00,0xff,0xff,0xff,0xff,0xff,0xff,0xff,0xff,
    0xff,0xff,0xff,0xff,0xff,0xff,0xff,0xff,0xff,0xff,0xff,0xff,0xff,0xff,0xff,0xff,0xff,0xff,0xff,0xff,
    0xff,0xff,0xff,0xff,0xff,0xff,0xff,0xff,0xff,0xff,0xff,0xff,0xff,0xff,0xff,0xff,0xff,0xff,0xff,0xff,
    0xff,0xff,0xff,0xff,0xff,0xff,0xff,0xff,0x05,0x00,0x00,0x00,0x18,0x00,0x00,0x00,0x05,0x00,0x00,0x00,
    0xff,0xff,0xff,0xff,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x03,0x00,0x00,0x00,0x01,0x00,0x00,0x00,
    0x02,0x00,0x00,0x00,0x04,0x00,0x00,0x00,0xff,0xff,0xff,0xff,0xff,0xff,0xff,0xff,0xff,0xff,0xff,0xff,
    0xff,0xff,0xff,0xff,0xff,0xff,0xff,0xff,0xff,0xff,0xff,0xff,0xff,0xff,0xff,0xff,0xff,0xff,0xff,0xff,
    0xff,0xff,0xff,0xff,0xff,0xff,0xff,0xff,0xff,0xff,0xff,0xff,0xff,0xff,0xff,0xff,0xff,0xff,0xff,0xff,
    0xff,0xff,0xff,0xff,0xff,0xff,0xff,0xff,0xff,0xff,0xff,0xff,0x0c,0x00,0x00,0x00,0x1c,0x00,0x00,0x00,
    0x00,0x00,0x00,0x00,0xe8,0x00,0x00,0x00,0x03,0x00,0x00,0x00,0xe8,0x00,0x00,0x00,0x00,0x00,0x00,0x00,
    0xf4,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0xf4,0x00,0x00,0x00,0x03,0x00,0x00,0x00,0xf4,0x00,0x00,0x00,
    0x00,0x00,0x00,0x00,0x00,0x01,0x00,0x00,0x03,0x00,0x00,0x00,0x00,0x01,0x00,0x00,0x00,0x00,0x00,0x00,
    0x0c,0x01,0x00,0x00,0x00,0x00,0x00,0x00,0x0c,0x01,0x00,0x00,0x00,0x00,0x00,0x00,0x0c,0x01,0x00,0x00,
    0x01,0x00,0x00,0x00,0x0c,0x01,0x00,0x00,0x02,0x00,0x00,0x00,0x10,0x01,0x00,0x00,0x00,0x00,0x00,0x00,
    0x18,0x01,0x00,0x00,0x02,0x00,0x00,0x00,0x18,0x01,0x00,0x00,0x00,0x00,0x00,0x00,0x20,0x01,0x00,0x00,
    0x00,0x00,0x00,0x00,0x20,0x01,0x00,0x00,0x03,0x00,0x00,0x00,0x20,0x01,0x00,0x00,0x00,0x00,0x00,0x00,
    0x2c,0x01,0x00,0x00,0x00,0x00,0x00,0x00,0x2c,0x01,0x00,0x00,0x00,0x00,0x00,0x00,0x2c,0x01,0x00,0x00,
    0x00,0x00,0x00,0x00,0x2c,0x01,0x00,0x00,0x00,0x00,0x00,0x00,0x2c,0x01,0x00,0x00,0x00,0x00,0x00,0x00,
    0x2c,0x01,0x00,0x00,0x00,0x00,0x00,0x00,0x2c,0x01,0x00,0x00,0x00,0x00,0x00,0x00,0x2c,0x01,0x00,0x00,
    0x00,0x00,0x00,0x00,0x2c,0x01,0x00,0x00,0x00,0x00,0x00,0x00,0x2c,0x01,0x00,0x00,0x01,0x00,0x00,0x00,
    0x2c,0x01,0x00,0x00,0x00,0x00,0x00,0x00,0x01,0x00,0x00,0x00,0x02,0x00,0x00,0x00,0x03,0x00,0x00,0x00,
    0x04,0x00,0x00,0x00,0x05,0x00,0x00,0x00,0x03,0x00,0x00,0x00,0x04,0x00,0x00,0x00,0x05,0x00,0x00,0x00,
    0x06,0x00,0x00,0x00,0x07,0x00,0x00,0x00,0x08,0x00,0x00,0x00,0x07,0x00,0x00,0x00,0x08,0x00,0x00,0x00,
    0x09,0x00,0x00,0x00,0x0a,0x00,0x00,0x00,0x0b,0x00,0x00,0x00,0x03,0x00,0x00,0x00,0x0c,0x00,0x00,0x00,
    0x1c,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0xe8,0x00,0x00,0x00,0x03,0x00,0x00,0x00,0xe8,0x00,0x00,0x00,
    0x00,0x00,0x00,0x00,0xf4,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0xf4,0x00,0x00,0x00,0x03,0x00,0x00,0x00,
    0xf4,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x01,0x00,0x00,0x03,0x00,0x00,0x00,0x00,0x01,0x00,0x00,
    0x00,0x00,0x00,0x00,0x0c,0x01,0x00,0x00,0x00,0x00,0x00,0x00,0x0c,0x01,0x00,0x00,0x00,0x00,0x00,0x00,
    0x0c,0x01,0x00,0x00,0x01,0x00,0x00,0x00,0x0c,0x01,0x00,0x00,0x02,0x00,0x00,0x00,0x10,0x01,0x00,0x00,
    0x00,0x00,0x00,0x00,0x18,0x01,0x00,0x00,0x02,0x00,0x00,0x00,0x18,0x01,0x00,0x00,0x00,0x00,0x00,0x00,
    0x20,0x01,0x00,0x00,0x00,0x00,0x00,0x00,0x20,0x01,0x00,0x00,0x03,0x00,0x00,0x00,0x20,0x01,0x00,0x00,
    0x00,0x00,0x00,0x00,0x2c,0x01,0x00,0x00,0x00,0x00,0x00,0x00,0x2c,0x01,0x00,0x00,0x00,0x00,0x00,0x00,
    0x2c,0x01,0x00,0x00,0x00,0x00,0x00,0x00,0x2c,0x01,0x00,0x00,0x00,0x00,0x00,0x00,0x2c,0x01,0x00,0x00,
    0x00,0x00,0x00,0x00,0x2c,0x01,0x00,0x00,0x00,0x00,0x00,0x00,0x2c,0x01,0x00,0x00,0x00,0x00,0x00,0x00,
    0x2c,0x01,0x00,0x00,0x00,0x00,0x00,0x00,0x2c,0x01,0x00,0x00,0x00,0x00,0x00,0x00,0x2c,0x01,0x00,0x00,
    0x01,0x00,0x00,0x00,0x2c,0x01,0x00,0x00,0x00,0x00,0x00,0x00,0x01,0x00,0x00,0x00,0x02,0x00,0x00,0x00,
    0x03,0x00,0x00,0x00,0x04,0x00,0x00,0x00,0x05,0x00,0x00,0x00,0x03,0x00,0x00,0x00,0x04,0x00,0x00,0x00,
    0x05,0x00,0x00,0x00,0x06,0x00,0x00,0x00,0x07,0x00,0x00,0x00,0x08,0x00,0x00,0x00,0x07,0x00,0x00,0x00,
    0x08,0x00,0x00,0x00,0x09,0x00,0x00,0x00,0x0a,0x00,0x00,0x00,0x0b,0x00,0x00,0x00,0x03,0x00,0x00,0x00,
    0x6f,0x12,0x03,0x3e,0x9a,0x99,0x59,0x3f,0x00,0x00,0xa0,0x41,0x00,0x00,0x80,0x3e,
};
static void read_lnk(Conv *v, RefChan ch[9], Blob *t2)
{
    Ctx *x = v->c;
    Blob d = v->ref, C, T;
    uint32_t h3, h4, i, nt;
    memset(ch, 0, sizeof(RefChan) * 9);
    t2->p = NULL; t2->n = 0;
    if (!d.p) return;
    {   /* DOA3's CAT header is obfuscated unless word 1 is 0x14: key = word 0
         * >> 5, then key = key * 5 / 7 after each word */
        uint32_t w[5], key, k;
        for (k = 0; k < 5; k++) w[k] = U32(x, &d, 4 * k);
        key = w[1] == 0x14 ? 0 : w[0] >> 5;
        for (k = 1; k < 5; k++) { w[k] ^= key; key = (uint32_t)(((uint64_t)key * 5 & 0xFFFFFFFFu) / 7); }
        h3 = w[3]; h4 = w[4];
    }
    if (h3 > h4 || h4 > d.n) fail(x, "reference cat");
    C.p = d.p + h3; C.n = h4 - h3;
    if (C.n < 0x18 || memcmp(C.p, "LNK\0", 4)) return;
    if (U32(x, &C, 0x10) > C.n) fail(x, "reference morphs");
    T.p = C.p + U32(x, &C, 0x10); T.n = C.n - U32(x, &C, 0x10);
    if (U32(x, &C, 8) >= 2) {
        uint32_t o = U32(x, &C, 0x14);
        if (o > C.n) fail(x, "reference morphs");
        t2->p = C.p + o; t2->n = C.n - o;
    }
    nt = U32(x, &T, 0);
    for (i = 0; i < nt && i < 9; i++) {
        int32_t o = (int32_t)U32(x, &T, 4 + 4 * i);
        Blob cb;
        uint32_t n, p, k, offs[40];
        size_t G = 0, g;
        if (o < 0) continue;
        if ((uint32_t)o > T.n) fail(x, "reference channel");
        cb.p = T.p + o; cb.n = T.n - (uint32_t)o;
        n = U32(x, &cb, 0);
        if (n > 32) fail(x, "reference channel targets");
        for (k = 0; k < n + 2; k++) offs[k] = U32(x, &cb, 4 + 4 * k);
        p = offs[0];
        for (;;) {
            uint32_t kk = U16(x, &cb, p);
            p += 2;
            if (kk == 0) break;
            G++; p += 2 * kk;
        }
        ch[i].ok = 1; ch[i].n = (int)n; ch[i].G = G;
        ch[i].base = (int16_t *)amalloc(x, 6 * (G ? G : 1));
        ch[i].t = (int16_t **)amalloc(x, sizeof(int16_t *) * (n ? n : 1));
        for (g = 0; g < 3 * G; g++) ch[i].base[g] = (int16_t)U16(x, &cb, offs[1] + 2 * g);
        for (k = 0; k < n; k++) {
            ch[i].t[k] = (int16_t *)amalloc(x, 6 * (G ? G : 1));
            for (g = 0; g < 3 * G; g++) ch[i].t[k][g] = (int16_t)U16(x, &cb, offs[2 + k] + 2 * g);
        }
    }
}

typedef struct { uint32_t cnt, obj, nv, xx, lst, idx, d2; uint32_t *targets; } ApvEnt;

/* rb415 (Matt: Lei Fang's finger wag, her 2nd story cutscene against Jann
 * Lee). DOA3 Lei's hand poses 11 and 12 are a fist with the index finger out;
 * DOA2U Lei's 11 hand poses have no such pose (the nearest were fists). The
 * pose is built from DOAU pose 1 (fist) and the index finger of pose 5 (open),
 * as picked with Matt over test costumes (doau2doa3.py --hand-pose=i1:5
 * --hand-knuckle=0.045 --hand-rings=1 --hand-comp --hand-attach
 * --hand-back=14 --hand-up=3; DOAU_NOTES.md):
 *  - the finger: the DOAU vertices nearest the DOA3 pose's extended part
 *    (its last 5 cm along the hand) give a band across the fingers and a
 *    knuckle line (their nearest point back 4.5 cm); past the line + 1.3 cm
 *    the hand mesh falls into separate pieces, and the finger is the piece
 *    holding most of the band; the knuckle row takes the share of the
 *    pieces it joins, one ring around it is smoothed;
 *  - the finger keeps pose 5's direction, moved 14 mm back along itself
 *    and 3 mm toward the back of the hand (away from where the fist's own
 *    finger curls);
 *  - normals: the same weights between the two poses' normals.
 * Positions [3 * nv] and normals [3 * nn] are returned, or NULLs. */
static void hand_point_pose(Conv *v, const RefChan *R, int k, const Obj *ob, const int *vidx, size_t nv,
                            const int *nidx, size_t nn, const Blob *Cb, uint32_t f4, double sx, double **out_p, double **out_n)
{
    Ctx *x = v->c;
    const int Fi = 1, Oi = 5;
    double sg, mx, z0 = 0, z1 = 0, x0 = 0, *xs, *w, *w2, tK0[3] = { 0, 0, 0 }, ax[3], dn[3], tK[3], cm[3] = { 0, 0, 0 }, l;
    double *P, *Nm;
    size_t g, q, r, *sv, nsv = 0, i;
    int *qof, maxvb = 0, *comp, nc = 0, best = 0, *ring, *deg, **adj, *stk, it, a, nK = 0, nfm = 0, fmax = -1;
    uint8_t *reg, *seen;
    size_t *cnt;
    double base_x = 0;
    *out_p = *out_n = NULL;
    if (!R->ok || k >= R->n || !nv || !R->G) return;
#define FP(kk, qq, aa) ((aa) == 0 ? sx * F32(x, Cb, U32(x, Cb, f4 + 8 * (kk)) + 12 * (qq)) : F32(x, Cb, U32(x, Cb, f4 + 8 * (kk)) + 12 * (qq) + 4 * (aa)))
#define FN(kk, qq, aa) ((aa) == 0 ? sx * F32(x, Cb, U32(x, Cb, f4 + 8 * (kk) + 4) + 12 * (qq)) : F32(x, Cb, U32(x, Cb, f4 + 8 * (kk) + 4) + 12 * (qq) + 4 * (aa)))
    for (g = 0; g < R->G; g++) base_x += R->base[3 * g] / 32767.0;
    sg = base_x / (double)R->G > 0 ? 1.0 : -1.0;   /* the right hand runs along -x */
    mx = -1e30;
    for (g = 0; g < R->G; g++) {
        double rx = sg * (R->base[3 * g] / 32767.0 + R->t[k][3 * g] / 32767.0);
        if (rx > mx) mx = rx;
    }
    sv = (size_t *)amalloc(x, sizeof(size_t) * R->G);
    seen = (uint8_t *)amalloc(x, nv);
    memset(seen, 0, nv);
    for (g = 0; g < R->G; g++) {
        double rx = sg * (R->base[3 * g] / 32767.0 + R->t[k][3 * g] / 32767.0), bd = 0;
        size_t bq = 0;
        if (!(rx > mx - 0.05)) continue;
        for (q = 0; q < nv; q++) {
            double dd[3];
            for (a = 0; a < 3; a++) dd[a] = R->base[3 * g + a] / 32767.0 - FP(0, q, a);
            if (q == 0 || np_sq3(dd) < bd) { bd = np_sq3(dd); bq = q; }
        }
        if (!seen[bq]) { seen[bq] = 1; sv[nsv++] = bq; }
    }
    if (!nsv) return;
    for (i = 0; i < nsv; i++) {
        double z = FP(0, sv[i], 2), xx = sg * FP(0, sv[i], 0);
        if (i == 0 || z < z0) z0 = z;
        if (i == 0 || z > z1) z1 = z;
        if (i == 0 || xx < x0) x0 = xx;
    }
    z0 -= 0.008; z1 += 0.008; x0 -= 0.045;
    xs = (double *)amalloc(x, sizeof(double) * nv);
    w = (double *)amalloc(x, sizeof(double) * nv);
    w2 = (double *)amalloc(x, sizeof(double) * nv);
    for (q = 0; q < nv; q++) {
        double z = FP(0, q, 2), c;
        xs[q] = sg * FP(0, q, 0);
        c = (xs[q] - x0) / 0.01; c = c < 0 ? 0 : c > 1 ? 1 : c;
        w[q] = (z > z0 && z < z1 && xs[q] > x0) ? c : 0.0;
    }
    /* neighbors over the hand mesh's triangles (each material one strip) */
    for (q = 0; q < nv; q++) if (vidx[q] > maxvb) maxvb = vidx[q];
    qof = (int *)amalloc(x, sizeof(int) * ((size_t)maxvb + 1));
    for (i = 0; i <= (size_t)maxvb; i++) qof[i] = -1;
    for (q = 0; q < nv; q++) if (vidx[q] >= 0) qof[vidx[q]] = (int)q;
    deg = (int *)amalloc(x, sizeof(int) * nv);
    adj = (int **)amalloc(x, sizeof(int *) * nv);
    for (q = 0; q < nv; q++) { deg[q] = 0; adj[q] = (int *)amalloc(x, sizeof(int) * 64); }
    for (i = 0; i < ob->nmats; i++) {
        size_t s0 = ob->mats[i].start, s1 = s0 + ob->mats[i].count + 2, t;
        if (s1 > ob->nidx) s1 = ob->nidx;
        for (t = s0; t + 2 < s1; t++) {
            int tri[3], u, u2, ok = 1;
            for (u = 0; u < 3; u++) {
                int vb = ob->idx[t + u];
                tri[u] = vb <= maxvb ? qof[vb] : -1;
                if (tri[u] < 0) ok = 0;
            }
            if (!ok || tri[0] == tri[1] || tri[1] == tri[2] || tri[0] == tri[2]) continue;
            for (u = 0; u < 3; u++)
                for (u2 = 0; u2 < 3; u2++) {
                    int p0 = tri[u], p1 = tri[u2], h, dup = 0;
                    if (p0 == p1) continue;
                    for (h = 0; h < deg[p0]; h++) if (adj[p0][h] == p1) { dup = 1; break; }
                    if (dup) continue;
                    if (deg[p0] >= 64) fail(x, "hand mesh neighbors");
                    adj[p0][deg[p0]++] = p1;
                }
        }
    }
    for (q = 0; q < nv; q++) {   /* ascending, as doau2doa3.py sorts them */
        int h, h2;
        for (h = 1; h < deg[q]; h++) for (h2 = h; h2 > 0 && adj[q][h2 - 1] > adj[q][h2]; h2--) { int t = adj[q][h2]; adj[q][h2] = adj[q][h2 - 1]; adj[q][h2 - 1] = t; }
    }
    /* the finger past the knuckle: the connected piece holding most of the band */
    reg = (uint8_t *)amalloc(x, nv);
    comp = (int *)amalloc(x, sizeof(int) * nv);
    stk = (int *)amalloc(x, sizeof(int) * nv);
    for (q = 0; q < nv; q++) { reg[q] = xs[q] > x0 + 0.013; comp[q] = -1; }
    for (q = 0; q < nv; q++) {
        int sp = 0;
        if (!reg[q] || comp[q] >= 0) continue;
        stk[sp++] = (int)q; comp[q] = nc;
        while (sp) {
            int u = stk[--sp], h;
            for (h = 0; h < deg[u]; h++) { int vv = adj[u][h]; if (reg[vv] && comp[vv] < 0) { comp[vv] = nc; stk[sp++] = vv; } }
        }
        nc++;
    }
    if (!nc) return;
    cnt = (size_t *)amalloc(x, sizeof(size_t) * (size_t)nc);
    for (i = 0; i < (size_t)nc; i++) cnt[i] = 0;
    for (q = 0; q < nv; q++) if (reg[q] && w[q] > 0.5) cnt[comp[q]]++;
    for (i = 1; i < (size_t)nc; i++) if (cnt[i] > cnt[best]) best = (int)i;
    for (q = 0; q < nv; q++) if (reg[q]) w[q] = comp[q] == best ? 1.0 : 0.0;
    /* the knuckle row: the share of the pieces it joins */
    for (q = 0; q < nv; q++) {
        int h, nI = 0, nO = 0;
        if (reg[q] || !(xs[q] > x0 - 0.01)) continue;
        for (h = 0; h < deg[q]; h++) { int vv = adj[q][h]; if (reg[vv]) { if (w[vv] >= 0.999) nI++; else nO++; } }
        if (nI + nO) w[q] = (double)nI / (double)(nI + nO) * (nI ? (w[q] + 0.5 < 1.0 ? w[q] + 0.5 : 1.0) : 1.0);
    }
    /* one ring around the finger, by the knuckle: the mean of its neighbors */
    ring = (int *)amalloc(x, sizeof(int) * nv);
    for (q = 0; q < nv; q++) ring[q] = w[q] >= 0.999 ? 0 : 99;
    for (q = 0; q < nv; q++) {
        int h;
        if (ring[q] != 0) continue;
        for (h = 0; h < deg[q]; h++) if (ring[adj[q][h]] > 1) ring[adj[q][h]] = 1;
    }
    for (it = 0; it < 60; it++) {
        for (q = 0; q < nv; q++) w2[q] = w[q];
        for (q = 0; q < nv; q++) {
            int h;
            double sm = 0;
            if (ring[q] != 1 || !(xs[q] <= x0 + 0.013) || !deg[q]) continue;
            for (h = 0; h < deg[q]; h++) sm += w[adj[q][h]];
            w2[q] = sm / deg[q];
        }
        for (q = 0; q < nv; q++) w[q] = w2[q];
    }
    /* the joint: knuckle-row vertices joined to the finger (fist - open) */
    for (q = 0; q < nv; q++) {
        int h, j = 0;
        if (reg[q]) continue;
        for (h = 0; h < deg[q]; h++) if (reg[adj[q][h]] && w[adj[q][h]] >= 0.999) { j = 1; break; }
        if (!j) continue;
        for (a = 0; a < 3; a++) tK0[a] += FP(Fi, q, a) - FP(Oi, q, a);
        nK++;
    }
    if (nK) for (a = 0; a < 3; a++) tK0[a] /= nK;
    for (q = 0; q < nv; q++) {
        if (!(w[q] >= 0.999)) continue;
        for (a = 0; a < 3; a++) cm[a] += FP(Oi, q, a);
        nfm++;
        if (fmax < 0 || xs[q] > xs[fmax]) fmax = (int)q;
    }
    if (!nfm) return;
    for (a = 0; a < 3; a++) ax[a] = FP(Oi, fmax, a) - cm[a] / nfm;
    l = sqrt(np_sq3(ax)); if (l <= 0) return;
    for (a = 0; a < 3; a++) ax[a] /= l;
    l = tK0[0] * ax[0] + tK0[1] * ax[1] + tK0[2] * ax[2];
    for (a = 0; a < 3; a++) dn[a] = tK0[a] - l * ax[a];
    l = sqrt(np_sq3(dn)); if (l <= 0) return;
    for (a = 0; a < 3; a++) dn[a] /= l;
    for (a = 0; a < 3; a++) tK[a] = -14.0 / 1000.0 * ax[a] - 3.0 / 1000.0 * dn[a];
    P = (double *)amalloc(x, sizeof(double) * 3 * nv);
    for (q = 0; q < nv; q++)
        for (a = 0; a < 3; a++) P[3 * q + a] = (1 - w[q]) * FP(Fi, q, a) + w[q] * (FP(Oi, q, a) + tK[a]);
    Nm = (double *)amalloc(x, sizeof(double) * 3 * (nn ? nn : 1));
    for (r = 0; r < nn; r++) {
        double wn = 0, nm[3], ln;
        int vb = nidx[r];
        if (vb >= 0 && vb <= maxvb && qof[vb] >= 0) wn = w[qof[vb]];
        for (a = 0; a < 3; a++) nm[a] = (1 - wn) * FN(Fi, r, a) + wn * FN(Oi, r, a);
        ln = sqrt(np_sq3(nm)); if (ln < 1e-9) ln = 1e-9;
        for (a = 0; a < 3; a++) Nm[3 * r + a] = nm[a] / ln;
    }
#undef FP
#undef FN
    *out_p = P; *out_n = Nm;
}

static uint8_t *build_lnk(Conv *v, const Cat *Cat_, size_t *out_n)
{
    Ctx *x = v->c;
    const Blob *c = &Cat_->raw;
    Blob C;
    ApvEnt *ents = NULL;
    uint32_t ne = 0, i, k;
    RefChan ref[9];
    Blob t2;
    Buf chans[9];
    int have[9] = { 0 }, ngr, any = 0;
    memset(chans, 0, sizeof chans);
    if (Cat_->sc > Cat_->sd || Cat_->sd > c->n) fail(x, "cat sections");
    C.p = c->p + Cat_->sc; C.n = Cat_->sd - Cat_->sc;
    if (C.n >= 4 && !memcmp(C.p, "apv\0", 4)) {
        ne = U32(x, &C, 4);
        if (ne > 4096) fail(x, "apv entries");
        ents = (ApvEnt *)amalloc(x, sizeof(ApvEnt) * (ne ? ne : 1));
        for (i = 0; i < ne; i++) {
            uint32_t b = U32(x, &C, 8 + 4 * i);   /* the entry offsets follow the count */
            ApvEnt *e = &ents[i];
            e->cnt = U32(x, &C, b); e->obj = U32(x, &C, b + 4); e->nv = U32(x, &C, b + 8); e->xx = U32(x, &C, b + 12);
            e->lst = U32(x, &C, b + 16); e->idx = U32(x, &C, b + 20); e->d2 = U32(x, &C, b + 24);
            if (e->cnt > 64) fail(x, "apv targets");
            e->targets = (uint32_t *)amalloc(x, 4 * (e->cnt ? e->cnt : 1));
            for (k = 0; k < e->cnt; k++) e->targets[k] = U32(x, &C, e->lst + 8 * k);
        }
    } else C.p = NULL;
    read_lnk(v, ref, &t2);

#define ENT_POS(e, k, i, a) ((a) == 0 ? (((e)->obj & 0x80000000u) ? -1.0 : 1.0) * F32(x, &C, (e)->targets[k] + 12 * (i)) \
                                      : F32(x, &C, (e)->targets[k] + 12 * (i) + 4 * (a)))
    /* bust: channel 3 */
    for (i = 0; C.p && i < ne; i++) {
        ApvEnt *e = &ents[i];
        double dy[2] = { 0, 0 };
        int up, dn, *vidx, *base, *tg[2], s;
        size_t nv = e->nv, q;
        if (!(e->cnt == 3 && (e->obj & 0xFFFF) == (uint32_t)Cat_->main_[0])) continue;
        vidx = (int *)amalloc(x, sizeof(int) * (nv ? nv : 1));
        base = (int *)amalloc(x, sizeof(int) * 3 * (nv ? nv : 1));
        for (q = 0; q < nv; q++) vidx[q] = (int)(U32(x, &C, e->idx + 4 * q) / 32);
        for (s = 0; s < 2; s++) for (q = 0; q < nv; q++) dy[s] = dy[s] + (ENT_POS(e, s + 1, q, 1) - ENT_POS(e, 0, q, 1));
        if (dy[0] >= dy[1]) { up = 1; dn = 2; } else { up = 2; dn = 1; }
        for (q = 0; q < nv; q++) { int a; for (a = 0; a < 3; a++) base[3 * q + a] = q16(ENT_POS(e, 0, q, a)); }
        for (s = 0; s < 2; s++) {
            int src = s ? dn : up, a;
            tg[s] = (int *)amalloc(x, sizeof(int) * 3 * (nv ? nv : 1));
            for (q = 0; q < nv; q++) for (a = 0; a < 3; a++) tg[s][3 * q + a] = q16(ENT_POS(e, src, q, a)) - base[3 * q + a];
        }
        enc_channel(x, vidx, nv, base, tg, 2, &chans[3], &ngr);
        have[3] = 1;
        logf_(x, "  morphs: bust %zu vertices, %d groups\n", nv, ngr);
        break;
    }
    if (ref[0].ok || ref[1].ok || ref[2].ok || ref[3].ok || ref[4].ok || ref[5].ok || ref[6].ok || ref[7].ok || ref[8].ok) {
        static const int face[2] = { 0, 2 };
        int fi;
        for (fi = 0; fi < 2 && C.p; fi++) {
            int ci = face[fi];
            RefChan *R = &ref[ci];
            double bestfit = 0;
            int besti = -1;
            size_t *bestnn = NULL;
            if (!R->ok || !R->G) continue;   /* an empty channel in the DOA3 costume (Zack) */
            for (i = 0; i < ne; i++) {
                ApvEnt *e = &ents[i];
                size_t g, q, *nn;
                double fit = 0;
                if ((e->obj & 0xFFFF) != (uint32_t)Cat_->main_[1] || !e->nv) continue;   /* empty: Zack */
                nn = (size_t *)amalloc(x, sizeof(size_t) * (R->G ? R->G : 1));
                double *norms = (double *)amalloc(x, sizeof(double) * (R->G ? R->G : 1));
                /* 2.0.1.15: the entry's rest positions read once (the loop
                 * read the same values, bounds-checked, for every group) */
                double *P0 = (double *)amalloc(x, sizeof(double) * 3 * e->nv);
                for (q = 0; q < e->nv; q++) { int a; for (a = 0; a < 3; a++) P0[3 * q + a] = ENT_POS(e, 0, q, a); }
                for (g = 0; g < R->G; g++) {
                    double rb[3], bd = 0, dd[3];
                    int a;
                    for (a = 0; a < 3; a++) rb[a] = R->base[3 * g + a] / 32767.0;
                    for (q = 0; q < e->nv; q++) {
                        double sm, d0 = rb[0] - P0[3 * q], d1 = rb[1] - P0[3 * q + 1], d2 = rb[2] - P0[3 * q + 2];
                        sm = d0 * d0 + (d1 * d1 + d2 * d2);   /* np_sq3's order */
                        if (q == 0 || sm < bd) { bd = sm; nn[g] = q; }
                    }
                    for (a = 0; a < 3; a++) dd[a] = rb[a] - ENT_POS(e, 0, nn[g], a);
                    norms[g] = sqrt(np_sq3(dd));
                }
                fit = R->G ? np_sum(norms, R->G) / (double)R->G : 0;
                if (besti < 0 || fit < bestfit) { bestfit = fit; besti = (int)i; bestnn = nn; }
            }
            {
                /* the other way round: DOA3's channel can cover more of the
                 * face than DOAU's entry (Ein's blink), so every DOAU vertex
                 * lies on it instead: back[q] = nearest DOA3 group */
                double backfit = 0;
                int backi = -1;
                size_t *back = NULL;
                int loose = 0;
                if (besti < 0 || bestfit > 0.004) {   /* 4 mm: Lei Fang's blink fits at 3.2 */
                    for (i = 0; i < ne; i++) {
                        ApvEnt *e = &ents[i];
                        size_t g, q, *m;
                        double fit, *norms;
                        if ((e->obj & 0xFFFF) != (uint32_t)Cat_->main_[1] || !R->G || !e->nv) continue;
                        m = (size_t *)amalloc(x, sizeof(size_t) * (e->nv ? e->nv : 1));
                        norms = (double *)amalloc(x, sizeof(double) * (e->nv ? e->nv : 1));
                        for (q = 0; q < e->nv; q++) {
                            double bd = 0, dd[3];
                            int a;
                            for (g = 0; g < R->G; g++) {
                                double sm;
                                for (a = 0; a < 3; a++) dd[a] = ENT_POS(e, 0, q, a) - R->base[3 * g + a] / 32767.0;
                                sm = np_sq3(dd);
                                if (g == 0 || sm < bd) { bd = sm; m[q] = g; }
                            }
                            for (a = 0; a < 3; a++) dd[a] = ENT_POS(e, 0, q, a) - R->base[3 * m[q] + a] / 32767.0;
                            norms[q] = sqrt(np_sq3(dd));
                        }
                        fit = e->nv ? np_sum(norms, e->nv) / (double)e->nv : 0;
                        if (backi < 0 || fit < backfit) { backfit = fit; backi = (int)i; back = m; }
                    }
                    /* rb407: Ryu's masked DOAU costumes (ryu02..08): the mask's
                     * mouth sits 4.6..5.4 mm off DOA3's bare face, so up to 6 mm
                     * is taken, with the targets matched by direction (below) */
                    if (backi < 0 || backfit > 0.006) { logf_(x, "  morphs: channel %d has no matching DOAU entry\n", ci); continue; }
                    besti = backi;
                    loose = backfit > 0.004;
                } else back = NULL;
            {
                ApvEnt *e = &ents[besti];
                int pick[32], kk, *vidx, *base, **tg, a;
                size_t q, g;
                size_t nv = e->nv;
                for (kk = 0; kk < R->n; kk++) {
                    double be = 0;
                    int bj = 0;
                    uint32_t j;
                    size_t nr = back ? nv : R->G;
                    double *norms = (double *)amalloc(x, sizeof(double) * (nr ? nr : 1));
                    for (j = 0; j < e->cnt; j++) {
                        double err;
                        for (g = 0; g < nr; g++) {
                            double dd[3];
                            for (a = 0; a < 3; a++) {
                                double rdv, dv;
                                if (back) {
                                    rdv = R->t[kk][3 * back[g] + a] / 32767.0;
                                    dv = ENT_POS(e, j, g, a) - ENT_POS(e, 0, g, a);
                                } else {
                                    rdv = R->t[kk][3 * g + a] / 32767.0;
                                    dv = ENT_POS(e, j, bestnn[g], a) - ENT_POS(e, 0, bestnn[g], a);
                                }
                                dd[a] = rdv - dv;
                            }
                            norms[g] = sqrt(np_sq3(dd));
                        }
                        err = nr ? np_sum(norms, nr) / (double)nr : 0;
                        if (loose) {
                            /* a mask moves less than lips: by the cosine of the
                             * whole displacement field, so a smaller move of the
                             * same shape wins over the rest pose */
                            double dot = 0, n1 = 0, n2 = 0;
                            for (g = 0; g < nr; g++) for (a = 0; a < 3; a++) {
                                double rdv = R->t[kk][3 * back[g] + a] / 32767.0, dv = ENT_POS(e, j, g, a) - ENT_POS(e, 0, g, a);
                                dot += rdv * dv; n1 += rdv * rdv; n2 += dv * dv;
                            }
                            err = (n1 > 0 && n2 > 0) ? 1.0 - dot / sqrt(n1 * n2) : 2.0;
                        }
                        if (j == 0 || err < be) { be = err; bj = (int)j; }
                    }
                    pick[kk] = bj;
                }
                vidx = (int *)amalloc(x, sizeof(int) * (nv ? nv : 1));
                base = (int *)amalloc(x, sizeof(int) * 3 * (nv ? nv : 1));
                tg = (int **)amalloc(x, sizeof(int *) * (R->n ? R->n : 1));
                for (q = 0; q < nv; q++) vidx[q] = (int)(U32(x, &C, e->idx + 4 * q) / 32);
                for (q = 0; q < nv; q++) for (a = 0; a < 3; a++) base[3 * q + a] = q16(ENT_POS(e, 0, q, a));
                for (kk = 0; kk < R->n; kk++) {
                    tg[kk] = (int *)amalloc(x, sizeof(int) * 3 * (nv ? nv : 1));
                    for (q = 0; q < nv; q++) for (a = 0; a < 3; a++) tg[kk][3 * q + a] = q16(ENT_POS(e, pick[kk], q, a)) - base[3 * q + a];
                }
                enc_channel(x, vidx, nv, base, tg, R->n, &chans[ci], &ngr);
                have[ci] = 1;
                logf_(x, "  morphs: channel %d from DOAU entry %d, %d groups%s\n", ci, besti, ngr, loose ? " (mask)" : "");
            }
            }
        }
    }
    if (C.p) {
        static const int hand[2][3] = { { 5, 7, 5 }, { 6, 8, 11 } };
        int hi;
        for (hi = 0; hi < 2; hi++) {
            int cp = hand[hi][0], cn = hand[hi][1], bone = hand[hi][2], ei = -1, a, j, hn, hmap[64], b0 = 0;
            ApvEnt *e;
            uint32_t f3, f4, f6;
            double sx;
            int *vidx, *nidx, *pb, *nb, *tp[64], *tn[64];
            double *cmp_p[64] = { 0 }, *cmp_n[64] = { 0 };
            size_t q, nv, nn;
            for (i = 0; i < ne; i++)
                if (Cat_->main_[bone] >= 0 && (ents[i].obj & 0xFFFF) == (uint32_t)Cat_->main_[bone] && ents[i].cnt >= 2) { ei = (int)i; break; }   /* rb308: any pose count (was > 12) */
            if (ei < 0) continue;
            e = &ents[ei];
            f3 = e->xx; f4 = e->lst; f6 = e->d2;
            sx = (e->obj & 0x80000000u) ? -1.0 : 1.0;
            nv = e->nv; nn = f3;
            vidx = (int *)amalloc(x, sizeof(int) * (nv ? nv : 1));
            nidx = (int *)amalloc(x, sizeof(int) * (nn ? nn : 1));
            pb = (int *)amalloc(x, sizeof(int) * 3 * (nv ? nv : 1));
            nb = (int *)amalloc(x, sizeof(int) * 3 * (nn ? nn : 1));
            for (q = 0; q < nv; q++) vidx[q] = (int)(U32(x, &C, e->idx + 4 * q) / 32);
            for (q = 0; q < nn; q++) {
                int64_t w = (int64_t)U32(x, &C, f6 + 4 * q) - 12;
                nidx[q] = (int)(w >= 0 ? w / 32 : -((-w + 31) / 32));
            }
#define HP(k, qq, aa) ((aa) == 0 ? sx * F32(x, &C, U32(x, &C, f4 + 8 * (k)) + 12 * (qq)) : F32(x, &C, U32(x, &C, f4 + 8 * (k)) + 12 * (qq) + 4 * (aa)))
#define HN(k, qq, aa) ((aa) == 0 ? sx * F32(x, &C, U32(x, &C, f4 + 8 * (k) + 4) + 12 * (qq)) : F32(x, &C, U32(x, &C, f4 + 8 * (k) + 4) + 12 * (qq) + 4 * (aa)))
            if (v->hand_map) {
                hn = v->hand_map_n < 64 ? v->hand_map_n : 64;
                for (j = 0; j < hn; j++) hmap[j] = v->hand_map[j];
                for (j = 0; j < hn; j++) if (hmap[j] < 0 || (uint32_t)hmap[j] >= e->cnt) fail(x, "hand pose map");
            } else {
                /* rb308: each DOA3 pose (and the rest shape) takes the DOAU
                 * pose whose shape matches it best on the DOA3 vertices'
                 * nearest DOAU vertices, the meshes' mean offset removed
                 * (motions from each set's first pose matched Hitomi badly;
                 * on Ayane shapes agree with the rendered map on 10 of 12) */
                RefChan *R = &ref[cp];
                size_t g, *hnn;
                double *norms, *dg, *hg, *rp;
                int k2;
                if (!R->ok) continue;
                if (R->n > 64) fail(x, "hand poses");
                hn = R->n;
                hnn = (size_t *)amalloc(x, sizeof(size_t) * (R->G ? R->G : 1));
                norms = (double *)amalloc(x, sizeof(double) * (R->G ? R->G : 1));
                dg = (double *)amalloc(x, sizeof(double) * 3 * (R->G ? R->G : 1));
                if (!nv) fail(x, "empty hand entry");
                {   /* 2.0.1.15: pose 0's positions read once */
                    double *P0 = (double *)amalloc(x, sizeof(double) * 3 * nv);
                    for (q = 0; q < nv; q++) for (a = 0; a < 3; a++) P0[3 * q + a] = HP(0, q, a);
                    for (g = 0; g < R->G; g++) {
                        double bd = 0, sm, r0 = R->base[3 * g] / 32767.0, r1 = R->base[3 * g + 1] / 32767.0, r2 = R->base[3 * g + 2] / 32767.0;
                        for (q = 0; q < nv; q++) {
                            double d0 = r0 - P0[3 * q], d1 = r1 - P0[3 * q + 1], d2 = r2 - P0[3 * q + 2];
                            sm = d0 * d0 + (d1 * d1 + d2 * d2);   /* np_sq3's order */
                            if (q == 0 || sm < bd) { bd = sm; hnn[g] = q; }
                        }
                    }
                }
                /* 2.0.1.15: each DOAU pose's positions at the groups' nearest
                 * vertices, and each DOA3 pose's, worked out once (the loop
                 * did both for every pair) */
                hg = (double *)amalloc(x, sizeof(double) * 3 * (R->G ? R->G : 1) * e->cnt);
                rp = (double *)amalloc(x, sizeof(double) * 3 * (R->G ? R->G : 1));
                {   uint32_t jj;
                    for (jj = 0; jj < e->cnt; jj++)
                        for (g = 0; g < R->G; g++) for (a = 0; a < 3; a++) hg[(jj * R->G + g) * 3 + a] = HP(jj, hnn[g], a);
                }
                for (k2 = -1; k2 < (int)hn; k2++) {   /* -1: the rest shape */
                    double be = 0;
                    uint32_t jj;
                    int bj = 0;
                    for (g = 0; g < R->G; g++)
                        for (a = 0; a < 3; a++) rp[3 * g + a] = R->base[3 * g + a] / 32767.0 + (k2 >= 0 ? R->t[k2][3 * g + a] / 32767.0 : 0.0);
                    for (jj = 0; jj < e->cnt; jj++) {
                        double err, mean[3] = { 0, 0, 0 };
                        const double *hj = hg + (size_t)jj * R->G * 3;
                        for (g = 0; g < 3 * R->G; g++) dg[g] = rp[g] - hj[g];
                        for (a = 0; a < 3; a++) {
                            double sm = 0;
                            for (g = 0; g < R->G; g++) sm += dg[3 * g + a];
                            mean[a] = R->G ? sm / (double)R->G : 0;
                        }
                        for (g = 0; g < R->G; g++) {
                            double dd[3];
                            for (a = 0; a < 3; a++) dd[a] = dg[3 * g + a] - mean[a];
                            norms[g] = sqrt(np_sq3(dd));
                        }
                        err = R->G ? np_sum(norms, R->G) / (double)R->G : 0;
                        if (jj == 0 || err < be) { be = err; bj = (int)jj; }
                    }
                    if (k2 < 0) b0 = bj; else hmap[k2] = bj;
                }
            }
            if (v->hand_point && !v->hand_map && ref[cp].ok && e->cnt == 11 && ref[cp].n == 13 && v->xsrc &&
                Cat_->main_[bone] >= 0 && (size_t)Cat_->main_[bone] < v->xsrc->nobj) {
                int kk;
                for (kk = 11; kk <= 12; kk++) {
                    hand_point_pose(v, &ref[cp], kk, &v->xsrc->objs[Cat_->main_[bone]], vidx, nv, nidx, nn,
                                    &C, f4, sx, &cmp_p[kk], &cmp_n[kk]);
                    if (cmp_p[kk]) logf_(x, "  morphs: hand bone %d pose %d: fist (DOAU pose 1) with the index finger of pose 5\n", bone, kk);
                }
            }
            for (q = 0; q < nv; q++) for (a = 0; a < 3; a++) pb[3 * q + a] = q16(HP(b0, q, a));
            for (q = 0; q < nn; q++) for (a = 0; a < 3; a++) nb[3 * q + a] = q16(HN(b0, q, a));
            for (j = 0; j < hn; j++) {
                int src = hmap[j];
                tp[j] = (int *)amalloc(x, sizeof(int) * 3 * (nv ? nv : 1));
                tn[j] = (int *)amalloc(x, sizeof(int) * 3 * (nn ? nn : 1));
                if (j < 64 && cmp_p[j]) {   /* rb415 */
                    for (q = 0; q < nv; q++) for (a = 0; a < 3; a++) tp[j][3 * q + a] = q16(cmp_p[j][3 * q + a]) - pb[3 * q + a];
                    for (q = 0; q < nn; q++) for (a = 0; a < 3; a++) tn[j][3 * q + a] = q16(cmp_n[j][3 * q + a]) - nb[3 * q + a];
                    continue;
                }
                for (q = 0; q < nv; q++) for (a = 0; a < 3; a++) tp[j][3 * q + a] = q16(HP(src, q, a)) - pb[3 * q + a];
                for (q = 0; q < nn; q++) for (a = 0; a < 3; a++) tn[j][3 * q + a] = q16(HN(src, q, a)) - nb[3 * q + a];
            }
#undef HP
#undef HN
            enc_channel(x, vidx, nv, pb, tp, hn, &chans[cp], &ngr); have[cp] = 1;
            enc_channel(x, nidx, nn, nb, tn, hn, &chans[cn], &ngr); have[cn] = 1;
            logf_(x, "  morphs: hand bone %d obj %d from DOAU entry %d, rest %d\n", bone, Cat_->main_[bone], ei, b0);
        }
    }
#undef ENT_POS
    for (i = 0; i < 9; i++) any |= have[i];
    if (!any) { logf_(x, "  morphs: none\n"); return NULL; }
    {
        Buf t1 = { 0 }, out = { 0 };
        for (i = 0; i < 1 + 9; i++) bu32(x, &t1, i ? 0xFFFFFFFFu : 9u);
        for (i = 0; i < 9; i++) {
            if (!have[i]) continue;
            while (t1.n % 2) bu8(x, &t1, 0);
            W32p(t1.p + 4 + 4 * i, (uint32_t)t1.n);
            bput(x, &t1, chans[i].p, chans[i].n);
        }
        while (t1.n % 4) bu8(x, &t1, 0);
        bput(x, &out, "LNK\0", 4);
        bu32(x, &out, 0x30303130u); bu32(x, &out, 2); bu32(x, &out, 0x10); bu32(x, &out, 0x20); bu32(x, &out, (uint32_t)(0x20 + t1.n));
        bfill(x, &out, 0, 8);
        bput(x, &out, t1.p, t1.n);
        if (t2.p) bput(x, &out, t2.p, t2.n);
        else bput(x, &out, kAyaLnkT2, sizeof kAyaLnkT2);
        *out_n = out.n;
        return out.p;
    }
}

/* rb307: DOA2.xbe's built-in material records (FUN_0005cfa0, run at each
 * fighter's load after its CAT's own: the list at 0x3C2E98 for everyone,
 * then the fighter's list from the table at 0x64C9C0). All mode 3: every
 * material whose key (+0x6C) matches takes the 17 colour floats. fighter
 * 0xFF = everyone. */
static const struct { uint8_t fighter; uint32_t key; const char *v; } kXbeShaders[] = {
    { 0xFF, 0xFFAFAFAFu, "\x9a\x99\x19\x3f\x00\x00\x00\x3f\xcd\xcc\xcc\x3e\x00\x00\x80\x3f\x00\x00\x80\x3f\x00\x00\x80\x3f\x00\x00\x80\x3f\x00\x00\x80\x3f\xd7\xa3\x30\x3f\xd7\xa3\x30\x3f\xd7\xa3\x30\x3f\x00\x00\x80\x3f\x00\x00\x00\x00\x00\x00\x00\x00\x00\x00\x00\x00\x00\x00\x00\x00\x00\x00\x48\x42" },
    { 0xFF, 0xFF26267Fu, "\x9a\x99\x19\x3f\x00\x00\x00\x3f\xcd\xcc\xcc\x3e\x00\x00\x80\x3f\x00\x00\x80\x3f\x00\x00\x80\x3f\x00\x00\x80\x3f\x00\x00\x80\x3f\x00\x00\x00\x3f\x9a\x99\x19\x3e\x9a\x99\x19\x3e\x00\x00\x80\x3f\x00\x00\x00\x00\x00\x00\x00\x00\x00\x00\x00\x00\x00\x00\x00\x00\x00\x00\x48\x42" },
    { 0xFF, 0xFF080B11u, "\xcd\xcc\x4c\x3e\xcd\xcc\x4c\x3e\xcd\xcc\x4c\x3e\x00\x00\x80\x3f\x00\x00\x80\x3f\x00\x00\x80\x3f\x00\x00\x80\x3f\x00\x00\x80\x3f\x4c\x37\x89\x3d\xec\x51\x38\x3d\x02\x2b\x07\x3d\x00\x00\x80\x3f\x00\x00\x00\x00\x00\x00\x00\x00\x00\x00\x00\x00\x00\x00\x00\x00\x00\x00\x48\x42" },
    { 0xFF, 0xFF3030AFu, "\xcd\xcc\x4c\x3e\xcd\xcc\x4c\x3e\xcd\xcc\x4c\x3e\x00\x00\x80\x3f\x00\x00\x80\x3f\x00\x00\x80\x3f\x00\x00\x80\x3f\x00\x00\x80\x3f\xd7\xa3\x30\x3f\x5c\x8f\x42\x3e\x5c\x8f\x42\x3e\x00\x00\x80\x3f\x00\x00\x00\x00\x00\x00\x00\x00\x00\x00\x00\x00\x00\x00\x00\x00\x00\x00\x48\x42" },
    { 0xFF, 0xFF19194Cu, "\xcd\xcc\x4c\x3e\xcd\xcc\x4c\x3e\xcd\xcc\x4c\x3e\x00\x00\x80\x3f\x00\x00\x80\x3f\x00\x00\x80\x3f\x00\x00\x80\x3f\x00\x00\x80\x3f\x9a\x99\x99\x3e\xcd\xcc\xcc\x3d\xcd\xcc\xcc\x3d\x00\x00\x80\x3f\x00\x00\x00\x00\x00\x00\x00\x00\x00\x00\x00\x00\x00\x00\x00\x00\x00\x00\x48\x42" },
    { 0xFF, 0xFF30308Cu, "\xcd\xcc\x4c\x3e\xcd\xcc\x4c\x3e\xcd\xcc\x4c\x3e\x00\x00\x80\x3f\x00\x00\x80\x3f\x00\x00\x80\x3f\x00\x00\x80\x3f\x00\x00\x80\x3f\xcd\xcc\x0c\x3f\x5c\x8f\x42\x3e\x5c\x8f\x42\x3e\x00\x00\x80\x3f\x00\x00\x00\x00\x00\x00\x00\x00\x00\x00\x00\x00\x00\x00\x00\x00\x00\x00\x48\x42" },
    { 0x00, 0xFF33334Cu, "\x66\x66\x66\x3f\x00\x00\x80\x3f\xcd\xcc\x8c\x3f\x00\x00\x80\x3f\x9a\x99\x19\x3f\x9a\x99\x19\x3f\x9a\x99\x19\x3f\x00\x00\x80\x3f\x66\x66\x66\x3f\xcd\xcc\x4c\x3f\xcd\xcc\x4c\x3f\x00\x00\x80\x3f\x00\x00\x00\x00\x00\x00\x00\x00\x00\x00\x00\x00\x00\x00\x00\x00\x00\x00\x20\x42" },
    { 0x01, 0xFF191926u, "\x00\x00\x80\x3f\x00\x00\x80\x3f\x00\x00\x80\x3f\x00\x00\x80\x3f\x00\x00\x80\x3f\x66\x66\x66\x3f\x66\x66\x66\x3f\x00\x00\x80\x3f\x66\x66\xe6\x3e\xcd\xcc\xcc\x3e\xcd\xcc\xcc\x3e\x00\x00\x80\x3f\x00\x00\x00\x00\x00\x00\x00\x00\x00\x00\x00\x00\x00\x00\x00\x00\x00\x00\x70\x41" },
    { 0x02, 0xFF33334Cu, "\x66\x66\x66\x3f\x33\x33\x73\x3f\x00\x00\x80\x3f\x00\x00\x80\x3f\xcd\xcc\x4c\x3f\x66\x66\x66\x3f\x66\x66\x66\x3f\x00\x00\x80\x3f\xcd\xcc\x4c\x3f\x33\x33\x33\x3f\x33\x33\x33\x3f\x00\x00\x80\x3f\x00\x00\x00\x00\x00\x00\x00\x00\x00\x00\x00\x00\x00\x00\x00\x00\x00\x00\xa0\x41" },
    { 0x02, 0xFF00004Cu, "\x00\x00\x00\x3f\x33\x33\x33\x3f\x33\x33\x33\x3f\x00\x00\x80\x3f\xcd\xcc\x4c\x3e\xcd\xcc\x4c\x3f\xcd\xcc\x4c\x3f\x00\x00\x80\x3f\xcd\xcc\x4c\x3e\xcd\xcc\x4c\x3e\xcd\xcc\x4c\x3e\x00\x00\x80\x3f\x00\x00\x00\x00\x00\x00\x00\x00\x00\x00\x00\x00\x00\x00\x00\x00\x00\x00\x48\x42" },
    { 0x05, 0xFF191926u, "\x00\x00\x80\x3f\x00\x00\x80\x3f\x00\x00\x80\x3f\x00\x00\x80\x3f\x00\x00\x80\x3f\x00\x00\x80\x3f\x00\x00\x80\x3f\x00\x00\x80\x3f\x33\x33\xb3\x3e\x9a\x99\x99\x3e\x9a\x99\x99\x3e\x00\x00\x80\x3f\x00\x00\x00\x00\x00\x00\x00\x00\x00\x00\x00\x00\x00\x00\x00\x00\x00\x00\x70\x41" },
    { 0x05, 0xFF4C66FFu, "\x00\x00\x80\x3f\x00\x00\x80\x3f\x00\x00\x80\x3f\x00\x00\x80\x3f\x00\x00\x80\x3f\x00\x00\x80\x3f\x00\x00\x80\x3f\x00\x00\x80\x3f\x00\x00\x80\x3f\xcd\xcc\xcc\x3e\x9a\x99\x99\x3e\x00\x00\x80\x3f\x9a\x99\x99\x3e\x9a\x99\x99\x3e\x9a\x99\x99\x3e\x00\x00\x00\x00\x00\x00\x20\x41" },
    { 0x06, 0xFF19334Cu, "\xcd\xcc\x4c\x3f\xcd\xcc\x4c\x3f\xcd\xcc\x8c\x3f\x00\x00\x80\x3f\x66\x66\x66\x3f\x66\x66\x66\x3f\x66\x66\x66\x3f\x00\x00\x80\x3f\x9a\x99\x19\x3f\x00\x00\x00\x3f\xcd\xcc\xcc\x3e\x00\x00\x80\x3f\x00\x00\x00\x00\x00\x00\x00\x00\x00\x00\x00\x00\x00\x00\x00\x00\x00\x00\xf0\x41" },
    { 0x07, 0xFF191926u, "\x00\x00\x80\x3f\x00\x00\x80\x3f\x00\x00\x80\x3f\x00\x00\x80\x3f\x00\x00\x80\x3f\x00\x00\x80\x3f\x00\x00\x80\x3f\x00\x00\x80\x3f\x33\x33\xb3\x3e\x9a\x99\x99\x3e\x9a\x99\x99\x3e\x00\x00\x80\x3f\x00\x00\x00\x00\x00\x00\x00\x00\x00\x00\x00\x00\x00\x00\x00\x00\x00\x00\x70\x41" },
    { 0x07, 0xFF6D7299u, "\xcd\xcc\x4c\x3f\xcd\xcc\x4c\x3f\xcd\xcc\x4c\x3f\x00\x00\x80\x3f\x66\x66\x66\x3f\xcd\xcc\x4c\x3f\x33\x33\x33\x3f\x00\x00\x80\x3f\xcd\xcc\xcc\x3f\x9a\x99\xb9\x3f\x3d\x0a\xb7\x3f\x00\x00\x80\x3f\x00\x00\x00\x00\x00\x00\x00\x00\x00\x00\x00\x00\x00\x00\x00\x00\xa2\x45\x77\x41" },
    { 0x07, 0xFFECECECu, "\x33\x33\x33\x3f\x33\x33\x33\x3f\x33\x33\x33\x3f\x00\x00\x80\x3f\xcd\xcc\x4c\x3e\xcd\xcc\xcc\x3d\xcd\xcc\xcc\x3d\x00\x00\x80\x3f\x43\xad\x9d\x40\x12\xa5\x9d\x40\xad\xfa\x6c\x3f\x00\x00\x80\x3f\x00\x00\x00\x00\x00\x00\x00\x00\x00\x00\x00\x00\x00\x00\x00\x00\x00\x00\x0a\x42" },
    { 0x07, 0xFFE4DBD9u, "\x00\x00\x80\x3f\x00\x00\x80\x3f\x00\x00\x80\x3f\x00\x00\x80\x3f\x9a\x99\x19\x3f\x9a\x99\x19\x3f\x9a\x99\x19\x3f\x00\x00\x80\x3f\x71\x1b\xed\x3f\x5b\x42\xee\x3f\x8f\xe4\xf2\x3f\x00\x00\x80\x3f\x00\x00\x00\x00\x00\x00\x00\x00\x00\x00\x00\x00\x00\x00\x00\x00\xc1\xe8\x02\x42" },
    { 0x07, 0xFFFEFEFEu, "\x00\x00\x80\x3f\x00\x00\x80\x3f\xcd\xcc\x4c\x3f\x00\x00\x80\x3f\x00\x00\x00\x3f\x00\x00\x00\x3f\xcd\xcc\xcc\x3e\x00\x00\x80\x3f\x3b\xdf\xff\x3f\x3b\xdf\xff\x3f\x3b\xdf\xff\x3f\x00\x00\x80\x3f\x00\x00\x00\x00\x00\x00\x00\x00\x00\x00\x00\x00\x00\x00\x00\x00\x98\x6e\x64\x41" },
    { 0x07, 0xFFF3F3F3u, "\x00\x00\x00\x3f\xcd\xcc\xcc\x3e\xcd\xcc\x4c\x3f\x00\x00\x80\x3f\xcd\xcc\xcc\x3e\xcd\xcc\xcc\x3e\xcd\xcc\xcc\x3e\x00\x00\x80\x3f\xb9\x8d\x9e\x40\xb9\x8d\x9e\x40\xb9\x8d\x9e\x40\x00\x00\x80\x3f\x00\x00\x00\x00\x00\x00\x00\x00\x00\x00\x00\x00\x00\x00\x00\x00\x54\x74\xe1\x41" },
    { 0x08, 0xFF192633u, "\x00\x00\x80\x3f\x00\x00\x80\x3f\x00\x00\x80\x3f\x00\x00\x80\x3f\x66\x66\x66\x3f\xcd\xcc\x4c\x3f\xcd\xcc\x4c\x3f\x00\x00\x80\x3f\xcd\xcc\x4c\x3f\x66\x66\x26\x3f\x9a\x99\x19\x3f\x00\x00\x80\x3f\x00\x00\x00\x00\x00\x00\x00\x00\x00\x00\x00\x00\x00\x00\x00\x00\x00\x00\x60\x41" },
    { 0x08, 0xFFFFFFFFu, "\x33\x33\x33\x3f\x9a\x99\x19\x3f\x00\x00\x00\x3f\x00\x00\x80\x3f\x00\x00\x80\x3f\x00\x00\x80\x3f\x00\x00\x80\x3f\x00\x00\x80\x3f\x00\x00\x80\x3f\x00\x00\x80\x3f\x00\x00\x80\x3f\x00\x00\x80\x3f\x00\x00\x00\x00\x00\x00\x00\x00\x00\x00\x00\x00\x00\x00\x00\x00\x00\x00\x48\x42" },
    { 0x08, 0xFF33334Cu, "\xcd\xcc\x4c\x3e\xcd\xcc\x4c\x3e\xcd\xcc\x4c\x3e\x00\x00\x80\x3f\x00\x00\x80\x3f\x00\x00\x80\x3f\x00\x00\x80\x3f\x00\x00\x80\x3f\x9a\x99\x99\x3e\xcd\xcc\x4c\x3e\xcd\xcc\x4c\x3e\x00\x00\x80\x3f\x00\x00\x00\x00\x00\x00\x00\x00\x00\x00\x00\x00\x00\x00\x00\x00\x00\x00\x48\x42" },
    { 0x09, 0xFF33334Cu, "\x66\x66\x66\x3f\x66\x66\x66\x3f\x33\x33\x33\x3f\x00\x00\x80\x3f\x00\x00\x80\x3f\x00\x00\x80\x3f\x66\x66\x66\x3f\x00\x00\x80\x3f\x9a\x99\x99\x3f\x9a\x99\x99\x3f\x9a\x99\x99\x3f\x00\x00\x80\x3f\x00\x00\x00\x00\x00\x00\x00\x00\x00\x00\x00\x00\x00\x00\x00\x00\x00\x00\x70\x41" },
    { 0x09, 0xFF4B4562u, "\xcd\xcc\x4c\x3e\xcd\xcc\x4c\x3e\xcd\xcc\x4c\x3e\x00\x00\x80\x3f\x00\x00\x80\x3f\x00\x00\x80\x3f\x00\x00\x80\x3f\x00\x00\x80\x3f\xcb\xa1\xc5\x3e\xba\x49\x8c\x3e\x75\x93\x98\x3e\x00\x00\x80\x3f\x00\x00\x00\x00\x00\x00\x00\x00\x00\x00\x00\x00\x00\x00\x00\x00\x00\x00\x48\x42" },
    { 0x0C, 0xFF191926u, "\x00\x00\x80\x3f\x00\x00\x80\x3f\x00\x00\x80\x3f\x00\x00\x80\x3f\x00\x00\x80\x3f\x00\x00\x80\x3f\x00\x00\x80\x3f\x00\x00\x80\x3f\x33\x33\xb3\x3e\x9a\x99\x99\x3e\x9a\x99\x99\x3e\x00\x00\x80\x3f\x00\x00\x00\x00\x00\x00\x00\x00\x00\x00\x00\x00\x00\x00\x00\x00\x00\x00\x70\x41" },
    { 0x0C, 0xFF333300u, "\x00\x00\x80\x3f\x9a\x99\x99\x3e\x00\x00\x00\x00\x00\x00\x80\x3f\x00\x00\x80\x3f\x00\x00\x80\x3f\x00\x00\x80\x3f\x00\x00\x80\x3f\xcd\xcc\x4c\x3e\xcd\xcc\x4c\x3e\xcd\xcc\x4c\x3e\x00\x00\x80\x3f\x00\x00\x00\x00\x00\x00\x00\x00\x00\x00\x00\x00\x00\x00\x00\x00\x00\x00\x20\x41" },
    { 0x0D, 0xFF191926u, "\x00\x00\x80\x3f\x00\x00\x80\x3f\x00\x00\x80\x3f\x00\x00\x80\x3f\x00\x00\x80\x3f\x00\x00\x80\x3f\x00\x00\x80\x3f\x00\x00\x80\x3f\x33\x33\xb3\x3e\x9a\x99\x99\x3e\x9a\x99\x99\x3e\x00\x00\x80\x3f\x00\x00\x00\x00\x00\x00\x00\x00\x00\x00\x00\x00\x00\x00\x00\x00\x00\x00\x70\x41" },
    { 0x0D, 0xFF4C66FFu, "\x00\x00\x80\x3f\x00\x00\x80\x3f\x00\x00\x80\x3f\x00\x00\x80\x3f\x00\x00\x80\x3f\x00\x00\x80\x3f\x00\x00\x80\x3f\x00\x00\x80\x3f\x00\x00\x80\x3f\xcd\xcc\xcc\x3e\x9a\x99\x99\x3e\x00\x00\x80\x3f\x9a\x99\x99\x3e\x9a\x99\x99\x3e\x9a\x99\x99\x3e\x00\x00\x00\x00\x00\x00\x20\x41" },
    { 0x18, 0xFF011B66u, "\xcd\xcc\x4c\x3e\xcd\xcc\x4c\x3e\xcd\xcc\x4c\x3e\x00\x00\x80\x3f\x00\x00\x80\x3f\x00\x00\x80\x3f\x00\x00\x80\x3f\x00\x00\x80\x3f\x04\x56\xce\x3e\x1b\x2f\xdd\x3d\x0a\xd7\xa3\x3b\x00\x00\x80\x3f\x00\x00\x00\x00\x00\x00\x00\x00\x00\x00\x00\x00\x00\x00\x00\x00\x00\x00\x48\x42" },
    { 0x1B, 0xFF191926u, "\x00\x00\x80\x3f\x00\x00\x80\x3f\x00\x00\x80\x3f\x00\x00\x80\x3f\x00\x00\x80\x3f\x00\x00\x80\x3f\x00\x00\x80\x3f\x00\x00\x80\x3f\x33\x33\xb3\x3e\x9a\x99\x99\x3e\x9a\x99\x99\x3e\x00\x00\x80\x3f\x00\x00\x00\x00\x00\x00\x00\x00\x00\x00\x00\x00\x00\x00\x00\x00\x00\x00\x70\x41" },
    { 0x1B, 0xFF4C66FFu, "\x00\x00\x80\x3f\x00\x00\x80\x3f\x00\x00\x80\x3f\x00\x00\x80\x3f\x00\x00\x80\x3f\x00\x00\x80\x3f\x00\x00\x80\x3f\x00\x00\x80\x3f\x00\x00\x80\x3f\xcd\xcc\xcc\x3e\x9a\x99\x99\x3e\x00\x00\x80\x3f\x9a\x99\x99\x3e\x9a\x99\x99\x3e\x9a\x99\x99\x3e\x00\x00\x00\x00\x00\x00\x20\x41" },
};
/* append the built-in records for DOA2.xbe fighter `fighter` (everyone's
 * first) after the CAT's, as FUN_0005cfa0 runs after the CAT's are applied */
static void add_xbe_shaders(Ctx *x, Cat *C, int fighter)
{
    int pass;
    size_t k;
    for (pass = 0; pass < 2; pass++)
        for (k = 0; k < sizeof kXbeShaders / sizeof kXbeShaders[0]; k++) {
            Shader *s;
            if (kXbeShaders[k].fighter != (pass ? fighter : 0xFF) || (pass && fighter == 0xFF)) continue;
            if (C->nshaders >= 512) fail(x, "cat: too many shader records");
            s = &C->shaders[C->nshaders++];
            s->mode = 3; s->key = kXbeShaders[k].key; s->obj = 0xFFFF; s->mat = 0xFFFF;
            memcpy(s->v, kXbeShaders[k].v, 68);
        }
}

/* ── cloth (section B) ──────────────────────────────────────────────────── */

typedef struct {
    Conv *v;
    Buf B;      /* the section, modified in place */
    Buf tail;
    struct { uint32_t p; int skirt; uint32_t at; } memo[64]; int nmemo;
} Cloth;

static uint32_t cput(Cloth *cl, const void *d, size_t n, size_t align)
{
    uint32_t off;
    while ((cl->B.n + cl->tail.n) % align) bu8(cl->v->c, &cl->tail, 0);
    off = (uint32_t)(cl->B.n + cl->tail.n);
    bput(cl->v->c, &cl->tail, d, n);
    return off;
}
static uint32_t Bu32(Cloth *cl, size_t o) { if (o + 4 > cl->B.n) fail(cl->v->c, "cloth offset 0x%zX", o); return U32p(cl->B.p + o); }
static double Bf32(Cloth *cl, size_t o) { if (o + 4 > cl->B.n) fail(cl->v->c, "cloth offset 0x%zX", o); return F32p(cl->B.p + o); }
static uint8_t *Bat(Cloth *cl, size_t o, size_t n) { if (o > cl->B.n || n > cl->B.n - o) fail(cl->v->c, "cloth offset 0x%zX", o); return cl->B.p + o; }
/* per-column array (`stride` bytes a column) for the columns in `cols` */
static uint32_t sl_cols(Cloth *cl, uint32_t p, size_t stride, const int *cols, int n)
{
    Buf t = { 0 };
    int j;
    for (j = 0; j < n; j++) bput(cl->v->c, &t, Bat(cl, p + stride * (size_t)cols[j], stride), stride);
    return cput(cl, t.p, t.n, 16);
}

static uint32_t conv_coll(Cloth *cl, uint32_t p, int skirt)
{
    Ctx *x = cl->v->c;
    Buf out = { 0 };
    uint32_t at;
    for (;;) {
        uint8_t e[28];
        memcpy(e, Bat(cl, p, 28), 28);
        if (e[1] == 0xFF) { bput(x, &out, e, 28); break; }
        if (e[0] >= 0x80) {
            /* DOAU's skin-matrix bones already have DOA3's limb axes (z
             * along the limb), so the entry is DOAU's own on DOA3's bone,
             * except that DOAU mirrors x on the right upper arm (0x88).
             * Ayane's too (rb314: DOA3 aya00's tuned skirt and arm capsules
             * made no visible difference, Matt). */
            static const int aux[10] = { -1, -1, 6, 7, 8, 4, 12, 13, 14, 10 };
            int k = e[0], kk = k - 0x80;
            if (kk >= 0 && kk < 10 && aux[kk] >= 0) e[0] = (uint8_t)aux[kk];
            else { logf_(x, "  cloth: collision bone 0x%x has no DOA3 bone, dropped\n", k); p += 28; continue; }
            if (skirt && cl->v->skirt_grow && e[1] == 7 && (k == 0x82 || k == 0x86)) {
                /* rb395 (Matt, hel13's skirt test: 0.5 / 1 / 1.5 / 3 cm):
                 * a skirt's tapered thigh capsules 0.5 cm thicker; DOA3's
                 * stances lift the thigh higher than DOAU's and the hem cut
                 * into it (Python --skirt-grow=0.005). rb396: only the
                 * costumes that clipped (D2ConvertIn.skirt_grow; Matt and
                 * Gultigargar: on the others it looked worse) */
                WF32p(e + 12, F32p(e + 12) + 0.005);
                WF32p(e + 16, F32p(e + 16) + 0.005);
            }
            if (k == 0x88 && e[1] == 7) WF32p(e + 4, -F32p(e + 4));
            else if (k == 0x88 && e[1] == 2 && (int)F32p(e + 4) != 0) WF32p(e + 8, -F32p(e + 8));
        } else if (e[0] < 15 && is_limb(e[0]) && e[1] == 2) {
            /* a capsule on a limb bone is in DOAU's unrotated axes (legs
             * along -y, arms along x), DOA3's in the limb's own frame (Jann
             * Lee's coats hung on capsules sticking out sideways). Record:
             * axis (0/1/2 as a float), the other two coordinates in axis
             * order, radius, start and end along the axis. */
            int ax = (int)F32p(e + 4), oth[2], no[2], nax, i, k2;
            double o1 = F32p(e + 8), o2 = F32p(e + 12), rad = F32p(e + 16), sv[2], pts[2][3], a0, a1;
            sv[0] = F32p(e + 20); sv[1] = F32p(e + 24);
            if (ax < 0 || ax > 2) fail(x, "collision capsule axis");
            for (i = 0, k2 = 0; i < 3; i++) if (i != ax) oth[k2++] = i;
            for (i = 0; i < 2; i++) {
                double q[3] = { 0.0, 0.0, 0.0 };
                q[ax] = sv[i]; q[oth[0]] = o1; q[oth[1]] = o2;
                rot3(kLimb[e[0]], q[0], q[1], q[2], pts[i]);
            }
            nax = 0;
            for (i = 1; i < 3; i++) if (fabs(pts[0][i] - pts[1][i]) > fabs(pts[0][nax] - pts[1][nax])) nax = i;
            for (i = 0, k2 = 0; i < 3; i++) if (i != nax) no[k2++] = i;
            a0 = pts[0][nax]; a1 = pts[1][nax];
            if (a1 < a0) { double t = a0; a0 = a1; a1 = t; }
            WF32p(e + 4, (double)nax); WF32p(e + 8, pts[0][no[0]]); WF32p(e + 12, pts[0][no[1]]);
            WF32p(e + 16, rad); WF32p(e + 20, a0); WF32p(e + 24, a1);
        }
        bput(x, &out, e, 28);
        p += 28;
    }
    at = cput(cl, out.p, out.n, 16);
    return at;
}
/* conv_coll, once per (list, skirt) */
static uint32_t conv_coll_m(Cloth *cl, uint32_t p, int skirt)
{
    int i;
    uint32_t at;
    for (i = 0; i < cl->nmemo; i++) if (cl->memo[i].p == p && cl->memo[i].skirt == skirt) return cl->memo[i].at;
    at = conv_coll(cl, p, skirt);
    if (cl->nmemo < 64) { cl->memo[cl->nmemo].p = p; cl->memo[cl->nmemo].skirt = skirt; cl->memo[cl->nmemo].at = at; cl->nmemo++; }
    return at;
}

static void turn_cloth2(Cloth *cl, uint8_t *r, int bone, uint32_t base, uint32_t dflags)
{
    Ctx *x = cl->v->c;
    const double (*R)[3] = kLimb[bone];
    int cols = r[5], i, ax = r[1], nax;
    uint32_t q;
    double e[3] = { 0, 0, 0 }, d[3];
#define TAT(p) ((p) - base)
#define TCHK(o, len_) do { if ((size_t)(o) + (len_) > cl->tail.n) fail(x, "cloth tail offset"); } while (0)
    q = U32p(r + 0x40);
    for (i = 0; i < (q ? cols : 0); i++) {
        uint8_t *p = cl->tail.p + TAT(q) + 16 * i;
        double o[3];
        TCHK(TAT(q) + 16 * i, 12);
        rot3(R, F32p(p), F32p(p + 4), F32p(p + 8), o);
        WF32p(p, o[0]); WF32p(p + 4, o[1]); WF32p(p + 8, o[2]);
    }
    /* rb378: offsets of a 0x100 grid are turned at run time (recomp
     * sub_0003DE90) by the frame from the column direction T: columns
     * C = A x B, A = -T, B = (0, T.z, -T.y). DOAU hangs along -y, so that
     * frame is identity at rest there; in DOA3's limb frame the rest frame is
     * F = [C A B] for T = R (0, -1, 0), and the offsets turned once more by
     * it (lei04's pant cuffs, flipped front to back, stood out from the leg).
     * Store F^T R o so that F turns them back to R o at rest. */
    double F[3][3];
    int turn100 = (dflags & 0x100) != 0;   /* DOAU's flags (r has DOA3's) */
    if (turn100) {
        double t[3], A[3], B[3], C[3], la, lb;
        int k;
        rot3(R, 0.0, -1.0, 0.0, t);
        A[0] = -t[0]; A[1] = -t[1]; A[2] = -t[2];
        B[0] = 0.0; B[1] = t[2]; B[2] = -t[1];
        la = sqrt(A[0] * A[0] + A[1] * A[1] + A[2] * A[2]); lb = sqrt(B[1] * B[1] + B[2] * B[2]);
        if (la < 1e-9 || lb < 1e-9) turn100 = 0;
        else {
            for (k = 0; k < 3; k++) { A[k] /= la; B[k] /= lb; }
            C[0] = A[1] * B[2] - A[2] * B[1]; C[1] = A[2] * B[0] - A[0] * B[2]; C[2] = A[0] * B[1] - A[1] * B[0];
            for (k = 0; k < 3; k++) { F[0][k] = C[k]; F[1][k] = A[k]; F[2][k] = B[k]; }   /* rows: F^T */
            logf_(x, "  cloth: grid on limb bone %d turns its offsets (0x100): stored against DOA3's rest frame\n", bone);
        }
    }
    q = U32p(r + 0x58);
    if (q) {
        size_t p = TAT(q);
        while (p < cl->tail.n) {
            double xx, o[3];
            TCHK(p, 12);
            xx = F32p(cl->tail.p + p);
            if (xx == 999.0) {
                p += 16;
                if (p >= cl->tail.n) break;
                continue;
            }
            rot3(R, xx, F32p(cl->tail.p + p + 4), F32p(cl->tail.p + p + 8), o);
            if (turn100) { double o2[3]; rot3((const double (*)[3])F, o[0], o[1], o[2], o2); o[0] = o2[0]; o[1] = o2[1]; o[2] = o2[2]; }
            WF32p(cl->tail.p + p, o[0]); WF32p(cl->tail.p + p + 4, o[1]); WF32p(cl->tail.p + p + 8, o[2]);
            p += 16;
            if (p >= cl->tail.n) break;
        }
    }
    if (ax > 2) fail(x, "cloth hang axis");
    e[ax] = -1.0;
    rot3(R, e[0], e[1], e[2], d);
    nax = 0;
    for (i = 1; i < 3; i++) if (fabs(d[i]) > fabs(d[nax])) nax = i;
    if (d[nax] > 0) { logf_(x, "  cloth: WARNING grid on bone %d hangs along +%c in DOA3, no matching mode\n", bone, "xyz"[nax]); return; }
    r[1] = (uint8_t)nax;
    q = U32p(r + 0x3C);
    for (i = 0; i < (q ? cols : 0); i++) {
        uint8_t *p;
        int32_t a;
        double vv[3], o[3], t;
        int ang;
        TCHK(TAT(q) + 4 * i, 4);
        p = cl->tail.p + TAT(q) + 4 * i;
        a = (int32_t)U32p(p);
        if (a == -1) continue;
        if (ax == 0) { vv[0] = 0.0; vv[1] = sin(a * 9.58738e-05); vv[2] = cos(a * 9.58738e-05); }
        else {
            t = (a + 0x4000) * 9.58738e-05;
            if (ax == 1) { vv[0] = cos(t); vv[1] = 0.0; vv[2] = sin(t); }
            else { vv[0] = cos(t); vv[1] = sin(t); vv[2] = 0.0; }
        }
        rot3(R, vv[0], vv[1], vv[2], o);
        if (nax == 0) ang = (int)pyround(atan2(o[1], o[2]) * 10430.378);
        else if (nax == 1) ang = (int)pyround(atan2(o[2], o[0]) * 10430.378) - 0x4000;
        else ang = (int)pyround(atan2(o[1], o[0]) * 10430.378) - 0x4000;
        W32p(p, (uint32_t)ang);
    }
    logf_(x, "  cloth: grid on limb bone %d turned (hang axis %c -> %c)\n", bone, "xyz"[ax], "xyz"[nax]);
#undef TAT
#undef TCHK
}

typedef struct { uint8_t off[16]; int has_off; uint32_t *w; size_t nw; } NodeEnt;
typedef struct { NodeEnt *e; size_t n, cap; } Node;

static uint8_t *convert_cloth(Conv *v, const Cat *C, size_t *out_n)
{
    Ctx *x = v->c;
    Cloth cl;
    struct { uint32_t t, o; } tab[128], nw[256];
    int ntab = 0, nnew = 0, i, nroll = 0;
    uint32_t ovf_at = 0;   /* rb310 */
    uint32_t roll_done[64];   /* rb303: chain offset lists turned */
    uint32_t conv1[256]; int nconv1 = 0;   /* rb315 */
    size_t tab_len;
    memset(&cl, 0, sizeof cl);
    cl.v = v;
    if (C->sb > C->sc || C->sc > C->raw.n) fail(x, "cloth section");
    bput(x, &cl.B, C->raw.p + C->sb, C->sc - C->sb);
    for (i = 0;; i++) {
        uint32_t t = Bu32(&cl, 8 * (size_t)i), o = Bu32(&cl, 8 * (size_t)i + 4);
        if (t == 0xFF) break;
        if (ntab >= 128) fail(x, "cloth table");
        tab[ntab].t = t; tab[ntab].o = o; ntab++;
    }
    tab_len = 8 * (size_t)(ntab + 1);
    {   /* rb315: 0xFE entries after a record are its alternate parameter
         * sets 1, 2, ... (DOAU FUN_000587f0 / FUN_0004fc40, DOA3
         * sub_0003B120 / sub_0003B6E0: the record is set up again from set n
         * when the fighter's selector changes; DOA3's sub_0004A180 and
         * DOAU's FUN_0005b050 pick 1 and 2 by the same states for Ryu and
         * Kasumi: Kasumi's taunt petals, Ryu's Izuna Drop leaves). Kept:
         * sets 1 and 2 of type 0 (rb319: Gen Fu's hat), 1 and 3 records, at most DOA3's 4 groups.
         * Dropped: set 3 and up (DOAU picks it in its own cutscenes, DOA3
         * in other situations). A set that is the record itself becomes
         * offset -1 (DOA3 skips it: nothing set up again). Kept alternates
         * are converted like records of their type (t | 0x100). */
        int n2 = 0, ngrp = 0, j, k, keep, nalt;
        struct { uint32_t t, o; } t2[128];
        for (i = 0; i < ntab; i = j) {
            uint32_t bt = tab[i].t, bo = tab[i].o;
            for (j = i + 1; j < ntab && tab[j].t == 0xFE; j++) {}
            if (bt == 0xFE) continue;
            t2[n2].t = bt; t2[n2].o = bo; n2++;
            nalt = j - i - 1;
            if (!nalt) continue;
            for (keep = 0, k = 0; k < nalt && k < 2; k++)
                if (tab[i + 1 + k].o != bo && tab[i + 1 + k].o != 0xFFFFFFFFu) keep = k + 1;
            if ((bt != 0 && bt != 1 && bt != 3) || !keep || ngrp >= 4) {
                logf_(x, "  cloth: type %u record's %d alternate set(s) dropped\n", bt, nalt);
                continue;
            }
            for (k = 0; k < keep; k++) {
                uint32_t ao = tab[i + 1 + k].o;
                if (ao == bo || ao == 0xFFFFFFFFu) { t2[n2].t = 0x2FE; t2[n2].o = 0xFFFFFFFFu; }
                else { t2[n2].t = 0x100 | bt; t2[n2].o = ao; }
                n2++;
            }
            ngrp++;
            logf_(x, "  cloth: type %u record's alternate sets 1-%d kept (of %d)\n", bt, keep, nalt);
        }
        for (i = 0; i < n2; i++) { tab[i].t = t2[i].t; tab[i].o = t2[i].o; }
        ntab = n2;
    }
    for (i = 0; i < ntab; i++) {
        uint32_t t = tab[i].t, o = tab[i].o;
        int alt = 0;
        if (nnew >= 250) fail(x, "cloth records");
        if (t == 0x2FE) { nw[nnew].t = 0xFE; nw[nnew].o = 0xFFFFFFFFu; nnew++; continue; }
        if (t & 0x100) { alt = 1; t &= 0xFF; }
        if (t == 1) {
            /* rb315: a type-1 record already converted (an alternate set
             * shared with a record) gets a copy: DOA3's loader makes each
             * entry's pointers absolute */
            int k3;
            for (k3 = 0; k3 < nconv1; k3++) if (conv1[k3] == o) break;
            if (k3 < nconv1) {
                uint8_t cp[0x68];
                memcpy(cp, Bat(&cl, o, 0x68), 0x68);
                nw[nnew].t = alt ? 0xFE : t; nw[nnew].o = cput(&cl, cp, 0x68, 16); nnew++;
                logf_(x, "  cloth: type 1 record 0x%x used twice: copied\n", o);
                continue;
            }
            if (nconv1 >= 256) fail(x, "cloth chains");
            conv1[nconv1++] = o;
        }
        if ((t == 0 || t == 1) && *Bat(&cl, o + 1, 1) >= 0x80) {
            /* rb319: DOAU's matrix 0x80 (DOA2.xbe 0x84a0c0: published by a
             * type-0 record, Gen Fu's hat, or by a chain's 0xFFFD object,
             * Helena) is DOA3's 0xFF (0x566360, sub_0003AEB0 / sub_0003AEF0);
             * DOA3 has no second one */
            uint8_t *bp = Bat(&cl, o + 1, 1);
            if (*bp == 0x80) { *bp = 0xFF; logf_(x, "  cloth: type %u on matrix 0x80 -> 0xFF\n", t); }
            else if (*bp != 0xFF) logf_(x, "  cloth: type %u on matrix 0x%x: DOA3 has none\n", t, *bp);
        }
        if (t == 0xE && !alt) {
            /* rb323: DOAU's type 14 is a pauldron (DOA2.xbe FUN_00056540:
             * a rigid object on a bone, turned by the line between two body
             * points; ryu00's shoulder pads), DOA3's type 14 something else
             * (sub_00045E40). Renumbered 0x11, which DOA3 gives an effect
             * slot and never runs; the recomp's sub_00041DC0 runs it. */
            nw[nnew].t = 0x11; nw[nnew].o = o; nnew++;
            logf_(x, "  cloth: type 14 (pauldron, obj %u on bone %u) -> 0x11\n", Bu32(&cl, o + 4), *Bat(&cl, o, 1));
            continue;
        }
        if (t == 0xFA) {
            if (U16p(Bat(&cl, o, 2)) == 0xFFFF) W16p(Bat(&cl, o, 2), 2);
            nw[nnew].t = t; nw[nnew].o = o; nnew++; continue;
        }
        if (t == 1) {
            uint32_t q = Bu32(&cl, o + 0x48);
            int bone;
            if (q) W32p(Bat(&cl, o + 0x48, 4), conv_coll_m(&cl, q, 0));
            if (Bu32(&cl, o + 0x44)) {
                /* +0x44: the chain's base is a vertex of object byte 2
                 * (tin08's shirt-knot tails on its waist mesh). DOAU counts
                 * it from the object's vertex data, DOA3 (sub_0003C080) from
                 * the object's header in the loaded XPR: the same vertex at
                 * its new place (rb298: the knots hung on Tina's back) */
                uint32_t ob = *Bat(&cl, o + 2, 1), oldo = Bu32(&cl, o + 0x44), k, no;
                if (ob >= v->nobj_l) fail(x, "chain anchor object");
                k = oldo / (0x20u + 4u * v->src_wpv[ob]);
                no = v->obj_vb[ob] + 32u * k - v->obj_hdr[ob];
                W32p(Bat(&cl, o + 0x44, 4), no);
                logf_(x, "  cloth: type 1 anchored to obj %u vertex %u (+0x44 0x%x -> 0x%x)\n", ob, k, oldo, no);
            }
            bone = *Bat(&cl, o + 1, 1);
            if (bone < 15 && is_limb(bone)) {
                uint8_t *p = Bat(&cl, o + 0x14, 12);
                double r[3];
                rot3(kLimb[bone], F32p(p), F32p(p + 4), F32p(p + 8), r);
                WF32p(p, r[0]); WF32p(p + 4, r[1]); WF32p(p + 8, r[2]);
                logf_(x, "  cloth: type 1 on limb bone %d, base point turned\n", bone);
                /* the chain's +0x24 vector is in the bone's frame too (Matt:
                 * aya09's shin bandana hung sideways without it) */
                p = Bat(&cl, o + 0x24, 12);
                rot3(kLimb[bone], F32p(p), F32p(p + 4), F32p(p + 8), r);
                WF32p(p, r[0]); WF32p(p + 4, r[1]); WF32p(p + 8, r[2]);
                /* rb303: the segment frames (DOA3 sub_0003D900, DOAU
                 * FUN_00050510: y = -segment, z = (0, -y.z, y.y) normalized,
                 * x = y x z) are built in the bone's frame, so a chain
                 * hanging along DOAU's -y (identity frame) hangs along
                 * DOA3's limb axis with a 90-degree roll (aya09's twisted
                 * shin bandana). Each segment's offsets (+0x50: 16-byte
                 * points up to x 999, one run per segment) become M R u,
                 * M the frame for R(-y). */
                {
                    double ay[3], zz[3], xx[3], zn, u[3];
                    uint32_t q = Bu32(&cl, o + 0x50);
                    int seen = 0, k2, nseg;
                    rot3(kLimb[bone], 0.0, 1.0, 0.0, ay);
                    zn = sqrt(ay[1] * ay[1] + ay[2] * ay[2]);
                    for (k2 = 0; k2 < nroll; k2++) if (roll_done[k2] == q) seen = 1;
                    if (q && zn > 1e-6 && !seen && nroll < 64) {
                        roll_done[nroll++] = q;
                        zz[0] = 0.0; zz[1] = -ay[2] / zn; zz[2] = ay[1] / zn;
                        xx[0] = ay[1] * zz[2] - ay[2] * zz[1];
                        xx[1] = ay[2] * zz[0] - ay[0] * zz[2];
                        xx[2] = ay[0] * zz[1] - ay[1] * zz[0];
                        for (nseg = 0; nseg < *Bat(&cl, o, 1); nseg++) {
                            for (;;) {
                                uint8_t *pt = Bat(&cl, q, 16);
                                if (F32p(pt) == 999.0) break;
                                rot3(kLimb[bone], F32p(pt), F32p(pt + 4), F32p(pt + 8), u);
                                WF32p(pt, xx[0] * u[0] + xx[1] * u[1] + xx[2] * u[2]);
                                WF32p(pt + 4, ay[0] * u[0] + ay[1] * u[1] + ay[2] * u[2]);
                                WF32p(pt + 8, zz[0] * u[0] + zz[1] * u[1] + zz[2] * u[2]);
                                q += 16;
                            }
                            q += 16;
                        }
                        logf_(x, "  cloth: type 1 on limb bone %d, segment offsets turned (%d segments)\n", bone, nseg);
                    }
                }
            }
            nw[nnew].t = alt ? 0xFE : t; nw[nnew].o = o; nnew++; continue;
        }
        if (t == 5) {
            int bone = *Bat(&cl, o, 1);
            if (bone < 15 && is_limb(bone) && Bu32(&cl, o + 0x1C)) {
                uint32_t q = Bu32(&cl, o + 0x1C);
                int k = 0;
                while (Bf32(&cl, q) < 999.0) {
                    uint8_t *p = Bat(&cl, q, 12);
                    double r[3];
                    if (arm_x(v, bone) != 1.0) WF32p(p, F32p(p) * arm_x(v, bone));   /* rb375 */
                    rot3(kLimb[bone], F32p(p), F32p(p + 4), F32p(p + 8), r);
                    WF32p(p, r[0]); WF32p(p + 4, r[1]); WF32p(p + 8, r[2]);
                    q += 16; k++;
                }
                logf_(x, "  cloth: type 5 on limb bone %d, %d points turned\n", bone, k);
            }
            {
                /* rb305: the points are simulated in the record's bone's
                 * frame (+0) but written into the vertices of object +2,
                 * drawn by that object's bone: zac07's and bas05's lower pant
                 * legs (shin objects) under thigh records. DOAU's frames give
                 * the same numbers, DOA3's limb frames don't (the hems sat at
                 * the waist). Byte 1 (unused by DOA3) = 0x80 | the object's
                 * bone: the recomp's sub_00043CC0 turns what it wrote from
                 * the record's frame to the object's. */
                int obm[256], ob = U16p(Bat(&cl, o + 2, 2)), obb;
                obj_bones(C, obm);
                obb = ob < 256 && obm[ob] >= 0 ? obm[ob] : bone;
                if (obb != bone && (is_limb(bone) || is_limb(obb)) && obb < 0x80) {
                    if (Bu32(&cl, o + 0x20))
                        logf_(x, "  cloth: type 5 on bone %d writes obj %d of bone %d with offsets: not handled\n", bone, ob, obb);
                    else {
                        *Bat(&cl, o + 1, 1) = (uint8_t)(0x80 | obb);
                        logf_(x, "  cloth: type 5 on bone %d writes obj %d of bone %d: marked\n", bone, ob, obb);
                    }
                }
            }
            nw[nnew].t = t; nw[nnew].o = o; nnew++; continue;
        }
        if (t == 3 && *Bat(&cl, o + 2, 1) == 2 && C->obj_opaque[*Bat(&cl, o, 1)]) {
            /* an object at a bone in DOAU's pass 0x100 (mode 2) whose
             * materials are all opaque: DOA3's mode 2 (sub_0017E1D0, the
             * sorted list) drew nothing of kas12's pom-pom cores; mode 1 is
             * the opaque draw in both games (rb297) */
            *Bat(&cl, o + 2, 1) = 1;
            logf_(x, "  cloth: type 3 obj %d: opaque, mode 2 -> 1\n", *Bat(&cl, o, 1));
        }
        if (t != 2) { nw[nnew].t = alt ? 0xFE : t; nw[nnew].o = o; nnew++; continue; }
        {
            uint8_t h[0x5C];
            int cols, rows, use_off, nspans, sp, ncl[2], cl_list[2][16], own[2][2], copy = 0, ring, U = 0;
            uint32_t flags, P[16], i44, i58, coll;
            Node *nodes;
            size_t nn, k;
            memcpy(h, Bat(&cl, o, 0x5C), 0x5C);
            cols = h[5]; rows = h[6];
            flags = Bu32(&cl, o + 8);
            for (k = 0; k < 10; k++) P[k] = Bu32(&cl, o + 0x34 + 4 * k);   /* P[(off-0x34)/4] */
#define PK(off) P[((off) - 0x34) / 4]
            use_off = (flags & 0x180) && PK(0x58) != 0;
            i44 = PK(0x44); i58 = use_off ? PK(0x58) : 0;
            nn = (size_t)cols * (size_t)rows;
            nodes = (Node *)amalloc(x, sizeof(Node) * (nn ? nn : 1));
            memset(nodes, 0, sizeof(Node) * (nn ? nn : 1));
            for (k = 0; k < nn; k++) {
                Node *nd = &nodes[k];
                nd->cap = 4;
                nd->e = (NodeEnt *)amalloc(x, sizeof(NodeEnt) * nd->cap);
#define NODE_ADD(nd) do { if ((nd)->n == (nd)->cap) { NodeEnt *ne2 = (NodeEnt *)amalloc(x, sizeof(NodeEnt) * (nd)->cap * 2); \
                    memcpy(ne2, (nd)->e, sizeof(NodeEnt) * (nd)->n); (nd)->e = ne2; (nd)->cap *= 2; } } while (0)
                if (i58) {
                    while (Bf32(&cl, i58) != 999.0) {
                        NodeEnt *ne;
                        Buf g = { 0 };
                        NODE_ADD(nd);
                        ne = &nd->e[nd->n++];
                        memcpy(ne->off, Bat(&cl, i58, 16), 16); ne->has_off = 1;
                        /* DOAU flag 0x100: the offset turns with the cloth
                         * (DOAU FUN_00050a50); w = 1.0 marks it for the
                         * recomp's sub_0003DE90 (DOA3's own offsets: w = 0) */
                        if (flags & 0x100) W32p(ne->off + 12, 0x3F800000u);
                        i58 += 16;
                        for (;;) {
                            uint32_t w = Bu32(&cl, i44);
                            i44 += 4;
                            bu32(x, &g, w);
                            if (!(w & 1)) break;
                        }
                        ne->w = (uint32_t *)g.p; ne->nw = g.n / 4;
                    }
                    i58 += 16;
                } else {
                    NodeEnt *ne;
                    Buf g = { 0 };
                    for (;;) {
                        uint32_t w = Bu32(&cl, i44);
                        i44 += 4;
                        if (w == 0xFFFFFFFFu) break;
                        bu32(x, &g, w);
                        if (!(w & 1)) break;
                    }
                    NODE_ADD(nd);
                    ne = &nd->e[nd->n++];
                    ne->has_off = 0; ne->w = (uint32_t *)g.p; ne->nw = g.n / 4;
                }
#undef NODE_ADD
            }
            coll = PK(0x48) ? conv_coll_m(&cl, PK(0x48), 1) : 0;
            /* DOA3 holds at most 16 columns. A wider grid becomes two halves,
             * each simulating the columns it draws plus a few past both of
             * its seams (so a seam has cloth on both sides, as in DOAU's one
             * grid); each column's vertices are written by one half only. A
             * ring (byte 0 = 0) wraps around. (rb286; the halves used to share one
             * boundary column, and the seams flapped: aya06's hem.) */
            if (cols <= 16) {
                nspans = 1; ncl[0] = cols;
                for (k = 0; k < (size_t)cols; k++) cl_list[0][k] = (int)k;
            } else {
                int m;
                /* byte 0 = 1 is an open strip even with flag 2 and its last
                 * column on the first one's anchor: that's a slit (aya00/01,
                 * Matt: rb287 sewed it shut when it was taken for a ring) */
                copy = 0;
                ring = h[0] == 0;
                U = cols - copy;
                m = U / 2;
                nspans = 2;
                own[0][0] = 0; own[0][1] = m; own[1][0] = m; own[1][1] = U;
                for (sp = 0; sp < 2; sp++) {
                    int o0 = own[sp][0], o1 = own[sp][1], kk = (16 - (o1 - o0)) / 2, a0 = o0 - kk, b0 = o1 + kk, c;
                    if (!ring) {
                        if (a0 < 0) { b0 = b0 - a0 < U ? b0 - a0 : U; a0 = 0; }
                        if (b0 > U) { a0 = a0 - (b0 - U) > 0 ? a0 - (b0 - U) : 0; b0 = U; }
                    }
                    if (b0 - a0 > 16) fail(x, "cloth grid columns");
                    ncl[sp] = b0 - a0;
                    for (c = a0; c < b0; c++) cl_list[sp][c - a0] = ((c % U) + U) % U;
                }
            }
            for (sp = 0; sp < nspans; sp++) {
                uint32_t fl, ptr[10];
                int split = nspans > 1, n = ncl[sp], j;
                uint8_t r[0x5C];
                Buf l44 = { 0 }, l58 = { 0 };
                int ri;
                memcpy(r, h, 0x5C);
                r[0] = split ? 1 : h[0];
                r[5] = (uint8_t)n;
                r[7] = 0xFF;
                fl = split ? (flags & 0xFF & ~0x02u) : (flags & 0xFF);
                if (use_off || split) fl |= 0x80;
                W32p(r + 8, fl);
                for (j = 0; j < n; j++) {
                    int ci = cl_list[sp][j], srcs[2], ns = 0, si;
                    if (!split) srcs[ns++] = ci;
                    else if (ci >= own[sp][0] && ci < own[sp][1]) {
                        srcs[ns++] = ci;
                        if (copy && ci == 0) srcs[ns++] = U;
                    }
                    for (ri = 0; ri < rows; ri++) {
                        for (si = 0; si < ns; si++) {
                            Node *nd = &nodes[(uint32_t)srcs[si] * (uint32_t)rows + (uint32_t)ri];
                            size_t e2, w2;
                            for (e2 = 0; e2 < nd->n; e2++) {
                                if (nd->e[e2].has_off) bput(x, &l58, nd->e[e2].off, 16);
                                else if (split) { bf32(x, &l58, 0.0); bf32(x, &l58, 0.0); bf32(x, &l58, 0.0); bf32(x, &l58, 0.0); }
                                for (w2 = 0; w2 < nd->e[e2].nw; w2++) bu32(x, &l44, nd->e[e2].w[w2]);
                            }
                        }
                        bf32(x, &l58, 999.0); bf32(x, &l58, 999.0); bf32(x, &l58, 999.0); bf32(x, &l58, 0.0);
                    }
                }
#define SL(off, stride) (PK(off) ? sl_cols(&cl, PK(off), (stride), cl_list[sp], n) : 0)
                ptr[0] = PK(0x34) ? cput(&cl, Bat(&cl, PK(0x34), 4 * (size_t)rows), 4 * (size_t)rows, 16) : 0;
                ptr[1] = SL(0x38, 4);
                ptr[2] = SL(0x3C, 4);
                ptr[3] = SL(0x40, 16);
                ptr[4] = cput(&cl, l44.p, l44.n, 4);
                ptr[5] = coll; ptr[6] = 0; ptr[7] = 0; ptr[8] = 0;
                if ((fl & 0x08) && PK(0x50)) {
                    /* rb321: flag 8 hangs each column's top from a vertex of
                     * object +4 (hik00's coat tails from the coat's hem; DOA2.xbe
                     * FUN_00051110, DOA3 sub_0003E520): +0x50 = a vertex offset
                     * per column. DOAU counts it in the object's vertex data
                     * (-1: the column's own anchor), DOA3 from the object's
                     * header in the loaded XPR and has no -1. The list was
                     * dropped (DOA3 read the anchors from address 0: the tails
                     * rode under the hips). */
                    Buf l50 = { 0 };
                    uint32_t ob = h[4];
                    int bad = ob >= v->nobj_l;
                    for (j = 0; j < n && !bad; j++) {
                        uint32_t off = Bu32(&cl, PK(0x50) + 4u * (uint32_t)cl_list[sp][j]), kk;
                        if (off == 0xFFFFFFFFu) { bad = 1; break; }
                        kk = off / (0x20u + 4u * v->src_wpv[ob]);
                        bu32(x, &l50, v->obj_vb[ob] + 32u * kk - v->obj_hdr[ob]);
                    }
                    if (bad) { fl &= ~0x08u; W32p(r + 8, fl); logf_(x, "  cloth: type 2 obj %d: vertex anchors dropped (a column has its own)\n", h[4]); }
                    else {
                        ptr[7] = cput(&cl, l50.p, l50.n, 4);
                        logf_(x, "  cloth: type 2 on obj %u's vertices: %d anchors moved\n", ob, n);
                    }
                }
                ptr[9] = (use_off || split) ? cput(&cl, l58.p, l58.n, 16) : 0;
#undef SL
                for (k = 0; k < 10; k++) W32p(r + 0x34 + 4 * k, ptr[k]);
                if (h[2] < 15 && is_limb(h[2])) turn_cloth2(&cl, r, h[2], (uint32_t)cl.B.n, U32p(h + 8));
                if (nnew >= 250) fail(x, "cloth records");
                nw[nnew].t = 2; nw[nnew].o = cput(&cl, r, 0x5C, 16); nnew++;
                if (split)
                    logf_(x, "  cloth: type 2 obj %d bone %d cols %d-%d of %d (%d columns, overlap) rows %d flags 0x%x -> 0x%x\n", h[4], h[2], own[sp][0], own[sp][1] - 1, cols, n, rows, flags, fl);
                else
                    logf_(x, "  cloth: type 2 obj %d bone %d cols 0-%d of %d rows %d flags 0x%x -> 0x%x\n", h[4], h[2], cols - 1, cols, rows, flags, fl);
            }
#undef PK
        }
    }
    {   /* DOA3's per-character cloth block (0x216E0 at 0x4E0758, set up by
         * sub_0003B120) holds at most: type 0: 3, type 1: 40, type 2: 8,
         * type 3: 2 (the next ones run into type 4's area), type 4: 4,
         * type 5: 16, type 0xE: 2. Past that the setup writes over the next
         * array (bas03's 51 chains crashed the game, Gultigargar): the
         * costume is not converted (a DOA3 costume is shown instead).
         * Chains past 40 go to an overflow list instead (rb310). */
        int cnt[256] = { 0 };
        static const int cap[][2] = { { 0, 3 }, { 1, 40 }, { 2, 8 }, { 4, 4 }, { 5, 16 }, { 0xE, 2 } };
        size_t q;
        for (i = 0; i < nnew; i++) cnt[nw[i].t & 0xFF]++;
        if (cnt[1] > 40) {
            /* rb310: chains past DOA3's 40 (bas03: 57) leave the table for
             * an overflow list the recomp runs (recomp_manual.c, sub_00045710
             * / sub_0003B120 / sub_0003B850 overrides). The table's 0xFF
             * terminator (whose offset DOA3 never reads) points to a header
             * in section B: 'OVF1', count, the runtime records' area (0x68
             * each, as sub_0003BCE0 fills them at block +0xC), their node
             * area (0x40 per segment, as at block +0x14E54), then each file
             * record's offset. The two areas are zeros in the file: the CAT
             * buffer is per fighter, so the runtime state lives there. */
            uint32_t ovo[256], rt, nd, segs = 0;
            int no = 0, seen = 0, k;
            Buf z = { 0 }, hb = { 0 };
            size_t zz;
            int drop = 0;
            for (i = 0, k = 0; i < nnew; i++) {
                if (nw[i].t == 0xFE) {   /* rb315: an overflow chain's alternates go */
                    if (!drop) nw[k++] = nw[i];
                    continue;
                }
                drop = 0;
                if (nw[i].t == 1 && seen++ >= 40) {
                    if (no >= 256) fail(x, "cloth chains");
                    ovo[no++] = nw[i].o; segs += *Bat(&cl, nw[i].o, 1);
                    drop = 1;
                    continue;
                }
                nw[k++] = nw[i];
            }
            nnew = k; cnt[1] = 40;
            for (zz = 0; zz < 0x68u * (size_t)no; zz++) bu8(x, &z, 0);
            rt = cput(&cl, z.p, z.n, 16);
            z.n = 0;
            for (zz = 0; zz < 0x40u * (size_t)segs; zz++) bu8(x, &z, 0);
            nd = cput(&cl, z.p, z.n ? z.n : 1, 16);
            bput(x, &hb, "OVF1", 4); bu32(x, &hb, (uint32_t)no); bu32(x, &hb, rt); bu32(x, &hb, nd);
            for (k = 0; k < no; k++) bu32(x, &hb, ovo[k]);
            ovf_at = cput(&cl, hb.p, hb.n, 16);
            logf_(x, "  cloth: %d chains past DOA3's 40 go to the recomp's overflow list (%u segments)\n", no, segs);
        }
        for (q = 0; q < sizeof cap / sizeof cap[0]; q++)
            if (cnt[cap[q][0]] > cap[q][1])
                fail(x, "%d cloth records of type %d, DOA3 holds %d", cnt[cap[q][0]], cap[q][0], cap[q][1]);
        if (cnt[3] > 2 && cnt[4])
            fail(x, "%d cloth records of type 3 with type 4 ones, DOA3 holds 2", cnt[3]);
    }
    if (v->ref.p) {
        /* rb410: DOA3's type 0xB records are story-cutscene props (Matt:
         * Bayman's knife in his fight 6 intro, Snow stage, against
         * Hayabusa). The handler (sub_00042430, drawing through
         * sub_000423F0) runs while the cutscene number at 0x5A2815 matches
         * the record's +2 (0x3D there) and draws the stage object named at
         * +0x1A (bit 15: the stage's table; stgSNW object 0 is the knife) on
         * the record's bone (+0: sam 5, ryu 3) over the frames listed from
         * +0x1C. DOAU has no such record, so a converted costume never held
         * the knife (DOA3_KNIFE_LOG, rb409). The DOA3 reference costume's
         * (sam00, ryu00) are copied as they are: 0x44 bytes, nothing for the
         * loader to relocate (sub_00045770 skips type 0xB).
         * The table often has no room for another entry (ryu00 / ryu01 /
         * ryu08 / sam01 / sam06: arrays follow it), so the records are listed
         * in a header the table's 0xFF terminator points to: 'XTB1', count,
         * a scratch area for the table with them added, the 'OVF1' header
         * (rb310) or 0, then (type, offset) pairs. The recomp's loader
         * override makes them absolute and its sub_0003B120 override passes
         * the setup the longer table (recomp_manual.c). */
        Blob d = v->ref;
        uint32_t w[5], key, k, hb, ext[8][2], ne = 0;
        for (k = 0; k < 5; k++) w[k] = U32(x, &d, 4 * k);
        key = w[1] == 0x14 ? 0 : w[0] >> 5;
        for (k = 1; k < 5; k++) { w[k] ^= key; key = (uint32_t)(((uint64_t)key * 5 & 0xFFFFFFFFu) / 7); }
        hb = w[2];
        /* rb412: and the type-3 record whose alternate sets (0xFE entries
         * after it) hold the knife after Bayman catches Hayabusa's throw
         * (sam00: 00 10 00 0B, sets 1 / 2 00 10 01 0B: drawn by the cloth
         * runner sub_0003B850 in scene 0x3D, rb411's log). DOA3 keeps at
         * most 2 type-3 records and none beside type-4 ones (rb309), so it
         * is added only to a costume with neither (every converted Bayman;
         * no converted Hayabusa), and only after a type-0xB prop. 0x1C bytes
         * a set, nothing relocated; a set of -1 stays -1. */
        int has34 = 0, take3 = 0;
        for (k = 0; k < (uint32_t)nnew; k++) if (nw[k].t == 3 || nw[k].t == 4) has34 = 1;
        if (hb && hb < d.n) {
            for (k = 0; hb + 8 * (k + 1) <= d.n && ne < 8; k++) {
                uint32_t t = U32(x, &d, hb + 8 * k), o = U32(x, &d, hb + 8 * k + 4);
                if (t == 0xFF) break;
                if (t == 0xFE && take3) {
                    ext[ne][0] = 0xFE;
                    ext[ne][1] = o == 0xFFFFFFFFu || hb + (size_t)o + 0x1C > d.n ? 0xFFFFFFFFu : cput(&cl, d.p + hb + o, 0x1C, 16);
                    ne++;
                    continue;
                }
                take3 = 0;
                if (t == 3 && ne && !has34 && hb + (size_t)o + 0x1C <= d.n && d.p[hb + o + 3] == 0xB && k + 1 < 256 &&
                    U32(x, &d, hb + 8 * (k + 1)) == 0xFE) {
                    ext[ne][0] = 3; ext[ne][1] = cput(&cl, d.p + hb + o, 0x1C, 16); ne++;
                    take3 = 1;
                    logf_(x, "  cloth: cutscene hand prop (type 3 with its alternate sets) from the DOA3 reference costume\n");
                    continue;
                }
                if (t != 0xB || hb + (size_t)o + 0x44 > d.n) continue;
                ext[ne][0] = 0xB; ext[ne][1] = cput(&cl, d.p + hb + o, 0x44, 16); ne++;
                logf_(x, "  cloth: cutscene prop (type 0xB, scene 0x%x, bone %u) from the DOA3 reference costume\n",
                      d.p[hb + o + 2], d.p[hb + o]);
            }
        }
        if (ne) {
            Buf z = { 0 }, hd = { 0 };
            size_t zz;
            uint32_t scr;
            for (zz = 0; zz < 8 * ((size_t)nnew + ne + 1); zz++) bu8(x, &z, 0);
            scr = cput(&cl, z.p, z.n, 16);
            bput(x, &hd, "XTB1", 4); bu32(x, &hd, ne); bu32(x, &hd, scr); bu32(x, &hd, ovf_at);
            for (k = 0; k < ne; k++) { bu32(x, &hd, ext[k][0]); bu32(x, &hd, ext[k][1]); }
            ovf_at = cput(&cl, hd.p, hd.n, 16);
        }
    }
    if (8 * (size_t)(nnew + 1) > tab_len) {
        /* A split grid needs a longer table than DOAU's slot (Ein's coats).
         * The table is followed by the first type-1 record's +0x50 array
         * (its +0x54/+0x58 arrays after it): that array moves to the tail
         * and the table grows into its place. */
        /* Or it is a type-2 record's anchors (+0x40, 16 bytes a column;
         * Jann Lee): every type-2 record was rebuilt in the tail above, so
         * the old one's arrays are no longer used and the table takes the
         * space. */
        size_t need = 8 * (size_t)(nnew + 1), end = 0;
        int k, mv = -1, g2 = -1;
        for (k = 0; k < ntab && g2 < 0; k++) if (tab[k].t == 2 && Bu32(&cl, tab[k].o + 0x40) == tab_len) g2 = k;
        for (k = 0; k < ntab && mv < 0; k++) if (tab[k].t == 1 && Bu32(&cl, tab[k].o + 0x50) == tab_len) mv = k;
        if (g2 >= 0) {
            end = tab_len + 16 * (size_t)*Bat(&cl, tab[g2].o + 5, 1);
            if (need > end) fail(x, "cloth table grew past its slot");
            logf_(x, "  cloth: table grows to %d entries, over the old type-2 anchors at 0x%zx (0x%zx bytes, rebuilt in the tail)\n",
                  nnew, tab_len, end - tab_len);
        } else {
            if (mv >= 0) {
                uint32_t e1 = Bu32(&cl, tab[mv].o + 0x54), e2 = Bu32(&cl, tab[mv].o + 0x58);
                if (e1 > tab_len) end = e1;
                if (e2 > tab_len && (!end || e2 < end)) end = e2;
            }
            if (!end || need > end || end > cl.B.n) fail(x, "cloth table grew past its slot");
            W32p(Bat(&cl, tab[mv].o + 0x50, 4), cput(&cl, cl.B.p + tab_len, end - tab_len, 16));
            logf_(x, "  cloth: table grows to %d entries; the type-1 array at 0x%zx (0x%zx bytes) moves to the tail\n",
                  nnew, tab_len, end - tab_len);
        }
        tab_len = need;
    }
    {
        uint8_t *T = cl.B.p;
        size_t at = 0;
        for (i = 0; i < nnew; i++) { W32p(T + at, nw[i].t); W32p(T + at + 4, nw[i].o); at += 8; }
        W32p(T + at, 0xFF); W32p(T + at + 4, ovf_at); at += 8;   /* rb310: overflow chains */
        memset(T + at, 0, tab_len - at);
    }
    {
        Buf out = { 0 };
        bput(x, &out, cl.B.p, cl.B.n);
        bput(x, &out, cl.tail.p, cl.tail.n);
        *out_n = out.n;
        return out.p;
    }
}

/* ── joints (section D) ─────────────────────────────────────────────────── */
static void convert_joint(Conv *v, uint8_t *d, size_t dn, uint32_t p, uint32_t offA, uint32_t offM,
                          int b1, int b2, double b1_sx, double b2_sx, const double *b2_off)
{
    Ctx *x = v->c;
    const double (*R1)[3] = bone_R(b1), (*R2)[3] = bone_R(b2);
    double B[3][3], T2[3][3];
    size_t m0 = offM - p, nrows, a0 = offA - p, nw, k;
    int r, cc;
    const double (**frames)[3];
    int *in_r2;
    size_t nf = 0, capf;
    if (offM < p || offA < offM || a0 > dn || m0 + 16 * 10 > dn) fail(x, "joint descriptor");
    transpose3(R2, T2);
    matmul3(R1, T2, B);
    for (r = 0; r < 3; r++) {
        for (cc = 0; cc < 4; cc++) WF32p(d + m0 + 16 * (2 * r) + 4 * cc, cc < 3 && cc == r ? 1.0 : 0.0);
        for (cc = 0; cc < 3; cc++) WF32p(d + m0 + 16 * (2 * r + 1) + 4 * cc, B[r][cc]);
        WF32p(d + m0 + 16 * (2 * r + 1) + 12, 0.0);
    }
    nrows = (offA - offM) / 16;
    nw = (dn - a0) / 4;
    capf = nrows + 8;
    frames = (const double (**)[3])amalloc(x, sizeof(void *) * capf);
    in_r2 = (int *)amalloc(x, sizeof(int) * capf);
    {
        size_t q = 0;
#define WJ(i) ((i) < nw ? U32p(d + a0 + 4 * (i)) : (fail(x, "joint weights"), 0u))
        while (q < nw && WJ(q) != 0) {
            uint32_t sid = WJ(q);
            q++;
            for (;;) {
                while (WJ(q) != 0xFFFFFFFFu) q++;
                q++;
                if (nf >= capf) fail(x, "joint groups");
                frames[nf] = sid >= 16 ? R2 : R1; in_r2[nf] = sid >= 16; nf++;
                if (WJ(q) == 0xFFFFFFFFu) { q++; break; }
            }
        }
#undef WJ
    }
    if (nrows < 10 || nf != (nrows - 10) / 2) fail(x, "seam rows do not match the weight groups");
    for (k = 6; k < nrows; k++) {
        const double (*R)[3] = (k == 6 || k == 9) ? R1 : k < 10 ? R2 : frames[(k - 10) / 2];
        uint8_t *rp = d + m0 + 16 * k;
        double xx = F32p(rp), y = F32p(rp + 4), z = F32p(rp + 8), w = F32p(rp + 12), o[3];
        /* rb375: arm stretch (x in the DOAU frame) before bone2's offset */
        if (b2_sx != 1.0 && (k == 7 || k == 8 || (k >= 10 && (k - 10) % 2 == 0 && in_r2[(k - 10) / 2]))) xx = xx * b2_sx;
        if (b1_sx != 1.0 && (k == 6 || k == 9 || (k >= 10 && (k - 10) % 2 == 0 && !in_r2[(k - 10) / 2]))) xx = xx * b1_sx;
        if (b2_off && (k == 7 || k == 8 || (k >= 10 && (k - 10) % 2 == 0 && in_r2[(k - 10) / 2]))) {
            xx = xx + b2_off[0]; y = y + b2_off[1]; z = z + b2_off[2];
        }
        rot3(R, xx, y, z, o);
        WF32p(rp, o[0]); WF32p(rp + 4, o[1]); WF32p(rp + 8, o[2]); WF32p(rp + 12, w);
    }
}

/* ── build CAT ──────────────────────────────────────────────────────────── */
static int cmp_u32(const void *a, const void *b)
{
    uint32_t x = *(const uint32_t *)a, y = *(const uint32_t *)b;
    return x < y ? -1 : x > y;
}
static uint8_t *build_cat(Conv *v, Cat *C, size_t *out_n)
{
    Ctx *x = v->c;
    Buf s = { 0 }, A = { 0 }, Bsec = { 0 }, Cm = { 0 }, D = { 0 }, out = { 0 };
    uint32_t words[16];
    int nwd = 0, b, glow_on, glow_word = -1, anim_word = -1;
    uint32_t anim_at[4];
    uint8_t *p;
    size_t n;
    bu8(x, &s, 0xFE);
    for (b = 0; b < 15; b++) bu8(x, &s, C->main_[b] >= 0 ? (unsigned)C->main_[b] : 0xE0);
    /* eyes: Zack's sunglasses costumes have none (no 0xFD group) */
    if (C->has_eyeL && C->has_eyeR) { bu8(x, &s, 0xFD); bu8(x, &s, (unsigned)C->eyeL); bu8(x, &s, (unsigned)C->eyeR); }
    if (C->has_special) { bu8(x, &s, 0xFB); bu8(x, &s, (unsigned)C->specialL); bu8(x, &s, (unsigned)C->specialR); }
    bu8(x, &s, 0xF9);
    for (b = 0; b < 15; b++) bu8(x, &s, C->low[b] >= 0 ? (unsigned)C->low[b] : 0xE0);
    bu8(x, &s, 0xF8);
    bput(x, &s, C->shadow, (size_t)C->nshadow);
    if (C->nfx) {   /* rb316: effect objects, as DOA3's own (kas00: F7 02 03 04 E0) */
        bu8(x, &s, 0xF7);
        for (b = 0; b < 4; b++) bu8(x, &s, b < C->nfx && C->fx[b] < 0xE0 ? C->fx[b] : 0xE0);
        logf_(x, "  effect objects: %d (first %d)\n", C->nfx, C->fx[0]);
    }
    bu8(x, &s, 0xFF);
    glow_on = C->has_glow && v->nglow;
    words[nwd++] = 0x100; words[nwd++] = 1; words[nwd++] = 0;
    if (glow_on) { words[nwd++] = 0x0B; words[nwd++] = 0xFFFFFFFFu; glow_word = 4; }
    if (C->reflect_out) { words[nwd++] = 0x0D; words[nwd++] = C->reflect_out; }
    if (C->nanim) { words[nwd++] = 4; words[nwd++] = 0; anim_word = nwd - 1; }
    words[nwd++] = 0;
    while (nwd < 6) words[nwd++] = 0;
    words[2] = (uint32_t)(4 * nwd);
    if (anim_word >= 0) {
        /* rb317: DOA3's type 4 is a list of scripts (sub_0004AEA0, relocated
         * by sub_00049640), run every frame; written as DOA3's own zac02:
         * 22 (stop while paused), 11 c 01 (counter c + 1), 12 c step (stop
         * below step), 01 1 obj n pairs (sub_0004ADC0: the object's texture
         * a becomes b), 10 c 00 (counter c = 0), 00 (end) */
        Buf sc = { 0 };
        uint32_t base = (uint32_t)(4 * nwd) + (uint32_t)s.n, lst, at;
        int k, q;
        base = (base + 3) & ~3u;
        lst = base;
        at = lst + 4u * (uint32_t)(C->nanim + 1);
        for (k = 0; k < C->nanim; k++) {
            uint32_t st = at + (uint32_t)sc.n;
            int n2 = C->anim[k].n;
            bu8(x, &sc, 0x22);
            bu8(x, &sc, 0x11); bu8(x, &sc, (unsigned)k); bu8(x, &sc, 1);
            bu8(x, &sc, 0x12); bu8(x, &sc, (unsigned)k); bu8(x, &sc, (unsigned)C->anim[k].step);
            bu8(x, &sc, 0x01); bu8(x, &sc, 1); bu8(x, &sc, (unsigned)C->anim[k].obj); bu8(x, &sc, (unsigned)n2);
            for (q = 0; q < n2; q++) {
                int pa = C->anim[k].tex[q], pb = C->anim[k].tex[(q + 1) % n2], r;
                for (r = 0; r < C->ntr; r++) if (C->trk[r] == pa) { pa = C->trv[r]; break; }
                for (r = 0; r < C->ntr; r++) if (C->trk[r] == pb) { pb = C->trv[r]; break; }
                bu8(x, &sc, (unsigned)pa); bu8(x, &sc, (unsigned)pb);
            }
            bu8(x, &sc, 0x10); bu8(x, &sc, (unsigned)k); bu8(x, &sc, 0);
            bu8(x, &sc, 0);
            anim_at[k] = st;
            logf_(x, "  texture animation: obj %d, %d textures from %d, a step every %d frames\n",
                  C->anim[k].obj, n2, C->anim[k].tex[0], C->anim[k].step);
        }
        words[anim_word] = lst;
        for (b = 0; b < nwd; b++) bu32(x, &A, words[b]);
        bput(x, &A, s.p, s.n);
        bpad(x, &A, 4, 0);
        for (k = 0; k < C->nanim; k++) bu32(x, &A, anim_at[k]);
        bu32(x, &A, 0);
        bput(x, &A, sc.p, sc.n);
    } else {
        for (b = 0; b < nwd; b++) bu32(x, &A, words[b]);
        bput(x, &A, s.p, s.n);
    }
    bpad(x, &A, 16, 0);
    p = convert_cloth(v, C, &n);
    bput(x, &Bsec, p, n);
    bpad(x, &Bsec, 16, 0);
    p = build_lnk(v, C, &n);
    if (p) bput(x, &Cm, p, n);
    else { bu32(x, &Cm, 7); bfill(x, &Cm, 0xFF, 28); }
    bpad(x, &Cm, 16, 0);
    {   /* section D */
        Blob Ds;
        uint32_t ptrs[128], real[130], nptr = 0, nreal = 0, q, i, nkeep = 0;
        struct { uint32_t q, offA, offM; Buf body; } keep[64];
        if (C->sd > C->raw.n) fail(x, "joint section");
        Ds.p = C->raw.p + C->sd; Ds.n = C->raw.n - C->sd;
        for (;;) {
            q = U32(x, &Ds, 4 * nptr);
            if (q == 0) break;
            if (nptr >= 128) fail(x, "joint table");
            ptrs[nptr++] = q;
        }
        for (i = 0; i < nptr; i++) if (ptrs[i] > 1) real[nreal++] = ptrs[i];
        qsort(real, nreal, 4, cmp_u32);
        real[nreal++] = (uint32_t)Ds.n;
        for (i = 0; i < nptr; i++) {
            uint32_t offA, offM, w, obj, b1, b2, fl, L, r;
            const double *b2_off = NULL;
            double b1_sx, b2_sx;
            Buf body = { 0 };
            q = ptrs[i];
            if (q <= 1) continue;
            for (r = 0; r < nreal && real[r] != q; r++) {}
            L = real[r + 1] - q;
            offA = U32(x, &Ds, q); offM = U32(x, &Ds, q + 4); w = U32(x, &Ds, q + 8);
            obj = w & 0xFF; b1 = (w >> 8) & 0xFF; b2 = (w >> 16) & 0xFF; fl = w >> 24;
            if (fl == 0xFC) continue;
            b1_sx = arm_x(v, (int)b1); b2_sx = arm_x(v, (int)b2);   /* rb375: DOAU bone numbers */
            if (b2 == 28) b2_off = v->skel[5];
            else if (b2 == 29) b2_off = v->skel[11];
            if (b2 == 24 || b2 == 28) b2 = 19; else if (b2 == 25 || b2 == 29) b2 = 20;
            if (b1 > 20 || b2 > 20) logf_(x, "  WARNING: joint obj %u uses bone %u/%u, which DOA3 does not have\n", obj, b1, b2);
            need(x, &Ds, q, L);
            bput(x, &body, Ds.p + q, L);
            convert_joint(v, body.p, body.n, q, offA, offM, (int)b1, (int)b2, b1_sx, b2_sx, b2_off);
            W32p(body.p + 8, obj | b1 << 8 | b2 << 16 | fl << 24);
            if (nkeep >= 64) fail(x, "joints");
            keep[nkeep].q = q; keep[nkeep].offA = offA; keep[nkeep].offM = offM; keep[nkeep].body = body; nkeep++;
        }
        for (i = 0; i < (uint32_t)C->nsynth; i++) {
            if (nkeep >= 64) fail(x, "joints");
            keep[nkeep].q = 0; keep[nkeep].offA = U32p(C->synth[i].p); keep[nkeep].offM = U32p(C->synth[i].p + 4);
            keep[nkeep].body = C->synth[i]; nkeep++;
        }
        if (nkeep > 16) logf_(x, "  WARNING: %u joints, DOA3 holds 16 per character\n", nkeep);
        bfill(x, &D, 0, 4 * (size_t)(nkeep + 1));
        for (i = 0; i < nkeep; i++) {
            uint32_t np_;
            Buf body = { 0 };
            while (D.n % 16 != keep[i].q % 16) bu8(x, &D, 0);
            np_ = (uint32_t)D.n;
            bput(x, &body, keep[i].body.p, keep[i].body.n);
            W32p(body.p, keep[i].offA - keep[i].q + np_);
            W32p(body.p + 4, keep[i].offM - keep[i].q + np_);
            W32p(D.p + 4 * i, np_);
            bput(x, &D, body.p, body.n);
        }
        W32p(D.p + 4 * nkeep, 0);
        bpad(x, &D, 16, 0);
        logf_(x, "  joints: %u kept of %u\n", nkeep, nptr);
    }
    {
        uint32_t sa = 0x14, sb = sa + (uint32_t)A.n, scc = sb + (uint32_t)Bsec.n, sdd = scc + (uint32_t)Cm.n;
        sdd = (sdd + 15) & ~15u;
        bu32(x, &out, 1); bu32(x, &out, sa); bu32(x, &out, sb); bu32(x, &out, scc); bu32(x, &out, sdd);
        bput(x, &out, A.p, A.n); bput(x, &out, Bsec.p, Bsec.n); bput(x, &out, Cm.p, Cm.n);
        bpad(x, &out, 16, 0);
        if (out.n != sdd) fail(x, "cat layout");
        bput(x, &out, D.p, D.n);
        if (glow_word >= 0) {
            int nk = C->g_nk < 16 ? C->g_nk : 16, k;
            uint32_t at, rel;
            bpad(x, &out, 16, 0);
            at = (uint32_t)out.n;
            bput(x, &out, "GLW2", 4);
            bu8(x, &out, (unsigned)nk); bu8(x, &out, C->g_interp); bu8(x, &out, C->g_cycle); bu8(x, &out, (unsigned)v->nglow);
            bput(x, &out, C->g_times, (size_t)nk); bfill(x, &out, 0, (size_t)(16 - nk));
            for (k = 0; k < (int)v->nglow; k++) bu32(x, &out, v->glow_offs[k]);
            for (k = 0; k < nk; k++) bput(x, &out, C->g_keys[k], 68);
            /* GLW2: then a check word naming this costume's XPR (glow_check,
             * filled in once the XPR is built): the recomp writes the keys
             * only into the XPR it belongs to (rb291: on a costume switch it
             * kept writing into the next costume's XPR, read into the same
             * buffer, and the game's material binding followed the floats as
             * pointers; Matt's costume-select crash) */
            v->glow_chk_at = out.n;
            bu32(x, &out, 0);
            rel = at - sa;
            if (rel <= 0x12) fail(x, "GLW1 offset");
            W32p(out.p + sa + 4 * glow_word, rel);
            logf_(x, "  GLW2 at 0x%X: %d keys, %zu material(s)\n", at, nk, v->nglow);
        }
    }
    if (out.n > 0x80000) logf_(x, "  WARNING: CAT is %zu bytes, over the 512 KB buffer\n", out.n);
    *out_n = out.n;
    return out.p;
}

/* The GLW2 check word: FNV-1a over the bounding spheres (material record
 * +0x10..+0x1F, 16 bytes before the colors' +0x24) of every target
 * material, which nothing rewrites at run time. recomp_manual.c's
 * costume_glow computes the same over the XPR in the slot. */
static uint32_t glow_check(const uint8_t *xpr, size_t xn, const uint32_t *offs, size_t n)
{
    uint32_t h = 0x811C9DC5u;
    size_t i, k;
    for (i = 0; i < n; i++) {
        if (offs[i] < 0x24u || offs[i] > xn) return 0;
        for (k = 0; k < 16; k++) { h ^= xpr[offs[i] - 0x14u + k]; h *= 0x01000193u; }
    }
    return h;
}

/* ── entry ──────────────────────────────────────────────────────────────── */
int doa2u_convert(const D2ConvertIn *in, uint8_t **xpr_out, size_t *xpr_n,
                  uint8_t **cat_out, size_t *cat_n, char *err, size_t errlen,
                  char *log, size_t loglen)
{
    /* the context lives on the heap: its arena list changes after setjmp */
    Ctx *const ctxp = (Ctx *)calloc(1, sizeof(Ctx));
    Conv v;
    Xpr *Xp;
    Cat *Cp;
    uint8_t *xo, *co;
    size_t xn, cn;
    int i, a;
    if (err && errlen) err[0] = 0;
    if (log && loglen) log[0] = 0;
    *xpr_out = *cat_out = NULL; *xpr_n = *cat_n = 0;
    if (!ctxp) { if (err && errlen) snprintf(err, errlen, "out of memory"); return 0; }
    ctxp->err = err; ctxp->errlen = errlen; ctxp->log = log; ctxp->loglen = loglen;
    if (setjmp(ctxp->jb)) { afree_all(ctxp); free(ctxp); return 0; }
    memset(&v, 0, sizeof v);
    v.c = ctxp;
#define ctx (*ctxp)
    for (i = 0; i < 15; i++) for (a = 0; a < 3; a++) v.skel[i][a] = (double)in->skel[i][a];
    for (i = 0; i < 2; i++) for (a = 0; a < 3; a++) v.eye3[i][a] = (double)in->skel[15 + i][a];
    v.ref.p = in->ref_cat; v.ref.n = in->ref_cat_n;
    v.hand_map = in->hand_map; v.hand_map_n = in->hand_map_n;
    v.hip_blend = in->doau_hip_blend;
    v.skirt_grow = in->skirt_grow;
    v.hand_point = in->hand_point;
    if (v.skirt_grow) logf_(&ctx, "  cloth: skirt thigh capsules 0.5 cm thicker\n");
    if (v.hip_blend) logf_(&ctx, "  hips: DOAU's own skin weights (no hip fade)\n");
    Cp = (Cat *)amalloc(&ctx, sizeof(Cat));
    Xp = (Xpr *)amalloc(&ctx, sizeof(Xpr));
    {
        Blob cb = { in->cat, in->cat_n }, xb = { in->xpr, in->xpr_n };
        Cat *C = Cp;
        Xpr *X = Xp;
        parse_doau_cat(&v, C, cb);
        if (in->doau_fighter > 0) add_xbe_shaders(&ctx, C, in->doau_fighter - 1);
        parse_doau_xpr(&v, X, xb);
        v.xsrc = X;
        apply_reflection(&v, X, C);
        {   size_t oi, mi;   /* objects whose materials are all opaque (type-3 mode 2 -> 1) */
            for (oi = 0; oi < X->nobj && oi < 256; oi++) {
                int op = X->objs[oi].nmats > 0;
                for (mi = 0; mi < X->objs[oi].nmats; mi++) if (X->objs[oi].mats[mi].tag & 1) op = 0;
                C->obj_opaque[oi] = (uint8_t)op;
            }
        }
        {   /* an extra (leg) object with no skin weights is a rigid piece on
             * its bone, not a skinned joint (tin07's: 0 vertex groups, 20
             * joints of DOA3's 16): merged into the bone's main object */
            int k2, n2 = 0;
            for (k2 = 0; k2 < C->nextra; k2++) {
                Pair2 e = C->extra[k2];
                int j2, joint = 0;
                /* rb306: an extra (leg) object the joint table drives is a
                 * joint mesh, not a leg piece (kas39 = kas19's ponytail
                 * lists its hips and knees in both; merged as rigid pieces,
                 * the joints lost their meshes) */
                for (j2 = 0; j2 < C->njoints; j2++) if (C->joints[j2].obj == e.obj) joint = 1;
                if (joint) {
                    logf_(&ctx, "  extra object %d (bone %d) is a joint mesh: left to the joint table\n", e.obj, e.bone);
                    continue;
                }
                if ((size_t)e.obj < X->nobj && !X->objs[e.obj].nweights && e.bone >= 0 && e.bone < 15 && C->main_[e.bone] >= 0) {
                    C->rigid[C->nrigid++] = e;
                    logf_(&ctx, "  unskinned extra object %d rides bone %d\n", e.obj, e.bone);
                } else C->extra[n2++] = e;
            }
            C->nextra = n2;
        }
        logf_(&ctx, "  hair (cloth type 3): %d object(s), extra %d, shader records %d\n", C->nhair, C->nextra, C->nshaders);
        eye_origins(&v, X, C, in->doau_fighter - 1);
        arm_setup(&v, in->doau_fighter - 1);
        apply_frames(&v, X, C);
        prep_knee_fill(&v, X, C);
        for (i = 0; i < C->nextra; i++) {
            int b1 = C->extra[i].bone, b2 = b1 == 6 || b1 == 12 ? 2 : b1 == 7 ? 6 : b1 == 13 ? 12 : -1, ng;
            if (b2 < 0) fail(&ctx, "leg piece on bone %d", b1);
            if (C->nsynth >= 8) fail(&ctx, "leg joints");
            synth_leg_joint(&v, X, C->extra[i].obj, b1, b2, &C->synth[C->nsynth], &ng);
            C->nsynth++;
            logf_(&ctx, "  leg joint: obj %d bone %d -> %d, %d vertex groups\n", C->extra[i].obj, b1, b2, ng);
        }
        xo = build_xpr(&v, X, C, &xn);
        co = build_cat(&v, C, &cn);
        if (v.glow_chk_at) W32p(co + v.glow_chk_at, glow_check(xo, xn, v.glow_offs, v.nglow));
    }
    *xpr_out = (uint8_t *)malloc(xn ? xn : 1);
    *cat_out = (uint8_t *)malloc(cn ? cn : 1);
    if (!*xpr_out || !*cat_out) {
        free(*xpr_out); free(*cat_out); *xpr_out = *cat_out = NULL;
        if (err && errlen) snprintf(err, errlen, "out of memory");
        afree_all(ctxp); free(ctxp);
        return 0;
    }
    memcpy(*xpr_out, xo, xn); *xpr_n = xn;
    memcpy(*cat_out, co, cn); *cat_n = cn;
    afree_all(ctxp); free(ctxp);
    return 1;
#undef ctx
}
