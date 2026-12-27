#include "nv2a_targets.h"
/*
 * NV2A PGRAPH → D3D11 Translator
 *
 * Translates NV2A push buffer methods into D3D8→D3D11 rendering calls.
 * Designed for Xbox static recompilation (xboxrecomp toolkit).
 *
 * Menu rendering profile (captured from xemu):
 *   - INLINE_ARRAY with 5-dword vertices (X, Y, U, V, Color)
 *   - TRIANGLE_STRIP topology
 *   - ~448 vertices per frame (~89 quads)
 *   - Textured 2D elements in 640×480 screen space
 */

#include "nv2a_pgraph_d3d11.h"
#include "nv2a_regs.h"
#include "nv2a_texture_signature.h"
#include <stdio.h>
#include <string.h>
#include <stdlib.h>
#include <malloc.h>
#include <math.h>
#include <xmmintrin.h>

/* D3D8 device — we include the full header for COM vtable access */
#include "../d3d/d3d8_xbox.h"
#include "../d3d/d3d8_swizzle.h"
#include "nv2a_vertex_program.h"
#include "../d3d/d3d8_nv2aff.h"
#include "nv2a_geometry_cache.h"
static NvGeometryCache g_geometry;
/* Live A/B validation matched, but reuse regressed execution time. Keep the
 * original preparation/upload path as default; bounded A/B may opt in. */
static int force_geometry_rebuild=1;
static uint64_t g_geometry_resident_draws;
static int skip_replay_preparation;
static uint64_t skipped_prep_batches,skipped_prep_indices,skipped_prep_inline_words;
int pgraph_d3d11_skip_preparation(int skip)
{ int old=skip_replay_preparation;skip_replay_preparation=skip!=0;return old; }
void pgraph_d3d11_preparation_stats(uint64_t *batches,uint64_t *indices,uint64_t *inline_words)
{ *batches=skipped_prep_batches;*indices=skipped_prep_indices;*inline_words=skipped_prep_inline_words; }
int pgraph_d3d11_force_geometry_rebuild(int force)
{ int old=force_geometry_rebuild;force_geometry_rebuild=force!=0;return old; }
void pgraph_d3d11_geometry_stats(uint64_t *hits,uint64_t *misses,uint64_t *verts,uint64_t *resident)
{ *hits=g_geometry.hits;*misses=g_geometry.misses;*verts=g_geometry.vertices_reused;*resident=g_geometry_resident_draws; }
#include "../d3d/d3d8_combiners.h"
#include "../d3d/d3d8_post_glow.h"
#include "../d3d/d3d8_polygon_offset.h"
#include "../d3d/d3d8_pipeline_checkpoint.h"
#include "nv2a_renderer_checkpoint.h"
#include "../game/debug_capture.h"
#include "../game/debug_settings.h"
#include "../game/video_settings.h"
#include "../perf_capture.h"
extern IDirect3DDevice8 *xbox_GetD3DDevice(void);
extern HRESULT d3d8_CreateUploadTexture(UINT, UINT, UINT, D3DFORMAT, IDirect3DTexture8 **);
extern HRESULT d3d8_TextureFinishUpload(IDirect3DTexture8 *);

/* Global.txd texture lookup */
typedef struct { char name[24]; IDirect3DTexture8 *texture; uint32_t width, height, format; } TXD_Entry;
typedef struct { TXD_Entry entries[512]; int count; } TXD_Dict;
extern TXD_Dict g_global_txd;
extern int g_textures_loaded;
extern IDirect3DTexture8 *txd_find(const TXD_Dict *dict, const char *name);

/* Font atlas DXT5 data captured from xemu */
#include "font_atlas_data.h"

/* Create a D3D8 texture from raw DXT5 data */
static IDirect3DTexture8 *create_dxt5_texture(IDirect3DDevice8 *dev,
    uint32_t width, uint32_t height, const void *dxt5_data, uint32_t data_size)
{
    IDirect3DTexture8 *tex = NULL;
    /* D3DFMT_DXT5 = 0x35545844 ('DXT5') on Xbox, mapped to DXGI_FORMAT_BC3 in our layer.
     * Our d3d8 layer uses format code 0x0F for DXT5. */
    HRESULT hr = dev->lpVtbl->CreateTexture(dev, width, height, 1,
        0 /*Usage*/, 0x0F /*DXT5*/, 0 /*D3DPOOL_DEFAULT*/, &tex);
    if (hr != 0 || !tex) {
        return NULL;
    }

    /* Lock and fill with DXT5 data */
    D3DLOCKED_RECT lr = {0};
    hr = tex->lpVtbl->LockRect(tex, 0, &lr, NULL, 0);
    if (hr == 0 && lr.pBits) {
        memcpy(lr.pBits, dxt5_data, data_size);
        tex->lpVtbl->UnlockRect(tex, 0);
    } else {
    }
    return tex;
}

/* ══════════════════════════════════════════════════════════════════════
 * NV2A method constants (from nv2a_regs.h, subset for translator)
 * ══════════════════════════════════════════════════════════════════════ */

#define NV097_SET_BEGIN_END             0x17FC
#define NV097_INLINE_ARRAY              0x1818
/* These four were wrong: 0x01D0..0x01DC are not NV2A methods at all, so the
 * clear command was never recognised and the backbuffer was never erased --
 * the swapchain just kept flipping whatever frames were left in it. Values
 * per nv2a_regs.h (NV097_SET_ZSTENCIL_CLEAR_VALUE 0x1D8C follows). */
#define NV097_CLEAR_SURFACE             0x1D94
#define NV097_SET_COLOR_CLEAR_VALUE     0x1D90
#define NV097_SET_CLEAR_RECT_HORIZONTAL 0x1D98
#define NV097_SET_CLEAR_RECT_VERTICAL   0x1D9C

#define NV097_SET_DEPTH_TEST_ENABLE     0x030C
#define NV097_SET_DEPTH_FUNC            0x0354
#define NV097_SET_DEPTH_MASK            0x035C
#define NV097_SET_BLEND_ENABLE          0x0304
#define NV097_SET_BLEND_FUNC_SFACTOR    0x0344
#define NV097_SET_BLEND_FUNC_DFACTOR    0x0348
#define NV097_SET_CULL_FACE_ENABLE      0x0308
#define NV097_SET_CULL_FACE             0x039C
#define NV097_SET_FRONT_FACE            0x03A0
#define NV097_SET_STENCIL_TEST_ENABLE   0x032C
#define NV097_SET_STENCIL_MASK          0x0360
#define NV097_SET_STENCIL_FUNC          0x0364
#define NV097_SET_STENCIL_FUNC_REF      0x0368
#define NV097_SET_STENCIL_FUNC_MASK     0x036C
#define NV097_SET_STENCIL_OP_FAIL       0x0370
#define NV097_SET_STENCIL_OP_ZFAIL      0x0374
#define NV097_SET_STENCIL_OP_ZPASS      0x0378
#define NV097_SET_ALPHA_TEST_ENABLE     0x0300
#define NV097_SET_ALPHA_FUNC            0x033C
#define NV097_SET_ALPHA_REF             0x0340
#define NV097_SET_COLOR_MASK            0x0358
#define NV097_SET_SHADE_MODE            0x037C

#define NV097_SET_VIEWPORT_OFFSET       0x0A20
#define NV097_SET_VIEWPORT_SCALE        0x0AF0
#define NV097_SET_SURFACE_CLIP_HORIZONTAL 0x0200
#define NV097_SET_SURFACE_CLIP_VERTICAL 0x0204

#define NV097_SET_TEXTURE_OFFSET        0x1B00  /* +0x40 per stage */
#define NV097_SET_TEXTURE_FORMAT        0x1B04  /* +0x40 per stage */
#define NV097_SET_TEXTURE_ADDRESS       0x1B08  /* +0x40 per stage */
#define NV097_SET_TEXTURE_CONTROL0      0x1B0C  /* +0x40 per stage */
#define NV097_SET_TEXTURE_CONTROL1      0x1B10  /* +0x40 per stage */
#define NV097_SET_TEXTURE_FILTER        0x1B14  /* +0x40 per stage */
#define NV097_SET_TEXTURE_PALETTE       0x1B20  /* +0x40 per stage */

/* NV2A draw modes → D3D primitive types */
static int nv2a_draw_mode_to_d3d(uint32_t mode) {
    switch (mode) {
        case 1:  return D3DPT_POINTLIST;
        case 2:  return D3DPT_LINELIST;
        case 3:  return D3DPT_LINESTRIP;  /* LINE_LOOP → LINE_STRIP */
        case 4:  return D3DPT_LINESTRIP;
        case 5:  return D3DPT_TRIANGLELIST;
        case 6:  return D3DPT_TRIANGLESTRIP;
        case 7:  return D3DPT_TRIANGLEFAN;
        case 8:  return D3DPT_TRIANGLELIST; /* QUADS → TRI_LIST (needs conversion) */
        default: return D3DPT_TRIANGLELIST;
    }
}

/* NV2A blend factors → D3D blend */
/* NV2A blend factor -> D3DBLEND. Returns 0 for a value that is not a blend
 * factor at all: the push-buffer parse desyncs often enough to drop floats
 * into these registers, and mapping those to ONE turns an ordinary surface
 * into an additive blowout. The caller keeps its last good pair instead. */
static uint32_t nv2a_blend_to_d3d(uint32_t nv) {
    switch (nv) {
        case 0x0000: return D3DBLEND_ZERO;
        case 0x0001: return D3DBLEND_ONE;
        case 0x0300: return D3DBLEND_SRCCOLOR;
        case 0x0301: return D3DBLEND_INVSRCCOLOR;
        case 0x0302: return D3DBLEND_SRCALPHA;
        case 0x0303: return D3DBLEND_INVSRCALPHA;
        case 0x0304: return D3DBLEND_DESTALPHA;
        case 0x0305: return D3DBLEND_INVDESTALPHA;
        case 0x0306: return D3DBLEND_DESTCOLOR;
        case 0x0307: return D3DBLEND_INVDESTCOLOR;
        case 0x0308: return D3DBLEND_SRCALPHASAT;
        /* CONSTANT_COLOR/ALPHA: the blend colour (NV097_SET_BLEND_COLOR) goes
         * to D3D11 as the blend factor. These used to be ONE/ZERO -- right
         * only for an opaque white constant; Omega's after-image accumulates
         * with CONSTANT_ALPHA/ONE_MINUS_CONSTANT_ALPHA and needs the real
         * value. */
        case 0x8001: case 0x8003: return D3DBLEND_BLENDFACTOR;
        case 0x8002: case 0x8004: return D3DBLEND_INVBLENDFACTOR;
        default:     return 0;   /* not a blend factor */
    }
}

/* ══════════════════════════════════════════════════════════════════════
 * Translator State
 * ══════════════════════════════════════════════════════════════════════ */

/* Inline vertex buffer - max 16K vertices per draw */
#include "nv2a_pgraph_state.h"
/* Limits shared with the pointer-free draw state. */
/* Indexed / DRAW_ARRAYS batches. The snow stage's deformable ground is one
 * DrawIndexedVertices of far more than 16K indices; capping the index list
 * at the inline limit silently dropped the rest of the mesh (holes in the
 * snow). Kept separate from the inline cap, which sizes a 5-dword-per-vertex
 * accumulator. */

/* XYZRHW/diffuse/UV0 prefix; UV1 is used by two-texture vertex programs. */
typedef struct {
    float x, y, z, rhw;
    uint32_t color;
    float u, v;
    float u1, v1;
} OutputVertex;

static struct {
    /* DOA3: dynamic texture created from guest RAM (the movie frame surface
     * and other linear textures the game renders from memory). Re-uploaded
     * every draw; recreated when offset/dims/format change. */
    IDirect3DTexture8 *dyn_tex;   /* the binding the last draw resolved to */
    uint32_t dyn_src_off;   /* guest address of the last upload */
    int      dyn_src_valid; /* last upload was static (swizzled/DXT) */
    uint32_t dyn_w, dyn_h, dyn_fmt;
    uint32_t dyn_levels;          /* mip levels of the last binding */
    /* Guest-texture cache: one D3D texture per (address, size, format).
     *
     * 192 slots evicted round-robin was too small: a fight on the Beach binds
     * 198 distinct textures a frame and the attract window fall 223, so
     * textures were thrown out and recreated a few draws later -- 53-158
     * CreateTexture + uploads (1-2.6 MB) every frame, none of them because
     * the contents had changed. A whole stage visit touches at most 415
     * textures (~8 MB, measured). Story filled 1024 slots at only 63 MB of
     * the 192 MB budget, recreating textures at scene starts. Allow 4096
     * entries within the same byte budget; least recently used goes first.
     * Lookups go through a hash instead of scanning every slot. */
#define TEXCACHE_N      4096
#define TEXCACHE_HASH_N 16384                      /* power of two */
#define TEXCACHE_BUDGET_DEFAULT (192u * 1024u * 1024u) /* host bytes: GPU + staging */
#define TEXCACHE_BUDGET g_texcache_budget          /* [Debug] TextureCacheMB overrides */
    struct {
        IDirect3DTexture8 *tex;
        uint32_t off, w, h, fmt, levels;
        uint32_t pal;       /* palette register this upload was expanded with */
        int uploaded;       /* 0: upload needed, 1: valid, 2: validate after rewind */
        uint8_t *source;    /* exact source of the last complete static upload */
        uint32_t source_size, palette_size, source_fmt, source_pitch;
        uint32_t sig;       /* sampled fingerprint of level 0 at that upload */
        uint32_t sig_frame; /* g_pg_host.frame the fingerprint was last verified in */
        uint32_t last_frame;/* g_pg_host.frame of the last draw that bound it */
        uint32_t streak;    /* consecutive frames it has been bound (diagnostics) */
        uint32_t bytes;     /* GPU + staging + reserved exact-source capacity */
    } texcache[TEXCACHE_N];
    int16_t  texhash[TEXCACHE_HASH_N];   /* slot index + 1, 0 = empty bucket */
    uint32_t texcache_bytes;             /* sum of .bytes over live slots */
    uint32_t frame;                      /* bumped once per pgraph_d3d11_flush */
    uint64_t bulk_words;                 /* host-only count, no per-word instrumentation */

    /* Cached texture pointers */
    void *menu_texture;           /* IDirect3DTexture8* from Global.txd */
    IDirect3DTexture8 *font_atlas; /* Created from captured DXT5 data */
    int texture_lookup_done;

    /* Stats */
    PgraphD3D11Stats stats;

    /* Init flag */
    int initialized;
} g_pg_host;

static Nv2aPgraphDrawState g_pg;
static DWORD g_pg_owner;
static uint64_t g_pg_checkpoint_generation;

static Nv2aPgraphAuxState g_pg_aux = {
    .blend_color = 0xFFFFFFFFu,
    .blend_src_valid = D3DBLEND_SRCALPHA,
    .blend_dst_valid = D3DBLEND_INVSRCALPHA,
    .draw_has_uv = 1
};
#define g_pg_cpu_layout_seen (g_pg_aux.cpu_layout_seen)
#define g_nv_draw_has_uv (g_pg_aux.draw_has_uv)
#define g_nv_draw_inline (g_pg_aux.draw_inline)
#define g_pg_surf_coff (g_pg_aux.surface_offset)
#define g_pg_surf_pitch (g_pg_aux.surface_pitch)
#define g_pg_blend_color (g_pg_aux.blend_color)
#define g_fb_offs (g_pg_aux.framebuffer_offsets)
#define g_fb_offs_n (g_pg_aux.framebuffer_count)
#define g_nvreg (g_pg_aux.registers)



static struct {
    unsigned created, reused, uploaded;
    LONGLONG allocation_ticks, upload_ticks;
} s_tex_perf;

/* Diagnostics (0.0.138): the texture cache's state every 5 s, reported with
 * [DRAW] by recomp_manual.c, plus individual events that can blank a
 * surface for a frame or two -- a binding that resolves to no texture, a
 * palette that is missing or all zero, and a texture bound on every frame
 * for 2+ seconds that misses one to three frames. Each event kind logs at
 * most 200 lines a run. */
static struct {
    unsigned created, recycled, create_fail, null_tex;
    unsigned pal_checks, pal_changes, pal_bad, pal_zero, gaps;
} s_texdiag;
static unsigned s_texdiag_lines[4];   /* null, palette bad, palette zero, gap */
static unsigned s_tex_fail_line;      /* source line of the last NULL return in get_dynamic_texture_impl */

/* Texture-cache experiments (0.0.144), from doa3_settings.ini [Debug]:
 *   TextureCacheMB=N        budget in MB (default 192), so the budget pressure
 *                           a long session reaches can be reproduced in minutes;
 *   TextureCacheRecycle=0   under pressure, free the oldest texture and create a
 *                           new one instead of reusing a same-sized allocation.
 * Both are read once, at the first texture binding. */
static uint32_t g_texcache_budget = TEXCACHE_BUDGET_DEFAULT;
static int      g_texcache_recycle = 1;
static void nv_texcache_config(void)
{
    static int s_done;
    const char *ini;
    int mb;
    if (s_done) return;
    s_done = 1;
    ini = doa3_settings_ini_path();
    mb = (int)GetPrivateProfileIntA("Debug", "TextureCacheMB", 192, ini);
    if (mb < 16) mb = 16;
    if (mb > 2048) mb = 2048;
    g_texcache_budget = (uint32_t)mb * 1024u * 1024u;
    g_texcache_recycle = GetPrivateProfileIntA("Debug", "TextureCacheRecycle", 1, ini) != 0;
    fprintf(stderr, "[TEXCACHE] budget %d MB, recycling %s\n", mb, g_texcache_recycle ? "on" : "off");
}
static IDirect3DTexture8 *get_dynamic_texture_impl(IDirect3DDevice8 *dev);

void pgraph_texdiag_report(void)
{
    unsigned i, slots = 0;
    for (i = 0; i < TEXCACHE_N; i++) if (g_pg_host.texcache[i].tex) slots++;
    fprintf(stderr, "[TEXCACHE] frame %u resident %.1f of %u MB in %u of %u slots; last 5 s: created %u, recycled %u, "
            "create failed %u, bindings without a texture %u; palettised checks %u, palette changes %u, bad palette %u, "
            "all-zero palette %u; bind gaps %u\n",
            g_pg_host.frame, g_pg_host.texcache_bytes / (1024.0 * 1024.0), TEXCACHE_BUDGET >> 20, slots, TEXCACHE_N,
            s_texdiag.created, s_texdiag.recycled, s_texdiag.create_fail, s_texdiag.null_tex,
            s_texdiag.pal_checks, s_texdiag.pal_changes, s_texdiag.pal_bad, s_texdiag.pal_zero, s_texdiag.gaps);
    memset(&s_texdiag, 0, sizeof s_texdiag);
}

/* ══════════════════════════════════════════════════════════════════════
 * Float/uint32 conversion
 * ══════════════════════════════════════════════════════════════════════ */
static float u2f(uint32_t u) {
    union { float f; uint32_t i; } x;
    x.i = u;
    return x.f;
}

/* ══════════════════════════════════════════════════════════════════════
 * Initialization
 * ══════════════════════════════════════════════════════════════════════ */

void pgraph_d3d11_init(void)
{
    nv_geometry_clear(&g_geometry);
    ++g_pg_checkpoint_generation;
    g_pg_owner=GetCurrentThreadId();
    memset(&g_pg, 0, sizeof(g_pg));
    memset(&g_pg_host, 0, sizeof(g_pg_host));
    g_pg.vert_stride = INLINE_VERT_DWORDS;  /* Default: 5 dwords per vertex */
    g_pg.layout_pos_dw = 2;                 /* burnout default: X,Y,U,V,color */
    g_pg.layout_uv_off = 2;
    g_pg.layout_color_off = 4;
    g_pg.clear_color = 0xFF000000;
    g_pg.depth_test = 1;            /* hardware defaults: test and write on, */
    g_pg.depth_mask = 1;            /* comparing LESS, until the game says   */
    g_pg.depth_func = 0x201;        /* otherwise                             */
    g_pg.cull_face = 0x405;         /* BACK, CCW front: the GL defaults      */
    g_pg.front_face = 0x901;
    g_pg.stencil_func = 0x207;      /* ALWAYS                                */
    g_pg.stencil_mask = 0xFF;
    g_pg.stencil_func_mask = 0xFF;
    g_pg.stencil_fail = g_pg.stencil_zfail = g_pg.stencil_zpass = 0x1E00; /* KEEP */
    g_pg.color_mask = 0x01010101;
    g_pg_host.initialized = 1;

}

void pgraph_d3d11_shutdown(void)
{
    nv_geometry_clear(&g_geometry);
    for (unsigned i = 0; i < TEXCACHE_N; i++) {
        free(g_pg_host.texcache[i].source);
        g_pg_host.texcache[i].source = NULL;
        g_pg_host.texcache[i].uploaded = 0;
    }
    ++g_pg_checkpoint_generation;
    g_pg_owner=0;
    g_pg_host.initialized = 0;
}

/* Buffer the observations, then write once after 120 complete passes. No
 * per-frame disk writes or guest-memory/GPU copies in this diagnostic. */
static struct {
    int enabled, initialized, pending;
    unsigned warmup, count;
    D3D8BoundaryProbe samples[240];
} g_boundary_audit;

int pgraph_d3d11_rollback_audit_enabled(void)
{
    if (!g_boundary_audit.initialized) {
        const char *path=getenv("DOA3_ROLLBACK_RENDER_AUDIT");
        g_boundary_audit.initialized=1;
        g_boundary_audit.enabled=path && *path;
    }
    return g_boundary_audit.enabled;
}

static void boundary_audit_finish(const char *reason)
{
    const char *path=getenv("DOA3_ROLLBACK_RENDER_AUDIT");
    FILE *f=path && *path ? fopen(path,"w"):NULL;
    unsigned blocked=0,changes=0;
    int failed=!f;
    if (f) {
        if (fprintf(f,"sample,before,flags,images,image_bytes,identity\n")<0) failed=1;
        for (unsigned i=0;i<g_boundary_audit.count;i++) {
            const D3D8BoundaryProbe *s=&g_boundary_audit.samples[i];
            if (s->flags) ++blocked;
            if (i && s->identity!=g_boundary_audit.samples[i-1].identity) ++changes;
            if (fprintf(f,"%u,%u,%u,%u,%llu,%llu\n",i,!(i&1),s->flags,s->image_count,
                (unsigned long long)s->image_bytes,(unsigned long long)s->identity)<0) failed=1;
        }
        if (fclose(f)) failed=1;
    }
    g_boundary_audit.enabled=0;
    fprintf(stderr,"[ROLLBACK-RENDER] %s%s: %u observations, %u blocked, %u inventory changes; audit only, no restore\n",
        reason,failed ? " (output failed)":"",g_boundary_audit.count,blocked,changes);
}

void pgraph_d3d11_rollback_audit_boundary(int before,int eligible)
{
    D3D8BoundaryProbe *s;
    if (!pgraph_d3d11_rollback_audit_enabled()) return;
    if (!eligible) {
        g_boundary_audit.warmup=0;
        if (g_boundary_audit.count) boundary_audit_finish("left eligible fight");
        return;
    }
    if (before) {
        if (g_boundary_audit.pending) { boundary_audit_finish("unpaired boundary"); return; }
        if (g_boundary_audit.warmup<120) { ++g_boundary_audit.warmup; return; }
        g_boundary_audit.pending=1;
    } else {
        if (!g_boundary_audit.pending) return;
        g_boundary_audit.pending=0;
    }
    s=&g_boundary_audit.samples[g_boundary_audit.count++];
    d3d8_pipeline_probe(g_pg_owner,s);
    if (!(s->flags&D3D8_PROBE_OWNER) && g_pg.in_draw) s->flags|=D3D8_PROBE_BATCH;
    if (s->flags&D3D8_PROBE_OWNER) { boundary_audit_finish("owner mismatch"); return; }
    if (g_boundary_audit.count==240) boundary_audit_finish("complete");
}



/* ══════════════════════════════════════════════════════════════════════
 * Draw Submission
 * ══════════════════════════════════════════════════════════════════════ */

/* Build/refresh a D3D8 texture from guest RAM for the formats DOA3 uses.
 *
 * This previously handled only the four LIN_* formats, so every swizzled or
 * DXT-compressed texture returned NULL and the draw fell through to
 * vertex-colour only -- with alpha blending forced on, that is invisible. The
 * DOA3 title screen binds swizzled and compressed textures, so none of it
 * appeared on screen.
 *
 * Two things the linear-only path got wrong for those formats:
 *   - size: only linear textures carry it in SET_TEXTURE_IMAGE_RECT. Swizzled
 *     and DXT textures encode log2(width)/log2(height) in the format register
 *     (BASE_SIZE_U/V), which is why they arrived as 0x0.
 *   - layout: swizzled textures are Z-order (Morton) and must be unswizzled to
 *     row-major before upload. DXT blocks are already linear.
 *
 * The Xbox D3DFORMAT codes are not all equal to the NV2A colour codes (NV A8 is
 * 0x19 but D3DFMT_A8 is 19 decimal; NV A1R5G5B5 is 0x02 but D3DFMT_A1R5G5B5 is
 * 3), so map them explicitly instead of passing the raw NV code through. */
extern ptrdiff_t g_xbox_mem_offset;

static int nv_texture_format(uint32_t nvfmt, D3DFORMAT *out_fmt,
                             uint32_t *out_bpp, int *out_swizzled,
                             int *out_compressed, int *out_palettised)
{
    D3DFORMAT f;
    uint32_t bpp;
    int comp = 0, pal = 0;
    switch (nvfmt) {
    case 0x00: f = D3DFMT_L8;           bpp = 1; break;  /* SZ_Y8       */
    case 0x01: f = D3DFMT_L8;           bpp = 1; break;  /* SZ_AY8      */
    case 0x02: f = D3DFMT_A1R5G5B5;     bpp = 2; break;  /* SZ_A1R5G5B5 */
    case 0x03: f = D3DFMT_A1R5G5B5;     bpp = 2; break;  /* SZ_X1R5G5B5 */
    case 0x04: f = D3DFMT_A4R4G4B4;     bpp = 2; break;
    case 0x05: f = D3DFMT_R5G6B5;       bpp = 2; break;
    case 0x06: f = D3DFMT_A8R8G8B8;     bpp = 4; break;
    case 0x07: f = D3DFMT_X8R8G8B8;     bpp = 4; break;
    /* Indexed (palettised) textures. The source is one byte per texel; the
     * palette named by SET_TEXTURE_PALETTE holds A8R8G8B8 entries, so the
     * upload expands to a 32-bit surface. bpp stays 1 here because every
     * source-side calculation (pitch, level sizes, bounds) is in source
     * bytes; the destination width is handled at upload time. DOA3's corner
     * "DEAD OR ALIVE 3" logo is 0x0B, and with no case here the whole draw
     * was silently dropped. */
    case 0x0B: f = D3DFMT_A8R8G8B8;     bpp = 1; pal = 1; break;  /* SZ_I8_A8R8G8B8 */
    case 0x0C: f = D3DFMT_DXT1;         bpp = 0; comp = 1; break;
    case 0x0E: f = D3DFMT_DXT3;         bpp = 0; comp = 1; break;
    case 0x0F: f = D3DFMT_DXT5;         bpp = 0; comp = 1; break;
    case 0x19: f = D3DFMT_A8;           bpp = 1; break;  /* SZ_A8       */
    case 0x1A: f = D3DFMT_A8L8;         bpp = 2; break;  /* SZ_A8Y8     */
    case 0x10: f = D3DFMT_LIN_A1R5G5B5; bpp = 2; break;
    case 0x11: f = D3DFMT_LIN_R5G6B5;   bpp = 2; break;
    case 0x12: f = D3DFMT_LIN_A8R8G8B8; bpp = 4; break;
    case 0x13: f = D3DFMT_L8;           bpp = 1; break;  /* LIN_Y8      */
    case 0x1C: f = D3DFMT_LIN_A1R5G5B5; bpp = 2; break;
    case 0x1D: f = D3DFMT_LIN_A4R4G4B4; bpp = 2; break;
    case 0x1E: f = D3DFMT_LIN_X8R8G8B8; bpp = 4; break;
    case 0x1F: f = D3DFMT_A8;           bpp = 1; break;  /* LIN_A8      */
    case 0x28: f = D3DFMT_V8U8;         bpp = 2; break;  /* SZ_V8U8: DOA2U's water bump maps (2026-12-20) */
    default: return 0;
    }
    *out_fmt = f;
    *out_bpp = bpp;
    *out_compressed = comp;
    *out_palettised = pal;
    *out_swizzled = !comp && d3d8_format_is_swizzled(nvfmt);
    return 1;
}

/* NV2A texture address mode -> D3DTEXTUREADDRESS. The two enums agree for
 * wrap/mirror/clamp/border; the OGL clamp variant has no D3D8 equivalent and
 * maps to clamp. An unprogrammed register means wrap, the hardware default --
 * not clamp, which smears the edge texel over every tiled surface. */
/* GL stencil op enum -> D3DSTENCILOP (KEEP 1 .. DECR 8). */
static DWORD nv_d3d_stencil_op(uint32_t op)
{
    switch (op) {
    case 0x1E00: return 1;   /* KEEP    */
    case 0x0000: return 2;   /* ZERO    */
    case 0x1E01: return 3;   /* REPLACE */
    case 0x1E02: return 4;   /* INCRSAT */
    case 0x1E03: return 5;   /* DECRSAT */
    case 0x150A: return 6;   /* INVERT  */
    case 0x8507: return 7;   /* INCR    */
    case 0x8508: return 8;   /* DECR    */
    default:     return 1;
    }
}

static DWORD nv_d3d_address(uint32_t nvmode)
{
    switch (nvmode & 0xF) {
    case 1:  return 1;   /* WRAP   */
    case 2:  return 2;   /* MIRROR */
    case 3:  return 3;   /* CLAMP_TO_EDGE */
    case 4:  return 4;   /* BORDER */
    case 5:  return 3;   /* CLAMP_TO_EDGE_OGL */
    default: return 1;
    }
}

/* NV2A minification filter -> D3DTEXF. 1 nearest, 2 linear, 3/4 with a
 * nearest mip, 5/6 with a linear mip; the odd values are the nearest
 * variants. */
static DWORD nv_d3d_minfilter(uint32_t m)
{
    switch (m & 0xFF) {
    case 1: case 3: case 5: return 1;   /* POINT  */
    case 2: case 4: case 6: return 2;   /* LINEAR */
    default: return 2;
    }
}

/* The mip term of the same enum: NEAREST/LINEAR have no mip filter, 3 and 4
 * select the nearest level, 5 and 6 interpolate between two. This used to be
 * pinned to NONE because only level 0 was ever uploaded; with the guest's own
 * mip chain uploaded it can follow the register, which is what stops distant
 * stage textures from aliasing into noise. */
static DWORD nv_d3d_mipfilter(uint32_t m)
{
    switch (m & 0xFF) {
    case 3: case 4: return 1;   /* POINT  */
    case 5: case 6: return 2;   /* LINEAR */
    default: return 0;          /* NONE   */
    }
}

static DWORD nv_d3d_magfilter(uint32_t m)
{
    return ((m & 0xF) == 1) ? 1u : 2u;  /* 1 nearest, else linear */
}

static void nv_apply_tex_address(IDirect3DDevice8 *dev, int stage)
{
    uint32_t a = g_pg.tex[stage].address;
    {   uint32_t f = g_pg.tex[stage].filter;
        DWORD mn = nv_d3d_minfilter(f >> 16), mg = nv_d3d_magfilter(f >> 24);
        
        
        {   /* Filter bits 12:0: mip LOD bias, signed 5.8; control0 bits 29:18:
             * min-LOD clamp, 5.8. */
            int bias = (int)(f & 0x1FFF); if (bias & 0x1000) bias -= 0x2000;
            float fb = (float)bias / 256.0f; DWORD bb; memcpy(&bb, &fb, sizeof bb);
            uint32_t minlod = (g_pg.tex[stage].control0 >> 18) & 0xFFF;
            dev->lpVtbl->SetTextureStageState(dev, stage, 19 /*MIPMAPLODBIAS*/, bb);
            dev->lpVtbl->SetTextureStageState(dev, stage, 20 /*MAXMIPLEVEL*/, minlod >> 8);
        }
        dev->lpVtbl->SetTextureStageState(dev, stage, 16 /*MAGFILTER*/, mg);
        dev->lpVtbl->SetTextureStageState(dev, stage, 17 /*MINFILTER*/, mn);
        dev->lpVtbl->SetTextureStageState(dev, stage, 18 /*MIPFILTER*/,
                                          g_pg_host.dyn_levels > 1 ? nv_d3d_mipfilter(f >> 16) : 0);
    }
    
    dev->lpVtbl->SetTextureStageState(dev, stage, 13 /*ADDRESSU*/, nv_d3d_address(a));
    dev->lpVtbl->SetTextureStageState(dev, stage, 14 /*ADDRESSV*/, nv_d3d_address(a >> 8));
}

/* Fingerprint of a texture's level-0 bytes: nv_tex_signature in
 * nv2a_texture_signature.h (rollback branch: XXH3 over sources up to 16 KB,
 * sampled beyond). It is still checked at most once per frame per texture
 * (see sig_frame): X Octagon binds ~4000 textures a frame. */

/* Guest memory behind each surface the game renders into, fingerprinted
 * whenever the surface is bound for rendering (0.0.151). The host target
 * holds what the game drew; the guest memory is never written by those
 * draws, so it stays as it was -- until the game itself writes there: it
 * reloads a texture into that memory (character select puts Zack costume
 * 3's default environment map back at 0x028D4600) or the heap hands the
 * address to an unrelated texture. On hardware the latest writer wins, so a
 * changed fingerprint means the memory is newer than the render and the
 * draw must sample the memory, not the host target. */
#define NV_RTSIG_N 32
static struct { uint32_t key, bytes, sig; } s_rtsig[NV_RTSIG_N];
static unsigned s_rtsig_next;
static uint32_t nv_rtsig_of(uint32_t key, uint32_t bytes)
{
    extern ptrdiff_t g_xbox_mem_offset;
    uint32_t a = key & 0x07FFFFFFu;
    if (!a || !bytes || (unsigned long long)a + bytes > 0x08000000ull) return 0;
    return nv_tex_signature((const uint8_t *)((uintptr_t)a + g_xbox_mem_offset), bytes);
}
static void nv_rtsig_record(uint32_t key, uint32_t bytes, int mark)
{
    extern ptrdiff_t g_xbox_mem_offset;
    unsigned i;
    uint32_t a = key & 0x07FFFFFFu;
    for (i = 0; i < NV_RTSIG_N; i++) if (s_rtsig[i].key == key) break;
    if (i == NV_RTSIG_N) { i = s_rtsig_next; s_rtsig_next = (s_rtsig_next + 1) % NV_RTSIG_N; }
    /* On hardware this render overwrites the memory. Here it goes to the
     * host target, so mark the fingerprinted words instead (0.0.153): a
     * later reload of the texture that was there before -- byte for byte
     * the same data, as character select does with costume 3's default
     * environment map -- must still count as a write. Only for one-off
     * renders (mark): the per-frame reflection targets are never reloaded,
     * and a draw that reads one through its second texture stage (no host
     * substitution there) would otherwise show the marks. */
    if (mark && a && bytes && (unsigned long long)a + bytes <= 0x08000000ull) {
        uint8_t *p = (uint8_t *)((uintptr_t)a + g_xbox_mem_offset);
        size_t k, step = (bytes <= 1024) ? 4 : (bytes / 256) & ~(size_t)3;
        if (step < 4) step = 4;
        for (k = 0; k + 4 <= bytes; k += step) {
            uint32_t v = 0xD0A3D0A3u ^ (uint32_t)k ^ key;
            memcpy(p + k, &v, 4);
        }
    }
    s_rtsig[i].key = key;
    s_rtsig[i].bytes = bytes;
    s_rtsig[i].sig = nv_rtsig_of(key, bytes);
}

/* Diagnostics (0.0.153, kept in 0.0.159): with automatic diagnostic captures
 * on, a render into a target that has not been rendered for over a second --
 * a one-off capture like costume 3's environment map, not the per-frame
 * reflections -- gets every draw's written pixels counted (occlusion probe)
 * and one summary line when the game switches away from it. */
static struct {
    int active; uint32_t key, frame; unsigned draws, wrote, logged;
    unsigned long long pixels; int rt; float vp[4]; long sc[4];
} s_rtpass;
extern int doa3_auto_capture_enabled(void);
static void nv_rtpass_end(void)
{
    if (!s_rtpass.active) return;
    s_rtpass.active = 0;
    if (s_rtpass.logged >= 100) return;
    s_rtpass.logged++;
    fprintf(stderr, "[RTT] pass into surface %08X at frame %u: %u GPU draws, %u wrote pixels (%llu pixels); "
            "first draw rt %d vp(%.0f,%.0f %.0fx%.0f) sc(%ld,%ld)-(%ld,%ld)\n",
            s_rtpass.key, s_rtpass.frame, s_rtpass.draws, s_rtpass.wrote, s_rtpass.pixels, s_rtpass.rt,
            s_rtpass.vp[0], s_rtpass.vp[1], s_rtpass.vp[2], s_rtpass.vp[3],
            s_rtpass.sc[0], s_rtpass.sc[1], s_rtpass.sc[2], s_rtpass.sc[3]);
}
/* 1 = the guest memory still holds what it held when the game last rendered
 * into this surface (or we never saw that render), so the host target is
 * current; 0 = the game has written the memory since. */
static int nv_rtsig_current(uint32_t key)
{
    unsigned i;
    for (i = 0; i < NV_RTSIG_N; i++)
        if (s_rtsig[i].key == key && s_rtsig[i].bytes)
            return nv_rtsig_of(key, s_rtsig[i].bytes) == s_rtsig[i].sig;
    return 1;
}

/* ---- texture cache: hash lookup + least-recently-used eviction ---- */
static uint32_t texcache_hash(uint32_t off, uint32_t w, uint32_t h, uint32_t fmt, uint32_t pal)
{
    return (((off ^ (w << 20) ^ (h << 8) ^ (fmt * 0x9E3779B1u) ^ pal) * 2654435761u)
            >> 18) & (TEXCACHE_HASH_N - 1);
}

static int texcache_find(uint32_t off, uint32_t w, uint32_t h, uint32_t fmt, uint32_t pal)
{
    uint32_t b = texcache_hash(off, w, h, fmt, pal), n;
    for (n = 0; n < TEXCACHE_HASH_N; n++, b = (b + 1) & (TEXCACHE_HASH_N - 1)) {
        int s = g_pg_host.texhash[b] - 1;
        if (s < 0) return -1;
        if (g_pg_host.texcache[s].off == off && g_pg_host.texcache[s].w == w &&
            g_pg_host.texcache[s].h == h && g_pg_host.texcache[s].fmt == fmt &&
            g_pg_host.texcache[s].pal == pal)
            return s;
    }
    return -1;
}

static uint32_t texcache_home(int slot)
{
    return texcache_hash(g_pg_host.texcache[slot].off, g_pg_host.texcache[slot].w,
                         g_pg_host.texcache[slot].h, g_pg_host.texcache[slot].fmt,
                         g_pg_host.texcache[slot].pal);
}

static void texcache_hash_insert(int slot)
{
    uint32_t b = texcache_home(slot);
    while (g_pg_host.texhash[b]) b = (b + 1) & (TEXCACHE_HASH_N - 1);
    g_pg_host.texhash[b] = (int16_t)(slot + 1);
}

/* Drop a slot's bucket, then backward-shift the rest of its probe run so a
 * later lookup never stops at the hole before reaching a live entry. */
static void texcache_hash_remove(int slot)
{
    uint32_t b = texcache_home(slot), hole, j;
    while (g_pg_host.texhash[b] && g_pg_host.texhash[b] != slot + 1)
        b = (b + 1) & (TEXCACHE_HASH_N - 1);
    if (!g_pg_host.texhash[b]) return;
    hole = b;
    g_pg_host.texhash[hole] = 0;
    for (j = (hole + 1) & (TEXCACHE_HASH_N - 1); g_pg_host.texhash[j];
         j = (j + 1) & (TEXCACHE_HASH_N - 1)) {
        uint32_t home = texcache_home(g_pg_host.texhash[j] - 1);
        /* j may move into the hole unless its home lies cyclically in (hole, j]. */
        int stays = (hole <= j) ? (home > hole && home <= j)
                                : (home > hole || home <= j);
        if (!stays) {
            g_pg_host.texhash[hole] = g_pg_host.texhash[j];
            g_pg_host.texhash[j] = 0;
            hole = j;
        }
    }
}

static void texcache_evict(int slot)
{
    texcache_hash_remove(slot);
    free(g_pg_host.texcache[slot].source);
    g_pg_host.texcache[slot].source = NULL;
    g_pg_host.texcache[slot].tex->lpVtbl->Release(g_pg_host.texcache[slot].tex);
    g_pg_host.texcache[slot].tex = NULL;
    g_pg_host.texcache_bytes -= g_pg_host.texcache[slot].bytes;
    g_pg_host.texcache[slot].bytes = 0;
}

/* A free slot for a new texture of `bytes`: an empty slot while under the
 * budget, otherwise evict least-recently-used slots not bound this frame
 * until it fits. If everything was bound this frame (never measured), the
 * oldest goes anyway so a draw can always get a texture. Releasing a texture
 * that is still bound is safe: the D3D11 binding holds its own reference, and
 * eviction runs before the current draw binds anything. */
static int texcache_make_room(uint32_t bytes, uint32_t w, uint32_t h,
                              uint32_t fmt, uint32_t levels)
{
    for (;;) {
        int i, free_slot = -1, lru = -1, lru_any = -1, reuse = -1;
        for (i = 0; i < TEXCACHE_N; i++) {
            if (!g_pg_host.texcache[i].tex) {
                /* With space available no eviction/reuse decision is needed.
                 * Avoid walking all 4096 entries for each cold allocation. */
                if (g_pg_host.texcache_bytes + bytes <= TEXCACHE_BUDGET) return i;
                if (free_slot < 0) free_slot = i;
                continue;
            }
            if (lru_any < 0 ||
                (int32_t)(g_pg_host.texcache[i].last_frame - g_pg_host.texcache[lru_any].last_frame) < 0)
                lru_any = i;
            if (g_pg_host.texcache[i].last_frame != g_pg_host.frame &&
                (lru < 0 ||
                 (int32_t)(g_pg_host.texcache[i].last_frame - g_pg_host.texcache[lru].last_frame) < 0))
                lru = i;
            if (g_pg_host.texcache[i].last_frame != g_pg_host.frame &&
                g_pg_host.texcache[i].w == w && g_pg_host.texcache[i].h == h &&
                g_pg_host.texcache[i].fmt == fmt && g_pg_host.texcache[i].levels == levels &&
                g_pg_host.texcache[i].bytes == bytes &&
                (reuse < 0 || (int32_t)(g_pg_host.texcache[i].last_frame -
                                       g_pg_host.texcache[reuse].last_frame) < 0))
                reuse = i;
        }
        if (free_slot >= 0 && g_pg_host.texcache_bytes + bytes <= TEXCACHE_BUDGET)
            return free_slot;
        /* Recycle an allocation only under pressure and only if it has not
         * been used this frame. The caller resets its identity and uploads
         * every mip. Keeping the D3D resource avoids free/create driver work;
         * ordered UpdateSubresource preserves previously submitted draws. */
        if (reuse >= 0 && g_texcache_recycle) {
            texcache_hash_remove(reuse);
            g_pg_host.texcache_bytes -= g_pg_host.texcache[reuse].bytes;
            g_pg_host.texcache[reuse].bytes = 0;
            return reuse;
        }
        if (lru < 0) lru = lru_any;
        if (lru < 0) return free_slot >= 0 ? free_slot : 0;   /* nothing resident */
        texcache_evict(lru);
    }
}

/* Debug > Diagnostics > "Save the next frame's textures": every texture
 * bound during one frame, written once each as Textures\doa3_<address>_
 * <w>x<h>.dds next to the game (decoded host data: unswizzled, palettes
 * expanded; DXT kept compressed). */
volatile LONG g_doa3_texdump_request;
static uint32_t s_texdump_frame = 0xFFFFFFFFu;
static uint32_t s_texdump_keys[1024];
static unsigned s_texdump_n;
static void nv_texdump(IDirect3DTexture8 *t)
{
    extern int d3d8_TextureWriteDDS(IDirect3DTexture8 *tex, const char *path);
    uint32_t key = g_pg.tex[0].offset ^ (g_pg.tex[0].format * 2654435761u) ^ g_pg.tex[0].palette;
    unsigned i;
    char path[96];
    for (i = 0; i < s_texdump_n; i++) if (s_texdump_keys[i] == key) return;
    if (s_texdump_n >= 1024) return;
    s_texdump_keys[s_texdump_n++] = key;
    CreateDirectoryA("Textures", NULL);
    sprintf(path, "Textures\\doa3_%08X_%ux%u_f%02X%s.dds", g_pg.tex[0].offset & 0x07FFFFFFu,
            g_pg_host.dyn_w, g_pg_host.dyn_h, (g_pg.tex[0].format >> 8) & 0xFFu,
            ((g_pg.tex[0].format >> 8) & 0xFFu) == 0x0Bu ? "_pal" : "");
    if (d3d8_TextureWriteDDS(t, path) > 0)
        fprintf(stderr, "[TEXDUMP] frame %u: %s\n", g_pg_host.frame, path);
}

/* Owner-thread, bounded A/B test only; never part of guest checkpoint state. */
static int force_guest_uploads;
int pgraph_d3d11_force_guest_uploads(int force)
{
    int previous = force_guest_uploads;
    force_guest_uploads = force != 0;
    return previous;
}

void pgraph_d3d11_invalidate_guest_uploads(void)
{
    unsigned i;
    for (i = 0; i < TEXCACHE_N; i++) {
        /* Host uploads survive RAM restore. Reuse only after comparing their
         * complete source, including lower mips and palette, on the next bind.
         * Failed/incomplete uploads and linear surfaces always upload again. */
        g_pg_host.texcache[i].uploaded =
            !force_guest_uploads && g_pg_host.texcache[i].uploaded &&
            g_pg_host.texcache[i].source ? 2 : 0;
    }
    g_pg_host.dyn_tex = NULL; /* borrowed cache pointer, not another owner */
    g_pg_host.dyn_src_valid = 0;
    g_pg_host.dyn_src_off = 0;
    g_pg_host.dyn_w = g_pg_host.dyn_h = g_pg_host.dyn_fmt = g_pg_host.dyn_levels = 0;
}

void pgraph_d3d11_invalidate_guest_uploads_if(int (*range_dirty)(uint32_t va, uint32_t bytes))
{
    unsigned i;
    if (!range_dirty || force_guest_uploads) {
        pgraph_d3d11_invalidate_guest_uploads();
        return;
    }
    for (i = 0; i < TEXCACHE_N; i++) {
        if (!g_pg_host.texcache[i].tex || !g_pg_host.texcache[i].uploaded) continue;
        uint32_t off = g_pg_host.texcache[i].off;
        uint32_t sz = g_pg_host.texcache[i].source_size;
        uint32_t pal = g_pg_host.texcache[i].pal & 0xFFFFFFC0u;
        uint32_t psz = g_pg_host.texcache[i].palette_size;
        if (!g_pg_host.texcache[i].source ||
            range_dirty(off, sz ? sz : 4096u) ||
            (psz && pal && range_dirty(pal, psz))) {
            g_pg_host.texcache[i].uploaded = g_pg_host.texcache[i].source ? 2 : 0;
        }
    }
    g_pg_host.dyn_tex = NULL;
    g_pg_host.dyn_src_valid = 0;
    g_pg_host.dyn_src_off = 0;
    g_pg_host.dyn_w = g_pg_host.dyn_h = g_pg_host.dyn_fmt = g_pg_host.dyn_levels = 0;
}

static IDirect3DTexture8 *get_dynamic_texture(IDirect3DDevice8 *dev)
{
    IDirect3DTexture8 *t;
    nv_texcache_config();
    s_tex_fail_line = 0;
    t = get_dynamic_texture_impl(dev);
    if (t && g_pg_host.frame == s_texdump_frame) nv_texdump(t);
    if (!t && g_pg.tex[0].offset) {
        static uint32_t s_last_key[2];
        s_texdiag.null_tex++;
        /* One line per distinct texture and failure point (at most 200). */
        if (s_texdiag_lines[0] < 200 &&
            (s_last_key[0] != g_pg.tex[0].offset || s_last_key[1] != s_tex_fail_line)) {
            s_last_key[0] = g_pg.tex[0].offset; s_last_key[1] = s_tex_fail_line;
            s_texdiag_lines[0]++;
            fprintf(stderr, "[TEXDIAG] frame %u: binding resolved to no texture (nv2a_pgraph_d3d11.c:%u): offset %08X format %08X palette %08X rect %08X control0 %08X\n",
                    g_pg_host.frame, s_tex_fail_line, g_pg.tex[0].offset, g_pg.tex[0].format, g_pg.tex[0].palette,
                    g_pg.tex[0].image_rect, g_pg.tex[0].control0);
        }
    }
    return t;
}

static IDirect3DTexture8 *get_dynamic_texture_impl(IDirect3DDevice8 *dev)
{
    uint32_t fmtreg = g_pg.tex[0].format;
    uint32_t off    = g_pg.tex[0].offset;
    uint32_t nvfmt  = (fmtreg >> 8) & 0xFF;
    uint32_t w, h, bpp, pitch, nlevels = 1;
    int swizzled, compressed, palettised;
    uint32_t palreg = g_pg.tex[0].palette;
    uint32_t sig;
    D3DFORMAT d3dfmt;
    int upload_slot = -1;
    /* rollback branch: the exact static source kept with each upload */
    uint32_t source_size = 0, palette_size = 0;
    const uint8_t *source = NULL, *palette = NULL;
    int reupload = 0;     /* the slot already held an uploaded copy */

    if (!off || off >= 0x08000000u) return (s_tex_fail_line = __LINE__, (IDirect3DTexture8 *)NULL); /* DOA3: guest RAM to 128 MB */
    {   /* DOA3 DIAG: why textures do or do not materialise. */
        extern uint32_t g_texfmt[64], g_texnull[4];
        g_texfmt[nvfmt & 63]++;
        if (!off || off >= 0x08000000u) g_texnull[0]++;
    }
    if (!nv_texture_format(nvfmt, &d3dfmt, &bpp, &swizzled, &compressed,
                           &palettised)) {
        extern uint32_t g_texnull[4];
        g_texnull[1]++;
        return (s_tex_fail_line = __LINE__, (IDirect3DTexture8 *)NULL);
    }

    /* Size: swizzled/compressed carry log2 dims in the format register;
     * linear ones use the image-rect method. */
    {
        uint32_t lu = (fmtreg & NV097_SET_TEXTURE_FORMAT_BASE_SIZE_U) >> 20;
        uint32_t lv = (fmtreg & NV097_SET_TEXTURE_FORMAT_BASE_SIZE_V) >> 24;
        if (swizzled || compressed) {
            if (lu > 12 || lv > 12) return (s_tex_fail_line = __LINE__, (IDirect3DTexture8 *)NULL);
            w = 1u << lu;
            h = 1u << lv;
        } else {
            w = g_pg.tex[0].image_rect >> 16;
            h = g_pg.tex[0].image_rect & 0xFFFF;
            if (!w || !h) {
                if (lu > 12 || lv > 12) return (s_tex_fail_line = __LINE__, (IDirect3DTexture8 *)NULL);
                w = 1u << lu;
                h = 1u << lv;
            }
        }
    }
    if (w == 0 || h == 0 || w > 2048 || h > 2048) {
        extern uint32_t g_texnull[4];
        g_texnull[2]++;
        return (s_tex_fail_line = __LINE__, (IDirect3DTexture8 *)NULL);
    }

    /* Mip levels. SET_TEXTURE_FORMAT bits 19:16 hold the number of levels
     * present in the source; the Xbox packs level 1 onward immediately after
     * level 0 in the same blob. Measured on the title stage, the game declares
     * 3 to 9 levels on most of its draws and asks for a linear mip filter, so
     * uploading only level 0 left every minified surface aliasing. Linear
     * (non-swizzled, non-DXT) surfaces are render targets and movie frames:
     * one level only. */
    {
        uint32_t declared = (fmtreg >> 16) & 0xF;
        uint32_t mx = (w > h) ? w : h, cap = 1;
        while ((mx >> (cap - 1)) > 1) cap++;
        nlevels = (swizzled || compressed) ? declared : 1;
        if (nlevels < 1) nlevels = 1;
        if (nlevels > cap) nlevels = cap;
    }

    /* Source stride. control1 carries a linear pitch and is only meaningful
     * for linear formats; swizzled and DXT data are tightly packed. */
    if (compressed) {
        pitch = ((w + 3) / 4) * ((d3dfmt == D3DFMT_DXT1) ? 8u : 16u);
    } else if (swizzled) {
        pitch = w * bpp;
    } else {
        pitch = g_pg.tex[0].control1 >> 16;
        if (pitch < w * bpp || pitch > 0x4000) pitch = w * bpp;
    }

    /* Bounds-check the whole source -- every level -- against guest RAM
     * before reading it. */
    {
        unsigned long long need = 0;
        uint32_t l, lw = w, lh = h;
        for (l = 0; l < nlevels; l++) {
            uint32_t lp = compressed
                ? ((lw + 3) / 4) * ((d3dfmt == D3DFMT_DXT1) ? 8u : 16u)
                : (swizzled ? lw * bpp : pitch);
            need += compressed ? (unsigned long long)lp * ((lh + 3) / 4)
                               : (unsigned long long)lp * lh;
            lw = (lw > 1) ? lw / 2 : 1;
            lh = (lh > 1) ? lh / 2 : 1;
        }
        if ((unsigned long long)off + need > 0x08000000ull) {
            extern uint32_t g_texnull[4];
            g_texnull[3]++;
            return (s_tex_fail_line = __LINE__, (IDirect3DTexture8 *)NULL);
        }
        source_size = (uint32_t)need;
    }
    source = (const uint8_t *)((uintptr_t)off + g_xbox_mem_offset);
    if (palettised) {
        uint32_t paloff = palreg & 0xFFFFFFC0u;
        uint32_t size = 4u * (256u >> ((palreg >> 2) & 3u));
        if (paloff && (uint64_t)paloff + size <= 0x08000000ull) {
            palette = (const uint8_t *)((uintptr_t)paloff + g_xbox_mem_offset);
            palette_size = size;
        }
    }

    /* One texture per distinct binding, kept alive.
     *
     * There used to be a single slot here, so a screen that binds fifty
     * different textures in a frame destroyed and recreated a D3D texture on
     * nearly every draw -- ~500 CreateTexture + upload pairs a frame, which is
     * what held the post-movie screen at 0.4 fps. Cache by the guest address,
     * format and size instead; immutable (swizzled/DXT) sources then upload
     * exactly once and linear ones (movie frames, render targets) re-upload in
     * place. */
    {
        uint32_t keypal = palettised ? palreg : 0u;
        int slot = texcache_find(off, w, h, (uint32_t)d3dfmt, keypal);
        /* 0.1.10: the Beach ocean flicker. The key has no level count, and
         * after enough loads a texture with a full mip chain lands at the
         * address of an earlier one-level texture of the same size and
         * format (Matt's long-session log: 020D2E00 128x128 fmt 12, cached
         * with 1 level, now declared with 5). Each binding then failed
         * LockRect on level 1 and drew with no texture. A different level
         * count is a different texture: drop the stale copy. */
        /* rollback branch: a rewind can change the chain behind the same
         * base level, so the source shape is part of the identity too */
        if (slot >= 0 && (g_pg_host.texcache[slot].levels != nlevels ||
            g_pg_host.texcache[slot].source_fmt != nvfmt ||
            g_pg_host.texcache[slot].source_pitch != pitch ||
            g_pg_host.texcache[slot].source_size != source_size ||
            g_pg_host.texcache[slot].palette_size != palette_size)) {
            static unsigned s_lv_lines;
            if (s_lv_lines < 40) {
                s_lv_lines++;
                fprintf(stderr, "[TEXCACHE] frame %u: %08X %ux%u fmt %u cached with %u level(s), now %u: replaced\n",
                        g_pg_host.frame, off, w, h, (unsigned)d3dfmt, g_pg_host.texcache[slot].levels, nlevels);
            }
            texcache_evict(slot);
            slot = -1;
        }
        if (slot < 0) {
            /* Host bytes this texture will hold: every level in the host
             * format (DXT stays block-compressed, swizzled sources keep their
             * bpp, palettised ones are expanded to A8R8G8B8), twice -- the
             * D3D11 texture plus the D3D8 layer's staging copy of each level. */
            uint32_t bytes = 0, l, lw = w, lh = h;
            for (l = 0; l < nlevels; l++) {
                bytes += compressed
                    ? ((lw + 3) / 4) * ((lh + 3) / 4) * ((d3dfmt == D3DFMT_DXT1) ? 8u : 16u)
                    : lw * lh * (palettised ? 4u : bpp);
                lw = (lw > 1) ? lw / 2 : 1;
                lh = (lh > 1) ? lh / 2 : 1;
            }
            bytes *= 2;
            /* the exact source copy kept for rewinds (rollback branch) */
            if (swizzled || compressed) bytes += source_size + palette_size;
            LONGLONG create_begin = doa3_perf_begin();
            slot = texcache_make_room(bytes, w, h, (uint32_t)d3dfmt, nlevels);
            int reused = g_pg_host.texcache[slot].tex != NULL;
            if (!g_pg_host.texcache[slot].tex &&
                (d3d8_CreateUploadTexture(w, h, nlevels, d3dfmt,
                                           &g_pg_host.texcache[slot].tex) != 0 ||
                 !g_pg_host.texcache[slot].tex)) {
                g_pg_host.texcache[slot].tex = NULL;
                s_texdiag.create_fail++;
                return (s_tex_fail_line = __LINE__, (IDirect3DTexture8 *)NULL);
            }
            if (reused) s_texdiag.recycled++; else s_texdiag.created++;
            doa3_perf_end("Texture allocation/eviction", create_begin);
            if (create_begin) {
                s_tex_perf.allocation_ticks += doa3_perf_now() - create_begin;
                if (reused) s_tex_perf.reused++; else s_tex_perf.created++;
            }
            g_pg_host.texcache[slot].bytes = bytes;
            g_pg_host.texcache_bytes += bytes;
            /* Everything uploaded below is row-major: swizzled sources are
             * unswizzled here (they have to be, so palettised ones can be
             * expanded), and linear ones are copied straight through. Say so,
             * or the D3D8 layer unswizzles the data a SECOND time in
             * tex_UnlockRect because the format still names the swizzled
             * Xbox layout -- which scrambled every swizzled texture in the
             * game, the corner logo included. */
            {   extern void d3d8_TextureSetLinearData(IDirect3DTexture8 *, BOOL);
                d3d8_TextureSetLinearData(g_pg_host.texcache[slot].tex, TRUE); }
            g_pg_host.texcache[slot].off = off;
            g_pg_host.texcache[slot].w = w;
            g_pg_host.texcache[slot].h = h;
            g_pg_host.texcache[slot].fmt = (uint32_t)d3dfmt;
            g_pg_host.texcache[slot].levels = nlevels;
            free(g_pg_host.texcache[slot].source);   /* a recycled slot's old copy */
            g_pg_host.texcache[slot].source = NULL;
            g_pg_host.texcache[slot].source_fmt = nvfmt;
            g_pg_host.texcache[slot].source_pitch = pitch;
            g_pg_host.texcache[slot].source_size = source_size;
            g_pg_host.texcache[slot].palette_size = palette_size;
            g_pg_host.texcache[slot].pal = palettised ? palreg : 0u;
            g_pg_host.texcache[slot].uploaded = 0;
            g_pg_host.texcache[slot].sig = 0;
            g_pg_host.texcache[slot].sig_frame = g_pg_host.frame - 1u;
            g_pg_host.texcache[slot].streak = 0;
            g_pg_host.texcache[slot].last_frame = g_pg_host.frame;
            texcache_hash_insert(slot);
        }
        {   /* diagnostics: a texture bound every frame for 2+ s that skips 1-3 frames */
            uint32_t prev = g_pg_host.texcache[slot].last_frame, gap = g_pg_host.frame - prev;
            if (gap == 1u) g_pg_host.texcache[slot].streak++;
            else if (gap != 0u) {
                if (g_pg_host.texcache[slot].streak >= 120u && gap <= 4u) {
                    s_texdiag.gaps++;
                    if (s_texdiag_lines[3] < 200) {
                        s_texdiag_lines[3]++;
                        fprintf(stderr, "[TEXDIAG] frame %u: texture %08X (%ux%u fmt %u%s) bound every frame for %u frames, then not for %u frame(s)\n",
                                g_pg_host.frame, off, w, h, (unsigned)d3dfmt, palettised ? ", palettised" : "",
                                g_pg_host.texcache[slot].streak, gap - 1u);
                    }
                }
                g_pg_host.texcache[slot].streak = 0;
            }
        }
        g_pg_host.texcache[slot].last_frame = g_pg_host.frame;
        g_pg_host.dyn_tex = g_pg_host.texcache[slot].tex;
        g_pg_host.dyn_w = w; g_pg_host.dyn_h = h; g_pg_host.dyn_fmt = (uint32_t)d3dfmt;
        g_pg_host.dyn_levels = g_pg_host.texcache[slot].levels;
        if (g_pg_host.texcache[slot].uploaded == 2) {
            /* after a rollback restore: still the same exact source? */
            if (g_pg_host.texcache[slot].source &&
                !memcmp(g_pg_host.texcache[slot].source, source, source_size) &&
                (!palette_size || !memcmp(g_pg_host.texcache[slot].source + source_size,
                                          palette, palette_size))) {
                g_pg_host.texcache[slot].uploaded = 1;
                g_pg_host.texcache[slot].sig_frame = g_pg_host.frame - 1u;   /* re-fingerprint below */
            } else
                g_pg_host.texcache[slot].uploaded = 0;
        }

        /* Swizzled and DXT textures come from the XPR0 bundles and never
         * change in place, so once uploaded they are not redone --
         * re-unswizzling them every draw costs far more than the whole rest
         * of the frame. Linear surfaces (the movie frame, render targets) do
         * change in place, so those are always re-uploaded.
         *
         * The guest address is NOT a permanent identity, though: the heap is
         * recycled between loads. On character select, Hitomi's 256x256 DXT1
         * face texture lands exactly where Kasumi's 256x256 DXT1 costume
         * texture had been, same size and format, so the key matched and the
         * cache kept serving Kasumi's blue costume as Hitomi's face. Compare
         * a sampled fingerprint of the source on every hit and re-upload when
         * the bytes behind the address have changed. */
        /* An uploaded swizzled/DXT texture already verified this frame is
         * current: its source cannot change between draws of one frame. */
        if ((swizzled || compressed) && g_pg_host.texcache[slot].uploaded == 1 &&
            g_pg_host.texcache[slot].sig_frame == g_pg_host.frame)
            return g_pg_host.dyn_tex;
        {   size_t l0 = compressed ? (size_t)pitch * ((h + 3) / 4) : (size_t)pitch * h;
            sig = nv_tex_signature((const uint8_t *)((uintptr_t)off + g_xbox_mem_offset), l0);
            /* A palettised texture's look also depends on its palette, which the
             * game can rewrite in place at the same address (palette-cycled
             * animation, e.g. the Beach's shoreline waves): the cache key holds
             * only the palette register, so fold the table's bytes in too. */
            if (palettised) {
                uint32_t paloff = palreg & 0xFFFFFFC0u, pcount = 256u >> ((palreg >> 2) & 3u);
                s_texdiag.pal_checks++;
                if (paloff && (unsigned long long)paloff + 4ull * pcount <= 0x08000000ull) {
                    const uint8_t *pp = (const uint8_t *)((uintptr_t)paloff + g_xbox_mem_offset);
                    size_t i;
                    uint32_t any = 0;
                    for (i = 0; i < 4u * pcount; i += 4) {
                        uint32_t v; memcpy(&v, pp + i, 4);
                        sig = (sig ^ v) * 16777619u;
                        any |= v;
                    }
                    if (!any) {
                        s_texdiag.pal_zero++;
                        if (s_texdiag_lines[2] < 200) {
                            s_texdiag_lines[2]++;
                            fprintf(stderr, "[TEXDIAG] frame %u: texture %08X (%ux%u) palette %08X is all zero\n",
                                    g_pg_host.frame, off, w, h, palreg);
                        }
                    }
                } else {
                    s_texdiag.pal_bad++;
                    if (s_texdiag_lines[1] < 200) {
                        s_texdiag_lines[1]++;
                        fprintf(stderr, "[TEXDIAG] frame %u: texture %08X (%ux%u) palette register %08X points outside RAM\n",
                                g_pg_host.frame, off, w, h, palreg);
                    }
                }
            } }
        g_pg_host.texcache[slot].sig_frame = g_pg_host.frame;
        if ((swizzled || compressed) && g_pg_host.texcache[slot].uploaded == 1 &&
            g_pg_host.texcache[slot].sig == sig)
            return g_pg_host.dyn_tex;
        if (palettised && g_pg_host.texcache[slot].uploaded) s_texdiag.pal_changes++;
        /* Publish the fingerprint only after every level and the GPU resource
         * succeed. A failed first upload must be retried on the next binding. */
        upload_slot = slot;
        reupload = g_pg_host.texcache[slot].uploaded;
        g_pg_host.texcache[slot].uploaded = 0;
    }
    {
        LONGLONG upload_begin = doa3_perf_begin();
        const uint8_t *srcp = (const uint8_t *)((uintptr_t)off + g_xbox_mem_offset);
        uint32_t l, lw = w, lh = h;
        uint32_t pal[256];
        if (palettised) {
            /* SET_TEXTURE_PALETTE: 64-byte-aligned offset of an A8R8G8B8
             * table, with bits 3:2 giving 256/128/64/32 entries. Xbox palette
             * entries are already A8R8G8B8, so they drop straight into the
             * D3DFMT_A8R8G8B8 destination. Short tables are clamped rather
             * than left as zeros, which would punch transparent holes. */
            uint32_t paloff = palreg & 0xFFFFFFC0u;
            uint32_t pcount = 256u >> ((palreg >> 2) & 3u);
            uint32_t i;
            if (paloff &&
                (unsigned long long)paloff + 4ull * pcount <= 0x08000000ull) {
                const uint32_t *ps =
                    (const uint32_t *)((uintptr_t)paloff + g_xbox_mem_offset);
                for (i = 0; i < pcount; i++) pal[i] = ps[i];
                for (; i < 256; i++) pal[i] = pal[pcount - 1];
            } else {
                /* No usable palette: opaque greyscale, so a mis-set register
                 * shows as a readable image instead of an invisible draw. */
                for (i = 0; i < 256; i++)
                    pal[i] = 0xFF000000u | (i * 0x00010101u);
            }
        }
        for (l = 0; l < nlevels; l++) {
            D3DLOCKED_RECT lr;
            int decoded = 1;
            /* Source stride of this level. Swizzled and DXT levels are
             * tightly packed; a linear surface only ever has level 0. */
            uint32_t lp = compressed
                ? ((lw + 3) / 4) * ((d3dfmt == D3DFMT_DXT1) ? 8u : 16u)
                : (swizzled ? lw * bpp : pitch);
            size_t lsize = compressed ? (size_t)lp * ((lh + 3) / 4)
                                      : (size_t)lp * lh;
            if (g_pg_host.dyn_tex->lpVtbl->LockRect(g_pg_host.dyn_tex, l, &lr, NULL, 0) == 0 &&
                lr.pBits) {
                uint8_t *dstp = (uint8_t *)lr.pBits;
                if (compressed) {
                    uint32_t rows = (lh + 3) / 4, r;
                    for (r = 0; r < rows; r++)
                        memcpy(dstp + (size_t)r * lr.Pitch,
                               srcp + (size_t)r * lp, lp);
                } else if (swizzled && !palettised && lr.Pitch == (INT)(lw * bpp)) {
                    /* Decode directly into the staging rows. Avoid a temporary
                     * allocation and full-image copy for every ordinary mip. */
                    xbox_unswizzle_rect(dstp, srcp, lw, lh, bpp);
                } else if (swizzled) {
                    uint8_t *lin = (uint8_t *)malloc((size_t)lw * lh * bpp);
                    if (lin) {
                        uint32_t yy;
                        xbox_unswizzle_rect(lin, srcp, lw, lh, bpp);
                        if (palettised) {
                            for (yy = 0; yy < lh; yy++) {
                                uint32_t *drow =
                                    (uint32_t *)(dstp + (size_t)yy * lr.Pitch);
                                const uint8_t *srow = lin + (size_t)yy * lw;
                                uint32_t xx;
                                for (xx = 0; xx < lw; xx++)
                                    drow[xx] = pal[srow[xx]];
                            }
                        } else {
                            for (yy = 0; yy < lh; yy++)
                                memcpy(dstp + (size_t)yy * lr.Pitch,
                                       lin + (size_t)yy * lw * bpp,
                                       (size_t)lw * bpp);
                        }
                        free(lin);
                    } else decoded = 0;
                } else if (palettised) {
                    uint32_t yy;
                    for (yy = 0; yy < lh; yy++) {
                        uint32_t *drow = (uint32_t *)(dstp + (size_t)yy * lr.Pitch);
                        const uint8_t *srow = srcp + (size_t)yy * lp;
                        uint32_t xx;
                        for (xx = 0; xx < lw; xx++) drow[xx] = pal[srow[xx]];
                    }
                } else {
                    uint32_t row_bytes = lw * bpp, yy;
                    for (yy = 0; yy < lh; yy++)
                        memcpy(dstp + (size_t)yy * lr.Pitch,
                               srcp + (size_t)yy * lp, row_bytes);
                }
                if (g_pg_host.dyn_tex->lpVtbl->UnlockRect(g_pg_host.dyn_tex, l) != 0 || !decoded)
                    return (s_tex_fail_line = __LINE__, (IDirect3DTexture8 *)NULL);
            } else {
                /* 0.0.174: the Beach stage-select flicker. Long sessions show
                 * ~4 bindings a second failing here (LockRect) while the
                 * stage select is up. Say why, and when this was a re-upload
                 * of a texture that was already on the GPU, keep drawing
                 * with that copy instead of with no texture at all. */
                extern void d3d8_TextureLockDiag(IDirect3DTexture8 *, UINT, char *, size_t);
                static DWORD s_next; static unsigned s_n, s_lines;
                s_n++;
                if (s_lines < 400 && GetTickCount() >= s_next) {
                    char st[160];
                    d3d8_TextureLockDiag(g_pg_host.dyn_tex, l, st, sizeof st);
                    fprintf(stderr, "[TEXFAIL] frame %u: LockRect level %u of %u failed for %08X (fmt %u, slot %d%s): %s; %u failures since last line\n",
                            g_pg_host.frame, l, nlevels, off, (unsigned)d3dfmt, upload_slot,
                            reupload ? ", re-upload" : ", first upload", st, s_n);
                    s_lines++; s_n = 0; s_next = GetTickCount() + 1000;
                }
                if (reupload && l == 0) return g_pg_host.dyn_tex;
                return (s_tex_fail_line = __LINE__, (IDirect3DTexture8 *)NULL);
            }
            srcp += lsize;
            lw = (lw > 1) ? lw / 2 : 1;
            lh = (lh > 1) ? lh / 2 : 1;
        }
        /* Supply the complete mip chain at creation instead of creating an
         * empty allocation and issuing one driver upload per mip. Cached
         * allocations continue to use their normal ordered update path. */
        if (d3d8_TextureFinishUpload(g_pg_host.dyn_tex) != 0) return (s_tex_fail_line = __LINE__, (IDirect3DTexture8 *)NULL);
        g_pg_host.texcache[upload_slot].uploaded = (swizzled || compressed);
        g_pg_host.texcache[upload_slot].sig = sig;
        if (swizzled || compressed) {   /* rollback branch: keep the exact source */
            if (!g_pg_host.texcache[upload_slot].source)
                g_pg_host.texcache[upload_slot].source = (uint8_t *)malloc(source_size + palette_size);
            if (g_pg_host.texcache[upload_slot].source) {
                memcpy(g_pg_host.texcache[upload_slot].source, source, source_size);
                if (palette_size)
                    memcpy(g_pg_host.texcache[upload_slot].source + source_size, palette, palette_size);
            }
        }
        doa3_perf_end("Texture decode/upload", upload_begin);
        if (upload_begin) {
            s_tex_perf.upload_ticks += doa3_perf_now() - upload_begin;
            s_tex_perf.uploaded++;
        }
    }
    return g_pg_host.dyn_tex;
}

/* Called by the recompiled D3D draw wrapper before each inline draw. */
void pgraph_d3d11_set_inline_hint(uint32_t nverts, uint32_t declared_dw)
{
    g_pg.hint_verts = nverts;
    g_pg.hint_declared_dw = declared_dw;
}

void pgraph_d3d11_set_vertex_layout(uint32_t stride_dw, int pos_dw,
                                    int uv_off, int color_off)
{
    g_pg_cpu_layout_seen = 1;
    if (stride_dw >= 2 && stride_dw <= 16) {
        g_pg.vert_stride = stride_dw;
        g_pg.layout_pos_dw = pos_dw;
        g_pg.layout_uv_off = uv_off;
        g_pg.layout_color_off = color_off;
    }
}

/* DOA3 DIAG counters */
uint32_t g_mhist[0x800];
uint32_t g_xmode, g_xmode_n[4];
uint32_t g_dstat[16][3];
uint32_t g_census[12];

uint32_t g_texfmt[64], g_texnull[4];
/* Read one vertex attribute out of guest memory.
 *
 * Slot layout comes from SET_VERTEX_DATA_ARRAY_FORMAT: type in bits 0-3,
 * component count in bits 4-7, stride in bits 8-31. A count of 0 means the
 * slot is disabled. */
static int nv_fetch_attr(int slot, uint32_t index, float out[4], uint32_t *out_color)
{
    extern ptrdiff_t g_xbox_mem_offset;
    uint32_t fmt = g_pg.attr_fmt[slot];
    uint32_t type = fmt & 0xF;
    uint32_t count = (fmt >> 4) & 0xF;
    uint32_t stride = fmt >> 8;
    uint32_t base = g_pg.attr_off[slot];
    uint32_t addr;
    const uint8_t *p;
    uint32_t c;

    if (count == 0 || base == 0 || base >= 0x08000000u)
        return 0;
    addr = base + index * stride;
    if (addr + 16u > 0x08000000u)
        return 0;
    p = (const uint8_t *)((uintptr_t)addr + g_xbox_mem_offset);

    out[0] = out[1] = out[2] = 0.0f;
    out[3] = 1.0f;

    switch (type) {
    case 2:   /* float32 */
        for (c = 0; c < count && c < 4; c++) {
            float f;
            memcpy(&f, p + c * 4, 4);
            out[c] = f;
        }
        return 1;
    case 0:   /* normalised ubyte, D3D (BGRA) order -- a colour */
        if (out_color) {
            memcpy(&c, p, 4);
            *out_color = c;
        }
        for (c = 0; c < count && c < 4; c++)
            out[c] = (float)p[c] * (1.0f / 255.0f);
        return 1;
    case 4:   /* normalised ubyte, OGL (RGBA) order */
        if (out_color)
            *out_color = ((uint32_t)p[3] << 24) | ((uint32_t)p[0] << 16) |
                         ((uint32_t)p[1] << 8)  |  (uint32_t)p[2];
        for (c = 0; c < count && c < 4; c++)
            out[c] = (float)p[c] * (1.0f / 255.0f);
        return 1;
    case 1: { /* normalised signed short */
        for (c = 0; c < count && c < 4; c++) {
            int16_t v;
            memcpy(&v, p + c * 2, 2);
            out[c] = (float)v * (1.0f / 32767.0f);
        }
        return 1;
    }
    case 5: { /* signed short, unscaled */
        for (c = 0; c < count && c < 4; c++) {
            int16_t v;
            memcpy(&v, p + c * 2, 2);
            out[c] = (float)v;
        }
        return 1;
    }
    default:
        return 0;
    }
}

/* Object space -> screen space for the fixed-function path.
 *
 * The game feeds these draws through fixed-function T&L, so the hardware
 * applies the composite matrix, then the perspective divide, then the
 * viewport. Reproduce that here and hand the result to the D3D8 layer as
 * pre-transformed XYZRHW, which is what the rest of this path expects. */
static void nv_transform_clip(const float in[4], OutputVertex *v,
                              int apply_composite);

static void nv_transform_position(const float in[4], OutputVertex *v)
{
    nv_transform_clip(in, v, g_pg.composite_seen);
}

/* Clip space -> screen space.
 *
 * `apply_composite` selects the fixed-function path (multiply by the composite
 * matrix first); the transform-program path passes 0 because the program has
 * already produced clip-space coordinates in o[0]. */
static void nv_transform_clip(const float in[4], OutputVertex *v,
                              int apply_composite)
{
    float c[4];
    float w, inv;
    float sx, sy, sz, ox, oy, oz;
    int i;

    if (apply_composite) {
        /* NV2A convention: SET_COMPOSITE_MATRIX row i holds the coefficients
         * of output component i (the D3D runtime uploads the row-vector
         * matrix transposed), so c[i] = dot(in, row i). DOA3's row 3 is the
         * camera forward axis plus distance -- w = view-space z -- which
         * only reads correctly this way round; dotting the columns instead
         * put the 2^24 z-scale into w and collapsed every draw to a point. */
        for (i = 0; i < 4; i++)
            c[i] = in[0] * g_pg.composite[i * 4 + 0] +
                   in[1] * g_pg.composite[i * 4 + 1] +
                   in[2] * g_pg.composite[i * 4 + 2] +
                   in[3] * g_pg.composite[i * 4 + 3];
    } else {
        c[0] = in[0]; c[1] = in[1]; c[2] = in[2]; c[3] = in[3];
    }

    w = c[3];
    inv = (w != 0.0f) ? (1.0f / w) : 1.0f;

    if (apply_composite) {
        /* Fixed-function path. The Xbox D3D runtime folds the viewport
         * (w/2, -h/2, x0+w/2, y0+h/2 and the z-buffer range) into the
         * composite matrix itself -- DOA3's [MATMUL] shows proj x viewport
         * being multiplied before upload -- so c.xy/w is already the pixel
         * position and c.z/w is already in z-buffer units. Only z needs
         * normalising to D3D's [0,1], by the zeta format's range.
         *
         * SET_VIEWPORT_SCALE/OFFSET are deliberately NOT consulted here.
         * They are the transform constants c[58]/c[59], which the fixed
         * pipeline never reads, and DOA3 overwrites them mid-scene (zeros,
         * then unit vectors). Dividing z by scale.z = 0 made every vertex
         * z = inf, and the "no viewport" fallback below rescaled pixel
         * coordinates as NDC (x ~ 340,000): that was the black screen after
         * the title showcase reload. */
        float zrange = (((g_pg.surface_fmt >> 4) & 0xF) == 1) ? 65535.0f : 16777215.0f;
        /* The composite carries the viewport's SCALE but not its ORIGIN: the
         * device's projection-viewport matrix (dev+0x5A0) has m03 = m13 = 0,
         * verified identical in cxbx. NV097_SET_VIEWPORT_OFFSET supplies the
         * origin, and ignoring it drew character select's portrait relative to
         * the surface instead of its window -- measured 96 surface units left
         * and 146 up, against a portrait viewport origin of (94,154) and an
         * offset register reading (95,155). Scale was already correct: the
         * face measures 0.380 of the window in both the port and cxbx.
         *
         * Guarded, because DOA3 overwrites these registers mid-scene with
         * zeros and unit vectors -- only a plausible on-surface origin is
         * applied, and (0,0) costs nothing. */
        {   float ox = g_pg.vp_offset[0], oy = g_pg.vp_offset[1];
            unsigned sw = (g_pg.surface_clip_h >> 16) & 0xFFFF;
            unsigned sh = (g_pg.surface_clip_v >> 16) & 0xFFFF;
            if (!(ox >= 0.0f && oy >= 0.0f && sw && sh &&
                  ox < (float)sw && oy < (float)sh)) { ox = 0.0f; oy = 0.0f; }
            v->x   = c[0] * inv + ox;
            v->y   = c[1] * inv + oy;
        }
        v->z   = (c[2] * inv) / zrange;
        v->rhw = inv;
        return;
    }

    sx = g_pg.vp_scale[0]; sy = g_pg.vp_scale[1]; sz = g_pg.vp_scale[2];
    ox = g_pg.vp_offset[0]; oy = g_pg.vp_offset[1]; oz = g_pg.vp_offset[2];
    if (sx == 0.0f && sy == 0.0f) {
        /* No viewport programmed: treat the output as NDC over the full
         * surface, as before. */
        v->x   = c[0] * inv * 320.0f + 320.0f;
        v->y   = c[1] * inv * -240.0f + 240.0f;
        v->z   = c[2] * inv;
        v->rhw = inv;
        return;
    }

    /* The Xbox D3D runtime folds the viewport (w/2, -h/2, x0+w/2, y0+h/2,
     * and the 2^24-1 z range) into the composite matrix itself -- DOA3's
     * [MATMUL] shows proj x viewport being multiplied before upload -- so the
     * transform output divided by w is already the screen position. The
     * SET_VIEWPORT_SCALE/OFFSET registers describe that mapping for the
     * hardware's clipper; applying them again scaled everything by another
     * 360x. Only z still needs normalising from the viewport z range to
     * D3D's [0,1]. */
    (void)ox; (void)oy; (void)oz; (void)sx; (void)sy;
    v->x   = c[0] * inv;
    v->y   = c[1] * inv;
    v->z   = (sz != 0.0f) ? (c[2] * inv) / sz : c[2] * inv;
    v->rhw = inv;
}

/* Build one OutputVertex from the bound vertex arrays. */
/* DOA3 DIAG: did the transform-program path actually run for the last vertex,
 * and what did it produce? Reported on the [PG-ARRAY] line. */
int   g_vp_used, g_vpn;
float g_mv[16];

static uint64_t live_renderer_epoch(void *context)
{
    (void)context;
    return g_pg_owner==GetCurrentThreadId() && g_pg_host.initialized && !g_pg.in_draw ?
        g_pg_checkpoint_generation:0;
}
static void live_renderer_invalidate(void *context)
{
    (void)context;
    pgraph_d3d11_invalidate_guest_uploads();
}
int pgraph_d3d11_rollback_snapshot_source(Nv2aRendererCheckpointSource *out)
{
    D3D8BoundaryProbe probe;
    if (!out) return 0;
    memset(out,0,sizeof(*out));
    d3d8_pipeline_probe(g_pg_owner,&probe);
    if (!(probe.flags&D3D8_PROBE_OWNER) && g_pg.in_draw) probe.flags|=D3D8_PROBE_BATCH;
    fprintf(stderr,"[ROLLBACK-RENDER] capture boundary: flags=%u images=%u image_bytes=%llu\n",
        probe.flags,probe.image_count,(unsigned long long)probe.image_bytes);
    if (probe.flags || !live_renderer_epoch(NULL)) return 0;
    *out=(Nv2aRendererCheckpointSource){&g_pg,&g_pg_aux,g_mv,NULL,
        live_renderer_epoch,live_renderer_invalidate};
    {   extern void (*g_nv2a_full_load_targets)(void);
        extern void pgraph_d3d11_full_load_targets(void);
        g_nv2a_full_load_targets = pgraph_d3d11_full_load_targets; }
    return 1;
}
float g_vp_in0[4], g_vp_out0[4], g_fix_in0[4];
float g_vp_d0[4], g_vp_t0[4], g_vpbb[8];

/* Is the fixed-function composite matrix something we could actually transform
 * with? An unset or all-zero matrix maps every vertex onto the viewport
 * centre, which is never what the game meant. */
static int nv_composite_usable(void)
{
    int i;
    if (!g_pg.composite_seen)
        return 0;
    for (i = 0; i < 16; i++)
        if (g_pg.composite[i] != 0.0f)
            return 1;
    return 0;
}

static uint32_t nv_pack_color(const float c[4])
{
    int a = (int)(c[3] * 255.0f + 0.5f);
    int r = (int)(c[0] * 255.0f + 0.5f);
    int g = (int)(c[1] * 255.0f + 0.5f);
    int b = (int)(c[2] * 255.0f + 0.5f);
    if (a < 0) a = 0; if (a > 255) a = 255;
    if (r < 0) r = 0; if (r > 255) r = 255;
    if (g < 0) g = 0; if (g > 255) g = 255;
    if (b < 0) b = 0; if (b > 255) b = 255;
    return ((uint32_t)a << 24) | ((uint32_t)r << 16) |
           ((uint32_t)g << 8)  |  (uint32_t)b;
}

/* Fixed-function vertex lighting (NV2A / Xbox D3D8 fixed pipeline).
 *
 * The runtime uploads light directions/positions already in eye space and
 * folds the material colours into the per-light colours. Eye-space position
 * and normal come from the model-view matrix (wire row i = coefficients of
 * output i, the same convention as the composite). DOA3's world matrices are
 * rigid (|row| = 1 in every model-view matrix the game uploads), so the normal can use the same
 * rows as the position. Output: D0 = clamp(sceneAmbient + emission +
 * sum_i att_i * (amb_i + dif_i * max(0, N.L_i))), alpha = material alpha.
 * Specular (D1) is not produced yet. */
/* Per-batch fixed-function context.
 *
 * Every input below is GPU state, which cannot change between BEGIN and END,
 * so it is evaluated once per batch instead of once (or three times) per
 * vertex: nv_composite_usable() scans the matrix, and every lit vertex used to
 * re-normalise every directional light. Same operations in the same order on
 * the same inputs, so every output bit is what the per-vertex code produced. */
typedef struct {
    int      composite_ok;   /* nv_composite_usable() */
    int      run_program;    /* take the transform-program path */
    int      lit;            /* fixed-function lighting with at least one light */
    int      ambient_only;   /* lighting on, every light off: ambient + emission */
    uint32_t ltype[4];       /* 0 off, 1 directional, 2 local, 3 spot */
    float    dir_n[4][3];    /* directional lights, normalised */
    int      has_local;      /* any local/spot light: eye-space P is needed */
} NvBatchCtx;

static void nv_batch_ctx_init(NvBatchCtx *c)
{
    int i;
    c->composite_ok = nv_composite_usable();
    c->run_program  = g_pg.vp.have_program &&
                      ((g_pg.xform_mode & 3) == 2 || !c->composite_ok);
    c->lit          = g_pg.lighting && (g_pg.light_mask & 0xFF) && c->composite_ok;
    c->ambient_only = g_pg.lighting && !(g_pg.light_mask & 0xFF) &&
                      !g_pg.color_material && c->composite_ok;
    c->has_local = 0;
    for (i = 0; i < 4; i++) {
        c->ltype[i] = (g_pg.light_mask >> (2 * i)) & 3;
        if (c->ltype[i] == 1) {
            float L[3], len;
            L[0] = g_pg.light[i].dir[0]; L[1] = g_pg.light[i].dir[1]; L[2] = g_pg.light[i].dir[2];
            len = sqrtf(L[0] * L[0] + L[1] * L[1] + L[2] * L[2]);
            if (len > 1e-12f) { L[0] /= len; L[1] /= len; L[2] /= len; }
            c->dir_n[i][0] = L[0]; c->dir_n[i][1] = L[1]; c->dir_n[i][2] = L[2];
        } else if (c->ltype[i] >= 2) {
            c->has_local = 1;
        }
    }
}

static uint32_t nv_light_vertex(const float pos[4], const float nrm[3],
                                const NvBatchCtx *ctx)
{
    const float *mv = g_mv;
    float P[3], N[3], col[3], len;
    int i, k;
    /* The eye-space position only feeds local and spot lights. */
    if (ctx->has_local)
        for (i = 0; i < 3; i++)
            P[i] = pos[0] * mv[i * 4 + 0] + pos[1] * mv[i * 4 + 1] + pos[2] * mv[i * 4 + 2] + mv[i * 4 + 3];
    for (i = 0; i < 3; i++)
        N[i] = nrm[0] * mv[i * 4 + 0] + nrm[1] * mv[i * 4 + 1] + nrm[2] * mv[i * 4 + 2];
    len = sqrtf(N[0] * N[0] + N[1] * N[1] + N[2] * N[2]);
    if (len > 1e-12f) { N[0] /= len; N[1] /= len; N[2] /= len; }
    for (k = 0; k < 3; k++) col[k] = g_pg.scene_ambient[k] + g_pg.emission[k];
    for (i = 0; i < 4; i++) {
        uint32_t type = ctx->ltype[i];
        float L[3], att = 1.0f, ndotl;
        if (!type) continue;
        if (type == 1) {
            L[0] = ctx->dir_n[i][0]; L[1] = ctx->dir_n[i][1]; L[2] = ctx->dir_n[i][2];
        } else {
            float d;
            L[0] = g_pg.light[i].pos[0] - P[0]; L[1] = g_pg.light[i].pos[1] - P[1]; L[2] = g_pg.light[i].pos[2] - P[2];
            d = sqrtf(L[0] * L[0] + L[1] * L[1] + L[2] * L[2]);
            if (d <= 1e-12f) continue;
            L[0] /= d; L[1] /= d; L[2] /= d;
            {   float a0 = g_pg.light[i].att[0], a1 = g_pg.light[i].att[1], a2 = g_pg.light[i].att[2];
                float den = a0 + a1 * d + a2 * d * d;
                att = (den > 1e-12f) ? 1.0f / den : 1.0f; }
            if (g_pg.light[i].range > 0.0f && d > g_pg.light[i].range) att = 0.0f;
            if (type == 3) {
                /* NV2A spot cone (xemu vsh-ff, after US6417851B1): s = dot(spot
                 * direction, L) + w, then (s + L) / (M s + N) from the falloff. */
                const float *sd = g_pg.light[i].spot_dir, *sf = g_pg.light[i].spot_fall;
                float s = sd[0] * L[0] + sd[1] * L[1] + sd[2] * L[2] + sd[3];
                if (s <= 0.0f) att = 0.0f;
                else if (s < 1.0f) {
                    float f = 0.0f;
                    if (s > -sf[0]) {
                        float den2 = sf[1] * s + sf[2];
                        if (den2 == 0.0f) f = 1.0f;
                        else if (den2 > 0.0f) { f = (s + sf[0]) / den2; f = f < 0.0f ? 0.0f : (f > 1.0f ? 1.0f : f); }
                    }
                    att *= f;
                }
            }
        }
        ndotl = N[0] * L[0] + N[1] * L[1] + N[2] * L[2];
        if (ndotl < 0.0f) ndotl = 0.0f;
        for (k = 0; k < 3; k++)
            col[k] += att * (g_pg.light[i].amb[k] + g_pg.light[i].dif[k] * ndotl);
    }
    {   float c4[4] = { col[0], col[1], col[2], g_pg.material_alpha };
        return nv_pack_color(c4);
    }
}

/* Transform-program inputs for one vertex. Unwritten input registers read as
 * (0,0,0,1) on hardware; registers the program never reads are left at that
 * and not fetched (their values cannot reach any output). */
static void nv_vp_fetch_inputs(uint32_t index, float in[NV2A_VP_NUM_INPUT][4], uint32_t mask)
{
    int s;
    for (s = 0; s < NV2A_VP_NUM_INPUT; s++) {
        in[s][0] = in[s][1] = in[s][2] = 0.0f;
        in[s][3] = 1.0f;
        if (mask & (1u << s))
            nv_fetch_attr(s, index, in[s], NULL);
    }
}

/* Transform-program results for a whole array batch, computed up front by
 * nv2a_vp_execute_batch (one instruction across many vertices) instead of
 * one vertex at a time. Keyed like the vertex-reuse table: index - lo. */
#define NV_VREUSE_N 65536
static struct {
    int       active;
    uint32_t  lo, gen;
    uint32_t  stamp[NV_VREUSE_N], slot[NV_VREUSE_N];
    float   (*in)[NV2A_VP_NUM_INPUT][4];
    float   (*out)[NV2A_VP_NUM_OUTPUT][4];
    uint32_t  cap;
} s_vppre;
LONGLONG g_doa3_vpt[3];   /* CPU array draws: program prepass, vertex build */
unsigned g_doa3_vpt_n, g_doa3_vpt_verts;
static int s_cpu_array_draw;   /* this draw was built on the CPU */

static void nv_vp_prepass(const uint32_t *idx, uint32_t n)
{
    uint32_t i, lo = 0xFFFFFFFFu, hi = 0, u = 0, mask;
    s_vppre.active = 0;
    for (i = 0; i < n; i++) {
        if (idx[i] < lo) lo = idx[i];
        if (idx[i] > hi) hi = idx[i];
    }
    if (n == 0 || hi - lo >= NV_VREUSE_N) return;
    if (s_vppre.cap < n) {
        void *a = realloc(s_vppre.in, (size_t)n * sizeof *s_vppre.in);
        if (!a) return;
        s_vppre.in = a;
        a = realloc(s_vppre.out, (size_t)n * sizeof *s_vppre.out);
        if (!a) return;
        s_vppre.out = a;
        s_vppre.cap = n;
    }
    if (++s_vppre.gen == 0) { memset(s_vppre.stamp, 0, sizeof s_vppre.stamp); s_vppre.gen = 1; }
    mask = nv2a_vp_input_mask(&g_pg.vp);
    for (i = 0; i < n; i++) {
        uint32_t d = idx[i] - lo;
        if (s_vppre.stamp[d] == s_vppre.gen) continue;
        s_vppre.stamp[d] = s_vppre.gen;
        s_vppre.slot[d] = u;
        nv_vp_fetch_inputs(idx[i], s_vppre.in[u], mask);
        u++;
    }
    s_vppre.lo = lo;
    if (nv2a_vp_execute_batch(&g_pg.vp, u, (const float (*)[NV2A_VP_NUM_INPUT][4])s_vppre.in, s_vppre.out))
        s_vppre.active = 1;
    g_doa3_vpt_verts += u;
}

static void nv_build_array_vertex(uint32_t index, OutputVertex *v,
                                  const NvBatchCtx *ctx)
{
    float pos[4], tex[4], col[4], nrm[4];
    uint32_t colour = 0xFFFFFFFFu;

    memset(v, 0, sizeof(*v));
    v->color = 0xFFFFFFFFu;
    v->rhw = 1.0f;

    /* MODE_PROGRAM: attribute 0 is an object-space position that only becomes
     * clip space after the uploaded transform program runs. DOA3 draws every
     * post-movie screen this way. Treating those positions as fixed-function
     * input multiplied them by a composite matrix the game never set, which
     * collapsed every batch onto the viewport centre -- ~500 draws a frame,
     * all degenerate, and a black window.
     *
     * The mode bit alone is not a reliable selector here: the pushbuffer
     * carries SET_TRANSFORM_EXECUTION_MODE = FIXED for many of these draws
     * while every piece of fixed-function transform state it also carries is
     * zero -- the composite matrix streams in as 16 zero dwords and the
     * viewport scale as (0, -0, 0, 0). A zero matrix cannot be a real
     * transform, so when the game has a program loaded and has given the
     * fixed pipeline nothing to work with, run the program. */
    if (ctx->run_program) {
        float in_buf[NV2A_VP_NUM_INPUT][4];
        float out_buf[NV2A_VP_NUM_OUTPUT][4];
        float (*in)[4] = in_buf;
        float (*out)[4] = out_buf;
        int ran;
        if (s_vppre.active && index - s_vppre.lo < NV_VREUSE_N &&
            s_vppre.stamp[index - s_vppre.lo] == s_vppre.gen) {
            /* Already run for the whole batch by nv_vp_prepass. */
            uint32_t slot = s_vppre.slot[index - s_vppre.lo];
            in = s_vppre.in[slot];
            out = s_vppre.out[slot];
            ran = 1;
        } else {
            nv_vp_fetch_inputs(index, in_buf, nv2a_vp_input_mask(&g_pg.vp));
            ran = nv2a_vp_execute(&g_pg.vp, (const float (*)[4])in_buf, out_buf);
        }
        if (ran) {
            {   /* Raw program output, accumulated over the batch: the only
                 * way to tell screen space from clip space is the range of
                 * o[0] across a whole draw. */
                extern int g_vp_used, g_vpn;
                extern float g_vp_in0[4], g_vp_out0[4], g_vp_d0[4], g_vp_t0[4];
                extern float g_vpbb[8];
                const float *o = out[NV2A_VP_OUT_POS];
                int k;
                g_vp_used = 1;
                if (g_vpn == 0) {
                    for (k = 0; k < 4; k++) { g_vpbb[k*2] = g_vpbb[k*2+1] = o[k]; }
                    memcpy(g_vp_in0, in[0], sizeof g_vp_in0);
                    memcpy(g_vp_out0, o, sizeof g_vp_out0);
                    memcpy(g_vp_d0, out[NV2A_VP_OUT_D0], sizeof g_vp_d0);
                    memcpy(g_vp_t0, out[NV2A_VP_OUT_T0], sizeof g_vp_t0);
                } else {
                    for (k = 0; k < 4; k++) {
                        if (o[k] < g_vpbb[k*2])   g_vpbb[k*2]   = o[k];
                        if (o[k] > g_vpbb[k*2+1]) g_vpbb[k*2+1] = o[k];
                    }
                }
                g_vpn++;
            }
            /* A transform program writes o[0] already in screen space with
             * 1/w in o[0].w -- the Xbox D3D8 runtime folds the viewport
             * transform into the program through c[-38]/c[-37], which is why
             * the hardware viewport registers arrive as (0, -0, 0, 0). That is
             * exactly D3D's XYZRHW, so hand it straight through instead of
             * running the fixed-function viewport transform over it. */
            v->x   = out[NV2A_VP_OUT_POS][0];
            v->y   = out[NV2A_VP_OUT_POS][1];
            /* Program output z is in the viewport's z range (the XDK epilogue
             * scales by c[-38].z = SET_VIEWPORT_SCALE.z = 2^24-1), exactly as
             * the fixed-function path's output; normalise it the same way. */
            v->z   = (g_pg.vp_scale[2] != 0.0f) ? out[NV2A_VP_OUT_POS][2] / g_pg.vp_scale[2] : out[NV2A_VP_OUT_POS][2];
            v->rhw = out[NV2A_VP_OUT_POS][3];
            /* Marker 0xAF: DOA2U's floor program (0x7AF4E0, lifted) writes
             * x, y, z divided but o[0].w = w itself, not 1/w: its epilogue
             * (rcc + mad with c[-38] / c[-37], instructions 11 and 13) is an
             * older XDK's and leaves o[0].w alone; instruction 12 clamps
             * T0's q at 0 (probed 2026-12-10: o[0].w equals q, the view
             * depth, at every vertex). Taken as rhw, the near-plane clipper rebuilt clip
             * space with W = 1/w and broke the triangles that reach the
             * camera (the user's "warps when close to a vertex"), and any
             * perspective-correct interpolation came out inverted. */
            if (g_pg.pos_w_clip) {
                float w = out[NV2A_VP_OUT_POS][3];
                v->rhw = (w > 1e-20f || w < -1e-20f) ? 1.0f / w : (w < 0.0f ? -1e20f : 1e20f);
            }
            v->color = nv_pack_color(out[NV2A_VP_OUT_D0]);
            v->u = out[NV2A_VP_OUT_T0][0];
            v->v = out[NV2A_VP_OUT_T0][1];
            v->u1 = out[NV2A_VP_OUT_T1][0];
            v->v1 = out[NV2A_VP_OUT_T1][1];
            if (((g_pg.shader_prog >> 5) & 0x1Fu) == 1u) {
                float q = out[NV2A_VP_OUT_T1][3];
                if (isfinite(q) && fabsf(q) > 1e-6f) { v->u1 /= q; v->v1 /= q; }
            }
            /* Stage 0 in 2D-projective mode samples (s/q, t/q). The ice cave's
             * and Azuchi's floors project the mirrored-scene render target
             * onto the floor this way (o[T0] = projected position, q = w);
             * taking s and t raw stretched the reflection into a shifted
             * second picture. Plain textures carry q = 1 and are unchanged.
             * The divide is per vertex: the floors are finely tessellated.
             * Marker 0xAF (stage 0 alone, T1 unused) keeps s, t undivided and
             * carries q in v1 to the near-plane clipper, which interpolates
             * it as it does s and t; the array draw divides after the clip
             * ("marker 0xAF: T0 divided after the clip"). Divided here, a vertex near or behind
             * the camera (q -> 0 or < 0) gave s/q huge or flipped, and the
             * clipper's new vertices took their texcoords from it: the
             * reflection warped where the camera came close to the floor. */
            /* q rides in T1 unless stage 1 is in use (the shimmer items'
             * mask on oT1: then q = w, divided by SV_Position.w; t0_proj 2) */
            /* 2026-12-20: with the mask on T1, s and t stay undivided too:
             * the combiners divide them by SV_Position.w per pixel. Divided
             * here as well, the Aquarium's dome sampled the frame at about
             * uv / w, a copy magnified w times from the top-left corner
             * (the user's "glass shimmer completely incorrect"). */
            if (g_pg.t0_screen && !g_pg.tex[1].enabled) v->v1 = out[NV2A_VP_OUT_T0][3];
            else if (g_pg.t0_screen) { /* t0_proj 2 */ }
            else if ((g_pg.shader_prog & 0x1Fu) == 1u) {
                float q = out[NV2A_VP_OUT_T0][3];

                if (q == q && (q > 1e-6f || q < -1e-6f) && q != 1.0f) { v->u /= q; v->v /= q; }
            }
            return;
        }
    }
    { extern int g_vp_used; g_vp_used = 0; }

    if (nv_fetch_attr(0, index, pos, NULL)) {
        {   extern float g_fix_in0[4];
            memcpy(g_fix_in0, pos, sizeof g_fix_in0); }
        nv_transform_position(pos, v);
        /* Fixed-function lighting: only when the guest enabled it, has a
         * light on, and supplies normals; otherwise diffuse stays white as
         * before. */
        if (ctx->lit && nv_fetch_attr(2, index, nrm, NULL))
            v->color = nv_light_vertex(pos, nrm, ctx);
        /* Lighting on with every light off still lights: the NV2A outputs
         * scene ambient + emission with the material alpha. The beach's palm
         * shadow relies on it -- the fronds are drawn into the shadow surface
         * that way (ambient and emission 0) to get a black silhouette with
         * the texture's alpha. Left white, they rendered in the palm's own
         * green and the projected shadow showed green fronds. */
        else if (ctx->ambient_only) {
            float c4[4] = { g_pg.scene_ambient[0] + g_pg.emission[0],
                            g_pg.scene_ambient[1] + g_pg.emission[1],
                            g_pg.scene_ambient[2] + g_pg.emission[2],
                            g_pg.material_alpha };
            v->color = nv_pack_color(c4);
        }
    }
    if (nv_fetch_attr(3, index, col, &colour))
        v->color = colour;
    if (nv_fetch_attr(9, index, tex, NULL)) {
        v->u = tex[0];
        v->v = tex[1];
    }
}

/* Render state + texture binding shared by both submission paths.
 *
 * Factored out of submit_draw so the vertex-array path applies exactly the
 * same state; it previously existed only on the inline path. */
/* Does the draw in front of us have a texcoord attribute at all? An inline
 * vertex whose SET_VERTEX_DATA_ARRAY_FORMAT declares no texcoord slot cannot
 * be textured: DOA3's character-select panel borders, window backing quad and
 * background gradient are position+diffuse only (5 dwords), and binding the
 * stale dynamic texture for them sampled texel (0,0) and multiplied them away.
 * The array path leaves this set, so only the inline path can clear it. */
/* DOA3: 1 while submit_draw (the inline 2D path) is applying state. */
/* Stage 1 from the guest's texture-stage table when it is CURRENT x TFACTOR
 * with no texture of its own (the beach's palm shadow is 0x99FFFFFF, the
 * Kowloon street's additive wet-road sheen 0x23FFFFFF: a pink gradient blended
 * SRC_ALPHA/ONE whose alpha the factor scales to 14%). Without this stage the
 * sheen drew at full strength and the road went milky white. Colour and alpha
 * are honoured separately; any other stage-1 configuration (env maps, texture
 * args) is left to the existing single-stage rules, and the stage is switched
 * off for every other draw so nothing leaks. */
static void nv_apply_stage1_factor(IDirect3DDevice8 *dev)
{
    uint32_t cop = (g_pg.tss1_color >> 12) & 0x1F, ca1 = (g_pg.tss1_color >> 6) & 0x3F, ca2 = g_pg.tss1_color & 0x3F;
    uint32_t aop = (g_pg.tss1_alpha >> 12) & 0x1F, aa1 = (g_pg.tss1_alpha >> 6) & 0x3F, aa2 = g_pg.tss1_alpha & 0x3F;
#define NV_FACTOR_MOD(op, x, y) ((op) == 4 && ((((x) & 0xF) == 3 && ((y) & 0xF) == 1) || (((x) & 0xF) == 1 && ((y) & 0xF) == 3)))
    int cf = NV_FACTOR_MOD(cop, ca1, ca2), af = NV_FACTOR_MOD(aop, aa1, aa2);
    int keep_alpha = (aop == 1) || ((aop == 2 || aop == 3) && ((aop == 2 ? aa1 : aa2) & 0xF) == 1);
#undef NV_FACTOR_MOD
    if (!g_pg.tss1_valid || g_nv_draw_inline || !cf || !(af || keep_alpha)) {
        dev->lpVtbl->SetTextureStageState(dev, 1, 1 /*COLOROP*/, 1 /*DISABLE*/);
        return;
    }
    dev->lpVtbl->SetRenderState(dev, D3DRS_TEXTUREFACTOR, (g_pg.tfactor_hi << 24) | g_pg.tfactor_lo);
    dev->lpVtbl->SetTexture(dev, 1, NULL);
    dev->lpVtbl->SetTextureStageState(dev, 1, 1 /*COLOROP*/,   4 /*MODULATE*/);
    dev->lpVtbl->SetTextureStageState(dev, 1, 2 /*COLORARG1*/, 1 /*CURRENT*/);
    dev->lpVtbl->SetTextureStageState(dev, 1, 3 /*COLORARG2*/, 3 /*TFACTOR*/);
    dev->lpVtbl->SetTextureStageState(dev, 1, 4 /*ALPHAOP*/,   af ? 4 /*MODULATE*/ : 1 /*DISABLE: keep current*/);
    dev->lpVtbl->SetTextureStageState(dev, 1, 5 /*ALPHAARG1*/, 1 /*CURRENT*/);
    dev->lpVtbl->SetTextureStageState(dev, 1, 6 /*ALPHAARG2*/, 3 /*TFACTOR*/);
}

/* Colour surfaces that are the frame buffer (both flip buffers), recorded by
 * nv_sync_render_target. A draw sampling one of them reads the frame on
 * screen -- the previous presented frame. */
static int nv_samples_framebuffer(uint32_t tex_off)
{
    int k;
    tex_off &= 0x07FFFFFFu;
    if (!tex_off) return 0;
    if (g_pg_surf_coff && tex_off == (g_pg_surf_coff & 0x07FFFFFFu)) return 1;
    for (k = 0; k < g_fb_offs_n; k++) if (g_fb_offs[k] == tex_off) return 1;
    return 0;
}
/* What the draw-state code needs to know about the batch's vertices, and
 * the vertex edits it asks for in return. The CPU path fills the summary
 * from its finished out[] and applies the post-ops to it; the GPU path
 * derives the summary from the batch's inputs and hands the post-ops to the
 * vertex shader as constants. */
typedef struct {
    int   all_zero;          /* every vertex colour is 0x00000000 */
    float max_u, max_v;      /* largest texcoord in the batch */
} NvDrawSummary;
typedef struct {
    int      fold;           /* multiply every colour by fold_factor, (c*f+127)/255 per channel */
    uint32_t fold_factor;
    float    uv_div_w, uv_div_h;   /* divide every texcoord by these (0 = none) */
} NvPostOps;

/* Raw value of every NV097 method last written (index = method >> 2). */
#define NVREG(m) g_nvreg[(m) >> 2]

static int nv_use_vertex_diffuse(int all_zero)
{
    if (!all_zero) return 1;
    /* A zero RGBA value is a real, transparent colour in the HUD's
     * TEX0 * primary-colour program. The timer shadow starts its fade at
     * 00000000; treating that as a missing diffuse selected the opaque
     * texture instead. Keep the fallback for other, combiner-sourced draws
     * until their colour pipeline is translated explicitly.
     * The final combiner's D input is spare0 (0x0C) at round start and
     * spare0 + specular (0x0E) in some Story intros (Christie vs Bayman,
     * Fight 3); these 2D draws carry no specular, so both are TEX0 * V0. */
    return g_nv_draw_inline && (NVREG(0x1E60) & 0xFFu) == 1 &&
           NVREG(0x0AC0) == 0x08040000u &&
           NVREG(0x0260) == 0x18140000u &&
           NVREG(0x1E40) == 0x00000C00u &&
           NVREG(0x0AA0) == 0x00000C00u &&
           (NVREG(0x0288) == 0x0000000Cu || NVREG(0x0288) == 0x0000000Eu) &&
           NVREG(0x028C) == 0x00001C80u;
}

static void nv_apply_polygon_offset(void)
{
    unsigned gh = (g_pg.surface_clip_v >> 16) & 0xFFFF;
    extern UINT d3d8_GetTargetHeight(void);
    unsigned bh = d3d8_GetTargetHeight();   /* the target drawn into: an offscreen one has its own size */
    /* The supported polygon path uses solid fill. Polygon offset does not
     * apply to independent point/line primitives (modes 1..4), even when
     * points are expanded to host triangles. Debug wireframe keeps the
     * source polygon's offset. */
    int enabled = g_pg.draw_mode >= 5 && g_pg.draw_mode <= 10 &&
                  NVREG(NV097_SET_POLY_OFFSET_FILL_ENABLE) != 0;
    d3d8_SetPolygonOffset(enabled,
        u2f(NVREG(NV097_SET_POLYGON_OFFSET_SCALE_FACTOR)),
        u2f(NVREG(NV097_SET_POLYGON_OFFSET_BIAS)),
        ((g_pg.surface_fmt >> 4) & 0xF) == 1,
        gh && bh ? (float)bh / (float)gh : 1.0f);
}

static void nv_apply_draw_state(IDirect3DDevice8 *dev, const NvDrawSummary *sum,
                                NvPostOps *post)
{
    nv_apply_stage1_factor(dev);
    int use_vertex_diffuse = nv_use_vertex_diffuse(sum->all_zero);

    /* Alpha blending stays on for the 2D menu path. Depth follows the
     * guest: DOA3's 3D screens draw with SET_DEPTH_TEST_ENABLE and rely on
     * the z-buffer for ordering -- with the test forced off, whatever the
     * camera-facing stage wall drawn last covered the characters and the
     * frame went black seconds after the title appeared. The XYZRHW z is the
     * transformed z/w in [0,1], so the compat layer's depth buffer works. */
    dev->lpVtbl->SetRenderState(dev, D3DRS_ZENABLE, g_pg.depth_test ? TRUE : FALSE);
    dev->lpVtbl->SetRenderState(dev, D3DRS_ZWRITEENABLE, g_pg.depth_mask ? TRUE : FALSE);
    nv_apply_polygon_offset();
    {
        DWORD zf = (g_pg.depth_func >= 0x200 && g_pg.depth_func <= 0x207)
                 ? (g_pg.depth_func - 0x200) + 1 : 4 /*LESSEQUAL*/;
        dev->lpVtbl->SetRenderState(dev, D3DRS_ZFUNC, zf);
        
    }
    dev->lpVtbl->SetRenderState(dev, D3DRS_LIGHTING, FALSE);
    {   /* Fog. Only the GPU fixed-function path computes a per-vertex factor;
         * every other path emits fog = 1, which this leaves untouched. The
         * NV2A colour is ABGR, D3D's ARGB. */
        uint32_t fc = g_pg.fog_color;
        dev->lpVtbl->SetRenderState(dev, D3DRS_FOGENABLE, g_pg.fog_enable ? TRUE : FALSE);
        dev->lpVtbl->SetRenderState(dev, D3DRS_FOGCOLOR,
            (fc & 0xFF00FF00u) | ((fc & 0xFFu) << 16) | ((fc >> 16) & 0xFFu));
    }
    /* Face culling. D3DCULL names the screen winding to discard, so the
     * mapping depends on which winding the game calls front-facing. Culling
     * both faces has no D3D equivalent, so that degenerates to no culling
     * rather than to guessing. */
    {
        DWORD cm = 1 /*NONE*/;
        if (g_pg.cull_enable && g_pg.cull_face != 0x408 && g_pg.draw_mode != 1 /* points never cull */) {
            int front_cw = (g_pg.front_face == 0x900);
            int cull_front = (g_pg.cull_face == 0x404);
            /* front CW: front faces are CW, so culling front discards CW */
            cm = (front_cw == cull_front) ? 2 /*CW*/ : 3 /*CCW*/;
        }
        dev->lpVtbl->SetRenderState(dev, D3DRS_CULLMODE, cm);
        
    }

    /* Stencil. */
    {
        DWORD sf = (g_pg.stencil_func >= 0x200 && g_pg.stencil_func <= 0x207)
                 ? (g_pg.stencil_func - 0x200) + 1 : 8 /*ALWAYS*/;
        {   /* Stencil shadows build their volume with colour writes off
             * (half the shadow draws); unapplied, the volume rasterised. */
            uint32_t cm = g_pg.color_mask;
            DWORD cwe = 0;
            if (cm & NV097_SET_COLOR_MASK_RED_WRITE_ENABLE)   cwe |= 1;
            if (cm & NV097_SET_COLOR_MASK_GREEN_WRITE_ENABLE) cwe |= 2;
            if (cm & NV097_SET_COLOR_MASK_BLUE_WRITE_ENABLE)  cwe |= 4;
            if (cm & NV097_SET_COLOR_MASK_ALPHA_WRITE_ENABLE) cwe |= 8;
            dev->lpVtbl->SetRenderState(dev, D3DRS_COLORWRITEENABLE, cwe);
        }
        dev->lpVtbl->SetRenderState(dev, D3DRS_STENCILENABLE, g_pg.stencil_enable ? TRUE : FALSE);
        dev->lpVtbl->SetRenderState(dev, D3DRS_STENCILFUNC, sf);
        dev->lpVtbl->SetRenderState(dev, D3DRS_STENCILREF, g_pg.stencil_ref & 0xFF);
        dev->lpVtbl->SetRenderState(dev, D3DRS_STENCILMASK, g_pg.stencil_func_mask & 0xFF);
        dev->lpVtbl->SetRenderState(dev, D3DRS_STENCILWRITEMASK, g_pg.stencil_mask & 0xFF);
        dev->lpVtbl->SetRenderState(dev, D3DRS_STENCILFAIL, nv_d3d_stencil_op(g_pg.stencil_fail));
        dev->lpVtbl->SetRenderState(dev, D3DRS_STENCILZFAIL, nv_d3d_stencil_op(g_pg.stencil_zfail));
        dev->lpVtbl->SetRenderState(dev, D3DRS_STENCILPASS, nv_d3d_stencil_op(g_pg.stencil_zpass));
        
    }
    /* Blending. This used to be forced on with SRCALPHA/INVSRCALPHA for every
     * draw while SET_BLEND_ENABLE/SFACTOR/DFACTOR were tracked and never read.
     * Measured on the title stage: the guest asks for blending OFF on ~65% of
     * its batches and uses two functions when it is on (SRCALPHA/INVSRCALPHA
     * and the additive SRCALPHA/ONE). Forcing it on made every opaque surface
     * depend on an alpha channel it was not written for, and rendered the
     * additive pass as an ordinary blend. */
    {
        DWORD sf = nv2a_blend_to_d3d(g_pg.blend_sfactor);
        DWORD df = nv2a_blend_to_d3d(g_pg.blend_dfactor);
        if (sf) g_pg_aux.blend_src_valid = sf;          /* a non-factor is parse garbage: keep the */
        if (df) g_pg_aux.blend_dst_valid = df;          /* last value the guest really programmed  */
        dev->lpVtbl->SetRenderState(dev, D3DRS_ALPHABLENDENABLE,
                                    g_pg.blend_enable ? TRUE : FALSE);
        dev->lpVtbl->SetRenderState(dev, D3DRS_SRCBLEND, g_pg_aux.blend_src_valid);
        dev->lpVtbl->SetRenderState(dev, D3DRS_DESTBLEND, g_pg_aux.blend_dst_valid);
        if (g_pg_aux.blend_src_valid >= D3DBLEND_BLENDFACTOR || g_pg_aux.blend_dst_valid >= D3DBLEND_BLENDFACTOR) {
            /* CONSTANT_ALPHA factors use the blend colour's alpha for every
             * channel, CONSTANT_COLOR its rgba. */
            extern void d3d8_SetBlendFactor(float r, float g, float b, float a);
            uint32_t c = g_pg_blend_color;
            float a = (float)((c >> 24) & 0xFF) / 255.0f;
            int alpha_only = g_pg.blend_sfactor == 0x8003 || g_pg.blend_sfactor == 0x8004 ||
                             g_pg.blend_dfactor == 0x8003 || g_pg.blend_dfactor == 0x8004;
            if (alpha_only) d3d8_SetBlendFactor(a, a, a, a);
            else d3d8_SetBlendFactor((float)((c >> 16) & 0xFF) / 255.0f,
                                     (float)((c >> 8) & 0xFF) / 255.0f,
                                     (float)(c & 0xFF) / 255.0f, a);
        }
        {   extern void d3d8_SetFighterMaskValue(float v);
            d3d8_SetFighterMaskValue(g_pg.fighter_draw ? 1.0f : 0.0f); }
    }

    /* Alpha test. DOA3 drives it hard -- SET_ALPHA_FUNC arrives ~785,000
     * times in a couple of minutes -- and without it the punch-through
     * texels of a DXT1 decal or foliage quad are drawn as opaque black
     * instead of being discarded. */
    {
        DWORD func = (g_pg.alpha_func >= 0x200 && g_pg.alpha_func <= 0x207)
                   ? (g_pg.alpha_func - 0x200) + 1 : 8 /*ALWAYS*/;
        dev->lpVtbl->SetRenderState(dev, D3DRS_ALPHATESTENABLE, g_pg.alpha_test ? TRUE : FALSE);
        dev->lpVtbl->SetRenderState(dev, D3DRS_ALPHAFUNC, func);
        dev->lpVtbl->SetRenderState(dev, D3DRS_ALPHAREF, g_pg.alpha_ref & 0xFF);
        
    }

    /* Set FVF for pre-transformed 2D with texture */
    dev->lpVtbl->SetVertexShader(dev, D3DFVF_XYZRHW | D3DFVF_DIFFUSE | D3DFVF_TEX1);

    /* Bind texture from Global.txd based on NV2A VRAM offset.
     * We match the push buffer's SET_TEXTURE_OFFSET value to known
     * Global.txd entries identified via xemu dimension/format matching. */
    if (g_textures_loaded) {
        /* Build lookup table on first use */
        if (!g_pg_host.texture_lookup_done) {
            g_pg_host.texture_lookup_done = 1;
            /* Dump all texture names+sizes for reference */
            for (int ti = 0; ti < g_global_txd.count; ti++) {
            }
        }

        /* Match NV2A VRAM offset → Global.txd name (from xemu analysis).
         * Offsets identified by capturing PGRAPH texture registers from xemu
         * and matching by texture dimension + format code. */
        IDirect3DTexture8 *tex = NULL;
        uint32_t vram_off = g_pg.tex[0].offset;
        switch (vram_off) {
            case 0x03C1ED00: tex = txd_find(&g_global_txd, "B3Logo"); break;      /* 256x64 A1R5G5B5 */
            case 0x03C24700: tex = txd_find(&g_global_txd, "bg"); break;           /* 64x32 DXT1 */
            case 0x03C24B80: tex = txd_find(&g_global_txd, "big_curve"); break;    /* 128x128 DXT5 */
            case 0x03C7BE00: tex = txd_find(&g_global_txd, "Buttons"); break;      /* 128x64 DXT5 */
            case 0x03C95700: tex = txd_find(&g_global_txd, "dpad"); break;          /* 32x16 DXT5 */
            case 0x03C95980: tex = txd_find(&g_global_txd, "FE"); break;            /* 32x32 DXT5 */
            case 0x03CA1A80: tex = txd_find(&g_global_txd, "small_curve"); break;   /* 32x32 DXT5 */
            case 0x03D57000: tex = txd_find(&g_global_txd, "box_curve"); break;     /* 32x32 DXT5 */
            case 0x03CB9200: tex = txd_find(&g_global_txd, "grid"); break;          /* 16x16 DXT1 */
            case 0x02EC0400:
                /* Render target / framebuffer texture — skip this draw entirely.
                 * In xemu this shows the looping background video; in our recomp
                 * the background is rendered separately. Drawing this as vertex-color
                 * produces a solid white quad that washes out everything. */
                dev->lpVtbl->EndScene(dev);
                g_pg.inline_count = 0;
                return;  /* Skip draw */
            case 0x021C4100:
                /* Font atlas — create from captured DXT5 data on first use */
                if (!g_pg_host.font_atlas) {
                    g_pg_host.font_atlas = create_dxt5_texture(dev,
                        FONT_ATLAS_WIDTH, FONT_ATLAS_HEIGHT,
                        font_atlas_dxt5, FONT_ATLAS_SIZE);
                }
                tex = g_pg_host.font_atlas;
                break;
            case 0: tex = NULL; break;  /* No texture set — vertex color only */
            default: tex = NULL; break; /* Unknown — render with vertex color only */
        }

        if (tex) {
            dev->lpVtbl->SetTexture(dev, 0, (IDirect3DBaseTexture8 *)tex);
            dev->lpVtbl->SetTextureStageState(dev, 0, 1 /*COLOROP*/, 4 /*MODULATE*/);
            dev->lpVtbl->SetTextureStageState(dev, 0, 2 /*COLORARG1*/, 2 /*TEXTURE*/);
            dev->lpVtbl->SetTextureStageState(dev, 0, 3 /*COLORARG2*/, 0 /*DIFFUSE*/);
            dev->lpVtbl->SetTextureStageState(dev, 0, 4 /*ALPHAOP*/, 4 /*MODULATE*/);
            dev->lpVtbl->SetTextureStageState(dev, 0, 5 /*ALPHAARG1*/, 2 /*TEXTURE*/);
            dev->lpVtbl->SetTextureStageState(dev, 0, 6 /*ALPHAARG2*/, 0 /*DIFFUSE*/);
            nv_apply_tex_address(dev, 0);
        } else {
            /* No texture — use vertex color only */
            dev->lpVtbl->SetTexture(dev, 0, NULL);
            dev->lpVtbl->SetTextureStageState(dev, 0, 1 /*COLOROP*/, 2 /*SELECTARG1*/);
            dev->lpVtbl->SetTextureStageState(dev, 0, 2 /*COLORARG1*/, 0 /*DIFFUSE*/);
            dev->lpVtbl->SetTextureStageState(dev, 0, 4 /*ALPHAOP*/, 2 /*SELECTARG1*/);
            dev->lpVtbl->SetTextureStageState(dev, 0, 5 /*ALPHAARG1*/, 0 /*DIFFUSE*/);
        }
    } else {
        /* DOA3 (no Global.txd): bind a dynamic texture built from the guest
         * memory the game pointed SET_TEXTURE_OFFSET at (the movie frame
         * surface, loading screens, etc.). Vertex-color-only when absent. */
        IDirect3DTexture8 *dtex;
        {   /* sub_0004E9A0 draws the shadows as SELECTARG1(D3DTA_TFACTOR),
             * no texture, factor = opacity << 24. Otherwise the stage keeps
             * the last draw's texture. Pure-alpha only: the fade quad also
             * disables the stage but colours from the diffuse. */
            uint32_t tf = g_pg.comb_factor0[0];
            uint32_t icw = NVREG(0x0AC0), k;
            int uses_factor = 0;
            /* 2026-12-23: only when the guest's combiner reads the factor
             * (constant 0, register 1, in any of stage 0's colour inputs).
             * The shadows' black factor stays set, and an untextured draw
             * after them that colours from the diffuse (Burai Zenin's rain)
             * came out solid black. */
            for (k = 0; k < 32u; k += 8u) uses_factor |= ((icw >> k) & 0xFu) == 1u;
            if (!g_pg.tex[0].enabled && (tf & 0x00FFFFFFu) == 0 && uses_factor &&
                tf != 0xFFFFFFFFu) {
                dev->lpVtbl->SetTexture(dev, 0, NULL);
                dev->lpVtbl->SetRenderState(dev, D3DRS_TEXTUREFACTOR, tf);
                dev->lpVtbl->SetTextureStageState(dev, 0, 1 /*COLOROP*/,   2 /*SELECTARG1*/);
                dev->lpVtbl->SetTextureStageState(dev, 0, 2 /*COLORARG1*/, 3 /*D3DTA_TFACTOR*/);
                dev->lpVtbl->SetTextureStageState(dev, 0, 4 /*ALPHAOP*/,   2 /*SELECTARG1*/);
                dev->lpVtbl->SetTextureStageState(dev, 0, 5 /*ALPHAARG1*/, 3 /*D3DTA_TFACTOR*/);
                return;
            }
        }
        {   /* A draw that samples a surface the game itself rendered into
             * reads the HOST target that owns that guest offset -- the floor's
             * reflection pass, the attract sequence's captured frames -- since
             * the guest memory behind it is never written. Matching on the key
             * matters: these surfaces used to share one host texture selected
             * by whichever was most recent, which handed a fullscreen quad the
             * reflection pass and drew the stage over the whole screen. */
            extern int d3d8_BindOffscreenTexture(uint32_t key, UINT stage);
            extern int d3d8_HasOffscreenTexture(uint32_t key);
            extern int d3d8_BindPrevFrame(UINT stage);
            /* Sampling a frame buffer (the Omega boss fight's after-image
             * effect reads the other flip buffer): the last presented host
             * frame, not the never-written guest memory behind it. */
            int samples_fb = nv_samples_framebuffer(g_pg.tex[0].offset);
            {   extern volatile int g_doa3_fbsample_seen;
                if (samples_fb && g_pg.tex[0].enabled) g_doa3_fbsample_seen = 1; }
            /* Only when stage 0 is enabled: a disabled stage keeps whatever
             * offset was last set. The main menu's dim overlay and black
             * header band are untextured draws whose stale offset is a
             * render target (0x01ADD400); binding it textured them with that
             * target's changing contents, so both blinked on and off. */
            /* A render target is never block-compressed or palettised. The
             * guest heap reuses addresses, so an ordinary DXT texture can sit
             * where an earlier scene rendered into a surface; Zack's Story
             * cutscene drew two 64x64 DXT1 textures (0x0190FC00, 0x0200FC00)
             * with a render left behind there an hour earlier. */
            uint32_t tcf = (g_pg.tex[0].format >> 8) & 0xFFu;
            int rt_format = tcf != 0x0Cu && tcf != 0x0Eu && tcf != 0x0Fu && tcf != 0x0Bu;
            if (g_pg.tex[0].enabled && g_pg.tex[0].offset &&
                (samples_fb || (rt_format && d3d8_HasOffscreenTexture(g_pg.tex[0].offset) &&
                                nv_rtsig_current(g_pg.tex[0].offset)))) {
                int use_diffuse = use_vertex_diffuse;
                if (samples_fb) {
                    /* The frame buffer is a linear (rect) surface, sampled
                     * with texel coordinates -- Omega's after-image pass
                     * reads it with u 0..720, v 0..480 into its 512x512
                     * buffer. The host copy is sampled 0..1. */
                    float tw, th;
                    if (sum->max_u > 1.5f || sum->max_v > 1.5f) {
                        tw = (float)(g_pg.tex[0].image_rect >> 16);
                        th = (float)(g_pg.tex[0].image_rect & 0xFFFF);
                        if (tw < 16.0f) tw = 720.0f;
                        if (th < 16.0f) th = 480.0f;
                        post->uv_div_w = tw;
                        post->uv_div_h = th;
                    }
                }
                /* A second combiner stage with no texture of its own scales
                 * the result by the combiner factor. The beach's palm shadow
                 * is drawn that way -- stage 1 = CURRENT x TFACTOR with
                 * TFACTOR 0x99FFFFFF, i.e. 60% opacity -- and without it every
                 * shadow landed on the sand as solid black. The texture stage
                 * below modulates by the diffuse, so folding the factor into
                 * the vertex colour gives the same product. */
                if (use_diffuse && (g_pg.comb_control & 0xFF) >= 2 && !g_pg.tex[1].enabled) {
                    post->fold = 1;
                    post->fold_factor = g_pg.comb_factor0[0];
                }
                if (!samples_fb) {
                    /* Diagnostics: a host target substituted for a texture
                     * long after the game last rendered into it -- the guest
                     * heap may have reused that address for an ordinary
                     * texture (suspected for the black Zack cutscene). */
                    extern int d3d8_OffscreenTextureAge(uint32_t key);
                    extern unsigned g_doa3_frames_presented;
                    static unsigned s_lines, s_key, s_at;
                    int age = d3d8_OffscreenTextureAge(g_pg.tex[0].offset);
                    if (age > 30 && s_lines < 200 &&
                        (s_key != g_pg.tex[0].offset || g_doa3_frames_presented - s_at >= 600)) {
                        s_lines++; s_key = g_pg.tex[0].offset; s_at = g_doa3_frames_presented;
                        fprintf(stderr, "[RTT] frame %u: draw samples surface %08X, whose host target was last rendered %d frames ago "
                                "(texture format %08X control0 %08X rect %08X)\n",
                                g_doa3_frames_presented, g_pg.tex[0].offset, age, g_pg.tex[0].format,
                                g_pg.tex[0].control0, g_pg.tex[0].image_rect);
                    }
                }
                dev->lpVtbl->SetTexture(dev, 0, NULL);
                if (samples_fb ? d3d8_BindPrevFrame(0)
                               : d3d8_BindOffscreenTexture(g_pg.tex[0].offset, 0)) {
                    dev->lpVtbl->SetTextureStageState(dev, 0, 1 /*COLOROP*/, use_diffuse ? 4 : 2);
                    dev->lpVtbl->SetTextureStageState(dev, 0, 2 /*COLORARG1*/, 2 /*TEXTURE*/);
                    dev->lpVtbl->SetTextureStageState(dev, 0, 3 /*COLORARG2*/, 0 /*DIFFUSE*/);
                    /* Alpha is texture x diffuse (the game's ALPHAOP is
                     * MODULATE). Taking the diffuse alone drew the beach's
                     * palm-shadow surface -- cleared to transparent black --
                     * as an opaque black block on the sand. */
                    dev->lpVtbl->SetTextureStageState(dev, 0, 4 /*ALPHAOP*/, use_diffuse ? 4 : 2);
                    dev->lpVtbl->SetTextureStageState(dev, 0, 5 /*ALPHAARG1*/, 2 /*TEXTURE*/);
                    dev->lpVtbl->SetTextureStageState(dev, 0, 6 /*ALPHAARG2*/, 0 /*DIFFUSE*/);
                    nv_apply_tex_address(dev, 0);
                    return;
                }
            }
        }
        dtex = get_dynamic_texture(dev);
        /* DOA3: a 2D draw whose texture stage is DISABLED is flat colour,
         * whatever its vertex layout carries. The fight UI submits its
         * health-bar fills, the pause menu's highlight bar and title box
         * and the button backings as 13-dword vertices (a texcoord slot
         * present) with the stage off; binding the previous draw's
         * texture here modulated every one of them away. Only rgb-black
         * quads survived, which is why the dark rows showed and the
         * coloured ones did not. The array (3D) path keeps its rule. */
        /* Stage 0 disabled by the guest: flat vertex colour on every path.
         * The 3D path used to keep the previously bound texture and
         * modulate the geometry by it; the console samples nothing there.
         * (The 2D path had this rule already, see the health bars above.) */
        if (!g_pg.tex[0].enabled) dtex = NULL;
        if (dtex) {
            /* DOA3 configures the pixel pipeline through the register
             * combiners, which this translator does not implement; it
             * substitutes the fixed-function equivalent. Modulating by the
             * diffuse register is only valid when the game actually supplies
             * one. DOA3 leaves vertex attribute 3 at zero for these draws and
             * sources colour from the combiners instead, so modulating turned
             * every textured pixel into transparent black -- the whole screen.
             * Preserve explicitly requested TEX0 * diffuse even when the
             * diffuse is transparent black (the HUD's initial fade). */
            int use_diffuse = use_vertex_diffuse;
            /* Does the bound image carry an alpha channel worth sampling? */
            int tex_has_alpha =
                (g_pg_host.dyn_fmt == (uint32_t)D3DFMT_LIN_A8R8G8B8 ||
                 g_pg_host.dyn_fmt == (uint32_t)D3DFMT_LIN_A1R5G5B5 ||
                 g_pg_host.dyn_fmt == (uint32_t)D3DFMT_LIN_A4R4G4B4 ||
                 g_pg_host.dyn_fmt == (uint32_t)D3DFMT_A8R8G8B8 ||
                 g_pg_host.dyn_fmt == (uint32_t)D3DFMT_A1R5G5B5 ||
                 g_pg_host.dyn_fmt == (uint32_t)D3DFMT_A4R4G4B4 ||
                 g_pg_host.dyn_fmt == (uint32_t)D3DFMT_A8 ||
                 g_pg_host.dyn_fmt == (uint32_t)D3DFMT_A8L8 ||
                 g_pg_host.dyn_fmt == (uint32_t)D3DFMT_DXT1 ||
                 g_pg_host.dyn_fmt == (uint32_t)D3DFMT_DXT3 ||
                 g_pg_host.dyn_fmt == (uint32_t)D3DFMT_DXT5);
            /* An alpha-only image carries no colour: A8 samples as
             * (0,0,0,A). The glyph atlas the in-scene dialogue is drawn from
             * is one of these -- 128x128 A8, one quad per character, diffuse
             * 0xFFFFFF with the fade in the alpha byte -- so modulating the
             * texture's RGB into it painted every letter black with the
             * right shape. The colour has to come from the diffuse, and only
             * the alpha from the image. */
            int tex_alpha_only = (g_pg_host.dyn_fmt == (uint32_t)D3DFMT_A8);
            int mask_stage = 0;
            dev->lpVtbl->SetTexture(dev, 0, (IDirect3DBaseTexture8 *)dtex);
            dev->lpVtbl->SetTextureStageState(dev, 0, 1 /*COLOROP*/,
                                              (tex_alpha_only || !use_diffuse)
                                                  ? 2 /*SELECTARG1*/ : 4 /*MODULATE*/);
            dev->lpVtbl->SetTextureStageState(dev, 0, 2 /*COLORARG1*/,
                                              tex_alpha_only ? 0 /*DIFFUSE*/ : 2 /*TEXTURE*/);
            dev->lpVtbl->SetTextureStageState(dev, 0, 3 /*COLORARG2*/, 0 /*DIFFUSE*/);
            /* SELECTARG1(TEXTURE) with stage 1 disabled: colour from the texture
             * alone (beach clouds). Characters pair it with a stage-1 env map
             * and keep texture x diffuse. */
            if (!g_nv_draw_inline && g_pg.gtss_valid && !tex_alpha_only && (g_pg.gtss & (1u << 17)) &&
                ((g_pg.gtss >> 12) & 0x1F) == 2 && ((g_pg.gtss >> 6) & 0x3F) == 2) {
                dev->lpVtbl->SetTextureStageState(dev, 0, 1 /*COLOROP*/, 2 /*SELECTARG1*/);
                dev->lpVtbl->SetTextureStageState(dev, 0, 2 /*COLORARG1*/, 2 /*TEXTURE*/);
            }
            /* Stage 0 MODULATEALPHA_ADDCOLOR(TEXTURE, DIFFUSE): the castle's
             * stone walls (DXT5, alpha blend on). The image's alpha is a
             * lighting mask -- colour = texture + texture.a * lit diffuse --
             * not opacity. Treating the stage as texture x diffuse made the
             * walls near-black, and feeding the same alpha into
             * SRC_ALPHA/INV_SRC_ALPHA made them see-through: the sky showed
             * where the tower walls should be. The blend alpha comes from the
             * guest's own stage-0 alpha op (marker 0xAB) below. */
            if (!g_nv_draw_inline && g_pg.gtss_valid && !tex_alpha_only &&
                ((g_pg.gtss >> 12) & 0x1F) == 18 && ((g_pg.gtss >> 6) & 0x3F) == 2 && (g_pg.gtss & 0x3F) == 0) {
                dev->lpVtbl->SetTextureStageState(dev, 0, 1 /*COLOROP*/, 18 /*MODULATEALPHA_ADDCOLOR*/);
                dev->lpVtbl->SetTextureStageState(dev, 0, 2 /*COLORARG1*/, 2 /*TEXTURE*/);
                dev->lpVtbl->SetTextureStageState(dev, 0, 3 /*COLORARG2*/, 0 /*DIFFUSE*/);
                mask_stage = 1;
            }
            if (mask_stage && g_pg.tss0_alpha_valid) {
                uint32_t aop = (g_pg.tss0_alpha >> 12) & 0x1F;
                uint32_t aa1 = (g_pg.tss0_alpha >> 6) & 0x3F, aa2 = g_pg.tss0_alpha & 0x3F;
                uint32_t sel = (aop == 2) ? aa1 : (aop == 3) ? aa2 : 0;
                if (aop == 4) {                                   /* MODULATE(TEXTURE, DIFFUSE) */
                    dev->lpVtbl->SetTextureStageState(dev, 0, 4 /*ALPHAOP*/, 4 /*MODULATE*/);
                    dev->lpVtbl->SetTextureStageState(dev, 0, 5 /*ALPHAARG1*/, 2 /*TEXTURE*/);
                    dev->lpVtbl->SetTextureStageState(dev, 0, 6 /*ALPHAARG2*/, 0 /*DIFFUSE*/);
                } else {                                          /* DISABLE / SELECTARGn: one source */
                    dev->lpVtbl->SetTextureStageState(dev, 0, 4 /*ALPHAOP*/, 2 /*SELECTARG1*/);
                    dev->lpVtbl->SetTextureStageState(dev, 0, 5 /*ALPHAARG1*/, ((sel & 0xF) == 2) ? 2 /*TEXTURE*/ : 0 /*DIFFUSE*/);
                }
            } else
            if (use_diffuse && tex_has_alpha && (g_pg.blend_enable || g_pg.alpha_test)) {
                /* A draw whose image has its own alpha wants texture *
                 * diffuse, the Xbox default. Selecting the diffuse alpha
                 * alone made the 2D overlay's transparent surround opaque,
                 * so the corner logo drew as a black box with the lettering
                 * inside it -- and it did the same to every alpha-tested
                 * DXT1 surface: the alpha test is the other consumer of the
                 * texture's alpha, not just blending. */
                dev->lpVtbl->SetTextureStageState(dev, 0, 4 /*ALPHAOP*/, 4 /*MODULATE*/);
                dev->lpVtbl->SetTextureStageState(dev, 0, 5 /*ALPHAARG1*/, 2 /*TEXTURE*/);
                dev->lpVtbl->SetTextureStageState(dev, 0, 6 /*ALPHAARG2*/, 0 /*DIFFUSE*/);
            } else {
                dev->lpVtbl->SetTextureStageState(dev, 0, 4 /*ALPHAOP*/, 2 /*SELECTARG1*/);
                dev->lpVtbl->SetTextureStageState(dev, 0, 5 /*ALPHAARG1*/,
                                                  use_diffuse ? 0 /*DIFFUSE*/ : 2 /*TEXTURE*/);
            }
            nv_apply_tex_address(dev, 0);
        } else {
            dev->lpVtbl->SetTexture(dev, 0, NULL);
            dev->lpVtbl->SetTextureStageState(dev, 0, 1 /*COLOROP*/, 2 /*SELECTARG1*/);
            dev->lpVtbl->SetTextureStageState(dev, 0, 2 /*COLORARG1*/, 0 /*DIFFUSE*/);
            dev->lpVtbl->SetTextureStageState(dev, 0, 4 /*ALPHAOP*/, 2 /*SELECTARG1*/);
            dev->lpVtbl->SetTextureStageState(dev, 0, 5 /*ALPHAARG1*/, 0 /*DIFFUSE*/);
        }
    }

}

/* CPU path: summarise the finished vertices, apply the state, then apply the
 * vertex edits the state code asked for. Same values in the same order as
 * when the edits lived inside nv_apply_draw_state. */
static void nv_apply_draw_state_cpu(IDirect3DDevice8 *dev, OutputVertex *out,
                                    uint32_t out_vert_count, int direct_combiners)
{
    NvDrawSummary sum;
    NvPostOps post;
    uint32_t i;
    sum.all_zero = 1;
    sum.max_u = 0.0f; sum.max_v = 0.0f;
    for (i = 0; i < out_vert_count; i++) {
        if (out[i].color != 0) sum.all_zero = 0;
        if (out[i].u > sum.max_u) sum.max_u = out[i].u;
        if (out[i].v > sum.max_v) sum.max_v = out[i].v;
    }
    memset(&post, 0, sizeof post);
    nv_apply_draw_state(dev, &sum, &post);
    if (post.uv_div_w != 0.0f) {
        for (i = 0; i < out_vert_count; i++) {
            out[i].u /= post.uv_div_w;
            out[i].v /= post.uv_div_h;
        }
    }
    if (post.fold && !direct_combiners) {
        uint32_t f = post.fold_factor;
        for (i = 0; i < out_vert_count; i++) {
            uint32_t c = out[i].color, r = 0, sh;
            for (sh = 0; sh < 32; sh += 8)
                r |= ((((c >> sh) & 0xFFu) * ((f >> sh) & 0xFFu) + 127u) / 255u) << sh;
            out[i].color = r;
        }
    }
}

/* Near-plane clipping for the fixed-function array path.
 *
 * The NV2A clips in clip space before the divide; the D3D8 layer only takes
 * pre-transformed XYZRHW, which cannot represent a vertex behind the eye
 * (w <= 0): its screen position is mirrored and a triangle straddling the
 * near plane sweeps across the frame. DOA3's title/attract camera sits inside
 * the stage, so most batches straddle. Rebuild each triangle in clip space
 * from the XYZRHW output (W = 1/rhw, X = x*W, ...), clip it against the D3D
 * near plane Zc >= 0 (Sutherland-Hodgman, attributes interpolated in clip
 * space where they are linear), and re-project the pieces. Batches that lie
 * entirely in front are drawn untouched. */
typedef struct { float X, Y, Z, W; float r, g, b, a; float u, v, u1, v1; } ClipVert;

static void nv_clip_from_out(const OutputVertex *o, ClipVert *c)
{
    float W = (o->rhw != 0.0f) ? 1.0f / o->rhw : 1.0f;
    c->X = o->x * W; c->Y = o->y * W; c->Z = o->z * W; c->W = W;
    c->a = (float)((o->color >> 24) & 255); c->r = (float)((o->color >> 16) & 255);
    c->g = (float)((o->color >> 8) & 255);  c->b = (float)(o->color & 255);
    c->u = o->u; c->v = o->v; c->u1 = o->u1; c->v1 = o->v1;
}

static void nv_clip_to_out(const ClipVert *c, OutputVertex *o)
{
    float inv = (c->W != 0.0f) ? 1.0f / c->W : 1.0f;
    int a = (int)(c->a + 0.5f), r = (int)(c->r + 0.5f), g = (int)(c->g + 0.5f), b = (int)(c->b + 0.5f);
    o->x = c->X * inv; o->y = c->Y * inv; o->z = c->Z * inv; o->rhw = inv;
    if (a < 0) a = 0; if (a > 255) a = 255; if (r < 0) r = 0; if (r > 255) r = 255;
    if (g < 0) g = 0; if (g > 255) g = 255; if (b < 0) b = 0; if (b > 255) b = 255;
    o->color = ((uint32_t)a << 24) | ((uint32_t)r << 16) | ((uint32_t)g << 8) | (uint32_t)b;
    o->u = c->u; o->v = c->v; o->u1 = c->u1; o->v1 = c->v1;
}

static void nv_clip_lerp(const ClipVert *a, const ClipVert *b, float t, ClipVert *o)
{
    const float *fa = (const float *)a, *fb = (const float *)b; float *fo = (float *)o;
    int i;
    for (i = 0; i < (int)(sizeof(ClipVert) / sizeof(float)); i++)
        fo[i] = fa[i] + (fb[i] - fa[i]) * t;
}

/* Clip one convex polygon against one half-space. `sel` picks the clip
 * coordinate (0 = W, 1 = Z); the kept side is coord >= eps. */
static int nv_clip_plane(const ClipVert *in, int n_in, int sel, float eps,
                         ClipVert *out)
{
    int n = 0, i;
    for (i = 0; i < n_in; i++) {
        const ClipVert *a = &in[i], *b = &in[(i + 1) % n_in];
        double da = (double)(sel ? a->Z : a->W) - (double)eps;
        double db = (double)(sel ? b->Z : b->W) - (double)eps;
        int ina = (da >= 0.0), inb = (db >= 0.0);
        if (ina) out[n++] = *a;
        if (ina != inb) {
            /* Ice Cave reflections can supply coordinates around 1e13 next
             * to visible vertices around 1e5. A float t rounds to 1 and
             * A + (B-A)*t cancels X/Y to zero, stretching a dark triangle
             * to the screen origin. Compute BOTH endpoint weights directly
             * in double precision; 1-t would lose the small contribution.
             * This also gives the same intersection in either direction. */
            double wa = -db / (da - db), wb = da / (da - db);
            ClipVert *o = &out[n++];
#define CLIP_FIELD(field) o->field = (float)(wa * (double)a->field + wb * (double)b->field)
            CLIP_FIELD(X); CLIP_FIELD(Y); CLIP_FIELD(Z); CLIP_FIELD(W);
            CLIP_FIELD(r); CLIP_FIELD(g); CLIP_FIELD(b); CLIP_FIELD(a);
            CLIP_FIELD(u); CLIP_FIELD(v); CLIP_FIELD(u1); CLIP_FIELD(v1);
#undef CLIP_FIELD
            /* Keep roundoff from placing the new vertex outside the plane. */
            if (sel) o->Z = eps; else o->W = eps;
        }
    }
    return n;
}

/* Clip one triangle against Wc > 0 and Zc >= 0; writes up to 3 triangles.
 *
 * Clipping on Zc alone was not enough. Zc here is the pre-divide depth
 * (o->z * W), so for a vertex behind the eye -- W < 0 -- a positive
 * view-space depth term comes back out as a POSITIVE Zc and the vertex was
 * kept, with its screen position mirrored through the origin. Those are the
 * triangles that sweep across the frame. Wc > 0 is the plane that actually
 * separates in front of the eye from behind it, and XYZRHW cannot represent
 * the far side of it at all. */
#define NV_CLIP_MAXTRI 3
static int nv_clip_triangle(const ClipVert in[3], OutputVertex *dst)
{
    ClipVert a[8], b[8];
    int n;
    /* Clip against W > NEAR_EPS, not W > 0.
     *
     * nv_clip_to_out divides by W, so a vertex interpolated exactly onto a
     * W>1e-6 plane comes out at x/1e-6 -- millions of pixels -- and the
     * rasteriser stretches it across the frame. That is the smeared geometry
     * on the character-select screen: [CLIP] showed inputs with w = -0.0006
     * producing clipped outputs at x = 3.7e6.
     *
     * W here is view-space z (the composite's row 3 is the camera forward axis
     * plus distance), and DOA3's projection carries a near plane of ~0.3, so
     * anything nearer than this epsilon is already behind the near plane and
     * must not survive the divide. Kept well under the real near distance so
     * only genuinely degenerate vertices are removed. */
    n = nv_clip_plane(in, 3, 0, 1e-2f, a);         /* W > near epsilon */
    if (n < 3) return 0;
    n = nv_clip_plane(a, n, 1, 0.0f, b);           /* Z >= 0 */
    if (n < 3) return 0;
    {   int i, t = 0;
        for (i = 2; i < n; i++) {                  /* fan the result */
            nv_clip_to_out(&b[0], &dst[t * 3 + 0]);
            nv_clip_to_out(&b[i - 1], &dst[t * 3 + 1]);
            nv_clip_to_out(&b[i], &dst[t * 3 + 2]);
            t++;
        }
        return t;
    }
}

static int nv_clip_triangle_old(const ClipVert in[3], OutputVertex *dst)
{
    ClipVert poly[4]; int n = 0, i;
    for (i = 0; i < 3; i++) {
        const ClipVert *a = &in[i], *b = &in[(i + 1) % 3];
        int ina = (a->Z >= 0.0f), inb = (b->Z >= 0.0f);
        if (ina) poly[n++] = *a;
        if (ina != inb) {
            float t = a->Z / (a->Z - b->Z);
            nv_clip_lerp(a, b, t, &poly[n++]);
        }
    }
    if (n < 3) return 0;
    nv_clip_to_out(&poly[0], &dst[0]); nv_clip_to_out(&poly[1], &dst[1]); nv_clip_to_out(&poly[2], &dst[2]);
    if (n == 3) return 1;
    dst[3] = dst[0]; dst[4] = dst[2]; nv_clip_to_out(&poly[3], &dst[5]);
    return 2;
}

/* Does any vertex of the batch lie behind the near plane / eye? */
static int nv_batch_needs_clip(const OutputVertex *out, uint32_t n)
{
    uint32_t i;
    for (i = 0; i < n; i++)
        /* rhw > 100 is W < 0.01: in front of the eye but nearer than the
         * clipper's epsilon. Those passed unclipped, and divided by their
         * tiny W they landed far off screen: the long translucent streaks
         * across the Ice Cave (vertex-program draws, screen-space output). */
        if (out[i].rhw <= 0.0f || out[i].rhw > 100.0f || out[i].z < 0.0f || !(out[i].rhw == out[i].rhw)) return 1;
    return 0;
}

/* Expand strip/fan/list into clipped triangle-list vertices. Returns the
 * vertex count written to dst (capacity 6 per source triangle). */
static uint32_t nv_clip_batch(const OutputVertex *out, uint32_t n, int prim, OutputVertex *dst)
{
    uint32_t tri, ntri, o = 0;
    switch (prim) {
    case D3DPT_TRIANGLELIST:  ntri = n / 3; break;
    case D3DPT_TRIANGLESTRIP:
    case D3DPT_TRIANGLEFAN:   ntri = (n >= 3) ? n - 2 : 0; break;
    default: return 0;
    }
    for (tri = 0; tri < ntri; tri++) {
        uint32_t i0, i1, i2; ClipVert cv[3];
        if (prim == D3DPT_TRIANGLELIST)      { i0 = tri * 3; i1 = i0 + 1; i2 = i0 + 2; }
        else if (prim == D3DPT_TRIANGLEFAN)  { i0 = 0; i1 = tri + 1; i2 = tri + 2; }
        else { /* strip: keep winding consistent */
            if (tri & 1) { i0 = tri + 1; i1 = tri; i2 = tri + 2; }
            else         { i0 = tri; i1 = tri + 1; i2 = tri + 2; }
        }
        nv_clip_from_out(&out[i0], &cv[0]); nv_clip_from_out(&out[i1], &cv[1]); nv_clip_from_out(&out[i2], &cv[2]);
        o += 3 * (uint32_t)nv_clip_triangle(cv, &dst[o]);
    }
    return o;
}
/* DOA3: follow the guest's colour surface. The Xbox D3D renders a 256x256
 * reflection/shadow pass into a texture every frame, then switches back to
 * one of its two frame buffers for the scene. The surface pitch
 * (NV097_SET_SURFACE_PITCH, always programmed before the colour offset)
 * identifies the target regardless of method order: the frame buffers are
 * the widest surfaces the guest has ever drawn to (pitch 0xC00), the
 * reflection texture is narrower (0x400). Anything narrower than the frame
 * buffer gets an offscreen D3D11 target of its own size; the frame buffer
 * width restores the swap chain. Keying this on the clip rectangle or on
 * learning offsets both misclassified one of the two frame buffers at some
 * point, which routed the scene offscreen and froze the picture. */
extern int  d3d8_OffscreenTargetActive(void);
/* Map guest screen coordinates onto the host backbuffer.
 *
 * Everything this module emits is in the guest's framebuffer space, which
 * DOA3 sets to 720x480 through SET_SURFACE_CLIP. The D3D8 layer's
 * pre-transformed path divides by the HOST backbuffer size, so with a 640-wide
 * window every guest x was scaled by 720/640 and the right 11% of the picture
 * fell off the screen -- which is why the "3" of the corner logo was missing.
 * Scale here, where the guest surface size is known, rather than changing what
 * XYZRHW means to the D3D8 layer. */
/* Per-vertex dword count for an INLINE_ARRAY, summed from the attribute
 * slots the guest enabled through SET_VERTEX_DATA_ARRAY_FORMAT. This is
 * what the hardware itself unpacks the array with, so it is layout truth
 * for the draw in front of us rather than whatever a previous draw left
 * in vert_stride. Slot format: type bits 0-3, component count bits 4-7
 * (0 = slot disabled). Returns 0 if no slot is enabled. */
static uint32_t nv_inline_layout_from_attrs(int *pos_dw, int *uv_off, int *color_off)
{
    uint32_t off = 0; int slot;
    if (pos_dw)    *pos_dw = 2;
    if (uv_off)    *uv_off = -1;
    if (color_off) *color_off = -1;
    for (slot = 0; slot < 16; slot++) {
        uint32_t fmt = g_pg.attr_fmt[slot];
        uint32_t type = fmt & 0xFu, count = (fmt >> 4) & 0xFu, dw;
        if (count == 0) continue;
        switch (type) {
        case 2:  dw = count;            break;   /* float per component */
        case 0:                                 /* UB_D3D  (4 bytes)   */
        case 4:  dw = 1;                break;   /* UB_OGL  (4 bytes)   */
        case 1:                                 /* S1  short normalised */
        case 5:  dw = (count + 1) / 2;  break;   /* S32K short          */
        case 6:  dw = 1;                break;   /* CMP packed          */
        default: dw = count;            break;
        }
        /* Slot 0 is position, 3 diffuse, 9 texcoord0 -- the same slot
         * semantics the recompiled DrawVerticesUP wrapper walks. */
        if      (slot == 0) { if (pos_dw)    *pos_dw    = (int)dw;  }
        else if (slot == 3) { if (color_off) *color_off = (int)off; }
        else if (slot == 9) { if (uv_off)    *uv_off    = (int)off; }
        off += dw;
    }
    return off;
}

/* Hand NV097_SET_WINDOW_CLIP to the host as a scissor rectangle.
 *
 * This is the NV2A's hardware scissor and DOA3 leans on it: character select
 * programs 94,154-701,625 for the portrait pass and 0,0-1439,959 for the 2D
 * layer. The rect is in SURFACE pixels -- 1440x960 while the 2x2 supersampled
 * frame buffer is bound -- so it maps onto the back buffer exactly the way
 * nv_fit_to_backbuffer maps the vertices. Ignoring it let the portrait spill
 * across the whole screen instead of sitting inside its window.
 *
 * XMAX/YMAX are inclusive. Type 1 is an exclusion rectangle, which nothing
 * here needs; leave the scissor wide open rather than guess at it.
 * Returns 1 if a rect narrower than the whole target was set. */
/* Character-select previews use bounded viewports on 2x2 (solo) or
 * 2x1 (four-slot/tag) menu surfaces. Projection already uses the chosen
 * widescreen ratio, so preserve model width and move only the viewport centre. */
static int nv_menu_surface(void)
{
    extern int doa3_guest_display_size(unsigned *w, unsigned *h);
    unsigned dw, dh;
    return video_is_ultrawide() && !d3d8_OffscreenTargetActive() &&
        doa3_guest_display_size(&dw, &dh) && dw && dh &&
        (g_pg.surface_clip_h >> 16) == dw * 2 &&
        ((g_pg.surface_clip_v >> 16) == dh ||
         (g_pg.surface_clip_v >> 16) == dh * 2);
}

static int nv_menu_preview(void)
{
    if (!nv_menu_surface() || g_pg.window_clip_type != 0) return 0;
    unsigned x0 = g_pg.window_clip_h[0] & 0xFFFu;
    unsigned x1 = (g_pg.window_clip_h[0] >> 16) & 0xFFFu;
    unsigned y0 = g_pg.window_clip_v[0] & 0xFFFu;
    unsigned y1 = (g_pg.window_clip_v[0] >> 16) & 0xFFFu;
    return x1 > x0 && y1 > y0 && x1 + 1 < (g_pg.surface_clip_h >> 16) &&
        y1 + 1 < (g_pg.surface_clip_v >> 16) &&
        fabsf(g_pg.vp_offset[0] - (float)x0) < 1.0f &&
        fabsf(g_pg.vp_offset[1] - (float)y0) < 1.0f;
}

static float nv_menu_preview_shift(unsigned bw, unsigned sw)
{
    if (!bw || !sw || !nv_menu_preview()) return 0.0f;
    float x, w;
    video_hud_region(bw, &x, &w);
    unsigned x0 = g_pg.window_clip_h[0] & 0xFFFu;
    unsigned x1 = (g_pg.window_clip_h[0] >> 16) & 0xFFFu;
    float centre = g_pg.vp_offset[0] + (float)(x1 + 1 - x0) * 0.5f;
    return x + centre * (w - (float)bw) / (float)sw;
}

static int nv_apply_window_clip(int hud)
{
    extern void d3d8_SetScissorRect(int x, int y, int w, int h);
    unsigned gw = (g_pg.surface_clip_h >> 16) & 0xFFFF;
    unsigned gh = (g_pg.surface_clip_v >> 16) & 0xFFFF;
    unsigned bw = d3d8_GetBackbufferWidth(), bh = d3d8_GetBackbufferHeight();
    uint32_t hz = g_pg.window_clip_h[0], vt = g_pg.window_clip_v[0];
    {   /* rollback.197: a clip inside an offscreen target scales to that
         * target's own size, not the back buffer's */
        extern int d3d8_OffscreenTargetActive(void);
        extern UINT d3d8_GetTargetWidth(void), d3d8_GetTargetHeight(void);
        if (!hud && d3d8_OffscreenTargetActive()) { bw = d3d8_GetTargetWidth(); bh = d3d8_GetTargetHeight(); }
    }
    unsigned x0, y0, x1, y1;
    int sx0, sy0, sx1, sy1;

    hud = hud || nv_menu_preview();
    if (g_pg.window_clip_type != 0) return 0;
    if (!gw || !gh || !bw || !bh) return 0;
    x0 =  hz        & 0xFFFu; x1 = (hz >> 16) & 0xFFFu;
    y0 =  vt        & 0xFFFu; y1 = (vt >> 16) & 0xFFFu;
    if (x1 <= x0 || y1 <= y0) return 0;                 /* never programmed */
    if (!hud && x0 == 0 && y0 == 0 && x1 + 1 >= gw && y1 + 1 >= gh) return 0;  /* whole surface */

    float hud_x = 0.0f, hud_w = (float)bw;
    if (hud) video_hud_region(bw, &hud_x, &hud_w);
    sx0 = hud ? (int)floorf(hud_x + (float)x0 * hud_w / (float)gw)
              : (int)((float)x0 * (float)bw / (float)gw);
    sy0 = (int)((float)y0 * (float)bh / (float)gh);
    sx1 = hud ? (int)ceilf(hud_x + ((float)x1 + 1.0f) * hud_w / (float)gw)
              : (int)(((float)x1 + 1.0f) * (float)bw / (float)gw);
    sy1 = (int)(((float)y1 + 1.0f) * (float)bh / (float)gh);
    if (sx1 <= sx0 || sy1 <= sy0) return 0;
    d3d8_SetScissorRect(sx0, sy0, sx1 - sx0, sy1 - sy0);
    return 1;
}

/* The timer body uses [52,48]-[128,76] in its 128x128 P8 HUD atlas.
 * Its upper rim is a separate quad. Bilinear sampling at the body's top
 * edge mixes row 48 with transparent padding in row 47, exposing a seam.
 * Clamp only that half-texel band to the first row's centre. Splitting the
 * quad preserves the original UV mapping everywhere else (a whole-quad
 * inset would stretch the artwork). This also fixes the matching shadow.
 * No guest addresses, texture edits, or global sampler changes are needed.
 * Caller restricts this to the main-target, depth-disabled HUD program. */
static int nv_timer_body_edge(const OutputVertex *in, uint32_t n,
                              OutputVertex out[12])
{
    OutputVertex q[4], left, right;
    static const unsigned indices[6] = {0, 1, 2, 0, 2, 3};
    unsigned i;
    if (n != 4 ||
        in[0].u != 52.0f/128.0f || in[1].u != 52.0f/128.0f ||
        in[2].u != 1.0f || in[3].u != 1.0f ||
        in[0].v != 48.0f/128.0f || in[3].v != 48.0f/128.0f ||
        in[1].v != 76.0f/128.0f || in[2].v != 76.0f/128.0f ||
        in[0].x != in[1].x || in[2].x != in[3].x ||
        in[0].y != in[3].y || in[1].y != in[2].y ||
        !(in[2].x > in[0].x) || !(in[1].y > in[0].y)) return 0;
    for (i = 0; i < 4; ++i) {
        if (in[i].rhw != 1.0f || in[i].z != in[0].z ||
            in[i].color != in[0].color) return 0;
    }
    left = in[0]; right = in[3];
    left.y = right.y = in[0].y + (in[1].y - in[0].y) * (0.5f/28.0f);
    left.v = right.v = 48.5f/128.0f;
    q[0] = in[0]; q[1] = left; q[2] = right; q[3] = in[3];
    q[0].v = q[3].v = left.v;
    for (i = 0; i < 6; ++i) out[i] = q[indices[i]];
    q[0] = left; q[1] = in[1]; q[2] = in[2]; q[3] = right;
    for (i = 0; i < 6; ++i) out[6 + i] = q[indices[i]];
    return 1;
}

/* `screen_space` marks the inline 2D layer, whose vertices the game submits
 * pre-transformed in DISPLAY pixels. Those are not the pixels of the surface
 * that happens to be bound: on character select the game turns on 2x2
 * supersampling and the frame buffer becomes 1440x960, so dividing the
 * overlay by SET_SURFACE_CLIP put the whole UI at half scale in the top-left
 * quadrant. Array-path vertices go through the composite matrix, which
 * already carries the (supersampled) NV2A viewport, so they keep mapping
 * from the clip. */
/* Flat interface geometry is a display-space layer. Full-screen quads
 * remain full-screen for fades, movies and crossfades, even if untextured.
 * The caller also excludes depth-tested/offscreen/framebuffer-sampling draws. */
static int nv_hud_geometry(const OutputVertex *out, uint32_t n, unsigned w, unsigned h)
{
    float x0 = 1e9f, y0 = 1e9f, x1 = -1e9f, y1 = -1e9f;
    if (!n || !w || !h) return 0;
    for (uint32_t i = 0; i < n; ++i) {
        if (out[i].rhw != 1.0f || out[i].z != 0.0f ||
            !isfinite(out[i].x) || !isfinite(out[i].y)) return 0;
        x0 = fminf(x0, out[i].x); x1 = fmaxf(x1, out[i].x);
        y0 = fminf(y0, out[i].y); y1 = fmaxf(y1, out[i].y);
    }
    /* 1.0.4 (rollback.129): the boot legal text is one textured quad that
     * overfills the screen sideways (-152.5 .. 875 of 720, centred, its
     * text in the middle). As a "full-screen" quad it was stretched over
     * the whole 21:9 / 32:9 target; it is a 16:9 picture like the TECMO
     * logo, so a textured quad overfilling both sides by 64 px or more goes
     * into the centred 16:9 canvas (whose clip cuts the overfill). Fades
     * and movies fit the screen to within 2 px. */
    if (g_pg.tex[0].enabled && x0 <= -64.0f && x1 >= (float)w + 64.0f) return 1;
    /* Full-screen quads start at -0.5 or 0.53125 and gain the 0.53125
     * screen-space offset of the passthrough program (0.0.163), so allow
     * up to 2 pixels at each edge. */
    return !(x0 <= 2.0f && x1 >= (float)w-2.0f &&
             y0 <= 2.0f && y1 >= (float)h-2.0f);
}

static int nv_menu_panel_geometry(const OutputVertex *out, uint32_t n)
{
    if (n != 4 || !nv_menu_surface() || !g_pg.depth_test || g_pg.tex[0].enabled ||
        out[0].z < 0.999f || out[0].z > 1.0f) return 0;
    for (uint32_t i = 0; i < n; ++i)
        if (out[i].rhw != 1.0f || out[i].z != out[0].z) return 0;
    /* Backings are in display pixels even when the surface uses 2x1 AA.
     * Halving the surface height rejected the lower half of tag portraits. */
    unsigned dw, dh;
    extern int doa3_guest_display_size(unsigned *w, unsigned *h);
    if (!doa3_guest_display_size(&dw, &dh)) return 0;
    /* Both two-slot and four-slot backings use triangle-strip order. */
    return out[0].x == out[2].x && out[1].x == out[3].x &&
        out[0].y == out[1].y && out[2].y == out[3].y &&
        out[0].x > 0 && out[0].y > 0 && out[1].x > out[0].x &&
        out[2].y > out[0].y &&
        out[1].x < (float)dw && out[2].y < (float)dh;
}

/* 1.0: host pixels per guest SURFACE pixel along x / y for the draw just
 * fitted, for wide lines (SET_LINE_WIDTH is in surface pixels; the menus
 * render 2x2 or 2x1 supersampled, their vertices in display pixels). */
static float g_fit_surface_px[2] = { 1.0f, 1.0f };
static float g_fit_origin[2];   /* host position of surface pixel 0's edge */

static int nv_fit_to_backbuffer(OutputVertex *out, uint32_t n, int screen_space)
{
    unsigned gw = (g_pg.surface_clip_h >> 16) & 0xFFFF;
    unsigned gh = (g_pg.surface_clip_v >> 16) & 0xFFFF;
    const unsigned surf_w = gw, surf_h = gh;
    unsigned bw = d3d8_GetBackbufferWidth();
    unsigned bh = d3d8_GetBackbufferHeight();
    float sx, sy;
    float hud_x = 0.0f, hud_w = (float)bw;
    int hud = 0;
    uint32_t i;

    /* Only for the swap chain: an offscreen target really is the size of the
     * clip that made it, so its draws must keep using the clip. */
    if (screen_space && !d3d8_OffscreenTargetActive()) {
        extern int doa3_guest_display_size(unsigned *w, unsigned *h);
        unsigned dw, dh;
        if (doa3_guest_display_size(&dw, &dh)) { gw = dw; gh = dh; }
    }

    g_fit_surface_px[0] = g_fit_surface_px[1] = 1.0f;
    g_fit_origin[0] = g_fit_origin[1] = 0.0f;
    if (!gw || !gh || !bw || !bh) return 0;
    if (screen_space && !g_pg.depth_test && !d3d8_OffscreenTargetActive() &&
        !(g_pg.tex[0].enabled && nv_samples_framebuffer(g_pg.tex[0].offset))) {
        if (video_is_ultrawide() && nv_hud_geometry(out, n, gw, gh)) {
            video_hud_region(bw, &hud_x, &hud_w);
            hud = hud_w != (float)bw;
        }
    }
    if (screen_space && nv_menu_panel_geometry(out, n)) {
        video_hud_region(bw, &hud_x, &hud_w);
        hud = 1;
    }
    /* Projection already compensates for ultrawide; scaling it again would
     * squeeze the model. Only its panel centre moves into the HUD canvas. */
    float preview_shift = screen_space ? 0.0f : nv_menu_preview_shift(bw, gw);
    if (!hud && preview_shift == 0.0f && gw == bw && gh == bh) {
        if (surf_w && surf_h) {
            g_fit_surface_px[0] = (float)gw / (float)surf_w;
            g_fit_surface_px[1] = (float)gh / (float)surf_h;
        }
        return 0;
    }
    sx = hud_w / (float)gw;
    sy = (float)bh / (float)gh;
    if (surf_w && surf_h) {
        g_fit_surface_px[0] = sx * (float)gw / (float)surf_w;
        g_fit_surface_px[1] = sy * (float)gh / (float)surf_h;
    }
    g_fit_origin[0] = hud_x + preview_shift;
    for (i = 0; i < n; i++) {
        out[i].x = hud_x + preview_shift + out[i].x * sx;
        out[i].y *= sy;
    }
    return hud;
}

static void nv_sync_render_target(void)
{
    extern int  d3d8_SetOffscreenTarget(uint32_t key, unsigned w, unsigned h);
    extern void d3d8_OffscreenScaledSize(unsigned *w, unsigned *h);
    extern void d3d8_RestoreDefaultTarget(void);
    /* Frame buffers are 720 px wide (pitch 0xC00); the reflection texture is
     * 256. A learned "widest seen" bound was poisoned once by a wider
     * surface and then classed the frame buffer itself as offscreen. */
    unsigned pw = (g_pg_surf_pitch & 0xFFFF) / 4;
    unsigned h  = (g_pg.surface_clip_v >> 16) & 0xFFFF;

    if (pw < 16 || pw > 2048) return;             /* pitch not programmed yet */
    if (g_doa3_offrt_n) {
        /* Colour-offset routing: the SetRenderTarget wrapper records every
         * texture surface the game renders into (the reflection target in
         * stage 0x3F is 720x480 with the frame buffer's pitch, which the
         * pitch rule below misrouted onto the swap chain). Everything else --
         * including both flip buffers, which rotate at Swap without a
         * SetRenderTarget call -- is the swap chain. */
        int k, is_fb = 1;
        for (k = 0; k < g_doa3_offrt_n; k++) if ((g_doa3_offrt_offs[k] & 0x03FFFFFFu) == (g_pg_surf_coff & 0x03FFFFFFu)) is_fb = 0;
        if (is_fb) {
            /* remember the flip buffers (see nv_samples_framebuffer) */
            int seen = 0;
            for (k = 0; k < g_fb_offs_n; k++) if (g_fb_offs[k] == (g_pg_surf_coff & 0x07FFFFFFu)) seen = 1;
            if (!seen && g_fb_offs_n < 4) g_fb_offs[g_fb_offs_n++] = g_pg_surf_coff & 0x07FFFFFFu;
            nv_rtpass_end();
            if (d3d8_OffscreenTargetActive()) d3d8_RestoreDefaultTarget();
        } else {
            unsigned w = (g_pg.surface_clip_h >> 16) & 0xFFFF;
            if (w < 16 || w > 2048) w = pw;
            if (h < 16 || h > 2048) h = w;
            {   static uint32_t s_bound_key;
                extern int d3d8_OffscreenTextureAge(uint32_t key);
                if (!d3d8_OffscreenTargetActive() || s_bound_key != g_pg_surf_coff) {
                    /* entering this target: fingerprint the guest memory
                     * (guest pitch x guest height) and maybe count the pass */
                    unsigned gh = (g_pg.surface_clip_v >> 16) & 0xFFFF;
                    int age = d3d8_OffscreenTextureAge(g_pg_surf_coff);
                    extern unsigned g_doa3_frames_presented;
                    if (gh < 1 || gh > 2048) gh = (h >= 1 && h <= 2048) ? h : 1;
                    nv_rtsig_record(g_pg_surf_coff, (g_pg_surf_pitch & 0xFFFF) * gh, age < 0 || age > 60);
                    nv_rtpass_end();
                    if ((age < 0 || age > 60) && doa3_auto_capture_enabled()) {
                        unsigned logged = s_rtpass.logged;
                        memset(&s_rtpass, 0, sizeof s_rtpass);
                        s_rtpass.logged = logged;
                        s_rtpass.active = 1; s_rtpass.key = g_pg_surf_coff;
                        s_rtpass.frame = g_doa3_frames_presented; s_rtpass.rt = -1;
                    }
                    s_bound_key = g_pg_surf_coff;
                }
            }
            /* rollback.188, 2026-12-23: Reflection resolution (Display menu):
             * every render-to-texture pass, whatever its width, renders at a
             * multiple of its Xbox size. Every draw into a target maps the
             * guest surface onto -1..1 through a viewport of the target's
             * own size, and the textures are sampled with normalised
             * coordinates, so only the sharpness changes. */
            d3d8_OffscreenScaledSize(&w, &h);
            d3d8_SetOffscreenTarget(g_pg_surf_coff, w, h);
        }
        return;
    }
    if (pw >= 512) {
        if (d3d8_OffscreenTargetActive()) d3d8_RestoreDefaultTarget();
    } else {
        if (h < 16 || h > 2048) h = pw;
        d3d8_OffscreenScaledSize(&pw, &h);
        d3d8_SetOffscreenTarget(g_pg_surf_coff, pw, h);
    }
}

/* rollback.59: a full state load whose render targets did not fit (another
 * scene since the save) restored the surface registers but left the host
 * bound to whatever target it was drawing into, so the loaded frames went to
 * an off-screen target and never reached the screen (black, the sound going
 * on): loading a fight's state from the next fight. Put the host on the
 * swap chain, then route from the restored surface offset as a new
 * SET_SURFACE_COLOR_OFFSET would. Host routing only. */
void pgraph_d3d11_full_load_targets(void)
{
    extern void d3d8_RestoreDefaultTarget(void);
    d3d8_RestoreDefaultTarget();
    nv_sync_render_target();
}

volatile int g_doa3_fbsample_seen;   /* a draw sampled a frame buffer this frame (Omega's after-image) */

/* DOA3 DIAG: one line per submitted draw in the method trace (mtrace_*.txt):
 * where it lands on the host target, its depth range, colours and the state
 * it is drawn with, plus its first vertices. */
unsigned g_doa3_lifebar_frame = 0xF0000000u;   /* rollback.460: last frame the life bars were drawn */
static void nv_mtrace_draw(const char *path, const OutputVertex *o, uint32_t n)
{
    extern FILE *g_doa3_mtrace;
    float x0 = 1e9f, x1 = -1e9f, y0 = 1e9f, y1 = -1e9f, z0 = 1e9f, z1 = -1e9f;
    unsigned amin = 255, amax = 0;
    uint32_t i;
    if (!g_doa3_mtrace) return;
    for (i = 0; i < n; i++) {
        unsigned a = o[i].color >> 24;
        if (o[i].x < x0) x0 = o[i].x;
        if (o[i].x > x1) x1 = o[i].x;
        if (o[i].y < y0) y0 = o[i].y;
        if (o[i].y > y1) y1 = o[i].y;
        if (o[i].z < z0) z0 = o[i].z;
        if (o[i].z > z1) z1 = o[i].z;
        if (a < amin) amin = a;
        if (a > amax) amax = a;
    }
    {
        FILE *f = g_doa3_mtrace;
        fprintf(f, "@DRAW %s mode%u n%u box(%.1f,%.1f)-(%.1f,%.1f) z[%.5f,%.5f] col0=%08X a[%02X,%02X] tex0=%08X%c zt=%d zf=%X zw=%d bl=%d %X/%X cm=%08X st=%d off=%d\n",
                path, g_pg.draw_mode, n, x0, y0, x1, y1, z0, z1, n ? o[0].color : 0, amin, amax,
                g_pg.tex[0].offset, g_pg.tex[0].enabled ? 'E' : '-', g_pg.depth_test, g_pg.depth_func,
                g_pg.depth_mask, g_pg.blend_enable, g_pg.blend_sfactor, g_pg.blend_dfactor,
                g_pg.color_mask, g_pg.stencil_enable, d3d8_OffscreenTargetActive());
        fprintf(f, "@   light %u mask=%X cm=%X nz=%u amb(%.2f %.2f %.2f) em(%.2f %.2f %.2f) L0 a(%.2f %.2f %.2f) d(%.2f %.2f %.2f)\n",
                g_pg.lighting, g_pg.light_mask, g_pg.color_material, g_pg.normalize_en,
                g_pg.scene_ambient[0], g_pg.scene_ambient[1], g_pg.scene_ambient[2],
                g_pg.emission[0], g_pg.emission[1], g_pg.emission[2],
                g_pg.light[0].amb[0], g_pg.light[0].amb[1], g_pg.light[0].amb[2],
                g_pg.light[0].dif[0], g_pg.light[0].dif[1], g_pg.light[0].dif[2]);   /* rollback.373 */
        for (i = 0; i < n && i < 4; i++)
            fprintf(f, "@   v%u %.2f %.2f z%.5f rhw%.5f %08X uv %.3f %.3f\n",
                    i, o[i].x, o[i].y, o[i].z, o[i].rhw, o[i].color, o[i].u, o[i].v);
    }
}

/* Growable heap scratch for the array path's vertex batches. A 65K-vertex
 * batch is 1.8 MB and its clip output up to three times that: far too much
 * for _alloca on a fiber stack. Slot 0 = transformed batch, 1 = clipped. */
static OutputVertex *nv_scratch_verts(int slot, uint32_t count)
{
    static OutputVertex *buf[2]; static uint32_t cap[2];
    if (cap[slot] < count) {
        OutputVertex *nb = (OutputVertex *)realloc(buf[slot], (size_t)count * sizeof(OutputVertex));
        if (!nb) return NULL;
        buf[slot] = nb; cap[slot] = count;
    }
    return buf[slot];
}

/* Xbox D3DTOP -> the compat layer's D3DTOP. Identical through
 * BLENDDIFFUSEALPHA (12); above that the Xbox orders the blend ops
 * differently (BLENDCURRENTALPHA 13, BLENDTEXTUREALPHA 14, BLENDFACTORALPHA
 * 15, DOTPRODUCT3 22), and the shader implements ops 2..15 and 24. Anything
 * it lacks falls back to MODULATE, as the shader itself does. */
static uint32_t nv_xbox_texop(uint32_t x)
{
    static const uint8_t map[] = {
        4, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12,   /* 0..12 as-is */
        15,   /* 13 BLENDCURRENTALPHA */
        13,   /* 14 BLENDTEXTUREALPHA */
        14,   /* 15 BLENDFACTORALPHA */
        13,   /* 16 BLENDTEXTUREALPHAPM: nearest supported */
        4, 4, 4, 4, 4,   /* 17..21 PREMODULATE / MODULATE*_ADD*: unsupported */
        24,   /* 22 DOTPRODUCT3 */
        4, 4, 4, 4 };    /* 23..26 MULTIPLYADD / LERP / bump: unsupported */
    return (x < sizeof map) ? map[x] : 4u;
}

/* Draw from the bound vertex arrays (the title-screen path). */
/* One point -> one screen-space sprite quad (two triangles), sized by the
 * NV2A point rule (xemu vsh-ff.c):
 *   d = |eye-space position|
 *   t = 1/sqrt(P0 + P1 d + P2 d^2) + P6
 *   s = clamp(t P3 + P7, min(P7, 63.875), min(P3 + P7, 63.875))
 * or SET_POINT_SIZE / 8 when the params are off. Sizes are in guest
 * render-target pixels; nv_fit_to_backbuffer scales the corners with
 * everything else. The hardware feeds the sprite's 0..1 coordinates to
 * texture unit 3 only, which is why DOA3 binds the flake / ember there.
 * A point behind the eye (w <= 0) or outside the depth range has no XYZRHW
 * form and is dropped (returns 0). `pos` is the object-space position for
 * the distance term, or NULL when the draw has none to offer. */
static int nv_point_quad(const OutputVertex *v, const float *pos, OutputVertex *out)
{
    const float *pp = g_pg.point_params, *mv = g_mv;
    float s, h;
    if (!(v->rhw > 1e-6f) || !(v->x == v->x) || !(v->y == v->y) || !(v->z >= 0.0f) || v->z > 1.0f) return 0;
    if (g_pg.point_params_en && pos) {
        float e, d2 = 0.0f, d, q, t, lo, hi; int r;
        for (r = 0; r < 3; r++) {
            e = mv[r * 4 + 0] * pos[0] + mv[r * 4 + 1] * pos[1] + mv[r * 4 + 2] * pos[2] + mv[r * 4 + 3];
            d2 += e * e;
        }
        d = sqrtf(d2);
        q = pp[0] + pp[1] * d + pp[2] * d2;
        t = (q > 0.0f) ? 1.0f / sqrtf(q) + pp[6] : 1e9f;
        lo = (pp[7] < 63.875f) ? pp[7] : 63.875f;
        hi = (pp[3] + pp[7] < 63.875f) ? pp[3] + pp[7] : 63.875f;
        s = t * pp[3] + pp[7];
        if (!(s >= lo)) s = lo;
        if (s > hi) s = hi;
    } else {
        s = (float)(g_pg.point_size & 0x1FF) / 8.0f;
        if (s < 1.0f) s = 1.0f;
    }
    h = s * 0.5f;
    out[0] = *v; out[0].x = v->x - h; out[0].y = v->y - h; out[0].u = 0.0f; out[0].v = 0.0f;
    out[1] = *v; out[1].x = v->x + h; out[1].y = v->y - h; out[1].u = 1.0f; out[1].v = 0.0f;
    out[2] = *v; out[2].x = v->x - h; out[2].y = v->y + h; out[2].u = 0.0f; out[2].v = 1.0f;
    out[3] = out[2];
    out[4] = out[1];
    out[5] = *v; out[5].x = v->x + h; out[5].y = v->y + h; out[5].u = 1.0f; out[5].v = 1.0f;
    return 1;
}

/* Render state for a point-sprite batch. Sprite texture: texture unit 3,
 * combined by the guest register combiners in 3.1. The older marker-based
 * path binds it on host stage 0. The control0 enable bit is not consulted:
 * DOA3 never sets it for any unit but 0 (measured), cxbx's HLE never reads it, and the
 * sprite is textured on the real console. */
static int nv_apply_point_state(IDirect3DDevice8 *dev, OutputVertex *out, uint32_t out_n)
{
    unsigned char saved[sizeof g_pg.tex[0]];
    uint32_t cop, ca1, ca2, aop, aa1, aa2;
    /* Only T3 has generated sprite coordinates. Other texture programs keep
     * the existing path until their per-point coordinates are supported.
     * 3.1 emits real NV2A combiners, not the older port's TSS markers. */
    int direct = !g_pg.tss3_valid && g_pg.shader_prog == 0x8000u &&
                 (g_pg.comb_control & 0xFFu) >= 1 &&
                 (g_pg.comb_control & 0xFFu) <= 8;
    if (!(g_pg.point_smooth && g_pg.tex[3].offset)) {
        nv_apply_draw_state_cpu(dev, out, out_n, 0);
        return 0;
    }
    memcpy(saved, &g_pg.tex[0], sizeof saved);
    memcpy(&g_pg.tex[0], &g_pg.tex[3], sizeof saved);
    g_pg.tex[0].enabled = 1;
    nv_apply_draw_state_cpu(dev, out, out_n, direct);
    memcpy(&g_pg.tex[0], saved, sizeof saved);
    if (direct) return 1;
    if (g_pg.tss3_valid) {
        cop = nv_xbox_texop((g_pg.tss3_color >> 12) & 0x1F); ca1 = (g_pg.tss3_color >> 6) & 0x3F; ca2 = g_pg.tss3_color & 0x3F;
        aop = nv_xbox_texop((g_pg.tss3_alpha >> 12) & 0x1F); aa1 = (g_pg.tss3_alpha >> 6) & 0x3F; aa2 = g_pg.tss3_alpha & 0x3F;
        if (cop == 1) { cop = 2; ca1 = 0; }   /* DISABLE: diffuse only */
        if (aop == 1) { aop = 2; aa1 = 0; }
    } else {
        cop = 2; ca1 = 2; ca2 = 0; aop = 2; aa1 = 2; aa2 = 0;
    }
    dev->lpVtbl->SetTextureStageState(dev, 0, 1 /*COLOROP*/,   cop);
    dev->lpVtbl->SetTextureStageState(dev, 0, 2 /*COLORARG1*/, ca1);
    dev->lpVtbl->SetTextureStageState(dev, 0, 3 /*COLORARG2*/, ca2);
    dev->lpVtbl->SetTextureStageState(dev, 0, 4 /*ALPHAOP*/,   aop);
    dev->lpVtbl->SetTextureStageState(dev, 0, 5 /*ALPHAARG1*/, aa1);
    dev->lpVtbl->SetTextureStageState(dev, 0, 6 /*ALPHAARG2*/, aa2);
    return 0;
}

static void nv_build_combiner_state(NV2ACombinerState *cs);
static IDirect3DTexture8 *nv_stage_texture(IDirect3DDevice8 *dev, int stage);

/* Preserve the hardware's T3 register and coordinates. Renaming T3 to T0
 * would also change R0's initial value. Keep this larger layout local to
 * sprites rather than increasing the size of every CPU vertex. */
static void nv_draw_point_sprites(IDirect3DDevice8 *dev, const OutputVertex *out,
                                  uint32_t n, int direct)
{
    typedef struct { OutputVertex base; float u2, v2, u3, v3; } PointVertex;
    static PointVertex *vertices;
    static uint32_t capacity;
    if (direct) {
        NV2ACombinerState cs;
        IDirect3DTexture8 *sprite;
        uint32_t i;
        if (capacity < n) {
            PointVertex *grown = (PointVertex *)realloc(vertices, (size_t)n * sizeof *vertices);
            if (!grown) return;
            vertices = grown; capacity = n;
        }
        for (i = 0; i < n; ++i) {
            vertices[i].base = out[i];
            vertices[i].u2 = vertices[i].v2 = 0.0f;
            vertices[i].u3 = out[i].u; vertices[i].v3 = out[i].v;
        }
        nv_build_combiner_state(&cs);
        sprite = nv_stage_texture(dev, 3);
        /* Sprite coordinates sample T3 even without its enable bit, matching
         * the existing point path. A missing texture upload reads zero. */
        cs.tex_mode[3] = sprite ? NV2A_TEXMODE_2D : NV2A_TEXMODE_NONE;
        dev->lpVtbl->SetTexture(dev, 3, (IDirect3DBaseTexture8 *)sprite);
        nv_apply_tex_address(dev, 3);
        d3d8_combiners_set_direct(&cs);
        dev->lpVtbl->SetVertexShader(dev, D3DFVF_XYZRHW | D3DFVF_DIFFUSE | D3DFVF_TEX4);
        nv_mtrace_draw("point-combiners", out, n);
        dev->lpVtbl->DrawPrimitiveUP(dev, D3DPT_TRIANGLELIST, n / 3, vertices, sizeof *vertices);
        d3d8_combiners_set_direct(NULL);
        dev->lpVtbl->SetTexture(dev, 3, NULL);
    } else {
        dev->lpVtbl->SetVertexShader(dev, D3DFVF_XYZRHW | D3DFVF_DIFFUSE | D3DFVF_TEX1);
        nv_mtrace_draw("point-legacy", out, n);
        dev->lpVtbl->DrawPrimitiveUP(dev, D3DPT_TRIANGLELIST, n / 3, out, sizeof *out);
    }
}

/* Inline (DrawVerticesUP) POINTS through the fixed-function pipeline.
 *
 * The courtyard torch's embers are DrawVerticesUP(POINTLIST, ~45 points,
 * XYZ|DIFFUSE, 16-byte stride) with the 16x16 spark sprite on texture unit
 * 3 -- object-space positions the hardware transforms with the composite
 * matrix. The inline path only knew pre-transformed 2D vertices: it took
 * x = -10.9, y = -6.4 as pixel coordinates and issued a D3D11 point list
 * with count / 3 primitives, so nothing ever reached the screen. This
 * transforms each point exactly like the vertex-array path and expands it
 * into a sprite quad with the same size rule and stage-3 texture binding.
 * Returns 0 (caller falls through to the 2D path) when the draw is not a
 * fixed-function 3D one. */
static int submit_inline_points(IDirect3DDevice8 *dev, const uint32_t *src, uint32_t num_verts,
                                uint32_t stride, int lay_pos, int lay_col)
{
    OutputVertex *out;
    uint32_t i, o = 0;
    int direct;
    if (g_pg.draw_mode != 1 || lay_pos < 3 || (g_pg.xform_mode & 3) == 2 || !nv_composite_usable())
        return 0;
    out = nv_scratch_verts(0, num_verts * 6);
    if (!out) return 0;
    for (i = 0; i < num_verts; i++) {
        const uint32_t *p = src + i * stride;
        OutputVertex v; float pos[4];
        pos[0] = u2f(p[0]); pos[1] = u2f(p[1]); pos[2] = u2f(p[2]); pos[3] = 1.0f;
        memset(&v, 0, sizeof v);
        v.rhw = 1.0f;
        v.color = (lay_col >= 0) ? p[lay_col] : 0xFFFFFFFFu;
        nv_transform_position(pos, &v);
        if (nv_point_quad(&v, pos, out + o)) o += 6;
    }
    g_nv_draw_has_uv = 1;
    g_nv_draw_inline = 0;
    if (o == 0) { g_pg.gtss_valid = 0; g_pg.tss3_valid = 0; g_pg.tss1_valid = 0; g_pg.tss0_alpha_valid = 0; return 1; }
    direct = nv_apply_point_state(dev, out, o);
    g_pg.gtss_valid = 0;
    g_pg.tss3_valid = 0;
    g_pg.tss1_valid = 0;
    g_pg.tss0_alpha_valid = 0;
    nv_fit_to_backbuffer(out, o, 0);
    {   DWORD prev_vs = 0;
        int clipped = nv_apply_window_clip(0);
        HRESULT got = dev->lpVtbl->GetVertexShader(dev, &prev_vs);
        dev->lpVtbl->BeginScene(dev);
        nv_draw_point_sprites(dev, out, o, direct);
        if (clipped) { extern void d3d8_ResetScissorRect(void); d3d8_ResetScissorRect(); }
        if (got == 0) dev->lpVtbl->SetVertexShader(dev, prev_vs);
    }
    g_pg_host.stats.draw_calls++;
    g_pg_host.stats.vertices_submitted += num_verts;
    return 1;
}

/* rollback.491: inline (DrawVerticesUP) LINES / LINE_STRIP through the
 * fixed-function pipeline -- Burai Zenin's rain (DOA2U 0x254DD0): 2,750
 * world-space XYZ|DIFFUSE segments, vertex shader 0x42, LineWidth 0.3 /
 * 0.6 / 0.9 / 1.2 with EdgeAntiAlias on. The inline path below takes every
 * position as XYZRHW, so the drops were drawn as a smear of 2 px dashes in
 * the screen's top-left corner. Each end is transformed like a point
 * (nv_transform_position), and each segment becomes a quad SET_LINE_WIDTH
 * surface pixels wide in host pixels (the same width the wide-line path
 * gives a 2D line). Thinner than one host pixel, the quad is one pixel wide
 * and its alpha takes the rest, as an antialiased line's coverage does. A
 * segment with an end behind the eye or outside the depth range is dropped,
 * as points are. Returns 0 when the draw is not a fixed-function 3D one. */
static int submit_inline_lines(IDirect3DDevice8 *dev, const uint32_t *src, uint32_t num_verts,
                               uint32_t stride, int lay_pos, int lay_col)
{
    OutputVertex *ends, *q;
    uint32_t i, nseg, m = 0;
    float lw, wx, wy, cov;
    int strip = g_pg.draw_mode == 4;
    if ((g_pg.draw_mode != 2 && !strip) || lay_pos < 3 || (g_pg.xform_mode & 3) == 2 || !nv_composite_usable())
        return 0;
    nseg = strip ? (num_verts ? num_verts - 1 : 0) : num_verts / 2;
    ends = nv_scratch_verts(0, num_verts);
    q = nv_scratch_verts(1, nseg * 6);
    if (!nseg || !ends || !q) return 1;
    for (i = 0; i < num_verts; i++) {
        const uint32_t *p = src + i * stride;
        float pos[4];
        pos[0] = u2f(p[0]); pos[1] = u2f(p[1]); pos[2] = u2f(p[2]); pos[3] = 1.0f;
        memset(&ends[i], 0, sizeof ends[i]);
        ends[i].rhw = 1.0f;
        ends[i].color = (lay_col >= 0) ? p[lay_col] : 0xFFFFFFFFu;
        nv_transform_position(pos, &ends[i]);
    }
    g_nv_draw_has_uv = 0;
    g_nv_draw_inline = 0;
    nv_apply_draw_state_cpu(dev, ends, num_verts, 0);
    g_pg.gtss_valid = 0; g_pg.tss3_valid = 0; g_pg.tss1_valid = 0; g_pg.tss0_alpha_valid = 0;
    nv_fit_to_backbuffer(ends, num_verts, 0);
    lw = g_pg.line_width ? (float)g_pg.line_width / 8.0f : 1.0f;
    wx = lw * g_fit_surface_px[0]; wy = lw * g_fit_surface_px[1];
    cov = 0.5f * (wx + wy);
    if (wx < 1.0f) wx = 1.0f;
    if (wy < 1.0f) wy = 1.0f;
    for (i = 0; i < nseg; i++) {
        const OutputVertex *a = strip ? &ends[i] : &ends[2 * i], *b = a + 1;
        float dx, dy, len, nx, ny;
        uint32_t col_a = a->color, col_b = b->color;
        OutputVertex c[4];
        if (!(a->rhw > 1e-6f) || !(b->rhw > 1e-6f) || !(a->z >= 0.0f) || !(b->z >= 0.0f) ||
            a->z > 1.0f || b->z > 1.0f || !(a->x == a->x) || !(b->x == b->x))
            continue;
        dx = b->x - a->x; dy = b->y - a->y; len = sqrtf(dx * dx + dy * dy);
        if (len < 1e-4f) continue;
        if (cov < 1.0f) {
            col_a = (col_a & 0xFFFFFFu) | ((uint32_t)((float)(col_a >> 24) * cov + 0.5f) << 24);
            col_b = (col_b & 0xFFFFFFu) | ((uint32_t)((float)(col_b >> 24) * cov + 0.5f) << 24);
        }
        nx = -dy / len * wx * 0.5f; ny = dx / len * wy * 0.5f;
        c[0] = *a; c[0].x = a->x + nx; c[0].y = a->y + ny; c[0].color = col_a;
        c[1] = *a; c[1].x = a->x - nx; c[1].y = a->y - ny; c[1].color = col_a;
        c[2] = *b; c[2].x = b->x + nx; c[2].y = b->y + ny; c[2].color = col_b;
        c[3] = *b; c[3].x = b->x - nx; c[3].y = b->y - ny; c[3].color = col_b;
        q[m++] = c[0]; q[m++] = c[2]; q[m++] = c[3];
        q[m++] = c[0]; q[m++] = c[3]; q[m++] = c[1];
    }
    if (m) {
        DWORD prev_vs = 0;
        int clipped = nv_apply_window_clip(0);
        HRESULT got = dev->lpVtbl->GetVertexShader(dev, &prev_vs);
        dev->lpVtbl->BeginScene(dev);
        dev->lpVtbl->SetVertexShader(dev, D3DFVF_XYZRHW | D3DFVF_DIFFUSE | D3DFVF_TEX1);
        nv_mtrace_draw("inline-lines-3d", q, m);
        dev->lpVtbl->DrawPrimitiveUP(dev, D3DPT_TRIANGLELIST, m / 3, q, sizeof(OutputVertex));
        if (clipped) { extern void d3d8_ResetScissorRect(void); d3d8_ResetScissorRect(); }
        if (got == 0) dev->lpVtbl->SetVertexShader(dev, prev_vs);
    }
    g_pg_host.stats.draw_calls++;
    g_pg_host.stats.vertices_submitted += num_verts;
    return 1;
}

/* rollback.493: inline (DrawVerticesUP) TRIANGLES / TRIANGLE_STRIP /
 * TRIANGLE_FAN / QUADS / QUAD_STRIP through the fixed-function pipeline --
 * DOA2U Cyclotron's wall lightning and sparks (0x23C470 / 0x23D2A0):
 * world-space XYZ|DIFFUSE|TEX1 strips and quads. The inline path below
 * takes every vertex as a screen position (x and y in pixels, z clamped),
 * so a world-space strip at x = 5 became a few pixels in the corner and
 * was never seen. Transformed by the composite as the points and lines
 * above are; a triangle with a vertex behind the eye or outside the depth
 * range is left out, as the lines leave a segment. Returns 0 when the draw
 * is not a fixed-function 3D one. */
static float nv_sane_uv(float f);
static int submit_inline_tris(IDirect3DDevice8 *dev, const uint32_t *src, uint32_t num_verts,
                              uint32_t stride, int lay_pos, int lay_uv, int lay_col)
{
    OutputVertex *v, *q;
    uint32_t i, ntri = 0, m = 0;
    int mode = (int)g_pg.draw_mode;
    if (mode < 5 || mode > 9 || lay_pos < 3 || (g_pg.xform_mode & 3) == 2 || !nv_composite_usable())
        return 0;
    switch (mode) {
    case 5:  ntri = num_verts / 3; break;                          /* TRIANGLES      */
    case 6:                                                        /* TRIANGLE_STRIP */
    case 7:  ntri = num_verts >= 3 ? num_verts - 2 : 0; break;     /* TRIANGLE_FAN   */
    case 8:  ntri = (num_verts / 4) * 2; break;                    /* QUADS          */
    default: ntri = num_verts >= 4 ? ((num_verts - 2) / 2) * 2 : 0; break;   /* QUAD_STRIP */
    }
    v = nv_scratch_verts(0, num_verts);
    q = nv_scratch_verts(1, ntri * 3);
    if (!ntri || !v || !q) return 1;
    for (i = 0; i < num_verts; i++) {
        const uint32_t *p = src + i * stride;
        float pos[4];
        pos[0] = u2f(p[0]); pos[1] = u2f(p[1]); pos[2] = u2f(p[2]); pos[3] = 1.0f;
        memset(&v[i], 0, sizeof v[i]);
        v[i].rhw = 1.0f;
        v[i].color = (lay_col >= 0) ? p[lay_col] : 0xFFFFFFFFu;
        if (lay_uv >= 0 && g_pg.tex[0].enabled) {
            v[i].u = nv_sane_uv(u2f(p[lay_uv]));
            v[i].v = nv_sane_uv(u2f(p[lay_uv + 1]));
        }
        nv_transform_position(pos, &v[i]);
    }
    for (i = 0; i < ntri; i++) {
        uint32_t a, b, c;
        switch (mode) {
        case 5:  a = 3 * i; b = a + 1; c = a + 2; break;
        case 6:  a = i; b = (i & 1) ? i + 2 : i + 1; c = (i & 1) ? i + 1 : i + 2; break;
        case 7:  a = 0; b = i + 1; c = i + 2; break;
        case 8:  a = (i / 2) * 4; b = a + 1 + (i & 1); c = a + 2 + (i & 1); break;
        default: a = (i / 2) * 2; if (i & 1) { b = a + 3; c = a + 2; } else { b = a + 1; c = a + 3; } break;
        }
        if (!(v[a].rhw > 1e-6f) || !(v[b].rhw > 1e-6f) || !(v[c].rhw > 1e-6f) ||
            !(v[a].z >= 0.0f) || !(v[b].z >= 0.0f) || !(v[c].z >= 0.0f) ||
            v[a].z > 1.0f || v[b].z > 1.0f || v[c].z > 1.0f ||
            !(v[a].x == v[a].x) || !(v[b].x == v[b].x) || !(v[c].x == v[c].x))
            continue;
        q[m++] = v[a]; q[m++] = v[b]; q[m++] = v[c];
    }
    g_nv_draw_has_uv = (lay_uv >= 0);
    g_nv_draw_inline = 0;
    if (!m) { g_pg.gtss_valid = 0; g_pg.tss3_valid = 0; g_pg.tss1_valid = 0; g_pg.tss0_alpha_valid = 0; return 1; }
    nv_apply_draw_state_cpu(dev, q, m, 0);
    g_pg.gtss_valid = 0; g_pg.tss3_valid = 0; g_pg.tss1_valid = 0; g_pg.tss0_alpha_valid = 0;
    nv_fit_to_backbuffer(q, m, 0);
    {   DWORD prev_vs = 0;
        int clipped = nv_apply_window_clip(0);
        HRESULT got = dev->lpVtbl->GetVertexShader(dev, &prev_vs);
        dev->lpVtbl->BeginScene(dev);
        dev->lpVtbl->SetVertexShader(dev, D3DFVF_XYZRHW | D3DFVF_DIFFUSE | D3DFVF_TEX1);
        nv_mtrace_draw("inline-tris-3d", q, m);
        dev->lpVtbl->DrawPrimitiveUP(dev, D3DPT_TRIANGLELIST, m / 3, q, sizeof(OutputVertex));
        if (clipped) { extern void d3d8_ResetScissorRect(void); d3d8_ResetScissorRect(); }
        if (got == 0) dev->lpVtbl->SetVertexShader(dev, prev_vs);
    }
    g_pg_host.stats.draw_calls++;
    g_pg_host.stats.vertices_submitted += num_verts;
    return 1;
}

/* Vertex reuse within one batch.
 *
 * Indexed batches repeat most of their indices -- only 50-65% of the indices
 * in a frame are distinct -- and every repeat used to fetch, transform and
 * light the same vertex again. A vertex's output depends only on its index
 * and on GPU state, which is fixed for the batch, and nothing modifies out[]
 * until the whole batch is built (the colour fold, nv_fit_to_backbuffer and
 * the clipper all run afterwards), so a repeat copies the vertex built the
 * first time. The table is indexed by (index - lowest index of the batch):
 * the widest batch measured spans 21,646 indices, and a wider one simply
 * builds every vertex as before. */
static uint32_t s_vstamp[NV_VREUSE_N], s_vslot[NV_VREUSE_N], s_vgen;

static int nv_vreuse_begin(const uint32_t *idx, uint32_t n, uint32_t *lo_out)
{
    uint32_t i, lo = 0xFFFFFFFFu, hi = 0;
    for (i = 0; i < n; i++) {
        if (idx[i] < lo) lo = idx[i];
        if (idx[i] > hi) hi = idx[i];
    }
    if (n == 0 || hi - lo >= NV_VREUSE_N) return 0;
    if (++s_vgen == 0) { memset(s_vstamp, 0, sizeof s_vstamp); s_vgen = 1; }
    *lo_out = lo;
    return 1;
}

/* Build out[pos] for `index`, or copy it if this batch already built it. */
static void nv_vreuse_build(uint32_t index, uint32_t lo, OutputVertex *out,
                            uint32_t pos, const NvBatchCtx *ctx)
{
    uint32_t d = index - lo;
    if (s_vstamp[d] == s_vgen) {
        out[pos] = out[s_vslot[d]];
    } else {
        nv_build_array_vertex(index, &out[pos], ctx);
        s_vstamp[d] = s_vgen;
        s_vslot[d] = pos;
    }
}

/* ---- GPU fixed-function path --------------------------------------------
 *
 * Array draws that take the fixed-function path are handed to a vertex
 * shader (d3d8_nv2aff.h) as packed object-space vertices plus the per-draw
 * constants the CPU math used. The composite matrix, the viewport origin,
 * the window fit and the z range fold into one clip matrix:
 *   xs = (c.x/c.w + ox) * sx          (nv_transform_clip, nv_fit_to_backbuffer)
 *   clip.x = (2 xs / SW - 1) * c.w     (the XYZRHW vertex shader)
 *          = (2 sx / SW) (c.x + ox c.w) - c.w
 * and likewise for y (flipped) and z (c.z / zrange); the near-plane clipper's
 * two planes (W > 0.01, Z >= 0) become clip distances. Everything else --
 * lighting, colour quantisation, the combiner-factor fold -- is the CPU
 * code ported operation for operation.
 *
 * Draws the shader cannot reproduce stay on the CPU path: transform-program
 * draws, points and lines, the frame-buffer-sampling (Omega) draws, batches
 * whose vertex colour summary cannot be derived from the inputs, and
 * anything with a failed or non-finite fetch. */
/* NV2A register combiners, decoded straight from the pushbuffer registers
 * (xemu's psh.c layout). Each input byte: bits 3:0 register, bit 4 alpha
 * replicate, bits 7:5 mapping. Output words: 3:0 CD dst, 7:4 AB dst,
 * 11:8 SUM dst, 12 CD dot, 13 AB dot, 14 mux, 17:15 op. */
static void nv_comb_input(uint32_t b, NV2ACombinerInput *in, int final)
{
    uint32_t r = b & 0xFu;
    if (final && r == 0xEu)      r = NV2A_REG_V1R0_SUM;    /* SPEC_R0_SUM */
    else if (final && r == 0xFu) r = NV2A_REG_EF_PROD;
    in->reg = (NV2ACombinerRegister)r;
    in->alpha_rep = (int)((b >> 4) & 1u);
    in->mapping = (NV2AInputMapping)((b >> 5) & 7u);
}
static void nv_comb_output(uint32_t w, NV2ACombinerOutput *o, int alpha)
{
    uint32_t op = (w >> 15) & 7u;
    o->cd_dst  = (NV2ACombinerRegister)(w & 0xFu);
    o->ab_dst  = (NV2ACombinerRegister)((w >> 4) & 0xFu);
    o->sum_dst = (NV2ACombinerRegister)((w >> 8) & 0xFu);
    o->cd_dot  = alpha ? 0 : (int)((w >> 12) & 1u);
    o->ab_dot  = alpha ? 0 : (int)((w >> 13) & 1u);
    o->mux_sum = (int)((w >> 14) & 1u);
    o->output_map = (op == 6u) ? NV2A_OUT_SHIFTRIGHT_1 : (op <= 4u ? (NV2AOutputMapping)op : NV2A_OUT_IDENTITY);
    o->cd_blue_alpha = alpha ? 0 : (int)((w >> 18) & 1u);   /* 2026-12-20: CD / AB_BLUE_TO_ALPHA (xemu psh.c) */
    o->ab_blue_alpha = alpha ? 0 : (int)((w >> 19) & 1u);
}
static void nv_build_combiner_state(NV2ACombinerState *cs)
{
    uint32_t ctl = NVREG(0x1E60), n = ctl & 0xFFu, i, k;
    memset(cs, 0, sizeof *cs);
    if (n < 1) n = 1;
    if (n > 8) n = 8;
    cs->num_stages = (int)n;
    for (i = 0; i < n; i++) {
        uint32_t ci = NVREG(0x0AC0 + 4 * i), ai = NVREG(0x0260 + 4 * i);
        for (k = 0; k < 4; k++) {
            nv_comb_input((ci >> (24 - 8 * k)) & 0xFFu, &cs->stages[i].rgb_input[k], 0);
            nv_comb_input((ai >> (24 - 8 * k)) & 0xFFu, &cs->stages[i].alpha_input[k], 0);
        }
        nv_comb_output(NVREG(0x1E40 + 4 * i), &cs->stages[i].rgb_output, 0);
        nv_comb_output(NVREG(0x0AA0 + 4 * i), &cs->stages[i].alpha_output, 1);
        /* CONTROL bit 12 / 16: one factor 0 / factor 1 for every stage */
        cs->c0[i] = NVREG(0x0A60 + 4 * ((ctl & 0x1000u) ? 0 : i));
        cs->c1[i] = NVREG(0x0A80 + 4 * ((ctl & 0x10000u) ? 0 : i));
    }
    {
        uint32_t w0 = NVREG(0x0288), w1 = NVREG(0x028C);
        nv_comb_input((w0 >> 24) & 0xFFu, &cs->final_input[0], 1);
        nv_comb_input((w0 >> 16) & 0xFFu, &cs->final_input[1], 1);
        nv_comb_input((w0 >>  8) & 0xFFu, &cs->final_input[2], 1);
        nv_comb_input( w0        & 0xFFu, &cs->final_input[3], 1);
        nv_comb_input((w1 >> 24) & 0xFFu, &cs->final_input[4], 1);
        nv_comb_input((w1 >> 16) & 0xFFu, &cs->final_input[5], 1);
        nv_comb_input((w1 >>  8) & 0xFFu, &cs->final_input[6], 1);
    }
    cs->final_c0 = NVREG(0x1E20);
    cs->final_c1 = NVREG(0x1E24);
    for (i = 0; i < 4; i++) {
        uint32_t m = (g_pg.shader_prog >> (5 * i)) & 0x1Fu;
        cs->tex_mode[i] = (g_pg.tex[i].enabled && m == 1u) ? NV2A_TEXMODE_2D : NV2A_TEXMODE_NONE;
        /* rollback.494: TEXCTL0 bit 2, ALPHAKILLEN (D3DTSS_ALPHAKILL) */
        if (cs->tex_mode[i] != NV2A_TEXMODE_NONE && (g_pg.tex[i].control0 & 4u)) cs->alpha_kill |= 1u << i;
    }
}

/* Specular power from SET_SPECULAR_PARAMS[0]. The XDK's SetMaterial
 * (sub_001E6B50 / sub_001E1D70) fits pow(x, Power) with coefficients
 * interpolated from a table indexed by 3*log2(Power); param 0 comes from the
 * table at 0x1EA158, reproduced here, so the table walk inverts it exactly
 * (DOA3's materials come out at 10, 13, 15, 20 and 49). */
static float nv_spec_power(float a)
{
    static const float tab[32] = {
        0.0f, -0.0233529992f, -0.0951199979f, -0.170208007f, -0.251038015f, -0.336207986f,
        -0.421539009f, -0.503633976f, -0.57959199f, -0.647660017f, -0.708580017f, -0.760208011f,
        -0.803673029f, -0.840165019f, -0.87134397f, -0.896104991f, -0.916456997f, -0.933261991f,
        -0.946506977f, -0.957755029f, -0.966165006f, -0.972847998f, -0.978412986f, -0.983217001f,
        -0.986470997f, -0.988777995f, -0.991837025f, -0.993452013f, -0.994839013f, -0.995433986f,
        -0.996689975f, -1.0f };
    int i;
    if (!(a < 0.0f)) return 1.0f;
    for (i = 0; i < 31; i++)
        if (a <= tab[i] && a >= tab[i + 1]) {
            float d = tab[i + 1] - tab[i];
            float t = (float)i + ((d != 0.0f) ? (a - tab[i]) / d : 0.0f);
            return powf(2.0f, t / 3.0f);
        }
    return 128.0f;
}

/* Does the final combiner read the specular colour (V1, or the V1+R0 sum)? */
static int nv_final_reads_v1(void)
{
    uint32_t w0 = NVREG(0x0288), w1 = NVREG(0x028C);
    int k;
    for (k = 0; k < 4; k++) { uint32_t r = (w0 >> (8 * k)) & 0xFu; if (r == 5u || r == 0xEu) return 1; }
    for (k = 1; k < 4; k++) { uint32_t r = (w1 >> (8 * k)) & 0xFu; if (r == 5u || r == 0xEu) return 1; }
    return 0;
}

/* Upload/bind the texture of stage `stage` (1-3) through the stage-0 cache
 * path: get_dynamic_texture reads tex[0], so swap the stage in and out. */
static IDirect3DTexture8 *get_dynamic_texture(IDirect3DDevice8 *dev);
static IDirect3DTexture8 *nv_stage_texture(IDirect3DDevice8 *dev, int stage)
{
    IDirect3DTexture8 *t;
    unsigned char save0[sizeof g_pg.tex[0]];
    IDirect3DTexture8 *sdt = g_pg_host.dyn_tex;
    uint32_t so = g_pg_host.dyn_src_off, sw = g_pg_host.dyn_w, sh = g_pg_host.dyn_h, sf = g_pg_host.dyn_fmt, sl = g_pg_host.dyn_levels;
    int sv = g_pg_host.dyn_src_valid;
    memcpy(save0, &g_pg.tex[0], sizeof save0);
    memcpy(&g_pg.tex[0], &g_pg.tex[stage], sizeof save0);
    t = get_dynamic_texture(dev);
    memcpy(&g_pg.tex[0], save0, sizeof save0);
    g_pg_host.dyn_tex = sdt; g_pg_host.dyn_src_off = so; g_pg_host.dyn_w = sw; g_pg_host.dyn_h = sh;
    g_pg_host.dyn_fmt = sf; g_pg_host.dyn_levels = sl; g_pg_host.dyn_src_valid = sv;
    return t;
}

static Nv2aFFVertex *s_gv;  static uint32_t s_gv_cap;
/* Method-trace only: where the last GPU draw's vertices land (guest pixels,
 * c.xy/w through the composite matrix), its w range and how many vertices
 * are behind the camera (w <= 0). */
extern int      g_d3d8_draw_probe;        /* d3d8_device.c */
extern uint64_t g_d3d8_probe_pixels;
extern int      g_d3d8_probe_rt;
extern float    g_d3d8_probe_vp[4];
extern long     g_d3d8_probe_sc[4];
static float    s_dbg_box[8];     /* x0, y0, x1, y1, wmin, wmax, z/w min, z/w max */
static unsigned s_dbg_behind, s_dbg_n;
static uint16_t     *s_gi;  static uint32_t s_gi_cap;
static uint16_t     *s_gs;  static uint32_t s_gs_cap;   /* source index -> packed slot */
uint32_t g_gpuff_stat[4];   /* 0 = GPU draws, 1 = CPU fallbacks, 2 = GPU verts, 3 = dropped (non-finite) */

static int nv_attr_enabled(int slot)
{
    uint32_t fmt = g_pg.attr_fmt[slot], base = g_pg.attr_off[slot];
    return ((fmt >> 4) & 0xF) != 0 && base != 0 && base < 0x08000000u;
}

/* nv_fetch_attr with the format decoded once per draw instead of once per
 * attribute per vertex: host pointer, stride, type, component count and the
 * highest index whose 16 bytes still lie inside guest RAM (the same bound
 * nv_fetch_attr checks per call). Reads give exactly nv_fetch_attr's
 * results. */
typedef struct {
    const uint8_t *p;
    uint32_t stride, type, count, max_index;
} NvAttrReader;

static int nv_attr_reader(int slot, NvAttrReader *r)
{
    extern ptrdiff_t g_xbox_mem_offset;
    uint32_t fmt = g_pg.attr_fmt[slot], base = g_pg.attr_off[slot];
    r->type = fmt & 0xF;
    r->count = (fmt >> 4) & 0xF;
    r->stride = fmt >> 8;
    if (r->count == 0 || base == 0 || base >= 0x08000000u) return 0;
    if (r->type != 0 && r->type != 1 && r->type != 2 && r->type != 4 && r->type != 5) return 0;
    if (base + 16u > 0x08000000u) return 0;
    r->max_index = r->stride ? (0x08000000u - 16u - base) / r->stride : 0xFFFFFFFFu;
    if (r->count > 4) r->count = 4;
    r->p = (const uint8_t *)((uintptr_t)base + g_xbox_mem_offset);
    return 1;
}

/* Components 0..count-1 into out[], the rest left as the caller set them. */
static __inline void nv_attr_read(const NvAttrReader *r, uint32_t index, float *out)
{
    const uint8_t *p = r->p + (size_t)index * r->stride;
    uint32_t c, n = r->count;
    switch (r->type) {
    case 2:   /* float32, the common case: fixed-size copies */
        switch (n) {
        case 4: memcpy(out, p, 16); break;
        case 3: memcpy(out, p, 12); break;
        case 2: memcpy(out, p, 8); break;
        default: memcpy(out, p, 4); break;
        }
        break;
    case 0: case 4:
        for (c = 0; c < n; c++) out[c] = (float)p[c] * (1.0f / 255.0f);
        break;
    case 1:
        for (c = 0; c < n; c++) { int16_t v; memcpy(&v, p + c * 2, 2); out[c] = (float)v * (1.0f / 32767.0f); }
        break;
    default:   /* 5 */
        for (c = 0; c < n; c++) { int16_t v; memcpy(&v, p + c * 2, 2); out[c] = (float)v; }
        break;
    }
}

/* The colour nv_fetch_attr reports: only ubyte formats have one. */
static __inline uint32_t nv_attr_color(const NvAttrReader *r, uint32_t index, uint32_t dflt)
{
    const uint8_t *p = r->p + (size_t)index * r->stride;
    uint32_t c;
    if (r->type == 0) { memcpy(&c, p, 4); return c; }
    if (r->type == 4) return ((uint32_t)p[3] << 24) | ((uint32_t)p[0] << 16) | ((uint32_t)p[1] << 8) | (uint32_t)p[2];
    return dflt;
}

/* Snapshot all bytes a fixed-function pack can read. Merge overlapping
 * interleaved streams, but conservatively include gaps and a full 16 bytes
 * at the last vertex. Reject overflow and excessively sparse spans. */
static int nv_geometry_inputs(NvGeometryKey *key,NvGeometrySpan spans[5],unsigned *ns,
                              uint32_t mask,int prim,int quads)
{
    static const unsigned slots[5]={0,2,3,9,10};
    uint32_t lo=UINT32_MAX,hi=0;size_t total=(size_t)g_pg.idx_count*4;
    memset(key,0,sizeof(*key));*ns=0;
    if(!g_pg.idx_count || total>NV_GEOM_SOURCE_LIMIT)return 0;
    for(unsigned i=0;i<g_pg.idx_count;i++){if(g_pg.idx[i]<lo)lo=g_pg.idx[i];if(g_pg.idx[i]>hi)hi=g_pg.idx[i];}
    key->count=g_pg.idx_count;key->prim=prim;key->quads=quads;key->mask=mask;
    key->fp_control=_mm_getcsr()&0xFFC0u; /* conversion rounding/denormal policy */
    for(unsigned i=0;i<5;i++)if(mask&(1u<<i)){
        uint32_t fmt=g_pg.attr_fmt[slots[i]],off=g_pg.attr_off[slots[i]],stride=fmt>>8;
        uint64_t begin=(uint64_t)off+(uint64_t)lo*stride,end=(uint64_t)off+(uint64_t)hi*stride+16;
        if(!off || !((fmt>>4)&15) || begin>=0x08000000u || end>0x08000000u || end-begin>NV_GEOM_SOURCE_LIMIT)return 0;
        key->fmt[i]=fmt;key->off[i]=off;
        NvGeometrySpan span={(uint32_t)begin,(uint32_t)(end-begin)};
        unsigned j=(*ns)++;
        while(j && spans[j-1].address>span.address){spans[j]=spans[j-1];--j;}
        spans[j]=span;
    }
    unsigned count=0;
    for(unsigned i=0;i<*ns;i++){
        if(count && spans[i].address<=spans[count-1].address+spans[count-1].size){
            uint32_t end=spans[i].address+spans[i].size;
            if(end>spans[count-1].address+spans[count-1].size)spans[count-1].size=end-spans[count-1].address;
        }else spans[count++]=spans[i];
    }
    *ns=count;for(unsigned i=0;i<count;i++)total+=spans[i].size;
    return total<=NV_GEOM_SOURCE_LIMIT;
}

/* 1 = drawn (or legitimately dropped) on the GPU, 0 = use the CPU path. */
/* Per-draw timing of the GPU fixed-function path (always on since
 * 0.0.185): QPC ticks per phase, summed over successful draws and
 * reported every 5 s as [DRAWTIME] by recomp_manual.c. */
LONGLONG g_doa3_dt[6];       /* fetch, state, constants, combiners, d3d draw, cleanup */
unsigned g_doa3_dt_n;        /* timed draws (one in 16, 0.0.192) */
unsigned g_doa3_dt_all;      /* every GPU-path draw */
static int nv_gpu_ff_submit(IDirect3DDevice8 *dev, const NvBatchCtx *ctx, int prim, int is_quads)
{
    uint32_t n = g_pg.idx_count, i, lo = 0, nv = 0, ni = 0, need_idx;
    int has_color, has_uv, has_uv1, need_nrm, tex_gen[2], lit, all_zero = 1, k;
    Nv2aFFConstants cb;
    int use_comb = 0, want_nrm;
    uint32_t bound_mask = 0;
    NvAttrReader r_pos, r_nrm, r_uv1, r_col, r_uv;
    NvDrawSummary sum;
    NvPostOps post;
    NvGeometryKey geometry_key;
    NvGeometrySpan geometry_spans[5];unsigned geometry_ns=0;
    NvGeometryEntry *geometry=NULL;
    uint64_t geometry_hash=0;
    int geometry_valid=0,geometry_hit=0;
    const Nv2aFFVertex *draw_verts;
    const uint16_t *draw_indices;
    extern ptrdiff_t g_xbox_mem_offset;
    const unsigned char *geometry_ram=(const unsigned char *)(uintptr_t)g_xbox_mem_offset;

    /* Always timed (0.0.185): six QPC reads per GPU draw, so every log has
     * the 5-second [DRAWTIME] split next to [PERF-5S]. */
    /* 0.0.192: one draw in 16 is timed -- at ~3,000 draws a frame the seven
     * QPC reads per draw cost more than half a millisecond (the profile put
     * ~6.6% of the frame in ntdll). The averages are unchanged. */
    static unsigned s_dt_tick;
    LONGLONG dt0 = ((++s_dt_tick & 15u) == 0) ? doa3_perf_now() : 0, dt1 = 0, dt2 = 0, dt3 = 0, dt4 = 0, dt5 = 0;
    if (ctx->run_program || !g_pg.composite_seen || !d3d8_Nv2aFF_Available()) return 0;
    if (prim != D3DPT_TRIANGLELIST && prim != D3DPT_TRIANGLESTRIP && prim != D3DPT_TRIANGLEFAN) return 0;
    if (g_pg.tex[0].offset && nv_samples_framebuffer(g_pg.tex[0].offset)) return 0;
    for (i = 0; i < 16; i++) if (!isfinite(g_pg.composite[i])) return 0;
    if (!nv_attr_enabled(0)) return 0;
    lit       = ctx->lit && nv_attr_enabled(2);
    has_color = nv_attr_enabled(3);
    has_uv    = nv_attr_enabled(9);
    has_uv1   = nv_attr_enabled(10);
    need_nrm = 0;
    for (k = 0; k < 2; k++) {
        /* S drives texgen: DOA3 sets S/T/R together. Zack's silver suit
         * uses stage 0, while most layered environment maps use stage 1. */
        uint32_t tg = NVREG(0x03C0 + 16 * k);
        tex_gen[k] = (tg == 0x8512u) ? 1 : (tg == 0x2402u) ? 2 : (tg == 0x8511u) ? 3 : (tg == 0x2400u) ? 4 : 0;
        need_nrm |= (tex_gen[k] >= 1 && tex_gen[k] <= 3) && g_pg.tex[k].enabled;
    }
    if (!has_color && lit) {
        /* The colour summary (is every colour 0?) needs the lit colours'
         * alpha to be non-zero to be decidable without lighting on the CPU. */
        int a = (int)(g_pg.material_alpha * 255.0f + 0.5f);
        if (a <= 0) return 0;
    }
    if(!force_geometry_rebuild){
        uint32_t mask=1u | ((lit || (need_nrm && nv_attr_enabled(2))) ? 2u:0u) |
            (has_color ? 4u:0u) | (has_uv ? 8u:0u) | (has_uv1 ? 16u:0u);
        geometry_valid=nv_geometry_inputs(&geometry_key,geometry_spans,&geometry_ns,mask,prim,is_quads);
        if(geometry_valid){
            geometry_hash=nv_geometry_hash(&geometry_key,g_pg.idx);
            geometry=nv_geometry_find(&g_geometry,&geometry_key,geometry_spans,geometry_ns,g_pg.idx,geometry_ram,geometry_hash);
            if(geometry){
                nv=geometry->nv;ni=geometry->ni;all_zero=geometry->all_zero;geometry_hit=1;
                draw_verts=geometry->verts;draw_indices=geometry->indices;goto geometry_ready;
            }
        }
    }
    if (!nv_vreuse_begin(g_pg.idx, n, &lo)) return 0;

    need_idx = is_quads ? (n / 4) * 6 : (prim == D3DPT_TRIANGLEFAN ? (n - 2) * 3 : n);
    if (s_gv_cap < n)        { void *b = realloc(s_gv, n * sizeof *s_gv); if (!b) return 0; s_gv = b; s_gv_cap = n; }
    if (s_gi_cap < need_idx) { void *b = realloc(s_gi, need_idx * sizeof *s_gi); if (!b) return 0; s_gi = b; s_gi_cap = need_idx; }
    if (s_gs_cap < n)        { void *b = realloc(s_gs, n * sizeof *s_gs); if (!b) return 0; s_gs = b; s_gs_cap = n; }

    /* The attribute formats are fixed for the batch: decode them once. A
     * format nv_fetch_attr cannot read sends the batch to the CPU path, as a
     * failed fetch did. */
    want_nrm = lit || (need_nrm && nv_attr_enabled(2));
    if (!nv_attr_reader(0, &r_pos)) return 0;
    if (want_nrm  && !nv_attr_reader(2, &r_nrm)) return 0;
    if (has_uv1   && !nv_attr_reader(10, &r_uv1)) return 0;
    if (has_color && !nv_attr_reader(3, &r_col)) return 0;
    if (has_uv    && !nv_attr_reader(9, &r_uv)) return 0;

    /* Pack each unique vertex once; map every source index to its slot. */
    for (i = 0; i < n; i++) {
        uint32_t idx = g_pg.idx[i], d = idx - lo;
        if (s_vstamp[d] == s_vgen) { s_gs[i] = (uint16_t)s_vslot[d]; continue; }
        {
            Nv2aFFVertex *v = &s_gv[nv];
            if (nv >= 65535) return 0;
            if (idx > r_pos.max_index) return 0;
            v->pos[0] = v->pos[1] = v->pos[2] = 0.0f; v->pos[3] = 1.0f;
            nv_attr_read(&r_pos, idx, v->pos);
            if (!isfinite(v->pos[0]) || !isfinite(v->pos[1]) || !isfinite(v->pos[2]) || !isfinite(v->pos[3])) {
                g_gpuff_stat[3]++;              /* the CPU path drops such a batch too */
                return 1;
            }
            if (want_nrm) {
                float tmp[4] = { 0.0f, 0.0f, 0.0f, 1.0f };
                if (idx > r_nrm.max_index) return 0;
                nv_attr_read(&r_nrm, idx, tmp);
                v->nrm[0] = tmp[0]; v->nrm[1] = tmp[1]; v->nrm[2] = tmp[2];
            } else { v->nrm[0] = v->nrm[1] = v->nrm[2] = 0.0f; }
            if (has_uv1) {
                float tmp[4] = { 0.0f, 0.0f, 0.0f, 1.0f };
                if (idx > r_uv1.max_index) return 0;
                nv_attr_read(&r_uv1, idx, tmp);
                v->uv1[0] = tmp[0]; v->uv1[1] = tmp[1];
            } else { v->uv1[0] = v->uv1[1] = 0.0f; }
            if (has_color) {
                if (idx > r_col.max_index) return 0;
                v->color = nv_attr_color(&r_col, idx, 0xFFFFFFFFu);
                if (v->color) all_zero = 0;
            } else v->color = 0xFFFFFFFFu;
            if (has_uv) {
                float tmp[4] = { 0.0f, 0.0f, 0.0f, 1.0f };
                if (idx > r_uv.max_index) return 0;
                nv_attr_read(&r_uv, idx, tmp);
                v->uv[0] = tmp[0]; v->uv[1] = tmp[1];
            } else { v->uv[0] = v->uv[1] = 0.0f; }
            s_vstamp[d] = s_vgen; s_vslot[d] = nv;
            s_gs[i] = (uint16_t)nv;
            nv++;
        }
    }
    /* Ultrawide camera overlay (0.0.168). Genra's final stage draws a sheet of
     * animated flames locked to the camera: every vertex at the same small w
     * (0.35), additive, sized to overfill a 16:9 picture. The ultrawide
     * projection widens the view around it, so at 21:9 and 32:9 it covered
     * only the middle. A blended draw whose vertices all share one w and that
     * covers the whole centred 16:9 area and the full height is stretched
     * horizontally about the screen centre by (display aspect)/(16:9), the
     * width it covers at 16:9. World geometry never has a single w.
     * (0.0.169) The sheet's w varies slightly as the camera moves, so the
     * vertices only have to agree within 1%; a draw that already spans
     * the full width is left alone. */
    int overlay_stretch = 0;
    float overlay_k = 1.0f;
    if (video_is_ultrawide() && g_pg.blend_enable && nv >= 3 && nv <= 256 &&
        !d3d8_OffscreenTargetActive()) {
        extern FILE *g_doa3_mtrace;
        unsigned sw = (g_pg.surface_clip_h >> 16) & 0xFFFF, sh = (g_pg.surface_clip_v >> 16) & 0xFFFF;
        float ox = g_pg.vp_offset[0], oy = g_pg.vp_offset[1];
        float x0 = 1e30f, x1 = -1e30f, y0 = 1e30f, y1 = -1e30f, wmin = 1e30f, wmax = -1e30f;
        uint32_t v;
        int ok = sw && sh;
        if (!(ox >= 0.0f && oy >= 0.0f && ox < (float)sw && oy < (float)sh)) { ox = 0.0f; oy = 0.0f; }
        for (v = 0; v < nv && ok; v++) {
            const float *in = s_gv[v].pos;
            float c[4]; int r;
            for (r = 0; r < 4; r++)
                c[r] = in[0] * g_pg.composite[r * 4 + 0] + in[1] * g_pg.composite[r * 4 + 1] +
                       in[2] * g_pg.composite[r * 4 + 2] + in[3] * g_pg.composite[r * 4 + 3];
            if (!(c[3] > 0.0f)) { ok = 0; break; }
            if (c[3] < wmin) wmin = c[3]; if (c[3] > wmax) wmax = c[3];
            c[0] = c[0] / c[3] + ox; c[1] = c[1] / c[3] + oy;
            if (c[0] < x0) x0 = c[0]; if (c[0] > x1) x1 = c[0];
            if (c[1] < y0) y0 = c[1]; if (c[1] > y1) y1 = c[1];
        }
        if (ok && wmax - wmin <= 1e-2f * wmin + 1e-6f) {
            float ar = video_display_aspect(video_get_aspect());
            float half = (float)sw * 0.5f * (16.0f / 9.0f) / ar;      /* half the 16:9 area */
            float mid = (float)sw * 0.5f;
            if (x0 <= mid - half + 2.0f && x1 >= mid + half - 2.0f &&
                y0 <= 2.0f && y1 >= (float)sh - 2.0f &&
                !(x0 <= 2.0f && x1 >= (float)sw - 2.0f)) {     /* not already full width */
                overlay_stretch = 1;
                overlay_k = ar / (16.0f / 9.0f);
            }
        }
        if (g_doa3_mtrace && ok && wmax < 4.0f && x1 - x0 > (float)sw * 0.25f)
            fprintf(g_doa3_mtrace, "@OVERLAY verts %u w[%.5f,%.5f] box(%.1f,%.1f)-(%.1f,%.1f) surface %ux%u -> %s\n",
                    nv, wmin, wmax, x0, y0, x1, y1, sw, sh, overlay_stretch ? "stretched" : "left");
    }
    {   extern FILE *g_doa3_mtrace;
        if (g_doa3_mtrace) {
            uint32_t v;
            s_dbg_box[0] = s_dbg_box[1] = s_dbg_box[4] = s_dbg_box[6] = 1e30f;
            s_dbg_box[2] = s_dbg_box[3] = s_dbg_box[5] = s_dbg_box[7] = -1e30f;
            s_dbg_behind = 0; s_dbg_n = nv;
            for (v = 0; v < nv; v++) {
                const float *in = s_gv[v].pos;
                float c[4]; int r;
                for (r = 0; r < 4; r++)
                    c[r] = in[0] * g_pg.composite[r * 4 + 0] + in[1] * g_pg.composite[r * 4 + 1] +
                           in[2] * g_pg.composite[r * 4 + 2] + in[3] * g_pg.composite[r * 4 + 3];
                if (c[3] < s_dbg_box[4]) s_dbg_box[4] = c[3];
                if (c[3] > s_dbg_box[5]) s_dbg_box[5] = c[3];
                if (c[3] <= 0.0f) { s_dbg_behind++; continue; }
                c[0] /= c[3]; c[1] /= c[3]; c[2] /= c[3];
                if (c[2] < s_dbg_box[6]) s_dbg_box[6] = c[2];
                if (c[2] > s_dbg_box[7]) s_dbg_box[7] = c[2];
                if (c[0] < s_dbg_box[0]) s_dbg_box[0] = c[0];
                if (c[1] < s_dbg_box[1]) s_dbg_box[1] = c[1];
                if (c[0] > s_dbg_box[2]) s_dbg_box[2] = c[0];
                if (c[1] > s_dbg_box[3]) s_dbg_box[3] = c[1];
            }
        }
    }
    if (is_quads) {
        uint32_t q;
        for (q = 0; q + 3 < n; q += 4) {
            s_gi[ni++] = s_gs[q + 0]; s_gi[ni++] = s_gs[q + 1]; s_gi[ni++] = s_gs[q + 2];
            s_gi[ni++] = s_gs[q + 0]; s_gi[ni++] = s_gs[q + 2]; s_gi[ni++] = s_gs[q + 3];
        }
    } else if (prim == D3DPT_TRIANGLEFAN) {
        for (i = 2; i < n; i++) { s_gi[ni++] = s_gs[0]; s_gi[ni++] = s_gs[i - 1]; s_gi[ni++] = s_gs[i]; }
    } else {
        for (i = 0; i < n; i++) s_gi[ni++] = s_gs[i];
    }
    if (ni < 3) return 1;
    draw_verts=s_gv;draw_indices=s_gi;
    if(geometry_valid)geometry=nv_geometry_store(&g_geometry,&geometry_key,geometry_spans,geometry_ns,
        g_pg.idx,geometry_ram,geometry_hash,s_gv,nv,s_gi,ni,all_zero);

geometry_ready:

    /* The vertex colour summary, from the inputs. */
    if (has_color)              sum.all_zero = all_zero;
    else if (lit)               sum.all_zero = 0;             /* alpha != 0, checked above */
    else if (ctx->ambient_only) {
        float c4[4] = { g_pg.scene_ambient[0] + g_pg.emission[0], g_pg.scene_ambient[1] + g_pg.emission[1],
                        g_pg.scene_ambient[2] + g_pg.emission[2], g_pg.material_alpha };
        sum.all_zero = (nv_pack_color(c4) == 0);
    } else                      sum.all_zero = 0;             /* white */
    sum.max_u = sum.max_v = 0.0f;                              /* no frame-buffer sampling here */

    g_nv_draw_has_uv = 1;
    g_nv_draw_inline = 0;
    memset(&post, 0, sizeof post);
    if (dt0) dt1 = doa3_perf_now();
    nv_apply_draw_state(dev, &sum, &post);
    g_pg.gtss_valid = 0;
    g_pg.tss3_valid = 0;
    g_pg.tss1_valid = 0;
    g_pg.tss0_alpha_valid = 0;
    if (dt0) dt2 = doa3_perf_now();

    /* Constants. */
    memset(&cb, 0, sizeof cb);
    {
        float zrange = (((g_pg.surface_fmt >> 4) & 0xF) == 1) ? 65535.0f : 16777215.0f;
        float ox = g_pg.vp_offset[0], oy = g_pg.vp_offset[1];
        unsigned sw = (g_pg.surface_clip_h >> 16) & 0xFFFF, sh = (g_pg.surface_clip_v >> 16) & 0xFFFF;
        unsigned bw = d3d8_GetBackbufferWidth(), bh = d3d8_GetBackbufferHeight();
        float sx = 1.0f, sy = 1.0f, kx, ky;
        if (!(ox >= 0.0f && oy >= 0.0f && sw && sh && ox < (float)sw && oy < (float)sh)) { ox = 0.0f; oy = 0.0f; }
        if (sw && sh && bw && bh && !(sw == bw && sh == bh)) { sx = (float)bw / (float)sw; sy = (float)bh / (float)sh; }
        float preview_shift = nv_menu_preview_shift(bw, sw);
        kx = 2.0f * sx / (float)bw;
        ky = 2.0f * sy / (float)bh;
        for (k = 0; k < 4; k++) {
            float r0 = g_pg.composite[0 * 4 + k], r1 = g_pg.composite[1 * 4 + k];
            float r2 = g_pg.composite[2 * 4 + k], r3 = g_pg.composite[3 * 4 + k];
            cb.clip[0][k] =  kx * r0 + (kx * ox - 1.0f + 2.0f * preview_shift / (float)bw) * r3;
            cb.clip[1][k] = -ky * r1 + (1.0f - ky * oy) * r3;
            cb.clip[2][k] =  r2 / zrange;
            cb.clip[3][k] =  r3;
        }
        if (overlay_stretch && preview_shift == 0.0f)
            for (k = 0; k < 4; k++) cb.clip[0][k] *= overlay_k;
    }
    for (k = 0; k < 3; k++) { int j; for (j = 0; j < 4; j++) cb.mv[k][j] = g_mv[k * 4 + j]; }
    for (k = 0; k < 4; k++) {
        uint32_t t = ctx->ltype[k];
        if (!t) continue;
        if (t == 1) { cb.light_dir[k][0] = ctx->dir_n[k][0]; cb.light_dir[k][1] = ctx->dir_n[k][1]; cb.light_dir[k][2] = ctx->dir_n[k][2]; cb.light_dir[k][3] = 1.0f; }
        else        { cb.light_dir[k][0] = g_pg.light[k].pos[0]; cb.light_dir[k][1] = g_pg.light[k].pos[1]; cb.light_dir[k][2] = g_pg.light[k].pos[2]; cb.light_dir[k][3] = (float)t; }
        if (t == 3) {
            int j;
            for (j = 0; j < 4; j++) cb.light_spot_dir[k][j] = g_pg.light[k].spot_dir[j];
            for (j = 0; j < 3; j++) cb.light_spot_fall[k][j] = g_pg.light[k].spot_fall[j];
        }
        cb.light_amb[k][0] = g_pg.light[k].amb[0]; cb.light_amb[k][1] = g_pg.light[k].amb[1]; cb.light_amb[k][2] = g_pg.light[k].amb[2];
        cb.light_dif[k][0] = g_pg.light[k].dif[0]; cb.light_dif[k][1] = g_pg.light[k].dif[1]; cb.light_dif[k][2] = g_pg.light[k].dif[2];
        cb.light_att[k][0] = g_pg.light[k].att[0]; cb.light_att[k][1] = g_pg.light[k].att[1]; cb.light_att[k][2] = g_pg.light[k].att[2];
        cb.light_att[k][3] = g_pg.light[k].range;
    }
    for (k = 0; k < 3; k++) cb.ambemis[k] = g_pg.scene_ambient[k] + g_pg.emission[k];
    cb.ambemis[3] = g_pg.material_alpha;
    cb.flags = (lit ? NV2AFF_FLAG_LIT : 0) | (ctx->ambient_only ? NV2AFF_FLAG_AMBIENT_ONLY : 0) |
               (has_color ? NV2AFF_FLAG_HAS_COLOR : 0);
    /* Specular lighting (V1): SET_SPECULAR_ENABLE with lighting on. */
    if (lit && g_pg.spec_enable) {
        cb.spec[0] = nv_spec_power(g_pg.spec_params[0]);
        cb.spec[1] = 1.0f;
        for (k = 0; k < 4; k++) {
            int j;
            for (j = 0; j < 3; j++) { cb.light_spec[k][j] = g_pg.light[k].spec[j]; cb.light_half[k][j] = g_pg.light[k].half[j]; }
        }
    }
    if (g_pg.fog_enable) {
        /* NV2A fog (xemu's vsh fog): distance from the generator, factor
         * from the table mode with SET_FOG_PARAMS bias/scale. */
        int m;
        switch (g_pg.fog_mode) {
        case 0x0800: m = 1; break;          /* EXP       */
        case 0x0801: m = 2; break;          /* EXP2      */
        case 0x0802: m = 1 | 4; break;      /* EXP_ABS   */
        case 0x0803: m = 2 | 4; break;      /* EXP2_ABS  */
        case 0x0804: m = 0 | 4; break;      /* LINEAR_ABS*/
        default:     m = 0; break;          /* LINEAR (0x2601) */
        }
        cb.flags |= NV2AFF_FLAG_FOG;
        for (k = 0; k < 4; k++) cb.fog_plane[k] = g_pg.fog_plane[k];
        cb.fog_param[0] = g_pg.fog_param[0];
        cb.fog_param[1] = g_pg.fog_param[1];
        cb.fog_param[2] = (float)g_pg.fog_gen;
        cb.fog_param[3] = (float)m;
    }
    if (post.fold) {
        uint32_t f = post.fold_factor;
        cb.flags |= NV2AFF_FLAG_FOLD;
        cb.fold[0] = (float)((f >> 16) & 0xFF); cb.fold[1] = (float)((f >> 8) & 0xFF);
        cb.fold[2] = (float)(f & 0xFF);         cb.fold[3] = (float)(f >> 24);
    }

    for (k = 0; k < 2; k++) {
        /* Each stage has independent texgen, matrix and projection state. */
        float *mode = k ? cb.tex1_mode : cb.tex0_mode;
        float (*matrix)[4] = k ? cb.texmat1 : cb.texmat0;
        int r;
        mode[0] = (float)tex_gen[k];
        mode[1] = NVREG(0x0420 + 4 * k) ? 1.0f : 0.0f;
        mode[2] = (((g_pg.shader_prog >> (5 * k)) & 0x1Fu) == 1u) ? 1.0f : 0.0f;
        for (r = 0; r < 4; r++) { int c; for (c = 0; c < 4; c++) matrix[r][c] = u2f(NVREG(0x06C0 + 64 * k + 16 * r + 4 * c)); }
    }
    /* Register combiners: the pixel stage from the NV2A's own combiner
     * registers instead of the D3D8 texture-stage approximation, with the
     * second texture bound when stage 1 is on (character and water env maps,
     * specular). */
    {
        /* Every GPU fixed-function draw (0.0.71). The texture-stage
         * approximation modulated every texture by the vertex colour, but
         * DOA3 often combines T0 alone (lights, signs: cICW 0x08200000),
         * takes alpha from V0 rather than T0 (aICW 0x00002014) or scales by
         * a combiner factor (the Kowloon street's wet-road sheen) -- the
         * DOATEC bridge lights and the full-strength street sheen. */
        use_comb = 1;
    }
    if (doa3_perf_enabled > 0) { /* Census is diagnostic work, not draw state. */
        static uint32_t s_seen[64][4]; static int s_n;
        uint32_t key[4] = { NVREG(0x0AC0) ^ (NVREG(0x0AC4) * 3u) ^ (NVREG(0x0AC8) * 7u), NVREG(0x0260) ^ (NVREG(0x0264) * 3u),
                            NVREG(0x0288), NVREG(0x028C) ^ (NVREG(0x1E60) << 20) ^ (g_pg.shader_prog << 8) ^ (g_pg.tex[1].enabled << 31) };
        int q, found = 0;
        for (q = 0; q < s_n; q++) if (!memcmp(s_seen[q], key, sizeof key)) { found = 1; break; }
        if (!found && s_n < 64) {
            memcpy(s_seen[s_n++], key, sizeof key);
            fprintf(stderr, "[COMB] #%d ctl %X cICW %08X %08X %08X aICW %08X %08X %08X cOCW %X %X %X aOCW %X %X %X final %08X %08X prog %X tex1 %c gen %X matEn %X spec %X lit %d c0 %08X%s\n",
                    s_n, NVREG(0x1E60), NVREG(0x0AC0), NVREG(0x0AC4), NVREG(0x0AC8), NVREG(0x0260), NVREG(0x0264), NVREG(0x0268),
                    NVREG(0x1E40), NVREG(0x1E44), NVREG(0x1E48), NVREG(0x0AA0), NVREG(0x0AA4), NVREG(0x0AA8),
                    NVREG(0x0288), NVREG(0x028C), g_pg.shader_prog, g_pg.tex[1].enabled ? 'E' : '-', NVREG(0x03D0), NVREG(0x0424),
                    NVREG(0x03B8), lit, NVREG(0x0A60), use_comb ? " [combiner path]" : "");
        }
    }
    if (dt0) dt3 = doa3_perf_now();
    if (use_comb) {
        NV2ACombinerState cs;
        int st;
        nv_build_combiner_state(&cs);
        for (st = 1; st < 4; st++) {
            IDirect3DTexture8 *t = NULL;
            if (cs.tex_mode[st] != NV2A_TEXMODE_NONE) t = nv_stage_texture(dev, st);
            if (!t) { cs.tex_mode[st] = NV2A_TEXMODE_NONE; continue; }
            dev->lpVtbl->SetTexture(dev, st, (IDirect3DBaseTexture8 *)t);
            nv_apply_tex_address(dev, st);
            bound_mask |= 1u << st;
        }
        cb.flags &= ~NV2AFF_FLAG_FOLD;     /* the combiner applies its factors itself */
        d3d8_combiners_set_direct(&cs);
    }
    dev->lpVtbl->SetRenderState(dev, D3DRS_SPECULARENABLE,
                                (cb.spec[1] != 0.0f && nv_final_reads_v1()) ? TRUE : FALSE);
    if (dt0) dt4 = doa3_perf_now();
    {
        int clipped = nv_apply_window_clip(0);
        dev->lpVtbl->BeginScene(dev);
        int topology=(prim == D3DPT_TRIANGLESTRIP) ? 5 : 4;
        /* Admit GPU buffers only on a verified second use. One-off animated
         * geometry keeps the existing upload rings, avoiding CreateBuffer
         * churn. Exact source matches remain mandatory for every reuse. */
        if(geometry_hit && !geometry->mesh)
            geometry->mesh=d3d8_Nv2aFF_MeshCreate(draw_verts,nv,draw_indices,ni);
        if(geometry_hit && geometry->mesh && d3d8_DrawNv2aFFMesh(geometry->mesh,topology,&cb)>=0)
            ++g_geometry_resident_draws;
        else {
            if(geometry && geometry->mesh){d3d8_Nv2aFF_MeshDestroy(geometry->mesh);geometry->mesh=NULL;}
            d3d8_DrawNv2aFF(draw_verts,nv,draw_indices,ni,topology,&cb);
        }
        if (clipped) { extern void d3d8_ResetScissorRect(void); d3d8_ResetScissorRect(); }
    }
    if (dt0) dt5 = doa3_perf_now();
    dev->lpVtbl->SetRenderState(dev, D3DRS_SPECULARENABLE, FALSE);
    if (use_comb) {
        int st;
        d3d8_combiners_set_direct(NULL);
        for (st = 1; st < 4; st++)
            if (bound_mask & (1u << st)) dev->lpVtbl->SetTexture(dev, st, NULL);
    }
    g_gpuff_stat[0]++;
    g_doa3_dt_all++;
    g_gpuff_stat[2] += nv;
    g_pg_host.stats.draw_calls++;
    g_pg_host.stats.vertices_submitted += ni;
    if (dt0) {
        LONGLONG end = doa3_perf_now();
        g_doa3_dt[0] += dt1 - dt0;  g_doa3_dt[1] += dt2 - dt1;
        g_doa3_dt[2] += dt3 - dt2;  g_doa3_dt[3] += dt4 - dt3;
        g_doa3_dt[4] += dt5 - dt4;  g_doa3_dt[5] += end - dt5;
        g_doa3_dt_n++;
    }
    return 1;
}

/* DOA3 DIAG: one @DRAW line for a GPU-path draw (method trace, rtpass files). */
static void nv_gpu_draw_line(FILE *f, uint32_t n, int lit)
{
    fprintf(f, "@DRAW gpu mode%u idx%u tex0=%08X%c zt=%d zf=%X zw=%d bl=%d %X/%X cm=%08X st=%d off=%d"
            " | sf=%X ref=%X rm=%X wm=%X op=%X/%X/%X fog=%u/%X/%u col=%d lit=%d tex1=%08X%c"
            " | verts %u box(%.0f,%.0f)-(%.0f,%.0f) w[%.3g,%.3g] z/w[%.4g,%.4g] behind %u"
            " | pixels %llu rt %d vp(%.0f,%.0f %.0fx%.0f) sc(%ld,%ld)-(%ld,%ld)"
            " | cull %d/%X/%X at %d/%X/%02X tf=%08X"   /* rollback.366: culling, alpha test, tex0's format */
            " | light %u mask=%X cm=%X nz=%u nrm=%d amb(%.2f %.2f %.2f) em(%.2f %.2f %.2f)"
            " L0 a(%.2f %.2f %.2f) d(%.2f %.2f %.2f) L1 a(%.2f %.2f %.2f) d(%.2f %.2f %.2f)\n",   /* rollback.373 */
            g_pg.draw_mode, n, g_pg.tex[0].offset, g_pg.tex[0].enabled ? 'E' : '-',
            g_pg.depth_test, g_pg.depth_func, g_pg.depth_mask, g_pg.blend_enable,
            g_pg.blend_sfactor, g_pg.blend_dfactor, g_pg.color_mask, g_pg.stencil_enable,
            d3d8_OffscreenTargetActive(),
            g_pg.stencil_func, g_pg.stencil_ref, g_pg.stencil_func_mask, g_pg.stencil_mask,
            g_pg.stencil_fail, g_pg.stencil_zfail, g_pg.stencil_zpass,
            g_pg.fog_enable, g_pg.fog_mode, g_pg.fog_gen, nv_attr_enabled(3), lit,
            g_pg.tex[1].offset, g_pg.tex[1].enabled ? 'E' : '-',
            s_dbg_n, s_dbg_box[0], s_dbg_box[1], s_dbg_box[2], s_dbg_box[3],
            s_dbg_box[4], s_dbg_box[5], s_dbg_box[6], s_dbg_box[7], s_dbg_behind,
            (unsigned long long)g_d3d8_probe_pixels, g_d3d8_probe_rt,
            g_d3d8_probe_vp[0], g_d3d8_probe_vp[1], g_d3d8_probe_vp[2], g_d3d8_probe_vp[3],
            g_d3d8_probe_sc[0], g_d3d8_probe_sc[1], g_d3d8_probe_sc[2], g_d3d8_probe_sc[3],
            g_pg.cull_enable, g_pg.cull_face, g_pg.front_face, g_pg.alpha_test, g_pg.alpha_func, g_pg.alpha_ref & 0xFF,
            g_pg.tex[0].format,
            g_pg.lighting, g_pg.light_mask, g_pg.color_material, g_pg.normalize_en, nv_attr_enabled(2),
            g_pg.scene_ambient[0], g_pg.scene_ambient[1], g_pg.scene_ambient[2],
            g_pg.emission[0], g_pg.emission[1], g_pg.emission[2],
            g_pg.light[0].amb[0], g_pg.light[0].amb[1], g_pg.light[0].amb[2],
            g_pg.light[0].dif[0], g_pg.light[0].dif[1], g_pg.light[0].dif[2],
            g_pg.light[1].amb[0], g_pg.light[1].amb[1], g_pg.light[1].amb[2],
            g_pg.light[1].dif[0], g_pg.light[1].dif[1], g_pg.light[1].dif[2]);
}

/* Array-draw outcomes, reported every 5 s by pgraph_d3d11_flush's caller:
 * [0] batches dropped for a non-finite vertex, [1] batches clipped away
 * entirely, [2] batches drawn, [3] vertices in the NaN-dropped batches. */
/* 2026-12-20: DOA2U's reflective water (marker 0xB6; d2s_fx_rwater.c, DOA2U
 * 0x26C980 / 0x26CFE0, used by Aerial Gardens, Great Wall and Safari). Its
 * program (DOA2.xbe 0x7ADD80) writes T0 (the bump map's uv), T1 (the
 * frame position, where the reflection is sampled), T3 (from the view
 * direction, the environment map's uv), D0 (the light vector as a colour),
 * D1 (the specular) and o[0].w = w; its pixel shader (0x26BD20) bump-maps
 * stages 1 and 3 by stage 0 (BUMPENVMAP, V8U8) and combines in 7 stages.
 * The array path carries two texture coordinates and no specular, so these
 * draws have their own: the program per vertex, the near-plane clip on every
 * attribute, and the guest's combiners with the BUMPENV stages. */
typedef struct { float x, y, z, rhw; uint32_t color, spec; float t[4][2]; } NvBumpVert;   /* XYZRHW | DIFFUSE | SPECULAR | TEX4 */
#define NVB_NF 20   /* clip space: X Y Z W, D0 rgba, D1 rgba, T0-T3 uv */
static int nvb_clip_plane(const float (*in)[NVB_NF], int n_in, int sel, float eps, float (*out)[NVB_NF])
{
    int n = 0, i, k;
    for (i = 0; i < n_in; i++) {
        const float *a = in[i], *b = in[(i + 1) % n_in];
        double da = (double)(sel ? a[2] : a[3]) - eps, db = (double)(sel ? b[2] : b[3]) - eps;
        int ina = da >= 0.0, inb = db >= 0.0;
        if (ina) memcpy(out[n++], a, sizeof(float) * NVB_NF);
        if (ina != inb) {
            double wa = -db / (da - db), wb = da / (da - db);
            float *o = out[n++];
            for (k = 0; k < NVB_NF; k++) o[k] = (float)(wa * a[k] + wb * b[k]);
            if (sel) o[2] = eps; else o[3] = eps;
        }
    }
    return n;
}
static uint32_t nvb_pack(const float *c)
{
    uint32_t r = 0; int k;
    static const int sh[4] = { 16, 8, 0, 24 };   /* r g b a -> ARGB */
    for (k = 0; k < 4; k++) {
        float v = c[k] * 255.0f + 0.5f;
        int q = v != v ? 0 : v < 0.0f ? 0 : v > 255.0f ? 255 : (int)v;
        r |= (uint32_t)q << sh[k];
    }
    return r;
}
static void nvb_out(const float *c, NvBumpVert *v)
{
    float inv = c[3] != 0.0f ? 1.0f / c[3] : 1.0f;
    int k;
    v->x = c[0] * inv; v->y = c[1] * inv; v->z = c[2] * inv; v->rhw = inv;
    v->color = nvb_pack(c + 4); v->spec = nvb_pack(c + 8);
    for (k = 0; k < 4; k++) { v->t[k][0] = c[12 + 2 * k]; v->t[k][1] = c[13 + 2 * k]; }
}
static void nvb_vertex(uint32_t index, float *c)
{
    float in[NV2A_VP_NUM_INPUT][4], out[NV2A_VP_NUM_OUTPUT][4];
    float W, z;
    int k;
    memset(out, 0, sizeof out);
    nv_vp_fetch_inputs(index, in, nv2a_vp_input_mask(&g_pg.vp));
    if (!nv2a_vp_execute(&g_pg.vp, (const float (*)[4])in, out)) { memset(c, 0, sizeof(float) * NVB_NF); return; }
    W = out[NV2A_VP_OUT_POS][3];   /* o[0].w = w (DOA2U's epilogue divides only xyz) */
    z = g_pg.vp_scale[2] != 0.0f ? out[NV2A_VP_OUT_POS][2] / g_pg.vp_scale[2] : out[NV2A_VP_OUT_POS][2];
    c[0] = out[NV2A_VP_OUT_POS][0] * W; c[1] = out[NV2A_VP_OUT_POS][1] * W; c[2] = z * W; c[3] = W;
    for (k = 0; k < 4; k++) { c[4 + k] = out[NV2A_VP_OUT_D0][k]; c[8 + k] = out[NV2A_VP_OUT_D1][k]; }
    for (k = 0; k < 4; k++) { c[12 + 2 * k] = out[NV2A_VP_OUT_T0 + k][0]; c[13 + 2 * k] = out[NV2A_VP_OUT_T0 + k][1]; }
}
static void nv_bump_draw(IDirect3DDevice8 *dev, int prim, int is_quads)
{
    static float (*s_c)[NVB_NF];
    static NvBumpVert *s_v;
    static OutputVertex *s_o;
    static uint32_t s_cap;
    extern int d3d8_BindOffscreenTexture(uint32_t key, UINT stage);
    extern int d3d8_HasOffscreenTexture(uint32_t key);
    uint32_t n = g_pg.idx_count, ntri, t, m = 0, i;
    NV2ACombinerState cs;
    float bm[NV2A_MAX_TEXTURES][4];
    int st, clipped;
    DWORD prev_vs = 0;
    HRESULT got;

    if (is_quads) ntri = (n / 4) * 2;
    else if (prim == D3DPT_TRIANGLELIST) ntri = n / 3;
    else if (prim == D3DPT_TRIANGLESTRIP || prim == D3DPT_TRIANGLEFAN) ntri = n >= 3 ? n - 2 : 0;
    else ntri = 0;
    if (!ntri) return;
    if (ntri * 9u > s_cap || n > s_cap) {
        uint32_t cap = (ntri * 9u > n ? ntri * 9u : n) + 64u;
        free(s_c); free(s_v); free(s_o);
        s_c = malloc(sizeof *s_c * cap); s_v = malloc(sizeof *s_v * cap); s_o = malloc(sizeof *s_o * cap);
        if (!s_c || !s_v || !s_o) { free(s_c); free(s_v); free(s_o); s_c = NULL; s_v = NULL; s_o = NULL; s_cap = 0; return; }
        s_cap = cap;
    }
    for (i = 0; i < n; i++) nvb_vertex(g_pg.idx[i], s_c[i]);
    for (t = 0; t < ntri; t++) {
        float a[8][NVB_NF], b[8][NVB_NF], in[3][NVB_NF];
        uint32_t i0, i1, i2;
        int k, np;
        if (is_quads) { uint32_t q = (t / 2) * 4; if (t & 1) { i0 = q; i1 = q + 2; i2 = q + 3; } else { i0 = q; i1 = q + 1; i2 = q + 2; } }
        else if (prim == D3DPT_TRIANGLELIST) { i0 = t * 3; i1 = i0 + 1; i2 = i0 + 2; }
        else if (prim == D3DPT_TRIANGLEFAN) { i0 = 0; i1 = t + 1; i2 = t + 2; }
        else if (t & 1) { i0 = t + 1; i1 = t; i2 = t + 2; }
        else { i0 = t; i1 = t + 1; i2 = t + 2; }
        memcpy(in[0], s_c[i0], sizeof in[0]); memcpy(in[1], s_c[i1], sizeof in[1]); memcpy(in[2], s_c[i2], sizeof in[2]);
        if (!(in[0][3] == in[0][3]) || !(in[1][3] == in[1][3]) || !(in[2][3] == in[2][3])) continue;
        np = nvb_clip_plane((const float (*)[NVB_NF])in, 3, 0, 1e-2f, a);   /* W > the near epsilon (nv_clip_triangle) */
        if (np < 3) continue;
        np = nvb_clip_plane((const float (*)[NVB_NF])a, np, 1, 0.0f, b);    /* Z >= 0 */
        for (k = 2; k < np && m + 3 <= s_cap; k++) {
            nvb_out(b[0], &s_v[m++]); nvb_out(b[k - 1], &s_v[m++]); nvb_out(b[k], &s_v[m++]);
        }
    }
    if (m < 3) return;
    for (i = 0; i < m; i++) {
        memset(&s_o[i], 0, sizeof s_o[i]);
        s_o[i].x = s_v[i].x; s_o[i].y = s_v[i].y; s_o[i].z = s_v[i].z; s_o[i].rhw = s_v[i].rhw;
        s_o[i].color = s_v[i].color; s_o[i].u = s_v[i].t[0][0]; s_o[i].v = s_v[i].t[0][1];
    }
    nv_apply_draw_state_cpu(dev, s_o, m, 1);   /* the frame's states and stage 0 */
    g_pg.gtss_valid = 0; g_pg.tss3_valid = 0; g_pg.tss1_valid = 0; g_pg.tss0_alpha_valid = 0;
    nv_fit_to_backbuffer(s_o, m, 0);
    for (i = 0; i < m; i++) { s_v[i].x = s_o[i].x; s_v[i].y = s_o[i].y; }

    nv_build_combiner_state(&cs);
    memset(bm, 0, sizeof bm);
    for (st = 0; st < 4; st++) {
        uint32_t mode = (g_pg.shader_prog >> (5 * st)) & 0x1Fu, off = g_pg.tex[st].offset;
        int k, bound = 0;
        cs.tex_mode[st] = NV2A_TEXMODE_NONE;
        if (!g_pg.tex[st].enabled || !off || (mode != 1u && mode != 6u && mode != 7u)) {
            if (st) dev->lpVtbl->SetTexture(dev, st, NULL);
            continue;
        }
        if (st == 0) bound = 1;   /* nv_apply_draw_state_cpu's */
        else if (d3d8_HasOffscreenTexture(off) && nv_rtsig_current(off)) {
            dev->lpVtbl->SetTexture(dev, st, NULL);
            bound = d3d8_BindOffscreenTexture(off, (UINT)st);
        } else {
            IDirect3DTexture8 *tx = nv_stage_texture(dev, st);
            dev->lpVtbl->SetTexture(dev, st, (IDirect3DBaseTexture8 *)tx);
            bound = tx != NULL;
        }
        if (!bound) continue;
        if (st) nv_apply_tex_address(dev, st);
        cs.tex_mode[st] = (st > 0 && (mode == 6u || mode == 7u)) ? NV2A_TEXMODE_BUMPENV : NV2A_TEXMODE_2D;
        cs.bump_src[st] = st == 2 ? (NVREG(0x1E78) >> 16) & 1u : st == 3 ? (NVREG(0x1E78) >> 20) & 3u : 0u;
        for (k = 0; k < 4; k++) bm[st][k] = u2f(NVREG(0x1B28 + 0x40 * (uint32_t)st + 4u * (uint32_t)k));
    }
    {   static int s_view = -1;
        if (s_view < 0) { const char *e = getenv("DOA3_RWATER_VIEW"); s_view = e ? atoi(e) : 0; }
        cs.debug_out = (DWORD)s_view;
    }
    clipped = nv_apply_window_clip(0);
    got = dev->lpVtbl->GetVertexShader(dev, &prev_vs);
    d3d8_combiners_set_direct(&cs);
    d3d8_combiners_set_bumpmat((const float (*)[4])bm);
    dev->lpVtbl->SetVertexShader(dev, D3DFVF_XYZRHW | D3DFVF_DIFFUSE | D3DFVF_SPECULAR | D3DFVF_TEX4);
    dev->lpVtbl->BeginScene(dev);
    {   static int s_red = -1;
        if (s_red < 0) { const char *e = getenv("DOA3_RWATER_RED"); s_red = e && *e == '1'; }
        if (s_red) {   /* debug (DOA3_RWATER_RED=1): the surface solid red, through the fixed-function stage 0; DOA3_RWATER_VIEW shows one input (d3d8_combiners debug_out) */
            for (i = 0; i < m; i++) s_v[i].color = 0xFFFF0000u;
            d3d8_combiners_set_direct(NULL);
            dev->lpVtbl->SetTexture(dev, 0, NULL);
            dev->lpVtbl->SetTextureStageState(dev, 0, D3DTSS_COLOROP, D3DTOP_SELECTARG1);
            dev->lpVtbl->SetTextureStageState(dev, 0, D3DTSS_COLORARG1, D3DTA_DIFFUSE);
            dev->lpVtbl->SetTextureStageState(dev, 0, D3DTSS_ALPHAOP, D3DTOP_SELECTARG1);
            dev->lpVtbl->SetTextureStageState(dev, 0, D3DTSS_ALPHAARG1, D3DTA_DIFFUSE);
            dev->lpVtbl->SetTextureStageState(dev, 1, D3DTSS_COLOROP, D3DTOP_DISABLE);
        }
    }
    dev->lpVtbl->DrawPrimitiveUP(dev, D3DPT_TRIANGLELIST, m / 3, s_v, sizeof(NvBumpVert));
    d3d8_combiners_set_direct(NULL);
    d3d8_combiners_set_bumpmat(NULL);
    for (st = 1; st < 4; st++) dev->lpVtbl->SetTexture(dev, st, NULL);
    if (clipped) { extern void d3d8_ResetScissorRect(void); d3d8_ResetScissorRect(); }
    if (got == 0) dev->lpVtbl->SetVertexShader(dev, prev_vs);
    g_pg_host.stats.draw_calls++;
    g_pg_host.stats.vertices_submitted += m;
    {   static unsigned s_lines;
        if (s_lines < 6) {
            s_lines++;
            fprintf(stderr, "[RWATER] host: %u indices -> %u vertices; stage modes %08X; textures %d %d %d %d; bump 1 {%.3f %.3f %.3f %.3f}; target %08X offscreen %d current %d\n",
                    n, m, g_pg.shader_prog, cs.tex_mode[0], cs.tex_mode[1], cs.tex_mode[2], cs.tex_mode[3],
                    bm[1][0], bm[1][1], bm[1][2], bm[1][3], g_pg.tex[1].offset, d3d8_HasOffscreenTexture(g_pg.tex[1].offset), nv_rtsig_current(g_pg.tex[1].offset));
        }
    }
}

unsigned g_doa3_drop[4];
static void submit_array_draw(void)
{
    nv_sync_render_target();
    IDirect3DDevice8 *dev;
    OutputVertex *out;
    uint32_t n = g_pg.idx_count, i, prim_count, out_n;
    int prim = g_pg.d3d_prim_type;
    int is_quads = (g_pg.draw_mode == 8);
    int is_points = (g_pg.draw_mode == 1);
    NvBatchCtx ctx;
    int program_combiners = 0, point_combiners = 0;

    if (debug_hide_player_vertices(g_pg.attr_off[0])) {
        g_pg.idx_count = 0;
        g_pg.idx_dropped = 0;
        return;
    }

    if (n < (uint32_t)(is_points ? 1 : 3)) { g_pg.idx_count = 0; return; }

    out_n = is_quads ? (n / 4) * 6 : n;
    if (is_quads) prim = D3DPT_TRIANGLELIST;

    switch (prim) {
    case D3DPT_TRIANGLELIST:  prim_count = out_n / 3; break;
    case D3DPT_TRIANGLESTRIP:
    case D3DPT_TRIANGLEFAN:   prim_count = out_n - 2; break;
    case D3DPT_LINELIST:      prim_count = out_n / 2; break;
    case D3DPT_LINESTRIP:     prim_count = out_n - 1; break;
    default:                  prim_count = out_n / 3; break;
    }
    if (prim_count == 0) { g_pg.idx_count = 0; return; }

    dev = xbox_GetD3DDevice();
    if (!dev) { g_pg.idx_count = 0; return; }

    nv_batch_ctx_init(&ctx);
    /* Marker 0xB6: DOA2U's reflective water (nv_bump_draw) */
    if (g_pg.bump_draw && ctx.run_program && !is_points) {
        nv_bump_draw(dev, g_pg.d3d_prim_type, is_quads);
        g_pg.idx_count = 0;
        g_pg.idx_dropped = 0;
        return;
    }
    /* Programmed reflections use T1 to mask transparency. The single-stage
     * approximation exposes their mesh boundaries. Preserve both outputs
     * and use the guest combiners for programs with two 2D texture stages. */
    program_combiners = ctx.run_program && !is_points &&
        g_pg.tex[0].enabled && g_pg.tex[1].enabled &&
        g_pg.shader_prog == 0x21u;
    /* Marker 0xAF (Koku An's floor reflection, d2s_mirror.c): stage 0 alone,
     * colour T0, alpha T0.a * TFACTOR (DOA2U 0x27A760, TFACTOR 0.275). The
     * texture-stage approximation below takes a sampled render target's alpha
     * as is, without the factor, which drew the reflection at full strength. */
    if (ctx.run_program && !is_points && g_pg.t0_screen && g_pg.tex[0].enabled)
        program_combiners = 1;

    {   extern FILE *g_doa3_mtrace;
        g_d3d8_draw_probe = g_doa3_mtrace != NULL || s_rtpass.active;
        g_d3d8_probe_pixels = 0; g_d3d8_probe_rt = -1;
    }
    if (!is_points && nv_gpu_ff_submit(dev, &ctx, prim, is_quads)) {
        {   extern FILE *g_doa3_mtrace;
            if (g_doa3_mtrace) nv_gpu_draw_line(g_doa3_mtrace, n, ctx.lit);
        }
        if (s_rtpass.active) {   /* one-off offscreen pass: count what it wrote */
            if (!s_rtpass.draws) {
                s_rtpass.rt = g_d3d8_probe_rt;
                memcpy(s_rtpass.vp, g_d3d8_probe_vp, sizeof s_rtpass.vp);
                memcpy(s_rtpass.sc, g_d3d8_probe_sc, sizeof s_rtpass.sc);
            }
            s_rtpass.draws++;
            if (g_d3d8_probe_pixels) s_rtpass.wrote++;
            s_rtpass.pixels += g_d3d8_probe_pixels;
        }
        g_doa3_drop[2]++;
        g_pg.idx_count = 0;
        g_pg.idx_dropped = 0;
        return;
    }
    if (!is_points) g_gpuff_stat[1]++;

    if (is_points) {
        /* Point sprites -> screen-space quads. D3D11 has no sized points, so
         * each point becomes two triangles centred on its transformed
         * position, sized by the NV2A point rule (xemu vsh-ff.c):
         *   d = |eye-space position|
         *   t = 1/sqrt(P0 + P1 d + P2 d^2) + P6
         *   s = clamp(t P3 + P7, min(P7, 63.875), min(P3 + P7, 63.875))
         * or SET_POINT_SIZE / 8 when the params are off. Sizes are in guest
         * render-target pixels; nv_fit_to_backbuffer scales the corners with
         * everything else. The hardware feeds the sprite's 0..1 coordinates
         * to texture unit 3 only, which is why DOA3 binds the flake there
         * (cxbx remaps stage 3 onto its host stage 0 for the same reason).
         * A point behind the eye (w <= 0) or outside the depth range has no
         * XYZRHW form and is dropped, so the batch never needs the near-plane
         * clipper (whose scratch space would be several MB for 3,500 quads).
         * The quads live in a heap buffer: six vertices per point is too much
         * for the stack. */
        uint32_t o = 0;
        out = nv_scratch_verts(0, n * 6);
        if (!out) { g_pg.idx_count = 0; g_pg.idx_dropped = 0; g_pg.gtss_valid = 0; g_pg.tss3_valid = 0; return; }
        { extern int g_vpn; g_vpn = 0; }
        for (i = 0; i < n; i++) {
            OutputVertex v; float pos[4];
            nv_build_array_vertex(g_pg.idx[i], &v, &ctx);
            if (nv_point_quad(&v, nv_fetch_attr(0, g_pg.idx[i], pos, NULL) ? pos : NULL, out + o))
                o += 6;
        }
        if (o == 0) { g_pg.idx_count = 0; g_pg.gtss_valid = 0; g_pg.tss3_valid = 0; return; }
        out_n = o; prim = D3DPT_TRIANGLELIST; prim_count = o / 3;
    } else {
        out = nv_scratch_verts(0, out_n);
        if (!out) { g_pg.idx_count = 0; g_pg.idx_dropped = 0; g_pg.gtss_valid = 0; g_pg.tss3_valid = 0; return; }
        { extern int g_vpn; g_vpn = 0; }   /* reset the per-batch program-output range */
        LONGLONG bt0 = doa3_perf_now(), bt1;
        s_cpu_array_draw = 1;
        if (ctx.run_program) nv_vp_prepass(g_pg.idx, n);
        bt1 = doa3_perf_now();
        g_doa3_vpt[0] += bt1 - bt0;
        uint32_t lo = 0;
        int reuse = nv_vreuse_begin(g_pg.idx, n, &lo);
        if (is_quads) {
            uint32_t q, o = 0;
            for (q = 0; q + 3 < n; q += 4) {
                if (reuse) {
                    nv_vreuse_build(g_pg.idx[q + 0], lo, out, o + 0, &ctx);
                    nv_vreuse_build(g_pg.idx[q + 1], lo, out, o + 1, &ctx);
                    nv_vreuse_build(g_pg.idx[q + 2], lo, out, o + 2, &ctx);
                } else {
                    nv_build_array_vertex(g_pg.idx[q + 0], &out[o + 0], &ctx);
                    nv_build_array_vertex(g_pg.idx[q + 1], &out[o + 1], &ctx);
                    nv_build_array_vertex(g_pg.idx[q + 2], &out[o + 2], &ctx);
                }
                out[o + 3] = out[o + 0];
                out[o + 4] = out[o + 2];
                if (reuse)
                    nv_vreuse_build(g_pg.idx[q + 3], lo, out, o + 5, &ctx);
                else
                    nv_build_array_vertex(g_pg.idx[q + 3], &out[o + 5], &ctx);
                o += 6;
            }
        } else if (reuse) {
            for (i = 0; i < n; i++)
                nv_vreuse_build(g_pg.idx[i], lo, out, i, &ctx);
        } else {
            for (i = 0; i < n; i++)
                nv_build_array_vertex(g_pg.idx[i], &out[i], &ctx);
        }
        s_vppre.active = 0;
        g_doa3_vpt[1] += doa3_perf_now() - bt1;

        
    }

    {   /* A non-finite transform output cannot be rasterised into anything
         * meaningful -- D3D's behaviour there is undefined and what comes out
         * is a random smear across the frame. Drop the batch. */
        uint32_t k;
        for (k = 0; k < out_n; k++) {
            float X = out[k].x, Y = out[k].y, W = out[k].rhw;
            if (!(X == X) || !(Y == Y) || !(W == W)) { g_doa3_drop[0]++; g_doa3_drop[3] += out_n; g_pg.idx_count = 0; return; }
        }
    }

    g_nv_draw_has_uv = 1;            /* array path: unchanged */
    g_nv_draw_inline = 0;
    if (is_points)
        point_combiners = nv_apply_point_state(dev, out, out_n);
    else
        nv_apply_draw_state_cpu(dev, out, out_n, program_combiners);
    g_pg.gtss_valid = 0;
    g_pg.tss3_valid = 0;
    g_pg.tss1_valid = 0;
    g_pg.tss0_alpha_valid = 0;
    nv_fit_to_backbuffer(out, out_n, 0);

    if (!is_points &&
        (prim == D3DPT_TRIANGLELIST || prim == D3DPT_TRIANGLESTRIP || prim == D3DPT_TRIANGLEFAN) &&
        nv_batch_needs_clip(out, out_n)) {
        uint32_t ntri = (prim == D3DPT_TRIANGLELIST) ? out_n / 3 : out_n - 2;
        /* Two clip planes can turn one triangle into a 5-gon -> 3 triangles. */
        OutputVertex *cl = nv_scratch_verts(1, ntri * 9);
        if (!cl) { g_pg.idx_count = 0; g_pg.idx_dropped = 0; return; }
        uint32_t cn = nv_clip_batch(out, out_n, prim, cl);
        
        if (cn < 3) { g_doa3_drop[1]++; g_pg.idx_count = 0; return; }
        out = cl; out_n = cn; prim = D3DPT_TRIANGLELIST; prim_count = cn / 3;
    }
    /* Marker 0xAF: with the guest's combiners (always, for the floor) stage
     * 0 divides (s, t) by q per pixel (NV2ACombinerState.t0_proj) and the
     * true rhw keeps s, t, q perspective-correct: projective texturing as
     * the NV2A does it. Dividing per vertex instead and drawing screen-
     * linear (rhw 1) is exact only for points on the mirror plane; the
     * floor's pieces sit off it, and large triangles near the camera warped
     * (2026-12-10). Without the combiners, that per-vertex fallback. */
    if (g_pg.t0_screen && (is_points || !program_combiners)) {
        uint32_t k;
        for (k = 0; k < out_n; k++) {
            float q = g_pg.tex[1].enabled ? (out[k].rhw != 0.0f ? 1.0f / out[k].rhw : 1.0f) : out[k].v1;
            if (q == q && (q > 1e-6f || q < -1e-6f) && q != 1.0f) { out[k].u /= q; out[k].v /= q; }
            if (!g_pg.tex[1].enabled) out[k].v1 = 0.0f;
            if (!is_points) out[k].rhw = 1.0f;
        }
    }

    {   DWORD prev_vs = 0;
        int clipped = nv_apply_window_clip(0);
        HRESULT got = dev->lpVtbl->GetVertexShader(dev, &prev_vs);
        if (program_combiners) {
            NV2ACombinerState cs;
            IDirect3DTexture8 *mask;
            nv_build_combiner_state(&cs);
            mask = cs.tex_mode[1] != NV2A_TEXMODE_NONE ? nv_stage_texture(dev, 1) : NULL;
            if (!mask) cs.tex_mode[1] = NV2A_TEXMODE_NONE;
            if (g_pg.t0_screen) {
                if (!g_pg.tex[1].enabled) { cs.t0_proj = 1; cs.tex_mode[1] = NV2A_TEXMODE_NONE; mask = NULL; }   /* T1 carries q */
                else cs.t0_proj = 2;   /* T1 the mask's uv; q = w (the shimmer projects through the frame's camera) */
            }
            dev->lpVtbl->SetTexture(dev, 1, (IDirect3DBaseTexture8 *)mask);
            nv_apply_tex_address(dev, 1);
            d3d8_combiners_set_direct(&cs);
        }
        dev->lpVtbl->SetVertexShader(dev,
            D3DFVF_XYZRHW | D3DFVF_DIFFUSE |
            (program_combiners ? D3DFVF_TEX2 : D3DFVF_TEX1));
        dev->lpVtbl->BeginScene(dev);
        if (is_points) {
            nv_draw_point_sprites(dev, out, out_n, point_combiners);
        } else {
            nv_mtrace_draw("array", out, out_n);
            dev->lpVtbl->DrawPrimitiveUP(dev, (D3DPRIMITIVETYPE)prim,
                                         prim_count, out, sizeof(OutputVertex));
        }
        if (program_combiners) {
            d3d8_combiners_set_direct(NULL);
            dev->lpVtbl->SetTexture(dev, 1, NULL);
        }
        if (clipped) { extern void d3d8_ResetScissorRect(void); d3d8_ResetScissorRect(); }
        if (got == 0) dev->lpVtbl->SetVertexShader(dev, prev_vs);
    }
    g_pg_host.stats.draw_calls++;
    g_doa3_drop[2]++;
    g_pg_host.stats.vertices_submitted += out_n;
    g_pg.idx_count = 0;
    g_pg.idx_dropped = 0;
}

uint32_t g_dbail[8];        /* 0=calls 1=no-inline 2=no-stride 3=too-few 4=drawn 5=movie-gate */
uint32_t g_dbail_lastic, g_dbail_lastst;

/* Screen-space z for the inline 2D layer, clamped just inside the clip range.
 *
 * These vertices are pre-transformed, so the shader emits them as
 * (z, w) = (z, 1) and D3D11 clips anything outside 0 <= z <= w. DOA3
 * submits its character-select backing quad and panel borders at exactly
 * z = 1.0 -- the far plane -- and every one of them was being discarded on
 * that boundary. The NV2A clamps here rather than clipping, so nudge the
 * far end inside the range instead of turning depth clipping off for the
 * whole device, which would change the 3D path as well. 0.9999 still sorts
 * behind the 3D scene (the portrait sits around z = 0.82). */
static float nv_sane_uv(float f)
{
    return (f == f && f > -1e6f && f < 1e6f) ? f : 0.0f;
}
static float nv_clamp_screen_z(float z)
{
    if (!(z == z)) return 0.0f;            /* NaN */
    if (z < 0.0f)    return 0.0f;
    if (z > 0.9999f) return 0.9999f;
    return z;
}
/* The multisample resolve at Swap (see doa3_aa_resolve_source): a quad
 * textured with the supersampled back buffer, drawn onto the display buffer.
 * Here the back buffer's content already IS the host frame; skip it. */
static int nv_is_aa_resolve(void)
{
    extern uint32_t doa3_aa_resolve_source(void);
    uint32_t src;
    if (!g_pg.tex[0].enabled || !g_pg.tex[0].offset || d3d8_OffscreenTargetActive()) return 0;
    src = doa3_aa_resolve_source();
    if (!src || ((g_pg.tex[0].offset ^ src) & 0x03FFFFFFu)) return 0;
    {   static int s_n;
        if (s_n < 4) { s_n++;
            fprintf(stderr, "[AA] multisample resolve quad skipped (texture %08X, target %08X)\n",
                    g_pg.tex[0].offset, g_pg_surf_coff); }
    }
    return 1;
}
/* Where the CPU's draw time goes, per kind (reported as [DRAWCPU]):
 * [0] array draws on the GPU path, [1] array draws built on the CPU,
 * [2] inline draws; times in [0..2], counts in [3..5]. */
LONGLONG g_doa3_kt[6];
static void submit_draw_inner(void);
static void submit_draw(void)
{
    /* One draw in 16 is timed (0.0.192), and counts for 16. */
    static unsigned s_kt_tick;
    int timed = (++s_kt_tick & 15u) == 0;
    LONGLONG t0 = timed ? doa3_perf_now() : 0;
    int kind = g_pg.idx_count >= 3 ? 0 : 2;
    s_cpu_array_draw = 0;
    submit_draw_inner();
    if (kind == 0 && s_cpu_array_draw) kind = 1;
    s_vppre.active = 0;
    if (timed) g_doa3_kt[kind] += (doa3_perf_now() - t0) * 16;
    g_doa3_kt[3 + kind]++;
}

static void submit_draw_inner(void)
{
    nv_sync_render_target();
    if(skip_replay_preparation){
        /* END still consumes the batch and the caller ends in_draw. Command
         * registers, input payload, target routing and GPU completion handling
         * remain live. No vertex fetch/program, clipping, packing, texture
         * binding, material setup or host draw is needed for this hidden frame.
         * Do NOT synthesize derived state from a recorded reference endpoint.
         * The final normally rendered frame must independently reproduce it. */
        if(g_pg.idx_count || g_pg.inline_count){
            ++skipped_prep_batches;
            skipped_prep_indices+=g_pg.idx_count;
            skipped_prep_inline_words+=g_pg.inline_count;
        }
        g_pg.idx_count=0;
        g_pg.idx_dropped=0;
        return;
    }
    if (nv_is_aa_resolve()) {
        g_pg.idx_count = 0;
        g_pg.inline_count = 0;
        return;
    }
    /* Vertex-array draws take precedence: the game issues these with no
     * INLINE_ARRAY data at all, so the inline path below would see an
     * empty buffer and drop them. */
    if (g_pg.idx_count >= 3) {
        submit_array_draw();
        return;
    }
    g_pg.idx_count = 0;

    /* DOA3 DIAG: why are ~89k of 90k BEGIN/END blocks dropped? */
    g_dbail[0]++;
    if (g_pg.inline_count == 0) { g_dbail[1]++; return; }
    if (g_pg.vert_stride == 0)  { g_dbail[2]++; return; }

    /* While the intro movie is playing, movie_present.c owns the screen: it
     * uploads and presents each decoded frame itself, because Sofdec writes
     * frames straight into the Xbox front-buffer pair instead of calling
     * Present. Guest geometry submitted during that window is not part of the
     * movie and compositing it produces flashing shapes over the video, so
     * hold it back until the presenter hands the screen over. */
    {
        extern int doa3_movie_drop_guest_draws(void);
        if (doa3_movie_drop_guest_draws()) {
            g_dbail[5]++;
            g_pg.inline_count = 0;
            return;
        }
    }

    /* Per-draw vertex layout. NOTHING derived here is written back into
     * g_pg.*: those persist between draws, so a 5-dword untextured line
     * deriving its own layout would poison the next 13-dword textured panel.
     * That is what blanked the character portrait and then striped it.
     * Only the hint path below still updates the globals, exactly as it
     * always did, because the corner-logo quad depends on that. */
    uint32_t stride  = g_pg.vert_stride;
    int      lay_uv  = g_pg.layout_uv_off;
    int      lay_col = g_pg.layout_color_off;
    int      lay_pos = g_pg.layout_pos_dw;

    /* With no CPU-side layout feed (3.1 has no DrawVerticesUP hook), the
     * layout in force is a stale default -- 2-dword position, texcoord at
     * dword 2 -- and the XYZRHW vertices character select pushes had their z
     * and rhw read as a texcoord and their depth forced to 0. Its window
     * backing quads (z = 1.0, depth test and write on) then stamped the near
     * plane over each window and every fighter behind failed the test: three
     * black panels. Unpack INLINE_ARRAY the way the hardware does, from the
     * SET_VERTEX_DATA_ARRAY_FORMAT slots. */
    int attr_layout = 0;
    if (!g_pg_cpu_layout_seen && g_pg.inline_count) {
        int a_pos = 2, a_uv = -1, a_col = -1;
        uint32_t adw = nv_inline_layout_from_attrs(&a_pos, &a_uv, &a_col);
        if (adw >= 2 && adw <= 16 && (g_pg.inline_count % adw) == 0) {
            stride = adw; lay_pos = a_pos; lay_uv = a_uv; lay_col = a_col;
            g_pg.hint_verts = 0;
            attr_layout = 1;
        }
    }
    if (!attr_layout)
    {   /* The guest's own vertex count, when it gave us one: an exact
         * division beats every other source. */
        uint32_t hv = g_pg.hint_verts;
        g_pg.hint_verts = 0;
        if (hv && g_pg.inline_count && (g_pg.inline_count % hv) == 0) {
            uint32_t hs = g_pg.inline_count / hv;
            if (hs >= 2 && hs <= 16 && hs != g_pg.vert_stride) {
                if (g_pg.layout_uv_off < 0 && g_pg.hint_declared_dw > 0 &&
                    hs > g_pg.hint_declared_dw)
                    g_pg.layout_uv_off = (int)g_pg.hint_declared_dw;
                g_pg.vert_stride = hs;
            }
            stride = g_pg.vert_stride; lay_uv = g_pg.layout_uv_off;
        }
        /* No hint, and the stride in force does not divide the payload, so it
         * provably is not this draw's -- it is whatever the last draw left.
         * SET_VERTEX_DATA_ARRAY_FORMAT is what the hardware itself unpacks an
         * INLINE_ARRAY with, and DOA3 does emit it (all 16 slots).
         *
         * Measured against cxbx at character select: of 2180 DrawVerticesUP
         * calls, 1672 are 2-vertex LINELIST at a 20-byte (5-dword) stride --
         * position + diffuse, no texcoords. Those are the panel borders
         * (0x0006DB1D, colour 80C8C8C8) and the background gradient
         * (0x000C9A9A / 0x000C9B4A, FF0A0A0A..FF282828 across the full 720).
         * Against the 13-dword stride of the textured panel before them they
         * parsed as zero vertices and every one was dropped. */
        else if (g_pg.inline_count && stride &&
                 (g_pg.inline_count % stride) != 0) {
            int a_pos = 2, a_uv = -1, a_col = -1;
            uint32_t adw = nv_inline_layout_from_attrs(&a_pos, &a_uv, &a_col);
            if (adw >= 2 && adw <= 16 && (g_pg.inline_count % adw) == 0) {
                stride = adw;
                /* Take the derived offsets only when this draw's vertex is NOT
                 * the size the CPU side declared -- then the CPU layout cannot
                 * describe it. When they agree the CPU layout is the better
                 * one; overriding it there sampled the textured panels at the
                 * wrong texcoord and striped them over the portrait. */
                if (adw != g_pg.hint_declared_dw) { lay_uv = a_uv; lay_col = a_col; lay_pos = a_pos; }
            } else if (g_pg.hint_declared_dw >= 2 && g_pg.hint_declared_dw <= 16 &&
                       (g_pg.inline_count % g_pg.hint_declared_dw) == 0) {
                stride = g_pg.hint_declared_dw;
            }
        }
    }

    uint32_t num_verts = g_pg.inline_count / stride;
    {   /* How many vertices this primitive actually needs. A flat 3 dropped
         * every LINE draw in the game -- and cxbx says 77% of this screen's
         * draws are 2-vertex LINELIST. */
        uint32_t min_verts;
        switch (g_pg.draw_mode) {
        case 1:  min_verts = 1; break;              /* POINTS               */
        case 2:                                     /* LINES                */
        case 3:                                     /* LINE_LOOP            */
        case 4:  min_verts = 2; break;              /* LINE_STRIP           */
        case 8:                                     /* QUADS                */
        case 9:  min_verts = 4; break;              /* QUAD_STRIP           */
        default: min_verts = 3; break;              /* triangles / polygon  */
        }
        if (num_verts < min_verts) {
            g_dbail[3]++; g_dbail_lastic = g_pg.inline_count;
            g_dbail_lastst = stride;
            return;
        }
    }
    g_dbail[4]++;

    

    const uint32_t *src = g_pg.inline_data;

    {   IDirect3DDevice8 *pdev = xbox_GetD3DDevice();
        if (pdev && submit_inline_points(pdev, src, num_verts, stride, lay_pos, lay_col))
            return;
        if (pdev && submit_inline_lines(pdev, src, num_verts, stride, lay_pos, lay_col))
            return;
        if (pdev && submit_inline_tris(pdev, src, num_verts, stride, lay_pos, lay_uv, lay_col))
            return;
    }


    

    int actual_prim_type = g_pg.d3d_prim_type;
    uint32_t out_vert_count = num_verts;

    /* Handle QUADS (mode 8): convert to triangle list (6 verts per quad) */
    int is_quads = (g_pg.draw_mode == 8);
    uint32_t num_quads = is_quads ? (num_verts / 4) : 0;
    if (is_quads) {
        out_vert_count = num_quads * 6;  /* 2 triangles per quad */
        actual_prim_type = D3DPT_TRIANGLELIST;
    }

    /* Calculate primitive count */
    uint32_t prim_count = 0;
    switch (actual_prim_type) {
        case D3DPT_TRIANGLELIST:  prim_count = out_vert_count / 3; break;
        case D3DPT_TRIANGLESTRIP: prim_count = out_vert_count - 2; break;
        case D3DPT_TRIANGLEFAN:   prim_count = out_vert_count - 2; break;
        case D3DPT_LINELIST:      prim_count = out_vert_count / 2; break;
        case D3DPT_LINESTRIP:     prim_count = out_vert_count - 1; break;
        default: prim_count = out_vert_count / 3; break;
    }
    if (prim_count == 0) {
        return;
    }

    /* Convert inline vertices to the shared screen-space format. */
    OutputVertex *out = (OutputVertex *)_alloca(out_vert_count * sizeof(OutputVertex));
    /* Screen-space offset of the loaded transform program. For pre-
     * transformed (XYZRHW) vertices the Xbox D3D runtime loads a passthrough
     * program that adds the screen-space offset, 0.53125 by default
     * (the HUD's: constants (1,1,2^24-1,1) and (0.53125,0.53125,0,0)). The
     * NV2A samples pixel centres at +0.5, so the game's sprites at x.5 land
     * on texel centres there. Leaving it out drew every inline 2D draw half
     * a pixel up and left: 1:1 HUD textures were sampled between texel rows
     * and the life bars' stencil mask (submitted at x.53, the frame at x.5)
     * ended a pixel away from where it does on hardware. The offset is
     * measured by running the program on two positions and applied only when
     * the program is exactly that: unit scale plus a sub-pixel offset. */
    float in_ox = 0.0f, in_oy = 0.0f;
    if (g_pg.vp.have_program && (g_pg.xform_mode & 3) == 2 && lay_pos >= 2) {
        float vin[NV2A_VP_NUM_INPUT][4], o0[NV2A_VP_NUM_OUTPUT][4], o1[NV2A_VP_NUM_OUTPUT][4];
        int s_;
        for (s_ = 0; s_ < NV2A_VP_NUM_INPUT; s_++) { vin[s_][0] = vin[s_][1] = vin[s_][2] = 0.0f; vin[s_][3] = 1.0f; }
        if (nv2a_vp_execute(&g_pg.vp, vin, o0)) {
            vin[0][0] = 100.0f; vin[0][1] = 100.0f;
            if (nv2a_vp_execute(&g_pg.vp, vin, o1)) {
                float sx_ = (o1[0][0] - o0[0][0]) / 100.0f, sy_ = (o1[0][1] - o0[0][1]) / 100.0f;
                /* 1.0 (line work): the supersampled menus (2x2 / 2x1) load
                 * the same program with a scale of 2 per supersampled axis;
                 * the vertices stay in display pixels here, so take the
                 * offset in display pixels (offset / scale). Without it
                 * every menu draw sat half a display pixel up / left of
                 * hardware: character select's name / style rule landed on
                 * one row instead of straddling two. */
                int ux_ = fabsf(sx_ - 1.0f) < 1e-4f || fabsf(sx_ - 2.0f) < 1e-4f;
                int uy_ = fabsf(sy_ - 1.0f) < 1e-4f || fabsf(sy_ - 2.0f) < 1e-4f;
                float ox_ = ux_ ? o0[0][0] / (sx_ > 1.5f ? 2.0f : 1.0f) : -1.0f;
                float oy_ = uy_ ? o0[0][1] / (sy_ > 1.5f ? 2.0f : 1.0f) : -1.0f;
                if (ux_ && uy_ && ox_ >= 0.0f && ox_ < 1.0f && oy_ >= 0.0f && oy_ < 1.0f) {
                    in_ox = ox_; in_oy = oy_;
                    {   extern FILE *g_doa3_mtrace;
                        if (g_doa3_mtrace && (sx_ > 1.5f || sy_ > 1.5f))
                            fprintf(g_doa3_mtrace, "@XYZRHW program scale %.0fx%.0f offset %.5f,%.5f -> %.5f,%.5f display\n",
                                    sx_, sy_, o0[0][0], o0[0][1], ox_, oy_); }
                }
            }
        }
    }

    /* Helper to convert one inline vertex */
    #define CONVERT_VERT(dst_idx, src_idx) do { \
        uint32_t _b = (src_idx) * stride; \
        out[dst_idx].x     = u2f(src[_b + 0]) + in_ox; \
        out[dst_idx].y     = u2f(src[_b + 1]) + in_oy; \
        /* The guest's own z. Hardcoding 0 put every 2D draw on the NEAR plane: \
         * character select submits its window backing quad at z = 1.0 with \
         * depth test and write on, so at z = 0 it stamped the near plane over \
         * the window and the character behind it (z ~ 0.82) failed LEQUAL and \
         * vanished. Only read it when the position actually carries one. */ \
        out[dst_idx].z     = nv_clamp_screen_z((lay_pos >= 3) ? u2f(src[_b + 2]) : 0.0f); \
        /* A 4-dword inline position is XYZRHW the game transformed on the \
         * CPU; its 4th float is 1/w. Forcing 1.0 interpolated the texture of \
         * every such triangle affinely (ground next to the camera stretched \
         * and slid as it turned). Honour it, guarded; 2D quads carry 1.0. */ \
        {   float _rw = (lay_pos >= 4) ? u2f(src[_b + 3]) : 1.0f; \
            out[dst_idx].rhw = (_rw > 0.0f && _rw < 1e6f) ? _rw : 1.0f; } \
        /* Untextured draws leave stack garbage in the texcoord slot (the \
         * main menu's black header band: 0x00D02590, 0x05137F5C); a NaN or \
         * huge value there blanked the whole quad on some frames. */ \
        out[dst_idx].u     = (lay_uv >= 0 && g_pg.tex[0].enabled) ? nv_sane_uv(u2f(src[_b + lay_uv])) : 0.0f; \
        out[dst_idx].v     = (lay_uv >= 0 && g_pg.tex[0].enabled) ? nv_sane_uv(u2f(src[_b + lay_uv + 1])) : 0.0f; \
        out[dst_idx].color = (lay_col >= 0) ? src[_b + lay_col] : 0xFFFFFFFFu; \
    } while(0)

    if (is_quads) {
        /* Convert quads (v0,v1,v2,v3) → two triangles (v0,v1,v2), (v0,v2,v3) */
        uint32_t out_idx = 0;
        for (uint32_t q = 0; q < num_quads; q++) {
            uint32_t qi = q * 4;
            CONVERT_VERT(out_idx + 0, qi + 0);  /* tri 1: v0 */
            CONVERT_VERT(out_idx + 1, qi + 1);  /* tri 1: v1 */
            CONVERT_VERT(out_idx + 2, qi + 2);  /* tri 1: v2 */
            CONVERT_VERT(out_idx + 3, qi + 0);  /* tri 2: v0 */
            CONVERT_VERT(out_idx + 4, qi + 2);  /* tri 2: v2 */
            CONVERT_VERT(out_idx + 5, qi + 3);  /* tri 2: v3 */
            out_idx += 6;
        }
    } else {
        for (uint32_t i = 0; i < num_verts; i++) {
            CONVERT_VERT(i, i);
        }
    }
    #undef CONVERT_VERT

    /* DOA3 interim: the movie quad's UVs are never written by the game-side
     * builder (all zeros). When a draw has NO usable texcoords but positions
     * span an area, derive full-range UVs from the position bounding box so
     * the bound dynamic texture (movie frame) maps across the quad. */
    if (lay_uv >= 0 && out_vert_count >= 3) {
        int all_zero = 1;
        for (uint32_t i = 0; i < out_vert_count; i++)
            if (out[i].u != 0.0f || out[i].v != 0.0f) { all_zero = 0; break; }
        if (all_zero) {
            float mnx = 1e9f, mxx = -1e9f, mny = 1e9f, mxy = -1e9f;
            for (uint32_t i = 0; i < out_vert_count; i++) {
                if (out[i].x < mnx) mnx = out[i].x;
                if (out[i].x > mxx) mxx = out[i].x;
                if (out[i].y < mny) mny = out[i].y;
                if (out[i].y > mxy) mxy = out[i].y;
            }
            if (mxx > mnx && mxy > mny) {
                for (uint32_t i = 0; i < out_vert_count; i++) {
                    out[i].u = (out[i].x - mnx) / (mxx - mnx);
                    out[i].v = (out[i].y - mny) / (mxy - mny);
                }
            }
        }
    }

    /* Chyron scroll: shift X for vertices in the chyron Y band (366-382).
     * Simple continuous scroll — no per-vertex wrapping to avoid artifacts
     * from split triangle-strip quads spanning the screen. */
    if (g_pg.chyron_scroll_offset != 0.0f && out_vert_count >= 6) {
        /* Check if this draw is in the chyron band */
        int is_chyron = 1;
        for (uint32_t i = 0; i < (out_vert_count < 8 ? out_vert_count : 8); i++) {
            if (out[i].y < 360.0f || out[i].y > 390.0f) {
                is_chyron = 0;
                break;
            }
        }
        if (is_chyron) {
            /* Find the total text width */
            float min_x = 9999.0f, max_x = -9999.0f;
            for (uint32_t i = 0; i < out_vert_count; i++) {
                if (out[i].x < min_x) min_x = out[i].x;
                if (out[i].x > max_x) max_x = out[i].x;
            }
            float text_width = max_x - min_x;

            /* Scroll loops: text slides left, then resets to start position.
             * Total cycle = text scrolls fully off-left + re-enters from right. */
            float cycle = text_width + 640.0f;
            float scroll = fmodf(g_pg.chyron_scroll_offset, cycle);

            /* Apply uniform shift to ALL vertices (no per-vertex wrap) */
            for (uint32_t i = 0; i < out_vert_count; i++) {
                out[i].x -= scroll;
            }
        }
    }

    /* Log first few draws' vertex positions (once) */
    if (g_pg_host.stats.draw_calls < 3 && num_verts >= 3) {
        uint32_t show = num_verts < 8 ? num_verts : 8;
        for (uint32_t i = 0; i < show; i++) {
            uint32_t b = i * stride;
        }
    }

    /* Get D3D8 device */
    IDirect3DDevice8 *dev = xbox_GetD3DDevice();
    if (!dev) return;

    g_nv_draw_has_uv = (lay_uv >= 0);
    g_nv_draw_inline = 1;
    nv_apply_draw_state_cpu(dev, out, out_vert_count, 0);
    OutputVertex timer_body[12];
    int timer_edge = 0;
    if (g_pg.draw_mode == 7 && !g_pg.depth_test &&
        !d3d8_OffscreenTargetActive() && nv_use_vertex_diffuse(1) &&
        g_pg.tex[0].enabled && g_pg.tex[0].format == 0x07710B2Au &&
        nv_d3d_magfilter(g_pg.tex[0].filter >> 24) == 2 /* LINEAR */ &&
        nv_timer_body_edge(out, out_vert_count, timer_body)) {
        out = timer_body;
        out_vert_count = 12;
        prim_count = 4;
        timer_edge = 1;
    }
    g_pg.gtss_valid = 0;
    g_pg.tss1_valid = 0;
    g_nv_draw_inline = 0;
    {
        extern int debug_hide_ui_get(void);
        /* Keep array/depth-tested geometry and offscreen reflection/mask draws. */
        if (debug_hide_ui_get() && !g_pg.depth_test && !d3d8_OffscreenTargetActive()) return;
    }
    /* Training-mode vignette (0.0.174): two untextured, blended, black bands
     * with an alpha gradient across the top and bottom of the guest screen
     * (alpha 0x99 at the edge, 0 inward). As 2D draws they land in the
     * centred 16:9 HUD canvas, so at 21:9 and 32:9 their ends showed as hard
     * vertical edges. A band like that spans the full guest width; widen it
     * to the full target width. */
    int vignette = 0;
    if (video_is_ultrawide() && g_pg.blend_enable && !g_pg.depth_test &&
        !g_pg.tex[0].enabled && !d3d8_OffscreenTargetActive() &&
        out_vert_count >= 3 && out_vert_count <= 6) {
        extern int doa3_guest_display_size(unsigned *w, unsigned *h);
        unsigned gw = (g_pg.surface_clip_h >> 16) & 0xFFFF, gh = (g_pg.surface_clip_v >> 16) & 0xFFFF;
        float x0 = 1e30f, x1 = -1e30f, y0 = 1e30f, y1 = -1e30f;
        int black = 1;
        uint32_t amin = 0xFF, amax = 0;
        doa3_guest_display_size(&gw, &gh);
        for (uint32_t i = 0; i < out_vert_count; i++) {
            uint32_t a = out[i].color >> 24;
            if (out[i].x < x0) x0 = out[i].x; if (out[i].x > x1) x1 = out[i].x;
            if (out[i].y < y0) y0 = out[i].y; if (out[i].y > y1) y1 = out[i].y;
            if (out[i].color & 0x00FFFFFFu) black = 0;
            if (a < amin) amin = a; if (a > amax) amax = a;
        }
        /* 0.1.4: only the gradient band is the vignette. The menu screens
         * (mode, character and stage select) draw a solid black band of
         * uniform alpha behind their header; it belongs to the centred 16:9
         * HUD canvas and widening it laid a black bar over the 3D scene's
         * full width at 21:9 and 32:9. */
        if (gw && gh && black && amin != amax && x0 <= 4.0f && x1 >= (float)gw - 4.0f &&
            y1 - y0 < (float)gh * 0.75f)
            vignette = 1;
        {   extern FILE *g_doa3_mtrace;
            if (g_doa3_mtrace && black && x1 - x0 > (float)gw * 0.5f)
                fprintf(g_doa3_mtrace, "@VIGNETTE verts %u box(%.1f,%.1f)-(%.1f,%.1f) alpha %02X..%02X guest %ux%u -> %s\n",
                        out_vert_count, x0, y0, x1, y1, amin, amax, gw, gh, vignette ? "full width" : "left");
        }
    }
    int hud = nv_fit_to_backbuffer(out, out_vert_count, 1);
    /* rollback.460: the life bars' stencil rectangles (textured 4-vertex
     * sprites, colour writes off, stencil on, 24 rows of the 720-wide fight
     * surface starting at row 25..45) mark a frame with the fight HUD up; the
     * netplay name tags show only then. */
    if (out_vert_count == 4 && g_pg.tex[0].enabled && g_pg.color_mask == 0 && g_pg.stencil_enable &&
        !g_pg.depth_test && !d3d8_OffscreenTargetActive() && ((g_pg.surface_clip_h >> 16) & 0xFFFF) <= 720u) {
        float y0 = out[0].y, y1 = out[0].y, pp = g_fit_surface_px[1] > 1e-3f ? g_fit_surface_px[1] : 1.0f;
        uint32_t i_;
        for (i_ = 1; i_ < 4; ++i_) { if (out[i_].y < y0) y0 = out[i_].y; if (out[i_].y > y1) y1 = out[i_].y; }
        {   float rows = (y1 - y0) / pp, top = (y0 - g_fit_origin[1]) / pp;
            if (fabsf(rows - 24.0f) < 0.6f && top >= 24.5f && top <= 45.5f) {
                extern unsigned g_doa3_frames_presented;
                g_doa3_lifebar_frame = g_doa3_frames_presented;
            }
        }
    }
    if (vignette && hud) {
        unsigned bw = d3d8_GetBackbufferWidth();
        float hx = 0.0f, hwid = (float)bw;
        video_hud_region(bw, &hx, &hwid);
        if (hwid > 0.0f) {
            /* The guest band runs 0.53..720.53 (the pixel-centre offset); pin
             * its ends to the target edges so no sliver is left uncovered. */
            float mn = 1e30f, mx = -1e30f;
            for (uint32_t i = 0; i < out_vert_count; i++) {
                out[i].x = (out[i].x - hx) * (float)bw / hwid;
                if (out[i].x < mn) mn = out[i].x;
                if (out[i].x > mx) mx = out[i].x;
            }
            for (uint32_t i = 0; i < out_vert_count; i++) {
                if (out[i].x == mn) out[i].x = 0.0f;
                else if (out[i].x == mx) out[i].x = (float)bw;
            }
        }
    }
    /* Begin scene if needed */
    dev->lpVtbl->BeginScene(dev);

    
    /* Draw.
     *
     * OutputVertex is PRE-TRANSFORMED (XYZRHW screen space, diffuse, one
     * texcoord), so it must go through the fixed-function pipeline. If the
     * game currently has a programmable vertex shader bound -- and DOA3 always
     * does on its 3D screens -- the D3D8 layer would otherwise bind that
     * shader plus its own input layout (d3d8_vsh_prepare_draw) and run our
     * screen-space quads through the game's object-space vertex program with
     * the game's matrices. The geometry then lands nowhere and nothing is
     * visible, whatever colour or texture the draw asked for.
     *
     * Select the matching FVF for the duration of the draw and restore the
     * game's shader afterwards, so the guest's own pipeline state is
     * unaffected. */
    {
        DWORD prev_vs = 0;
        HRESULT got = dev->lpVtbl->GetVertexShader(dev, &prev_vs);
        dev->lpVtbl->SetVertexShader(dev,
            D3DFVF_XYZRHW | D3DFVF_DIFFUSE | D3DFVF_TEX1);

        /* 0.0.175: the widened vignette must not be scissored back to the
         * HUD canvas by its full-screen window clip. */
        int clipped = nv_apply_window_clip(vignette ? 0 : hud);
        /* Wide lines. D3D11 rasterises every line one pixel wide; the guest
         * asks for SET_LINE_WIDTH in surface pixels (6.3 fixed point; the
         * menus' 0x10 / 0x20 = 2 / 4 px of the 1440x960 supersampled
         * surface, i.e. 1 / 2 display pixels). Each segment is drawn as a
         * quad of that width.
         * 1.0 (line work): the width is scaled per axis by the draw's own
         * surface-to-host scale (nv_fit_to_backbuffer). It used to be scaled
         * by backbuffer width / surface width, so at 21:9 and 32:9 -- where
         * the menus keep their 16:9 size in a centred canvas -- lines grew
         * to 3 and 5 px, and even at 16:9 horizontal edges took the
         * horizontal stretch (2.4 px instead of 2).
         * The Xbox resolves the supersampled surface by averaging, so a line
         * that straddles display rows shows as two partly covered rows
         * (character select's name / style rule: ~50% white on two rows).
         * Axis-aligned segments on plain colour draws reproduce that: one
         * quad per host row or column, its alpha scaled by the coverage. */
        if ((g_pg.d3d_prim_type == D3DPT_LINELIST || g_pg.d3d_prim_type == D3DPT_LINESTRIP) &&
            g_pg.line_width && out_vert_count >= 2) {
            float lw = (float)g_pg.line_width / 8.0f;
            float tx = lw * g_fit_surface_px[0], ty = lw * g_fit_surface_px[1];
            uint32_t cm = g_pg.color_mask;
            int all_rgb = (cm & NV097_SET_COLOR_MASK_RED_WRITE_ENABLE) &&
                          (cm & NV097_SET_COLOR_MASK_GREEN_WRITE_ENABLE) &&
                          (cm & NV097_SET_COLOR_MASK_BLUE_WRITE_ENABLE);
            /* blend off, or SRC_ALPHA / ONE_MINUS_SRC_ALPHA */
            int std_blend = g_pg.blend_enable && g_pg.blend_sfactor == 0x0302 &&
                            g_pg.blend_dfactor == 0x0303;
            int coverage = all_rgb && !g_pg.stencil_enable && !g_pg.depth_mask &&
                           (!g_pg.blend_enable || std_blend) && !d3d8_OffscreenTargetActive();
            if (tx > 1.25f || ty > 1.25f || coverage) {
                uint32_t nseg = (g_pg.d3d_prim_type == D3DPT_LINELIST) ? out_vert_count / 2 : out_vert_count - 1;
                uint32_t span = 17;
                OutputVertex *q = (OutputVertex *)_alloca(nseg * 6 * span * sizeof(OutputVertex));
                uint32_t k, m = 0;
                for (k = 0; k < nseg; k++) {
                    const OutputVertex *a = (g_pg.d3d_prim_type == D3DPT_LINELIST) ? &out[2 * k] : &out[k];
                    const OutputVertex *b = a + 1;
                    float dx = b->x - a->x, dy = b->y - a->y, len = sqrtf(dx * dx + dy * dy);
                    float ux, uy, nx, ny;
                    OutputVertex c[4];
                    int horiz = fabsf(dy) < 1e-3f && fabsf(dx) >= 1e-3f;
                    int vert  = fabsf(dx) < 1e-3f && fabsf(dy) >= 1e-3f;
                    if (coverage && (horiz || vert)) {
                        /* The thickness span is rasterised on the guest's
                         * SURFACE grid (pixels whose centre it covers), as
                         * the NV2A does, then each host pixel takes the
                         * share of covered surface pixels inside it -- the
                         * resolve's average at 1x, sharp edges at 2x. */
                        float t = horiz ? ty : tx, ctr = horiz ? a->y : a->x;
                        float pp = g_fit_surface_px[horiz ? 1 : 0], org = g_fit_origin[horiz ? 1 : 0];
                        float s0 = horiz ? (a->x < b->x ? a->x : b->x) : (a->y < b->y ? a->y : b->y);
                        float s1 = horiz ? (a->x < b->x ? b->x : a->x) : (a->y < b->y ? b->y : a->y);
                        float covs[16];
                        int r, r0, nr, k0, k1, kk, whole = 1;
                        if (pp < 1e-3f) pp = 1e-3f;
                        {   /* 0.2.26: the ends too. Along the line it covers
                             * the surface pixels whose centres lie between
                             * its (1/16-truncated) ends; the raw ends at
                             * x.53125 started the side edges one row late,
                             * leaving a notch in every box's top corners
                             * (life bar frame, Sparring menu buttons). */
                            float pl = g_fit_surface_px[horiz ? 0 : 1], ol = g_fit_origin[horiz ? 0 : 1];
                            if (pl > 1e-3f) {
                                float e0 = floorf((s0 - ol) / pl * 16.0f) / 16.0f;
                                float e1 = floorf((s1 - ol) / pl * 16.0f) / 16.0f;
                                float ka = ceilf(e0 - 0.5f), kb = ceilf(e1 - 0.5f);
                                if (kb <= ka) kb = ka + 1.0f;
                                s0 = ol + ka * pl;
                                s1 = ol + kb * pl;
                            }
                        }
                        {   /* 0.2.25: the NV2A keeps 4 fractional bits of a
                             * screen position. Truncating the centre to
                             * 1/16 surface pixel puts the HUD's 0.53125-offset
                             * lines (fight life bar frame, x.53125) on the
                             * same rows as hardware: 60.53125 -> 60.5, a
                             * 2 px line covering rows 59 and 60, not 60, 61. */
                            float cs = floorf((ctr - org) / pp * 16.0f) / 16.0f;
                            float hs = t * 0.5f / pp;
                            k0 = (int)ceilf(cs - hs - 0.5f);            /* first centre >= lo */
                            k1 = (int)ceilf(cs + hs - 0.5f) - 1;        /* last centre < hi */
                        }
                        if (k1 < k0) k1 = k0;                           /* never lose a line */
                        r0 = (int)floorf(org + (float)k0 * pp);
                        nr = (int)ceilf(org + (float)(k1 + 1) * pp) - r0;
                        if (nr < 1) nr = 1;
                        if (nr > 16) nr = 16;
                        for (r = 0; r < nr; ++r) covs[r] = 0.0f;
                        for (kk = k0; kk <= k1; ++kk) {
                            float ea = org + (float)kk * pp, eb = ea + pp;
                            for (r = 0; r < nr; ++r) {
                                float pa = (float)(r0 + r), pb = pa + 1.0f;
                                float ov = (eb < pb ? eb : pb) - (ea > pa ? ea : pa);
                                if (ov > 0.0f) covs[r] += ov;
                            }
                        }
                        if (pp >= 0.999f) {
                            /* 0.2.31: a surface stretched to the host (the
                             * fight surface at 16:9: 1.186) is not averaged on
                             * hardware -- each surface pixel is wholly one
                             * primitive's, and the TV / scaler resamples the
                             * finished picture. Fractional coverage here let a
                             * line and a neighbouring fill share a host column
                             * at partial alpha each (a darker stripe at panel
                             * edges, a washed-out life bar frame). Give each
                             * host pixel to the surface pixel under its centre. */
                            float A_ = org + (float)k0 * pp, B_ = org + (float)(k1 + 1) * pp;
                            int ra = (int)ceilf(A_ - 0.5f), rb = (int)ceilf(B_ - 0.5f);
                            if (rb <= ra) rb = ra + 1;
                            /* rollback.456 (Matt): one quad for the whole
                             * span. One per host row was capped at 16 rows, so
                             * from 4x the Player Entry boxes' 0x20 lines (4
                             * surface px: 19 host px wide at 4x, 24 at 5x) lost
                             * their far rows and columns. */
                            r0 = ra; nr = 1; whole = rb - ra;
                            covs[0] = 1.0f;
                        }
                        for (r = r0; r < r0 + nr && m + 6 <= nseg * 6 * span; ++r) {
                            float cov = covs[r - r0];
                            uint32_t alpha, col;
                            if (cov < 1.0f / 64.0f) continue;
                            if (cov > 1.0f) cov = 1.0f;
                            alpha = g_pg.blend_enable ? (a->color >> 24) : 255u;
                            alpha = (uint32_t)((float)alpha * cov + 0.5f);
                            col = (a->color & 0x00FFFFFFu) | (alpha << 24);
                            c[0] = *a; c[1] = *a; c[2] = *b; c[3] = *b;
                            if (horiz) {
                                c[0].x = s0; c[0].y = (float)r;      c[1].x = s0; c[1].y = (float)(r + whole);
                                c[2].x = s1; c[2].y = (float)r;      c[3].x = s1; c[3].y = (float)(r + whole);
                            } else {
                                c[0].y = s0; c[0].x = (float)r;      c[1].y = s0; c[1].x = (float)(r + whole);
                                c[2].y = s1; c[2].x = (float)r;      c[3].y = s1; c[3].x = (float)(r + whole);
                            }
                            c[0].color = c[1].color = c[2].color = c[3].color = col;
                            q[m++] = c[0]; q[m++] = c[2]; q[m++] = c[3];
                            q[m++] = c[0]; q[m++] = c[3]; q[m++] = c[1];
                        }
                        continue;
                    }
                    if (len < 1e-4f) { ux = 1.0f; uy = 0.0f; } else { ux = dx / len; uy = dy / len; }
                    /* No end caps: the guest already overlaps its segments at
                     * the corners (character select's top edge starts 3.5 px
                     * left of the side edge); capping them made the top and
                     * bottom edges overshoot the sides. */
                    nx = -uy * (tx > 1.0f ? tx : 1.0f) * 0.5f;
                    ny = ux * (ty > 1.0f ? ty : 1.0f) * 0.5f;
                    c[0] = *a; c[0].x = a->x + nx; c[0].y = a->y + ny;
                    c[1] = *a; c[1].x = a->x - nx; c[1].y = a->y - ny;
                    c[2] = *b; c[2].x = b->x + nx; c[2].y = b->y + ny;
                    c[3] = *b; c[3].x = b->x - nx; c[3].y = b->y - ny;
                    q[m++] = c[0]; q[m++] = c[2]; q[m++] = c[3];
                    q[m++] = c[0]; q[m++] = c[3]; q[m++] = c[1];
                }
                if (coverage && !g_pg.blend_enable) {
                    /* the coverage rides in alpha: blend it over what is there */
                    dev->lpVtbl->SetRenderState(dev, D3DRS_ALPHABLENDENABLE, TRUE);
                    dev->lpVtbl->SetRenderState(dev, D3DRS_SRCBLEND, D3DBLEND_SRCALPHA);
                    dev->lpVtbl->SetRenderState(dev, D3DRS_DESTBLEND, D3DBLEND_INVSRCALPHA);
                }
                if (coverage) dev->lpVtbl->SetRenderState(dev, D3DRS_ALPHATESTENABLE, FALSE);
                nv_mtrace_draw("inline-wideline", q, m);
                if (m) dev->lpVtbl->DrawPrimitiveUP(dev, D3DPT_TRIANGLELIST, m / 3, q, sizeof(OutputVertex));
                if (clipped) { extern void d3d8_ResetScissorRect(void); d3d8_ResetScissorRect(); }
                if (got == 0) dev->lpVtbl->SetVertexShader(dev, prev_vs);
                g_pg_host.stats.draw_calls++;
                g_pg_host.stats.vertices_submitted += num_verts;
                return;
            }
        }
        /* 0.2.30: 1:1 sprites on the supersampled menus sample texel
         * centres. The menus' sprites carry one texel per display pixel
         * (character select's names: 14 texels over 14 display rows of a
         * 128x256 atlas). With the display offset (x.77) a host pixel centre
         * fell 0.23 texel past a texel centre, so the bottom row blended a
         * quarter of the atlas row below it -- the top of the next fighter's
         * name, a dotted line under each name. Hardware averages two surface
         * rows that both land inside the texel. Shift the UVs (by under half a
         * texel) so the first covered host pixel samples a texel centre, on
         * each axis whose texel-per-host-pixel ratio is 1. */
        if (out_vert_count == 4 && g_pg.tex[0].enabled &&
            (g_pg.d3d_prim_type == D3DPT_TRIANGLESTRIP || g_pg.d3d_prim_type == D3DPT_TRIANGLEFAN) &&
            (g_fit_surface_px[0] < 0.999f || g_fit_surface_px[1] < 0.999f) &&
            !d3d8_OffscreenTargetActive()) {
            const int s_tenv = 1;   /* rollback.483: DOA3_SPRITE_TEXEL_SNAP=0 is gone */
            float x0 = out[0].x, x1 = out[0].x, y0 = out[0].y, y1 = out[0].y;
            int i_, rect = 1;
            for (i_ = 1; i_ < 4; ++i_) {
                if (out[i_].x < x0) x0 = out[i_].x; if (out[i_].x > x1) x1 = out[i_].x;
                if (out[i_].y < y0) y0 = out[i_].y; if (out[i_].y > y1) y1 = out[i_].y;
            }
            for (i_ = 0; i_ < 4 && rect; ++i_)
                if ((fabsf(out[i_].x - x0) > 1e-3f && fabsf(out[i_].x - x1) > 1e-3f) ||
                    (fabsf(out[i_].y - y0) > 1e-3f && fabsf(out[i_].y - y1) > 1e-3f)) rect = 0;
            if (rect && s_tenv && x1 - x0 > 1.0f && y1 - y0 > 1.0f) {
                uint32_t fmt = g_pg.tex[0].format;
                float tw = (float)(1u << ((fmt >> 20) & 0xF)), th = (float)(1u << ((fmt >> 24) & 0xF));
                int ax;
                for (ax = 0; ax < 2; ++ax) {
                    float lo = ax ? y0 : x0, hi = ax ? y1 : x1, size = ax ? th : tw;
                    float t_lo = 0.0f, t_hi = 0.0f, umax = 0.0f;
                    int have_lo = 0, have_hi = 0;
                    for (i_ = 0; i_ < 4; ++i_) {
                        float pos = ax ? out[i_].y : out[i_].x, t = ax ? out[i_].v : out[i_].u;
                        if (fabsf(t) > umax) umax = fabsf(t);
                        if (fabsf(pos - lo) < 1e-3f) { t_lo = t; have_lo = 1; }
                        else if (fabsf(pos - hi) < 1e-3f) { t_hi = t; have_hi = 1; }
                    }
                    if (!have_lo || !have_hi) continue;
                    if (umax > 1.5f) size = 1.0f;                /* texel coordinates (linear) */
                    {
                        float per = (t_hi - t_lo) * size / (hi - lo);   /* texels per host pixel */
                        float pc, tc, d;
                        if (fabsf(fabsf(per) - 1.0f) > 0.02f) continue;
                        pc = ceilf(lo - 0.5f) + 0.5f;                     /* first covered centre */
                        tc = t_lo * size + (pc - lo) * per;
                        d = (floorf(tc) + 0.5f) - tc;                     /* to the texel centre */
                        if (fabsf(d) < 1e-4f) continue;
                        for (i_ = 0; i_ < 4; ++i_) {
                            if (ax) out[i_].v += d / size; else out[i_].u += d / size;
                        }
                    }
                }
            }
        }
        /* 0.2.32: keep a 2D sprite's samples inside its own texels. Menu
         * sprites are pieces of atlases (Options buttons: 5-texel end caps
         * of a 64-wide atlas drawn over 5.93 host pixels at 16:9); the last
         * covered host pixel's centre fell 0.4 texel past the piece and the
         * bilinear filter took in the neighbouring atlas column -- a one
         * pixel blue bar down Game Settings' buttons, a bright sliver on the
         * Button Config frames. Hardware draws the piece at 720 wide, where
         * it does not reach that far. Per axis, if the first / last covered
         * host pixel samples outside [first texel centre, last texel centre]
         * of the piece, the mapping is pulled in to those centres.
         */
        if (out_vert_count == 4 && g_pg.tex[0].enabled &&
            (g_pg.d3d_prim_type == D3DPT_TRIANGLESTRIP || g_pg.d3d_prim_type == D3DPT_TRIANGLEFAN) &&
            !d3d8_OffscreenTargetActive()) {
            const int s_cenv = 1;   /* rollback.483: DOA3_SPRITE_CLAMP=0 is gone */
            float x0 = out[0].x, x1 = out[0].x, y0 = out[0].y, y1 = out[0].y;
            int i_, rect = 1;
            for (i_ = 1; i_ < 4; ++i_) {
                if (out[i_].x < x0) x0 = out[i_].x; if (out[i_].x > x1) x1 = out[i_].x;
                if (out[i_].y < y0) y0 = out[i_].y; if (out[i_].y > y1) y1 = out[i_].y;
            }
            for (i_ = 0; i_ < 4 && rect; ++i_) {
                if ((fabsf(out[i_].x - x0) > 1e-3f && fabsf(out[i_].x - x1) > 1e-3f) ||
                    (fabsf(out[i_].y - y0) > 1e-3f && fabsf(out[i_].y - y1) > 1e-3f)) rect = 0;
                if (fabsf(out[i_].u) > 1.001f || fabsf(out[i_].v) > 1.001f) rect = 0;   /* tiled / texel coords */
            }
            if (rect && s_cenv && x1 - x0 > 1.0f && y1 - y0 > 1.0f) {
                uint32_t fmt = g_pg.tex[0].format;
                float tw = (float)(1u << ((fmt >> 20) & 0xF)), th = (float)(1u << ((fmt >> 24) & 0xF));
                int ax;
                for (ax = 0; ax < 2; ++ax) {
                    float lo = ax ? y0 : x0, hi = ax ? y1 : x1, size = ax ? th : tw;
                    float t_lo = 0.0f, t_hi = 0.0f, pc0, pc1, per, tc0, tc1, tmin, tmax, n0, n1, k;
                    int have_lo = 0, have_hi = 0, consistent = 1;
                    for (i_ = 0; i_ < 4; ++i_) {
                        float pos = ax ? out[i_].y : out[i_].x, t = ax ? out[i_].v : out[i_].u;
                        if (fabsf(pos - lo) < 1e-3f) { if (have_lo && fabsf(t - t_lo) > 1e-6f) consistent = 0; t_lo = t; have_lo = 1; }
                        else { if (have_hi && fabsf(t - t_hi) > 1e-6f) consistent = 0; t_hi = t; have_hi = 1; }
                    }
                    if (!have_lo || !have_hi || !consistent) continue;
                    if (fabsf(t_hi - t_lo) * size < 1.5f) continue;            /* under 2 texels */
                    pc0 = ceilf(lo - 0.5f) + 0.5f;                              /* first covered centre */
                    pc1 = ceilf(hi - 0.5f) - 0.5f;                              /* last covered centre */
                    if (pc1 <= pc0) continue;
                    per = (t_hi - t_lo) * size / (hi - lo);                     /* texels per host px */
                    tc0 = t_lo * size + (pc0 - lo) * per;
                    tc1 = t_lo * size + (pc1 - lo) * per;
                    tmin = (t_lo < t_hi ? t_lo : t_hi) * size + 0.5f;
                    tmax = (t_lo < t_hi ? t_hi : t_lo) * size - 0.5f;
                    n0 = tc0 < tmin ? tmin : (tc0 > tmax ? tmax : tc0);
                    n1 = tc1 < tmin ? tmin : (tc1 > tmax ? tmax : tc1);
                    if (fabsf(n0 - tc0) < 1e-4f && fabsf(n1 - tc1) < 1e-4f) continue;
                    k = (n1 - n0) / (pc1 - pc0);                                /* new texels per px */
                    for (i_ = 0; i_ < 4; ++i_) {
                        float pos = ax ? out[i_].y : out[i_].x;
                        float t = (n0 + (pos - pc0) * k) / size;
                        if (ax) out[i_].v = t; else out[i_].u = t;
                    }
                }
            }
        }
        /* rollback.453 (Matt): a light one-pixel line along the top of an
         * empty life bar at 2x and up. The bar's dark backdrop (black, alpha
         * 0x80, the bar-shape texture 0x03ACD000) and its frame (0x03AC8C00)
         * are separate textured sprites over the same 24 rows, 1 texel per
         * fight-surface row, made to meet at the 720x480 surface's pixel
         * centres. At 1x each host row samples a texel centre; at 2x and up
         * host rows sample between texels, so the row where the frame's edge
         * fades out is also where the backdrop's edge fades in, and the stage
         * shows through both. On the fight surface, during a fight, a black
         * translucent axis-aligned textured sprite with 1 texel per surface
         * row whose surface rows are more than one host pixel tall is drawn
         * one surface row at a time, each row sampling its texel at the row's
         * centre as the 720x480 surface does.
         * rollback.455: the line stayed with the backdrop alone in rows (rb454
         * trace 06825, 2x: frame shadow 105 73 70 73, then 116, then the
         * backdrop 106 95): the frame is filtered between its last shadow row
         * and the transparent row under it, half covering the host row where
         * the backdrop has not started. The frame is drawn in rows too now --
         * both layers as at 1x, where they meet -- for any colour of sprite
         * in the life bar band (24 surface rows starting at row 25..45). */
        if (out_vert_count == 4 && g_pg.tex[0].enabled && g_pg.blend_enable && !g_pg.depth_test &&
            g_pg.blend_sfactor == 0x0302 && g_pg.blend_dfactor == 0x0303 &&
            (g_pg.d3d_prim_type == D3DPT_TRIANGLESTRIP || g_pg.d3d_prim_type == D3DPT_TRIANGLEFAN) &&
            ((g_pg.surface_clip_h >> 16) & 0xFFFF) <= 720u && !d3d8_OffscreenTargetActive() &&
            g_fit_surface_px[1] > 1.5f && (out[0].color >> 24) > 0u) {
            extern int training_fight_phase(void);
            const int s_benv = 1;   /* rollback.483: DOA3_HUD_BACKDROP_ROWS=0 is gone */
            int ph = training_fight_phase(), i_, rect = 1;
            float x0 = out[0].x, x1 = out[0].x, y0 = out[0].y, y1 = out[0].y;
            float u_l = 0, u_r = 0, v_t = 0, v_b = 0;
            for (i_ = 1; i_ < 4; ++i_) {
                if (out[i_].color != out[0].color) rect = 0;
                if (out[i_].x < x0) x0 = out[i_].x; if (out[i_].x > x1) x1 = out[i_].x;
                if (out[i_].y < y0) y0 = out[i_].y; if (out[i_].y > y1) y1 = out[i_].y;
            }
            for (i_ = 0; i_ < 4 && rect; ++i_) {
                int lx = fabsf(out[i_].x - x0) < 1e-3f, ly = fabsf(out[i_].y - y0) < 1e-3f;
                if ((!lx && fabsf(out[i_].x - x1) > 1e-3f) || (!ly && fabsf(out[i_].y - y1) > 1e-3f)) rect = 0;
                if (lx) u_l = out[i_].u; else u_r = out[i_].u;
                if (ly) v_t = out[i_].v; else v_b = out[i_].v;
            }
            for (i_ = 0; i_ < 4 && rect; ++i_) {   /* u along x, v along y only */
                int lx = fabsf(out[i_].x - x0) < 1e-3f, ly = fabsf(out[i_].y - y0) < 1e-3f;
                if (fabsf(out[i_].u - (lx ? u_l : u_r)) > 1e-6f || fabsf(out[i_].v - (ly ? v_t : v_b)) > 1e-6f) rect = 0;
            }
            if (rect && s_benv && ph >= 0 && ph <= 5 && x1 - x0 > 1.0f && y1 - y0 > 1.0f) {
                uint32_t fmt = g_pg.tex[0].format;
                float th = (float)(1u << ((fmt >> 24) & 0xF)), pp = g_fit_surface_px[1], org = g_fit_origin[1];
                float rows = (y1 - y0) / pp, texels = fabsf(v_b - v_t) * th;
                if (fabsf(v_b) > 1.5f || fabsf(v_t) > 1.5f) texels = fabsf(v_b - v_t);   /* texel coordinates */
                int jt = (int)ceilf((y0 - org) / pp - 0.5f);
                /* rollback.455: the life bar band only -- 24 surface rows from
                 * row 25..45 (the frame and its backdrop: rows 33..56); the
                 * names, timer and round marks are other heights. */
                if (fabsf(rows - 24.0f) < 0.6f && jt >= 25 && jt <= 45 && fabsf(texels - rows) < 0.05f * rows) {
                    int j0 = jt, j1 = (int)ceilf((y1 - org) / pp - 0.5f), j, m = 0;
                    OutputVertex *q = (OutputVertex *)_alloca((size_t)(j1 - j0 + 1) * 6 * sizeof(OutputVertex));
                    for (j = j0; j < j1; ++j) {
                        float ya = org + (float)j * pp, yb = ya + pp, yc = ya + pp * 0.5f;
                        float v = v_t + (yc - y0) * (v_b - v_t) / (y1 - y0);
                        float ts = (fabsf(v_b) > 1.5f || fabsf(v_t) > 1.5f) ? 1.0f : th;   /* rollback.454: */
                        v = (floorf(v * ts) + 0.5f) / ts;                                   /* the texel's centre */
                        OutputVertex c0 = out[0], c1, c2, c3;
                        c0.x = x0; c0.y = ya; c0.u = u_l; c0.v = v;
                        c1 = c0; c1.x = x1; c1.u = u_r;
                        c2 = c1; c2.y = yb;
                        c3 = c0; c3.y = yb;
                        q[m++] = c0; q[m++] = c1; q[m++] = c2;
                        q[m++] = c0; q[m++] = c2; q[m++] = c3;
                    }
                    nv_mtrace_draw("inline-backdroprows", q, (uint32_t)m);
                    if (m) dev->lpVtbl->DrawPrimitiveUP(dev, D3DPT_TRIANGLELIST, (UINT)m / 3, q, sizeof(OutputVertex));
                    if (clipped) { extern void d3d8_ResetScissorRect(void); d3d8_ResetScissorRect(); }
                    if (got == 0) dev->lpVtbl->SetVertexShader(dev, prev_vs);
                    g_pg_host.stats.draw_calls++;
                    g_pg_host.stats.vertices_submitted += num_verts;
                    return;
                }
            }
        }
        /* 0.2.29: plain-colour rectangles on the supersampled menus get the
         * same surface-grid edges as the lines above. The Sparring pause
         * menu's grey option panels are a translucent quad (325.1..614.5 at
         * 16:9) framed by width-0x20 lines; the lines' partial edge columns
         * met the quad's hard edge one column apart, leaving a one-pixel
         * stripe at the panel's right (16:9) or left (21:9) edge. The quad's
         * edges now cover the host pixels by the share of surface pixels
         * inside them (hardware's 2x2 / 2x1 average): up to 3 x 3 pieces,
         * each with its alpha scaled. Only when the surface is finer than the
         * host on an axis (1x menus), the quad is untextured, axis-aligned
         * and one colour, and the state allows the alpha to carry coverage.
         */
        /* 0.2.30: also translucent ones on the 720x480 fight surface when it
         * is stretched to the host (16:9: 1.186 host px per surface px): the
         * Sparring pause menu is drawn there, not on the menus' surface. */
        /* 0.2.31: and translucent textured sprites on the supersampled
         * menus (character select's COM. tab: its hard left edge left the
         * frame line's partial column dark between them). */
        if (out_vert_count == 4 &&
            (!g_pg.tex[0].enabled ||
             ((g_fit_surface_px[0] < 0.999f || g_fit_surface_px[1] < 0.999f) &&
              g_pg.blend_enable && (out[0].color >> 24) < 0xFFu)) &&
            (g_pg.d3d_prim_type == D3DPT_TRIANGLESTRIP || g_pg.d3d_prim_type == D3DPT_TRIANGLEFAN) &&
            (g_fit_surface_px[0] < 0.999f || g_fit_surface_px[1] < 0.999f ||
             ((fabsf(g_fit_surface_px[0] - 1.0f) > 1e-3f || fabsf(g_fit_surface_px[1] - 1.0f) > 1e-3f) &&
              g_pg.blend_enable && (out[0].color >> 24) < 0xFFu)) &&
            !d3d8_OffscreenTargetActive()) {
            const int s_qenv = 1;   /* rollback.483: DOA3_QUAD_COVERAGE=0 is gone */
            uint32_t cm = g_pg.color_mask;
            float x0 = out[0].x, x1 = out[0].x, y0 = out[0].y, y1 = out[0].y;
            int rect = 1, i_;
            for (i_ = 1; i_ < 4; ++i_) {
                if (out[i_].color != out[0].color) rect = 0;
                /* a textured one must map u along x and v along y only */
                if (g_pg.tex[0].enabled &&
                    ((fabsf(out[i_].x - out[0].x) < 1e-3f && fabsf(out[i_].u - out[0].u) > 1e-6f) ||
                     (fabsf(out[i_].y - out[0].y) < 1e-3f && fabsf(out[i_].v - out[0].v) > 1e-6f))) rect = 0;
                if (out[i_].x < x0) x0 = out[i_].x; if (out[i_].x > x1) x1 = out[i_].x;
                if (out[i_].y < y0) y0 = out[i_].y; if (out[i_].y > y1) y1 = out[i_].y;
            }
            for (i_ = 0; i_ < 4 && rect; ++i_)
                if ((fabsf(out[i_].x - x0) > 1e-3f && fabsf(out[i_].x - x1) > 1e-3f) ||
                    (fabsf(out[i_].y - y0) > 1e-3f && fabsf(out[i_].y - y1) > 1e-3f)) rect = 0;
            if (rect && s_qenv && x1 - x0 > 1e-3f && y1 - y0 > 1e-3f &&
                (cm & NV097_SET_COLOR_MASK_RED_WRITE_ENABLE) &&
                (cm & NV097_SET_COLOR_MASK_GREEN_WRITE_ENABLE) &&
                (cm & NV097_SET_COLOR_MASK_BLUE_WRITE_ENABLE) &&
                !g_pg.stencil_enable && !g_pg.depth_mask &&
                (!g_pg.blend_enable || (g_pg.blend_sfactor == 0x0302 && g_pg.blend_dfactor == 0x0303))) {
                /* per axis: covered host interval -> up to 3 runs (partial, full, partial);
                 * rmid: where a partial run samples the texture (centre of the
                 * covered part), or -1 to interpolate across the run. */
                float run_a[2][3], run_b[2][3], run_c[2][3], rmid[2][3];
                int nrun[2], ax;
                for (ax = 0; ax < 2; ++ax) {
                    float lo = ax ? y0 : x0, hi = ax ? y1 : x1;
                    float pp = g_fit_surface_px[ax], org = g_fit_origin[ax];
                    float e0, e1, ka, kb, A, B, fa, fb;
                    int ca, cb, n = 0;
                    if (pp < 1e-3f) pp = 1e-3f;
                    e0 = floorf((lo - org) / pp * 16.0f) / 16.0f;
                    e1 = floorf((hi - org) / pp * 16.0f) / 16.0f;
                    ka = ceilf(e0 - 0.5f); kb = ceilf(e1 - 0.5f);
                    if (kb <= ka) kb = ka + 1.0f;
                    A = org + ka * pp; B = org + kb * pp;        /* covered host interval */
                    if (pp >= 0.999f) {                          /* 0.2.31: stretched axis */
                        int ra = (int)ceilf(A - 0.5f), rb = (int)ceilf(B - 0.5f);
                        if (rb > ra) {
                            run_a[ax][n] = (float)ra; run_b[ax][n] = (float)rb;
                            run_c[ax][n] = 1.0f; rmid[ax][n++] = -1.0f;
                        }
                        nrun[ax] = n;
                        continue;
                    }
                    ca = (int)floorf(A); cb = (int)ceilf(B);     /* host pixels touched: ca..cb-1 */
                    fa = (float)(ca + 1) - A; if (fa > B - A) fa = B - A;
                    fb = B - (float)(cb - 1);
                    if (cb - ca == 1) {
                        run_a[ax][n] = (float)ca; run_b[ax][n] = (float)cb; run_c[ax][n] = B - A;
                        rmid[ax][n++] = (A + B) * 0.5f;
                    } else {
                        run_a[ax][n] = (float)ca; run_b[ax][n] = (float)(ca + 1); run_c[ax][n] = fa;
                        rmid[ax][n++] = fa < 0.999f ? (A + (float)(ca + 1)) * 0.5f : -1.0f;
                        if (cb - ca > 2) {
                            run_a[ax][n] = (float)(ca + 1); run_b[ax][n] = (float)(cb - 1);
                            run_c[ax][n] = 1.0f; rmid[ax][n++] = -1.0f;
                        }
                        run_a[ax][n] = (float)(cb - 1); run_b[ax][n] = (float)cb; run_c[ax][n] = fb;
                        rmid[ax][n++] = fb < 0.999f ? ((float)(cb - 1) + B) * 0.5f : -1.0f;
                    }
                    nrun[ax] = n;
                }
                {
                    OutputVertex q[9 * 6];
                    uint32_t m = 0, base_a = g_pg.blend_enable ? (out[0].color >> 24) : 255u;
                    /* texture mapping along each axis: t(pos) = t0 + (pos - p0) * dt */
                    float u_l = 0, u_r = 0, v_t = 0, v_b = 0;
                    int ix, iy;
                    for (i_ = 0; i_ < 4; ++i_) {
                        if (fabsf(out[i_].x - x0) < 1e-3f) u_l = out[i_].u; else u_r = out[i_].u;
                        if (fabsf(out[i_].y - y0) < 1e-3f) v_t = out[i_].v; else v_b = out[i_].v;
                    }
#define RC_U(px) (u_l + ((px) - x0) * (u_r - u_l) / (x1 - x0))
#define RC_V(py) (v_t + ((py) - y0) * (v_b - v_t) / (y1 - y0))
                    for (iy = 0; iy < nrun[1]; ++iy)
                        for (ix = 0; ix < nrun[0]; ++ix) {
                            float cov = run_c[0][ix] * run_c[1][iy];
                            float xa = run_a[0][ix], xb = run_b[0][ix], ya = run_a[1][iy], yb = run_b[1][iy];
                            float ua = RC_U(rmid[0][ix] >= 0.0f ? rmid[0][ix] : xa);
                            float ub = RC_U(rmid[0][ix] >= 0.0f ? rmid[0][ix] : xb);
                            float va = RC_V(rmid[1][iy] >= 0.0f ? rmid[1][iy] : ya);
                            float vb = RC_V(rmid[1][iy] >= 0.0f ? rmid[1][iy] : yb);
                            uint32_t a8, col;
                            OutputVertex c0 = out[0], c1, c2, c3;
                            if (cov < 1.0f / 64.0f) continue;
                            if (cov > 1.0f) cov = 1.0f;
                            a8 = (uint32_t)((float)base_a * cov + 0.5f);
                            col = (out[0].color & 0x00FFFFFFu) | (a8 << 24);
                            c0.color = col; c1 = c0; c2 = c0; c3 = c0;
                            c0.x = xa; c0.y = ya; c0.u = ua; c0.v = va;
                            c1.x = xb; c1.y = ya; c1.u = ub; c1.v = va;
                            c2.x = xb; c2.y = yb; c2.u = ub; c2.v = vb;
                            c3.x = xa; c3.y = yb; c3.u = ua; c3.v = vb;
                            q[m++] = c0; q[m++] = c1; q[m++] = c2;
                            q[m++] = c0; q[m++] = c2; q[m++] = c3;
                        }
#undef RC_U
#undef RC_V
                    if (!g_pg.blend_enable) {
                        dev->lpVtbl->SetRenderState(dev, D3DRS_ALPHABLENDENABLE, TRUE);
                        dev->lpVtbl->SetRenderState(dev, D3DRS_SRCBLEND, D3DBLEND_SRCALPHA);
                        dev->lpVtbl->SetRenderState(dev, D3DRS_DESTBLEND, D3DBLEND_INVSRCALPHA);
                    }
                    dev->lpVtbl->SetRenderState(dev, D3DRS_ALPHATESTENABLE, FALSE);
                    nv_mtrace_draw("inline-rectcov", q, m);
                    if (m) dev->lpVtbl->DrawPrimitiveUP(dev, D3DPT_TRIANGLELIST, m / 3, q, sizeof(OutputVertex));
                    if (clipped) { extern void d3d8_ResetScissorRect(void); d3d8_ResetScissorRect(); }
                    if (got == 0) dev->lpVtbl->SetVertexShader(dev, prev_vs);
                    g_pg_host.stats.draw_calls++;
                    g_pg_host.stats.vertices_submitted += num_verts;
                    return;
                }
            }
        }
        /* rollback.452 (Matt): the fight life bars' slanted edges. Each bar
         * is an untextured 4-vertex strip with a top-to-bottom gradient whose
         * long top / bottom edges slope a few pixels over the bar's length
         * (2x: 70.1 -> 76.1 over 626 host px), so the rasteriser drew them as
         * long stair steps, worse the higher the internal resolution. On the
         * fight surface (720 wide; the menus are drawn on the 1440-wide
         * supersampled one), during a fight (phase 0..5), an untextured,
         * convex 4-vertex 2D strip / fan with slanted edges gets each slanted
         * edge feathered over one host pixel: the shape shrunk by half a pixel
         * at full alpha, a ring out to half a pixel past the edge fading to 0.
         * Axis-aligned edges stay hard.
         * rollback.454: neither ran in rb453 either: both required nv_fit_to_backbuffer's
         * return, which is only set for the ultrawide / menu-panel HUD canvas, never at 16:9.
         * rollback.453: rb452 never ran -- the bar is drawn with the stencil
         * test on (EQUAL 0, set to 0 by the frame's rectangle sprites drawn
         * with colour writes off), which it excluded. The test only reads
         * here; the feather ring stays inside those rectangles. */
        {   extern FILE *g_doa3_mtrace;   /* rollback.454: why a bar was or was not feathered */
            extern int training_fight_phase(void);
            if (g_doa3_mtrace && out_vert_count == 4 && !g_pg.tex[0].enabled && !g_pg.depth_test)
                fprintf(g_doa3_mtrace, "@EDGEAA check: surface %u wide, phase %d, prim %d, zw %d, st %d, bl %d %X/%X, cm %08X, off %d\n",
                        (unsigned)((g_pg.surface_clip_h >> 16) & 0xFFFF), training_fight_phase(), (int)g_pg.d3d_prim_type,
                        (int)g_pg.depth_mask, (int)g_pg.stencil_enable, (int)g_pg.blend_enable, g_pg.blend_sfactor,
                        g_pg.blend_dfactor, g_pg.color_mask, d3d8_OffscreenTargetActive());
        }
        if (out_vert_count == 4 && !g_pg.tex[0].enabled && !g_pg.depth_test &&
            (g_pg.d3d_prim_type == D3DPT_TRIANGLESTRIP || g_pg.d3d_prim_type == D3DPT_TRIANGLEFAN) &&
            ((g_pg.surface_clip_h >> 16) & 0xFFFF) <= 720u && !d3d8_OffscreenTargetActive() &&
            !g_pg.depth_mask &&   /* rollback.453: the bar is drawn through a stencil (the frame's rectangles) */
            (g_pg.color_mask & NV097_SET_COLOR_MASK_RED_WRITE_ENABLE) &&
            (g_pg.color_mask & NV097_SET_COLOR_MASK_GREEN_WRITE_ENABLE) &&
            (g_pg.color_mask & NV097_SET_COLOR_MASK_BLUE_WRITE_ENABLE) &&
            (!g_pg.blend_enable || (g_pg.blend_sfactor == 0x0302 && g_pg.blend_dfactor == 0x0303))) {
            extern int training_fight_phase(void);
            const int s_aenv = 1;   /* rollback.483: DOA3_HUD_EDGE_AA=0 is gone */
            int ph = training_fight_phase();
            {   extern FILE *g_doa3_mtrace;   /* rollback.453 */
                if (g_doa3_mtrace && !(ph >= 0 && ph <= 5)) fprintf(g_doa3_mtrace, "@EDGEAA skipped: phase %d\n", ph);
            }
            if (s_aenv && ph >= 0 && ph <= 5) {
                /* corners in polygon order (a strip's are 0 1 3 2) */
                static const int k_strip[4] = { 0, 1, 3, 2 }, k_fan[4] = { 0, 1, 2, 3 };
                const int *ord = g_pg.d3d_prim_type == D3DPT_TRIANGLESTRIP ? k_strip : k_fan;
                float px[4], py[4], nx[4], ny[4], dd[4], ext[4], cx = 0.0f, cy = 0.0f, crs0 = 0.0f;
                int i_, ok = 1, slanted = 0;
                for (i_ = 0; i_ < 4; ++i_) {
                    px[i_] = out[ord[i_]].x; py[i_] = out[ord[i_]].y;
                    cx += px[i_] * 0.25f; cy += py[i_] * 0.25f;
                }
                for (i_ = 0; i_ < 4 && ok; ++i_) {   /* edge i: corner i -> i+1 */
                    int j_ = (i_ + 1) & 3, k_ = (i_ + 2) & 3;
                    float ex = px[j_] - px[i_], ey = py[j_] - py[i_], len = sqrtf(ex * ex + ey * ey);
                    float crs = ex * (py[k_] - py[j_]) - ey * (px[k_] - px[j_]);
                    if (len < 1.0f || fabsf(crs) < 1e-3f) { ok = 0; break; }
                    if (i_ == 0) crs0 = crs; else if ((crs > 0.0f) != (crs0 > 0.0f)) { ok = 0; break; }   /* convex */
                    nx[i_] = ey / len; ny[i_] = -ex / len;
                    if (nx[i_] * (cx - px[i_]) + ny[i_] * (cy - py[i_]) > 0.0f) { nx[i_] = -nx[i_]; ny[i_] = -ny[i_]; }   /* outward */
                    dd[i_] = (fabsf(ex) >= 0.5f && fabsf(ey) >= 0.5f) ? 0.5f : 0.0f;
                    /* rollback.455: the long top / bottom edges reach one
                     * surface row further, under the frame drawn over them, so
                     * the frame's own edge is the one seen (rb454 trace 06825:
                     * a dark row of backdrop between the frame's shadow and
                     * the bar where the frame's art steps). */
                    ext[i_] = (dd[i_] > 0.0f && fabsf(ey) < 0.25f * fabsf(ex)) ? g_fit_surface_px[1] : 0.0f;
                    if (dd[i_] > 0.0f) slanted = 1;
                }
                if (ok && slanted) {
                    OutputVertex in_[4], ou_[4], q[30];
                    uint32_t m = 0;
                    for (i_ = 0; i_ < 4; ++i_) {
                        /* corner i between edges p = i-1 and i: the offset x with
                         * x.n_p = s * d_p and x.n_i = s * d_i (s = -1 in, +1 out) */
                        int p_ = (i_ + 3) & 3, s;
                        float det = nx[p_] * ny[i_] - ny[p_] * nx[i_];
                        for (s = -1; s <= 1; s += 2) {
                            float a1 = ext[p_] + (float)s * dd[p_], a2 = ext[i_] + (float)s * dd[i_], ox, oy;
                            float lim = 3.0f + 2.0f * g_fit_surface_px[1];
                            OutputVertex v = out[ord[i_]];
                            if (fabsf(det) > 0.05f) {
                                ox = (a1 * ny[i_] - a2 * ny[p_]) / det;
                                oy = (nx[p_] * a2 - nx[i_] * a1) / det;
                            } else {
                                ox = nx[i_] * a2; oy = ny[i_] * a2;
                            }
                            if (ox > lim) ox = lim; if (ox < -lim) ox = -lim;
                            if (oy > lim) oy = lim; if (oy < -lim) oy = -lim;
                            v.x += ox; v.y += oy;
                            if (s < 0) {
                                if (!g_pg.blend_enable) v.color |= 0xFF000000u;
                                in_[i_] = v;
                            } else {
                                v.color &= 0x00FFFFFFu;
                                ou_[i_] = v;
                            }
                        }
                    }
                    /* the inside, split on the guest's own diagonal (its colours
                     * interpolate as they did): strip 0-1-2 / 1-2-3 is corners
                     * 0 1 3 | 1 3 2 in polygon order; a fan 0 1 2 | 0 2 3 */
                    if (ord == k_strip) {
                        q[m++] = in_[0]; q[m++] = in_[1]; q[m++] = in_[3];
                        q[m++] = in_[1]; q[m++] = in_[2]; q[m++] = in_[3];
                    } else {
                        q[m++] = in_[0]; q[m++] = in_[1]; q[m++] = in_[2];
                        q[m++] = in_[0]; q[m++] = in_[2]; q[m++] = in_[3];
                    }
                    for (i_ = 0; i_ < 4; ++i_) {
                        int j_ = (i_ + 1) & 3;
                        if (dd[i_] <= 0.0f) continue;
                        q[m++] = in_[i_]; q[m++] = in_[j_]; q[m++] = ou_[j_];
                        q[m++] = in_[i_]; q[m++] = ou_[j_]; q[m++] = ou_[i_];
                    }
                    if (!g_pg.blend_enable) {
                        dev->lpVtbl->SetRenderState(dev, D3DRS_ALPHABLENDENABLE, TRUE);
                        dev->lpVtbl->SetRenderState(dev, D3DRS_SRCBLEND, D3DBLEND_SRCALPHA);
                        dev->lpVtbl->SetRenderState(dev, D3DRS_DESTBLEND, D3DBLEND_INVSRCALPHA);
                    }
                    dev->lpVtbl->SetRenderState(dev, D3DRS_ALPHATESTENABLE, FALSE);
                    nv_mtrace_draw("inline-edgeaa", q, m);
                    dev->lpVtbl->DrawPrimitiveUP(dev, D3DPT_TRIANGLELIST, m / 3, q, sizeof(OutputVertex));
                    if (clipped) { extern void d3d8_ResetScissorRect(void); d3d8_ResetScissorRect(); }
                    if (got == 0) dev->lpVtbl->SetVertexShader(dev, prev_vs);
                    g_pg_host.stats.draw_calls++;
                    g_pg_host.stats.vertices_submitted += num_verts;
                    return;
                }
            }
        }
        nv_mtrace_draw("inline", out, out_vert_count);
        {   extern FILE *g_doa3_mtrace;
            if (g_doa3_mtrace) {
                uint32_t k;
                fprintf(g_doa3_mtrace, "@   raw stride%u pos%d col%d uv%d:", stride, lay_pos, lay_col, lay_uv);
                for (k = 0; k < stride * 2 && k < g_pg.inline_count; k++) fprintf(g_doa3_mtrace, " %08X", src[k]);
                fprintf(g_doa3_mtrace, "\n");
            }
        }
        dev->lpVtbl->DrawPrimitiveUP(dev, timer_edge ? D3DPT_TRIANGLELIST : (D3DPRIMITIVETYPE)g_pg.d3d_prim_type,
                                      prim_count, out, sizeof(OutputVertex));
        if (clipped) { extern void d3d8_ResetScissorRect(void); d3d8_ResetScissorRect(); }

        if (got == 0)
            dev->lpVtbl->SetVertexShader(dev, prev_vs);
    }

    g_pg_host.stats.draw_calls++;
    g_pg_host.stats.vertices_submitted += num_verts;

    {   /* DOA3 DIAG: what the post-movie screen actually submits --
         * which texture, where on screen, and with what colour. */
        extern volatile int g_doa3_post_movie;
        static int s_n = 0;
        if (g_doa3_post_movie && s_n < 24) {
            float mnx = 1e9f, mxx = -1e9f, mny = 1e9f, mxy = -1e9f;
            uint32_t i;
            s_n++;
            for (i = 0; i < out_vert_count; i++) {
                if (out[i].x < mnx) mnx = out[i].x;
                if (out[i].x > mxx) mxx = out[i].x;
                if (out[i].y < mny) mny = out[i].y;
                if (out[i].y > mxy) mxy = out[i].y;
            }
            {   /* Is the source surface the fade samples actually non-black? */
                extern ptrdiff_t g_xbox_mem_offset;
                const uint32_t *src32 =
                    (const uint32_t *)((uintptr_t)g_pg.tex[0].offset + g_xbox_mem_offset);
                unsigned nz = 0, k;
                for (k = 0; k < 4096; k++)
                    if (src32[k * 64] & 0x00FFFFFFu) nz++;
            }
        }
    }
    /* The draw-numbered boot captures (frame_at5/15/30/400/1200/2400.bmp)
     * and the post-movie frame_postN.bmp shots are gone (0.0.136): ~11-22 MB
     * each at 32:9, written mid-frame, and nothing needs them any more. */
    if (g_pg_host.stats.draw_calls <= 5 || (g_pg_host.stats.draw_calls % 1000) == 0) {
    }
}

/* Presented-frame counter (the 3.1 flip path counts it) and the frames on
 * which draws 30 / 400 were captured, for frame-numbered captures. */
unsigned g_doa3_frames_presented, g_doa3_frame_at_draw30, g_doa3_frame_at_draw400;
unsigned pgraph_draw_count(void) { return g_pg_host.stats.draw_calls; }

/* ══════════════════════════════════════════════════════════════════════
 * Method Handler
 * ══════════════════════════════════════════════════════════════════════ */

/* DOA3 DIAG: which program slots the game loads and runs after the movie. */
#define DIAG_VP_PTR(what, val) do { \
    extern volatile int g_doa3_post_movie; \
    static int s_dn = 0; \
    if (g_doa3_post_movie && s_dn < 40) { s_dn++; \
         \
         } \
} while (0)

/* Per-method dispatch table.
 *
 * Every method used to run ~40 independent range tests before reaching the
 * switch -- the record-only state handlers (transform-constant mirror,
 * combiner markers, point parameters, lighting registers, matrices, the
 * vertex-array format/offset runs) plus a 15-term "silently ignored" list in
 * the switch's default. With ~190k methods a frame in the heavy scenes that
 * chain was a third of the translator's time. Each test depends only on the
 * method number (the 0x0100 markers look at the parameter only once the
 * method matches), so the outcome of every test is precomputed here once,
 * into one flag word and one constant-slot index per method. The handler
 * bodies below are the original ones, run under their precomputed flag in
 * the original order; the switch and its cases are unchanged. */
enum {
    MF_CONST       = 1u << 0,    /* transform-constant mirror, slot in cslot */
    MF_COMBCTL     = 1u << 1,    /* 0x1E60 */
    MF_MARKER      = 1u << 2,    /* 0x0100: wrapper-carried markers in the top byte */
    MF_PT_EN       = 1u << 3,    /* 0x0318 */
    MF_PT_SMOOTH   = 1u << 4,    /* 0x031C */
    MF_PT_SIZE     = 1u << 5,    /* 0x043C */
    MF_PT_PARAM    = 1u << 6,    /* 0x0A30..0x0A4C */
    MF_COMB_FACTOR = 1u << 7,    /* 0x0A60..0x0A7C, returns */
    MF_XMODE       = 1u << 8,    /* 0x1E94 diag */
    MF_VP_PROG     = 1u << 9,    /* 0x0B00..0x0B7C, returns */
    MF_VP_CONST    = 1u << 10,   /* 0x0B80..0x0BFC, returns */
    MF_ATTR_FMT    = 1u << 11,   /* 0x1760..0x179C, returns */
    MF_ATTR_OFF    = 1u << 12,   /* 0x1720..0x175C, returns */
    MF_MV          = 1u << 13,   /* 0x0480..0x04BC, returns */
    MF_LIGHT_EN    = 1u << 14,   /* 0x0314 */
    MF_LIGHT_REG   = 1u << 15,   /* 0x1000..0x11FC */
    MF_LIGHT_MASK  = 1u << 16,   /* 0x03BC */
    MF_LIGHT_CTL   = 1u << 17,   /* 0x0294 */
    MF_COLOR_MAT   = 1u << 18,   /* 0x0298 */
    MF_SPEC_EN     = 1u << 19,   /* 0x03B8 */
    MF_NORM_EN     = 1u << 20,   /* 0x03A4 */
    MF_SCENE_AMB   = 1u << 21,   /* 0x0A10..0x0A18 */
    MF_EMISSION    = 1u << 22,   /* 0x03A8..0x03B0 */
    MF_MAT_ALPHA   = 1u << 23,   /* 0x03B4 */
    MF_SPEC_PARAM  = 1u << 24,   /* 0x09E0..0x09F4 */
    MF_COMPOSITE   = 1u << 25,   /* 0x0680..0x06BC, returns */
    MF_SILENT      = 1u << 26,   /* the switch default's "ignored but acknowledged" list */
    MF_PRE  = MF_CONST | MF_COMBCTL | MF_MARKER | MF_PT_EN | MF_PT_SMOOTH | MF_PT_SIZE |
              MF_PT_PARAM | MF_COMB_FACTOR,
    MF_POST = MF_XMODE | MF_VP_PROG | MF_VP_CONST | MF_ATTR_FMT | MF_ATTR_OFF | MF_MV |
              MF_LIGHT_EN | MF_LIGHT_REG | MF_LIGHT_MASK | MF_LIGHT_CTL | MF_COLOR_MAT |
              MF_SPEC_EN | MF_NORM_EN | MF_SCENE_AMB | MF_EMISSION | MF_MAT_ALPHA |
              MF_SPEC_PARAM | MF_COMPOSITE
};
typedef struct {
    uint32_t mask; int8_t cslot;
    /* Fast path (pgraph_d3d11_method_run): methods whose whole effect is one
     * float store (plus the transform-constant mirror) or an inline-data
     * append. fast: 0 none, 1 float store, 2 inline array, 3 nothing but the
     * shadow register (learned when the method first reaches the default). */
    uint8_t  fast, fret, fseen;
    float   *fdst, *cdst;
} NvMethodEntry;
static NvMethodEntry s_mtab[0x800];
static int s_mtab_ready;

/* The switch default's "known range we can safely ignore" test, as written. */
static int nv_method_silent(uint32_t method)
{
    return (method >= 0x0B80 && method < 0x0C00) ||  /* Transform program */
           (method >= 0x0E00 && method < 0x1000) ||  /* Transform constants */
           (method >= 0x1680 && method < 0x1780) ||  /* Vertex array format/offset */
           (method >= 0x1B00 && method < 0x1C00) ||  /* Texture registers */
           (method >= 0x1D60 && method < 0x1EA0) ||  /* Combiners */
           method == 0x0100 ||                        /* NOP */
           method == 0x0180 ||                        /* SET_OBJECT */
           method == 0x0394 ||                        /* TRANSFORM_EXECUTION_MODE */
           method == 0x0398 ||                        /* TRANSFORM_PROGRAM_CXT_WRITE_EN */
           method == 0x039C ||                        /* TRANSFORM_PROGRAM_LOAD */
           method == 0x01E0 ||                        /* SHADER_STAGE_PROGRAM */
           method == 0x0108 || method == 0x010C ||    /* FLIP_READ/WRITE */
           method == 0x0110 || method == 0x0114 ||    /* FLIP_MODULO/INCREMENT */
           method == 0x0118;                          /* FLIP_STALL */
}

static void nv_mtab_init(void)
{
    uint32_t method;
    for (method = 0; method < 0x2000; method += 4) {
        NvMethodEntry *e = &s_mtab[method >> 2];
        uint32_t f = 0;
        int slot = -1;
        /* Fixed-function context -> transform constants c[0..95].
         *
         * On the NV2A the first 96 transform constants ARE the fixed-function
         * context: SET_COMPOSITE_MATRIX lands in c[0..3], SET_PROJECTION_MATRIX in
         * c[4..7], the model-view / inverse model-view matrices in c[8..39], the
         * texgen planes and texture matrices in c[64..95], the eye position in c[56], the fog
         * parameters in c[57], SET_VIEWPORT_SCALE in c[58] and SET_VIEWPORT_OFFSET
         * in c[59] (xemu's NV_IGRAPH_XF_XFCTX_* slots). The XDK's vertex-shader
         * epilogue reads the viewport back as c[-38]/c[-37] = c[58]/c[59]; no code
         * ever loads them through SET_TRANSFORM_CONSTANT, so a program that runs
         * without this mirror scales every position by zero (the pond's water). */
        if      (method >= 0x0680 && method <= 0x06BC) slot = 0x00 + (method - 0x0680) / 16;
        else if (method >= 0x0440 && method <= 0x047C) slot = 0x04 + (method - 0x0440) / 16;
        else if (method >= 0x0480 && method <= 0x057C) slot = 0x08 + ((method - 0x0480) / 64) * 8 + ((method - 0x0480) % 64) / 16;
        else if (method >= 0x0580 && method <= 0x067C) slot = 0x0C + ((method - 0x0580) / 64) * 8 + ((method - 0x0580) % 64) / 16;
        else if (method >= 0x06C0 && method <= 0x07BC) slot = 0x44 + ((method - 0x06C0) / 64) * 8 + ((method - 0x06C0) % 64) / 16;
        else if (method >= 0x0840 && method <= 0x093C) slot = 0x40 + ((method - 0x0840) / 64) * 8 + ((method - 0x0840) % 64) / 16;
        else if (method >= 0x0A50 && method <= 0x0A5C) slot = 0x38;
        else if (method >= 0x09C0 && method <= 0x09C8) slot = 0x39;
        else if (method >= 0x0AF0 && method <= 0x0AFC) slot = 0x3A;
        else if (method >= 0x0A20 && method <= 0x0A2C) slot = 0x3B;
        if (slot >= 0 && slot < NV2A_VP_NUM_CONST) f |= MF_CONST; else slot = -1;
        if (method == 0x1E60) f |= MF_COMBCTL;
        if (method == 0x0100) f |= MF_MARKER;
        if (method == 0x0318) f |= MF_PT_EN;
        if (method == 0x031C) f |= MF_PT_SMOOTH;
        if (method == 0x043C) f |= MF_PT_SIZE;
        if (method >= 0x0A30 && method <= 0x0A4C) f |= MF_PT_PARAM;
        if (method >= 0x0A60 && method <= 0x0A7C) f |= MF_COMB_FACTOR;
        if (method == 0x1E94) f |= MF_XMODE;
        if (method >= 0x0B00 && method <= 0x0B7C) f |= MF_VP_PROG;
        if (method >= 0x0B80 && method <= 0x0BFC) f |= MF_VP_CONST;
        if (method >= 0x1760 && method <= 0x179C) f |= MF_ATTR_FMT;
        if (method >= 0x1720 && method <= 0x175C) f |= MF_ATTR_OFF;
        if (method >= 0x0480 && method <= 0x04BC) f |= MF_MV;
        if (method == 0x0314) f |= MF_LIGHT_EN;
        if (method >= 0x1000 && method <= 0x11FC) f |= MF_LIGHT_REG;
        if (method == 0x03BC) f |= MF_LIGHT_MASK;
        if (method == 0x0294) f |= MF_LIGHT_CTL;
        if (method == 0x0298) f |= MF_COLOR_MAT;
        if (method == 0x03B8) f |= MF_SPEC_EN;
        if (method == 0x03A4) f |= MF_NORM_EN;
        if (method >= 0x0A10 && method <= 0x0A18) f |= MF_SCENE_AMB;
        if (method >= 0x03A8 && method <= 0x03B0) f |= MF_EMISSION;
        if (method == 0x03B4) f |= MF_MAT_ALPHA;
        if (method >= 0x09E0 && method <= 0x09F4) f |= MF_SPEC_PARAM;
        if (method >= 0x0680 && method <= 0x06BC) f |= MF_COMPOSITE;
        if (nv_method_silent(method)) f |= MF_SILENT;
        e->mask = f;
        e->cslot = (int8_t)slot;

        /* The same effects as the general path below, for the methods the
         * game streams by the tens of thousands a frame. */
        e->fast = 0; e->fdst = e->cdst = NULL; e->fret = 1; e->fseen = 0;
        {   uint32_t g = f & ~(uint32_t)MF_SILENT;
            if (g == MF_LIGHT_REG) {
                int li = (method - 0x1000) / 0x80, o = (method - 0x1000) % 0x80;
                float *d = NULL;
                if      (o < 0x0C) d = &g_pg.light[li].amb[o / 4];
                else if (o < 0x18) d = &g_pg.light[li].dif[(o - 0x0C) / 4];
                else if (o < 0x24) d = &g_pg.light[li].spec[(o - 0x18) / 4];
                else if (o < 0x28) d = &g_pg.light[li].range;
                else if (o < 0x34) d = &g_pg.light[li].half[(o - 0x28) / 4];
                else if (o < 0x40) d = &g_pg.light[li].dir[(o - 0x34) / 4];
                else if (o < 0x4C) d = &g_pg.light[li].spot_fall[(o - 0x40) / 4];
                else if (o < 0x5C) d = &g_pg.light[li].spot_dir[(o - 0x4C) / 4];
                else if (o < 0x68) d = &g_pg.light[li].pos[(o - 0x5C) / 4];
                else if (o < 0x74) d = &g_pg.light[li].att[(o - 0x68) / 4];
                if (d) {
                    e->fast = 1; e->fdst = d;
                    e->fret = (f & MF_SILENT) ? 1 : 0;   /* then the switch default */
                }
            } else if (g == MF_MV || g == (MF_MV | MF_CONST)) {
                extern float g_mv[16];
                e->fast = 1; e->fdst = &g_mv[(method - 0x0480) / 4];
            } else if (g == MF_COMPOSITE || g == (MF_COMPOSITE | MF_CONST)) {
                e->fast = 1; e->fdst = &g_pg.composite[(method - 0x0680) / 4]; e->fseen = 1;
            } else if (g == 0 && method == NV097_INLINE_ARRAY) {
                e->fast = 2;
            }
            if (e->fast == 1 && (f & MF_CONST))
                e->cdst = &g_pg.vp.consts[slot][(method / 4) & 3];
        }
    }
    s_mtab_ready = 1;
}

/* DOA3 DIAG: per-frame method trace (see doa3_mtrace_frame in
 * recomp_manual.c): every method of the traced frames, inline vertex data
 * runs collapsed to a count. */
FILE *g_doa3_mtrace;
static uint32_t s_mt_last = 0xFFFFFFFFu, s_mt_run;
void pgraph_mtrace_flush_run(void)
{
    if (g_doa3_mtrace && s_mt_run) {
        fprintf(g_doa3_mtrace, "%04X x%u (data)\n", s_mt_last, s_mt_run);
        s_mt_run = 0;
    }
    s_mt_last = 0xFFFFFFFFu;
}
/* 0.1.9 diagnostic: Matt's Nine Lives traces (0.1.8) carry SET_DEPTH_FUNC
 * = 0x0CBCDBEB, not a GL compare (0x200..0x207); boot traces of the same run
 * show 0x203. Keep the last 48 methods; when an out-of-range depth func
 * arrives, log them with the frame and the thread (first 6 times). A word
 * of vertex or other data read as a method points at the push-buffer walk
 * losing its place, a sane-looking run at the guest sending it. */
static uint32_t s_mhist[48][2];
static unsigned s_mhist_pos;
static void nv_bad_depth_func(uint32_t param)
{
    static int n;
    extern unsigned g_doa3_frames_presented;
    unsigned i;
    if (n >= 6) return;
    n++;
    fprintf(stderr, "[BADZFUNC] SET_DEPTH_FUNC %08X at frame %u on thread %lu (%s); last methods, oldest first:\n",
            param, g_doa3_frames_presented, GetCurrentThreadId(),
            g_doa3_mtrace ? "tracing" : "not tracing");
    for (i = 0; i < 48; i++) {
        unsigned k = (s_mhist_pos + i) % 48;
        if (s_mhist[k][0] || s_mhist[k][1])
            fprintf(stderr, "  %04X %08X\n", s_mhist[k][0], s_mhist[k][1]);
    }
    fflush(stderr);
}

static int force_scalar_data;
int pgraph_d3d11_force_scalar_data(int force)
{
    int previous=force_scalar_data;
    force_scalar_data=force!=0;
    return previous;
}
uint64_t pgraph_d3d11_bulk_words(void) { return g_pg_host.bulk_words; }

int pgraph_d3d11_data_packet(int subchannel, uint32_t method,
                           const uint32_t *words, uint32_t count)
{
    (void)subchannel; /* Same 3D-class routing as the scalar handler. */
    if(force_scalar_data || g_doa3_mtrace || !g_pg_host.initialized ||
       !words || !count || count>0x7FF ||
       (method!=0x1818 && method!=0x1800 && method!=0x1808))return 0;
    /* These three methods have no MF_PRE/MF_POST behavior and never submit
     * a draw. Intermediate register-shadow writes are unobservable until the
     * next method. Preserve final shadow, stats and even discarded payloads. */
    g_nvreg[method>>2]=words[count-1];
    g_pg_host.stats.methods_handled+=count;
    g_pg_host.bulk_words+=count;
    if(!g_pg.in_draw)return 1;
    if(method==0x1818) {
        uint32_t capacity=MAX_INLINE_VERTS*INLINE_VERT_DWORDS;
        uint32_t room=g_pg.inline_count<capacity ? capacity-g_pg.inline_count:0;
        uint32_t n=count<room ? count:room;
        if(n && !skip_replay_preparation)memcpy(g_pg.inline_data+g_pg.inline_count,words,n*sizeof(*words));
        g_pg.inline_count+=n;
    } else {
        uint32_t total=method==0x1800 ? count*2:count;
        uint32_t room=g_pg.idx_count<MAX_IDX ? MAX_IDX-g_pg.idx_count:0;
        uint32_t n=total<room ? total:room;
        if(!skip_replay_preparation) {
            uint32_t *out=g_pg.idx+g_pg.idx_count;
            if(method==0x1808) {
                if(n)memcpy(out,words,n*sizeof(*words));
            } else {
                for(uint32_t i=0;i<n;i++)out[i]=(words[i/2]>>((i&1)*16))&0xFFFFu;
            }
        }
        g_pg.idx_count+=n;
        g_pg.idx_dropped+=total-n;
    }
    return 1;
}

static void nv_bad_state(uint32_t method, uint32_t param)
{
    static unsigned n;
    extern unsigned g_doa3_frames_presented;
    if (n >= 8) return;
    n++;
    fprintf(stderr, "[BADSTATE] method %04X value %08X ignored at frame %u\n", method, param, g_doa3_frames_presented);
}

/* Testing (marker 0xBD, sent only with DOA3_YOZTEST_STATES, d2s.c): every
 * register as a stage's draw begins, kept per stage while it stays on
 * screen; when the stage comes back after another one, the registers that
 * differ are logged: state the other stage left behind. Registers that
 * change from frame to frame by themselves are left out, with the matrices,
 * constants, textures and vertex arrays (set for every draw). */
typedef struct { int seen; unsigned frames; uint32_t r[0x800], x[8]; uint8_t vary[0x800]; } NvStateSeen;
static void nv_state_check(uint32_t id)
{
    static NvStateSeen *s_seen[256];
    static int s_last = -1, s_prev = -1;
    static unsigned s_here;
    NvStateSeen *p;
    uint32_t x[8], i, n = 0;
    id &= 0xFFu;
    if (!(p = s_seen[id]) && !(p = s_seen[id] = (NvStateSeen *)calloc(1, sizeof *p))) return;
    if ((int)id != s_last) { s_prev = s_last; s_last = (int)id; s_here = 0; }
    s_here++;
    x[0] = (uint32_t)g_pg.t0_screen; x[1] = (uint32_t)g_pg.pos_w_clip; x[2] = (uint32_t)g_pg.bump_draw; x[3] = g_pg.gtss;
    x[4] = g_pg.tss3_color; x[5] = g_pg.tss3_alpha; x[6] = g_pg.tss1_color; x[7] = g_pg.tss1_alpha;
    if (s_here < 12) return;   /* the switch itself settles */
    if (s_here == 12 && p->seen) {
        for (i = 0; i < 0x800u; i++) {
            uint32_t m = i << 2;
            if (p->vary[i] || p->r[i] == g_nvreg[i] || m == 0x100 || (m >= 0x480 && m < 0x880) || (m >= 0xB80 && m < 0xC00)
                || (m >= 0x1500 && m < 0x1A00) || (m >= 0x1B00 && m < 0x1C00)) continue;
            fprintf(stderr, "[STATES] stage 0x%02X back after 0x%02X: register %04X %08X, was %08X\n", id, (unsigned)s_prev & 0xFFu, m, g_nvreg[i], p->r[i]);
            n++;
        }
        for (i = 0; i < 8; i++)
            if (x[i] != p->x[i]) { fprintf(stderr, "[STATES] stage 0x%02X back after 0x%02X: marker %u %08X, was %08X\n", id, (unsigned)s_prev & 0xFFu, i, x[i], p->x[i]); n++; }
        fprintf(stderr, "[STATES] stage 0x%02X back after 0x%02X: %u registers differ\n", id, (unsigned)s_prev & 0xFFu, n);
        fflush(stderr);
    }
    if (p->seen && s_here > 12) for (i = 0; i < 0x800u; i++) if (p->r[i] != g_nvreg[i]) p->vary[i] = 1;
    memcpy(p->r, g_nvreg, sizeof p->r); memcpy(p->x, x, sizeof p->x);
    p->seen = 1;
}
int pgraph_d3d11_method(int subchannel, uint32_t method, uint32_t param)
{
    const NvMethodEntry *me;
    uint32_t f;
    (void)subchannel;
    s_mhist[s_mhist_pos][0] = method; s_mhist[s_mhist_pos][1] = param;
    s_mhist_pos = (s_mhist_pos + 1) % 48;
    if (method == 0x0354 && (param < 0x200 || param > 0x207)) nv_bad_depth_func(param);
    if (g_doa3_mtrace) {
        int data = (method == 0x1818 || (method >= 0x1800 && method < 0x1810));
        if (data) {
            if (method != s_mt_last) { pgraph_mtrace_flush_run(); s_mt_last = method; }
            s_mt_run++;
        } else {
            pgraph_mtrace_flush_run();
            fprintf(g_doa3_mtrace, "%04X %08X\n", method, param);
        }
    }
    if (!s_mtab_ready) nv_mtab_init();

    if (method >= 0x2000 || (method & 3)) {
        /* Outside the table (the push-buffer walker masks methods to 0x1FFC,
         * so this never happens): no handler matched such a method before
         * either, so it went straight to the switch default. */
        if (!g_pg_host.initialized) return 0;
        g_pg_host.stats.methods_handled++;
        if (nv_method_silent(method)) return 1;
        g_pg_host.stats.methods_ignored++;
        return 0;
    }
    g_nvreg[method >> 2] = param;     /* raw shadow of every 3D-class register */
    me = &s_mtab[method >> 2];
    f = me->mask;

    if (f & MF_PRE) {
        if (f & MF_CONST)
            g_pg.vp.consts[me->cslot][(method / 4) & 3] = u2f(param);
        if (f & MF_COMBCTL) g_pg.comb_control = param;
        if (f & MF_MARKER) {
            switch (param >> 24) {
            case 0xA3u: g_pg.gtss = param; g_pg.gtss_valid = 1; return 1;
            case 0xA4u: g_pg.tss3_color = param; g_pg.tss3_valid = 1; return 1;
            case 0xA5u: g_pg.tss3_alpha = param; return 1;
            case 0xA6u: g_pg.tss1_color = param; g_pg.tss1_valid = 1; return 1;
            case 0xA7u: g_pg.tss1_alpha = param; return 1;
            case 0xABu: g_pg.tss0_alpha = param; g_pg.tss0_alpha_valid = 1; return 1;
            case 0xA9u: g_pg.tfactor_lo = param & 0xFFFFFF; return 1;
            /* Inline vertex layout / counts for the next DrawVerticesUP, carried in
             * the stream by the recompiled wrapper (see recomp_manual.c): the
             * globals the direct calls set are only right for the last such draw
             * before a kick. Offsets are 6-bit two's complement (0x3F = none). */
            case 0xACu: {
                int uv = (int)((param >> 6) & 0x3Fu), col = (int)(param & 0x3Fu);
                pgraph_d3d11_set_vertex_layout((param >> 16) & 0x1Fu, (int)((param >> 12) & 0x7u),
                                               uv == 0x3F ? -1 : uv, col == 0x3F ? -1 : col);
                return 1;
            }
            case 0xADu: pgraph_d3d11_set_inline_hint((param >> 8) & 0xFFFFu, param & 0xFFu); return 1;
            case 0xAAu: g_pg.tfactor_hi = param & 0xFF; return 1;
            case 0xAFu: g_pg.t0_screen = (int)(param & 1u); g_pg.pos_w_clip = (param & 3u) != 0; return 1;   /* see nv2a_pgraph_state.h */
            case 0xBDu: nv_state_check(param); return 1;   /* testing */
            case 0xB6u: g_pg.bump_draw = (int)(param & 1u); return 1;   /* see nv2a_pgraph_state.h */
            case 0xB7u: {
                extern void d3d8_SetFighterMaskValue(float v);
                g_pg.fighter_draw = (int)(param & 1u);
                d3d8_SetFighterMaskValue(g_pg.fighter_draw ? 1.0f : 0.0f);
                return 1;
            }
            /* DOA2U's stage glow, which the Yozakura port asks for once the
             * scene is down (yozakura.c): its bright-pass threshold and
             * TFACTOR, 8 bits each as on the NV2A. A hidden replay frame
             * skips it with its draws. */
            case 0xAEu:
                if (g_pg_host.initialized && !skip_replay_preparation) {
                    nv_sync_render_target();
                    /* bits 16-23: the target's divisor (0: 3, Yozakura's) */
                    d3d8_post_glow_div((float)(param & 0xFFu) * (1.0f / 255.0f),
                                       (float)((param >> 8) & 0xFFu) * (2.0f / 255.0f),
                                       ((param >> 16) & 0xFFu) ? (param >> 16) & 0xFFu : 3u);
                }
                return 1;
            /* DOA2U's visibility tests (its lens flare, d2s_fx_lensflare.c):
             * an occlusion query around the draws between them, the test's
             * id in bits 0-7 (d3d8_post_glow.c). A hidden replay frame skips
             * them with its draws. */
            case 0xB0u:
                if (g_pg_host.initialized && !skip_replay_preparation) d3d8_occlusion_begin(param & 0xFFu);
                return 1;
            case 0xB1u:
                if (g_pg_host.initialized && !skip_replay_preparation) d3d8_occlusion_end(param & 0xFFu);
                return 1;
            /* DOA2U's shimmer (d2s_fx_shimmer.c, d3d8_post_glow.c): 0xB2 the
             * frame through the noise into the shimmer's target (id in bits
             * 0-3), 0xB3 the target over the frame (alpha in bits 8-15). */
            case 0xB2u:
                if (g_pg_host.initialized && !skip_replay_preparation) {
                    nv_sync_render_target();
                    d3d8_shimmer_capture(param & 0xFu);
                }
                return 1;
            case 0xB3u:
                if (g_pg_host.initialized && !skip_replay_preparation) {
                    nv_sync_render_target();
                    /* rollback.491: stage 1's texture, the guest's mask (0x27C400) */
                    extern void *d3d8_TextureSRV(IDirect3DTexture8 *iface);
                    IDirect3DDevice8 *mdev = xbox_GetD3DDevice();
                    IDirect3DTexture8 *mt = (mdev && g_pg.tex[1].offset) ? nv_stage_texture(mdev, 1) : NULL;
                    d3d8_shimmer_overlay(param & 0xFu, (float)((param >> 8) & 0xFFu) * (1.0f / 255.0f),
                                         (struct ID3D11ShaderResourceView *)d3d8_TextureSRV(mt));
                }
                return 1;
            /* DOA2U's glow limited to a screen rect (0x275E70 / 0x275D20,
             * d2s_fx_glow_rect): 0xB4 the rect's left / top, 0xB5 its right /
             * bottom, 12-bit signed pixels of the 640 x 480 screen each (bits
             * 0-11 x, 12-23 y), for the next 0xAE. */
            case 0xB4u: case 0xB5u:
                if (g_pg_host.initialized && !skip_replay_preparation) {
                    int x = (int)(param & 0xFFFu), y = (int)((param >> 12) & 0xFFFu);
                    if (x & 0x800) x -= 0x1000;
                    if (y & 0x800) y -= 0x1000;
                    d3d8_post_glow_rect(((param >> 24) & 0xFFu) == 0xB5u, x, y);
                }
                return 1;
            default: break;
            }
        }
        if (f & MF_PT_EN)     g_pg.point_params_en = param;
        if (f & MF_PT_SMOOTH) g_pg.point_smooth = param;
        if (f & MF_PT_SIZE)   g_pg.point_size = param;
        if (f & MF_PT_PARAM)  g_pg.point_params[(method - 0x0A30) >> 2] = u2f(param);
        /* Combiner factors: recorded, not executed. */
        if (f & MF_COMB_FACTOR) {
            g_pg.comb_factor0[(method - 0x0A60) >> 2] = param;
            return 1;
        }
    }
    if (!g_pg_host.initialized)
        return 0;

    g_pg_host.stats.methods_handled++;

    

    if (f & MF_POST) {
        /* Range methods: the pushbuffer streams these as runs, so they cannot be
         * expressed as switch cases. */
        if (f & MF_VP_PROG) {                                /* TRANSFORM_PROGRAM  */
            nv2a_vp_write_program(&g_pg.vp, (method - 0x0B00) / 4, param);
            return 1;
        }
        if (f & MF_VP_CONST) {                               /* TRANSFORM_CONSTANT */
            /* 32 dwords (0x0B80..0x0BFC; 0x0C00 is the next register). The range
             * used to stop at 0x0B9C, so the third and fourth rows of every 4x4
             * matrix the XDK uploads in one burst were dropped: the pond's water
             * program got c2 = c3 = 0 and every vertex came out with w = 0. */
            nv2a_vp_write_constant(&g_pg.vp, (method - 0x0B80) / 4, param);
            return 1;
        }
        if (f & MF_ATTR_FMT) {                               /* VERTEX_DATA_ARRAY_FORMAT */
            g_pg.attr_fmt[(method - 0x1760) / 4] = param;
            g_pg.attr_fmt_seen = 1;
            return 1;
        }
        if (f & MF_ATTR_OFF) {                               /* VERTEX_DATA_ARRAY_OFFSET */
            g_pg.attr_off[(method - 0x1720) / 4] = param;
            return 1;
        }
        if (f & MF_MV) {                                     /* SET_MODEL_VIEW_MATRIX */
            extern float g_mv[16];
            g_mv[(method - 0x0480) / 4] = u2f(param);
            return 1;
        }
        /* Fixed-function lighting state (record only; the draw path consumes it
         * and the methods keep their previous handled/ignored classification). */
        if (f & MF_LIGHT_EN) g_pg.lighting = param;
        if (f & MF_LIGHT_REG) {
            int li = (method - 0x1000) / 0x80, o = (method - 0x1000) % 0x80;
            float fl = u2f(param);
            if      (o < 0x0C) g_pg.light[li].amb[o / 4] = fl;
            else if (o < 0x18) g_pg.light[li].dif[(o - 0x0C) / 4] = fl;
            else if (o < 0x24) g_pg.light[li].spec[(o - 0x18) / 4] = fl;
            else if (o < 0x28) g_pg.light[li].range = fl;
            else if (o < 0x34) g_pg.light[li].half[(o - 0x28) / 4] = fl;
            else if (o < 0x40) g_pg.light[li].dir[(o - 0x34) / 4] = fl;
            else if (o < 0x4C) g_pg.light[li].spot_fall[(o - 0x40) / 4] = fl;
            else if (o < 0x5C) g_pg.light[li].spot_dir[(o - 0x4C) / 4] = fl;
            else if (o < 0x68) g_pg.light[li].pos[(o - 0x5C) / 4] = fl;
            else if (o < 0x74) g_pg.light[li].att[(o - 0x68) / 4] = fl;
        }
        if (f & MF_LIGHT_MASK) g_pg.light_mask = param;
        if (f & MF_LIGHT_CTL)  g_pg.light_control = param;
        if (f & MF_COLOR_MAT)  g_pg.color_material = param;
        if (f & MF_SPEC_EN)    g_pg.spec_enable = param;
        if (f & MF_NORM_EN)    g_pg.normalize_en = param;
        if (f & MF_SCENE_AMB)  g_pg.scene_ambient[(method - 0x0A10) / 4] = u2f(param);
        if (f & MF_EMISSION)   g_pg.emission[(method - 0x03A8) / 4] = u2f(param);
        if (f & MF_MAT_ALPHA)  g_pg.material_alpha = u2f(param);
        if (f & MF_SPEC_PARAM) g_pg.spec_params[(method - 0x09E0) / 4] = u2f(param);
        if (f & MF_COMPOSITE) {                              /* SET_COMPOSITE_MATRIX */
            g_pg.composite[(method - 0x0680) / 4] = u2f(param);
            g_pg.composite_seen = 1;
            return 1;
        }
    }

    switch (method) {

    /* ── Draw Begin/End ── */
    case NV097_SET_BEGIN_END:
        if (param == 0) {
            /* END: submit accumulated vertices */
            if (g_pg.in_draw) {
                submit_draw();
                g_pg.in_draw = 0;
            }
        } else {
            /* BEGIN: start new draw */
            g_pg.in_draw = 1;
            g_pg.draw_mode = param;
            g_pg.d3d_prim_type = nv2a_draw_mode_to_d3d(param);
            g_pg.inline_count = 0;
            g_pg.idx_count = 0;
        }
        return 1;

    /* -- Vertex-array submission (indexed and range draws) --
     *
     * Both are reduced to a flat index list here; the vertices themselves
     * are assembled from the bound arrays at END. */
    case 0x1800:   /* ARRAY_ELEMENT16: two indices per dword */
        if (g_pg.in_draw) {
            if (g_pg.idx_count < MAX_IDX) g_pg.idx[g_pg.idx_count++] = param & 0xFFFFu; else g_pg.idx_dropped++;
            if (g_pg.idx_count < MAX_IDX) g_pg.idx[g_pg.idx_count++] = param >> 16; else g_pg.idx_dropped++;
        }
        return 1;

    case 0x1808:   /* ARRAY_ELEMENT32 */
        if (g_pg.in_draw) {
            if (g_pg.idx_count < MAX_IDX) g_pg.idx[g_pg.idx_count++] = param; else g_pg.idx_dropped++;
        }
        return 1;

    case 0x1810: { /* DRAW_ARRAYS: start in bits 0-23, count-1 in 24-31 */
        uint32_t start = param & 0x00FFFFFFu;
        uint32_t count = ((param >> 24) & 0xFF) + 1u;
        uint32_t k;
        if (g_pg.in_draw)
            for (k = 0; k < count; k++) {
                if (g_pg.idx_count < MAX_IDX) g_pg.idx[g_pg.idx_count++] = start + k; else g_pg.idx_dropped++;
            }
        return 1;
    }

    /* ── Inline Vertex Data ── */
    case NV097_INLINE_ARRAY:
        if (g_pg.in_draw && g_pg.inline_count < MAX_INLINE_VERTS * INLINE_VERT_DWORDS) {
            g_pg.inline_data[g_pg.inline_count++] = param;
        }
        return 1;

    /* ── Clear ── */
    case NV097_SET_COLOR_CLEAR_VALUE:
        g_pg.clear_color = param;
        return 1;

    case NV097_SET_CLEAR_RECT_HORIZONTAL:
        g_pg.clear_rect_h = param;
        return 1;

    case NV097_SET_CLEAR_RECT_VERTICAL:
        g_pg.clear_rect_v = param;
        return 1;

    case NV097_CLEAR_SURFACE:
    {
        IDirect3DDevice8 *dev = xbox_GetD3DDevice();
        nv_sync_render_target();
        if (dev) {
            uint32_t flags = 0;
            if (param & 0xF0) flags |= 1;  /* D3DCLEAR_TARGET */
            if (param & 0x01) flags |= 2;  /* D3DCLEAR_ZBUFFER */
            if (param & 0x02) flags |= 4;  /* D3DCLEAR_STENCIL */
            dev->lpVtbl->Clear(dev, 0, NULL, flags, g_pg.clear_color, 1.0f, 0);
            {   /* DOA3 DIAG: clear trace alongside [RTT] SETRT lines. */
                extern volatile int g_doa3_post_movie; extern volatile LONG g_doa3_heartbeat;
                static int s_t = 0; static uint32_t s_lp, s_lc, s_k;
                int changed = (s_lp != g_pg_surf_pitch || s_lc != g_pg_surf_coff);
                s_k++;
                if (g_doa3_post_movie && s_t < 1500 && (changed || (s_k & 31) == 0)) { s_t++;
                    s_lp = g_pg_surf_pitch; s_lc = g_pg_surf_coff;
                      }
            }
        }
        g_pg_host.stats.clears++;
        return 1;
    }

    /* ── Render State ── */
    case NV097_SET_DEPTH_TEST_ENABLE:
        g_pg.depth_test = param ? 1 : 0;
        return 1;

    case NV097_SET_DEPTH_FUNC:
        /* 1.0.4: not a compare function (logged as [BADZFUNC]): keep the
         * last real one */
        if (param >= 0x200 && param <= 0x207) g_pg.depth_func = param;
        return 1;

    case NV097_SET_DEPTH_MASK:
        g_pg.depth_mask = param ? 1 : 0;
        return 1;

    case 0x1E70: g_pg.shader_prog = param; return 1;  /* NV097_SET_SHADER_STAGE_PROGRAM */
    case 0x029C: g_pg.fog_mode = param;   return 1;   /* NV097_SET_FOG_MODE */
    case 0x02A0: g_pg.fog_gen = param;    return 1;   /* NV097_SET_FOG_GEN_MODE */
    case 0x02A4: g_pg.fog_enable = param; return 1;   /* NV097_SET_FOG_ENABLE */
    case 0x02A8: g_pg.fog_color = param;  return 1;   /* NV097_SET_FOG_COLOR (ABGR) */
    case 0x09C0: case 0x09C4: case 0x09C8:            /* NV097_SET_FOG_PARAMS */
        g_pg.fog_param[(method - 0x09C0) / 4] = u2f(param);
        return 1;
    case 0x09D0: case 0x09D4: case 0x09D8: case 0x09DC: /* NV097_SET_FOG_PLANE */
        g_pg.fog_plane[(method - 0x09D0) / 4] = u2f(param);
        return 1;
    case 0x0380:   /* NV097_SET_LINE_WIDTH */
        g_pg.line_width = param;
        return 1;

    case NV097_SET_BLEND_ENABLE:
        g_pg.blend_enable = param ? 1 : 0;
        return 1;

    case NV097_SET_BLEND_FUNC_SFACTOR:
        g_pg.blend_sfactor = param;
        return 1;

    case NV097_SET_BLEND_FUNC_DFACTOR:
        g_pg.blend_dfactor = param;
        return 1;

    case 0x034C: /* NV097_SET_BLEND_COLOR (A8R8G8B8) */
        g_pg_blend_color = param;
        return 1;

    case NV097_SET_CULL_FACE_ENABLE:
        g_pg.cull_enable = param ? 1 : 0;
        return 1;

    /* 1.0.4.28: only real values (Gultigargar: the fighters drawn inside
     * out after a Story ending; a word of data read as SET_FRONT_FACE, which
     * the game sets once, made every CW-front model cull its front faces).
     * Anything else keeps the last real one. */
    case NV097_SET_CULL_FACE:
        if (param == 0x404 || param == 0x405 || param == 0x408) g_pg.cull_face = param;
        else nv_bad_state(method, param);
        return 1;

    case NV097_SET_FRONT_FACE:
        if (param == 0x900 || param == 0x901) g_pg.front_face = param;
        else nv_bad_state(method, param);
        return 1;

    case NV097_SET_STENCIL_TEST_ENABLE:
        g_pg.stencil_enable = param ? 1 : 0;
        return 1;

    case NV097_SET_STENCIL_MASK:
        g_pg.stencil_mask = param;
        return 1;

    case NV097_SET_STENCIL_FUNC:
        g_pg.stencil_func = param;
        return 1;

    case NV097_SET_STENCIL_FUNC_REF:
        g_pg.stencil_ref = param;
        return 1;

    case NV097_SET_STENCIL_FUNC_MASK:
        g_pg.stencil_func_mask = param;
        return 1;

    case NV097_SET_STENCIL_OP_FAIL:
        g_pg.stencil_fail = param;
        return 1;

    case NV097_SET_STENCIL_OP_ZFAIL:
        g_pg.stencil_zfail = param;
        return 1;

    case NV097_SET_STENCIL_OP_ZPASS:
        g_pg.stencil_zpass = param;
        return 1;

    case NV097_SET_ALPHA_TEST_ENABLE:
        g_pg.alpha_test = param ? 1 : 0;
        return 1;

    case NV097_SET_ALPHA_FUNC:
        g_pg.alpha_func = param;
        return 1;

    case NV097_SET_ALPHA_REF:
        g_pg.alpha_ref = param;
        return 1;

    case NV097_SET_COLOR_MASK:
        g_pg.color_mask = param;
        return 1;

    case NV097_SET_SHADE_MODE:
        /* 1=flat, 2=gouraud — we always use gouraud */
        return 1;

    /* ── Viewport ── */
    case NV097_SET_VIEWPORT_OFFSET:
    case NV097_SET_VIEWPORT_OFFSET + 4:
    case NV097_SET_VIEWPORT_OFFSET + 8:
    case NV097_SET_VIEWPORT_OFFSET + 12:
    {
        int idx = (method - NV097_SET_VIEWPORT_OFFSET) / 4;
        g_pg.vp_offset[idx] = u2f(param);
        {   extern volatile int g_doa3_post_movie;
            static int s_n = 0;
            if (g_doa3_post_movie && idx == 3 && s_n < 6) { s_n++;
                 } }
        return 1;
    }

    case NV097_SET_VIEWPORT_SCALE:
    case NV097_SET_VIEWPORT_SCALE + 4:
    case NV097_SET_VIEWPORT_SCALE + 8:
    case NV097_SET_VIEWPORT_SCALE + 12:
    {
        int idx = (method - NV097_SET_VIEWPORT_SCALE) / 4;
        g_pg.vp_scale[idx] = u2f(param);
        {   /* DOA3 DIAG: the game rewrites this register mid-scene; log each
             * change so the sequence can be read against the draws. */
            extern volatile int g_doa3_post_movie; extern volatile LONG g_doa3_heartbeat;
            static float s_last[4]; static int s_n = 0;
            if (g_doa3_post_movie && idx == 3 && s_n < 60 &&
                memcmp(s_last, g_pg.vp_scale, sizeof s_last) != 0) { s_n++;
                memcpy(s_last, g_pg.vp_scale, sizeof s_last);
                 }
        }
        return 1;
    }

    /* -- Depth clip range (SET_CLIP_MIN / SET_CLIP_MAX) -- */
    case NV097_SET_CLIP_MIN:
    case NV097_SET_CLIP_MAX:
    {
        if (method == NV097_SET_CLIP_MIN) g_pg.clip_min = u2f(param);
        else                              g_pg.clip_max = u2f(param);
        {   extern volatile int g_doa3_post_movie; extern volatile LONG g_doa3_heartbeat;
            static float s_last[2]; static int s_n = 0;
            if (g_doa3_post_movie && method == NV097_SET_CLIP_MAX && s_n < 40 &&
                (s_last[0] != g_pg.clip_min || s_last[1] != g_pg.clip_max)) { s_n++;
                s_last[0] = g_pg.clip_min; s_last[1] = g_pg.clip_max;
                 }
        }
        return 1;
    }

    /* -- Transform program -- */
    case 0x1E94:                       /* SET_TRANSFORM_EXECUTION_MODE */
        g_pg.xform_mode = param;
        return 1;

    /* The NV2A order is LOAD, START, CONSTANT_LOAD. START and CONSTANT_LOAD
     * were swapped here, so every SET_TRANSFORM_CONSTANT run landed at the
     * index the game had just selected as its program entry point (usually 0)
     * and the entry point itself came from the constant pointer. The programs
     * therefore ran with their matrices in the wrong constant slots and only
     * the screen-space bias survived -- the post-movie geometry came out as
     * the raw object-space position plus 0.53, which is nowhere near the
     * screen. */
    case 0x1E9C:                       /* SET_TRANSFORM_PROGRAM_LOAD */
        g_pg.vp.prog_ld_ptr = param;
        DIAG_VP_PTR("load", param);
        return 1;

    case 0x1EA0:                       /* SET_TRANSFORM_PROGRAM_START */
        g_pg.vp.start = param;
        DIAG_VP_PTR("start", param);
        return 1;

    case 0x1EA4:                       /* SET_TRANSFORM_CONSTANT_LOAD */
        g_pg.vp.const_ld_ptr = param;
        DIAG_VP_PTR("cload", param);
        return 1;

    case NV097_SET_WINDOW_CLIP_TYPE:
        g_pg.window_clip_type = param;
        return 1;

    case NV097_SET_WINDOW_CLIP_HORIZONTAL:
    case NV097_SET_WINDOW_CLIP_HORIZONTAL + 0x04:
    case NV097_SET_WINDOW_CLIP_HORIZONTAL + 0x08:
    case NV097_SET_WINDOW_CLIP_HORIZONTAL + 0x0C:
    case NV097_SET_WINDOW_CLIP_HORIZONTAL + 0x10:
    case NV097_SET_WINDOW_CLIP_HORIZONTAL + 0x14:
    case NV097_SET_WINDOW_CLIP_HORIZONTAL + 0x18:
    case NV097_SET_WINDOW_CLIP_HORIZONTAL + 0x1C:
        g_pg.window_clip_h[(method - NV097_SET_WINDOW_CLIP_HORIZONTAL) >> 2] = param;
        return 1;

    case NV097_SET_WINDOW_CLIP_VERTICAL:
    case NV097_SET_WINDOW_CLIP_VERTICAL + 0x04:
    case NV097_SET_WINDOW_CLIP_VERTICAL + 0x08:
    case NV097_SET_WINDOW_CLIP_VERTICAL + 0x0C:
    case NV097_SET_WINDOW_CLIP_VERTICAL + 0x10:
    case NV097_SET_WINDOW_CLIP_VERTICAL + 0x14:
    case NV097_SET_WINDOW_CLIP_VERTICAL + 0x18:
    case NV097_SET_WINDOW_CLIP_VERTICAL + 0x1C:
        g_pg.window_clip_v[(method - NV097_SET_WINDOW_CLIP_VERTICAL) >> 2] = param;
        return 1;

    /* 1.0.4: a clip no surface can have (wider or taller than 4096, or
     * empty) is a word of data read as a method (osricen's black screen:
     * 0xBF08xxxx / 0x3F08xxxx left every draw scissored to a corner); keep
     * the last real one. */
    case NV097_SET_SURFACE_CLIP_HORIZONTAL:
    case NV097_SET_SURFACE_CLIP_VERTICAL:
        /* 1.0.4.24: osricen's second log had a clip of about 2102 x 8378
         * (scissor 1170x110): the width passed the size test. Surfaces are
         * whole multiples of 8 pixels (720, 1440, 640, 480, 960, 256), so a
         * size that is not is refused too. The first 16 different clips
         * accepted are logged ([SURFCLIP]) to confirm that. */
        if ((param >> 16) == 0 || (param >> 16) > 4096 || ((param >> 16) & 7u) ||
            (param & 0xFFFFu) > 4096) {
            static unsigned s_bad;
            if (s_bad < 6) {
                s_bad++;
                fprintf(stderr, "[BADCLIP] SET_SURFACE_CLIP_%s %08X ignored at frame %u\n",
                        method == NV097_SET_SURFACE_CLIP_HORIZONTAL ? "HORIZONTAL" : "VERTICAL",
                        param, g_pg_host.frame);
            }
            return 1;
        }
        {   static uint32_t s_seen[16];
            static unsigned s_n;
            uint32_t key = param ^ (method == NV097_SET_SURFACE_CLIP_VERTICAL ? 0x80000000u : 0u);
            unsigned k;
            for (k = 0; k < s_n && s_seen[k] != key; k++) {}
            if (k == s_n && s_n < 16) {
                s_seen[s_n++] = key;
                fprintf(stderr, "[SURFCLIP] %s %u at %u (frame %u)\n",
                        method == NV097_SET_SURFACE_CLIP_HORIZONTAL ? "width" : "height",
                        param >> 16, param & 0xFFFFu, g_pg_host.frame);
            }
        }
        if (method == NV097_SET_SURFACE_CLIP_HORIZONTAL) g_pg.surface_clip_h = param;
        else g_pg.surface_clip_v = param;
        return 1;

    /* DOA3 DIAG: colour surface offset/format/pitch (0x0210/0x0208/0x020C),
     * traced with the [RTT] lines to see the per-frame render-target switch. */
    case 0x0208: case 0x020C: case 0x0210:
    {
        extern volatile int g_doa3_post_movie; extern volatile LONG g_doa3_heartbeat;
        static uint32_t s_last[3]; static int s_t = 0;
        int k = (method - 0x0208) / 4;
        if (g_doa3_post_movie && s_last[k] != param && s_t < 300) { s_t++;
             }
        s_last[k] = param;
        if (k == 0) g_pg.surface_fmt = param;
        if (k == 1) g_pg_surf_pitch = param;
        if (k == 2) g_pg_surf_coff = param;
        return 1;
    }

    /* ── Texture state tracking (4 stages, 0x40 stride) ── */
    case NV097_SET_TEXTURE_OFFSET:
    case NV097_SET_TEXTURE_OFFSET + 0x40:
    case NV097_SET_TEXTURE_OFFSET + 0x80:
    case NV097_SET_TEXTURE_OFFSET + 0xC0:
    {
        int stage = (method - NV097_SET_TEXTURE_OFFSET) / 0x40;
        g_pg.tex[stage].offset = param;
        return 1;
    }
    case NV097_SET_TEXTURE_FORMAT:
    case NV097_SET_TEXTURE_FORMAT + 0x40:
    case NV097_SET_TEXTURE_FORMAT + 0x80:
    case NV097_SET_TEXTURE_FORMAT + 0xC0:
    {
        int stage = (method - NV097_SET_TEXTURE_FORMAT) / 0x40;
        g_pg.tex[stage].format = param;
        return 1;
    }
    case NV097_SET_TEXTURE_ADDRESS:
    case NV097_SET_TEXTURE_ADDRESS + 0x40:
    case NV097_SET_TEXTURE_ADDRESS + 0x80:
    case NV097_SET_TEXTURE_ADDRESS + 0xC0:
    {
        int stage = (method - NV097_SET_TEXTURE_ADDRESS) / 0x40;
        g_pg.tex[stage].address = param;
        return 1;
    }

    case NV097_SET_TEXTURE_CONTROL0:
    case NV097_SET_TEXTURE_CONTROL0 + 0x40:
    case NV097_SET_TEXTURE_CONTROL0 + 0x80:
    case NV097_SET_TEXTURE_CONTROL0 + 0xC0:
    {
        int stage = (method - NV097_SET_TEXTURE_CONTROL0) / 0x40;
        g_pg.tex[stage].control0 = param;
        g_pg.tex[stage].enabled = (param >> 30) & 1;
        
        return 1;
    }

    case NV097_SET_TEXTURE_CONTROL1:
    case NV097_SET_TEXTURE_CONTROL1 + 0x40:
    case NV097_SET_TEXTURE_CONTROL1 + 0x80:
    case NV097_SET_TEXTURE_CONTROL1 + 0xC0:
    {
        int stage = (method - NV097_SET_TEXTURE_CONTROL1) / 0x40;
        g_pg.tex[stage].control1 = param;
        return 1;
    }

    case NV097_SET_TEXTURE_FILTER:
    case NV097_SET_TEXTURE_FILTER + 0x40:
    case NV097_SET_TEXTURE_FILTER + 0x80:
    case NV097_SET_TEXTURE_FILTER + 0xC0:
    {
        int stage = (method - NV097_SET_TEXTURE_FILTER) / 0x40;
        g_pg.tex[stage].filter = param;
        return 1;
    }
    case 0x1B1C: case 0x1B1C + 0x40: case 0x1B1C + 0x80: case 0x1B1C + 0xC0:
    {
        int stage = (method - 0x1B1C) / 0x40;
        g_pg.tex[stage].image_rect = param;
        return 1;
    }

    case NV097_SET_TEXTURE_PALETTE:
    case NV097_SET_TEXTURE_PALETTE + 0x40:
    case NV097_SET_TEXTURE_PALETTE + 0x80:
    case NV097_SET_TEXTURE_PALETTE + 0xC0:
    {
        int stage = (method - NV097_SET_TEXTURE_PALETTE) / 0x40;
        g_pg.tex[stage].palette = param;
        return 1;
    }

    default:
        /* A method with no flag-driven handling that lands here always will
         * (no case precedes the default, and nothing above depends on the
         * value): let pgraph_d3d11_method_run take it directly next time. */
        if (!(f & ~(uint32_t)MF_SILENT) && !s_mtab[method >> 2].fast) {
            s_mtab[method >> 2].fast = 3;
            s_mtab[method >> 2].fret = (f & MF_SILENT) ? 1 : 0;
        }
        if (f & MF_SILENT)
            return 1;  /* Silently handled (ignored but acknowledged) */
        g_pg_host.stats.methods_ignored++;
        return 0;  /* Truly unhandled */
    }
}

uint32_t g_mhist[0x800];

/* A run of methods from one pushbuffer packet (incr: increasing method
 * addresses, else the same method count times). Identical to calling
 * pgraph_d3d11_method for each dword; the light, matrix and inline-data
 * methods that make up most of a frame skip the general dispatch. */
void pgraph_d3d11_method_run(int subchannel, uint32_t method, const uint32_t *params,
                             uint32_t count, int incr)
{
    uint32_t i;
    if (!s_mtab_ready) nv_mtab_init();
    for (i = 0; i < count; i++) {
        uint32_t m = incr ? method + i * 4 : method, param = params[i];
        if (!g_doa3_mtrace && g_pg_host.initialized && m < 0x2000) {
            const NvMethodEntry *me = &s_mtab[m >> 2];
            if (me->fast == 1) {
                float fl = u2f(param);
                g_nvreg[m >> 2] = param;
                if (me->cdst) *me->cdst = fl;
                g_pg_host.stats.methods_handled++;
                g_mhist[m >> 2]++;
                *me->fdst = fl;
                if (me->fseen) g_pg.composite_seen = 1;
                if (!me->fret) g_pg_host.stats.methods_ignored++;
                continue;
            }
            if (me->fast == 3) {           /* only the switch default handles it */
                g_nvreg[m >> 2] = param;
                g_pg_host.stats.methods_handled++;
                g_mhist[m >> 2]++;
                if (!me->fret) g_pg_host.stats.methods_ignored++;
                continue;
            }
            if (me->fast == 2) {
                g_nvreg[m >> 2] = param;
                g_pg_host.stats.methods_handled++;
                g_mhist[m >> 2]++;
                if (g_pg.in_draw && g_pg.inline_count < MAX_INLINE_VERTS * INLINE_VERT_DWORDS)
                    g_pg.inline_data[g_pg.inline_count++] = param;
                continue;
            }
        }
        pgraph_d3d11_method(subchannel, m, param);
    }
}

void pgraph_diag_dump_ignored(void)
{
    extern uint32_t g_dstat[16][3];
    {
        extern uint32_t g_census[12];
        {
        extern uint32_t g_texfmt[64], g_texnull[4];
    }
    }
    { extern uint32_t g_dbail[8], g_dbail_lastic, g_dbail_lastst;
       }
}

void pgraph_d3d11_flush(void)
{
    if (g_pg.in_draw) {
        submit_draw();
        g_pg.in_draw = 0;
    }
    g_pg_host.stats.frames++;
    if (InterlockedExchange(&g_doa3_texdump_request, 0)) {
        s_texdump_frame = g_pg_host.frame + 1u;   /* the next frame, from its start */
        s_texdump_n = 0;
    }
    if (s_tex_perf.created || s_tex_perf.reused || s_tex_perf.uploaded) {
        LARGE_INTEGER frequency;
        QueryPerformanceFrequency(&frequency);
        double allocation_ms = 1000.0 * s_tex_perf.allocation_ticks / frequency.QuadPart;
        double upload_ms = 1000.0 * s_tex_perf.upload_ticks / frequency.QuadPart;
        if (s_tex_perf.created || s_tex_perf.reused || allocation_ms + upload_ms >= 2.0)
            fprintf(stderr, "[PERF-TEX] frame %u created %u reused %u uploaded %u allocation %.3f ms upload %.3f ms resident %.2f MB\n",
                g_doa3_frames_presented, s_tex_perf.created, s_tex_perf.reused, s_tex_perf.uploaded,
                allocation_ms, upload_ms, g_pg_host.texcache_bytes / (1024.0 * 1024.0));
        memset(&s_tex_perf, 0, sizeof s_tex_perf);
    }
    g_pg_host.frame++;
}

void pgraph_d3d11_set_chyron_scroll(uint32_t pixels)
{
    g_pg.chyron_scroll_offset = (float)pixels;
}

void pgraph_d3d11_get_stats(PgraphD3D11Stats *out)
{
    if (out) *out = g_pg_host.stats;
}
