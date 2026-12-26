/* DOA2 Ultimate's shimmer (heat haze / water refraction; DOA2.xbe
 * 0x27AD70-0x27C9C0, pixel shader 0x7AF5D8). See d2s_fx.h. Users: Aquarium
 * (the dome, 0x27BE10), Safari (0x27BE10), Cyclotron's gates (0x27C400);
 * DOA2U's cutscenes too. DOA3 has no such code.
 *
 * DOA2U, once a frame: 0x27B070 draws the frame buffer through the noise
 * (a vertical ripple of 0.015 of the frame, see d3d8_post_glow.c) into
 * the shimmer's target; then 0x27BE10 draws its items (objects) with stage
 * 0 that target through the projection (screen position), alpha TFACTOR,
 * SRCALPHA / INVSRCALPHA, z test, no z writes; or 0x27C400 lays it over
 * the whole screen.
 * Here the capture is the host's (NOP marker 0xB2): the guest cannot read
 * the frame. The target is a guest texture of ours whose host target the
 * host fills; the items are drawn by DOA3 through d2s_mirror.c's floor
 * path (DOA2U's floor shader 0x7AF4D0 / 0x7AF4E0 maps stage 0 to the
 * screen; alpha T0.a x TFACTOR), the same mapping as DOA2U's texture
 * transform. 0x27C400's quad is the host's overlay (marker 0xB3), with
 * its stage-1 mask (rollback.491).
 * 0x27BE10's items' stage-1 mask (+0x18, ALPHAKILL: alpha-0 texels draw
 * nothing) is carried since rollback.494 (d2s_mirror_floor_mask; the host
 * honours the stages' ALPHAKILL bit). The Aquarium's dome is a colour-stream
 * object (stride 0x18): d2s_mirror_object draws stream 2 for it, and the
 * mask shader has a 0x18 variant (s_vsh_t1[1]). Not carried: the items drawn as
 * DOA2U's built-in quad (object -1), a noise taken from a stage texture
 * (params[4] != -1). */
#define RECOMP_GENERATED_CODE
#include "recomp_types.h"
#include "gen/recomp_funcs.h"
#include <string.h>
#include <math.h>
#include "../doa2u_xbe.h"
#include "d2s_fx.h"

uint32_t xbox_HeapAllocHigh(uint32_t size, uint32_t alignment);
void d3d8_shimmer_set(unsigned id, uint32_t key, float su, float sv, float tu, float tv, float scale,
                      unsigned amp, unsigned nw, unsigned nh, unsigned w, unsigned h);   /* d3d8_post_glow.c */

#define X_FLOOR_DECL 0x7AF4D0u   /* DOA2U's floor shader (0x279B30): declaration */
#define X_FLOOR_PROG 0x7AF4E0u   /* and program */
#define RS_MARKER    0x40100u
#define T_LOG        9u          /* our target: 512 x 512 A8R8G8B8 (the host's is DOA2U's size times Reflection resolution) */

static uint32_t s_vsh, s_vsh_t1[2];   /* the floor shader; with the uv on oT1 (the items' masks): [0] stream 0 (0x20), [1] a colour stream (0x18) */
static unsigned s_next_id;

/* FUN_0027AE50 + FUN_0027AED0(params): params = DOA2.xbe's 8 dwords
 * {target texture or -1, w, h, format, noise texture or -1, noise w, h,
 * noise amplitude} */
int d2s_fx_shimmer_create(D2SFxShimmer *s, uint32_t xbe_params)
{
    int32_t p[8];
    uint32_t w = 1u << T_LOG;
    memset(s, 0, sizeof *s);
    s->du = 0.0f; s->dv = 0.004f;      /* 0x3B83126F */
    s->tu = 0.75f; s->tv = 0.75f;      /* 0x3F400000 */
    if (!doa2u_xbe_read(xbe_params, p, sizeof p)) return 0;
    s->tw = p[1]; s->th = p[2];   /* 360 x 480 (Aquarium), 360 x 240 (Cyclotron), 256 x 256 (Safari) */
    s->nw = p[5]; s->nh = p[6]; s->amp = p[4] == -1 ? p[7] : 0;
    s->m.hdr = xbox_HeapAllocHigh(0x40u, 16);
    s->m.g = xbox_HeapAllocHigh(0x100u, 16);
    if (!s->m.hdr || !s->m.g) { s->m.hdr = 0; return 0; }
    memset((void *)XBOX_PTR(s->m.g), 0, 0x100u);
    /* rollback.490: the texels in the slot's xpr tail, bound per load
     * (shimmer_bind), not kept in the low heap */
    s->m.w = s->m.h = w; s->m.lw = s->m.lh = T_LOG;
    s->m.off = D2S_SCRATCH_SHIMMER; s->m.need = w * w * 4u;
    s->id = (int)(s_next_id++ & 3u);
    if (!s_vsh) s_vsh = d2s_vsh_create(X_FLOOR_DECL, 16u, X_FLOOR_PROG);
    if (!s_vsh_t1[0]) s_vsh_t1[0] = d2s_vsh_create_t1(X_FLOOR_DECL, 16u, X_FLOOR_PROG, 0x20u);
    if (!s_vsh_t1[1]) s_vsh_t1[1] = d2s_vsh_create_t1(X_FLOOR_DECL, 16u, X_FLOOR_PROG, 0x18u);
    s->ok = 1;
    return 1;
}

void d2s_fx_shimmer_speed(D2SFxShimmer *s, float du, float dv) { s->du = du; s->dv = dv; }   /* FUN_0027AD70 */
void d2s_fx_shimmer_tile(D2SFxShimmer *s, float tu, float tv) { s->tu = tu; s->tv = tv; }    /* FUN_0027AD90 */

/* FUN_0027ADC0 */
void d2s_fx_shimmer_step(D2SFxShimmer *s, int frozen)
{
    float f = d2s_fx_time_step(), v;
    if (frozen) return;
    v = s->du * f + s->su;
    s->su = v > 1.0f ? v - 1.0f : v < 0.0f ? v + 1.0f : v;
    v = s->dv * f + s->sv;
    s->sv = v > 1.0f ? v - 1.0f : v < 0.0f ? v + 1.0f : v;
}

/* rollback.490: the target in the slot being drawn; 0 none (no shimmer) */
static int shimmer_bind(D2SFxShimmer *s)
{
    uint32_t bits = d2s_slot_scratch(s->m.off, s->m.need);
    s->m.bound = 0;
    if (!bits) return 0;
    if (bits != s->m.bits) {
        s->m.bits = bits;
        d2s_make_texture(s->m.hdr, bits, 0x06, s->m.lw, s->m.lh);
        s->key = bits & 0x07FFFFFFu;
    }
    s->m.bound = 1;
    return 1;
}
/* FUN_0027B070: the frame into the target */
static void capture(const D2SFxShimmer *s)
{
    d3d8_shimmer_set((unsigned)s->id, s->key, s->su, s->sv, s->tu, s->tv, 0.015f,
                     (unsigned)s->amp, (unsigned)s->nw, (unsigned)s->nh, (unsigned)s->tw, (unsigned)s->th);
    d2s_set_rs(RS_MARKER, 0xB2000000u | (uint32_t)s->id);
}

static uint32_t ftol_alpha(float a) { return (uint32_t)(int64_t)(a * 255.0f) & 0xFFu; }

/* the items' 0x40-byte records from DOA2.xbe */
int d2s_fx_shimmer_items_load(D2SFxShimmerItem *it, uint32_t xbe_items, int n)
{
    return doa2u_xbe_read(xbe_items, it, sizeof *it * (size_t)n) ? n : 0;
}

static int nz(uint32_t bits) { return (bits & 0x7FFFFFFFu) != 0; }   /* DOA2U's float != 0 */

/* FUN_0027BE10(items, n) */
void d2s_fx_shimmer_draw(D2SFxShimmer *s, const D2SFxShimmerItem *it, int n)
{
    D2SMat saved = d2s_w, world;
    int i;
    if (!s->ok || !s_vsh || !shimmer_bind(s)) return;
    capture(s);
    memcpy(s->m.view, d2s_view, sizeof s->m.view);
    memcpy(s->m.saved_view, d2s_view, sizeof s->m.saved_view);
    for (i = 0; i < n; i++) {
        const D2SFxShimmerItem *q = &it[i];
        float a = q->alpha;
        uint32_t obj;
        if (!q->on || q->obj == -1) continue;
        if (nz(q->near_fade)) {
            float dx = q->pos[0] - d2s_eye[0], dy = q->pos[1] - d2s_eye[1], dz = q->pos[2] - d2s_eye[2];
            float d = sqrtf(dx * dx + dy * dy + dz * dz);
            if (d < 4.0f) {
                d = (d - 2.0f) * 0.5f;
                if (d < 0.0f) d = 0.0f;
                if (d < a) a = d;
            }
        }
        obj = d2s_obj_at((uint32_t)q->obj);
        if (!obj) continue;
        d2s_w = d2s_world;
        d2s_w_translate(q->pos[0], q->pos[1], q->pos[2]);
        if (nz(q->billboard)) { d2s_w_rot_y(d2s_yaw); d2s_w_rot_x((uint32_t)-(int32_t)d2s_pitch); }
        d2s_w_rot_z((uint32_t)(int32_t)(q->rot[2] * 182.04445f) & 0xFFFFu);
        d2s_w_rot_y((uint32_t)(int32_t)(q->rot[1] * 182.04445f) & 0xFFFFu);
        d2s_w_rot_x((uint32_t)(int32_t)(q->rot[0] * 182.04445f) & 0xFFFFu);
        d2s_w_scale3(q->scale[0], q->scale[1], q->scale[2]);
        world = d2s_w;
        {   /* rollback.494: the item's mask (+0x18) on stage 1, ALPHAKILL */
            uint32_t t1 = s_vsh_t1[d2s_obj_stride(obj) == 0x18u];
            uint32_t mask = (q->tex >= 0 && t1) ? d2s_tex_at((uint32_t)q->tex) : 0u;
            d2s_mirror_floor_begin(&s->m, mask ? t1 : s_vsh, &world, (float)ftol_alpha(a) / 255.0f);
            d2s_mirror_floor_mask(mask);
        }
        d2s_mirror_object(obj, &world);
        d2s_mirror_floor_end();
    }
    d2s_w = saved;
}

/* FUN_0027C400(item): the target over the screen at the item's alpha */
/* rollback.491: with 0x27C400's stage-1 mask, the stage texture q->tex
 * (DOA2U's 0xEAAD20[slot * 400 + item +0x18]): bound on stage 1 for the
 * marker, the host reading it from there (d3d8_shimmer_overlay), then
 * unbound. Cyclotron's texture 100 keeps the haze to the gate's glow. */
static void set_texture(uint32_t stage, uint32_t tex) { PUSH32(esp, tex); PUSH32(esp, stage); PUSH32(esp, 0); sub_001DD670(); }
void d2s_fx_shimmer_screen(D2SFxShimmer *s, const D2SFxShimmerItem *q)
{
    uint32_t mask;
    if (!s->ok || !q->on || !shimmer_bind(s)) return;
    capture(s);
    mask = q->tex >= 0 ? d2s_tex_at((uint32_t)q->tex) : 0u;
    if (mask) set_texture(1, mask);
    d2s_set_rs(RS_MARKER, 0xB3000000u | (ftol_alpha(q->alpha) << 8) | (uint32_t)s->id);
    if (mask) set_texture(1, 0);
}
