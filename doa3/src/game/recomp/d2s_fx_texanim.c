/* DOA2 Ultimate's object helpers (DOA2.xbe 0x2862C0-0x286700) on DOA3's
 * converted objects: texture swaps, texture coordinate sources, stream
 * access, UV scrolls, texture types and the render flags. See d2s_fx.h.
 * Users: Aquarium, Biolab, Danger Zone, Island, Ray House, Safari, Yozakura
 * (its river 0x286620, its cherry trees' texture types). */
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

/* FUN_00286540: the texture type (the stage record's word 2: DOA2U's
 * SetupDrawObjectTextures 0x286D30 looks it up in 0x7AFFC8, DOA3's 0x17E410
 * switches on it) of the stages in mask. DOA2U's callers: Yozakura's cherry
 * trees (0x1E43B0: stage 1 to 16), Danger Zone's lamps (0x17E7xx: stage 0
 * to 9), Burning Opera's particles (0x1F1D20 / 0x1F2CA0: stage 0 to 20),
 * Island's palm shadows (0x167600: stage 0 to 1), Dragon Hill's upper area
 * and the cutscenes. Types past 11 need d2s_tex_type_2u (DOA3 has 0-11). */
void d2s_fx_set_tex_type(uint32_t obj, uint32_t mask, uint32_t type)
{
    uint32_t m, t, n;
    if (!obj) return;
    for (m = MAT_FIRST(obj); MEM32(m) != 0 && MEM32(m + 4u); m = MAT_NEXT(m)) {
        n = MEM32(m + 0x68u);
        for (t = 0; t < n && t < 4u; t++)
            if (mask & (1u << t)) MEM32(m + 0x6Cu + t * 16u + 8u) = type;
    }
}

/* DOA3's 0x17E410 (ESI the stage, EDI its record) sets a stage's ops from
 * the record's type for 0-11 alone: any other leaves the stage as the last
 * material set it, and its type cache (0xA494B8) as it was. DOA2U's table
 * goes to 21 (0x7AFFC8 {colour row, alpha row}, rows 0x7B0078 {op, arg1,
 * arg2}, Xbox D3DTOP numbering, as DOA3's); its 0-11 are DOA3's 0-11. On an
 * imported stage, after 0x17E410: a type past 11 takes DOA2U's rows into
 * DOA3's texture stage state (0x1EADA0 + stage * 0x80: colour op, arg0,
 * arg1, arg2, alpha op, arg0, arg1, arg2; 0x1EAD68 |= 0x800 marks them,
 * as 0x17E410 does). DOA2U's own rule for MULTIPLYADD (0x17): arg0 CURRENT.
 * Its TFACTOR rule (an alpha row's arg1 TFACTOR: the alpha multiplier) has
 * no row past 11. 2026-12-20: Yozakura's cherry trees, type 16
 * (BLENDTEXTUREALPHAPM) on stage 1, were drawn under the stage's previous
 * ops, darker and more transparent than DOA2U's. */
#define X_TEX_TYPES 0x7AFFC8u
#define X_TEX_ROWS  0x7B0078u
#define A_TSS       D2S_VA(0x1EADA0u)
#define A_TSS_DIRTY D2S_VA(0x1EAD68u)
#define A_TYPE_SET  D2S_VA(0xA494B8u)
void d2s_tex_type_2u(uint32_t stage, uint32_t rec)
{
    uint32_t t = MEM32(rec + 8u), row[2], c[3], a[3], s;
    if (t < 12u || t > 21u || stage > 3u || d2s_current() < 0) return;
    if (MEM32(A_TYPE_SET + stage * 4u) == t) return;
    if (!doa2u_xbe_read(X_TEX_TYPES + t * 8u, row, sizeof row) || row[0] > 31u || row[1] > 31u ||
        !doa2u_xbe_read(X_TEX_ROWS + row[0] * 12u, c, sizeof c) ||
        !doa2u_xbe_read(X_TEX_ROWS + row[1] * 12u, a, sizeof a)) return;
    s = A_TSS + stage * 0x80u;
    MEM32(s) = c[0]; MEM32(s + 8u) = c[1]; MEM32(s + 0xCu) = c[2];
    if (c[0] == 0x17u) MEM32(s + 4u) = 1u;
    MEM32(s + 0x10u) = a[0]; MEM32(s + 0x18u) = a[1]; MEM32(s + 0x1Cu) = a[2];
    MEM32(A_TSS_DIRTY) |= 0x800u;
    MEM32(A_TYPE_SET + stage * 4u) = t;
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

/* SetXPRObjectRenderFlags 0x2862C0 / 0x2864D0: DOA2U sets the material id's
 * low byte (alpha 1: 3, else 1: blended) and CullType bit 3 (depth writes
 * off; mode 1 sets it, 2 clears it, 0 leaves it). DOA3's material word +8
 * holds both (0x17DF00): its low half blends when not 0, its high half turns
 * depth writes off when 2 (the converter carries the file's CullType bit 3
 * there). The low byte routes the material too: DOA2U's 3 is its
 * depth-sorted list 3 (DrawOpaqueObject 0x288AA0, DrawObjectIfVisible
 * 0x287B20; FlushRenderQueue sorts it and draws it after slot 1), DOA3's
 * is 2 (0x17D900 and 0x17DD20 put it in the sorted list 0x180B80, run
 * after hook 1). DOA3's 3 is not sorted (0x17D900: the stage list, 0x17DD20:
 * the last list), so alpha 1 writes 2 (2026-12-20: Koku An's window shafts,
 * which DOA2U's Init sets (1, 1), covered each other in the last list). */
void d2s_fx_render_flags(uint32_t obj, int mode, int alpha)
{
    uint32_t m;
    if (!obj) return;
    for (m = MAT_FIRST(obj); MEM32(m) != 0 && MEM32(m + 4u); m = MAT_NEXT(m)) {
        uint32_t w = MEM32(m + 8u), lo = alpha == 1 ? 2u : 1u, hi = w >> 16;
        if (mode == 1) hi = 2u;
        else if (mode == 2) hi = 0u;
        MEM32(m + 8u) = (hi << 16) | lo;
    }
}
