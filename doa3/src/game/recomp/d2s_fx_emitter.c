/* DOA2 Ultimate's ground-particle emitters (dust kicked up by the fighters'
 * feet and hits; DOA2.xbe 0x26D7D0-0x26F1D0). See d2s_fx.h. Users: Safari
 * (0x2519F7 ground, 0x26EBF0 draw, 0x26E850 at its events), Prairie
 * (Prairie_ProcessGroundParticles 0x216A12), Great Wall, Suspension
 * Bridge. DOA3 has no such code (no 16 x 0x1BC pool in its gen).
 *
 * DOA2U: a pool of 16 emitters (0xE5B600, 0x1BC bytes) and their live list
 * (0xE5D1C0[16], top 0xE5D200, -1 none). An emitter: +0 its point, +0x10
 * a velocity (kept, not used), group A 4 particles (+0x20), group B 3
 * (+0xC0), group C 3 streaks (+0x138), +0x1B0 in use, +0x1B2 its life (180
 * frames), +0x1B4 its place in the list. A particle (0x28 bytes): {pos,
 * velocity, size, size step, s16 z turn, its step, s16 life, first life};
 * a streak: {start, end, velocity, -, s16 life, first life}.
 * Draw (0x26E5B0 / 0x26EBF0): SRCALPHA / INVSRCALPHA; each emitter's point
 * pulled 0.5 toward the eye; A and B face the camera (0xE5B5C0: Y yaw, X
 * -pitch), turned by their z, scaled by their size, objects A / B
 * (0xE5D204 / 0xE5D208); C (0x26E310 / 0x26E900) object C stretched from
 * start to end, turned to the eye. The objects were given render flags
 * (1, 0) (blend, no depth writes) at the init; DrawObjectIfVisible(obj, a)
 * is DOA3's faded draw (d2s_draw_alpha) under those blend factors.
 * Bone lines (DOA2U g_abFighterBoneLines {now, previous}) are DOA3's bones
 * now and a frame before, as Koku An's snow spray (kokuan.c). */
#define RECOMP_GENERATED_CODE
#include "recomp_types.h"
#include <string.h>
#include <math.h>
#include "../doa2u_xbe.h"
#include "../doa2u_stage.h"
#include "d2s_fx.h"

#define N_EM       16
#define X_BONES    0x7ADF38u    /* 6 s16 bone lines the ground test looks at (0x26EF50; [0]: 0x26E850's) */

typedef struct { float p[3], v[3], size, dsize; int16_t ang, dang, life, life0; } EmP;   /* 0x28 */
typedef struct { float s[3], p[3], v[3]; int16_t life, life0; } EmS;                     /* 0x28 */
typedef struct {
    float pos[3], vel[3];
    EmP a[4], b[3];
    EmS c[3];
    int16_t used, life;
    int32_t index;
} Em;

static Em s_pool[N_EM];
static Em *s_list[N_EM];
static int s_top = -1;                       /* 0xE5D200 */
static uint32_t s_obj[3];                    /* 0xE5D204 / 08 / 0C: DOA2U object ids */
static float s_scale = 1.0f;                 /* 0xE5D210 */
static int s_cool[2][6];                     /* 0xE5B544 .. 0xE5B570 */
static D2SFxEmitFilter s_filter;             /* 0xE5B540 (NULL: 0x26F190) */
static D2SFxEmitSpawn s_spawn;               /* 0xE5D214 (NULL: 0x26D870) */
static float s_now[2][6][3], s_prev[2][6][3];
static int s_bones_ok;
static int s_owner = -1;
static unsigned s_slot, s_epoch;

static int emit_owned(void)
{
    unsigned slot = MEM8(D2S_VA(0xC59865u)) & 1u;
    return s_owner >= 0 && s_owner == d2s_current() && s_slot == slot && s_epoch == d2s_slot_epoch(slot);
}
int d2s_fx_emit_mine(uint32_t obj_a) { return emit_owned() && s_obj[0] == obj_a; }

static float rnd(void) { return (float)(int)d2s_fx_rand() * 3.0517578e-05f; }

/* FUN_0026D7D0 */
void d2s_fx_emit_reset(void)
{
    int i;
    s_top = -1;
    for (i = 0; i < N_EM; i++) s_pool[i].used = 0;
    memset(s_cool, 0, sizeof s_cool);
    s_bones_ok = 0;
}

/* FUN_0026F1D0(objA, objB, objC, scale) */
void d2s_fx_emit_init(uint32_t obj_a, uint32_t obj_b, uint32_t obj_c, float scale)
{
    d2s_fx_emit_reset();
    s_obj[0] = obj_a; s_obj[1] = obj_b; s_obj[2] = obj_c;
    s_owner = d2s_current();
    s_slot = MEM8(D2S_VA(0xC59865u)) & 1u;
    s_epoch = d2s_slot_epoch(s_slot);
    d2s_fx_render_flags(d2s_obj_at(obj_a), 1, 0);
    d2s_fx_render_flags(d2s_obj_at(obj_b), 1, 0);
    d2s_fx_render_flags(d2s_obj_at(obj_c), 1, 0);
    s_scale = scale;
    s_filter = NULL;
    s_spawn = NULL;
}

void d2s_fx_emit_set_filter(D2SFxEmitFilter fn) { s_filter = fn; }
/* FUN_0026E8E0 */
void d2s_fx_emit_set_spawner(D2SFxEmitSpawn fn) { s_spawn = fn; }

/* FUN_0026D810 */
static Em *alloc(void)
{
    int i;
    for (i = 0; i < N_EM; i++) {
        Em *e = &s_pool[i];
        if (e->used) continue;
        s_list[++s_top] = e;
        e->index = s_top;
        e->used = 1;
        return e;
    }
    return NULL;
}

/* FUN_0026D870(pos, vel, scale) */
int d2s_fx_emit_spawn_default(const float *pos, const float *vel, float scale)
{
    Em *e = alloc();
    float s, z;
    int i;
    if (!e) return 0;
    memcpy(e->pos, pos, 12);
    memcpy(e->vel, vel, 12);
    e->life = 0xB4;
    s = s_scale * scale; z = s * 0.0f;
    for (i = 0; i < 4; i++) {
        EmP *q = &e->a[i];
        q->p[0] = (rnd() - 0.5f) * 0.01f * s;
        q->p[1] = z;
        q->p[2] = (rnd() - 0.5f) * 0.01f * s;
        q->v[0] = (rnd() - 0.5f) * 0.1f * s;
        q->v[1] = rnd() * 0.002f + 0.005f;
        q->v[2] = (rnd() - 0.5f) * 0.1f * s;
        q->ang = (int16_t)(d2s_fx_rand() << 1);
        q->dang = (int16_t)((d2s_fx_rand() & 0x1Fu) + 0x20u);
        q->size = (rnd() + 1.0f) * 0.1f * s;
        q->dsize = (rnd() * 0.002f + 0.003f) * s;
        q->life = q->life0 = (int16_t)((int)d2s_fx_rand() % 0x1E + 0x78);
    }
    for (i = 0; i < 3; i++) {
        EmP *q = &e->b[i];
        q->p[0] = (rnd() - 0.5f) * 0.01f * s;
        q->p[1] = z;
        q->p[2] = (rnd() - 0.5f) * 0.01f * s;
        q->v[0] = (rnd() - 0.5f) * 0.06f * s;
        q->v[1] = rnd() * 0.002f + 0.005f;
        q->v[2] = (rnd() - 0.5f) * 0.06f * s;
        q->ang = (int16_t)(d2s_fx_rand() << 1);
        q->dang = (int16_t)((d2s_fx_rand() & 0x1Fu) + 0x20u);
        q->size = (rnd() * 0.15f + 0.2f) * s;
        q->dsize = (rnd() * 0.0025f + 0.003f) * s;
        q->life = q->life0 = (int16_t)((int)d2s_fx_rand() % 0x1E + 0x3C);
    }
    for (i = 0; i < 3; i++) {
        EmS *q = &e->c[i];
        float d[3], l, k;
        d[0] = (rnd() - 0.5f) * s;
        d[1] = rnd() * 0.2f + 0.3f;
        d[2] = (rnd() - 0.5f) * s;
        l = sqrtf(d[0] * d[0] + d[1] * d[1] + d[2] * d[2]);
        if (l > 0.0f) { d[0] /= l; d[1] /= l; d[2] /= l; }
        q->s[1] = s * -0.1f;
        q->s[0] = z;
        q->s[2] = z;
        q->p[0] = d[0] * 0.15f + z;
        q->p[1] = d[1] * 0.15f + s * -0.1f;
        q->p[2] = d[2] * 0.15f + z;
        k = (rnd() * 0.07f + 0.1f) * s;
        q->v[0] = k * d[0]; q->v[1] = k * d[1]; q->v[2] = k * d[2];
        q->life = q->life0 = (int16_t)((int)d2s_fx_rand() % 10 + 0x14);
    }
    return 1;
}

/* 2026-12-24: Safari's two spawners, Safari_HandleParticleSpawn 0x242640 at
 * a preset (its 0xE45DCC != 0: every use sets one) and 0x23F500 (its
 * debris): one group A particle of `size`, `at_y` over the point; the rest
 * of the emitter lives a frame. 0x23F500 (at_y 1) also spreads its start. */
int d2s_fx_emit_spawn_one(const float *pos, const float *vel, float size, float at_y)
{
    Em *e = alloc();
    EmP *q;
    int i;
    if (!e) return 0;
    memcpy(e->pos, pos, 12);
    memcpy(e->vel, vel, 12);
    e->life = 100;
    q = &e->a[0];
    q->p[0] = at_y != 0.0f ? (rnd() - 0.5f) * 0.01f : 0.0f;
    q->p[1] = at_y;
    q->p[2] = at_y != 0.0f ? (rnd() - 0.5f) * 0.01f : 0.0f;
    q->v[0] = (rnd() - 0.5f) * 0.1f;
    q->v[1] = rnd() * 0.002f + 0.005f;
    q->v[2] = (rnd() - 0.5f) * 0.1f;
    q->ang = (int16_t)(d2s_fx_rand() << 1);
    q->dang = (int16_t)((d2s_fx_rand() & 0x1Fu) + 0x20u);
    q->size = size;
    q->dsize = rnd() * 0.002f + 0.003f;
    q->life = q->life0 = (int16_t)((int)d2s_fx_rand() % 0x14 + 0x3C);
    for (i = 1; i < 4; i++) { e->a[i].size = e->a[i].dsize = 0.0f; e->a[i].life = e->a[i].life0 = 1; }
    for (i = 0; i < 3; i++) { e->b[i].size = e->b[i].dsize = 0.0f; e->b[i].life = e->b[i].life0 = 1; e->c[i].life = e->c[i].life0 = 1; }
    return 1;
}

static int spawn(const float *pos, const float *vel, float scale)
{
    return s_spawn ? s_spawn(pos, vel, scale) : d2s_fx_emit_spawn_default(pos, vel, scale);
}

static void step_p(EmP *q, float damp, float k, float g)
{
    if (q->life <= 0) return;
    q->ang = (int16_t)(q->ang + q->dang);
    q->p[0] += q->v[0]; q->p[1] += q->v[1]; q->p[2] += q->v[2];
    q->v[0] *= damp; q->v[2] *= damp;
    q->v[1] = q->v[1] * k - g;
    q->size += q->dsize;
    q->life--;
}

/* FUN_0026DD60, a live frame. As DOA2U: the loop's count is taken first and
 * a removed emitter's place gets the list's last, the walk going on past
 * it (the last is then stepped at its old place, the moved one not twice) */
void d2s_fx_emit_update(void)
{
    int i, n;
    if (!emit_owned() || s_top < 0) return;
    n = s_top + 1;
    for (i = 0; i < n; i++) {
        Em *e = s_list[i];
        int j;
        for (j = 0; j < 4; j++) step_p(&e->a[j], 0.82f, 0.95f, 5e-05f);
        for (j = 0; j < 3; j++) step_p(&e->b[j], 0.75f, 0.94f, 0.00015f);
        for (j = 0; j < 3; j++) {
            EmS *q = &e->c[j];
            if (q->life <= 0) continue;
            q->p[0] += q->v[0]; q->p[1] += q->v[1]; q->p[2] += q->v[2];
            q->v[0] *= 0.7f; q->v[2] *= 0.7f;
            q->v[1] = q->v[1] * 0.7f - 0.00015f;
            q->life--;
        }
        e->life--;
        if (e->life < 0 && e->index >= 0 && e->index < N_EM && s_top >= 0 && s_top < N_EM) {
            int k = e->index;
            e->used = 0;
            s_list[s_top]->index = k;
            s_list[k] = s_list[s_top];
            s_top--;
        }
    }
}

/* 0x26F190: not on floor values 5, 6, 9 nor outside (15 and up) */
static int filter_default(const float *p)
{
    int s = d2s_current(), t;
    if (s < 0) return 1;
    t = doa2u_stage_floor_type(s, d2s_area(s), p[0], p[2]);
    if (t >= 15) return 0;
    return !(t == 6 || t == 9 || t == 5);
}

static int bone_id(int j)
{
    const int16_t *b = (const int16_t *)doa2u_xbe_at(X_BONES, 12);
    return b ? b[j] : -1;
}

static float dist3(const float *a, const float *b)
{
    float x = a[0] - b[0], y = a[1] - b[1], z = a[2] - b[2];
    return sqrtf(x * x + y * y + z * z);
}

/* FUN_0026EF50, a live frame: a foot (and the other lines of 0x7ADF38)
 * crossing 0.2 over the ground, or moving more than 0.3 a frame under it,
 * spawns an emitter on the ground (6 frames between two of the same line) */
void d2s_fx_emit_ground(void)
{
    static const float vel[3] = { 0.0f, 0.002f, 0.0f };   /* 0x3B03126F */
    int f, j;
    if (!emit_owned()) return;
    for (f = 0; f < 2; f++)
        for (j = 0; j < 6; j++) {
            int b = bone_id(j);
            memcpy(s_prev[f][j], s_now[f][j], 12);
            if (b >= 0) d2s_bone_pos(f, b, s_now[f][j]);
        }
    if (!s_bones_ok) { memcpy(s_prev, s_now, sizeof s_now); s_bones_ok = 1; }
    for (f = 0; f < 2; f++) {
        if (!d2s_fighter_shown(f)) continue;
        for (j = 0; j < 6; j++) {
            const float *a = s_now[f][j], *o = s_prev[f][j];
            float g = d2s_ground_height(a[0], a[2]), p[3];
            int *cool = &s_cool[f][j];
            if (!(s_filter ? s_filter(a) : filter_default(a))) continue;
            if ((a[1] - g < 0.2f && 0.2f < o[1] - g) || (0.2f < a[1] - g && o[1] - g < 0.2f)) {
                if (*cool < 1) {
                    p[0] = a[0]; p[1] = g; p[2] = a[2];
                    spawn(p, vel, 1.0f);
                    *cool = 6;
                }
            }
            if (a[1] - g < 0.2f && *cool < 1 && 0.3f < dist3(a, o)) {
                p[0] = a[0]; p[1] = g; p[2] = a[2];
                spawn(p, vel, 1.0f);
                *cool = 6;
            }
            if (0 < *cool) (*cool)--;
        }
    }
}

/* FUN_0026E850(fighter): at its first line of 0x7ADF38 */
void d2s_fx_emit_at_fighter(int f)
{
    static const float vel[3] = { 0.0f, 0.002f, 0.0f };
    float p[3];
    int b = bone_id(0);
    if (!emit_owned() || f < 0 || f > 1 || b < 0 || !d2s_fighter_shown(f)) return;
    d2s_bone_pos(f, b, p);
    spawn(p, vel, 1.0f);
}

/* M = L * M (DOA2U's MultiplyWorkMatrixRH: L in the object's space) */
static void w_premul(const float *l)
{
    D2SMat r;
    int i, k;
    for (i = 0; i < 4; i++)
        for (k = 0; k < 4; k++)
            r.m[i * 4 + k] = l[i * 4] * d2s_w.m[k] + l[i * 4 + 1] * d2s_w.m[4 + k]
                           + l[i * 4 + 2] * d2s_w.m[8 + k] + l[i * 4 + 3] * d2s_w.m[12 + k];
    d2s_w = r;
}

static void cross(const float *a, const float *b, float *o)
{
    o[0] = a[1] * b[2] - a[2] * b[1];
    o[1] = a[2] * b[0] - a[0] * b[2];
    o[2] = a[0] * b[1] - a[1] * b[0];
}
static void norm(float *v)
{
    float l = sqrtf(v[0] * v[0] + v[1] * v[1] + v[2] * v[2]);
    if (l > 0.0f) { v[0] /= l; v[1] /= l; v[2] /= l; }
}

/* 0x26E900's fade: in over the first tenth, out after 0.3 of the life */
static float fade(const int16_t *life)
{
    float f;
    if (life[0] <= 0 || life[1] <= 0) return 0.0f;
    f = 1.0f - (float)(uint16_t)life[0] / (float)(uint16_t)life[1];
    if (f < 0.1f) return f * 10.0f;
    if (f < 0.3f) return 1.0f;
    return 1.0f - (f - 0.3f) * 1.4285715f;
}

/* FUN_0026E310 / FUN_0026E900: a streak from base + start to base + end */
static void streak(const float *base, const EmS *q, float a)
{
    float c[3], e[3], m[3], d[3], t[3], n1[3], n2[3], l[16], len;
    c[0] = base[0] + q->s[0]; c[1] = base[1] + q->s[1]; c[2] = base[2] + q->s[2];
    e[0] = base[0] + q->p[0]; e[1] = base[1] + q->p[1]; e[2] = base[2] + q->p[2];
    len = dist3(c, e);
    m[0] = (e[0] + c[0]) * 0.5f; m[1] = (e[1] + c[1]) * 0.5f; m[2] = (e[2] + c[2]) * 0.5f;
    d[0] = e[0] - c[0]; d[1] = e[1] - c[1]; d[2] = e[2] - c[2];
    t[0] = d2s_eye[0] - c[0]; t[1] = d2s_eye[1] - c[1]; t[2] = d2s_eye[2] - c[2];
    cross(d, t, n1); norm(n1);
    cross(n1, d, n2); norm(n2);
    memset(l, 0, sizeof l);
    l[0] = c[0] - m[0]; l[1] = c[1] - m[1]; l[2] = c[2] - m[2];
    l[4] = n1[0]; l[5] = n1[1]; l[6] = n1[2];
    l[8] = n2[0]; l[9] = n2[1]; l[10] = n2[2];
    l[15] = 1.0f;
    d2s_w = d2s_world;
    d2s_w_translate(m[0], m[1], m[2]);
    w_premul(l);
    d2s_w_scale3(1.0f, len, len);
    d2s_draw_alpha(s_obj[2], a);
}

/* 0x26E5B0 (faded 0: life / first life) and 0x26EBF0 (faded 1: 0x26E900's
 * curve times a_a / a_b / a_c) */
static void draw(int faded, float aa, float ab, float ac)
{
    D2SMat saved = d2s_w, base;
    int i, j;
    if (!emit_owned() || d2s_fx_menu_backdrop()) return;
    d2s_set_blend(0x302, 0x303);
    for (i = 0; i <= s_top; i++) {
        const Em *e = s_list[i];
        float t[3], l, p[3];
        t[0] = d2s_eye[0] - e->pos[0]; t[1] = d2s_eye[1] - e->pos[1]; t[2] = d2s_eye[2] - e->pos[2];
        l = sqrtf(t[0] * t[0] + t[1] * t[1] + t[2] * t[2]);
        if (l > 0.0f) { l = 0.5f / l; t[0] *= l; t[1] *= l; t[2] *= l; }
        p[0] = t[0] + e->pos[0]; p[1] = t[1] + e->pos[1]; p[2] = t[2] + e->pos[2];
        d2s_w = d2s_world;
        d2s_w_translate(p[0], p[1], p[2]);
        base = d2s_w;
        for (j = 0; j < 7; j++) {
            const EmP *q = j < 4 ? &e->a[j] : &e->b[j - 4];
            float a;
            if (q->life <= 0 || q->life0 <= 0) continue;
            d2s_w = base;
            d2s_w_translate(q->p[0], q->p[1], q->p[2]);
            d2s_w_rot_y(d2s_yaw);
            d2s_w_rot_x((uint32_t)-(int32_t)d2s_pitch);
            d2s_w_rot_z((uint32_t)(int32_t)q->ang);
            d2s_w_scale3(q->size, q->size, 1.0f);
            a = faded ? fade(&q->life) * (j < 4 ? aa : ab) : (float)q->life / (float)q->life0;
            d2s_draw_alpha(s_obj[j < 4 ? 0 : 1], a);
        }
        for (j = 0; j < 3; j++) {
            const EmS *q = &e->c[j];
            if (q->life <= 0 || q->life0 <= 0) continue;
            streak(p, q, faded ? fade(&q->life) * ac : (float)q->life / (float)q->life0);
        }
    }
    d2s_set_blend(0x302, 0x303);
    d2s_w = saved;
}

void d2s_fx_emit_draw(void) { draw(0, 1.0f, 1.0f, 1.0f); }                                      /* FUN_0026E5B0 */
void d2s_fx_emit_draw_faded(float a_a, float a_b, float a_c) { draw(1, a_a, a_b, a_c); }       /* FUN_0026EBF0 */

int d2s_fx_emit_live(void) { return s_top + 1; }
