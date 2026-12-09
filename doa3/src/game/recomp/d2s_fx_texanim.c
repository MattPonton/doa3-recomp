/* DOA2 Ultimate's object helpers (DOA2.xbe 0x2862C0-0x286700) on DOA3's
 * converted objects: texture swaps, texture coordinate sources, stream
 * access, UV scrolls and the render flags. See d2s_fx.h. Users: Aquarium,
 * Biolab, Island, Ray House, Safari; Yozakura's river (0x286620). */
#define RECOMP_GENERATED_CODE
#include "recomp_types.h"
#include <string.h>
#include "../doa2u_xbe.h"
#include "d2s_fx.h"

#define X_UV_LAYOUT 0x7AFF68u   /* 4 x {i32 a, b, c}: uv at a + b floats, stride a + b + c */

/* DOA2U stream k -> DOA3 stream (doa2u_stage_convert_xpr's map) */
static const int k_stream_map[4] = { 0, 2, -1, -1 };

/* DOA3's materials (FUN_00087310): from obj + 0x60 until a zero word,
 * {0x80000000, size in dwords, alpha, cull, sphere, mode, D3DMATERIAL8,
 * stage count (+0x68), stages (+0x6C, 16 bytes each), ...} */
#define MAT_FIRST(o) ((o) + 0x60u)
#define MAT_NEXT(m)  ((m) + MEM32((m) + 4u) * 4u)

/* FUN_00286330 */
void d2s_fx_set_texture(uint32_t obj, uint32_t mask, uint32_t tex)
{
    uint32_t m, t, n;
    if (!obj) return;
    for (m = MAT_FIRST(obj); MEM32(m) != 0 && MEM32(m + 4u); m = MAT_NEXT(m)) {
        n = MEM32(m + 0x68u);
        for (t = 0; t < n && t < 4u; t++)
            if (mask & (1u << t)) MEM32(m + 0x6Cu + t * 16u) = tex;
    }
}

/* FUN_00286590: the stage record's byte +0xF */
void d2s_fx_set_texcoord(uint32_t obj, uint32_t mask, uint8_t v)
{
    uint32_t m, t, n;
    if (!obj) return;
    for (m = MAT_FIRST(obj); MEM32(m) != 0 && MEM32(m + 4u); m = MAT_NEXT(m)) {
        n = MEM32(m + 0x68u);
        for (t = 0; t < n && t < 4u; t++)
            if (mask & (1u << t)) MEM8(m + 0x6Cu + t * 16u + 0xFu) = v;
    }
}

/* FUN_00286380 / FUN_002863B0: DOAU {nv, vb, ni, ib} at +0x20 + 16k is
 * DOA3's at +0x10 + 16 map[k] */
uint32_t d2s_fx_stream_vb(uint32_t obj, unsigned k, uint32_t *vb)
{
    uint32_t s;
    if (!obj || k > 3 || k_stream_map[k] < 0) return 0;
    s = obj + 0x10u + 16u * (uint32_t)k_stream_map[k];
    if (!MEM32(s)) return 0;
    if (vb) *vb = MEM32(s + 4u);
    return MEM32(s);
}
uint32_t d2s_fx_stream_ib(uint32_t obj, unsigned k, uint32_t *ib)
{
    uint32_t s;
    if (!obj || k > 3 || k_stream_map[k] < 0) return 0;
    s = obj + 0x10u + 16u * (uint32_t)k_stream_map[k];
    if (!MEM32(s + 8u)) return 0;
    if (ib) *ib = MEM32(s + 12u);
    return MEM32(s + 8u);
}

/* FUN_00286620: D3DVertexBuffer_Lock2 is the buffer's data (its header's
 * +4, physical) */
void d2s_fx_uv_scroll(uint32_t obj, float du, float dv)
{
    int32_t lay[4][3];
    unsigned k;
    uint32_t i;
    if (!obj || !doa2u_xbe_read(X_UV_LAYOUT, lay, sizeof lay)) return;
    for (k = 0; k < 4; k++) {
        uint32_t vb = 0, nv = d2s_fx_stream_vb(obj, k, &vb), data, at, stride;
        if (!nv || !vb || nv > 0x10000u) continue;
        data = MEM32(vb + 4u) & 0x03FFFFFFu;
        if (!data) continue;
        at = (uint32_t)(lay[k][0] + lay[k][1]) * 4u;
        stride = (uint32_t)(lay[k][0] + lay[k][1] + lay[k][2]) * 4u;
        if (!stride || stride > 0x100u) continue;
        for (i = 0; i < nv; i++) {
            uint32_t v = data + i * stride + at;
            MEMF(v) = MEMF(v) + du;
            MEMF(v + 4u) = MEMF(v + 4u) + dv;
        }
    }
}

/* SetXPRObjectRenderFlags 0x2864D0: DOA2U sets the material id's low byte
 * (alpha 1: 3, else 1: blended) and CullType bit 3 (depth writes off; mode
 * 1 sets it, 2 clears it, 0 leaves it). DOA3's material word +8 holds both
 * (0x17DF00): its low half blends when not 0, its high half turns depth
 * writes off when 2 (the converter carries the file's CullType bit 3 there). */
void d2s_fx_render_flags(uint32_t obj, int mode, int alpha)
{
    uint32_t m;
    if (!obj) return;
    for (m = MAT_FIRST(obj); MEM32(m) != 0 && MEM32(m + 4u); m = MAT_NEXT(m)) {
        uint32_t w = MEM32(m + 8u), lo = alpha == 1 ? 3u : 1u, hi = w >> 16;
        if (mode == 1) hi = 2u;
        else if (mode == 2) hi = 0u;
        MEM32(m + 8u) = (hi << 16) | lo;
    }
}
