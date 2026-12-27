/* DOA2 Ultimate's deformable ground (DOA2.xbe 0x271E20-0x273CB0), host side,
 * for the imported stages that use it: White Storm (upper), Koku An's
 * courtyard, Miyama in winter and the Island. Fighters' feet and bodies
 * press the snow (or sand) down and it piles up a little around the print.
 *
 * DOA2U's record is one a stage slot (0xE5D3B8 + slot * 0x138); its config,
 * read by 0x272FB0, is {u16 *objects, count, min x, max x, min z, max z,
 * cell, depth, raise, height, buffer, neighbours} (Koku An's at 0x752560).
 *   0x271F10  the grid: rows (1 + (max x - min x) / cell) by columns
 *             (1 + (max z - min z) / cell), points on cell corners.
 *   0x272180  every vertex (0x20 bytes: position, normal, uv) of the
 *             objects that lies in the box is linked to the point
 *             (int)((x - min x) / cell), (int)((z - min z) / cell).
 *   a point   {s16 displacement, s16 speed (/ 32768), u8 flags}: 0x80 in
 *             the active list, 1 down at the depth (pressed no more until a
 *             reset), 2 up at the raise.
 *   0x273530  presses: each fighter's bones 3 9 5 11 7 13, low over the
 *             ground (y - ground <= height) and moved more than 0.005 over
 *             the ground since the frame before, press where they are when
 *             they enter a new cell; bones 4 10 6 12 8 14 1 0 within
 *             height + 0.25 too, each frame they move (a new cell, or 0.01
 *             up or down), and with the neighbours flag also one cell to
 *             either side. The bone line table 0x8783F0 is each bone's
 *             {position now, position a frame before}
 *             (UpdateFighterHitColliders).
 *   0x2731F0  a press: the four points around it, weighted bilinearly by a
 *             cell-sized square centred on it, each get a push down
 *             (0x2728C0: speed -= 0.024 w / level) and, with a raise, their
 *             8 neighbours a push up (0x272C00 / 0x272B30: += 0.0048 w /
 *             level).
 *   0x272D90  each active point: speed applied (0x272CA0: the displacement
 *             clamped to [-depth, raise], the linked vertices moved), then
 *             slowed: up by 0.006 / level^2 a frame; down by 0.0012 /
 *             level^2, and a speed under that doubles (DOA2U's sign; the
 *             0.001 cut stops it soon after).
 *   0x272EE0  around each active point, a point standing 0.075 over its
 *             four neighbours is pushed down (0x2727D0: 0.006 / level).
 *   0x272F30  the list keeps the points still flagged 0x80.
 *   0x2726E0  normals (0x272320: the 8 triangles around a point) for 5x5
 *             points around each fighter's bone 4.
 *   0x271FB0  level: 2 while the camera's eye and target are both under
 *             1.5, else 1 (a high camera digs at twice the speed).
 *   0x273080  reset (Init 0x273C40 after the first): the vertices put back.
 * The host checks the vertex data before reusing a cached mesh, so the
 * moved vertices show. DOA2U's first 15 bone ids are DOA3's (the costume
 * converter's mapping). */
#define RECOMP_GENERATED_CODE
#include "recomp_types.h"
#include "gen/recomp_funcs.h"
#include "xbe_layout.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>
#include "../doa2u_xbe.h"
#include "d2s.h"

typedef struct { uint32_t v; uint16_t next; } Link;
typedef struct { int16_t disp, speed; uint8_t fl; } Pt;

static struct {
    int ok, rows, cols, npts, nlinks, size, nbr, level;
    float minx, maxx, minz, maxz, cell, depth, raise, height;
    uint32_t cfg;
    uint16_t *grid;               /* list head a point, 0xFFFF none */
    Link *links;
    Pt *pts;
    uint32_t *act;                /* {u16 row, u16 column} */
    int nact;
    float *orig;                  /* each linked vertex's y and normal */
    float bone[2][15][3], bone_prev[2][15][3];
    int16_t last[2][14][2];       /* each pressing bone's last cell */
    int owner;                    /* rollback.491: the stage, slot and slot load it was set up for */
    unsigned slot, epoch;
} s_d = { 0 };

static const int k_bones_a[6] = { 3, 9, 5, 11, 7, 13 };            /* 0x7AE2DC */
static const int k_bones_b[8] = { 4, 10, 6, 12, 8, 14, 1, 0 };      /* 0x7AE2E8 */
static const int8_t k_ring[8][2] = { {-1,-1}, {0,-1}, {1,-1}, {1,0}, {1,1}, {0,1}, {-1,1}, {-1,0} };   /* 0x7AE2F8 */

static float *vtx(uint32_t a) { return (float *)XBOX_PTR(a); }
static int idx(int r, int c) { return r * s_d.cols + c; }
/* rollback.491: one instance serves Island, Koku An and Miyama's winter, and
 * each set it up only at its own load: browsing the Stage Select (each
 * highlighted stage loads and runs its load) left it on the last stage
 * browsed, and a stage picked without a reload (the reel's copy) fought on
 * another's grid. And the fighters' shadows (d2s_deform_surface) took the
 * last set-up stage's snow on any stage, DOA3's own too. Now it answers
 * only the stage, slot and slot load it was set up for. */
static int owned_here(void)
{
    unsigned slot = MEM8(D2S_VA(0xC59865u)) & 1u;   /* StageBankIndex: the slot being drawn (the fight's) */
    return s_d.cfg && s_d.owner == d2s_current() && s_d.slot == slot && s_d.epoch == d2s_slot_epoch(slot);
}
static int active(void) { return s_d.ok && owned_here(); }
int d2s_deform_mine(uint32_t cfg_va) { return cfg_va == s_d.cfg && owned_here(); }
static void restore_vertices(void)
{
    int j;
    for (j = 0; j < s_d.nlinks; j++) {
        float *p = vtx(s_d.links[j].v);
        p[1] = s_d.orig[j * 4];
        memcpy(&p[3], &s_d.orig[j * 4 + 1], 12);
    }
}
static int valid(unsigned r, unsigned c) { return r < (unsigned)s_d.rows && c < (unsigned)s_d.cols && s_d.grid[idx((int)r, (int)c)] != 0xFFFFu; }
static float head_y(int i) { return vtx(s_d.links[s_d.grid[i]].v)[1]; }

static void free_all(void)
{
    free(s_d.grid); free(s_d.links); free(s_d.pts); free(s_d.act); free(s_d.orig);
    s_d.grid = NULL; s_d.links = NULL; s_d.pts = NULL; s_d.act = NULL; s_d.orig = NULL;
    s_d.ok = 0;
}

/* an object's stream-0 vertices: {count, guest address}, as yozakura.c's
 * scroll_uv reads them (+0x10 count, +0x14 the D3D vertex buffer) */
static uint32_t obj_vertices(uint32_t o, uint32_t *data)
{
    uint32_t nv, res;
    *data = 0;
    if (!o) return 0;
    nv = MEM32(o + 0x10); res = MEM32(o + 0x14);
    if (!nv || !res || nv > 0x10000u) return 0;
    *data = MEM32(res + 4) & 0x03FFFFFFu;
    return *data ? nv : 0;
}

static void bones_read(int now_only)
{
    int f, b;
    for (f = 0; f < 2; f++)
        for (b = 0; b < 15; b++) {
            if (!now_only) memcpy(s_d.bone_prev[f][b], s_d.bone[f][b], 12);
            d2s_bone_pos(f, b, s_d.bone[f][b]);
            if (now_only) memcpy(s_d.bone_prev[f][b], s_d.bone[f][b], 12);
        }
}

/* 0x272FB0 + 0x271F10 + 0x271E20 + 0x272180 */
int d2s_deform_setup(uint32_t cfg_va)
{
    const uint8_t *c = (const uint8_t *)doa2u_xbe_at(cfg_va, 0x30);
    uint32_t objs_va, n, k, total = 0;
    const uint16_t *ids;
    int i;
    /* the last owner's vertices back first while its file is still in its slot */
    if (s_d.ok && s_d.epoch == d2s_slot_epoch(s_d.slot)) restore_vertices();
    free_all();
    s_d.cfg = cfg_va;   /* a failed setup is this owner's too: not retried each frame */
    s_d.owner = d2s_current();
    s_d.slot = MEM8(D2S_VA(0xC59865u)) & 1u;
    s_d.epoch = d2s_slot_epoch(s_d.slot);
    if (!c) return 0;
    memcpy(&objs_va, c, 4); memcpy(&n, c + 4, 4);
    memcpy(&s_d.minx, c + 8, 4); memcpy(&s_d.maxx, c + 0xC, 4);
    memcpy(&s_d.minz, c + 0x10, 4); memcpy(&s_d.maxz, c + 0x14, 4);
    memcpy(&s_d.cell, c + 0x18, 4); memcpy(&s_d.depth, c + 0x1C, 4);
    memcpy(&s_d.raise, c + 0x20, 4); memcpy(&s_d.height, c + 0x24, 4);
    memcpy(&s_d.size, c + 0x28, 4); memcpy(&s_d.nbr, c + 0x2C, 4);
    if (n == 0 || n > 16 || !(s_d.cell > 0.0f) || s_d.size <= 0 || s_d.size > 0x10000) return 0;
    ids = (const uint16_t *)doa2u_xbe_at(objs_va, 2 * n);
    if (!ids) return 0;
    s_d.rows = (int)((s_d.maxx - s_d.minx) * (1.0f / s_d.cell)) + 1;
    s_d.cols = (int)((s_d.maxz - s_d.minz) * (1.0f / s_d.cell)) + 1;
    s_d.npts = s_d.rows * s_d.cols;
    if (s_d.rows <= 2 || s_d.cols <= 2 || s_d.npts > 0x40000) return 0;
    for (k = 0; k < n; k++) { uint32_t d; total += obj_vertices(d2s_obj_at(ids[k]), &d); }
    if (!total || total >= 0xFFFFu) return 0;
    s_d.grid = (uint16_t *)malloc(2u * (size_t)s_d.npts);
    s_d.links = (Link *)malloc(sizeof(Link) * total);
    s_d.pts = (Pt *)calloc((size_t)s_d.npts, sizeof(Pt));
    s_d.act = (uint32_t *)calloc((size_t)s_d.size, 4);
    s_d.orig = (float *)malloc(16u * total);
    if (!s_d.grid || !s_d.links || !s_d.pts || !s_d.act || !s_d.orig) { free_all(); return 0; }
    memset(s_d.grid, 0xFF, 2u * (size_t)s_d.npts);
    s_d.nlinks = 0;
    for (k = 0; k < n; k++) {
        uint32_t data, nv = obj_vertices(d2s_obj_at(ids[k]), &data), v;
        for (v = 0; v < nv; v++) {
            uint32_t a = data + v * 0x20u;
            const float *p = vtx(a);
            float inv = 1.0f / s_d.cell;
            int at, j;
            if (!(s_d.minx <= p[0] && p[0] < s_d.maxx && s_d.minz <= p[2] && p[2] < s_d.maxz)) continue;
            j = s_d.nlinks++;
            s_d.links[j].v = a; s_d.links[j].next = 0xFFFFu;
            memcpy(&s_d.orig[j * 4], &p[1], 4); memcpy(&s_d.orig[j * 4 + 1], &p[3], 12);
            at = idx((int)((p[0] - s_d.minx) * inv), (int)((p[2] - s_d.minz) * inv));
            if (s_d.grid[at] == 0xFFFFu) s_d.grid[at] = (uint16_t)j;
            else {
                uint16_t e = s_d.grid[at];
                while (s_d.links[e].next != 0xFFFFu) e = s_d.links[e].next;
                s_d.links[e].next = (uint16_t)j;
            }
        }
    }
    s_d.ok = s_d.nlinks > 0;
    if (d2s_test()) {
        int used = 0;
        for (i = 0; i < s_d.npts; i++) used += s_d.grid[i] != 0xFFFFu;
        for (i = 0; i < s_d.nlinks; i += s_d.nlinks / 6 + 1) {   /* the surface over DOA3's ground (stage space is y + 1) */
            const float *p = vtx(s_d.links[i].v);
            fprintf(stderr, "[D2S]   vertex %.2f %.3f %.2f: ground %.3f\n", p[0], p[1] + 1.0f, p[2], d2s_ground_height(p[0], p[2]));
        }
        fprintf(stderr, "[D2S] deformable ground 0x%X: %u objects, grid %d x %d (cell %.3f), %d of %u vertices on %d points; depth %.3f raise %.4f height %.2f\n",
                cfg_va, n, s_d.rows, s_d.cols, s_d.cell, s_d.nlinks, total, used, s_d.depth, s_d.raise, s_d.height);
        fflush(stderr);
    }
    d2s_deform_reset();
    return s_d.ok;
}

/* 0x273080 / 0x272110: the vertices as loaded (DOA2U subtracts each point's
 * displacement and recomputes every normal; the host keeps the originals) */
void d2s_deform_reset(void)
{
    if (!active()) return;
    restore_vertices();
    memset(s_d.pts, 0, sizeof(Pt) * (size_t)s_d.npts);
    s_d.nact = 0;
    memset(s_d.last, 0xFF, sizeof s_d.last);
    bones_read(1);
}

static void activate(int r, int c, Pt *p)
{
    if (s_d.nact < s_d.size) {
        s_d.act[s_d.nact++] = (uint32_t)(uint16_t)r | (uint32_t)(uint16_t)c << 16;
        p->fl |= 0x80;
    }
}
static void add_speed(Pt *p, float dv) { p->speed = (int16_t)(p->speed + (int16_t)(int32_t)(dv * 32768.0f)); }

/* 0x2728C0 */
static void push_down(int r, int c, float w)
{
    Pt *p = &s_d.pts[idx(r, c)];
    if (s_d.grid[idx(r, c)] == 0xFFFFu || (p->fl & 1)) return;
    if (!(p->fl & 0x80)) activate(r, c, p);
    else p->fl = 0x80;
    add_speed(p, -(0.024f * w) / (float)s_d.level);
}
/* 0x272B30 (DOA2U lists a new point without flagging it: the list drops it
 * again at the frame's end) */
static void push_up(int r, int c, float w)
{
    Pt *p = &s_d.pts[idx(r, c)];
    if (p->fl & 2) return;
    if (p->fl & 0x80) p->fl = 0x80;
    else if (s_d.nact < s_d.size) s_d.act[s_d.nact++] = (uint32_t)(uint16_t)r | (uint32_t)(uint16_t)c << 16;
    add_speed(p, (0.0048f * w) / (float)s_d.level);
}
/* 0x272C00 */
static void raise_around(int r, int c, float w)
{
    int dr, dc;
    for (dr = -1; dr < 2; dr++)
        for (dc = -1; dc < 2; dc++) {
            unsigned rr = (unsigned)(uint16_t)(r + dr), cc = (unsigned)(uint16_t)(c + dc);
            if ((dr || dc) && valid(rr, cc) && s_d.pts[idx((int)rr, (int)cc)].fl != 2) push_up((int)rr, (int)cc, w);
        }
}
/* 0x2731F0 */
static void press(float x, float z)
{
    float inv = 1.0f / s_d.cell, h = s_d.cell * 0.5f, dx, dz, x1, z1, w[4], ic2;
    unsigned r = (unsigned)(uint16_t)(int)((x - s_d.minx) * inv), c, a, b;
    int k;
    if (r >= (unsigned)s_d.rows) return;
    c = (unsigned)(uint16_t)(int)((z - s_d.minz) * inv);
    if (c >= (unsigned)s_d.cols) return;
    dx = x - ((float)(int)(int16_t)r * s_d.cell + s_d.minx);
    dz = z - ((float)(int)(int16_t)c * s_d.cell + s_d.minz);
    if (dx == h && dz == h) { push_down((int)r, (int)c, 1.0f); return; }
    a = (unsigned)(uint16_t)(h < dx ? r : r - 1u);
    b = (unsigned)(uint16_t)(h < dz ? c : c - 1u);
    ic2 = 1.0f / (s_d.cell * s_d.cell);
    x1 = (float)(int)(int16_t)(a + 1u) * s_d.cell + s_d.minx;
    z1 = (float)(int)(int16_t)(b + 1u) * s_d.cell + s_d.minz;
    w[0] = (x1 - (x - h)) * (z1 - (z - h)) * ic2;
    w[1] = ((h + x) - x1) * (z1 - (z - h)) * ic2;
    w[2] = ((h + z) - z1) * (x1 - (x - h)) * ic2;
    w[3] = ((h + z) - z1) * ((h + x) - x1) * ic2;
    for (k = 0; k < 4; k++) {
        unsigned rr = (unsigned)(uint16_t)(a + (unsigned)(k & 1)), cc = (unsigned)(uint16_t)(b + (unsigned)(k >> 1));
        if (!valid(rr, cc)) continue;
        push_down((int)rr, (int)cc, w[k]);
        if (s_d.raise > 0.0f) raise_around((int)rr, (int)cc, w[k]);
    }
}

/* 0x272320 */
static void normal_at(int r, int c)
{
    uint16_t hd = s_d.grid[idx(r, c)], e;
    float *p, sum[3] = { 0, 0, 0 }, inv;
    int k, n = 0;
    if (hd == 0xFFFFu) return;
    p = vtx(s_d.links[hd].v);
    for (k = 0; k < 8; k++) {
        const int8_t *A = k_ring[k], *B = k_ring[(k + 1) & 7];
        unsigned ar = (unsigned)(uint16_t)(r + A[0]), ac = (unsigned)(uint16_t)(c + A[1]);
        unsigned br = (unsigned)(uint16_t)(r + B[0]), bc = (unsigned)(uint16_t)(c + B[1]);
        float nn[3], len;
        if (valid(ar, ac) && valid(br, bc)) {
            const float *va = vtx(s_d.links[s_d.grid[idx((int)ar, (int)ac)]].v);
            const float *vb = vtx(s_d.links[s_d.grid[idx((int)br, (int)bc)]].v);
            float e1[3] = { va[0] - p[0], va[1] - p[1], va[2] - p[2] };
            float e2[3] = { vb[0] - p[0], vb[1] - p[1], vb[2] - p[2] };
            nn[0] = e1[1] * e2[2] - e1[2] * e2[1];
            nn[1] = e1[2] * e2[0] - e1[0] * e2[2];
            nn[2] = e1[0] * e2[1] - e1[1] * e2[0];
            if (nn[0] * nn[0] + nn[1] * nn[1] + nn[2] * nn[2] < 5e-5f) continue;
        } else {
            nn[0] = -p[3]; nn[1] = -p[4]; nn[2] = -p[5];
        }
        len = sqrtf(nn[0] * nn[0] + nn[1] * nn[1] + nn[2] * nn[2]);
        if (len > 0.0f) { nn[0] /= len; nn[1] /= len; nn[2] /= len; }
        sum[0] -= nn[0]; sum[1] -= nn[1]; sum[2] -= nn[2];
        n++;
    }
    if (!n) return;
    inv = 1.0f / (float)n;
    for (e = hd; e != 0xFFFFu; e = s_d.links[e].next) {
        float *q = vtx(s_d.links[e].v);
        q[3] = inv * sum[0]; q[4] = inv * sum[1]; q[5] = inv * sum[2];
    }
}

/* 0x272CA0 */
static void apply(int r, int c, float v)
{
    int i = idx(r, c);
    Pt *p = &s_d.pts[i];
    uint16_t e = s_d.grid[i];
    float d;
    int fl = 0;
    if (e == 0xFFFFu) return;
    d = (float)p->disp * (1.0f / 32768.0f) + v;
    if (-s_d.depth < d) {
        if (s_d.raise > 0.0f && s_d.raise <= d) { v = s_d.raise - (d - v); fl = 2; d = s_d.raise; }
    } else { v = -s_d.depth - (d - v); fl = 1; d = -s_d.depth; }
    p->disp = (int16_t)(int32_t)(d * 32768.0f);
    for (; e != 0xFFFFu; e = s_d.links[e].next) vtx(s_d.links[e].v)[1] += v;
    if (fl) { p->fl = (uint8_t)fl; p->speed = 0; }
}

/* 0x2727D0 */
static void settle(unsigned r, unsigned c)
{
    int i;
    Pt *p;
    if (r >= (unsigned)s_d.rows || c >= (unsigned)s_d.cols) return;
    i = idx((int)r, (int)c);
    p = &s_d.pts[i];
    if (s_d.grid[i] == 0xFFFFu || (p->fl & 1)) return;
    if (!(p->fl & 0x80)) {
        if (s_d.nact >= s_d.size) { add_speed(p, -0.006f / (float)s_d.level); return; }
        s_d.act[s_d.nact++] = r | c << 16;
    }
    p->fl = 0x80;
    add_speed(p, -0.006f / (float)s_d.level);
}
/* 0x272990 */
static void settle_around(int r, int c)
{
    int dr, dc;
    for (dr = -1; dr < 2; dr++) {
        unsigned rr = (unsigned)(uint16_t)(r + dr);
        if ((unsigned)(uint16_t)(rr - 1u) > (unsigned)(s_d.rows - 3)) continue;
        for (dc = -1; dc < 2; dc++) {
            unsigned cc = (unsigned)(uint16_t)(c + dc);
            int i;
            float y;
            if (!dr && !dc) continue;
            if ((unsigned)(uint16_t)(cc - 1u) > (unsigned)(s_d.cols - 3)) continue;
            i = idx((int)rr, (int)cc);
            if (s_d.grid[i] == 0xFFFFu) continue;
            y = head_y(i);
            if (s_d.grid[i - 1] != 0xFFFFu && !(0.075f < y - head_y(i - 1))) continue;
            if (s_d.grid[i + 1] != 0xFFFFu && !(0.075f < y - head_y(i + 1))) continue;
            if (s_d.grid[i - s_d.cols] != 0xFFFFu && !(0.075f < y - head_y(i - s_d.cols))) continue;
            if (s_d.grid[i + s_d.cols] != 0xFFFFu && !(0.075f < y - head_y(i + s_d.cols))) continue;
            settle(rr, cc);
        }
    }
}

static float dist3(const float *a, const float *b)
{
    float x = a[0] - b[0], y = a[1] - b[1], z = a[2] - b[2];
    return sqrtf(x * x + y * y + z * z);
}
static float dist_xz(const float *a, const float *b)
{
    float x = a[0] - b[0], z = a[2] - b[2];
    return sqrtf(x * x + z * z);
}
static int in_box(const float *p) { return s_d.minx <= p[0] && p[0] < s_d.maxx && s_d.minz <= p[2] && p[2] < s_d.maxz; }

/* 0x273530 (DOA2U leaves out a fighter in HIT_BY_GROUND_STOMP; the host
 * presses for each fighter shown) */
static void presses(void)
{
    int f, k;
    float inv = 1.0f / s_d.cell;
    for (f = 0; f < 2; f++) {
        if (!d2s_fighter_shown(f)) continue;
        for (k = 0; k < 6; k++) {
            const float *a = s_d.bone[f][k_bones_a[k]], *b = s_d.bone_prev[f][k_bones_a[k]];
            int16_t *L = s_d.last[f][k];
            int r, c;
            if (dist3(a, b) < 2e-6f) continue;
            if (a[1] - d2s_ground_height(a[0], a[2]) > s_d.height) continue;
            if (dist_xz(a, b) <= 0.005f || !in_box(a)) continue;
            r = (int)((a[0] - s_d.minx) * inv); c = (int)((a[2] - s_d.minz) * inv);
            if (L[0] == r && L[1] == c) continue;
            L[0] = (int16_t)r; L[1] = (int16_t)c;
            if (s_d.grid[idx(r, c)] != 0xFFFFu) press(a[0], a[2]);
        }
        for (k = 0; k < 8; k++) {
            const float *a = s_d.bone[f][k_bones_b[k]], *b = s_d.bone_prev[f][k_bones_b[k]];
            int16_t *L = s_d.last[f][6 + k];
            int r, c;
            if (dist3(a, b) < 0.01f) continue;
            if (a[1] - d2s_ground_height(a[0], a[2]) > s_d.height + 0.25f) continue;
            if (dist_xz(a, b) <= 0.005f || !in_box(a)) continue;
            r = (int)((a[0] - s_d.minx) * inv); c = (int)((a[2] - s_d.minz) * inv);
            if (L[0] + L[1] == r + c) {   /* DOA2U's same-cell test: the sums */
                if (fabsf(a[1] - b[1]) < 0.01f) continue;
            } else { L[0] = (int16_t)r; L[1] = (int16_t)c; }
            if (s_d.grid[idx(r, c)] == 0xFFFFu) continue;
            if (s_d.nbr) {
                press(a[0] + s_d.cell, a[2]);
                press(a[0] - s_d.cell, a[2]);
                press(a[0], a[2] + s_d.cell);
                press(a[0], a[2] - s_d.cell);
            }
            press(a[0], a[2]);
        }
    }
}

/* 0x273CB0, a live frame */
void d2s_deform_update(void)
{
    int i, n, f;
    float k_up, k_down;
    if (!active()) return;
    bones_read(0);
    {   /* 0x271FB0: DOA2U's 0x87D488 / 0x877C24, the eye's and the target's y */
        float ey = d2s_eye[1], ty = d2s_target[1];
        s_d.level = (ey < 1.5f && ty < 1.5f) ? 2 : 1;
    }
    presses();
    /* 0x272D90 */
    k_up = 0.006f / (float)(s_d.level * s_d.level);
    k_down = 0.0012f / (float)(s_d.level * s_d.level);
    for (i = 0; i < s_d.nact; i++) {
        int r = (int)(s_d.act[i] & 0xFFFFu), c = (int)(s_d.act[i] >> 16);
        Pt *p = &s_d.pts[idx(r, c)];
        float v = (float)p->speed * (1.0f / 32768.0f), nv;
        if (fabsf(v) <= 0.001f) { p->speed = 0; p->fl &= 0x0F; continue; }
        apply(r, c, v);
        if (v > 0.0f) nv = v - (v > k_up ? k_up : v);
        else nv = v + (-v > k_down ? k_down : v);
        p->speed = (int16_t)(int32_t)(nv * 32768.0f);
    }
    /* 0x272EE0 */
    for (i = 0; i < s_d.nact; i++) settle_around((int)(s_d.act[i] & 0xFFFFu), (int)(s_d.act[i] >> 16));
    /* 0x272F30 */
    for (i = n = 0; i < s_d.nact; i++)
        if (s_d.pts[idx((int)(s_d.act[i] & 0xFFFFu), (int)(s_d.act[i] >> 16))].fl & 0x80) s_d.act[n++] = s_d.act[i];
    s_d.nact = n;
    /* 0x2726E0 */
    for (f = 0; f < 2; f++) {
        const float *b = s_d.bone[f][k_bones_b[0]];
        int r, c, dr, dc;
        if (!d2s_fighter_shown(f) || !in_box(b)) continue;
        r = (int)((b[0] - s_d.minx) * (1.0f / s_d.cell)); c = (int)((b[2] - s_d.minz) * (1.0f / s_d.cell));
        if (s_d.grid[idx(r, c)] == 0xFFFFu) continue;
        for (dr = -2; dr <= 2; dr++)
            for (dc = -2; dc <= 2; dc++)
                if (valid((unsigned)(r + dr), (unsigned)(c + dc))) normal_at(r + dr, c + dc);
    }
}

/* DOA3's fighter shadows are stencil volumes hung from a plane 0.2 over the
 * ground (0x513A0, 0x51790: 0x587E8C / 0x587E64), which DOA3's floors sit
 * on; DOA2U's are the models' own volumes (RegisterShadowCaster 0x628E0),
 * which fall on whatever is drawn. The deformable snow stands 0.14-0.2 over
 * the dat's ground (the fighters' feet sink into it), so the plane would
 * cut through it and only the prints would show a shadow. Over the snow the
 * plane takes the surface as loaded under (x, z) (stage space is y + 1),
 * the nearest point with vertices within 3 cells. */
int d2s_deform_surface(float x, float z, float *y)
{
    float inv;
    int r, c, rad;
    if (!active() || !(s_d.minx <= x && x < s_d.maxx && s_d.minz <= z && z < s_d.maxz)) return 0;
    inv = 1.0f / s_d.cell;
    r = (int)((x - s_d.minx) * inv + 0.5f); c = (int)((z - s_d.minz) * inv + 0.5f);
    for (rad = 0; rad <= 3; rad++) {
        int dr, dc, best = -1;
        float bd = 1e9f;
        for (dr = -rad; dr <= rad; dr++)
            for (dc = -rad; dc <= rad; dc++) {
                float d;
                if ((dr > -rad && dr < rad && dc > -rad && dc < rad) || !valid((unsigned)(r + dr), (unsigned)(c + dc))) continue;
                d = (float)(dr * dr + dc * dc);
                if (d < bd) { bd = d; best = idx(r + dr, c + dc); }
            }
        if (best >= 0) { *y = s_d.orig[s_d.grid[best] * 4] + 1.0f; return 1; }
    }
    return 0;
}

/* testing: how many points are down */
int d2s_deform_stats(float *deepest)
{
    int i, n = 0;
    float m = 0.0f;
    if (!active()) { *deepest = 0.0f; return -1; }
    for (i = 0; i < s_d.npts; i++)
        if (s_d.pts[i].disp) { n++; if ((float)s_d.pts[i].disp / 32768.0f < m) m = (float)s_d.pts[i].disp / 32768.0f; }
    *deepest = m;
    return n;
}
