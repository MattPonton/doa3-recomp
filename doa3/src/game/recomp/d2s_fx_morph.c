/* DOA2 Ultimate's morph blocks (DOA2.xbe PrepareMorphBlockRuntime 0x5DAA0,
 * ApplyMorphBlock 0x5DB80 and its kernels 0x654730-0x654754: 0x5DE00 /
 * 0x5DEB0 copy, 0x5DF90 / 0x5E0B0 lerp, 0x5E210 / 0x5E4F0 three keys,
 * ApplyMorphFromCurrent 0x5E800 / 0x5EA00, 0x5EC00 / 0x5EEE0 two keys from
 * the current; the second of each pair negates x, the mirror). See
 * d2s_fx.h. Users: Aquarium, Crimson lower, Demon's Church, Prairie, Aerial
 * Gardens. DOA3 has no morph runtime of its own (its faces are bones).
 *
 * A block (the stage's apv data): +6 the stream (low 4 bits), +8 the
 * position count, +0xC the normal count, +0x10 the keys {positions,
 * normals} (8 bytes each), +0x14 / +0x18 the destinations: offsets into
 * the stream's vertex data, made pointers in place (as DOA2U does: a value
 * below the data's address gets it added). The keys hold float3 arrays.
 * The vertex data is DOA3's converted object's (the converter keeps DOA2U's
 * vertex buffers byte for byte; DOA2U stream k is DOA3 stream {0, 2, -, -}).
 * Pointers in the block below `rel` are offsets from `rel` (0: none). */
#define RECOMP_GENERATED_CODE
#include "recomp_types.h"
#include <string.h>
#include "d2s_fx.h"

static uint32_t P(const D2SFxMorph *m, uint32_t v) { return (m->rel && v < m->rel) ? v + m->rel : v; }

/* FUN_0005DAA0 */
void d2s_fx_morph_prepare(D2SFxMorph *m, uint32_t block, uint32_t obj, int mirror, uint32_t rel)
{
    uint32_t vb = 0, data, list, i, n;
    memset(m, 0, sizeof *m);
    m->rel = rel;
    m->block = block;
    if (block) {
        uint32_t k0 = P(m, MEM32(block + 0x10u));
        m->w_a = 1.0f;
        m->key_a = m->key_b = m->key_0 = k0;
        m->w_b = 0.0f; m->w_0 = 0.0f;
        m->stream = (uint8_t)(MEM8(block + 6u) & 0xFu);
    }
    m->model = obj;
    m->mirror = (uint8_t)(mirror != 0);
    if (!obj || !block) return;
    if (!d2s_fx_stream_vb(obj, m->stream, &vb) || !vb) { m->model = 0; m->block = 0; m->dirty = 0; return; }
    m->dirty = 1;
    data = MEM32(vb + 4u) & 0x03FFFFFFu;
    if (!data) { m->model = 0; m->block = 0; m->dirty = 0; return; }
    for (i = 0; i < 2; i++) {
        list = P(m, MEM32(block + 0x14u + i * 4u));
        n = MEM32(block + 8u + i * 4u);
        if (!list || (int32_t)n <= 0 || n > 0x10000u) continue;
        for (; n; n--, list += 4u) if (MEM32(list) < data) MEM32(list) = MEM32(list) + data;
    }
}

/* the kernels: dest[i] (a float3 through the list) from the keys' float3 arrays */
static void k_copy(int n, uint32_t dst, uint32_t a, int mir)
{
    for (; n > 0; n--, dst += 4u, a += 12u) {
        uint32_t d = MEM32(dst);
        MEMF(d) = mir ? 0.0f - MEMF(a) : MEMF(a);
        MEMF(d + 4u) = MEMF(a + 4u);
        MEMF(d + 8u) = MEMF(a + 8u);
    }
}
static void k_lerp(int n, uint32_t dst, uint32_t a, float wa, uint32_t b, float wb, int mir)
{
    for (; n > 0; n--, dst += 4u, a += 12u, b += 12u) {
        uint32_t d = MEM32(dst);
        float x = MEMF(a) * wa + MEMF(b) * wb;
        MEMF(d) = mir ? 0.0f - x : x;
        MEMF(d + 4u) = MEMF(a + 4u) * wa + MEMF(b + 4u) * wb;
        MEMF(d + 8u) = MEMF(a + 8u) * wa + MEMF(b + 8u) * wb;
    }
}
static void k_three(int n, uint32_t dst, uint32_t a, float wa, uint32_t b, float wb, uint32_t c, float wc, int mir)
{
    for (; n > 0; n--, dst += 4u, a += 12u, b += 12u, c += 12u) {
        uint32_t d = MEM32(dst);
        float x = MEMF(a) * wa + MEMF(b) * wb + MEMF(c) * wc;
        MEMF(d) = mir ? 0.0f - x : x;
        MEMF(d + 4u) = MEMF(a + 4u) * wa + MEMF(b + 4u) * wb + MEMF(c + 4u) * wc;
        MEMF(d + 8u) = MEMF(a + 8u) * wa + MEMF(b + 8u) * wb + MEMF(c + 8u) * wc;
    }
}
/* ApplyMorphFromCurrent: dest = dest (1 - w) + key w */
static void k_from(int n, uint32_t dst, uint32_t b, float w, int mir)
{
    float r = 1.0f - w;
    for (; n > 0; n--, dst += 4u, b += 12u) {
        uint32_t d = MEM32(dst);
        float bx = mir ? 0.0f - MEMF(b) : MEMF(b);
        MEMF(d) = MEMF(d) * r + bx * w;
        MEMF(d + 4u) = MEMF(b + 4u) * w + MEMF(d + 4u) * r;
        MEMF(d + 8u) = MEMF(b + 8u) * w + MEMF(d + 8u) * r;
    }
}
/* 0x5EC00: dest = b wb + c wc + dest (1 - wb - wc) */
static void k_from2(int n, uint32_t dst, uint32_t b, float wb, uint32_t c, float wc, int mir)
{
    float r = 1.0f - (wb + wc);
    for (; n > 0; n--, dst += 4u, b += 12u, c += 12u) {
        uint32_t d = MEM32(dst);
        float bx = mir ? 0.0f - MEMF(b) : MEMF(b), cx = mir ? 0.0f - MEMF(c) : MEMF(c);
        MEMF(d) = bx * wb + cx * wc + r * MEMF(d);
        MEMF(d + 4u) = MEMF(b + 4u) * wb + MEMF(c + 4u) * wc + MEMF(d + 4u) * r;
        MEMF(d + 8u) = MEMF(b + 8u) * wb + MEMF(c + 8u) * wc + MEMF(d + 8u) * r;
    }
}

/* FUN_0005DB80: when dirty, the morph into the vertex buffer */
void d2s_fx_morph_apply(D2SFxMorph *m)
{
    uint32_t blk = m->block, a = m->key_a, b = m->key_b, c = m->key_0;
    int mir = m->mirror, i, mode;
    if (!m->dirty) return;
    m->dirty = 0;
    if (!m->model || !blk) return;
    if (!a) {
        if (!b) return;
        mode = m->w_0 == 0.0f ? 3 : 4;
    } else if (a == b) mode = m->w_0 == 0.0f ? 0 : 2;
    else mode = m->w_0 == 0.0f ? 1 : 2;
    for (i = 0; i < 2; i++) {   /* positions (key +0), normals (key +4) */
        int n = (int)MEM32(blk + 8u + (uint32_t)i * 4u);
        uint32_t dst = P(m, MEM32(blk + 0x14u + (uint32_t)i * 4u)), o = (uint32_t)i * 4u;
        uint32_t sa = a ? P(m, MEM32(a + o)) : 0u, sb = b ? P(m, MEM32(b + o)) : 0u, sc = c ? P(m, MEM32(c + o)) : 0u;
        if (n <= 0 || n > 0x10000 || !dst) continue;
        switch (mode) {
        case 0: if (sa) k_copy(n, dst, sa, mir); break;
        case 1: if (sa && sb) k_lerp(n, dst, sa, m->w_a, sb, m->w_b, mir); break;
        case 2: if (sa && sb && sc) k_three(n, dst, sa, m->w_a, sb, m->w_b, sc, m->w_0, mir); break;
        case 3: if (sb) k_from(n, dst, sb, m->w_b, mir); break;
        default: if (sb && sc) k_from2(n, dst, sb, m->w_b, sc, m->w_0, mir); break;
        }
    }
}

/* the block's key k (its +0x10 list, 8 bytes a key) */
uint32_t d2s_fx_morph_key(const D2SFxMorph *m, int k)
{
    return m->block ? P(m, MEM32(m->block + 0x10u)) + (uint32_t)k * 8u : 0;
}
