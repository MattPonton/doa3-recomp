/* DOA2 Ultimate's snow spray, the shared system (DOA2.xbe 0x26F290-
 * 0x271E00) for the stages other than Koku An. See d2s_fx.h. Users and
 * their CreateSnowSprayPool (0x2717A0) calls: White Storm upper
 * (0x1AA1DB: mode 0, config 0x6FF108, floor callback 0x1A5880), Miyama
 * winter (0x1E2FFE: 0, 0x747980, 0x4BFD0), Island (0x16C721: 1,
 * 0x6ED3F4, 0x169010). Koku An's (0, 0x752590, the default) is kokuan.c's
 * own port (lit point sprites for its 0x2718E0 draw), left as it is.
 * DOA3 has no such code.
 *
 * Mode 1 (Island): kind 0 emits become kind 1, puffs rise 0.0003 (not
 * 0.0015), the clumps are not drawn; Island's puffs grow 1.02 a frame
 * (1.03), its type blocks are 0x7AE140 (0x7AE030). A config: 6 s16 object
 * ids {clumps 0-2, streak 3, streak 4, puff}.
 * A frame (0x2718D0): the emit logic (0x270040, as kokuan.c's port: per
 * fighter, bone lines 0x7ADF48 {now, a frame before}; the floor callback
 * gets DOA2U's floor value under the line, 0 lets it spray), then the
 * motion (0x26FD40, with the stage's wind 0x26BB80). The draw: 0x26F350
 * (the matrices: the stage's space (world, then y + 1); clumps turned by
 * the group's age; streaks and puffs facing the camera) then 0x26F720
 * (SRCALPHA / INVSRCALPHA: puffs, at most 60, at their alpha; streaks at
 * 0.75; DrawObjectEx 0x700: d2s_draw_alpha, d2s_draw_opaque at 1).
 * Left out, as in kokuan.c: the ring (block 7) on the first frame of a
 * close-up camera, the dust of four DOA2U characters' special moves, the
 * replay's rewind; the camera's roll in the billboard (DOA3 gives none). */
#define RECOMP_GENERATED_CODE
#include "recomp_types.h"
#include <string.h>
#include <math.h>
#include "../doa2u_xbe.h"
#include "../doa2u_stage.h"
#include "d2s_fx.h"

#define N_G        60
#define X_LINES    0x7ADF48u   /* 3 s16: the feet, the hips */
#define X_BLOCKS   0x7AE030u   /* type blocks {speed, max, alpha, size, spread, -, on} by pointer */
#define X_BLOCKS_1 0x7AE140u   /* Island's */
#define X_KINDS    0x7AE19Cu   /* {type list, s8 count} by kind */

typedef struct { float p[3], sx, sy, v[3], a; int type; } P;
typedef struct { float floor; int16_t age, n; P q[7]; } G;

static G s_g[N_G];
static int s_head, s_count;
static int s_mode, s_ok;
static int s_owner = -1;
static unsigned s_slot, s_epoch;
static uint32_t s_cfg_va;
static float s_grow = 1.03f, s_fade = 0.975f;
static uint32_t s_blocks = X_BLOCKS;
static int16_t s_cfg[6];
static D2SFxSprayFloor s_floor;
static float s_t294[2][3], s_t27c[2][3];
static float s_now[2][15][3], s_prev[2][15][3];
static int s_bones_ok;
static uint8_t s_state[2], s_mount[2], s_splat[2];

static float rndf(void) { return (float)(int)d2s_fx_rand() * 3.0517578e-05f; }
static float v3len(const float *v) { return sqrtf(v[0] * v[0] + v[1] * v[1] + v[2] * v[2]); }
static void v3setlen(float *v, float l) { float n = v3len(v); if (n > 0.0f) { v[0] *= l / n; v[1] *= l / n; v[2] *= l / n; } }
static void v3cross(const float *a, const float *b, float *o)
{
    o[0] = a[1] * b[2] - a[2] * b[1]; o[1] = a[2] * b[0] - a[0] * b[2]; o[2] = a[0] * b[1] - a[1] * b[0];
}

/* ClearSnowSprayPool 0x26F290 */
void d2s_fx_spray_clear(void)
{
    memset(s_g, 0, sizeof s_g);
    memset(s_t294, 0, sizeof s_t294);
    memset(s_t27c, 0, sizeof s_t27c);
    s_head = s_count = 0;
    s_bones_ok = 0;
}

/* CreateSnowSprayPool 0x2717A0(mode, config, floor callback); island: the
 * stage is DOA2U's Island (its growth and blocks) */
static int spray_owned(void)
{
    unsigned slot = MEM8(D2S_VA(0xC59865u)) & 1u;
    return s_ok && s_owner == d2s_current() && s_slot == slot && s_epoch == d2s_slot_epoch(slot);
}
int d2s_fx_spray_mine(uint32_t xbe_config) { return spray_owned() && s_cfg_va == xbe_config; }
int d2s_fx_spray_create(int mode, uint32_t xbe_config, D2SFxSprayFloor floor, int island)
{
    int i;
    d2s_fx_spray_clear();
    s_mode = mode;
    s_floor = floor;
    s_fade = 0.975f;                   /* 0x3F79999A */
    s_grow = island ? 1.02f : 1.03f;   /* 0x3F828F5C / 0x3F83D70A */
    s_blocks = island ? X_BLOCKS_1 : X_BLOCKS;
    s_cfg_va = xbe_config;
    s_owner = d2s_current();
    s_slot = MEM8(D2S_VA(0xC59865u)) & 1u;
    s_epoch = d2s_slot_epoch(s_slot);
    s_ok = doa2u_xbe_read(xbe_config, s_cfg, sizeof s_cfg);
    if (!s_ok) return 0;
    for (i = 3; i < 6; i++) d2s_fx_render_flags(d2s_obj_at((uint16_t)s_cfg[i]), 1, 0);
    return 1;
}

/* SpawnSnowSprayGroup 0x26F920 (block k of the mode's table) */
void d2s_fx_spray_emit(int blk, const float *pos, const float *dir, int kind, float scale)
{
    const float *B;
    const uint8_t *kl, *types;
    uint32_t pa, la;
    G *g;
    float len, maxl, up[3] = { 0.0f, 1.0f, 0.0f }, s1[3], s2[3], u[3], n, span_f;
    int i, nk, span;
    if (!s_ok || !doa2u_xbe_read(s_blocks + (uint32_t)blk * 4u, &pa, 4)) return;
    B = (const float *)doa2u_xbe_at(pa, 28);
    if (!B || ((const uint32_t *)B)[6] == 0) return;
    if (s_mode == 1 && kind == 0) kind = 1;
    kl = (const uint8_t *)doa2u_xbe_at(X_KINDS + (uint32_t)kind * 8u, 5);
    if (!kl) return;
    memcpy(&la, kl, 4); nk = (int8_t)kl[4];
    types = nk > 0 ? (const uint8_t *)doa2u_xbe_at(la, (uint32_t)nk) : NULL;
    g = &s_g[s_head];
    if (++s_count > N_G) s_count = N_G;
    s_head = (s_head + 1) % N_G;
    if (kind == 2) { d2s_fx_rand(); n = 1.0f; }
    else n = (float)((int)d2s_fx_rand() % 3 + 3);
    n = (scale + 1.0f) * 0.5f * n;
    if (7.0f <= n) n = 7.0f;
    g->n = (int16_t)(int8_t)(int)n;
    len = v3len(dir);
    maxl = B[1] * B[0];
    if (maxl < len) len = maxl; else if (len < 0.0f) len = 0.0f;
    v3cross(up, dir, s1); v3setlen(s1, 1.0f);
    v3cross(s1, dir, s2); v3setlen(s2, 1.0f);
    memcpy(u, dir, 12); if (v3len(u) > 0.0f) v3setlen(u, 1.0f);
    g->age = (int16_t)(d2s_fx_rand() & 0x8000u);
    g->floor = (d2s_ground_height(pos[0], pos[2]) - 0.15f) - 1.0f;
    span_f = B[4] * 182.04445f;
    span = (int)span_f;
    for (i = 0; i < g->n; i++) {
        P *q = &g->q[i];
        int r = (int)d2s_fx_rand(), t;
        float fac, ca, sa, r1, r2, f2, sz;
        uint32_t ang;
        q->a = B[2];
        memcpy(q->p, pos, 12);
        t = types ? (int8_t)types[r % nk] : 5;
        q->type = t;
        fac = t < 5 ? 1.0f : 0.5f;
        ang = span ? (uint32_t)((r % span) - (span >> 1)) & 0xFFFFu : (uint32_t)(-(span >> 1)) & 0xFFFFu;
        ca = d2s_fx_cos16((int32_t)ang) * len;
        sa = d2s_fx_sin16((int32_t)ang);
        r1 = rndf() * sa * len;
        r2 = rndf() * sa * len * 0.75f;
        q->v[0] = u[0] * ca + s1[0] * r1 + r2 * s2[0];
        q->v[1] = s1[1] * r1 + u[1] * ca + r2 * s2[1];
        q->v[2] = s1[2] * r1 + u[2] * ca + r2 * s2[2];
        f2 = (rndf() + 1.0f) * 0.5f * fac;
        q->v[0] *= f2; q->v[1] *= f2 * 0.8f; q->v[2] *= f2;
        sz = (rndf() * 0.7f + 0.3f) * scale * B[3];
        q->sx = sz; q->sy = sz * 0.8f;
    }
}

static float sp_h(const float *b) { return b[1] - d2s_ground_height(b[0], b[2]); }
static void sp_at(float *e, const float *b, float dy) { e[0] = b[0]; e[1] = b[1] - 1.0f + dy; e[2] = b[2]; }
/* the floor callback (0 lets it spray; default 0x26F8F0: 0 on 6 and 9) */
static int blocked(const float *b)
{
    int s = d2s_current(), t = s >= 0 ? doa2u_stage_floor_type(s, d2s_area(s), b[0], b[2]) : -1;
    if (s_floor) return s_floor(t);
    return !(t == 6 || t == 9);
}
/* a ring of 8 round the middle of the hips and line 2 (block 10) */
static void ring(int f, int blk)
{
    const float *a = s_now[f][0], *b = s_now[f][2];
    float d[3] = { a[0] - b[0], a[1] - b[1], a[2] - b[2] }, m[3], e[3], v[3];
    uint32_t a1 = 0, a2 = 0;
    int k;
    for (k = 0; k < 3; k++) m[k] = d[k] * 0.5f + b[k];
    if (v3len(d) > 0.0f) v3setlen(d, 1.0f);
    e[1] = m[1] - 1.0f - 0.001f;
    for (k = 0; a2 < 0x20000u; k++, a2 += 0x4000u, a1 += 0x2000u) {
        float s1 = d2s_fx_sin16((int32_t)a1), c1 = d2s_fx_cos16((int32_t)a1), c2 = d2s_fx_cos16((int32_t)a2), cx, cz, rr;
        rr = (c2 * 0.25f + 0.75f) * 0.5f;
        cx = c1 * d[0] - s1 * d[2];
        cz = s1 * d[0] + c1 * d[2];
        e[0] = m[0] + rr * cx; e[2] = m[2] + rr * cz;
        v[0] = -(rr * cx * 0.0001f); v[2] = -(rr * cz * 0.0001f); v[1] = 0.06f;
        if (k & 3) d2s_fx_spray_emit(blk, e, v, 1, 1.0f);
        d2s_fx_spray_emit(blk, e, v, 2, 1.0f);
    }
}

/* EmitFighterSnowSpray 0x270040, a live frame (as kokuan.c spray_triggers) */
static void emit_frame(void)
{
    int16_t lines[3] = { 3, 9, 0 };
    int f, j, li;
    doa2u_xbe_read(X_LINES, lines, sizeof lines);
    for (f = 0; f < 2; f++)
        for (j = 0; j < 15; j++) { memcpy(s_prev[f][j], s_now[f][j], 12); d2s_bone_pos(f, j, s_now[f][j]); }
    if (!s_bones_ok) { memcpy(s_prev, s_now, sizeof s_now); s_bones_ok = 1; }
    for (f = 0; f < 2; f++) {
        uint32_t p = D2S_PLAYERS + (uint32_t)f * 0x68u;
        uint8_t st = MEM8(p + 0x33), mount = MEM8(p + 0x4B), splat = MEM8(p + 0x40);
        uint16_t mv = MEM16(p + 0x2E);
        if (!d2s_fighter_shown(f)) goto next;
        for (li = 0; li < 3; li++) {
            int bl = lines[li] >= 0 && lines[li] < 15 ? lines[li] : 0;
            const float *b0 = s_now[f][bl], *b1 = s_prev[f][bl];
            float d[3] = { b0[0] - b1[0], b0[1] - b1[1], b0[2] - b1[2] }, l = v3len(d), h0, h1, hl, e[3], v[3];
            float *t294 = &s_t294[f][li], *t27c = &s_t27c[f][li];
            if (l < 0.0002f) continue;
            h0 = sp_h(b0); h1 = sp_h(b1);
            hl = sqrtf(d[0] * d[0] + d[2] * d[2]);
            if (blocked(b0) && !(*t27c > 0.0f)) continue;
            if (li < 2) {
                if (*t294 <= 0.0f) {
                    if (mount == 1) continue;   /* GROUNDED: DOA2U skips the timers too */
                    sp_at(e, b0, -0.001f);
                    memcpy(v, d, 12);
                    if ((mv == 3 || mv == 0x10 || mv == 5) && hl >= 0.05f) {
                        v[0] = -v[0]; v[2] = -v[2]; v[1] = 0.03f;
                        d2s_fx_spray_emit(1, e, v, 2, 1.0f);
                        *t294 = 2.0f;
                    } else if (mv == 6) {
                        v[0] = -v[0]; v[2] = -v[2]; v[1] = 0.025f;
                        d2s_fx_spray_emit(2, e, v, 1, 1.0f);
                        *t294 = 3.0f;
                    } else if ((mv == 1 || mv == 4 || (mv >= 0x41 && mv <= 0x68)) && hl >= 0.08f) {
                        e[0] += 0.1f; v[1] = -v[1]; v3setlen(v, 0.045f); v[1] = 0.03f;
                        d2s_fx_spray_emit(0, e, v, 1, 1.0f);
                    } else if (mv == 2 || mv == 0xC || mv == 0xF) {
                        continue;
                    } else if (mv >= 0x15 && mv <= 0x2C && h0 < 0.15f && l >= 0.02f) {
                        e[0] += 0.1f; v[1] = -v[1]; v3setlen(v, 0.045f); v[1] = 0.03f;
                        d2s_fx_spray_emit(3, e, v, 1, 1.0f);
                        *t294 = 2.0f;
                    } else if ((h0 > 0.25f && h1 <= 0.25f) || *t27c > 0.0f) {   /* a foot leaving the snow: the kick */
                        float step, cntf, t;
                        int kind;
                        v[0] *= 0.75f; v[1] *= 0.75f * 0.5f; v[2] *= 0.75f;
                        if (*t27c <= 0.0f) *t27c = st == 0x09 ? 1.0f : 4.0f;   /* STUNNED_UNHOLDABLE */
                        kind = st == 0x01 ? 1 : ((int)*t27c % 2);   /* JUMPING */
                        if (kind < 0) kind = -kind;
                        step = st == 0x09 ? 0.15f : 0.07f;
                        cntf = floorf(l / step);
                        if (cntf > 5.0f) cntf = 5.0f;
                        for (t = 0.0f; t < cntf; t += 1.0f) {
                            float k = t / cntf;
                            e[0] = k * d[0] + b1[0]; e[1] = (d[1] * k + b1[1]) - 1.0f - 0.001f; e[2] = k * d[2] + b1[2];
                            d2s_fx_spray_emit(4, e, v, kind, 1.0f);
                        }
                    } else if (h0 > 0.25f || h1 <= 0.25f || hl <= 0.05f) {
                        if ((mv < 0x15 || mv > 0x2C) && h0 < 0.25f && h1 < 0.25f && hl >= 0.075f) {   /* shuffling */
                            if (l > 0.2f) { v[0] *= 0.2f / l; v[1] *= 0.2f / l; v[2] *= 0.2f / l; }
                            v[1] = -v[1]; v3setlen(v, 0.045f); e[0] += 0.1f; v[1] = 0.03f;
                            d2s_fx_spray_emit(6, e, v, 1, 1.0f);
                        }
                    } else {   /* a foot landing */
                        e[1] = b0[1] - 1.0f + 0.005f; v[1] = 0.03f;
                        d2s_fx_spray_emit(5, e, v, 1, 1.0f);
                    }
                }
                if (*t294 > 0.0f) *t294 -= 1.0f;
                if (*t294 < 0.0f) *t294 = 0.0f;
                if (*t27c > 0.0f) *t27c -= 1.0f;
                if (*t27c < 0.0f) *t27c = 0.0f;
            } else {   /* the hips */
                if (*t294 <= 0.0f) {
                    sp_at(e, b0, -0.001f);
                    v[0] = d[0]; v[1] = d[1] * 0.1f; v[2] = d[2];
                    if (!(st == 0x09 && s_state[f] == 0x09 && mount != 3 && (s_mount[f] == 2 || s_mount[f] == 0) && h0 < 0.5f && l > 0.05f)) {
                        if ((h0 <= 0.35f && h1 > 0.35f) || (st == 0x0F && s_state[f] != 0x0F)) ring(f, 10);   /* HIT_BY_GROUND_STOMP */
                        else if (splat == 1 && s_splat[f] != 1) d2s_fx_spray_emit(11, e, v, 2, 1.0f);
                    } else {   /* sliding low, stunned: a trail */
                        float cntf = floorf(l * 50.0f), t;
                        if (cntf > 16.0f) cntf = 16.0f;
                        v[0] *= 0.025f; v[2] *= 0.025f; v[1] = 0.035f;
                        for (t = 0.0f; t < cntf; t += 1.0f) {
                            float k = t / cntf;
                            e[0] = k * d[0] + b0[0]; e[1] = (k * d[1] + b0[1]) - 1.0f - 0.01f; e[2] = k * d[2] + b0[2];
                            d2s_fx_spray_emit(8, e, v, 1, 1.0f);
                        }
                        *t294 = 1.0f;
                    }
                }
                if (*t294 > 0.0f) *t294 -= 1.0f;
                if (*t294 < 0.0f) *t294 = 0.0f;
            }
        }
    next:
        s_state[f] = st; s_mount[f] = mount; s_splat[f] = splat;
    }
}

/* MoveSnowSprayParticles 0x26FD40, a live frame */
static void move_frame(void)
{
    static const float zero[3] = { 0.0f, 0.0f, 0.0f };
    float w[3] = { 0.0f, 0.0f, 0.0f }, rise = s_mode == 1 ? -0.0003f : -0.0015f, step = d2s_fx_time_step();
    int gi, i, istep = (int)step;
    if (istep == 0) istep = 1;
    d2s_fx_wind_at(w, 0, zero);
    for (gi = 0; gi < s_count; gi++) {
        G *g = &s_g[gi];
        int dead = 0;
        if (g->n == 0 || g->age < 0) continue;
        g->age = (int16_t)(g->age + istep);
        if (g->age >= 0) {
            for (i = 0; i < g->n; i++) {
                P *q = &g->q[i];
                if (q->a <= 0.0f) { dead++; continue; }
                q->p[0] += step * q->v[0]; q->p[1] += q->v[1] * step; q->p[2] += q->v[2] * step;
                if (q->type < 5) {
                    q->v[1] -= step * 0.00272f;
                    if (q->type < 3) {
                        float k = step * (1.0f - q->sx) * (1.0f - q->sx);
                        q->v[0] += w[0] * 0.02f * k; q->v[2] += w[2] * 0.02f * k;
                    } else {
                        q->v[0] += step * w[0] * 0.05f; q->v[2] += step * w[2] * 0.05f;
                    }
                    if (q->p[1] < g->floor) q->a = -1.0f;
                } else {
                    q->v[1] += step * rise;
                    q->v[0] += step * w[0] * 0.05f; q->v[2] += step * w[2] * 0.05f;
                    q->a *= s_fade;
                    if (q->p[1] < g->floor - 0.5f || q->a < 0.05f) q->a = -1.0f;
                    q->sx *= s_grow; q->sy *= s_grow;
                }
            }
            if (g->n != dead) continue;
        }
        g->n = 0;
        g->age = -1;
    }
}

/* ProcessSnowSprayFrame 0x2718D0 */
void d2s_fx_spray_frame(void)
{
    if (!spray_owned()) return;
    emit_frame();
    move_frame();
}

static void draw_obj(int16_t id, float a)   /* DrawObjectEx(.., 0x700, a) */
{
    if (id < 0 || a <= 0.0f) return;
    if (a >= 1.0f) d2s_draw_opaque((uint16_t)id);
    else d2s_draw_alpha((uint16_t)id, a);
}

/* BuildSnowSprayMatrices 0x26F350 + 0x26F720: the clumps (not in mode 1),
 * then the puffs (60 at most) and streaks */
void d2s_fx_spray_draw(void)
{
    D2SMat saved = d2s_w, base;
    int gi, i, puffs = 0;
    if (!spray_owned() || s_count <= 0) return;
    d2s_w = d2s_world;
    d2s_w_translate(0.0f, 1.0f, 0.0f);
    base = d2s_w;
    if (s_mode != 1)
        for (gi = 0; gi < s_count; gi++)
            for (i = 0; i < s_g[gi].n; i++) {
                const P *q = &s_g[gi].q[i];
                uint32_t age = (uint16_t)s_g[gi].age;
                if (!(q->a > 0.0f) || q->type > 2 || q->type < 0) continue;
                d2s_w = base;
                d2s_w_translate(q->p[0], q->p[1], q->p[2]);
                d2s_w_rot_x((age * 0x71Cu) & 0xFFFFu);
                d2s_w_rot_z((age * 0x38Eu) & 0xFFFFu);
                d2s_w_scale(0.5f);
                d2s_w_scale(q->sx);
                draw_obj(s_cfg[q->type], 1.0f);
            }
    d2s_set_blend(0x302, 0x303);
    for (gi = 0; gi < s_count; gi++)       /* puffs first, as 0x26F720 */
        for (i = 0; i < s_g[gi].n; i++) {
            const P *q = &s_g[gi].q[i];
            uint32_t age = (uint16_t)s_g[gi].age;
            if (!(q->a > 0.0f) || q->type < 5 || puffs >= 60) continue;
            d2s_w = base;
            d2s_w_translate(q->p[0], q->p[1], q->p[2]);
            d2s_w_rot_y(d2s_yaw);
            d2s_w_rot_x((uint32_t)-(int32_t)d2s_pitch);
            d2s_w_rot_z((age * 0x5Bu) & 0xFFFFu);
            d2s_w_scale3(q->sx, q->sy, 1.0f);
            draw_obj(s_cfg[5], q->a);
            puffs++;
        }
    for (i = 3; i <= 4; i++) {
        int k;
        for (gi = 0; gi < s_count; gi++)
            for (k = 0; k < s_g[gi].n; k++) {
                const P *q = &s_g[gi].q[k];
                uint32_t age = (uint16_t)s_g[gi].age;
                if (!(q->a > 0.0f) || q->type != i) continue;
                d2s_w = base;
                d2s_w_translate(q->p[0], q->p[1], q->p[2]);
                d2s_w_rot_y(d2s_yaw);
                d2s_w_rot_x((uint32_t)-(int32_t)d2s_pitch);
                d2s_w_rot_z((age * 0x71Cu) & 0xFFFFu);
                d2s_w_scale3(0.15f, 0.15f, 1.0f);
                d2s_w_scale3(q->sx, q->sx, 1.0f);
                draw_obj(s_cfg[i], 0.75f);
            }
    }
    d2s_w = saved;
}

int d2s_fx_spray_live(void)
{
    int gi, i, n = 0;
    for (gi = 0; gi < s_count; gi++) for (i = 0; i < s_g[gi].n; i++) if (s_g[gi].q[i].a > 0.0f) n++;
    return n;
}
