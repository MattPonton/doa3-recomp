/* DOA2 Ultimate's Safari: its animals (DOA2.xbe: Safari_CreateActors
 * 0x24B180, Safari_ProcessActors 0x24D920, their paths 0x247D00 on 0x23FC90 /
 * 0x23FE10 / 0x23FF10, the head turning 0x240230 / 0x240040, the fades
 * 0x244CA0 / 0x244E90, the stage events 0x24D330 and the reactions 0x250FC0,
 * the falling leaves 0x245580 / 0x245400 / 0x245780, their part of the
 * river's reflection 0x248B20, of the sounds 0x240C20 and of the replay
 * record 0x243DE0 / 0x243820). safari.c calls it; safari.h lists the calls.
 * docs/SAFARI_PORT.md.
 *
 * Eleven groups on the shared baked-motion player (d2s_fx_motion.c). Their
 * motions are files of the player's DOA2U: sSV_mot.bin whole, and the last
 * part of stage_SV.xpr, which DOA2U reads as motions past the stage's
 * resources (our converted xpr moves those, so the part is read from the
 * original). Everything else (places, skeletons, objects, joints, loops,
 * paths, speeds) is read from the player's DOA2.xbe; the numbers here are
 * where DOA2U's code looks. */
#define RECOMP_GENERATED_CODE
#include "recomp_types.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>
#include "../doa2u_stage.h"
#include "../doa2u_xbe.h"
#include "d2s_fx.h"
#include "safari.h"

uint32_t xbox_HeapAllocHigh(uint32_t size, uint32_t alignment);

#define TAG "[SAFARI]"
#define DEG 182.04445f                  /* 16-bit angle a degree */
#define RAD 10430.378f                  /* 16-bit angle a radian */

/* ── DOA2.xbe ──────────────────────────────────────────────────────────── */
#define X_C50_LIST      0x78ABCCu       /* 5 u32: the fight's */
#define X_C50_FIXED     0x78ABB8u       /* a byte an actor: 1 does not walk in a fight */
#define X_C28_LIST      0x78B7F8u       /* 8 u32 */
#define X_C28_JOINTS_R  0x78B450u       /* the reflection's joints */
#define X_DBC_LIST      0x78BC48u       /* 13 u32 */
#define X_DBC_LOOPS     0x78B850u       /* int by clip */
#define X_DBC_PICK      0x78B864u       /* 11 bytes: the next clip */
#define X_B04_FLYBY     0x78B098u       /* 4 u32: how many round each centre */
#define X_B04_FIGHT     0x78B0A8u
#define X_ALPHA_POS     0x78D5E8u       /* 16 pointers {x, y, z} (0x244CA0) */
#define X_ALPHA_SPHERE  0x78D628u       /* 16 pointers {x, y, z, r} */
#define X_C28_BOX       0x78B184u       /* 0x244E90's {a, b, offset *}: its a, b */
#define X_C14_BOX       0x78CE38u
#define X_C14_SE_AT     0x78CE28u       /* the sound's place on a C14 */
#define X_LEAF_AT       0x78C980u       /* the D9C places, 0x10 each */
#define X_LEAF_OBJ      0x78D714u       /* 3 u32 */

static const void *xa(uint32_t va, uint32_t n) { return doa2u_xbe_at(va, n); }
static uint32_t xu32(uint32_t va) { return doa2u_xbe_u32(va); }
static float xf(uint32_t va) { return doa2u_xbe_f32(va); }
static unsigned rnd(void) { return d2s_fx_rand(); }
static float rndf(void) { return (float)(int)rnd() * 3.0517578e-05f; }

/* ── the groups ────────────────────────────────────────────────────────────
 * Named by DOA2U's pointers (0xE45Cxx). A motion is its offset in
 * sSV_mot.bin, or XM(offset in stage_SV.xpr) (what DOA2U adds to the two
 * files' addresses, 0x24D920). */
enum { C50, C28, C98, B04, BF8, D18, DBC, D9C, B70, C14, B38, N_G };
#define XM(o)     (0x80000000u | (o))
#define XPR_FROM  0x520000u             /* the part of stage_SV.xpr kept */
#define MAX_BONES 32
#define MAX_CLIPS 10
typedef struct {
    int n, bones;
    uint32_t children, offs, objs, joints, sphere, loops, places;
    int twist_part;                     /* the part 0x240040 turns, -1 none */
    int clips;
    uint32_t mot[MAX_CLIPS];
} GDef;
static const GDef k_def[N_G] = {
    /* C50 */ { 18, 0x16, 0x78A910, 0x78A6F0, 0x78A850, 0, 0x78A678, 0x78A69C, 0x78A968, -1, 5, { 0, 0xFAD60, 0x102EC8, 0x11B2F0, XM(0x551A48) } },
    /* C28 */ { 12, 0x20, 0x78B568, 0x78B1D0, 0x78B3D0, 0x78B410, 0x78B164, 0x78B1A0, 0x78B738, -1, 4, { 0x18428, 0x97EA0, 0xC7350, XM(0x527800) } },
    /* C98 */ { 40, 6, 0x78AC8C, 0x78AC00, 0x78AC60, 0, 0x78ABE0, 0x78ABF8, 0x78ACA4, -1, 2, { 0x23DD0, XM(0x541580) } },
    /* B04 */ { 60, 10, 0x78AF8C, 0x78AE98, 0x78AF38, 0, 0x78AE78, 0x78AE90, 0x78B058, -1, 2, { 0x2B3F8, XM(0x560C38) } },
    /* BF8 */ { 2, 0xF, 0x78BE54, 0x78BCC0, 0x78BDB0, 0x78BDD0, 0x78BC7C, 0x78BCAC, 0x78BF30, 2, 4, { 0x4DB48, 0x133718, XM(0x559BB0), 0x1E34E4 } },
    /* D18 */ { 6, 0x17, 0x78C278, 0x78C010, 0x78C180, 0x78C1B0, 0x78BF50, 0x78BF98, 0x78C6F8, 2, 10, { 0x5BB90, 0x141760, 0x147168, 0x157F70, 0x15D978, 0x168D80, XM(0x538E78), 0x1C4B6C, 0x1CEE94, 0x1D91BC } },
    /* DBC */ { 23, 0x10, 0x78B9F8, 0x78B870, 0x78B970, 0, 0x78B818, 0x78B83C, 0x78BAD8, -1, 5, { 0x85FB8, 0xA9518, 0xAF4C0, 0xC13A8, XM(0x54EA70) } },
    /* D9C */ { 12, 0xE, 0x78C948, 0x78C7D8, 0x78C8B8, 0x78C8D4, 0x78C758, 0x78C790, 0x78C980, 3, 6, { 0x16E788, XM(0x54C038), 0x16F760, 0x174BC8, 0x17A030, XM(0x54C038) } },
    /* B70 */ { 12, 5, 0x78CBD0, 0x78CB50, 0x78CBA0, 0x78CBAC, 0x78CAC0, 0x78CAF0, 0x78CBE8, -1, 8, { 0x17EA0C, XM(0x5422A8), XM(0x5422A8), 0x1854F4, 0x18987C, 0x18DC04, 0x17EA0C, 0x17EA0C } },
    /* C14 */ { 2, 0xF, 0x78D040, 0x78CEB8, 0x78CFA8, 0x78CFC8, 0x78CE08, 0x78CE60, 0x78D07C, -1, 7, { XM(0x546630), 0x191F8C, 0x19D394, 0x1A27D4, 0x1ADF9C, 0x1B93A4, XM(0x546630) } },
    /* B38 */ { 40, 4, 0x78B134, 0x78B0D8, 0x78B118, 0, 0x78B0B8, 0x78B0D0, 0x78B144, -1, 2, { 0x4A300, XM(0x57FB40) } },
};
/* a clip's walking speed by frame (floats in sSV_mot.bin) times its rate
 * (0x78A6C4 / 0x78A6D8 and the other groups' pairs) */
typedef struct { uint8_t g; uint16_t clips; uint32_t at, rate; } Speed;
static const Speed k_speed[] = {
    { C50, 1u << 0, 0x1EA56C, 0x78A6D8 }, { C28, 1u << 0, 0x1EB470, 0x78B1C0 }, { D18, 1u << 0, 0x1EAB0C, 0x78BFE8 },
    { D9C, 1u << 0, 0x16F708, 0x78C7C0 }, { B70, 1u << 0 | 1u << 6 | 1u << 7, 0x184F54, 0x78CB30 },
    { C14, 1u << 2, 0x1A261C, 0x78CE98 }, { C14, 1u << 3, 0x1ADBDC, 0x78CE98 }, { C14, 1u << 5, 0x1C47AC, 0x78CE98 },
};
/* a walk along a spline (0x23FC90): keys {x, y, z, w} in DOA2.xbe */
typedef struct { const float *keys; int n, idx; float dur, t; } Path;
typedef struct {
    D2SFxMotion *p;
    uint32_t children, offs, mot[MAX_CLIPS];
    int32_t objs[MAX_BONES], joints[MAX_BONES];
    float sphere[4];
    int16_t loops[MAX_CLIPS][2];
    Path *path;
} Group;
static D2SFxMotion s_pc50[18], s_pc28[12], s_pc98[40], s_pb04[60], s_pbf8[2], s_pd18[6], s_pdbc[23], s_pd9c[12], s_pb70[12], s_pc14[2], s_pb38[40];
static Path s_hc50[18], s_hc28[12], s_hc98[40], s_hd18[6], s_hd9c[6], s_hb70[12], s_hc14[2];
static Group s_g[N_G] = {
    { s_pc50 }, { s_pc28 }, { s_pc98 }, { s_pb04 }, { s_pbf8 }, { s_pd18 }, { s_pdbc }, { s_pd9c }, { s_pb70 }, { s_pc14 }, { s_pb38 },
};
static int32_t s_c28_joints_r[MAX_BONES];
static int s_ok;                        /* 1 loaded, -1 not available */
static uint32_t s_mot, s_mot_n, s_xmot, s_xmot_n;   /* guest */
static D2SFxMotion *s_slot[6];          /* 0xE45BA0: the D9C now in each of its six places, NULL gone */
static int s_near = 1;                  /* 0xE45B7C: BF8 [0], D18 [0], [1] are there */
static int s_n_b04 = 20;
static uint8_t s_hide[2], s_was10[2];   /* 0xE45B34 / 0xE45B94: a fighter the fades leave out */
/* this frame's */
static int s_area, s_fly, s_run, s_back;

static int is(int g, int i, int id) { return s_g[g].p[i].id == id; }
static int even_listed(int slot) { return s_slot[slot] == &s_pd9c[slot * 2]; }
static int odd_listed(int slot) { return s_slot[slot] == &s_pd9c[slot * 2 + 1]; }

/* ── load ──────────────────────────────────────────────────────────────── */
static uint32_t mot_at(uint32_t m)
{
    if (m & 0x80000000u) return s_xmot + (m & 0x7FFFFFFFu) - XPR_FROM;
    return s_mot + m;
}
/* a motion: {frames, a frame's bytes = (bones + 1) * 12, frames...} */
static int mot_ok(uint32_t m, int bones)
{
    uint32_t end = m & 0x80000000u ? s_xmot + s_xmot_n : s_mot + s_mot_n, a = mot_at(m), n;
    if (a + 8u > end) return 0;
    n = MEM32(a);
    return n >= 1u && n <= 10000u && MEM32(a + 4u) == (uint32_t)(bones + 1) * 12u && a + 8u + n * (uint32_t)(bones + 1) * 12u <= end;
}
static uint32_t to_guest(const uint8_t *b, uint32_t n)
{
    uint32_t g = xbox_HeapAllocHigh(n + 16u, 16);
    if (!g) return 0;
    memcpy((void *)XBOX_PTR(g), b, n);
    memset((void *)XBOX_PTR(g + n), 0, 16);
    return g;
}
static int ids16(int32_t *o, uint32_t va, int n)
{
    const uint8_t *p = (const uint8_t *)xa(va, (uint32_t)n * 2u);
    int i;
    for (i = 0; i < MAX_BONES; i++) o[i] = -1;
    if (!p) return 0;
    for (i = 0; i < n; i++) { uint32_t v = (uint32_t)p[i * 2] | (uint32_t)p[i * 2 + 1] << 8; o[i] = v == 0xFFFFu ? -1 : (int32_t)v; }
    return 1;
}
/* a children table (pointers to lists ended by -1) into guest memory */
static uint32_t children_to_guest(uint32_t va, int bones)
{
    uint32_t lists[MAX_BONES][MAX_BONES + 1], n[MAX_BONES], total = 0, g, at;
    int i;
    for (i = 0; i < bones; i++) {
        uint32_t p = xu32(va + (uint32_t)i * 4u);
        n[i] = 0;
        if (!p) continue;
        for (;;) {
            uint32_t v = xu32(p + n[i] * 4u);
            if (v != 0xFFFFFFFFu && (v >= (uint32_t)bones || n[i] >= MAX_BONES)) return 0;
            lists[i][n[i]++] = v;
            if (v == 0xFFFFFFFFu) break;
        }
        total += n[i];
    }
    g = xbox_HeapAllocHigh(((uint32_t)bones + total) * 4u, 16);
    if (!g) return 0;
    at = g + (uint32_t)bones * 4u;
    for (i = 0; i < bones; i++) {
        uint32_t k;
        MEM32(g + (uint32_t)i * 4u) = n[i] ? at : 0u;
        for (k = 0; k < n[i]; k++, at += 4u) MEM32(at) = lists[i][k];
    }
    return g;
}
static int group_load(int k)
{
    const GDef *d = &k_def[k];
    Group *g = &s_g[k];
    const void *offs = xa(d->offs, (uint32_t)d->bones * 16u), *sph = xa(d->sphere, 16), *lp = xa(d->loops, (uint32_t)d->clips * 4u);
    int i;
    if (!offs || !sph || !lp || !xa(d->places, 32) || !ids16(g->objs, d->objs, d->bones)) return 0;
    if (d->joints) { if (!ids16(g->joints, d->joints, d->bones)) return 0; }
    memcpy(g->sphere, sph, 16);
    memcpy(g->loops, lp, (size_t)d->clips * 4u);
    g->offs = to_guest((const uint8_t *)offs, (uint32_t)d->bones * 16u);
    g->children = children_to_guest(d->children, d->bones);
    if (!g->offs || !g->children) return 0;
    for (i = 0; i < d->clips; i++) {
        if (!mot_ok(d->mot[i], d->bones)) { fprintf(stderr, TAG " animals: group %d clip %d is not as expected\n", k, i); return 0; }
        g->mot[i] = mot_at(d->mot[i]);
    }
    return 1;
}
int sfa_load(void)
{
    uint32_t n = 0, xn = 0;
    uint8_t *b, *x;
    int k;
    if (s_ok) return s_ok > 0;
    s_ok = -1;
    s_g[C50].path = s_hc50; s_g[C28].path = s_hc28; s_g[C98].path = s_hc98; s_g[D18].path = s_hd18;
    s_g[D9C].path = s_hd9c; s_g[B70].path = s_hb70; s_g[C14].path = s_hc14;
    b = doa2u_hdd_file("sSV_mot.bin", &n);
    x = doa2u_hdd_file("stage_SV.xpr", &xn);
    if (b && x && xn > XPR_FROM) {
        s_mot = to_guest(b, n); s_mot_n = n;
        s_xmot = to_guest(x + XPR_FROM, xn - XPR_FROM); s_xmot_n = xn - XPR_FROM;
    }
    free(b); free(x);
    if (!s_mot || !s_xmot) {
        fprintf(stderr, TAG " animals: sSV_mot.bin %u bytes, stage_SV.xpr %u bytes%s: the stage has none\n", n, xn, n && xn > XPR_FROM ? ", no memory" : "");
        fflush(stderr);
        return 0;
    }
    for (k = 0; k < N_G; k++)
        if (!group_load(k)) {
            fprintf(stderr, TAG " animals: DOA2U's group %d could not be read: the stage has none\n", k);
            fflush(stderr);
            return 0;
        }
    if (!ids16(s_c28_joints_r, X_C28_JOINTS_R, k_def[C28].bones)) return 0;
    s_ok = 1;
    if (d2s_test()) { fprintf(stderr, TAG " animals: motions at %08X (%u) and %08X (%u)\n", s_mot, s_mot_n, s_xmot, s_xmot_n); fflush(stderr); }
    return 1;
}

/* ── the player ────────────────────────────────────────────────────────── */
static void start(int k, D2SFxMotion *p, int id, int frame, int loops)   /* StartStageActorMotion 0xE1820 */
{
    const Group *g = &s_g[k];
    d2s_fx_motion_start(p, g->mot[id], frame, g->loops[id], loops, k_def[k].bones, g->children, id);
}
static void turn_into(int k, D2SFxMotion *p, int id, int frames)          /* BlendStageActorMotion 0xE18C0, from its first frame */
{
    const Group *g = &s_g[k];
    d2s_fx_motion_blend(p, g->mot[id], 0, g->loops[id], 0, k_def[k].bones, g->children, id, frames);
}
static void queue(int k, D2SFxMotion *p, int id, int loops)               /* QueueStageActorMotion 0xE1970 */
{
    d2s_fx_motion_queue(p, s_g[k].mot[id], s_g[k].loops[id], loops, id);
}

/* ── create ────────────────────────────────────────────────────────────── */
static float home(const D2SFxMotion *p, int k) { return d2s_u2f(p->u18[k]); }
static void place(D2SFxMotion *p, float x, float y, float z, int32_t yaw, int twist_part)
{
    p->u18[0] = d2s_f2u(x); p->u18[1] = d2s_f2u(y); p->u18[2] = d2s_f2u(z);
    p->pos[0] = x; p->pos[1] = y; p->pos[2] = z;
    p->rot_y = p->u34 = yaw;
    p->twist = 0;
    p->twist_part = twist_part;
}
static void place_at(int k, int i)      /* the group's table: {x, y, z, degrees} an actor */
{
    uint32_t e = k_def[k].places + (uint32_t)i * 16u;
    place(&s_g[k].p[i], xf(e), xf(e + 4u), xf(e + 8u), (int32_t)(xf(e + 12u) * DEG), k_def[k].twist_part);
}
static void path_set(Path *h, uint32_t keys, int n, int idx, float dur, float t)
{
    h->keys = (const float *)xa(keys, (uint32_t)n * 16u);
    h->n = h->keys ? n : 0; h->idx = idx; h->dur = dur; h->t = t;
    if (h->idx == 0) h->idx = 1;
    while (h->t >= h->dur) { h->idx++; h->t -= h->dur; }
}
static void c14_place(void)             /* also 0x24D330's, when they are lost */
{
    int i;
    for (i = 0; i < 2; i++) { place_at(C14, i); }
    path_set(&s_hc14[0], 0x78D0A0, 6, s_fly ? 2 : 6, 600.0f, 0.0f);
    path_set(&s_hc14[1], 0x78D100, 6, s_fly ? 1 : 6, 600.0f, 0.0f);
}
/* the B70's clip and its loops: DOA2U draws one of the table's (a the
 * create's lists, else the restart's) */
static void b70_start(int i, int create)
{
    static const int8_t ca[3] = { 1, 3, 5 }, la[3] = { 2, 0, 0 }, cb[4] = { 1, 3, 4, 5 }, lb[4] = { 1, 0, 0, 0 },
                        cc[6] = { 0, 3, 4, 5, 6, 7 }, cd[3] = { 1, 4, 5 },
                        ra[4] = { 1, 2, 3, 5 }, rd[4] = { 1, 2, 4, 5 }, rl[4] = { 2, 2, 0, 0 };
    int id, loops = 0, r;
    if (i < 3) {
        if (create) { r = (int)rnd() % 3; id = ca[r]; loops = la[r]; } else { r = (int)(rnd() & 3u); id = ra[r]; loops = rl[r]; }
    } else if (i < 6) { r = (int)(rnd() & 3u); id = cb[r]; loops = lb[r]; }
    else if (i < 8) id = cc[(int)rnd() % 6];
    else if (create) { r = (int)rnd() % 3; id = cd[r]; loops = la[r]; }
    else { r = (int)(rnd() & 3u); id = rd[r]; loops = rl[r]; }
    start(B70, &s_pb70[i], id, (int)rnd(), loops);
}
static void c50_start(int i)
{
    switch (i) {
    case 1: case 6: start(C50, &s_pc50[i], 2, 0, 0); break;
    case 2: start(C50, &s_pc50[i], 3, 0, 0); break;
    case 4: start(C50, &s_pc50[i], 2, 0x79, 100); break;
    case 12: start(C50, &s_pc50[i], 3, 0x78, 0); break;
    case 13: case 14: case 15: case 16: case 17: start(C50, &s_pc50[i], 1, (int)(rnd() & 0xFFu), 0); break;
    default: start(C50, &s_pc50[i], (int)rnd() % 3 + 1, 0, 0); break;
    }
}
static void c28_start(int i, int loops)
{
    if (i == 1 || i == 2) start(C28, &s_pc28[i], 0, 0, 0);
    else if (i == 3) start(C28, &s_pc28[i], 2, 0, 0);
    else if (i >= 8) start(C28, &s_pc28[i], 2, 0xA6, 1);
    else start(C28, &s_pc28[i], 0, (int)rnd(), loops);
}
static void dbc_start(int i, int create)
{
    int k = i - 1;
    if (k == 0 || k == 8 || k == 9 || k == 0xE || (create && k > 0xE)) {
        int loops = (int)rnd() % 3;
        start(DBC, &s_pdbc[i], 2, (int)rnd(), loops);
    } else {
        int id = (int)rnd() % 5;
        start(DBC, &s_pdbc[i], id, (int)rnd(), 0);
    }
}
static void c14_start(void) { start(C14, &s_pc14[0], 0, 0, 0); start(C14, &s_pc14[1], 6, 0x3C, 0); }

/* Safari_CreateActors 0x24B180 (a round, Safari_Init) */
void sfa_create(int fly)
{
    int i, k;
    if (s_ok <= 0) return;
    s_fly = fly;
    s_near = 1;
    s_hide[0] = s_hide[1] = s_was10[0] = s_was10[1] = 0;
    for (i = 0; i < 18; i++) {
        place_at(C50, i);
        if (i < 12) s_pc50[i].rot_y = s_pc50[i].u34 = 0;
        c50_start(i);
        if (i == 8 || i == 9) path_set(&s_hc50[i], 0x78AB18, 10, 10, 180.0f, 0.0f);
        else if (i == 12) path_set(&s_hc50[i], 0x78AA88, 10, 0, 180.0f, 0.0f);
        else if (i >= 6 && i <= 11) path_set(&s_hc50[i], 0x78AA88, 9, 9, 180.0f, 0.0f);
        else path_set(&s_hc50[i], 0x78AA88, 9, 0, 180.0f, (float)i * 100.0f);
    }
    for (i = 0; i < 12; i++) {
        place_at(C28, i);
        c28_start(i, 3);
        if (i < 2) path_set(&s_hc28[i], 0x78B698, 10, 10, 600.0f, 0.0f); else path_set(&s_hc28[i], 0x78B5E8, 11, 11, 600.0f, 0.0f);
    }
    for (i = 0; i < 40; i++) {
        uint32_t e = k_def[C98].places + (i & 1 ? 0u : 16u);
        float o = (float)i * 0.3f, y = rndf() - 0.5f;
        if (i & 1) place(&s_pc98[i], o + xf(e) + 2.0f, y * 6.0f + (xf(e + 4u) - 10.0f), (xf(e + 8u) - 10.0f) + o, (int32_t)(xf(e + 12u) * DEG), -1);
        else place(&s_pc98[i], o + xf(e), y * 8.0f + xf(e + 4u), o + xf(e + 8u), (int32_t)(xf(e + 12u) * DEG), -1);
        start(C98, &s_pc98[i], 0, (int)rnd(), 1);
        if (i < 20) path_set(&s_hc98[i], 0x78ACC8, 15, 15, 150.0f, i == 9 ? 150.0f : i == 0 ? 149.0f : rndf() * 300.0f);
        else path_set(&s_hc98[i], 0x78ACC8, 15, 10, 100.0f, rndf() * 300.0f);
    }
    {   /* B04: round four centres */
        float spread = fly ? 15.0f : 7.0f;
        int at = 0;
        for (k = 0; k < 4; k++) {
            uint32_t e = k_def[B04].places + (uint32_t)k * 16u, n = xu32((fly ? X_B04_FLYBY : X_B04_FIGHT) + (uint32_t)k * 4u), j;
            for (j = 0; j < n && at < k_def[B04].n; j++, at++) {
                float x = (rndf() - 0.5f) * spread + xf(e), z = (rndf() - 0.5f) * spread + xf(e + 8u);
                place(&s_pb04[at], x, xf(e + 4u), z, (int32_t)(xf(e + 12u) * DEG), -1);
                start(B04, &s_pb04[at], 0, (int)rnd(), 1);
            }
        }
        s_n_b04 = at;
    }
    for (i = 0; i < 40; i++) {
        uint32_t e = k_def[B38].places + (uint32_t)(i & 1) * 16u;
        int id = (int)(rnd() & 1u);
        float x = (rndf() - 0.5f) * 9.0f + xf(e), z = (rndf() - 0.5f) * 9.0f + xf(e + 8u);
        place(&s_pb38[i], x, xf(e + 4u), z, (int32_t)((rnd() & 0x7FFFu) * 2u), -1);
        start(B38, &s_pb38[i], id, (int)rnd(), 1);
    }
    place_at(BF8, 0); start(BF8, &s_pbf8[0], 0, 0, 0);
    place_at(BF8, 1); start(BF8, &s_pbf8[1], 0, (int)rnd(), 1);
    for (i = 0; i < 6; i++) place_at(D18, i);
    d2s_fx_motion_start(&s_pd18[0], s_g[D18].mot[9], 0x47, s_g[D18].loops[1], 9, k_def[D18].bones, s_g[D18].children, 9);
    start(D18, &s_pd18[1], 9, 0, 0);
    start(D18, &s_pd18[2], 0, 0, 0);
    start(D18, &s_pd18[3], 0, 0xA0, 0);
    start(D18, &s_pd18[4], 0, (int)rnd(), 1);
    start(D18, &s_pd18[5], 0, (int)rnd(), 1);
    path_set(&s_hd18[2], 0x78C358, 20, 20, 120.0f, 360.0f);
    path_set(&s_hd18[3], 0x78C498, 20, 20, 120.0f, 540.0f);
    path_set(&s_hd18[4], 0x78C5D8, 9, 9, 200.0f, 720.0f);
    path_set(&s_hd18[5], 0x78C668, 9, 9, 240.0f, 900.0f);
    for (i = 0; i < 23; i++) { place_at(DBC, i); dbc_start(i, 1); }
    for (i = 0; i < 12; i++) {
        place_at(D9C, i);
        if (i == 0 || i == 4 || i == 6 || i == 8) start(D9C, &s_pd9c[i], 2, (int)rnd(), 0);
        else if (i == 2 || i == 10) start(D9C, &s_pd9c[i], 3, (int)rnd(), 0);
        else start(D9C, &s_pd9c[i], 0, 0, 0);
        if (!(i & 1)) { s_slot[i / 2] = &s_pd9c[i]; path_set(&s_hd9c[i / 2], 0x78CA40, 8, 0, 80.0f, 79.9f); }
    }
    for (i = 0; i < 12; i++) { place_at(B70, i); b70_start(i, 1); }
    path_set(&s_hb70[10], 0x78CCA8, 11, 11, 450.0f, 0.0f);
    path_set(&s_hb70[11], 0x78CD58, 11, 11, 450.0f, 0.0f);
    c14_place();
    c14_start();
}
/* 0x24D920's own restart when a fight's introduction, replay or end begins:
 * the clips again, the walks where they are */
void sfa_restart(void)
{
    int i;
    if (s_ok <= 0) return;
    for (i = 0; i < 18; i++) c50_start(i);
    for (i = 0; i < 12; i++) c28_start(i, 1);
    for (i = 0; i < 40; i++) start(C98, &s_pc98[i], 0, (int)rnd(), 1);
    for (i = 0; i < s_n_b04; i++) start(B04, &s_pb04[i], 0, (int)rnd(), 1);
    start(BF8, &s_pbf8[0], 0, 0, 0);
    start(BF8, &s_pbf8[1], 0, 0, 0);
    start(D18, &s_pd18[0], 9, (int)rnd(), 0);
    start(D18, &s_pd18[1], 9, (int)rnd(), 0);
    start(D18, &s_pd18[2], 0, 0, 0);
    start(D18, &s_pd18[3], 0, 0xA0, 0);
    start(D18, &s_pd18[4], 0, (int)rnd(), 1);
    start(D18, &s_pd18[5], 0, (int)rnd(), 1);
    for (i = 0; i < 23; i++) dbc_start(i, 0);
    for (i = 0; i < 6; i++) if (s_slot[i]) start(D9C, s_slot[i], s_slot[i]->id < 0 ? 0 : s_slot[i]->id, (int)rnd(), 0);
    for (i = 0; i < 12; i++) b70_start(i, 0);
    c14_start();
    for (i = 0; i < 40; i++) { int id = (int)(rnd() & 1u); start(B38, &s_pb38[i], id, (int)rnd(), 0); }
}

/* ── the next clips (0x24D920's queue) ─────────────────────────────────── */
static void queues(void)
{
    int i;
    for (i = 0; i < 18; i++) {
        D2SFxMotion *p = &s_pc50[i];
        int c = p->id;
        switch (i - 1) {
        case 0: case 5: queue(C50, p, 2, 0); break;
        case 1: case 0xB: queue(C50, p, 3, 0); break;
        case 3: queue(C50, p, 2, 100); break;
        case 0xC: if (c == 1) queue(C50, p, 3, 1); else queue(C50, p, 1, 0); break;
        case 0xD: case 0xF: if (c == 1) queue(C50, p, 2, 2); else queue(C50, p, 1, 0); break;
        case 0xE: case 0x10: if (c == 1) queue(C50, p, 2, 2); else queue(C50, p, c == 2 ? 3 : 1, 0); break;
        default: queue(C50, p, (int)rnd() % 3 + 1, 0); break;
        }
    }
    for (i = 0; i < 12; i++) {
        if (i == 1 || i == 2) queue(C28, &s_pc28[i], 0, 0);
        else if (i == 3) queue(C28, &s_pc28[i], 2, 0);
        else queue(C28, &s_pc28[i], i >= 8 ? 2 : 0, 1);
    }
    for (i = 0; i < 40; i++) queue(C98, &s_pc98[i], 0, 1);
    for (i = 0; i < s_n_b04; i++) queue(B04, &s_pb04[i], 0, 1);
    for (i = 0; i < 2; i++) queue(BF8, &s_pbf8[i], 0, 0);
    for (i = 0; i < 6; i++) queue(D18, &s_pd18[i], i < 2 ? 9 : 0, i < 4 ? 0 : 1);
    for (i = 0; i < 23; i++) {
        int k = i - 1;
        if (k == 0 || k == 8 || k == 9 || k == 0xE) queue(DBC, &s_pdbc[i], 2, (int)rnd() % 3);
        else {
            const uint8_t *pick = (const uint8_t *)xa(X_DBC_PICK, 11);
            int id = pick ? pick[rnd() % 11u] : 0;
            if (id > 4) id = 0;
            queue(DBC, &s_pdbc[i], id, (int)xu32(X_DBC_LOOPS + (uint32_t)id * 4u));
        }
    }
    for (i = 0; i < 6; i++) {
        static const int8_t na[7] = { 0, 2, 1, 0, 0, 0, 0 }, la[7] = { 0, 0, 4, 0, 0, 0, 0 };
        static const int8_t nb[7] = { 0, 2, 5, 1, 0, 3, 3 }, lb[7] = { 0, 0, 3, 2, 0, 0, 0 };
        D2SFxMotion *p = s_slot[i];
        int c, a = i == 0 || i >= 4;
        if (!p) continue;
        c = p->id >= 0 && p->id < 7 ? p->id : 0;
        queue(D9C, p, a ? na[c] : nb[c], a ? la[c] : lb[c]);
    }
    for (i = 0; i < 12; i++) {
        D2SFxMotion *p = &s_pb70[i];
        int c = p->id;
        if (i < 3) {
            if (c == 1) queue(B70, p, 5, 0); else if (c == 2) queue(B70, p, 3, 0);
            else queue(B70, p, c == 3 ? 1 : 2, 2);
        } else if (i < 6) {
            if (c == 1) queue(B70, p, 4, 0); else if (c == 3) queue(B70, p, 5, 0);
            else if (c == 4) queue(B70, p, 3, 0); else queue(B70, p, 1, 1);
        } else if (i < 8) queue(B70, p, c == 0 ? 5 : c == 3 ? 0 : c == 4 ? 7 : c == 5 ? 6 : c == 6 ? 4 : 3, 0);
        else {
            if (c == 1) queue(B70, p, 5, 0); else if (c == 2) queue(B70, p, 4, 0);
            else queue(B70, p, c == 4 ? 1 : 2, 2);
        }
    }
    for (i = 0; i < 2; i++) {
        int c = s_pc14[i].id;
        queue(C14, &s_pc14[i], c == 0 ? 6 : c == 6 ? 3 : c == 3 ? 4 : c == 4 ? 1 : c == 1 ? 5 : 0, 0);
    }
    for (i = 0; i < 40; i++) { if (s_pb38[i].id != 0) queue(B38, &s_pb38[i], 0, 0); else queue(B38, &s_pb38[i], 1, 2); }
}
static void steps(void)                 /* StepStageActorMotions 0xE19B0 */
{
    int k, i;
    for (k = 0; k < N_G; k++) {
        if (k == D9C) continue;
        d2s_fx_motion_step(s_g[k].p, k == B04 ? s_n_b04 : k_def[k].n, s_back);
    }
    for (i = 0; i < 6; i++) if (s_slot[i]) d2s_fx_motion_step(s_slot[i], 1, s_back);
    if (!s_back)
        for (i = 0; i < 6; i++)
            if (even_listed(i) && s_slot[i]->id == 0) { s_slot[i] = &s_pd9c[i * 2 + 1]; start(D9C, s_slot[i], 0, 0, 0); }
}

/* ── the walks ─────────────────────────────────────────────────────────── */
static void spline(const Path *h, int idx, float t, int32_t yaw, float *o)
{
    const float *a, *b, *c, *d;
    float s, cs, x, z;
    int k;
    if (idx < 1) idx = 1;
    a = h->keys + ((idx - 1) % h->n) * 4; b = h->keys + (idx % h->n) * 4;
    c = h->keys + ((idx + 1) % h->n) * 4; d = h->keys + ((idx + 2) % h->n) * 4;
    for (k = 0; k < 3; k++)             /* D3DXVec4CatmullRom 0x2BFEE9 */
        o[k] = 0.5f * ((2.0f * b[k]) + (c[k] - a[k]) * t + (2.0f * a[k] - 5.0f * b[k] + 4.0f * c[k] - d[k]) * t * t
                       + (3.0f * b[k] - a[k] - 3.0f * c[k] + d[k]) * t * t * t);
    s = d2s_fx_sin16(yaw & 0xFFFF); cs = d2s_fx_cos16(yaw & 0xFFFF);
    x = o[0]; z = o[2];
    o[0] = z * s + x * cs;
    o[2] = z * cs - x * s;
}
static float wrap(float a) { return a > 3.1415927f ? a - 6.2831855f : a < -3.1415927f ? a + 6.2831855f : a; }
/* 0x23FC90 (speed < 0: 0x23FE10, in place), then the heading: the point
 * `ahead` frames on (0x23FF10) */
static void walk(D2SFxMotion *p, Path *h, float speed, float ahead)
{
    float at[3], to[3], la, x, z;
    int idx;
    if (h->n <= 0 || !(h->dur > 0.0f)) return;
    if (h->idx < 1) h->idx = 1;
    spline(h, h->idx, 1.0f - h->t / h->dur, p->u34, at);
    if (speed >= 0.0f) {
        if (!s_back) { h->t -= speed; if (h->t <= 0.01f) { h->idx++; h->t = h->dur; } }
        else { h->t += speed; if (h->dur <= h->t) { if (--h->idx == 0) h->idx = h->n; h->t = 0.0f; } }
    }
    idx = h->idx; la = ahead;
    for (; 0.0f < la; la -= h->dur) { if (la < h->t) { la = h->t - la; break; } idx++; }
    if (la < 0.0f) la = h->t - la;
    spline(h, idx, 1.0f - la / h->dur, p->u34, to);
    x = to[0] - at[0]; z = to[2] - at[2];
    p->pos[0] = home(p, 0) + at[0]; p->pos[1] = home(p, 1) + at[1]; p->pos[2] = home(p, 2) + at[2];
    p->rot_y = (0x4000 - (int32_t)(wrap(-atan2f(z, x)) * -RAD)) & 0xFFFF;
}
static float speed_of(int k, const D2SFxMotion *p)
{
    unsigned i;
    for (i = 0; i < sizeof k_speed / sizeof *k_speed; i++)
        if (k_speed[i].g == k && p->id >= 0 && p->id < 16 && (k_speed[i].clips >> p->id & 1u)) {
            uint32_t at = k_speed[i].at + (uint32_t)p->frame * 4u;
            float v = p->frame >= 0 && at + 4u <= s_mot_n ? MEMF(s_mot + at) * xf(k_speed[i].rate + (uint32_t)p->id * 4u) : 0.0f;
            return v > 0.0f ? v : 0.0f;
        }
    return 0.0f;
}
static void walks(void)                 /* 0x247D00 */
{
    int i;
    for (i = 0; i < 40; i++) walk(&s_pc98[i], &s_hc98[i], 1.0f, 30.0f);
    for (i = 0; i < 17; i++) {
        const uint8_t *fixed = (const uint8_t *)xa(X_C50_FIXED + (uint32_t)i, 1);
        if (s_fly ? i == 12 : !fixed || *fixed != 0) continue;
        walk(&s_pc50[i], &s_hc50[i], speed_of(C50, &s_pc50[i]), 30.0f);
    }
    if (s_fly) {
        for (i = 0; i < 8; i++) if (i != 3) walk(&s_pc28[i], &s_hc28[i], speed_of(C28, &s_pc28[i]), 30.0f);
        for (i = 2; i < 6; i++) walk(&s_pd18[i], &s_hd18[i], speed_of(D18, &s_pd18[i]), 30.0f);
    }
    if (s_area == 0 || s_area == 3)
        for (i = 10; i < 12; i++) walk(&s_pb70[i], &s_hb70[i], speed_of(B70, &s_pb70[i]), 10.0f);
    if (s_area == 3 || s_fly) for (i = 0; i < 2; i++) walk(&s_pc14[i], &s_hc14[i], speed_of(C14, &s_pc14[i]), 10.0f);
    else if (s_area == 0) for (i = 0; i < 2; i++) walk(&s_pc14[i], &s_hc14[i], -1.0f, 10.0f);
    for (i = 0; i < 6; i++) {
        if (!odd_listed(i)) continue;
        walk(s_slot[i], &s_hd9c[i], speed_of(D9C, s_slot[i]), 10.0f);
        if (s_hd9c[i].idx == 7) s_slot[i] = NULL;
    }
}

/* ── the heads (0x240040): toward the nearer fighter, between them when
 * neither is twice as near ───────────────────────────────────────────── */
static void head(D2SFxMotion *p, float rest, float most)
{
    float d[2], v[2][3], x, z, w;
    int f, k, a, m = (int)(most * DEG);
    for (f = 0; f < 2; f++) {
        for (k = 0; k < 3; k++) v[f][k] = MEMF(D2S_PLAYERS + (uint32_t)f * 0x68u + 4u + (uint32_t)k * 4u) - p->pos[k];
        d[f] = sqrtf(v[f][0] * v[f][0] + v[f][1] * v[f][1] + v[f][2] * v[f][2]);
    }
    if (d[0] == 0.0f || d[1] == 0.0f) return;
    if (d[0] > d[1] * 2.0f) { x = v[1][0]; z = v[1][2]; }
    else if (d[1] > d[0] * 2.0f) { x = v[0][0]; z = v[0][2]; }
    else {
        w = d[0] <= d[1] ? 1.0f - (d[1] / d[0]) * 0.5f : (d[0] / d[1]) * 0.5f;
        x = v[0][0] * (1.0f - w) + v[1][0] * w;
        z = v[0][2] * (1.0f - w) + v[1][2] * w;
    }
    a = ((((int)(wrap(-atan2f(z, x)) * RAD) - (int)(rest * DEG)) - p->rot_y) + 0x4000) & 0xFFFF;
    if (a < 0x8000) { if (m < a) a = m; } else if (a < 0x10000 - m) a = 0x10000 - m;
    p->twist = a;
}
static void heads(void)                 /* 0x240230 */
{
    int i;
    if (s_fly) return;
    if (s_area == 0) { head(&s_pd18[0], 46.0f, 45.0f); head(&s_pd18[1], 40.0f, 45.0f); head(&s_pbf8[0], 28.5f, 45.0f); return; }
    head(&s_pbf8[1], 28.5f, 45.0f);
    for (i = s_area == 3 ? 0 : 4; i < (s_area == 3 ? 4 : 6); i++) if (even_listed(i)) head(s_slot[i], 0.0f, 40.0f);
}

/* ── the fades: an animal between the camera and a fighter ─────────────── */
/* 0x244B80: the point of the line a - b nearest c, its distance */
static float line_near(const float *a, const float *b, const float *c, float *q)
{
    float d[3], f = 0.0f, l = 0.0f, k = 0.0f, r = 0.0f;
    int i;
    for (i = 0; i < 3; i++) { d[i] = b[i] - a[i]; f += (a[i] - c[i]) * d[i]; l += d[i] * d[i]; }
    if (f != 0.0f && l != 0.0f) k = 1.0f / (l * (-1.0f / f));
    for (i = 0; i < 3; i++) { q[i] = a[i] + d[i] * k; r += (q[i] - c[i]) * (q[i] - c[i]); }
    return sqrtf(r);
}
/* one fighter's part: 0.2 .. 1 by how near the line passes, 1 outside it */
static float line_fade(const float *bone, const float *eye, const float *c, float radius)
{
    float q[3], d = line_near(bone, eye, c, q), dot = 0.0f, r;
    int i;
    for (i = 0; i < 3; i++) dot += (bone[i] - q[i]) * (eye[i] - q[i]);
    if (dot > 0.0f) return 1.0f;
    r = d / radius;
    return r > 1.0f ? 1.0f : r <= 0.7f ? 0.2f : (r - 0.7f) * 3.3333333f * 0.8f + 0.2f;
}
static void yawed(const float *v, int32_t yaw, float *o)   /* v turned about Y (row vectors, as RotateWorkMatrixY) */
{
    float s = d2s_fx_sin16(yaw & 0xFFFF), c = d2s_fx_cos16(yaw & 0xFFFF), x = v[0], z = v[2];
    o[0] = x * c + z * s; o[1] = v[1]; o[2] = z * c - x * s;
}
static int counts(int f) { return d2s_fighter_shown(f) && !s_hide[f]; }
static float alpha_ball(const D2SFxMotion *p, int k)       /* 0x244CA0 */
{
    const float *at = (const float *)xa(xu32(X_ALPHA_POS + (uint32_t)k * 4u), 12), *sph = (const float *)xa(xu32(X_ALPHA_SPHERE + (uint32_t)k * 4u), 16);
    float c[3], a = 1.0f, b[3], d;
    int f, i;
    if (s_fly || !at || !sph) return 1.0f;
    yawed(sph, p->rot_y, c);
    for (i = 0; i < 3; i++) c[i] += at[i];
    for (f = 0; f < 2; f++) {
        if (!counts(f)) continue;
        d2s_bone_pos(f, 0, b);
        d = line_fade(b, d2s_eye, c, sph[3]);
        if (d < a) a = d;
    }
    d = sqrtf((c[0] - d2s_eye[0]) * (c[0] - d2s_eye[0]) + (c[1] - d2s_eye[1]) * (c[1] - d2s_eye[1]) + (c[2] - d2s_eye[2]) * (c[2] - d2s_eye[2]));
    d = d >= sph[3] + 1.0f ? 1.0f : d > sph[3] + 0.5f ? (d - (sph[3] + 0.5f)) * 2.0f : 0.0f;
    return d < a ? d : a;
}
static float alpha_box(const D2SFxMotion *p, uint32_t box) /* 0x244E90: an oval of half axes a, b, seen from above */
{
    static const float zero[3] = { 0.0f, 0.0f, 0.0f };
    const float *v = (const float *)xa(xu32(box + 8u), 12);
    float ax = xf(box), bz = xf(box + 4u), c[3], a = 1.0f, q[3], e[3], b[3], d;
    int f;
    if (s_fly || !v || !(ax > 0.0f) || !(bz > 0.0f)) return 1.0f;
    yawed(v, p->rot_y, c);
    c[0] += p->pos[0]; c[1] = 0.0f; c[2] += p->pos[2];
    q[0] = d2s_eye[0] - c[0]; q[1] = 0.0f; q[2] = d2s_eye[2] - c[2];
    yawed(q, -p->rot_y, e);
    e[0] /= ax; e[2] /= bz;
    for (f = 0; f < 2; f++) {
        if (!counts(f)) continue;
        d2s_bone_pos(f, 0, b);
        q[0] = b[0] - c[0]; q[2] = b[2] - c[2];
        yawed(q, -p->rot_y, b);
        b[0] /= ax; b[1] = 0.0f; b[2] /= bz;
        d = line_fade(b, e, zero, 1.0f);
        if (d < a) a = d;
    }
    d = sqrtf(e[0] * e[0] + e[2] * e[2]);
    d = d >= 1.8f ? 1.0f : d > 1.3f ? (d - 1.3f) * 2.0f : 0.0f;
    return d < a ? d : a;
}
/* 0x2458D0, after the draw: a fighter who has just hit a prop is left out
 * of the fades for 40 frames (in10: in DOA2U's splat row 10) */
void sfa_hide_frame(const int *in10)
{
    int f;
    for (f = 0; f < 2; f++) {
        if (in10[f] && !s_was10[f]) s_hide[f] = 0x28;
        if (!s_back) { if (s_hide[f]) s_hide[f]--; }
        else s_hide[f] = s_hide[f] == 0 || s_hide[f] > 0x27 ? 0 : (uint8_t)(s_hide[f] + 1);
        s_was10[f] = (uint8_t)in10[f];
    }
}

/* ── the leaves under the D9C's trees (0x245580 spawn, 0x245400, 0x245780) */
typedef struct { float p[3], v[3], fall; int16_t rx, ry, life; } Leaf;
static Leaf s_leaf[3][6];
static void leaves_clear(void) { memset(s_leaf, 0, sizeof s_leaf); }   /* 0x245880 */
static void leaves_spawn(int slot)
{
    int s, i;
    uint32_t e = X_LEAF_AT + (uint32_t)slot * 32u;
    for (s = 0; s < 3; s++) {
        for (i = 0; i < 6; i++) if (s_leaf[s][i].life) break;
        if (i == 6) break;
    }
    if (s == 3) return;
    for (i = 0; i < 6; i++) {
        Leaf *l = &s_leaf[s][i];
        int32_t a;
        l->p[0] = (rndf() - 0.5f) + xf(e);
        l->p[1] = rndf() + xf(e + 4u) + 1.0f;
        l->p[2] = (rndf() - 0.5f) + xf(e + 8u);
        a = (int32_t)((rnd() & 0x7FFFu) << 1);
        l->v[0] = d2s_fx_sin16(a) * 0.015f; l->v[1] = 0.0f; l->v[2] = d2s_fx_cos16(a) * 0.015f;
        l->fall = (rndf() * 0.6f + 0.4f) * -0.02f;
        l->rx = (int16_t)(rnd() << 1);
        l->ry = (int16_t)(rnd() << 1);
        l->life = (int16_t)((int)rnd() % 0x28 + 200);
    }
}
void sfa_leaves(int ev, int count, int live)
{
    static const int8_t slot_of[6] = { 2, 1, 0, 3, 4, 5 };   /* events 9 - 0xE */
    float dt = d2s_time_step();
    int s, i;
    if (s_ok <= 0) return;
    if (live) {
        if (ev >= 9 && ev <= 0xE && count == 9 && even_listed(slot_of[ev - 9])) leaves_spawn(slot_of[ev - 9]);
        for (s = 0; s < 3; s++)
            for (i = 0; i < 6; i++) {
                Leaf *l = &s_leaf[s][i];
                if (!l->life) continue;
                l->p[0] += l->v[0] * dt; l->p[1] += (l->fall + l->v[1]) * dt; l->p[2] += l->v[2] * dt;
                if (dt != 0.0f) {
                    l->life = (int16_t)(l->life + (dt < 0.0f ? 1 : -1));
                    if (l->life > 240) l->life = 0;
                }
                l->rx = (int16_t)(l->rx + (int)(rnd() & 0xFFFu));
                l->ry = (int16_t)(l->ry + (int)(rnd() & 0xFFFu));
            }
    }
    for (s = 0; s < 3; s++)
        for (i = 0; i < 6; i++) {
            const Leaf *l = &s_leaf[s][i];
            float x = l->p[0] - d2s_eye[0], y = l->p[1] - d2s_eye[1], z = l->p[2] - d2s_eye[2];
            if (l->life <= 0 || l->life > 0xB4 || !(1.0f < sqrtf(x * x + y * y + z * z))) continue;
            d2s_w = d2s_world;
            d2s_w_translate(l->p[0], l->p[1], l->p[2]);
            d2s_w_rot_y((uint32_t)(int32_t)l->ry & 0xFFFFu);
            d2s_w_rot_x((uint32_t)(int32_t)l->rx & 0xFFFFu);
            d2s_draw_opaque(xu32(X_LEAF_OBJ + (uint32_t)s * 4u));
        }
}

/* ── events ────────────────────────────────────────────────────────────── */
/* Safari_HandleParticleSpawn 0x242640's places by 0xE45DCC, burst through
 * EmitGroundDustAtFighter: only while the event's fighter is there */
static void puff(int k, int fighter)
{
    static const float at[15][3] = {
        { 0 }, { 20.5f, -0.7f, -11.5f }, { 19.8f, -0.7f, -12.5f }, { -19.6f, -1.4f, 2.73f }, { -21.34f, -1.4f, 4.49f },
        { 21.2f, -1.0f, -5.37f }, { 21.04f, -1.0f, -4.86f }, { -23.0f, -1.0f, -0.18f }, { -23.0f, -1.0f, -0.71f },
        { 19.86f, -2.0f, -10.98f }, { -14.51f, -2.0f, -11.18f }, { -23.23f, -2.0f, 0.43f }, { 20.49f, -2.0f, -12.42f },
        { -14.364f, -2.0f, -12.37f }, { -24.72f, -2.0f, -0.161f } };
    static const float vel[3] = { 0.0f, 0.002f, 0.0f };
    float size;
    if (fighter < 0 || fighter > 1 || k < 1 || k >= 15 || !d2s_fighter_shown(fighter)) return;
    size = k <= 8 ? rndf() * 0.3f + 1.0f : k == 0xB || k == 0xE ? 1.9f : 1.8f;
    d2s_fx_emit_spawn_one(at[k], vel, size, 0.0f);
}
static int nan_or_far(const float *p)
{
    int k;
    for (k = 0; k < 3; k++) if (p[k] != p[k] || fabsf(p[k]) > 30.0f) return 1;
    return 0;
}
/* 0x24D330, before the animals' frame. *ev / *count: 0xE45DC8 / 0xE45DC4;
 * splash: 0x2494D0's eight billboard bursts */
void sfa_events(int *ev, int *count, int fighter, void (*splash)(const float *at))
{
    static const uint8_t who[3] = { 8, 10, 11 }, first[3] = { 9, 10, 0xB }, second[3] = { 0xC, 0xD, 0xE };
    int i;
    if (s_ok <= 0 || !s_run) return;
    if (s_area == 3 && is(C28, 11, 1)) {
        int fr = s_pc28[11].frame;
        if (fr == 0x20 && even_listed(1)) { *ev = 10; *count = 0xC; }
        if (fr == 0x32 && even_listed(0)) { *ev = 0xB; *count = 0xC; }
        if (fr == 0x28 && even_listed(2)) { *ev = 9; *count = 0xC; }
    }
    for (i = 0; i < 2; i++) if (s_hc14[i].idx == 7) s_hc14[i].idx = 1;
    for (i = 0; i < 3; i++) {
        const D2SFxMotion *p = &s_pc28[who[i]];
        if (p->id != 1 || (p->frame != 0x55 && p->frame != 0x56)) continue;
        if (alpha_box(p, X_C28_BOX) == 1.0f) puff(p->frame == 0x55 ? first[i] : second[i], fighter);
    }
    if (is(C28, 9, 1) && s_pc28[9].frame == 0x55 && 0.2f < alpha_box(&s_pc28[9], X_C28_BOX)) {
        static const float xz[8][2] = { { 21.63f, -6.32f }, { 21.26f, -5.79f }, { 22.06f, -6.34f }, { 22.2f, -6.03f },
                                        { 23.023f, -5.408f }, { 22.653f, -4.878f }, { 23.453f, -5.428f }, { 23.593f, -5.118f } };
        for (i = 0; i < 8; i++) { float c[3]; c[0] = xz[i][0]; c[1] = -2.52f; c[2] = xz[i][1]; splash(c); }
    }
    if (s_near && !d2s_replay()) {      /* in a replay the record says it */
        float a[3], b[3];
        d2s_bone_pos(0, 2, a); d2s_bone_pos(1, 2, b);
        if (s_area == 3 || (s_area == 2 && d2s_eye[1] < -1.0f && a[1] < -1.0f && b[1] < -1.0f)) s_near = 0;
    }
    if (nan_or_far(s_pc14[0].pos) || nan_or_far(s_pc14[1].pos)) c14_place();
}
/* 0x250FC0's sixteen reactions, with the countdown before its step */
void sfa_react(int ev, int count, int fighter)
{
    static const uint8_t c28[5] = { 0, 8, 10, 9, 11 }, d9c[6] = { 4, 2, 0, 6, 8, 10 };
    if (s_ok <= 0) {
        if (ev >= 1 && ev <= 4 && count == 9) d2s_fx_emit_at_fighter(fighter);
        return;
    }
    if (ev >= 1 && ev <= 4) {
        D2SFxMotion *p = &s_pc28[c28[ev]];
        if (count == 9) d2s_fx_emit_at_fighter(fighter);
        else if (count == 2 || count == 1) {
            if (alpha_box(p, X_C28_BOX) == 1.0f) puff(ev * 2 - (count == 2), fighter);
            if (count == 2) turn_into(C28, p, 1, 0x1E);
        }
    } else if (ev >= 5 && ev <= 8) {
        if (count != 2) return;
        if (ev == 5 || ev == 8) turn_into(BF8, &s_pbf8[ev == 8], 3, 0x1E); else turn_into(D18, &s_pd18[ev == 7], 8, 0x1E);
    } else if (ev >= 9 && ev <= 0xE) {
        D2SFxMotion *p = &s_pd9c[d9c[ev - 9]];
        if (count == 9 && (ev != 0xE || (p->blend == 0 && p->id != 4))) turn_into(D9C, p, 4, 0x14);
    } else if ((ev == 0xF || ev == 0x10) && count == 9) turn_into(C14, &s_pc14[ev - 0xF], 2, 0x1E);
}

/* ── a frame ───────────────────────────────────────────────────────────── */
void sfa_begin(int area, int fly, int run)
{
    s_area = area; s_fly = fly; s_run = run;
    d2s_fx_motion_joint_room(0x80000u, 0x80000u);   /* after the river's target, before the shimmer's */
    s_back = d2s_replay() && d2s_time_step() < 0.0f;
}
/* Safari_ProcessActors 0x24D920 up to its draws */
void sfa_step(void)
{
    if (s_ok <= 0) return;
    if (s_run) { queues(); steps(); }
    if (s_area == 0) {
        int i;
        for (i = 0; i < 2; i++) {
            memcpy(s_pb70[10 + i].pos, s_pc14[i].pos, 12);
            s_pb70[10 + i].pos[1] += 0.5f;
            s_pb70[10 + i].rot_y = s_pc14[i].rot_y;
        }
    }
    if (s_run) { walks(); heads(); }
}
static void herd(int k, D2SFxMotion *const *ps, int n)
{
    const Group *g = &s_g[k];
    d2s_fx_motion_draw_herd(ps, n, g->offs, g->objs, k_def[k].joints ? g->joints : NULL, g->sphere, 0);
}
static void herd_row(int k, int from, int n)
{
    D2SFxMotion *ps[60];
    int i;
    for (i = 0; i < n && i < 60; i++) ps[i] = &s_g[k].p[from + i];
    herd(k, ps, n);
}
static void herd_list(int k, uint32_t list, int from, int n)   /* the fight's u32 lists */
{
    D2SFxMotion *ps[60];
    int i;
    for (i = 0; i < n && i < 60; i++) { uint32_t a = xu32(list + (uint32_t)(from + i) * 4u); ps[i] = &s_g[k].p[a < (uint32_t)k_def[k].n ? a : 0u]; }
    herd(k, ps, n);
}
static void one(int k, const D2SFxMotion *p, float a)          /* DrawStageActorFaded 0xE2F60 */
{
    const Group *g = &s_g[k];
    if (a > 0.0f) d2s_fx_motion_draw(p, g->offs, g->objs, k_def[k].joints ? g->joints : NULL, g->sphere, a, 0);
}
/* its draws; fade: the stage's occlusion fades (0x78D248) */
void sfa_draw(float (*fade)(int))
{
    int i, a12 = s_area == 1 || s_area == 2;
    if (s_ok <= 0) return;
    if (s_fly) herd_row(C50, 0, 18); else herd_list(C50, X_C50_LIST, 0, 5);
    if (s_area == 3 || s_fly) {         /* the farther first */
        float d[2];
        int k;
        for (i = 0; i < 2; i++) {
            float x = d2s_eye[0] - s_pc14[i].pos[0], y = d2s_eye[1] - s_pc14[i].pos[1], z = d2s_eye[2] - s_pc14[i].pos[2];
            d[i] = x * x + y * y + z * z;
        }
        k = d[0] <= d[1];
        one(C14, &s_pc14[k], alpha_box(&s_pc14[k], X_C14_BOX));
        one(C14, &s_pc14[k ^ 1], alpha_box(&s_pc14[k ^ 1], X_C14_BOX));
    }
    if (s_fly) herd_row(C28, 1, 11);
    else if (s_area == 0) herd_list(C28, X_C28_LIST, 4, 4);
    else for (i = a12 ? 8 : 10; i < (a12 ? 10 : 12); i++) one(C28, &s_pc28[i], alpha_box(&s_pc28[i], X_C28_BOX));
    herd_row(C98, 0, 40);
    if (a12) herd_row(B04, 0, s_n_b04);
    if (s_near) one(BF8, &s_pbf8[0], alpha_ball(&s_pbf8[0], 0) * fade(19));
    if (a12 || s_fly) one(BF8, &s_pbf8[1], alpha_ball(&s_pbf8[1], 1) * fade(23));
    if (s_near) {
        one(D18, &s_pd18[0], alpha_ball(&s_pd18[0], 2) * fade(20));
        one(D18, &s_pd18[1], alpha_ball(&s_pd18[1], 3) * fade(18));
    }
    if (s_fly) herd_row(D18, 2, 4);
    if (s_area == 0) { if (s_fly) herd_row(DBC, 0, 23); else herd_list(DBC, X_DBC_LIST, 0, 13); }
    else if (s_fly) herd_row(DBC, a12 ? 0 : 6, a12 ? 6 : 7);
    else herd_list(DBC, X_DBC_LIST, a12 ? 0 : 6, a12 ? 6 : 7);
    for (i = 0; i < 6; i++) {
        static const uint8_t fi[6] = { 26, 26, 26, 33, 27, 25 };
        if (!s_slot[i] || (i < 4 ? a12 : s_area == 3)) continue;
        one(D9C, s_slot[i], alpha_ball(s_slot[i], (even_listed(i) ? 4 : 10) + i) * fade(fi[i]));
    }
    if (s_area == 0) herd_row(B70, 0, s_fly ? 10 : 12); else if (s_area == 3) herd_row(B70, 0, 10);
    if (s_area < 3) herd_row(B38, 0, 40);
}

/* ── the river's reflection (0x248B20's animals): `put` draws a part into
 * the mirror's list ────────────────────────────────────────────────────── */
static float s_plane;
static int mirrored(const D2SFxMotion *p, const float *sph)    /* in the mirrored camera's view */
{
    float c[3];
    c[0] = sph[0] + p->pos[0]; c[1] = 2.0f * s_plane - (sph[1] + p->pos[1]); c[2] = sph[2] + p->pos[2];
    return d2s_sphere_visible(c, sph[3]);
}
static void refl_one(int k, const D2SFxMotion *p)
{
    const Group *g = &s_g[k];
    if (mirrored(p, g->sphere)) d2s_fx_motion_draw(p, g->offs, g->objs, k_def[k].joints ? g->joints : NULL, NULL, 1.0f, 0);
}
static void refl_herd(int k, int n)
{
    int i;
    for (i = 0; i < n; i++) refl_one(k, &s_g[k].p[i]);
}
static float refl_c28(uint32_t id) { return id == 0xCDu || id == 0xD0u || id == 0xD3u || id == 0xD6u ? 0.0f : 1.0f; }   /* 0x240710: not its feet */
static float refl_c14(uint32_t id)      /* 0x240770: the parts under water fade out */
{
    uint32_t o = d2s_obj_at(id);
    float c[3], w[3];
    if (!o) return 0.0f;
    memcpy(c, (const void *)XBOX_PTR(o + 0x50u), 12);
    d2s_to_world(&d2s_w, c, w);
    return w[1] < -2.52f ? 0.0f : w[1] < -2.42f ? 1.0f - (-2.42f - w[1]) * 10.0f : 1.0f;
}
void sfa_reflect(float plane, unsigned fly_frames, void (*put)(uint32_t id, float a))
{
    int a12 = s_area == 1 || s_area == 2, late = s_fly && fly_frames >= 0x230u, i;
    float b0[3], b1[3];
    if (s_ok <= 0) return;
    s_plane = plane;
    d2s_fx_motion_sink(put);
    if ((a12 && alpha_box(&s_pc28[8], X_C28_BOX) == 1.0f) || late) refl_one(C28, &s_pc28[8]);
    if ((a12 || late) && mirrored(&s_pc28[9], s_g[C28].sphere))
        d2s_fx_motion_draw_cb(&s_pc28[9], s_g[C28].offs, s_g[C28].objs, s_c28_joints_r, NULL, refl_c28);
    if ((s_area == 3 && -9.64949f < d2s_eye[2]) || late) refl_one(C28, &s_pc28[10]);
    if ((s_area == 3 && -20.2f < d2s_eye[0]) || late) refl_one(C28, &s_pc28[11]);
    if (s_area == 0 || late) refl_herd(B70, 10);
    d2s_bone_pos(0, 0, b0); d2s_bone_pos(1, 0, b1);
    if (b0[1] >= -0.7f || b1[1] >= -0.7f || s_fly) refl_herd(B38, 40);
    if (s_area == 3 || late)
        for (i = 0; i < 2; i++)
            if (mirrored(&s_pc14[i], s_g[C14].sphere))
                d2s_fx_motion_draw_cb(&s_pc14[i], s_g[C14].offs, s_g[C14].objs, s_g[C14].joints, NULL, refl_c14);
    d2s_fx_motion_sink(NULL);
}

/* ── sounds (0x240C20's animals) ───────────────────────────────────────── */
static void c14_se(uint32_t rec, uint32_t em, int i)
{
    const float *v = (const float *)xa(X_C14_SE_AT, 12);
    float o[4] = { 0.0f, 0.0f, 0.0f, 1.0f };
    if (v) yawed(v, s_pc14[i].rot_y, o);
    o[0] += s_pc14[i].pos[0]; o[1] += s_pc14[i].pos[1]; o[2] += s_pc14[i].pos[2];
    d2s_se_emitter_pos(em, o);
    d2s_se_trigger(rec, NULL);
}
static void se_at(int k, int i, int id, int frame, uint32_t rec) { if (is(k, i, id) && s_g[k].p[i].frame == frame) d2s_se_trigger(rec, NULL); }
void sfa_sounds(int ev, int count)
{
    static const uint8_t c98[4] = { 19, 0, 39, 20 }, slot_of[6] = { 2, 1, 0, 3, 4, 5 };
    static const uint16_t rec[6] = { 0x17D, 0x17C, 0x17B, 0x17E, 0x17F, 0x180 };
    int i;
    if (s_ok <= 0) return;
    if (ev >= 9 && ev <= 0xE && count == 9 && even_listed(slot_of[ev - 9]) && (ev != 0xE || (s_pd9c[10].blend == 0 && s_pd9c[10].id != 4)))
        d2s_se_trigger(0x181, NULL);
    if (ev == 0xF && count == 0xB) c14_se(0x182, 0x317, 0);
    if (ev == 0x10 && count == 0xB) c14_se(0x183, 0x318, 1);
    for (i = 0; i < 4; i++) d2s_se_emitter_pos(0x2D0u + (uint32_t)i, s_pc98[c98[i]].pos);
    se_at(C28, 8, 2, 0x14A, 0x15F); se_at(C28, 9, 2, 0x14A, 0x161); se_at(C28, 10, 2, 0x14A, 0x160); se_at(C28, 11, 2, 0x14A, 0x162);
    se_at(BF8, 0, 0, 0xDA, 0x164);
    se_at(D18, 1, 5, 0x10, 0x166);
    se_at(D18, 0, 2, 0x80, 0x168);
    for (i = 0; i < 6; i++) {
        if (even_listed(i)) se_at(D9C, i * 2, 2, 8, rec[i]);
        if (odd_listed(i)) d2s_se_emitter_pos(0x316, s_slot[i]->pos);
    }
    if (s_area == 3)
        for (i = 0; i < 2; i++)
            if (is(C14, i, 4) && s_pc14[i].frame == 0x25) c14_se(0x184u + (uint32_t)i, 0x319u + (uint32_t)i, i);
}

/* ── props 1 / 2: the C14 pair (0x24A8F0, 0x245180) ────────────────────── */
int sfa_prop(int i, float *x, float *z, uint32_t *yaw)
{
    const float *v = (const float *)xa(k_def[C14].sphere, 12);
    float o[3];
    if (s_ok <= 0 || i < 0 || i > 1 || !v || nan_or_far(s_pc14[i].pos)) return 0;
    yawed(v, s_pc14[i].rot_y, o);
    *x = s_pc14[i].pos[0] + o[0];
    *z = s_pc14[i].pos[2] + o[2];
    *yaw = (uint32_t)s_pc14[i].rot_y & 0xFFFFu;
    return 1;
}

/* ── replays (0x243DE0 record, 0x243820 playback): 31 bytes ────────────── */
static int clip_now(const D2SFxMotion *p) { return p->blend ? p->next_id : p->id; }
static int frame_now(const D2SFxMotion *p) { return p->blend ? p->next_start - p->blend + p->blend_len : p->frame; }
static int byte_of(int v) { return v < 0 ? 0 : v > 255 ? 255 : v; }
static void put16(uint8_t *b, int v) { b[0] = (uint8_t)v; b[1] = (uint8_t)(v >> 8); }
static int get16(const uint8_t *b) { return b[0] | b[1] << 8; }
void sfa_replay_save(uint8_t *b, int area)
{
    int i, s0 = area == 2 ? 4 : 0, n = area == 3 ? 4 : area == 2 ? 2 : 0;
    memset(b, 0, SFA_REPLAY_BYTES);
    if (s_ok <= 0) return;
    b[0] = (uint8_t)s_near;
    for (i = 0; i < n; i++) {
        const D2SFxMotion *p = s_slot[s0 + i];
        b[1 + i] = p ? (uint8_t)clip_now(p) : 0xFFu;
        b[5 + i] = p ? (uint8_t)byte_of(frame_now(p)) : 0;
        b[9 + i] = (uint8_t)s_hd9c[s0 + i].idx;
        b[13 + i] = (uint8_t)byte_of((int)s_hd9c[s0 + i].t);
    }
    if (area == 3)
        for (i = 0; i < 2; i++) {
            b[17 + i] = (uint8_t)clip_now(&s_pc14[i]);
            b[19 + i] = (uint8_t)byte_of(frame_now(&s_pc14[i]));
            b[21 + i] = (uint8_t)s_hc14[i].idx;
            put16(b + 23 + i * 2, (int)s_hc14[i].t);
        }
    if (area >= 2) {
        const D2SFxMotion *p = &s_pc28[area == 3 ? 10 : 8];
        b[27] = (uint8_t)((clip_now(p) & 15) | (clip_now(p + 1) & 15) << 4);
        put16(b + 28, frame_now(p));
        b[30] = (uint8_t)byte_of(frame_now(p + 1) >> 1);
        b[31] = (uint8_t)(frame_now(p + 1) & 1);
    }
}
void sfa_replay_load(const uint8_t *b, int area)
{
    int i, s0 = area == 2 ? 4 : 0, n = area == 3 ? 4 : area == 2 ? 2 : 0;
    if (s_ok <= 0) return;
    s_near = b[0] & 1;
    for (i = 0; i < n; i++) {
        int s = s0 + i, id = b[1 + i];
        if (id >= k_def[D9C].clips) { s_slot[s] = NULL; continue; }
        if (id == 0) { s_slot[s] = &s_pd9c[s * 2 + 1]; s_hd9c[s].idx = b[9 + i]; s_hd9c[s].t = (float)b[13 + i]; }
        else s_slot[s] = &s_pd9c[s * 2];
        start(D9C, s_slot[s], id, b[5 + i], 0);
    }
    if (area == 3)
        for (i = 0; i < 2; i++) {
            if (b[17 + i] >= k_def[C14].clips) continue;
            s_hc14[i].idx = b[21 + i];
            s_hc14[i].t = (float)get16(b + 23 + i * 2);
            start(C14, &s_pc14[i], b[17 + i], b[19 + i], 0);
        }
    if (area >= 2) {
        D2SFxMotion *p = &s_pc28[area == 3 ? 10 : 8];
        if ((b[27] & 15) < k_def[C28].clips) start(C28, p, b[27] & 15, get16(b + 28), 0);
        if ((b[27] >> 4) < k_def[C28].clips) start(C28, p + 1, b[27] >> 4, b[30] * 2 + (b[31] & 1), 0);
    }
}
/* the replay jumped to its start: DOA2U's reset flag there (+0x87) */
void sfa_replay_jump(void) { leaves_clear(); sfa_restart(); }
void sfa_round(void) { leaves_clear(); }   /* a round: with sfa_create */

void sfa_test_line(char *o, unsigned n)
{
    snprintf(o, n, "animals %s, D9C %c%c%c%c%c%c, C28 %d/%d %d/%d %d/%d %d/%d, C14 %d/%d (%.1f %.1f %.1f) %d/%d (%.1f %.1f %.1f), near %d",
             s_ok > 0 ? "on" : "off",
             !s_slot[0] ? '-' : even_listed(0) ? 'e' : 'o', !s_slot[1] ? '-' : even_listed(1) ? 'e' : 'o', !s_slot[2] ? '-' : even_listed(2) ? 'e' : 'o',
             !s_slot[3] ? '-' : even_listed(3) ? 'e' : 'o', !s_slot[4] ? '-' : even_listed(4) ? 'e' : 'o', !s_slot[5] ? '-' : even_listed(5) ? 'e' : 'o',
             s_pc28[8].id, s_pc28[8].frame, s_pc28[9].id, s_pc28[9].frame, s_pc28[10].id, s_pc28[10].frame, s_pc28[11].id, s_pc28[11].frame,
             s_pc14[0].id, s_pc14[0].frame, s_pc14[0].pos[0], s_pc14[0].pos[1], s_pc14[0].pos[2],
             s_pc14[1].id, s_pc14[1].frame, s_pc14[1].pos[0], s_pc14[1].pos[1], s_pc14[1].pos[2], s_near);
}
