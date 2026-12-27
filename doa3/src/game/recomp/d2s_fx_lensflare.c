/* DOA2 Ultimate's lens flare (DOA2.xbe 0x276910-0x277640) and the stage
 * glow's request (0x2761C0 / 0x276830). See d2s_fx.h. Users: White Storm,
 * Dragon Hill, Island, Danger Zone, Great Wall, Safari, Suspension Bridge,
 * Crimson, Miyama; the glow: Yozakura (yozakura.c's own call, kept),
 * Cyclotron.
 * DOA2U measures how much of the sun shows with two visibility tests a sun
 * (0x276D40): the sun's object drawn with colour and depth writes off,
 * before the scene (pass 0) and after it (pass 1). The host counts the same
 * pixels with D3D11 occlusion queries around the draws (NOP markers 0xB0 /
 * 0xB1, d3d8_post_glow.c); each result comes a frame or so later, as
 * DOA2U's own do (it reads the last test's before it asks again). */
#define RECOMP_GENERATED_CODE
#include "recomp_types.h"
#include <string.h>
#include <math.h>
#include "../doa2u_xbe.h"
#include "d2s_fx.h"

unsigned d3d8_occlusion_result(unsigned id, unsigned *seq);   /* d3d8_post_glow.c */

#define X_LIMITS     0x7AE468u   /* {0.8, 1.0, 0.5}: |x|, |y| on screen, the fade's cap */
#define RS_MARKER    0x40100u    /* NOP: the host's markers */
#define RS_BLEND_ON  0x40304u
#define RS_BLEND_COL 0x4034Cu
#define RS_CMASK     0x40358u
#define RS_ZWRITE    0x4035Cu
#define C_BLEND_ON   D2S_VA(0x1EB05Cu)   /* DOA3's render-state caches (DOA2U's 0x3552xx + 0x16A2F0 less) */
#define C_ZWRITE     D2S_VA(0x1EB070u)
#define C_CMASK      D2S_VA(0x1EB07Cu)
#define C_BLEND_COL  D2S_VA(0x1EB09Cu)
#define C_STENCIL_ON D2S_VA(0x1EB164u)
#define FLARE_TRIES  8           /* a test the host never ran (a hidden frame) is given up */

#define MAT_FIRST(o) ((o) + 0x60u)
#define MAT_NEXT(m)  ((m) + MEM32((m) + 4u) * 4u)
#define OBJ_SPHERE   0x50u       /* DOA3's object: {x, y, z, r} */

static void rs(uint32_t state, uint32_t cache, uint32_t v) { d2s_set_rs(state, v); if (cache) MEM32(cache) = v; }

/* DrawObjectEx(obj, 0x700, 1.0) under the states set: DOA3 draws a
 * material at once only when its word +8 is 0 (0x17D900), so the words are
 * 0 for the call; the depth writes follow the material's (+8 high half 2:
 * off), as DOA2U's CullType bit 3 does. */
static void draw_now(uint32_t obj, int zwrites)
{
    uint32_t m, saved[64], zw = MEM32(C_ZWRITE);
    int n = 0, i, off = 0;
    if (!obj) return;
    for (m = MAT_FIRST(obj); MEM32(m) != 0 && MEM32(m + 4u) && n < 64; m = MAT_NEXT(m)) {
        saved[n++] = MEM32(m + 8u);
        if ((MEM32(m + 8u) >> 16) == 2u) off = 1;
        MEM32(m + 8u) = 0;
    }
    if (!zwrites) off = 1;
    if (off) rs(RS_ZWRITE, C_ZWRITE, 0);
    d2s_w_apply();
    d2s_draw_stage_object(obj);
    if (off) rs(RS_ZWRITE, C_ZWRITE, zw);
    for (m = MAT_FIRST(obj), i = 0; i < n; m = MAT_NEXT(m), i++) MEM32(m + 8u) = saved[i];
}

static uint32_t sun_obj(const D2SFxFlare *f, int i) { return d2s_obj_at(f->sun[i].obj); }

/* TestSphereVisibility(&obj->BoundingSphere) in the suns' space */
static int sun_visible(const D2SFxFlare *f, int i, const D2SMat *at)
{
    uint32_t o = sun_obj(f, i);
    float c[3];
    if (!o) return 0;
    d2s_to_world(at, (const float *)XBOX_PTR(o + OBJ_SPHERE), c);
    return d2s_sphere_visible(c, MEMF(o + OBJ_SPHERE + 12u));
}

/* FUN_00276910 */
void d2s_fx_flare_reset(D2SFxFlare *f)
{
    int i;
    for (i = 0; i < 4; i++) {
        f->pix[i][0] = 1; f->pix[i][1] = 0;
        f->pending[i][0] = f->pending[i][1] = 0;
        f->tries[i][0] = f->tries[i][1] = 0;
    }
}

int d2s_fx_flare_init(D2SFxFlare *f, uint32_t xbe_suns, uint32_t xbe_elems, uint32_t xbe_limits)
{
    int i;
    memset(f, 0, sizeof *f);
    f->xbe_elems = xbe_elems;
    if (!doa2u_xbe_read(xbe_limits ? xbe_limits : X_LIMITS, f->limits, sizeof f->limits)) return 0;
    for (i = 0; i < 4 && xbe_suns; i++) {
        uint32_t s = xbe_suns + (uint32_t)i * 0x28u;
        D2SFxSun *u = &f->sun[i];
        if (doa2u_xbe_f32(s + 0xCu) == -1.0f) break;
        doa2u_xbe_read(s, u->pos, 12);
        u->w = doa2u_xbe_f32(s + 0xCu);
        u->obj = (uint16_t)(doa2u_xbe_u32(s + 0x20u) & 0xFFFFu);
        u->cb = doa2u_xbe_u32(s + 0x24u);
    }
    f->nsun = i;
    d2s_fx_flare_reset(f);
    return f->nsun;
}

/* FUN_00276D40(sun, pass, i): the last test's pixels in, a new test out */
static void flare_test(D2SFxFlare *f, int i, int pass)
{
    unsigned id = (unsigned)(i * 2 + pass), seq;
    uint32_t px = d3d8_occlusion_result(id, &seq), cm, st;
    if (f->pending[i][pass]) {
        if (seq == f->seq[i][pass]) {   /* still in flight: DOA2U waits for its callback */
            if (++f->tries[i][pass] < FLARE_TRIES) return;
        } else if (pass == 0) f->pix[i][0] = px ? px : 1u;
        else f->pix[i][1] = px;
        f->pending[i][pass] = 0;
    }
    f->tries[i][pass] = 0;
    f->seq[i][pass] = seq;
    cm = MEM32(C_CMASK);
    st = MEM32(C_STENCIL_ON);
    rs(RS_CMASK, C_CMASK, 0);
    d2s_set_stencil_enable(0);
    d2s_set_rs(RS_MARKER, 0xB0000000u | id);
    draw_now(sun_obj(f, i), 0);   /* SetXPRObjectRenderFlags(.., 1, 0): depth writes off */
    rs(RS_CMASK, C_CMASK, cm);
    d2s_set_rs(RS_MARKER, 0xB1000000u | id);
    f->pending[i][pass] = 1;
    d2s_set_stencil_enable(st);
}

/* FUN_002775B0 */
void d2s_fx_flare_occlusion(D2SFxFlare *f)
{
    D2SMat at = d2s_w;
    int i;
    for (i = 0; i < f->nsun; i++) {
        d2s_w = at;
        if (sun_visible(f, i, &at)) flare_test(f, i, 0);
    }
    d2s_w = at;
}

/* FUN_00276EE0 */
void d2s_fx_flare_draw(D2SFxFlare *f, float strength)
{
    D2SMat at = d2s_w;
    float vp[16], sw[4][3], eye[3], dir[3], len;
    uint32_t blend_on = MEM32(C_BLEND_ON);
    int i, j, k;
    for (i = 0; i < 4; i++)
        for (j = 0; j < 4; j++) {
            float t = 0.0f;
            for (k = 0; k < 4; k++) t += d2s_view[i * 4 + k] * d2s_proj[k * 4 + j];
            vp[i * 4 + j] = t;
        }
    memcpy(eye, d2s_eye, sizeof eye);
    /* the suns on screen: the fade by how far in from the limits */
    for (i = 0; i < f->nsun; i++) {
        D2SFxSun *u = &f->sun[i];
        float x, y, fade;
        d2s_to_world(&at, u->pos, sw[i]);
        for (j = 0; j < 4; j++)
            u->scr[j] = sw[i][0] * vp[j] + sw[i][1] * vp[4 + j] + sw[i][2] * vp[8 + j] + vp[12 + j];
        fade = -1.0f;
        if (u->scr[2] > 0.0f) {   /* DOA2U divides by the third */
            x = u->scr[0] * (1.0f / u->scr[2]);
            y = u->scr[1] * (1.0f / u->scr[2]);
            if (!(x < -f->limits[0] || x > f->limits[0] || y < -f->limits[1] || y > f->limits[1])) {
                float fx = 1.0f - fabsf(x) / f->limits[0], fy = 1.0f - fabsf(y) / f->limits[1];
                fade = fx < fy ? fx : fy;
                if (fade > f->limits[2]) fade = f->limits[2];
            }
        }
        u->fade = fade;
    }
    dir[0] = d2s_target[0] - eye[0]; dir[1] = d2s_target[1] - eye[1]; dir[2] = d2s_target[2] - eye[2];
    len = sqrtf(dir[0] * dir[0] + dir[1] * dir[1] + dir[2] * dir[2]);
    if (len != 0.0f) { dir[0] /= len; dir[1] /= len; dir[2] /= len; }
    for (i = 0; i < f->nsun; i++) {
        D2SFxSun *u = &f->sun[i];
        float d[3], dist, kk, p[3], a[3], b[3], s;
        uint32_t e;
        if (!(u->fade > 0.0f) || !sun_visible(f, i, &at)) { if (f->call) f->call(f, i); continue; }
        d[0] = eye[0] - sw[i][0]; d[1] = eye[1] - sw[i][1]; d[2] = eye[2] - sw[i][2];
        dist = sqrtf(d[0] * d[0] + d[1] * d[1] + d[2] * d[2]);
        if (dist == 0.0f) continue;
        /* p 0.4 towards the sun, a its mirror through the point 0.35 down
         * the view, b = (p - a) x 10: the elements' line */
        kk = 0.4f / dist;
        for (j = 0; j < 3; j++) {
            p[j] = eye[j] + kk * (sw[i][j] - eye[j]);
            a[j] = (dir[j] * 0.35000002f + eye[j] - p[j]) * 2.0f + p[j];
            b[j] = (p[j] - a[j]) * 10.000001f;
        }
        d2s_w = at;
        flare_test(f, i, 1);
        if (f->call) f->call(f, i);
        s = ((float)f->pix[i][1] / (float)f->pix[i][0] - 0.25f) * 2.857143f;
        if (!(0.0f < s)) s = 0.0f;
        else if (1.0f <= s) s = 1.0f;
        if (!f->xbe_elems) continue;
        for (e = f->xbe_elems, k = 0; k < 64 && doa2u_xbe_at(e, 24) && doa2u_xbe_u32(e) != 0xFFFFFFFFu; e += 24u, k++) {
            float el[6], r, q[3];
            uint32_t c, obj;
            doa2u_xbe_read(e, el, sizeof el);   /* {u32 object, fade, random, offset, sx, sy} */
            for (j = 0; j < 3; j++) q[j] = b[j] * (el[3] - 0.3f) + a[j];
            r = f->paused ? el[2] * 0.5f : (float)(int)d2s_fx_rand() * 3.0517578e-05f * el[2];
            c = (uint32_t)(int64_t)((el[1] - r) * u->fade * s * strength * 255.0f);
            c = ((c | 0xFFFFFF00u) << 8 | c) << 8 | c;
            rs(RS_BLEND_COL, C_BLEND_COL, c);
            d2s_set_blend(0x8001u, 1u);
            rs(RS_BLEND_ON, C_BLEND_ON, 1);
            /* rollback.491: the object is the record's first dword as it is
             * (0x27756C: MOV EDX, [EDI - 4]), not a float: (int) of 0xCE's
             * bits as a float (a denormal) drew object 0 for every element,
             * Island's sun a column of slivers */
            obj = d2s_obj_at(doa2u_xbe_u32(e));
            d2s_w = d2s_world;
            d2s_w_translate(q[0], q[1], q[2]);
            d2s_w_rot_y(d2s_yaw);
            d2s_w_rot_x((uint32_t)-(int32_t)d2s_pitch);
            d2s_w_scale3(el[4], el[5], 1.0f);
            draw_now(obj, 1);
        }
    }
    rs(RS_BLEND_COL, C_BLEND_COL, 0);
    d2s_set_blend(0x302u, 0x303u);
    rs(RS_BLEND_ON, C_BLEND_ON, blend_on);
    d2s_w = at;
}

/* ApplyStageGlow (0x2761C0 / 0x276830): the host's pass over the frame
 * (NOP marker 0xAE: threshold, TFACTOR, the target's divisor, 8 bits each) */
void d2s_fx_glow(float threshold, float tfactor, unsigned div)
{
    uint32_t th = (uint32_t)(threshold * 255.0f + 0.5f), tf = (uint32_t)(tfactor * 255.0f + 0.5f);
    if (th > 255u) th = 255u;
    if (tf > 255u) tf = 255u;
    if (div > 255u) div = 255u;
    d2s_set_rs(RS_MARKER, 0xAE000000u | (div << 16) | (tf << 8) | th);
}

/* FUN_00275E70(rect, x, y, z, h, w): the 640 x 480 screen rect, in 1/16
 * pixels with 20 px margins, of a w * 2 by h billboard at (x, y, z) (the
 * work matrix: identity, the point, yaw, -pitch); 1 unless all four
 * corners are behind the eye */
int d2s_fx_glow_screen_rect(int32_t rect16[4], float x, float y, float z, float h, float w)
{
    const float cx[4] = { -w, w, w, -w }, cy[4] = { h * 0.5f, h * 0.5f, -h * 0.5f, -h * 0.5f };
    D2SMat saved = d2s_w;
    float mnx = 0.0f, mxx = 0.0f, mny = 0.0f, mxy = 0.0f;
    int k, behind = 0;
    memset(&d2s_w, 0, sizeof d2s_w);
    d2s_w.m[0] = d2s_w.m[5] = d2s_w.m[10] = d2s_w.m[15] = 1.0f;
    d2s_w_translate(x, y, z);
    d2s_w_rot_y(d2s_yaw);
    d2s_w_rot_x((uint32_t)-(int32_t)d2s_pitch);
    for (k = 0; k < 4; k++) {
        float p[4], v[4], c[4], iw;
        int i;
        for (i = 0; i < 4; i++) p[i] = cx[k] * d2s_w.m[i] + cy[k] * d2s_w.m[4 + i] + d2s_w.m[12 + i];
        for (i = 0; i < 4; i++) v[i] = p[0] * d2s_view[i] + p[1] * d2s_view[4 + i] + p[2] * d2s_view[8 + i] + p[3] * d2s_view[12 + i];
        for (i = 0; i < 4; i++) c[i] = v[0] * d2s_proj[i] + v[1] * d2s_proj[4 + i] + v[2] * d2s_proj[8 + i] + v[3] * d2s_proj[12 + i];
        if (c[2] <= 0.0f) behind++;
        iw = c[3] != 0.0f ? 1.0f / c[3] : 0.0f;
        c[0] = (iw * c[0] + 1.0f) * 640.0f * 0.5f;
        c[1] = (1.0f - iw * c[1]) * 480.0f * 0.5f;
        if (k == 0 || c[0] < mnx) mnx = c[0];
        if (k == 0 || c[0] > mxx) mxx = c[0];
        if (k == 0 || c[1] < mny) mny = c[1];
        if (k == 0 || c[1] > mxy) mxy = c[1];
    }
    d2s_w = saved;
    mnx = mnx > 640.0f ? 640.0f : mnx < 0.0f ? 0.0f : mnx;
    mxx = mxx > 640.0f ? 640.0f : mxx < 0.0f ? 0.0f : mxx;
    mny = mny > 480.0f ? 480.0f : mny < 0.0f ? 0.0f : mny;
    mxy = mxy > 480.0f ? 480.0f : mxy < 0.0f ? 0.0f : mxy;
    rect16[0] = (int32_t)((mnx - 20.0f) * 16.0f);
    rect16[1] = (int32_t)((mny - 20.0f) * 16.0f);
    rect16[2] = (int32_t)((mxx + 20.0f) * 16.0f);
    rect16[3] = (int32_t)((mxy + 20.0f) * 16.0f);
    return behind < 4;
}

/* ApplyStageGlow (0x276830) with 0x275D20's rect: the glow's bright pass
 * inside the rect, laid over its inner part (20 px in); markers 0xB4 /
 * 0xB5 (12-bit signed pixels), then 0xAE */
void d2s_fx_glow_rect(float threshold, float tfactor, unsigned div, const int32_t rect16[4])
{
    uint32_t v[4];
    int k;
    if (!rect16) { d2s_fx_glow(threshold, tfactor, div); return; }
    for (k = 0; k < 4; k++) {
        int32_t px = (int32_t)((float)rect16[k] * 0.0625f);
        if (px < -2048) px = -2048;
        if (px > 2047) px = 2047;
        v[k] = (uint32_t)px & 0xFFFu;
    }
    d2s_set_rs(RS_MARKER, 0xB4000000u | (v[1] << 12) | v[0]);
    d2s_set_rs(RS_MARKER, 0xB5000000u | (v[3] << 12) | v[2]);
    d2s_fx_glow(threshold, tfactor, div);
}

/* FUN_00281B00: the next frame's clear colour. DOA3 has the same: its main
 * loop clears with 0xA48CE0 (0xA6477) and zeroes it after (0xA6492) */
#define A_NEXT_CLEAR D2S_VA(0xA48CE0u)
void d2s_fx_screen_flash(uint32_t argb) { MEM32(A_NEXT_CLEAR) = argb; }
