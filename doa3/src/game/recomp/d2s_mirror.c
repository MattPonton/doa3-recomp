/* rollback.480: DOA2 Ultimate's stage mirrors, host side, for the imported
 * stages' reflections (Koku An's walkway floor, Yozakura's river).
 *
 * The rule (docs/STAGE_IMPORT_GUIDE.md 0.1, 14): a 2U stage's reflection is
 * drawn by DOA2U's own method, not DOA3's. DOA3's water pass (0xE31E0)
 * mirrors the world under the real camera (view * T(0, h) * S(1, -1, 1) *
 * T(0, -h)): the view turns left-handed, the winding flips, and on this
 * host the lit scene and the fighters drawn under it came out black.
 * DOA2U instead moves the camera: LookAt from the eye mirrored about the
 * plane y = h to the mirrored target, the roll negated (ComputeStageMirror
 * Camera 0x279D60, the river's 0x278720), so the view stays a rotation and
 * the scene is drawn as in the frame. The surface then takes the target
 * through that camera's projection.
 *
 * The mirrored LookAt is M(h) * V * diag(1, -1, 1) of the frame's view V
 * (row vectors, M(h) the reflection about y = h): it has the mirrored
 * eye, forward and right, and an up whose y is the frame's (for a camera
 * without roll exactly DOA2U's LookAt with up +y; with roll DOA2U's
 * negated roll). Written that way it keeps DOA3's own view conventions.
 *
 * DOA2U's calls and what they are here:
 *   0x279D60 ComputeStageMirrorCamera   d2s_mirror_begin (the view)
 *   0x27A430 SetStageMirrorTarget       d2s_mirror_begin (target, clear, states)
 *   0x5B9C0(i, 0x900) x2                d2s_mirror_fighters (DOA3's 0x181400 /
 *                                       0x4AD60 / 0x180B80, as its water pass)
 *   0x27A690 RestoreStageMirrorTarget   d2s_mirror_end
 *   0x27A760 ApplyStageMirrorDrawStates d2s_mirror_floor_begin
 *   DrawEffectObject (0x287C20)         d2s_mirror_object (DOA3's 0x17F0C0)
 *   0x27AA70 ResetStageMirrorDrawStates d2s_mirror_floor_end
 *   0x278720's water draw               d2s_mirror_water
 * DOA2U's D3D state caches sit 0x16A2F0 above DOA3's (TSS, simple render
 * states, the dirty word: checked entry by entry), so its writes port as
 * D3S(); the deferred render states differ (another XDK): FOGENABLE,
 * LIGHTING and SPECULARENABLE are DOA3's 0x1EB0B8 / 0x1EB0E0 / 0x1EB0E4, as
 * DOA3's water pass writes them.
 *
 * Targets: the host sizes a guest target 512 or more wide to the back
 * buffer and scales smaller ones by ReflectionResolution; a mirror's target
 * is registered (nv2a_scaled_target) so the setting applies whatever its
 * size (DOA2U's floor target is 512 x 256). */
#define RECOMP_GENERATED_CODE
#include "recomp_types.h"
#include "gen/recomp_funcs.h"
#include "xbe_layout.h"
#include <stdio.h>
#include <string.h>
#include <math.h>
#include "../doa2u_xbe.h"
#include "d2s.h"

uint32_t xbox_HeapAllocHigh(uint32_t size, uint32_t alignment);
uint32_t xbox_HeapAlloc(uint32_t size, uint32_t alignment);
void nv2a_scaled_target(uint32_t coff);

#define A_VIEW        0x598B30u
#define A_PROJ        0x5A2680u
#define A_LIGHT_DESCS 0x9B3048u   /* g_abActiveLightDescs, 4 x 0x58 */
#define D3S(a2u)      ((uint32_t)(a2u) - 0x16A2F0u)   /* DOA2U's D3D state cache address in DOA3 */
#define A_DIRTY       D3S(0x355058u)                   /* 0x1EAD68 */
#define TSS(st, i)    (0x1EAD70u + (uint32_t)(st) * 0x80u + (uint32_t)(i) * 4u)
#define TSS_ADDRU 0
#define TSS_ADDRV 1
#define TSS_MAG   3
#define TSS_MIN   4
#define TSS_AKILL 11
#define TSS_COP   12
#define TSS_CA1   14
#define TSS_CA2   15
#define TSS_AOP   16
#define TSS_AA1   18
#define TSS_AA2   19
#define RS_FOG        0x1EB0B8u   /* deferred FOGENABLE */
#define RS_LIGHTING   0x1EB0E0u
#define RS_SPECULAR   0x1EB0E4u
#define RS_TFACTOR    0x1EB174u
#define RS_ZENABLE    0x1EB160u
#define RS_STENCIL_ON 0x1EB164u
#define RS_STENCIL_FAIL 0x1EB168u
#define RS_CULL       0x1EB170u
#define RS_POLY_FILL  0x1EB0B4u   /* 0x40338 (DOA2U 0x3553A4) */
#define RS_POLY_BIAS  0x1EB0A8u   /* 0x40388 */
#define RS_POLY_SCALE 0x1EB0A4u   /* 0x40384 */
/* the guest scratch: +0 surface out, +4 / +8 the saved target / depth,
 * +0x10 a vertex constant (4 floats), +0x40 a matrix (16 floats), +0x80 a
 * zero material (0x44) */
#define G_SURF   0x00u
#define G_RT     0x04u
#define G_DS     0x08u
#define G_VEC    0x10u
#define G_MAT    0x40u
#define G_MATL   0x80u
#define G_SIZE   0x100u

static void mm(const float *a, const float *b, float *o)
{
    float t[16];
    int r, c, k;
    for (r = 0; r < 4; r++) for (c = 0; c < 4; c++) {
        float s = 0.0f;
        for (k = 0; k < 4; k++) s += a[r * 4 + k] * b[k * 4 + c];
        t[r * 4 + c] = s;
    }
    memcpy(o, t, sizeof t);
}
static void vs_matrix(const D2SMirror *m, uint32_t reg, const float *a)   /* SetVertexShaderConstant(reg, a^T, 4) */
{
    int r, c;
    for (r = 0; r < 4; r++) for (c = 0; c < 4; c++) MEMF(m->g + G_MAT + (uint32_t)(c * 16 + r * 4)) = a[r * 4 + c];
    PUSH32(esp, 4u); PUSH32(esp, m->g + G_MAT); PUSH32(esp, reg);
    PUSH32(esp, 0); sub_001E0470();
}
static void vs_vec(const D2SMirror *m, uint32_t reg, float x, float y, float z, float w)
{
    MEMF(m->g + G_VEC) = x; MEMF(m->g + G_VEC + 4) = y; MEMF(m->g + G_VEC + 8) = z; MEMF(m->g + G_VEC + 12) = w;
    PUSH32(esp, 1u); PUSH32(esp, m->g + G_VEC); PUSH32(esp, reg);
    PUSH32(esp, 0); sub_001E0470();
}
static void rs(uint32_t state, uint32_t cache, uint32_t v) { d2s_set_rs(state, v); if (cache) MEM32(cache) = v; }
static void set_texture(uint32_t stage, uint32_t tex) { PUSH32(esp, tex); PUSH32(esp, stage); PUSH32(esp, 0); sub_001DD670(); }
static void set_view(const float *v)
{
    memcpy((void *)XBOX_PTR(A_VIEW), v, 64);
    PUSH32(esp, A_VIEW); PUSH32(esp, 0); PUSH32(esp, 0); sub_001DC3F0();   /* SetTransform(VIEW) */
}

int d2s_mirror_create(D2SMirror *m, unsigned lw, unsigned lh)
{
    /* rollback.490: the header and scratch only (high heap, CPU-read); the
     * texels and depth are bound per load in the slot's xpr tail (mirror_bind),
     * not kept in the low heap */
    memset(m, 0, sizeof *m);
    m->hdr = xbox_HeapAllocHigh(0x40u, 16);
    m->g = xbox_HeapAllocHigh(G_SIZE, 16);
    if (!m->hdr || !m->g) {
        m->hdr = 0;
        return 0;
    }
    memset((void *)XBOX_PTR(m->g), 0, G_SIZE);
    m->w = 1u << lw; m->h = 1u << lh; m->lw = lw; m->lh = lh;
    m->off = D2S_SCRATCH_MIRROR; m->need = m->w * m->h * 8u;   /* colour, then depth */
    return 1;
}
/* the target's memory in the slot being drawn: 0 none (no reflection) */
static int mirror_bind(D2SMirror *m)
{
    uint32_t w = m->w, h = m->h, bits = d2s_slot_scratch(m->off, m->need);
    m->bound = 0;
    if (!m->hdr || !bits) return 0;
    if (bits != m->bits) {
        m->bits = bits;
        d2s_make_texture(m->hdr, bits, 0x06 /* A8R8G8B8 */, m->lw, m->lh);
        /* XGSetSurfaceHeader(w, h, LIN_D24S8, header, data, pitch), as 0xEFD10 */
        PUSH32(esp, w * 4u); PUSH32(esp, (bits + w * h * 4u) & 0x07FFFFFFu); PUSH32(esp, m->hdr + 0x20u);
        PUSH32(esp, 0x2Eu); PUSH32(esp, h); PUSH32(esp, w);
        PUSH32(esp, 0); sub_001F1193();
        nv2a_scaled_target(bits & 0x07FFFFFFu);
    }
    m->bound = 1;
    return 1;
}
/* the target is bound to the slot being drawn (a draw that samples it) */
static int mirror_live(const D2SMirror *m)
{
    return m->hdr && m->bound && m->bits && m->bits == d2s_slot_scratch(m->off, m->need);
}

uint32_t d2s_vsh_create(uint32_t decl_va, uint32_t decl_size, uint32_t prog_va)
{
    const uint8_t *decl = doa2u_xbe_at(decl_va, decl_size), *hdr = doa2u_xbe_at(prog_va, 4u);
    const void *prog;
    uint32_t n, g, size;
    if (!decl || !hdr || (hdr[0] | (uint32_t)hdr[1] << 8) != 0x2078u) return 0;
    n = (uint32_t)hdr[2] | (uint32_t)hdr[3] << 8;
    size = 4u + n * 16u;
    prog = doa2u_xbe_at(prog_va, size);
    if (!prog || n == 0 || n > 136) return 0;
    g = xbox_HeapAllocHigh(4u + decl_size + size, 16);
    if (!g) return 0;
    memcpy((void *)XBOX_PTR(g + 4u), decl, decl_size);
    memcpy((void *)XBOX_PTR(g + 4u + decl_size), prog, size);
    MEM32(g) = 0;
    /* CreateVertexShader(declaration, program, &handle, 0) */
    PUSH32(esp, 0); PUSH32(esp, g); PUSH32(esp, g + 4u + decl_size); PUSH32(esp, g + 4u);
    PUSH32(esp, 0); sub_001DFDF0();
    return MEM32(g);
}

/* rollback.494: the same shader with the vertex's uv (stream offset 0x18) as
 * v9 and passed to oT1 (MOV oT1.xy, v9 appended, the FINAL bit moved), for
 * a second stage on the object's own uv: the shimmer's mask (DOA2U draws
 * 0x27BE10's items fixed-function, stage 1 TexCoordIndex 0). The fields are
 * xemu's (vsh.c): word 1 MAC 1 (MOV) at bit 21, V at 9, A swizzle xyzw;
 * word 2 A mux V; word 3 output mask xy (0xC << 12), ORB 1 (an output),
 * address 10 (oT1), FINAL. Words 2 / 3's unused B / C fields as the
 * program's own first instruction. */
uint32_t d2s_vsh_create_t1(uint32_t decl_va, uint32_t decl_size, uint32_t prog_va, uint32_t stride)
{
    static const uint32_t mov_t1_v9[4] = { 0u, 0x0020121Bu, 0x0836186Cu, 0x2070C851u };
    const uint8_t *decl = doa2u_xbe_at(decl_va, decl_size), *hdr = doa2u_xbe_at(prog_va, 4u);
    const uint8_t *prog;
    uint32_t n, g, size, dsz, at, last;
    if (!decl || !hdr || (hdr[0] | (uint32_t)hdr[1] << 8) != 0x2078u || decl_size < 8u || (decl_size & 3u)) return 0;
    if (memcmp(decl + decl_size - 4u, "\xFF\xFF\xFF\xFF", 4) != 0) return 0;   /* D3DVSD_END last */
    n = (uint32_t)hdr[2] | (uint32_t)hdr[3] << 8;
    size = 4u + n * 16u;
    prog = (const uint8_t *)doa2u_xbe_at(prog_va, size);
    if (!prog || n == 0 || n >= 136) return 0;
    dsz = decl_size + 4u;
    g = xbox_HeapAllocHigh(4u + dsz + size + 16u, 16);
    if (!g) return 0;
    memcpy((void *)XBOX_PTR(g + 4u), decl, decl_size - 4u);
    if (stride == 0x18u) {   /* a colour stream (pos, D3DCOLOR, uv): v2 the colour, the uv at +16 */
        uint32_t k;
        for (k = g + 4u; k < g + decl_size; k += 4u) if (MEM32(k) == 0x40320002u) MEM32(k) = 0x40400002u;
    }
    MEM32(g + 4u + decl_size - 4u) = 0x40220009u;   /* D3DVSD_REG(9, FLOAT2) */
    MEM32(g + 4u + decl_size) = 0xFFFFFFFFu;
    at = g + 4u + dsz;
    memcpy((void *)XBOX_PTR(at), prog, size);
    MEM32(at) = 0x2078u | (n + 1u) << 16;
    last = at + 4u + (n - 1u) * 16u + 12u;
    MEM32(last) &= ~1u;                             /* the old last loses FINAL */
    memcpy((void *)XBOX_PTR(at + size), mov_t1_v9, 16);
    MEM32(g) = 0;
    PUSH32(esp, 0); PUSH32(esp, g); PUSH32(esp, at); PUSH32(esp, g + 4u);
    PUSH32(esp, 0); sub_001DFDF0();
    return MEM32(g);
}

/* 0x279D60 + 0x27A430 (+ 0x278720's opening): the frame's view and lights
 * kept, the mirrored eye's view on, our target cleared (0xF3: colour, z,
 * stencil) to `clear`. D2S_MIRROR_FLOOR: Koku An's (colour mask all, so
 * the scene writes the target's alpha; polygon offset fill on, scale 1,
 * bias 0); D2S_MIRROR_WATER: the river's (colour mask RGB after the clear:
 * the alpha stays the clear's). */
/* DOA3's queue state around a mirror pass (2026-12-10). The pass draws
 * scenery through DOA3's queues: DrawStageObject 0x17DD20 puts alpha word 2
 * in the frame's transparent queue 0xAD38FC under a header at 0xAD38F8.
 * Run after the frame's flush that cost nothing; run from extra effect 0
 * (DOA3's hook 0xC58A88, before the flush walks its sorted list) those
 * parts would be drawn again in the frame's view. So the frame's state is
 * kept and put back at the end: what the pass queued there is dropped, as
 * before, and the serial 0xAD38F0 moves on so the next object starts a
 * state entry of its own. */
static uint32_t s_q_saved[3];
static int s_q_held;
static void queues_hold(void)
{
    s_q_saved[0] = MEM32(0xAD38FCu); s_q_saved[1] = MEM32(0xAD38F8u); s_q_saved[2] = MEM32(0xB58A84u);
    s_q_held = 1;
}
static void queues_back(void)
{
    if (!s_q_held) return;
    s_q_held = 0;
    MEM32(0xAD38FCu) = s_q_saved[0]; MEM32(0xAD38F8u) = s_q_saved[1]; MEM32(0xB58A84u) = s_q_saved[2];
    MEM32(0xAD38F0u) += 1;
}
void d2s_mirror_begin(D2SMirror *m, float y, uint32_t clear, int kind)
{
    const float *v = (const float *)XBOX_PTR(A_VIEW);
    float t[16];
    int k;
    if (!mirror_bind(m)) return;
    queues_hold();
    m->y = y;
    memcpy(m->saved_view, v, 64);
    memcpy(m->saved_lights, (const void *)XBOX_PTR(A_LIGHT_DESCS), sizeof m->saved_lights);
    m->kind = kind;
    /* M(y) * V: rows 0 and 2 as they are, row 1 negated, row 3 + 2y row 1;
     * then * diag(1, -1, 1, 1): column 1 negated */
    memcpy(t, m->saved_view, 64);
    for (k = 0; k < 4; k++) { t[12 + k] += 2.0f * y * t[4 + k]; t[4 + k] = -t[4 + k]; }
    for (k = 0; k < 4; k++) t[k * 4 + 1] = -t[k * 4 + 1];
    memcpy(m->view, t, 64);

    MEM32(m->g + G_RT) = 0; MEM32(m->g + G_DS) = 0; MEM32(m->g + G_SURF) = 0;
    PUSH32(esp, 1); PUSH32(esp, 0); sub_001DEC40();                          /* ZEnable */
    PUSH32(esp, m->g + G_RT); PUSH32(esp, 0); sub_001DD1F0();               /* GetRenderTarget */
    PUSH32(esp, m->g + G_DS); PUSH32(esp, 0); sub_001DD210();               /* GetDepthStencilSurface */
    PUSH32(esp, m->g + G_SURF); PUSH32(esp, 0); PUSH32(esp, m->hdr);
    PUSH32(esp, 0); sub_001E0520();                                         /* GetSurfaceLevel(target, 0) */
    if (!MEM32(m->g + G_SURF)) return;
    PUSH32(esp, m->hdr + 0x20u); PUSH32(esp, MEM32(m->g + G_SURF));
    PUSH32(esp, 0); sub_001DC8E0();                                         /* SetRenderTarget(target, its depth) */
    PUSH32(esp, MEM32(m->g + G_SURF)); PUSH32(esp, 0); sub_001E08B0();      /* Release */
    m->on = 1;
    rs(0x40358, 0x1EB07Cu, 0x01010101u);                                    /* colour mask all */
    PUSH32(esp, kind == D2S_MIRROR_WATER ? 0xFFu : 0u); PUSH32(esp, 0x3F800000u); PUSH32(esp, clear);
    PUSH32(esp, 0xF3u); PUSH32(esp, 0); PUSH32(esp, 0);
    PUSH32(esp, 0); sub_001DF010();                                         /* Clear */
    if (kind == D2S_MIRROR_WATER) rs(0x40358, 0x1EB07Cu, 0x00010101u);
    set_view(m->view);
    PUSH32(esp, 0); PUSH32(esp, 0); sub_001DECE0();                          /* StencilEnable 0 */
    rs(0x4035C, 0x1EB070u, 1);                                              /* z writes */
    rs(0x40354, D3S(0x355344u), 0x203);                                    /* ZFUNC LESSEQUAL */
    if (kind == D2S_MIRROR_FLOOR) {
        m->saved_poly[0] = MEM32(RS_POLY_BIAS); m->saved_poly[1] = MEM32(RS_POLY_SCALE);
        rs(0x40338, RS_POLY_FILL, 1);
        rs(0x40388, RS_POLY_BIAS, 0);
        rs(0x40384, RS_POLY_SCALE, 0x3F800000u);
    }
}

/* DOA2U's 0x5B9C0(0 / 1, 0x900) under the fighters' lights: DOA3 draws both
 * through a render list of the caller's (0x181400, 0x4AD60, 0x180B80), as
 * its water pass does; 0x49BA0 applies the fighters' lights itself.
 * 0x181400 keeps the frame's queue (0xAD38FC -> 0xAD38F4, 0xAD38F8 ->
 * 0xA497A4, put back below) and points the transparent queue at 0xB58A88,
 * which is also the start of the frame's stage list (0x180490: 0xC58A90 =
 * 0xB58A88). From extra effect 0, before the flush walks the stage list,
 * that overwrote the list and hung its walk (Koku An, 2026-12-10). So the
 * pass's transparent commands go to a buffer of ours. */
#define MIRROR_TQ_SIZE 0x40000u
void d2s_mirror_fighters(D2SMirror *m, uint32_t list)
{
    static uint32_t s_tq;
    if (!m->on || !list) return;
    if (!s_tq && !(s_tq = xbox_HeapAllocHigh(MIRROR_TQ_SIZE, 16))) return;
    edx = list; PUSH32(esp, 0); sub_00181400();
    MEM32(0xAD38FCu) = s_tq;
    eax = 1;    PUSH32(esp, 0); sub_0004AD60();
    eax = list; PUSH32(esp, 0); sub_00180B80();
    MEM32(0xAD38FCu) = MEM32(0xAD38F4u);
    MEM32(0xAD38F8u) = MEM32(0xA497A4u);
    MEM32(0xB58A84u) = 0;
}

/* 0x27A690: the frame's target, view and lights back */
void d2s_mirror_end(D2SMirror *m)
{
    uint32_t i;
    queues_back();
    if (!m->hdr || !m->bound) return;
    if (MEM32(m->g + G_RT) || MEM32(m->g + G_DS)) {
        PUSH32(esp, MEM32(m->g + G_DS)); PUSH32(esp, MEM32(m->g + G_RT));
        PUSH32(esp, 0); sub_001DC8E0();
        if (MEM32(m->g + G_RT)) { PUSH32(esp, MEM32(m->g + G_RT)); PUSH32(esp, 0); sub_001E08B0(); }
        if (MEM32(m->g + G_DS)) { PUSH32(esp, MEM32(m->g + G_DS)); PUSH32(esp, 0); sub_001E08B0(); }
    }
    MEM32(m->g + G_RT) = 0; MEM32(m->g + G_DS) = 0;
    rs(0x40358, 0x1EB07Cu, 0x01010101u);
    if (m->kind == D2S_MIRROR_FLOOR) {
        rs(0x40338, RS_POLY_FILL, 0);
        rs(0x40388, RS_POLY_BIAS, m->saved_poly[0]);
        rs(0x40384, RS_POLY_SCALE, m->saved_poly[1]);
    }
    set_view(m->saved_view);
    memcpy((void *)XBOX_PTR(A_LIGHT_DESCS), m->saved_lights, sizeof m->saved_lights);
    for (i = 0; i < 4; i++) { PUSH32(esp, i); PUSH32(esp, 0); sub_000BBF20(); esp += 4; }   /* ApplyActiveLight */
    PUSH32(esp, 0); sub_00180060();                                                       /* CommitLights */
    m->on = 0;
}

/* (W * V * P)^T and the like: a = W * v * P (v the frame's view or the mirror's) */
static void wvp(const D2SMat *w, const float *v, int proj, float *o)
{
    mm(w->m, v, o);
    if (proj) mm(o, (const float *)XBOX_PTR(A_PROJ), o);
}

/* the states both surface draws leave behind (DOA3's water pass's ending):
 * the frame's simple states back, every stage off, no textures */
typedef struct { uint32_t zen, cmask, sten, zw2, s74, s78, sfail, s6c, s64, s60, zw, cull, blend, afunc, tci0, tcc0, tci1, tcc1, tf; } Saved;
static Saved s_sv;
static void save_states(void)
{
    s_sv.zen = MEM32(RS_ZENABLE); s_sv.cmask = MEM32(0x1EB07Cu); s_sv.sten = MEM32(RS_STENCIL_ON);
    s_sv.zw2 = MEM32(0x1EB08Cu); s_sv.s74 = MEM32(0x1EB080u); s_sv.s78 = MEM32(0x1EB084u);
    s_sv.sfail = MEM32(RS_STENCIL_FAIL); s_sv.s6c = MEM32(0x1EB090u); s_sv.s64 = MEM32(0x1EB088u);
    s_sv.s60 = MEM32(0x1EB094u); s_sv.zw = MEM32(0x1EB070u); s_sv.cull = MEM32(RS_CULL);
    s_sv.blend = MEM32(0x1EB05Cu); s_sv.afunc = MEM32(0x1EB058u);
    s_sv.tci0 = MEM32(0x1EADE0u); s_sv.tcc0 = MEM32(0x1EADC4u); s_sv.tci1 = MEM32(0x1EAE60u); s_sv.tcc1 = MEM32(0x1EAE44u);
    s_sv.tf = MEM32(RS_TFACTOR);
}
static void restore_states(void)
{
    int st;
    PUSH32(esp, s_sv.zen); PUSH32(esp, 0); sub_001DEC40();
    rs(0x40358, 0x1EB07Cu, s_sv.cmask);
    PUSH32(esp, s_sv.sten); PUSH32(esp, 0); sub_001DECE0();
    rs(0x40368, 0x1EB08Cu, s_sv.zw2);
    rs(0x40374, 0x1EB080u, s_sv.s74);
    rs(0x40378, 0x1EB084u, s_sv.s78);
    PUSH32(esp, s_sv.sfail); PUSH32(esp, 0); sub_001DED70();
    rs(0x4036C, 0x1EB090u, s_sv.s6c);
    rs(0x40364, 0x1EB088u, s_sv.s64);
    rs(0x40360, 0x1EB094u, s_sv.s60);
    rs(0x4035C, 0x1EB070u, s_sv.zw);
    PUSH32(esp, s_sv.cull); PUSH32(esp, 0); sub_001DE150();
    rs(0x40304, 0x1EB05Cu, s_sv.blend);
    rs(0x4033C, 0x1EB058u, s_sv.afunc);
    PUSH32(esp, s_sv.tci0); PUSH32(esp, 0); PUSH32(esp, 0); sub_001DE5E0();
    MEM32(A_DIRTY) |= 0x400u; MEM32(0x1EADC4u) = s_sv.tcc0;
    PUSH32(esp, s_sv.tci1); PUSH32(esp, 1); PUSH32(esp, 0); sub_001DE5E0();
    MEM32(A_DIRTY) |= 0x400u; MEM32(0x1EAE44u) = s_sv.tcc1;
    PUSH32(esp, s_sv.tf); PUSH32(esp, 0); sub_001DE240();
    for (st = 0; st < 4; st++) set_texture((uint32_t)st, 0);
    MEM32(A_DIRTY) |= 0x801u;
    for (st = 0; st < 4; st++) { MEM32(TSS(st, TSS_COP)) = 1; MEM32(TSS(st, TSS_AOP)) = 1; }
    MEM32(TSS(0, TSS_ADDRU)) = 1; MEM32(TSS(0, TSS_ADDRV)) = 1;
    PUSH32(esp, 0); sub_0017D530();
}

/* the objects' draw: DrawEffectObject (2U 0x287C20) is DOA3's 0x17F0C0 once
 * the object's stream and indices are set (one stream, 0x20 bytes) */
uint32_t d2s_obj_stride(uint32_t obj)
{
    return !obj ? 0u : MEM32(obj + 0x14) ? 0x20u : MEM32(obj + 0x34) ? 0x18u : 0u;
}
void d2s_mirror_object(uint32_t obj, const D2SMat *world)
{
    /* rollback.494: the object's stream 0 (DOAU stream 0, normals, 0x20)
     * or, when it has none, its stream 2 (DOAU stream 1, vertex colours,
     * 0x18; the Aquarium's dome 0x89). Binding stream 0 regardless drew a
     * colour-stream object from no vertex buffer at all. */
    uint32_t stride = d2s_obj_stride(obj), at = stride == 0x18u ? obj + 0x30u : obj + 0x10u;
    uint32_t dev, cur, fvf;
    if (!stride) return;
    /* 2026-12-20: under a fixed-function shader (an FVF, bit 0 clear) the
     * FVF follows the stream, as DOA2U's DrawStageObjects_ / DrawObjectEx
     * do (0x287090: SetVertexShader from 0x7B01B8 by the stream, unless
     * flag 0x800000, the beams' program): 0x112 (xyz, normal, uv; 0x20) for
     * stream 0, 0x142 (xyz, diffuse, uv; 0x18) for the colour stream. Drawn under the caller's
     * 0x112, a colour-stream object took its uv from the colour and the next
     * vertex and had no vertex alpha: Ray House's floor pools (object 3,
     * texture x diffuse alpha) tiled their laser patterns over every wall
     * and floor at full strength; its glare cone 0x22 too. A vertex program
     * (bit 0 set) keeps its own declaration. DOA3's current shader is the
     * device's +0x384 (SetVertexShader 0x1E0310, device at 0x1EDE80). */
    dev = MEM32(0x1EDE80u);
    cur = dev ? MEM32(dev + 0x384u) : 0u;
    fvf = stride == 0x18u ? 0x142u : 0x112u;
    if (!cur || (cur & 1u) || cur == fvf) fvf = 0;
    d2s_w = *world;
    d2s_w_apply();
    if (fvf) { PUSH32(esp, fvf); PUSH32(esp, 0); sub_001E0310(); }        /* SetVertexShader(the stream's FVF) */
    PUSH32(esp, stride); PUSH32(esp, MEM32(at + 4u)); PUSH32(esp, 0);
    PUSH32(esp, 0); sub_001DFF50();                                         /* SetStreamSource(0, vb, stride) */
    PUSH32(esp, 0); PUSH32(esp, MEM32(at + 0xCu));
    PUSH32(esp, 0); sub_001DD880();                                         /* SetIndices(ib, 0) */
    PUSH32(esp, obj); PUSH32(esp, 0); sub_0017F0C0();
    if (fvf) { PUSH32(esp, cur); PUSH32(esp, 0); sub_001E0310(); }        /* the caller's back */
}

/* 0x27A760, ApplyStageMirrorDrawStates(alpha): the floor shader (c0-c3
 * W * V * P, c4-c7 W * V' * P * bias: the target through the mirrored
 * camera, c8-c11 W * V, c15 1s, c16 / c17 the target's size for a linear
 * one: 1 here, ours is swizzled), z bias 1, blend on, alpha GREATER, TFACTOR
 * alpha, a black material, the target on stage 0 clamped (border 0):
 * colour the target's, alpha its alpha * TFACTOR; stages 1-3 off; fog,
 * lighting and specular off; colour mask all, no z writes, cull none,
 * blend SRCALPHA / INVSRCALPHA (ADD), linear filtering. Marker 0xAF tells
 * the host (nv2a_pgraph_d3d11.c) this is DOA2U's floor program: its o[0].w
 * is w, not 1/w (an older XDK epilogue), and stage 0 is 2D-projective,
 * (s, t) / q divided per pixel with q in T1 (2026-12-10). */
void d2s_mirror_floor_begin(const D2SMirror *m, uint32_t vsh, const D2SMat *world, float alpha)
{
    static const float bias[16] = { 0.5f, 0, 0, 0, 0, -0.5f, 0, 0, 0, 0, 16777215.0f, 0, 0.5f, 0.5f, 0, 1 };
    float a[16];
    int st;
    if (!mirror_live(m)) return;
    save_states();
    PUSH32(esp, vsh); PUSH32(esp, 0); sub_001E0310();                       /* SetVertexShader */
    PUSH32(esp, 0); PUSH32(esp, 0); sub_001E1680();                         /* SetPixelShader(0) */
    wvp(world, m->saved_view, 1, a); vs_matrix(m, 0, a);
    wvp(world, m->view, 1, a); mm(a, bias, a); vs_matrix(m, 4, a);
    wvp(world, m->saved_view, 0, a); vs_matrix(m, 8, a);
    vs_vec(m, 15, 1, 1, 1, 1);
    vs_vec(m, 16, 1, 1, 1, 1);
    vs_vec(m, 17, 1, 1, 1, 1);
    PUSH32(esp, 1); PUSH32(esp, 0); sub_001DE390();                         /* ZBias 1 */
    rs(0x40304, 0x1EB05Cu, 1);
    rs(0x4033C, 0x1EB058u, 0x204);
    {
        float x = alpha * 255.0f;
        uint32_t t = (uint32_t)(x < 0 ? 0 : x > 255 ? 255 : (int)x) << 24;
        PUSH32(esp, t); PUSH32(esp, 0); sub_001DE240();                     /* TFACTOR */
    }
    memset((void *)XBOX_PTR(m->g + G_MATL), 0, 0x44);
    PUSH32(esp, m->g + G_MATL); PUSH32(esp, 0); sub_001DC530();             /* SetMaterial(0s) */
    set_texture(0, m->hdr);
    for (st = 1; st < 4; st++) set_texture((uint32_t)st, 0);
    MEM32(A_DIRTY) |= 0x801u;
    MEM32(TSS(0, TSS_COP)) = 2; MEM32(TSS(0, TSS_CA1)) = 2; MEM32(TSS(0, TSS_CA2)) = 3;
    MEM32(TSS(0, TSS_AOP)) = 4; MEM32(TSS(0, TSS_AA1)) = 2; MEM32(TSS(0, TSS_AA2)) = 3;
    for (st = 1; st < 4; st++) { MEM32(TSS(st, TSS_COP)) = 1; MEM32(TSS(st, TSS_AOP)) = 1; }
    MEM32(TSS(0, TSS_ADDRU)) = 3; MEM32(TSS(0, TSS_ADDRV)) = 3;
    PUSH32(esp, 0); PUSH32(esp, 0); PUSH32(esp, 0); sub_001DE770();         /* BorderColor(0, 0) */
    MEM32(A_DIRTY) |= 0x3200u;
    MEM32(RS_FOG) = 0; MEM32(RS_LIGHTING) = 0; MEM32(RS_SPECULAR) = 0;
    rs(0x40358, 0x1EB07Cu, 0x01010101u);
    rs(0x4035C, 0x1EB070u, 0);
    PUSH32(esp, 0); PUSH32(esp, 0); sub_001DE150();                         /* CullMode none */
    rs(0x40350, D3S(0x355388u), 0x8006);
    d2s_set_blend(0x302, 0x303);
    MEM32(A_DIRTY) |= 1u;
    MEM32(TSS(0, TSS_MAG)) = 2; MEM32(TSS(0, TSS_MIN)) = 2;
    PUSH32(esp, 0); PUSH32(esp, 0); PUSH32(esp, 0); sub_001DE5E0();         /* TexCoordIndex(0, 0) */
    MEM32(A_DIRTY) |= 0x400u; MEM32(0x1EADC4u) = 0;
    PUSH32(esp, 0); PUSH32(esp, 1); PUSH32(esp, 0); sub_001DE5E0();         /* TexCoordIndex(1, 0) */
    MEM32(A_DIRTY) |= 0x400u; MEM32(0x1EAE44u) = 0;
    d2s_set_rs(0x40100, 0xAF000001u);
}
/* rollback.494: 0x27BE10's stage 1 (after d2s_mirror_floor_begin, with a
 * d2s_vsh_create_t1 shader): `tex` on the object's uv, colour and alpha the
 * current (DOA2U: alpha TFACTOR x current, the factor already on stage 0
 * here), clamped, linear, and ALPHAKILL on: texels of alpha 0 draw nothing
 * (the item's mask, +0x18). Undone by d2s_mirror_floor_end. */
static int s_mask_on;
void d2s_mirror_floor_mask(uint32_t tex)
{
    if (!tex) return;
    set_texture(1, tex);
    MEM32(A_DIRTY) |= 0x802u;
    MEM32(TSS(1, TSS_COP)) = 2; MEM32(TSS(1, TSS_CA1)) = 1; MEM32(TSS(1, TSS_CA2)) = 1;
    MEM32(TSS(1, TSS_AOP)) = 2; MEM32(TSS(1, TSS_AA1)) = 1; MEM32(TSS(1, TSS_AA2)) = 1;
    MEM32(TSS(1, TSS_ADDRU)) = 3; MEM32(TSS(1, TSS_ADDRV)) = 3;
    MEM32(TSS(1, TSS_MAG)) = 2; MEM32(TSS(1, TSS_MIN)) = 2;
    MEM32(TSS(1, TSS_AKILL)) = 4;
    s_mask_on = 1;
}
/* 0x27AA70 */
void d2s_mirror_floor_end(void)
{
    if (s_mask_on) {
        s_mask_on = 0;
        MEM32(A_DIRTY) |= 0x2u;
        MEM32(TSS(1, TSS_AKILL)) = 0;
        MEM32(TSS(1, TSS_ADDRU)) = 1; MEM32(TSS(1, TSS_ADDRV)) = 1;
    }
    d2s_set_rs(0x40100, 0xAF000000u);
    PUSH32(esp, 0); PUSH32(esp, 0); sub_001DE390();                         /* ZBias 0 */
    MEM32(RS_FOG) = 1; MEM32(A_DIRTY) |= 0x3200u;
    restore_states();
}

/* 0x278720's surface: the water at `world` with DOA2U's water shader
 * (c0-c3 W * V * P, c4-c7 W * V, c8-c18 its constants, c20-c23 W * V' * P:
 * the target through the mirrored camera), stage 0 the target (colour and
 * alpha), stage 1 colour the current, alpha current * its texture (none),
 * TFACTOR 0x48FFFFFF, blend SRCALPHA / INVSRCALPHA, no z writes, alpha
 * GREATER, fog / lighting / specular off. */
void d2s_mirror_water(const D2SMirror *m, uint32_t vsh, uint32_t obj, const D2SMat *world)
{
    float a[16];
    int st;
    if (!mirror_live(m) || !obj || !vsh) return;
    save_states();
    PUSH32(esp, vsh); PUSH32(esp, 0); sub_001E0310();
    vs_vec(m, 8, 1, 1, 1, 1);
    vs_vec(m, 9, 0.5f, 0.5f, 0.5f, 0.5f);
    vs_vec(m, 10, 0, 0, 0, 0);
    vs_vec(m, 11, 0, 0, -2.0f, 0);
    vs_vec(m, 12, 0, 0, 1, 0);
    vs_vec(m, 13, 1, 1, 1, 1);
    vs_vec(m, 14, 0, 0, 0, 0);
    vs_vec(m, 15, 1, -1, 1, 1);
    vs_vec(m, 16, 0.5f, -0.5f, 0.5f, 0.5f);
    vs_vec(m, 17, 1, 1, 1, 0);
    vs_vec(m, 18, 0, 1, 0, 0);
    wvp(world, m->saved_view, 1, a); vs_matrix(m, 0, a);
    wvp(world, m->saved_view, 0, a); vs_matrix(m, 4, a);
    wvp(world, m->view, 1, a); vs_matrix(m, 20, a);
    rs(0x40304, 0x1EB05Cu, 1);
    MEM32(A_DIRTY) |= 0x800u;
    MEM32(TSS(0, TSS_COP)) = 2; MEM32(TSS(0, TSS_CA1)) = 2; MEM32(TSS(0, TSS_CA2)) = 0;
    MEM32(TSS(1, TSS_COP)) = 2; MEM32(TSS(1, TSS_CA1)) = 1; MEM32(TSS(1, TSS_CA2)) = 0;
    MEM32(TSS(0, TSS_AOP)) = 2; MEM32(TSS(0, TSS_AA1)) = 2; MEM32(TSS(0, TSS_AA2)) = 0;
    MEM32(TSS(1, TSS_AOP)) = 4; MEM32(TSS(1, TSS_AA1)) = 1; MEM32(TSS(1, TSS_AA2)) = 2;
    for (st = 2; st < 4; st++) { MEM32(TSS(st, TSS_COP)) = 1; MEM32(TSS(st, TSS_AOP)) = 1; }
    d2s_set_blend(0x302, 0x303);
    set_texture(0, m->hdr);
    for (st = 1; st < 4; st++) set_texture((uint32_t)st, 0);
    MEM32(A_DIRTY) |= 0x3200u;
    MEM32(RS_FOG) = 0; MEM32(RS_LIGHTING) = 0; MEM32(RS_SPECULAR) = 0;
    rs(0x40358, 0x1EB07Cu, 0x01010101u);
    rs(0x4035C, 0x1EB070u, 0);
    rs(0x4033C, 0x1EB058u, 0x204);
    PUSH32(esp, 0); PUSH32(esp, 0); PUSH32(esp, 0); sub_001DE5E0();
    MEM32(A_DIRTY) |= 0x400u; MEM32(0x1EADC4u) = 0;
    PUSH32(esp, 0); PUSH32(esp, 1); PUSH32(esp, 0); sub_001DE5E0();
    MEM32(A_DIRTY) |= 0x403u; MEM32(0x1EAE44u) = 0;
    MEM32(TSS(0, TSS_ADDRU)) = 1; MEM32(TSS(0, TSS_ADDRV)) = 1;
    MEM32(TSS(1, TSS_ADDRU)) = 1; MEM32(TSS(1, TSS_ADDRV)) = 1;
    MEM32(TSS(0, TSS_AKILL)) = 0; MEM32(TSS(1, TSS_AKILL)) = 0;
    rs(0x40368, 0x1EB08Cu, 0);
    PUSH32(esp, 0x48FFFFFFu); PUSH32(esp, 0); sub_001DE240();
    d2s_set_rs(0x40100, 0xAF000002u);   /* the program's o[0].w is w (instruction 23; nv2a_pgraph_state.h) */
    d2s_mirror_object(obj, world);
    d2s_set_rs(0x40100, 0xAF000000u);
    MEM32(RS_FOG) = 1; MEM32(A_DIRTY) |= 0x3200u;
    restore_states();
}
