/**
 * D3D8→D3D11 Compatibility Device Implementation
 *
 * Implements the Xbox D3D8 IDirect3DDevice8 interface using D3D11.
 * The game's translated RenderWare code calls D3D8 methods through
 * COM vtables; this layer translates those calls to D3D11 equivalents.
 *
 * Architecture:
 * - D3D11 device and swap chain created during initialization
 * - Render state tracking: D3D8 states mapped to D3D11 state objects
 * - Texture/buffer management: D3D8 resource handles wrap D3D11 resources
 * - Fixed-function pipeline: emulated via D3D11 shaders (the Xbox D3D8
 *   pipeline is configurable but not fully programmable)
 *
 * Build: Requires Windows SDK with d3d11.h and dxgi.h
 */

#include "d3d8_internal.h"
#include "d3d8_post_glow.h"
#include "d3d8_presentation.h"
#include "d3d8_replay_images.h"
#include "d3d8_nv2aff.h"
#include "d3d8_srv_bindings.h"
#include "../perf_capture.h"
#include "../game/window_host.h"
#include "../game/dip_switches.h"
#include <dxgi1_2.h>
static D3D8SrvBindings g_srv_bindings;
static ID3D11Buffer *g_nv2aff_ring;   /* NV2A FF vertices + indices, see d3d8_DrawNv2aFF */
static UINT          g_nv2aff_ring_off;
/* 0.0.191: the ring also carries each draw's Nv2aFFConstants, read by the
 * VS through a raw view; an identity buffer at IA slot 1 turns the draw's
 * StartInstanceLocation into the constants' 64-byte slot (CBIDX). */
static ID3D11ShaderResourceView *g_nv2aff_ring_srv;
static ID3D11Buffer *g_nv2aff_slot_ids;
static unsigned      g_nv2aff_ring_gen;     /* bumped whenever the ring is discarded */
static unsigned      g_nv2aff_cb_gen;       /* ring generation of the last constants */
static UINT          g_nv2aff_cb_slot;
static Nv2aFFConstants g_nv2aff_cb_prev;
static int           g_nv2aff_raw = -1;     /* -1 undecided, 0 off, 1 on */
static int           g_nv2aff_ring_fresh;   /* created, never mapped: first map discards */
/* What the last NV2A draw left in the input assembler, see d3d8_DrawNv2aFF. */
static ID3D11Buffer *g_nv2aff_ia_ring;
static unsigned      g_nv2aff_ia_epoch;
static int           g_nv2aff_ia_topology = -1;
#include "ui/doa3_ui.h"
#include "ui/combat_world.h"
#include <stdio.h>
#include <string.h>
#include <stdlib.h>

/* ================================================================
 * Internal device state
 * ================================================================ */

/* Maximum tracked render states, texture stages, and transforms */
#define MAX_RENDER_STATES    256
#define MAX_TEXTURE_STAGES   4
#define MAX_TSS_STATES       32
#define MAX_TRANSFORMS       512
#define MAX_LIGHTS           8

typedef struct D3D8DeviceState {
    /* D3D11 objects */
    ID3D11Device            *d3d11_device;
    ID3D11DeviceContext     *d3d11_context;
    IDXGISwapChain          *swap_chain;
    UINT                    swap_flags;

    /* Cross-process shared present target when the window host owns the DXGI
     * swap chain (window_host.c). NULL when this process owns swap_chain. */
    ID3D11Texture2D         *shared_tex;
    IDXGIKeyedMutex         *shared_km;

    /* Default render targets: the GUEST frame. This is an offscreen texture
     * of the aspect's guest size (640x480 or 854x480), not the swap chain;
     * the present path scales it into the window aspect-correct. */
    ID3D11Texture2D         *default_tex;
    ID3D11ShaderResourceView *default_srv;
    ID3D11RenderTargetView  *default_rtv;
    ID3D11DepthStencilView  *default_dsv;
    ID3D11Texture2D         *default_depth;

    /* Lazy R8_UNORM fighter mask (SV_Target1) for STAGE ONLY DOA2U bloom */
    ID3D11Texture2D         *fighter_mask_tex;
    ID3D11ShaderResourceView *fighter_mask_srv;
    ID3D11RenderTargetView  *fighter_mask_rtv;

    /* Swap chain back buffer, sized to the window's client area. */
    ID3D11RenderTargetView  *swap_rtv;
    UINT                    swap_w, swap_h;

    /* Window */
    HWND                    hwnd;
    UINT                    width;      /* guest target size */
    UINT                    height;
    D3DFORMAT               backbuffer_format;

    /* State tracking */
    DWORD                   render_states[MAX_RENDER_STATES];
    DWORD                   tss[MAX_TEXTURE_STAGES][MAX_TSS_STATES];
    D3DMATRIX               transforms[MAX_TRANSFORMS];
    D3DVIEWPORT8            viewport;
    D3DMATERIAL8            material;
    D3DLIGHT8               lights[MAX_LIGHTS];
    BOOL                    light_enable[MAX_LIGHTS];

    /* Current shader/FVF */
    DWORD                   vertex_shader;
    DWORD                   pixel_shader;

    /* Scene state */
    BOOL                    in_scene;

    /* Reference count */
    LONG                    ref_count;
} D3D8DeviceState;

/* Global device instance (Xbox has a single D3D device) */
static D3D8DeviceState g_device_state;
static IDirect3DDevice8 g_device;
static BOOL g_device_initialized = FALSE;

/* Suppress Present when NV2A push buffer replay is active */
volatile int g_suppress_present = 0;

/* Current resource bindings */
static IDirect3DVertexBuffer8 *g_cur_vb = NULL;
static UINT                    g_cur_vb_stride = 0;
static IDirect3DIndexBuffer8  *g_cur_ib = NULL;
static UINT                    g_cur_ib_base_vertex = 0;
static IDirect3DBaseTexture8  *g_cur_textures[4] = { NULL };

/* Forward declarations */
static const IDirect3DDevice8Vtbl g_device_vtbl;
static HRESULT d3d8_compose_and_present(void);
static void up_ring_shutdown(void);

/* ================================================================
 * Public frame pump (called from recompiled game code)
 * ================================================================ */
/* DOA3 DIAG: report the render target and viewport a draw would land in.
 * The intro movie is presented by movie_present.c, which binds its own
 * RTV/viewport and never restores this layer's, so post-movie geometry
 * can be valid yet rasterise nowhere. */
void d3d8_DebugDumpTargetState(void)
{
    ID3D11RenderTargetView *rtv = NULL, *own = g_device_state.default_rtv;
    ID3D11DepthStencilView *dsv = NULL;
    D3D11_VIEWPORT vp[8];
    UINT nvp = 8;
    if (!g_device_state.d3d11_context) {
          return;
    }
    ID3D11DeviceContext_OMGetRenderTargets(g_device_state.d3d11_context, 1, &rtv, &dsv);
    ID3D11DeviceContext_RSGetViewports(g_device_state.d3d11_context, &nvp, vp);
    if (rtv) ID3D11RenderTargetView_Release(rtv);
    if (dsv) ID3D11DepthStencilView_Release(dsv);
}
/* Actual swap-chain flips, split by who caused them. During movie playback
 * only the host presenter may flip; a non-zero guest count there is the
 * flicker. */
DWORD g_flip_guest = 0, g_flip_host = 0, g_flip_blocked = 0;
void d3d8_PresentFrame(void)
{
    /* Pump Windows messages */
    MSG msg;
    while (PeekMessageA(&msg, NULL, 0, 0, PM_REMOVE)) {
        if (msg.message == WM_QUIT) { extern void netplay_shutdown(void); netplay_shutdown(); { extern void update_install_on_quit(void); update_install_on_quit(); } ExitProcess(0); }
        if (!doa3_host_presents()) TranslateMessage(&msg);
        DispatchMessageA(&msg);
    }

    /* Present the guest frame (scaled into the window) */
    if (g_device_state.swap_chain || g_device_state.shared_tex) {
        g_flip_host++;
        d3d8_compose_and_present();
    }
}

/* Dump the current backbuffer to a .bmp for headless visual verification
 * (the game window lives on a non-interactive desktop under the test
 * harness, so external capture can't see it). Called from the frame wrapper
 * at a few checkpoints. */
void d3d8_DumpBackbufferBMP(const char *path)
{
    if ((!g_device_state.swap_chain && !g_device_state.shared_tex) || !g_device_state.d3d11_device ||
        !g_device_state.d3d11_context)
        return;
    /* The guest frame (not the window-sized swap chain). */
    ID3D11Texture2D *bb = g_device_state.default_tex;
    if (!bb) return;
    ID3D11Texture2D_AddRef(bb);
    D3D11_TEXTURE2D_DESC td;
    ID3D11Texture2D_GetDesc(bb, &td);
    td.Usage = D3D11_USAGE_STAGING;
    td.BindFlags = 0;
    td.CPUAccessFlags = D3D11_CPU_ACCESS_READ;
    td.MiscFlags = 0;
    ID3D11Texture2D *st = NULL;
    if (FAILED(ID3D11Device_CreateTexture2D(g_device_state.d3d11_device, &td, NULL, &st)) || !st) {
        ID3D11Texture2D_Release(bb);
        return;
    }
    ID3D11DeviceContext_CopyResource(g_device_state.d3d11_context,
                                     (ID3D11Resource *)st, (ID3D11Resource *)bb);
    D3D11_MAPPED_SUBRESOURCE map;
    if (SUCCEEDED(ID3D11DeviceContext_Map(g_device_state.d3d11_context,
                                          (ID3D11Resource *)st, 0,
                                          D3D11_MAP_READ, 0, &map))) {
        extern FILE *doa3_diag_fopen(const char *, const char *);
        FILE *f = doa3_diag_fopen(path, "wb");
        if (f) {
            uint32_t w = td.Width, h = td.Height;
            uint32_t img = w * h * 4;
            uint8_t hdr[54] = {0};
            hdr[0]='B'; hdr[1]='M';
            *(uint32_t *)(hdr+2)  = 54 + img;
            *(uint32_t *)(hdr+10) = 54;
            *(uint32_t *)(hdr+14) = 40;
            *(int32_t  *)(hdr+18) = (int32_t)w;
            *(int32_t  *)(hdr+22) = -(int32_t)h;   /* top-down */
            *(uint16_t *)(hdr+26) = 1;
            *(uint16_t *)(hdr+28) = 32;
            *(uint32_t *)(hdr+34) = img;
            fwrite(hdr, 1, 54, f);
            /* The swap chain is DXGI_FORMAT_R8G8B8A8_UNORM (memory order
             * R,G,B,A) but a 32-bit BMP stores B,G,R,A. Writing the rows
             * verbatim swapped red and blue, so every captured frame read
             * back in the wrong colour -- the FMV end card looked blue in
             * the dumps while the window itself showed it red. Swap the
             * two channels on the way out. */
            {
                uint8_t *row = (uint8_t *)malloc((size_t)w * 4);
                if (row) {
                    for (uint32_t y = 0; y < h; y++) {
                        const uint8_t *src = (const uint8_t *)map.pData + y * map.RowPitch;
                        for (uint32_t x = 0; x < w; x++) {
                            row[x * 4 + 0] = src[x * 4 + 2];   /* B <- R */
                            row[x * 4 + 1] = src[x * 4 + 1];   /* G */
                            row[x * 4 + 2] = src[x * 4 + 0];   /* R <- B */
                            row[x * 4 + 3] = src[x * 4 + 3];
                        }
                        fwrite(row, 1, (size_t)w * 4, f);
                    }
                    free(row);
                }
            }
            fclose(f);
        }
        ID3D11DeviceContext_Unmap(g_device_state.d3d11_context, (ID3D11Resource *)st, 0);
    }
    ID3D11Texture2D_Release(st);
    ID3D11Texture2D_Release(bb);
}

/* ================================================================
 * Internal accessors (used by d3d8_resources/shaders/states)
 * ================================================================ */

IDirect3DDevice8    *d3d8_GetDevice(void) { return &g_device; }
ID3D11Device        *d3d8_GetD3D11Device(void) { return g_device_state.d3d11_device; }
ID3D11DeviceContext *d3d8_GetD3D11Context(void) { return g_device_state.d3d11_context; }
IDXGISwapChain      *d3d8_GetSwapChain(void) { return g_device_state.swap_chain; }
ID3D11RenderTargetView *d3d8_GetDefaultRTV(void) { return g_device_state.default_rtv; }
ID3D11Texture2D     *d3d8_GetGuestTexture(void) { return g_device_state.default_tex; }
/* The window-sized swap chain target, for the overlay drawn after the blit. */
ID3D11RenderTargetView *d3d8_GetPresentRTV(void) { return g_device_state.swap_rtv; }
UINT                 d3d8_GetPresentWidth(void) { return g_device_state.swap_w; }
UINT                 d3d8_GetPresentHeight(void) { return g_device_state.swap_h; }
HWND                 d3d8_GetHWND(void) { return g_device_state.hwnd; }
UINT                 d3d8_GetBackbufferWidth(void) { return g_device_state.width; }
/* Host scissor, for the pgraph to hand NV097_SET_WINDOW_CLIP through.
 * The rasterizer state has ScissorEnable on, so the rect must always be
 * valid -- a zero or negative one is taken as "the whole target" rather
 * than clipping everything away. */
/* rollback.197: the size of the target being drawn into (an offscreen one
 * can be bigger than the back buffer: Reflection resolution 8x made a
 * 256x256 reflection 2048x2048, and the scissor, left at the back buffer's
 * size, cut off its bottom at 1440 lines -- Matt, Ice Cave at 8x only). */
static UINT s_target_w, s_target_h;
UINT d3d8_GetTargetWidth(void)  { return s_target_w ? s_target_w : g_device_state.width; }
UINT d3d8_GetTargetHeight(void) { return s_target_h ? s_target_h : g_device_state.height; }
void d3d8_SetScissorRect(int x, int y, int w, int h)
{
    D3D11_RECT r;
    if (!g_device_state.d3d11_context) return;
    if (w <= 0 || h <= 0 || x < 0 || y < 0) {
        x = 0; y = 0; w = (int)d3d8_GetTargetWidth(); h = (int)d3d8_GetTargetHeight();
    }
    r.left = x; r.top = y; r.right = x + w; r.bottom = y + h;
    ID3D11DeviceContext_RSSetScissorRects(g_device_state.d3d11_context, 1, &r);
}

void d3d8_ResetScissorRect(void)
{
    d3d8_SetScissorRect(0, 0, (int)d3d8_GetTargetWidth(), (int)d3d8_GetTargetHeight());
}

UINT                 d3d8_GetBackbufferHeight(void) { return g_device_state.height; }
const DWORD         *d3d8_GetRenderStates(void) { return g_device_state.render_states; }
const DWORD         *d3d8_GetTSS(DWORD stage) { return (stage < MAX_TEXTURE_STAGES) ? g_device_state.tss[stage] : NULL; }
const D3DMATRIX     *d3d8_GetTransform(D3DTRANSFORMSTATETYPE type) {
    return ((DWORD)type < MAX_TRANSFORMS) ? &g_device_state.transforms[(DWORD)type] : NULL;
}

const D3DLIGHT8     *d3d8_GetLight(DWORD index) {
    return (index < MAX_LIGHTS) ? &g_device_state.lights[index] : NULL;
}

BOOL                 d3d8_GetLightEnable(DWORD index) {
    return (index < MAX_LIGHTS) ? g_device_state.light_enable[index] : FALSE;
}

const D3DMATERIAL8  *d3d8_GetMaterial(void) {
    return &g_device_state.material;
}

UINT                 d3d8_GetNumLights(void) {
    return MAX_LIGHTS;
}

/* ================================================================
 * D3D11 initialization helpers
 * ================================================================ */

static IDXGIAdapter1 *find_adapter_by_luid(LUID luid)
{
    IDXGIFactory1 *factory = NULL;
    IDXGIAdapter1 *found = NULL;
    UINT i;
    if (FAILED(CreateDXGIFactory1(&IID_IDXGIFactory1, (void **)&factory)) || !factory)
        return NULL;
    for (i = 0; ; ++i) {
        IDXGIAdapter1 *ad = NULL;
        DXGI_ADAPTER_DESC1 desc;
        if (FAILED(IDXGIFactory1_EnumAdapters1(factory, i, &ad)) || !ad)
            break;
        memset(&desc, 0, sizeof(desc));
        if (SUCCEEDED(IDXGIAdapter1_GetDesc1(ad, &desc)) &&
            desc.AdapterLuid.LowPart == luid.LowPart &&
            desc.AdapterLuid.HighPart == luid.HighPart) {
            found = ad;
            break;
        }
        IDXGIAdapter1_Release(ad);
    }
    IDXGIFactory1_Release(factory);
    return found;
}

static void d3d11_release_shared_present(D3D8DeviceState *state)
{
    if (state->shared_tex || state->shared_km)
        doa3_host_unregister_surface();
    if (state->swap_rtv)  { ID3D11RenderTargetView_Release(state->swap_rtv); state->swap_rtv = NULL; }
    if (state->shared_km) { IDXGIKeyedMutex_Release(state->shared_km);       state->shared_km = NULL; }
    if (state->shared_tex){ ID3D11Texture2D_Release(state->shared_tex);      state->shared_tex = NULL; }
}

static HRESULT d3d11_create_shared_present(D3D8DeviceState *state, UINT w, UINT h)
{
    D3D11_TEXTURE2D_DESC td;
    ID3D11Texture2D *tex = NULL;
    ID3D11RenderTargetView *rtv = NULL;
    IDXGIKeyedMutex *km = NULL;
    IDXGIResource1 *res1 = NULL;
    HANDLE nt_handle = NULL;
    HRESULT hr;

    if (!w) w = 640;
    if (!h) h = 480;
    memset(&td, 0, sizeof(td));
    td.Width = w;
    td.Height = h;
    td.MipLevels = 1;
    td.ArraySize = 1;
    td.Format = DXGI_FORMAT_R8G8B8A8_UNORM;
    td.SampleDesc.Count = 1;
    td.Usage = D3D11_USAGE_DEFAULT;
    td.BindFlags = D3D11_BIND_RENDER_TARGET | D3D11_BIND_SHADER_RESOURCE;
    td.MiscFlags = D3D11_RESOURCE_MISC_SHARED_NTHANDLE | D3D11_RESOURCE_MISC_SHARED_KEYEDMUTEX;

    hr = ID3D11Device_CreateTexture2D(state->d3d11_device, &td, NULL, &tex);
    if (FAILED(hr) || !tex) goto fail;
    hr = ID3D11Device_CreateRenderTargetView(state->d3d11_device, (ID3D11Resource *)tex, NULL, &rtv);
    if (FAILED(hr) || !rtv) goto fail;
    hr = ID3D11Texture2D_QueryInterface(tex, &IID_IDXGIKeyedMutex, (void **)&km);
    if (FAILED(hr) || !km) goto fail;
    hr = ID3D11Texture2D_QueryInterface(tex, &IID_IDXGIResource1, (void **)&res1);
    if (FAILED(hr) || !res1) goto fail;
    hr = IDXGIResource1_CreateSharedHandle(res1, NULL,
                                           DXGI_SHARED_RESOURCE_READ | DXGI_SHARED_RESOURCE_WRITE,
                                           NULL, &nt_handle);
    IDXGIResource1_Release(res1);
    res1 = NULL;
    if (FAILED(hr) || !nt_handle) goto fail;

    if (!doa3_host_register_surface(nt_handle, w, h)) {
        CloseHandle(nt_handle);
        hr = E_FAIL;
        goto fail;
    }
    CloseHandle(nt_handle);

    state->shared_tex = tex;
    state->shared_km = km;
    state->swap_rtv = rtv;
    state->swap_w = w;
    state->swap_h = h;
    return S_OK;

fail:
    if (res1) IDXGIResource1_Release(res1);
    if (km)   IDXGIKeyedMutex_Release(km);
    if (rtv)  ID3D11RenderTargetView_Release(rtv);
    if (tex)  ID3D11Texture2D_Release(tex);
    return FAILED(hr) ? hr : E_FAIL;
}

static HRESULT d3d11_create_device_and_swap_chain(
    D3D8DeviceState *state,
    D3DPRESENT_PARAMETERS *pp)
{
    DXGI_SWAP_CHAIN_DESC scd;
    UINT create_flags = 0;
    HRESULT hr;

#ifdef _DEBUG
    create_flags |= D3D11_CREATE_DEVICE_DEBUG;
#endif

    /* The swap chain takes the window's client size; the guest renders into
     * its own target of pp's size (d3d11_create_render_targets) and the
     * present path scales that into the window, pillarboxed or letterboxed. */
    UINT sw = 0, sh = 0;
    {
        RECT rc;
        if (pp->hDeviceWindow && GetClientRect(pp->hDeviceWindow, &rc)) {
            sw = (UINT)(rc.right - rc.left);
            sh = (UINT)(rc.bottom - rc.top);
        }
    }

    if (doa3_host_presents()) {
        LUID luid = { 0, 0 };
        IDXGIAdapter1 *adapter = doa3_host_adapter_luid(&luid) ? find_adapter_by_luid(luid) : NULL;
        UINT tw = sw ? sw : (pp->BackBufferWidth ? pp->BackBufferWidth : 640);
        UINT th = sh ? sh : (pp->BackBufferHeight ? pp->BackBufferHeight : 480);
        hr = D3D11CreateDevice((IDXGIAdapter *)adapter,
                               adapter ? D3D_DRIVER_TYPE_UNKNOWN : D3D_DRIVER_TYPE_HARDWARE,
                               NULL, create_flags, NULL, 0, D3D11_SDK_VERSION,
                               &state->d3d11_device, NULL, &state->d3d11_context);
        if (adapter) IDXGIAdapter1_Release(adapter);
        if (SUCCEEDED(hr) && SUCCEEDED(d3d11_create_shared_present(state, tw, th))) {
            state->swap_chain = NULL;
            state->swap_flags = 0;
            state->hwnd = pp->hDeviceWindow;
            state->width = pp->BackBufferWidth ? pp->BackBufferWidth : 640;
            state->height = pp->BackBufferHeight ? pp->BackBufferHeight : 480;
            fprintf(stderr, "[D3D8] Presentation: host-owned shared texture (%ux%u)\n", tw, th);
            return S_OK;
        }
        fprintf(stderr, "[D3D8] Shared host presentation unavailable, falling back to child swap chain\n");
        d3d11_release_shared_present(state);
        if (state->d3d11_context) { ID3D11DeviceContext_Release(state->d3d11_context); state->d3d11_context = NULL; }
        if (state->d3d11_device)  { ID3D11Device_Release(state->d3d11_device); state->d3d11_device = NULL; }
        if (pp->hDeviceWindow) ShowWindow(pp->hDeviceWindow, SW_SHOW);
    }

    memset(&scd, 0, sizeof(scd));
    scd.BufferCount = pp->BackBufferCount ? pp->BackBufferCount : 1;
    scd.BufferDesc.Width = sw ? sw : (pp->BackBufferWidth ? pp->BackBufferWidth : 640);
    scd.BufferDesc.Height = sh ? sh : (pp->BackBufferHeight ? pp->BackBufferHeight : 480);
    scd.BufferDesc.Format = DXGI_FORMAT_R8G8B8A8_UNORM;
    scd.BufferDesc.RefreshRate.Numerator = 60;
    scd.BufferDesc.RefreshRate.Denominator = 1;
    scd.BufferUsage = DXGI_USAGE_RENDER_TARGET_OUTPUT;
    scd.OutputWindow = pp->hDeviceWindow;
    scd.SampleDesc.Count = 1;
    scd.SampleDesc.Quality = 0;
    scd.Windowed = pp->Windowed;
    scd.SwapEffect = DXGI_SWAP_EFFECT_DISCARD;

    hr = d3d8_create_presentation(D3D_DRIVER_TYPE_HARDWARE, create_flags,
        1, &scd, &state->swap_chain,
        &state->d3d11_device, &state->d3d11_context);

    if (FAILED(hr)) {
        return hr;
    }

    state->swap_flags = scd.Flags;
    state->hwnd = pp->hDeviceWindow;
    state->swap_w = scd.BufferDesc.Width;
    state->swap_h = scd.BufferDesc.Height;
    state->width = pp->BackBufferWidth ? pp->BackBufferWidth : 640;
    state->height = pp->BackBufferHeight ? pp->BackBufferHeight : 480;

    return S_OK;
}

static HRESULT d3d11_create_swap_rtv(D3D8DeviceState *state)
{
    ID3D11Texture2D *back_buffer = NULL;
    HRESULT hr = IDXGISwapChain_GetBuffer(state->swap_chain, 0,
                                          &IID_ID3D11Texture2D,
                                          (void **)&back_buffer);
    if (FAILED(hr)) return hr;
    hr = ID3D11Device_CreateRenderTargetView(state->d3d11_device,
                                             (ID3D11Resource *)back_buffer,
                                             NULL, &state->swap_rtv);
    ID3D11Texture2D_Release(back_buffer);
    return hr;
}

static int      g_mask_rtv_bound;
static unsigned g_mask_epoch;
static float    g_fighter_mask_val;

static void d3d11_release_guest_target(D3D8DeviceState *state)
{
    if (state->fighter_mask_srv) { ID3D11ShaderResourceView_Release(state->fighter_mask_srv); state->fighter_mask_srv = NULL; }
    if (state->fighter_mask_rtv) { ID3D11RenderTargetView_Release(state->fighter_mask_rtv);   state->fighter_mask_rtv = NULL; }
    if (state->fighter_mask_tex) { ID3D11Texture2D_Release(state->fighter_mask_tex);          state->fighter_mask_tex = NULL; }
    g_mask_rtv_bound = 0;
    if (state->default_dsv)   { ID3D11DepthStencilView_Release(state->default_dsv);    state->default_dsv = NULL; }
    if (state->default_depth) { ID3D11Texture2D_Release(state->default_depth);         state->default_depth = NULL; }
    if (state->default_srv)   { ID3D11ShaderResourceView_Release(state->default_srv);  state->default_srv = NULL; }
    if (state->default_rtv)   { ID3D11RenderTargetView_Release(state->default_rtv);    state->default_rtv = NULL; }
    if (state->default_tex)   { ID3D11Texture2D_Release(state->default_tex);           state->default_tex = NULL; }
}

static int d3d11_ensure_fighter_mask(D3D8DeviceState *state)
{
    D3D11_TEXTURE2D_DESC td;
    static const FLOAT zero[4] = { 0.0f, 0.0f, 0.0f, 0.0f };
    if (state->fighter_mask_rtv) return 1;
    if (!state->d3d11_device || !state->d3d11_context || !state->width || !state->height) return 0;
    memset(&td, 0, sizeof(td));
    td.Width = state->width;
    td.Height = state->height;
    td.MipLevels = 1;
    td.ArraySize = 1;
    td.Format = DXGI_FORMAT_R8_UNORM;
    td.SampleDesc.Count = 1;
    td.Usage = D3D11_USAGE_DEFAULT;
    td.BindFlags = D3D11_BIND_RENDER_TARGET | D3D11_BIND_SHADER_RESOURCE;
    if (FAILED(ID3D11Device_CreateTexture2D(state->d3d11_device, &td, NULL, &state->fighter_mask_tex)) ||
        FAILED(ID3D11Device_CreateRenderTargetView(state->d3d11_device, (ID3D11Resource *)state->fighter_mask_tex, NULL, &state->fighter_mask_rtv)) ||
        FAILED(ID3D11Device_CreateShaderResourceView(state->d3d11_device, (ID3D11Resource *)state->fighter_mask_tex, NULL, &state->fighter_mask_srv))) {
        if (state->fighter_mask_srv) { ID3D11ShaderResourceView_Release(state->fighter_mask_srv); state->fighter_mask_srv = NULL; }
        if (state->fighter_mask_rtv) { ID3D11RenderTargetView_Release(state->fighter_mask_rtv);   state->fighter_mask_rtv = NULL; }
        if (state->fighter_mask_tex) { ID3D11Texture2D_Release(state->fighter_mask_tex);          state->fighter_mask_tex = NULL; }
        return 0;
    }
    ID3D11DeviceContext_ClearRenderTargetView(state->d3d11_context, state->fighter_mask_rtv, zero);
    return 1;
}

/* The guest's frame buffer: colour (sampled by the present blit) + depth, at
 * state->width x state->height. Same format the swap chain had, so the
 * capture tools keep reading RGBA. */
static HRESULT d3d11_create_guest_target(D3D8DeviceState *state)
{
    D3D11_TEXTURE2D_DESC td;
    HRESULT hr;

    memset(&td, 0, sizeof(td));
    td.Width = state->width;
    td.Height = state->height;
    td.MipLevels = 1;
    td.ArraySize = 1;
    td.Format = DXGI_FORMAT_R8G8B8A8_UNORM;
    td.SampleDesc.Count = 1;
    td.Usage = D3D11_USAGE_DEFAULT;
    td.BindFlags = D3D11_BIND_RENDER_TARGET | D3D11_BIND_SHADER_RESOURCE;
    hr = ID3D11Device_CreateTexture2D(state->d3d11_device, &td, NULL, &state->default_tex);
    if (FAILED(hr)) return hr;
    hr = ID3D11Device_CreateRenderTargetView(state->d3d11_device,
                                             (ID3D11Resource *)state->default_tex,
                                             NULL, &state->default_rtv);
    if (FAILED(hr)) return hr;
    hr = ID3D11Device_CreateShaderResourceView(state->d3d11_device,
                                               (ID3D11Resource *)state->default_tex,
                                               NULL, &state->default_srv);
    if (FAILED(hr)) return hr;

    td.Format = DXGI_FORMAT_D24_UNORM_S8_UINT;
    td.BindFlags = D3D11_BIND_DEPTH_STENCIL;
    hr = ID3D11Device_CreateTexture2D(state->d3d11_device, &td, NULL, &state->default_depth);
    if (FAILED(hr)) return hr;
    hr = ID3D11Device_CreateDepthStencilView(state->d3d11_device,
                                             (ID3D11Resource *)state->default_depth,
                                             NULL, &state->default_dsv);
    if (FAILED(hr)) return hr;

    {   /* start black, like a fresh swap chain */
        const FLOAT black[4] = { 0.0f, 0.0f, 0.0f, 1.0f };
        ID3D11DeviceContext_ClearRenderTargetView(state->d3d11_context, state->default_rtv, black);
    }
    return S_OK;
}

static HRESULT d3d11_create_render_targets(D3D8DeviceState *state)
{
    HRESULT hr = S_OK;
    if (!state->swap_rtv) {
        hr = d3d11_create_swap_rtv(state);
        if (FAILED(hr)) return hr;
    }
    hr = d3d11_create_guest_target(state);
    if (FAILED(hr)) return hr;

    /* Bind default render targets */
    g_srv_bindings.valid = 0; /* Target hazards can unbind PS resources. */
    ID3D11DeviceContext_OMSetRenderTargets(state->d3d11_context, 1,
                                            &state->default_rtv,
                                            state->default_dsv);

    return S_OK;
}

static void d3d8_init_default_states(D3D8DeviceState *state)
{
    /* Set Xbox D3D8 default render states */
    memset(state->render_states, 0, sizeof(state->render_states));
    state->render_states[D3DRS_ZENABLE]           = 1;
    state->render_states[D3DRS_FILLMODE]          = D3DFILL_SOLID;
    state->render_states[D3DRS_SHADEMODE]         = 2; /* D3DSHADE_GOURAUD */
    state->render_states[D3DRS_ZWRITEENABLE]      = TRUE;
    state->render_states[D3DRS_ALPHATESTENABLE]    = FALSE;
    state->render_states[D3DRS_SRCBLEND]          = D3DBLEND_ONE;
    state->render_states[D3DRS_DESTBLEND]         = D3DBLEND_ZERO;
    state->render_states[D3DRS_CULLMODE]          = D3DCULL_CCW;
    state->render_states[D3DRS_ZFUNC]             = D3DCMP_LESSEQUAL;
    state->render_states[D3DRS_ALPHAREF]          = 0;
    state->render_states[D3DRS_ALPHAFUNC]         = D3DCMP_ALWAYS;
    state->render_states[D3DRS_ALPHABLENDENABLE]   = FALSE;
    state->render_states[D3DRS_FOGENABLE]         = FALSE;
    state->render_states[D3DRS_STENCILENABLE]     = FALSE;
    state->render_states[D3DRS_COLORWRITEENABLE]  = 0x0F;

    /* Texture-stage defaults.
     *
     * These have to be seeded rather than left at zero. D3DTA_DIFFUSE is 0,
     * so code that treats a zero argument as "never set" cannot tell it
     * apart from a deliberate DIFFUSE and substitutes D3DTA_TEXTURE. That
     * is what turned the untextured 2D overlay quad black: it asks for
     * COLOROP=SELECTARG1 with COLORARG1=DIFFUSE, and the shader was handed
     * TEXTURE instead, sampling an unbound stage. */
    {
        DWORD s;
        memset(state->tss, 0, sizeof(state->tss));
        for (s = 0; s < MAX_TEXTURE_STAGES; s++) {
            state->tss[s][D3DTSS_COLOROP]   = (s == 0) ? D3DTOP_MODULATE
                                                       : D3DTOP_DISABLE;
            state->tss[s][D3DTSS_COLORARG1] = D3DTA_TEXTURE;
            state->tss[s][D3DTSS_COLORARG2] = D3DTA_CURRENT;
            state->tss[s][D3DTSS_ALPHAOP]   = (s == 0) ? D3DTOP_SELECTARG1
                                                       : D3DTOP_DISABLE;
            state->tss[s][D3DTSS_ALPHAARG1] = D3DTA_TEXTURE;
            state->tss[s][D3DTSS_ALPHAARG2] = D3DTA_CURRENT;
        }
    }

    /* Default viewport */
    state->viewport.X = 0;
    state->viewport.Y = 0;
    state->viewport.Width = state->width;
    state->viewport.Height = state->height;
    state->viewport.MinZ = 0.0f;
    state->viewport.MaxZ = 1.0f;

    /* Identity matrices */
    for (int i = 0; i < MAX_TRANSFORMS; i++) {
        memset(&state->transforms[i], 0, sizeof(D3DMATRIX));
        state->transforms[i]._11 = 1.0f;
        state->transforms[i]._22 = 1.0f;
        state->transforms[i]._33 = 1.0f;
        state->transforms[i]._44 = 1.0f;
    }

    state->vertex_shader = 0;
    state->pixel_shader = 0;
    state->in_scene = FALSE;
}

/* ================================================================
 * IDirect3DDevice8 method implementations
 * ================================================================ */

static HRESULT __stdcall dev_QueryInterface(IDirect3DDevice8 *self, const IID *riid, void **ppv)
{
    (void)self; (void)riid; (void)ppv;
    return E_NOINTERFACE;
}

static ULONG __stdcall dev_AddRef(IDirect3DDevice8 *self)
{
    (void)self;
    return InterlockedIncrement(&g_device_state.ref_count);
}

static ULONG __stdcall dev_Release(IDirect3DDevice8 *self)
{
    (void)self;
    LONG ref = InterlockedDecrement(&g_device_state.ref_count);
    if (ref <= 0) {
        /* Cleanup subsystems first */
        up_ring_shutdown();
        if (g_nv2aff_ring_srv) { ID3D11ShaderResourceView_Release(g_nv2aff_ring_srv); g_nv2aff_ring_srv = NULL; }
        if (g_nv2aff_slot_ids) { ID3D11Buffer_Release(g_nv2aff_slot_ids); g_nv2aff_slot_ids = NULL; }
        g_nv2aff_raw = -1;
        if (g_nv2aff_ring) { ID3D11Buffer_Release(g_nv2aff_ring); g_nv2aff_ring = NULL; g_nv2aff_ring_off = 0; }
        g_nv2aff_ia_ring = NULL;
        d3d8_Nv2aFF_Shutdown();
        d3d8_vsh_shutdown();
        d3d8_combiners_shutdown();
        d3d8_states_shutdown();
        d3d8_shaders_shutdown();

        /* Cleanup D3D11 resources */
        D3D8DeviceState *s = &g_device_state;
        d3d11_release_guest_target(s);
        if (s->shared_tex || s->shared_km) {
            d3d11_release_shared_present(s);
        } else {
            if (s->swap_rtv) { ID3D11RenderTargetView_Release(s->swap_rtv); s->swap_rtv = NULL; }
            if (s->swap_chain) { IDXGISwapChain_Release(s->swap_chain); s->swap_chain = NULL; }
        }
        if (s->d3d11_context) { ID3D11DeviceContext_Release(s->d3d11_context); s->d3d11_context = NULL; }
        if (s->d3d11_device) { ID3D11Device_Release(s->d3d11_device); s->d3d11_device = NULL; }
        g_device_initialized = FALSE;
    }
    return (ULONG)ref;
}

static HRESULT __stdcall dev_GetDirect3D(IDirect3DDevice8 *self, IDirect3D8 **ppD3D8)
{
    (void)self; (void)ppD3D8;
    /* TODO: return the factory */
    return E_NOTIMPL;
}

static HRESULT __stdcall dev_GetDeviceCaps(IDirect3DDevice8 *self, void *pCaps)
{
    (void)self; (void)pCaps;
    /* TODO: fill with Xbox NV2A capabilities */
    return S_OK;
}

static HRESULT __stdcall dev_GetDisplayMode(IDirect3DDevice8 *self, void *pMode)
{
    (void)self; (void)pMode;
    return S_OK;
}

static HRESULT __stdcall dev_GetCreationParameters(IDirect3DDevice8 *self, void *pParams)
{
    (void)self; (void)pParams;
    return S_OK;
}

static HRESULT __stdcall dev_Reset(IDirect3DDevice8 *self, D3DPRESENT_PARAMETERS *pPP)
{
    (void)self; (void)pPP;
    /* TODO: resize swap chain */
    return S_OK;
}

static DWORD g_d3d_begin_count = 0;
static DWORD g_d3d_end_count = 0;
static DWORD g_d3d_clear_count = 0;
static DWORD g_d3d_draw_count = 0;
static DWORD g_d3d_settransform_count = 0;
static DWORD g_d3d_setrs_count = 0;
static DWORD g_d3d_settexture_count = 0;
static DWORD g_d3d_draw_off = 0, g_d3d_clear_def = 0, g_d3d_clear_off = 0;   /* DOA3 DIAG: target split */
static int g_off_active;

/* ================================================================
 * Present: guest frame -> window
 *
 * The guest renders into default_tex at its own size (640x480 for 4:3,
 * 854x480 for 16:9 -- see video_settings.h). Here it is scaled into the
 * window-sized swap chain at that aspect, centred, with black bars on
 * whichever sides the window has to spare, then the Esc overlay is drawn at
 * window resolution and the chain is flipped. All pipeline state touched here
 * is saved and restored, since the pgraph translator does not re-send state
 * it believes is still bound.
 * ================================================================ */
#include "../game/video_settings.h"
#include <d3dcompiler.h>
#pragma comment(lib, "d3dcompiler.lib")

static ID3D11VertexShader    *g_blit_vs;
static ID3D11PixelShader     *g_blit_ps;
static ID3D11SamplerState    *g_blit_smp;
static ID3D11RasterizerState *g_blit_rs;
static ID3D11Buffer          *g_blit_cb;
static int                    g_blit_cb_overscan = -1;
static int                    g_blit_failed;

static const char g_blit_hlsl[] =
    "Texture2D t : register(t0); SamplerState s : register(s0);\n"
    "cbuffer BlitCB : register(b0) { float2 uv_scale; float2 uv_bias; };\n"
    "struct V { float4 p : SV_Position; float2 uv : TEXCOORD0; };\n"
    "V vsmain(uint id : SV_VertexID) {\n"
    "  V o; float2 uv = float2((id << 1) & 2, id & 2);\n"
    "  o.p = float4(uv * float2(2, -2) + float2(-1, 1), 0, 1);\n"
    "  o.uv = uv * uv_scale + uv_bias;\n"
    "  return o;\n"
    "}\n"
    "float4 psmain(V i) : SV_Target { return float4(t.Sample(s, i.uv).rgb, 1); }\n"
    /* 1.0: the Xbox's gamma ramp (Options > Video > Regulator), applied the
     * way the video DAC does: each 8-bit channel indexes its own ramp. */
    "Texture2D<float4> lut : register(t1);\n"
    "float4 psgamma(V i) : SV_Target {\n"
    "  float3 c = saturate(t.Sample(s, i.uv).rgb) * 255.0 + 0.5;\n"
    "  return float4(lut.Load(int3(int(c.r), 0, 0)).r, lut.Load(int3(int(c.g), 0, 0)).g,\n"
    "                lut.Load(int3(int(c.b), 0, 0)).b, 1);\n"
    "}\n";

/* Gamma ramp (D3DDevice_SetGammaRamp, captured in recomp_manual.c). On the
 * Xbox it goes to the DAC palette at the next vblank and affects the whole
 * picture; here it is applied in the present blit. Identity: plain blit. */
static ID3D11PixelShader       *g_gamma_ps;
static ID3D11Texture2D         *g_gamma_tex;
static ID3D11ShaderResourceView *g_gamma_srv;
static unsigned char            g_gamma_ramp[768];
static volatile LONG            g_gamma_seq, g_gamma_applied = -1;
static int                      g_gamma_identity = 1;

void d3d8_gamma_set(const unsigned char ramp[768])
{
    memcpy(g_gamma_ramp, ramp, 768);
    InterlockedIncrement(&g_gamma_seq);
}

static ID3D11ShaderResourceView *gamma_lut(void)
{
    ID3D11Device *dev = g_device_state.d3d11_device;
    ID3D11DeviceContext *ctx = g_device_state.d3d11_context;
    LONG seq = g_gamma_seq;
    if (seq != g_gamma_applied) {
        unsigned char ramp[768], px[256 * 4];
        int i, identity = 1;
        memcpy(ramp, g_gamma_ramp, sizeof ramp);
        g_gamma_applied = seq;
        for (i = 0; i < 256; ++i) {
            px[i * 4 + 0] = ramp[i];
            px[i * 4 + 1] = ramp[256 + i];
            px[i * 4 + 2] = ramp[512 + i];
            px[i * 4 + 3] = 255;
            if (ramp[i] != i || ramp[256 + i] != i || ramp[512 + i] != i) identity = 0;
        }
        g_gamma_identity = identity;
        {   static unsigned s_logs;
            if (s_logs++ < 16)
                fprintf(stderr, "[GAMMA] ramp %s: R 0/64/128/192/255 = %u/%u/%u/%u/%u\n",
                        identity ? "identity" : "set", ramp[0], ramp[64], ramp[128], ramp[192], ramp[255]); }
        if (!identity && dev) {
            if (!g_gamma_tex) {
                D3D11_TEXTURE2D_DESC td;
                memset(&td, 0, sizeof td);
                td.Width = 256; td.Height = 1; td.MipLevels = 1; td.ArraySize = 1;
                td.Format = DXGI_FORMAT_R8G8B8A8_UNORM; td.SampleDesc.Count = 1;
                td.Usage = D3D11_USAGE_DEFAULT; td.BindFlags = D3D11_BIND_SHADER_RESOURCE;
                if (FAILED(ID3D11Device_CreateTexture2D(dev, &td, NULL, &g_gamma_tex)) ||
                    FAILED(ID3D11Device_CreateShaderResourceView(dev, (ID3D11Resource *)g_gamma_tex,
                                                                 NULL, &g_gamma_srv))) {
                    if (g_gamma_tex) { ID3D11Texture2D_Release(g_gamma_tex); g_gamma_tex = NULL; }
                    return NULL;
                }
            }
            ID3D11DeviceContext_UpdateSubresource(ctx, (ID3D11Resource *)g_gamma_tex, 0, NULL,
                                                  px, sizeof px, 0);
        }
    }
    return (!g_gamma_identity && g_gamma_ps) ? g_gamma_srv : NULL;
}

static int blit_init(void)
{
    ID3D11Device *dev = g_device_state.d3d11_device;
    ID3DBlob *vsb = NULL, *psb = NULL, *err = NULL;
    D3D11_SAMPLER_DESC sd;
    D3D11_RASTERIZER_DESC rd;
    if (g_blit_vs) return 1;
    if (g_blit_failed || !dev) return 0;
    g_blit_failed = 1;
    if (FAILED(D3DCompile(g_blit_hlsl, sizeof(g_blit_hlsl) - 1, "present_vs", NULL, NULL,
                          "vsmain", "vs_4_0", 0, 0, &vsb, &err)) ||
        FAILED(D3DCompile(g_blit_hlsl, sizeof(g_blit_hlsl) - 1, "present_ps", NULL, NULL,
                          "psmain", "ps_4_0", 0, 0, &psb, &err))) {
        return 0;
    }
    {   ID3DBlob *gb = NULL, *ge = NULL;
        if (SUCCEEDED(D3DCompile(g_blit_hlsl, sizeof(g_blit_hlsl) - 1, "present_gamma", NULL, NULL,
                                 "psgamma", "ps_4_0", 0, 0, &gb, &ge))) {
            ID3D11Device_CreatePixelShader(dev, ID3D10Blob_GetBufferPointer(gb),
                                           ID3D10Blob_GetBufferSize(gb), NULL, &g_gamma_ps);
            ID3D10Blob_Release(gb);
        } else fprintf(stderr, "[GAMMA] ramp shader did not compile; gamma stays off\n");
        if (ge) ID3D10Blob_Release(ge);
    }
    if (FAILED(ID3D11Device_CreateVertexShader(dev, ID3D10Blob_GetBufferPointer(vsb),
                                               ID3D10Blob_GetBufferSize(vsb), NULL, &g_blit_vs)) ||
        FAILED(ID3D11Device_CreatePixelShader(dev, ID3D10Blob_GetBufferPointer(psb),
                                              ID3D10Blob_GetBufferSize(psb), NULL, &g_blit_ps)))
        return 0;
    ID3D10Blob_Release(vsb);
    ID3D10Blob_Release(psb);

    memset(&sd, 0, sizeof(sd));
    sd.Filter = D3D11_FILTER_MIN_MAG_MIP_LINEAR;
    sd.AddressU = sd.AddressV = sd.AddressW = D3D11_TEXTURE_ADDRESS_CLAMP;
    sd.MaxLOD = D3D11_FLOAT32_MAX;
    if (FAILED(ID3D11Device_CreateSamplerState(dev, &sd, &g_blit_smp))) return 0;

    memset(&rd, 0, sizeof(rd));
    rd.FillMode = D3D11_FILL_SOLID;
    rd.CullMode = D3D11_CULL_NONE;
    rd.DepthClipEnable = TRUE;
    if (FAILED(ID3D11Device_CreateRasterizerState(dev, &rd, &g_blit_rs))) return 0;

    {
        D3D11_BUFFER_DESC bd;
        const float init_cb[4] = { 1.0f, 1.0f, 0.0f, 0.0f };
        D3D11_SUBRESOURCE_DATA init_data = { init_cb, 0, 0 };
        memset(&bd, 0, sizeof(bd));
        bd.ByteWidth = sizeof(init_cb);
        bd.Usage = D3D11_USAGE_DEFAULT;
        bd.BindFlags = D3D11_BIND_CONSTANT_BUFFER;
        if (FAILED(ID3D11Device_CreateBuffer(dev, &bd, &init_data, &g_blit_cb))) return 0;
        g_blit_cb_overscan = 0;
    }

    g_blit_failed = 0;
    return 1;
}

/* Follow the window: a mode switch or a drag-resize changes the client area,
 * and the chain must match it or DXGI stretches the whole buffer again. */
static void swap_resize_if_needed(void)
{
    D3D8DeviceState *s = &g_device_state;
    RECT rc;
    UINT w, h;
    HRESULT hr;
    if (!s->hwnd || !GetClientRect(s->hwnd, &rc)) return;
    w = (UINT)(rc.right - rc.left);
    h = (UINT)(rc.bottom - rc.top);
    if (!w || !h) return;                       /* minimised */
    if (w == s->swap_w && h == s->swap_h && s->swap_rtv) return;
    /* A previous startup/present path may still have the backbuffer bound.
     * Release that context reference before ResizeBuffers, then restore the
     * guest target so the compose step saves the expected scene state. */
    g_srv_bindings.valid = 0; /* Target hazards can unbind PS resources. */
    ID3D11DeviceContext_OMSetRenderTargets(s->d3d11_context, 0, NULL, NULL);
    if (s->shared_tex) {
        d3d11_release_shared_present(s);
        d3d11_create_shared_present(s, w, h);
    } else {
        if (s->swap_rtv) { ID3D11RenderTargetView_Release(s->swap_rtv); s->swap_rtv = NULL; }
        hr = IDXGISwapChain_ResizeBuffers(s->swap_chain, 0, w, h, DXGI_FORMAT_UNKNOWN, s->swap_flags);
        if (FAILED(hr)) {
        } else {
            s->swap_w = w;
            s->swap_h = h;
        }
        d3d11_create_swap_rtv(s);
    }
    d3d8_RestoreDefaultTarget();
}

/* The aspect or internal-resolution setting changed: rebuild the guest target
 * at the new size and tell the game. Runs right after a flip, so nothing is
 * mid-frame. */
static void d3d8_apply_target_size_change(void)
{
    D3D8DeviceState *s = &g_device_state;
    unsigned w, h;
    D3D11_VIEWPORT vp;
    video_guest_target_size(video_get_aspect(), &w, &h);
    /* Full and anamorphic 4:3 share dimensions but need different projections. */
    video_sync_guest_widescreen();
    if (w == s->width && h == s->height) return;

    g_srv_bindings.valid = 0; /* Target hazards can unbind PS resources. */
    ID3D11DeviceContext_OMSetRenderTargets(s->d3d11_context, 0, NULL, NULL);
    d3d11_release_guest_target(s);
    s->width = w;
    s->height = h;
    if (FAILED(d3d11_create_guest_target(s))) {
        return;
    }
    g_off_active = 0;
    s_target_w = s_target_h = 0;   /* rollback.197 */
    g_srv_bindings.valid = 0; /* Target hazards can unbind PS resources. */
    ID3D11DeviceContext_OMSetRenderTargets(s->d3d11_context, 1, &s->default_rtv, s->default_dsv);
    /* The translator draws in target pixels through a viewport that covers
     * the whole target (set once at CreateDevice), so it has to follow. */
    vp.TopLeftX = 0.0f; vp.TopLeftY = 0.0f;
    vp.Width = (FLOAT)w; vp.Height = (FLOAT)h;
    vp.MinDepth = 0.0f; vp.MaxDepth = 1.0f;
    ID3D11DeviceContext_RSSetViewports(s->d3d11_context, 1, &vp);
    s->viewport.X = 0; s->viewport.Y = 0;
    s->viewport.Width = w; s->viewport.Height = h;
    d3d8_ResetScissorRect();
}

static void d3d8_keep_prev_frame(void);
/* Finish the guest-visible framebuffer history without a window present,
 * message pump, screenshot request or host overlay during local replay. */
void d3d8_ReplayFrameComplete(void) { d3d8_keep_prev_frame(); }
static void d3d8_sync_target_flag(ID3D11RenderTargetView *rtv);
/* Show `src` (the guest frame, or with the asynchronous GPU thread one of
 * its finished-frame copies) in the window, with the overlay. `async`: the
 * render thread already kept the previous-frame copy for this frame. */
static HRESULT d3d8_compose_and_present_from(ID3D11Texture2D *src_tex, ID3D11ShaderResourceView *src_srv,
                                             int async)
{
    D3D8DeviceState *s = &g_device_state;
    ID3D11DeviceContext *ctx = s->d3d11_context;
    HRESULT hr;
    int shared_acquired = 0;
    if ((!s->swap_chain && !s->shared_tex) || !ctx) return E_FAIL;
    { extern void d3d8_screenshot_capture(ID3D11Texture2D *source);
      d3d8_screenshot_capture(src_tex); }
    if (!async) d3d8_keep_prev_frame();

    swap_resize_if_needed();
    if (s->shared_km)
        shared_acquired = SUCCEEDED(IDXGIKeyedMutex_AcquireSync(s->shared_km, 0, 500));
    if (s->swap_rtv && src_srv && blit_init() && (!s->shared_km || shared_acquired)) {
        ID3D11ShaderResourceView *scene_srv = combat_world_render(s->d3d11_device,
            ctx, src_tex, s->default_dsv);
        if (!scene_srv) scene_srv = src_srv;
        /* save */
        ID3D11InputLayout *il = NULL; D3D11_PRIMITIVE_TOPOLOGY topo;
        ID3D11VertexShader *vs = NULL; ID3D11PixelShader *ps = NULL;
        ID3D11Buffer *vs_cb = NULL;
        ID3D11ShaderResourceView *srv = NULL; ID3D11SamplerState *smp = NULL;
        ID3D11RasterizerState *rs = NULL; ID3D11BlendState *bs = NULL;
        FLOAT bf[4]; UINT bmask; ID3D11DepthStencilState *dss = NULL; UINT sref;
        ID3D11RenderTargetView *rtv = NULL; ID3D11DepthStencilView *dsv = NULL;
        D3D11_VIEWPORT vps[D3D11_VIEWPORT_AND_SCISSORRECT_OBJECT_COUNT_PER_PIPELINE];
        D3D11_RECT scs[D3D11_VIEWPORT_AND_SCISSORRECT_OBJECT_COUNT_PER_PIPELINE];
        UINT nvp = D3D11_VIEWPORT_AND_SCISSORRECT_OBJECT_COUNT_PER_PIPELINE;
        UINT nsc = D3D11_VIEWPORT_AND_SCISSORRECT_OBJECT_COUNT_PER_PIPELINE;
        const FLOAT black[4] = { 0.0f, 0.0f, 0.0f, 1.0f };
        D3D11_VIEWPORT vp;
        float dar = video_display_aspect(video_get_aspect());
        float sw = (float)s->swap_w, sh = (float)s->swap_h;

        ID3D11DeviceContext_IAGetInputLayout(ctx, &il);
        ID3D11DeviceContext_IAGetPrimitiveTopology(ctx, &topo);
        ID3D11DeviceContext_VSGetShader(ctx, &vs, NULL, NULL);
        ID3D11DeviceContext_VSGetConstantBuffers(ctx, 0, 1, &vs_cb);
        ID3D11DeviceContext_PSGetShader(ctx, &ps, NULL, NULL);
        ID3D11DeviceContext_PSGetShaderResources(ctx, 0, 1, &srv);
        ID3D11DeviceContext_PSGetSamplers(ctx, 0, 1, &smp);
        ID3D11DeviceContext_RSGetState(ctx, &rs);
        ID3D11DeviceContext_RSGetViewports(ctx, &nvp, vps);
        ID3D11DeviceContext_RSGetScissorRects(ctx, &nsc, scs);
        ID3D11DeviceContext_OMGetBlendState(ctx, &bs, bf, &bmask);
        ID3D11DeviceContext_OMGetDepthStencilState(ctx, &dss, &sref);
        ID3D11DeviceContext_OMGetRenderTargets(ctx, 1, &rtv, &dsv);

        /* guest frame, aspect-fitted and centred */
        if (sw / sh > dar) { vp.Height = sh; vp.Width = sh * dar; }
        else               { vp.Width = sw;  vp.Height = sw / dar; }
        vp.TopLeftX = (float)(int)((sw - vp.Width) * 0.5f);
        vp.TopLeftY = (float)(int)((sh - vp.Height) * 0.5f);
        vp.MinDepth = 0.0f; vp.MaxDepth = 1.0f;

        g_srv_bindings.valid = 0; /* Target hazards can unbind PS resources. */
        ID3D11DeviceContext_OMSetRenderTargets(ctx, 1, &s->swap_rtv, NULL);
        ID3D11DeviceContext_ClearRenderTargetView(ctx, s->swap_rtv, black);
        ID3D11DeviceContext_RSSetViewports(ctx, 1, &vp);
        ID3D11DeviceContext_RSSetState(ctx, g_blit_rs);
        ID3D11DeviceContext_OMSetBlendState(ctx, NULL, NULL, 0xFFFFFFFFu);
        ID3D11DeviceContext_OMSetDepthStencilState(ctx, NULL, 0);
        ID3D11DeviceContext_IASetInputLayout(ctx, NULL);
        ID3D11DeviceContext_IASetPrimitiveTopology(ctx, D3D11_PRIMITIVE_TOPOLOGY_TRIANGLELIST);
        ID3D11DeviceContext_VSSetShader(ctx, g_blit_vs, NULL, 0);
        {
            int ov = video_get_overscan();
            if (ov != g_blit_cb_overscan) {
                float inset = (float)ov * 0.0025f;   /* ov: half-percent steps of total zoom */
                float scale = 1.0f - 2.0f * inset;
                float cb[4] = { scale, scale, inset, inset };
                ID3D11DeviceContext_UpdateSubresource(ctx, (ID3D11Resource *)g_blit_cb, 0, NULL, cb, 0, 0);
                g_blit_cb_overscan = ov;
            }
            ID3D11DeviceContext_VSSetConstantBuffers(ctx, 0, 1, &g_blit_cb);
        }
        {   ID3D11ShaderResourceView *lut = gamma_lut();
            ID3D11DeviceContext_PSSetShader(ctx, lut ? g_gamma_ps : g_blit_ps, NULL, 0);
            ID3D11DeviceContext_PSSetShaderResources(ctx, 0, 1, &scene_srv);
            if (lut) ID3D11DeviceContext_PSSetShaderResources(ctx, 1, 1, &lut);
            ID3D11DeviceContext_PSSetSamplers(ctx, 0, 1, &g_blit_smp);
            ID3D11DeviceContext_Draw(ctx, 3, 0);
            {   /* unbind the guest texture before it is a render target again */
                ID3D11ShaderResourceView *none[2] = { NULL, NULL };
                ID3D11DeviceContext_PSSetShaderResources(ctx, 0, lut ? 2 : 1, none);
            }
        }

        /* Overlay last, at window resolution. It draws nothing at all unless
         * the user has opened it, so a normal frame costs one predicate. */
        doa3_ui_render();

        /* restore */
        ID3D11DeviceContext_IASetInputLayout(ctx, il);
        ID3D11DeviceContext_IASetPrimitiveTopology(ctx, topo);
        ID3D11DeviceContext_VSSetShader(ctx, vs, NULL, 0);
        ID3D11DeviceContext_VSSetConstantBuffers(ctx, 0, 1, &vs_cb);
        ID3D11DeviceContext_PSSetShader(ctx, ps, NULL, 0);
        ID3D11DeviceContext_PSSetShaderResources(ctx, 0, 1, &srv);
        ID3D11DeviceContext_PSSetSamplers(ctx, 0, 1, &smp);
        ID3D11DeviceContext_RSSetState(ctx, rs);
        ID3D11DeviceContext_RSSetViewports(ctx, nvp, vps);
        ID3D11DeviceContext_RSSetScissorRects(ctx, nsc, scs);
        ID3D11DeviceContext_OMSetBlendState(ctx, bs, bf, bmask);
        ID3D11DeviceContext_OMSetDepthStencilState(ctx, dss, sref);
        g_srv_bindings.valid = 0; /* Target hazards can unbind PS resources. */
        ID3D11DeviceContext_OMSetRenderTargets(ctx, 1, &rtv, dsv);
        d3d8_sync_target_flag(rtv);
        if (il)  ID3D11InputLayout_Release(il);
        if (vs)  ID3D11VertexShader_Release(vs);
        if (vs_cb) ID3D11Buffer_Release(vs_cb);
        if (ps)  ID3D11PixelShader_Release(ps);
        if (srv) ID3D11ShaderResourceView_Release(srv);
        if (smp) ID3D11SamplerState_Release(smp);
        if (rs)  ID3D11RasterizerState_Release(rs);
        if (bs)  ID3D11BlendState_Release(bs);
        if (dss) ID3D11DepthStencilState_Release(dss);
        if (rtv) ID3D11RenderTargetView_Release(rtv);
        if (dsv) ID3D11DepthStencilView_Release(dsv);
        /* The blit, the overlay and the combat view bound their own state;
         * the restore above put the old objects back, but the constant
         * buffer slots and samplers are not part of it. */
        d3d8_BindInvalidate();
    }

    if (s->shared_km) {
        if (shared_acquired) {
            LONGLONG present_begin = doa3_perf_begin();
            IDXGIKeyedMutex_ReleaseSync(s->shared_km, 1);
            hr = doa3_host_present_frame() ? S_OK : E_FAIL;
            doa3_perf_end("DXGI Present", present_begin);
        } else {
            hr = E_FAIL;
        }
    } else {
        hr = d3d8_present_swap_chain(s->swap_chain, s->swap_flags);
    }
    d3d8_apply_target_size_change();
    return hr;
}

static HRESULT d3d8_compose_and_present(void)
{
    return d3d8_compose_and_present_from(g_device_state.default_tex, g_device_state.default_srv, 0);
}


/* Online play: while the game thread waits for the other player's input it
 * redraws the last guest frame with the overlay on top, so the window and
 * the Esc menu stay live during the wait. */
HRESULT d3d8_PresentHold(void)
{
    return d3d8_compose_and_present();
}

static HRESULT __stdcall dev_Present(IDirect3DDevice8 *self, const RECT *src, const RECT *dst, HWND hWnd, void *pDirty)
{
    static DWORD frame_count = 0;
    static DWORD last_tick = 0;
    (void)self; (void)src; (void)dst; (void)hWnd; (void)pDirty;

    frame_count++;
    DWORD now = GetTickCount();
    if (last_tick == 0) last_tick = now;
    if (now - last_tick >= 2000) {
        g_d3d_draw_off = g_d3d_clear_def = g_d3d_clear_off = 0;
        g_flip_guest = g_flip_host = g_flip_blocked = 0;
        frame_count = 0;
        g_d3d_begin_count = g_d3d_end_count = 0;
        g_d3d_clear_count = g_d3d_draw_count = 0;
        g_d3d_settransform_count = g_d3d_setrs_count = 0;
        g_d3d_settexture_count = 0;
        last_tick = now;
    }

    /* Pump Windows messages: the game's internal main loop drives rendering,
     * so our external message pump never runs. Process messages here to keep
     * the window responsive and handle input. */
    MSG msg;
    while (PeekMessageA(&msg, NULL, 0, 0, PM_REMOVE)) {
        if (msg.message == WM_QUIT) {
            extern void netplay_shutdown(void);
            netplay_shutdown();
            { extern void update_install_on_quit(void); update_install_on_quit();   /* 2.1.0.86: a downloaded update */ }
            ExitProcess(0);
        }
        if (!doa3_host_presents()) TranslateMessage(&msg);
        DispatchMessageA(&msg);
    }

    /* While the intro movie is playing the host presenter owns the swap
     * chain (movie_present.c). The game runs its own frame loop underneath
     * and calls Present every frame; flipping its back buffer here shows a
     * frame the movie never wrote, which is the flicker. Count it and drop
     * it until the presenter hands the screen over. */
    {
        extern int doa3_movie_host_owns_screen(void);
        extern int doa3_movie_composite_present(void);
        extern void doa3_movie_after_guest_present(void);
        if (doa3_movie_host_owns_screen()) {
            HRESULT hr;
            if (!doa3_movie_composite_present()) {
                g_flip_blocked++;
                return S_OK;
            }
            /* The guest frame is the movie frame with the game's own 2D on
             * top (the fade to black when the attract movie is skipped):
             * present it, then put the clean movie frame back for the next
             * guest frame so overlays do not accumulate. */
            g_flip_guest++;
            hr = d3d8_compose_and_present();
            doa3_movie_after_guest_present();
            return hr;
        }
    }
    g_flip_guest++;
    /* The overlay is drawn by the compose step, onto the window-sized frame. */
    return d3d8_compose_and_present();
}

static HRESULT __stdcall dev_GetBackBuffer(IDirect3DDevice8 *self, INT iBackBuffer, DWORD Type, IDirect3DSurface8 **ppSurface)
{
    (void)self; (void)iBackBuffer; (void)Type; (void)ppSurface;
    /* TODO: wrap back buffer as D3D8 surface */
    return E_NOTIMPL;
}

static HRESULT __stdcall dev_BeginScene(IDirect3DDevice8 *self)
{
    (void)self;
    g_device_state.in_scene = TRUE;
    g_d3d_begin_count++;
    return S_OK;
}

static HRESULT __stdcall dev_EndScene(IDirect3DDevice8 *self)
{
    (void)self;
    g_device_state.in_scene = FALSE;
    g_d3d_end_count++;
    return S_OK;
}

/* DOA3: offscreen colour target for the guest's render-to-texture passes.
 *
 * The guest D3D switches its colour surface every frame (a 256x256 texture
 * for a reflection/shadow pass, then the back buffer); the pgraph translator
 * follows NV097_SET_SURFACE_COLOR_OFFSET and asks for an offscreen target
 * of the surface-clip size while a non-backbuffer surface is bound. Until
 * this existed every such pass -- including its clear -- landed on the swap
 * chain and wiped the scene drawn just before it. */
/* DOA3: one host colour target PER GUEST OFFSCREEN SURFACE.
 *
 * There used to be a single g_off_tex shared by every render-to-texture pass,
 * and nv_apply_draw_state bound it to any draw whose texture offset matched
 * whichever surface the game had rendered into MOST RECENTLY.
 * DOA3 uses four of these (0x01728980 is the floor's reflection; the attract
 * sequence adds 0x01847680, 0x019D8F80 and 0x03D25000), so a fullscreen quad
 * sampling its own captured frame at 0x03D25000 was handed the reflection
 * pass instead and rasterised the stage -- palm fronds and all -- across the
 * whole screen, randomly, for the rest of the attract loop.
 *
 * Key each target by the guest colour offset that owns it, so a pass renders
 * into its own texture and a later draw samples back exactly that one. */
/* Slots are reused least-recently-used first (0.0.146). The table used to
 * hold 8 targets for the whole session and, once full, put every new surface
 * into the last slot: stale targets from earlier stages and cutscenes stayed
 * forever, and a scene that renders into two new surfaces in one frame had
 * both share slot 7, each wiping the other. After an hour of Story mode
 * Zack's first cutscene (vs Gen Fu) composed its frame from a target that
 * had just been thrown away and came out black from start to finish; after a
 * fresh launch it was fine. */
#define OFFRT_N 16
typedef struct {
    uint32_t key;                       /* guest SET_SURFACE_COLOR_OFFSET */
    uint32_t last_use;                  /* g_offrt_clock at the last render or sample */
    unsigned rendered_frame;            /* presented-frame count when last rendered into */
    ID3D11Texture2D           *tex;
    ID3D11RenderTargetView    *rtv;
    ID3D11Texture2D           *depth;
    ID3D11DepthStencilView    *dsv;
    ID3D11ShaderResourceView  *srv;
    UINT w, h;
} OffRT;
static OffRT g_offrt[OFFRT_N];
static int   g_off_cur = -1;            /* slot currently bound for rendering */
static uint32_t g_offrt_clock;          /* bumped on every render into / sample of a target */

static ID3D11RenderTargetView *cur_rtv(void)
{
    return (g_off_active && g_off_cur >= 0) ? g_offrt[g_off_cur].rtv
                                            : g_device_state.default_rtv;
}
static ID3D11DepthStencilView *cur_dsv(void)
{
    return (g_off_active && g_off_cur >= 0) ? g_offrt[g_off_cur].dsv
                                            : g_device_state.default_dsv;
}

static void offrt_free(OffRT *s)
{
    if (s->srv)   { ID3D11ShaderResourceView_Release(s->srv);   s->srv = NULL; }
    if (s->rtv)   { ID3D11RenderTargetView_Release(s->rtv);     s->rtv = NULL; }
    if (s->tex)   { ID3D11Texture2D_Release(s->tex);            s->tex = NULL; }
    if (s->dsv)   { ID3D11DepthStencilView_Release(s->dsv);     s->dsv = NULL; }
    if (s->depth) { ID3D11Texture2D_Release(s->depth);          s->depth = NULL; }
}

/* Slot for `key`, creating or resizing its textures as needed. */
static int offrt_slot(uint32_t key, UINT w, UINT h)
{
    ID3D11Device *dev = g_device_state.d3d11_device;
    int i, slot = -1;
    for (i = 0; i < OFFRT_N; i++)
        if (g_offrt[i].tex && g_offrt[i].key == key) { slot = i; break; }
    if (slot < 0)
        for (i = 0; i < OFFRT_N; i++)
            if (!g_offrt[i].tex) { slot = i; break; }
    if (slot < 0) {
        /* Full: replace the target used least recently (never the one bound
         * for rendering right now). */
        static unsigned s_logged;
        for (i = 0; i < OFFRT_N; i++) {
            if (i == g_off_cur && g_off_active) continue;
            if (slot < 0 || (int32_t)(g_offrt[i].last_use - g_offrt[slot].last_use) < 0) slot = i;
        }
        if (slot < 0) return -1;
        if (s_logged < 100) {
            s_logged++;
            fprintf(stderr, "[RTT] host targets full: surface %08X replaces %08X (%ux%u, last used %u uses ago)\n",
                    key, g_offrt[slot].key, g_offrt[slot].w, g_offrt[slot].h,
                    (unsigned)(g_offrt_clock - g_offrt[slot].last_use));
        }
        offrt_free(&g_offrt[slot]);
    }
    if (!g_offrt[slot].rtv || g_offrt[slot].w != w || g_offrt[slot].h != h) {
        D3D11_TEXTURE2D_DESC td; HRESULT hr;
        offrt_free(&g_offrt[slot]);
        memset(&td, 0, sizeof td);
        td.Width = w; td.Height = h; td.MipLevels = 1; td.ArraySize = 1;
        td.Format = DXGI_FORMAT_B8G8R8A8_UNORM; td.SampleDesc.Count = 1;
        td.Usage = D3D11_USAGE_DEFAULT;
        td.BindFlags = D3D11_BIND_RENDER_TARGET | D3D11_BIND_SHADER_RESOURCE;
        hr = ID3D11Device_CreateTexture2D(dev, &td, NULL, &g_offrt[slot].tex);
        if (FAILED(hr)) return -1;
        hr = ID3D11Device_CreateRenderTargetView(dev,
                (ID3D11Resource *)g_offrt[slot].tex, NULL, &g_offrt[slot].rtv);
        if (FAILED(hr)) { offrt_free(&g_offrt[slot]); return -1; }
        td.Format = DXGI_FORMAT_D24_UNORM_S8_UINT;
        td.BindFlags = D3D11_BIND_DEPTH_STENCIL;
        hr = ID3D11Device_CreateTexture2D(dev, &td, NULL, &g_offrt[slot].depth);
        if (SUCCEEDED(hr))
            ID3D11Device_CreateDepthStencilView(dev,
                (ID3D11Resource *)g_offrt[slot].depth, NULL, &g_offrt[slot].dsv);
        g_offrt[slot].w = w; g_offrt[slot].h = h;
        {   static unsigned s_made;   /* rollback.188: which size each pass got */
            if (s_made < 40) {
                s_made++;
                fprintf(stderr, "[RTT] host target for surface %08X: %ux%u\n", key, w, h);
            }
        }
    }
    g_offrt[slot].key = key;
    g_offrt[slot].last_use = ++g_offrt_clock;
    return slot;
}

/* 2026-12-23 (the user's rule): every offscreen buffer and screen pass is its
 * Xbox size times the Reflection resolution setting, whatever its width: the
 * guest's render targets (nv_sync_render_target), DOA2U's shimmer and bloom
 * (d3d8_post_glow.c). Until then a target 512 or more wide took the back
 * buffer's size. The frame itself and the copies of it (g_fbcopy,
 * g_prevframe: the Xbox's flip buffers) follow Internal resolution. */
void d3d8_OffscreenScaledSize(UINT *w, UINT *h)
{
    UINT sc = (UINT)video_get_reflection_scale();
    while (sc > 1 && (*w * sc > 4096 || *h * sc > 4096)) sc >>= 1;
    if (sc > 1) { *w *= sc; *h *= sc; }
}

int d3d8_SetOffscreenTarget(uint32_t key, UINT w, UINT h)
{
    int slot;
    if (!g_device_state.d3d11_device || !w || !h) return 0;
    slot = offrt_slot(key, w, h);
    if (slot < 0) return 0;
    g_srv_bindings.valid = 0; /* Target hazards can unbind PS resources. */
    ID3D11DeviceContext_OMSetRenderTargets(g_device_state.d3d11_context, 1,
                                           &g_offrt[slot].rtv, g_offrt[slot].dsv);
    {   /* The translator maps the guest surface onto -1..1 NDC, so the
         * viewport has to be this target's own size. Left at the back
         * buffer's, a 256x512 target (the beach's palm-shadow surface) got
         * only a stretched corner of the silhouette, and the sand showed
         * that crop as random black shapes. */
        D3D11_VIEWPORT vp;
        vp.TopLeftX = 0.0f; vp.TopLeftY = 0.0f;
        vp.Width = (FLOAT)w; vp.Height = (FLOAT)h;
        vp.MinDepth = 0.0f; vp.MaxDepth = 1.0f;
        ID3D11DeviceContext_RSSetViewports(g_device_state.d3d11_context, 1, &vp);
    }
    s_target_w = w; s_target_h = h;   /* rollback.197: and the scissor */
    d3d8_ResetScissorRect();
    {   extern unsigned g_doa3_frames_presented;
        g_offrt[slot].rendered_frame = g_doa3_frames_presented; }
    g_off_cur = slot;
    g_off_active = 1;
    g_mask_rtv_bound = 0;
    return 1;
}

/* Frames since the host target for `key` was last rendered into, or -1 if
 * there is none (diagnostics: a stale target substituted for a texture). */
int d3d8_OffscreenTextureAge(uint32_t key)
{
    extern unsigned g_doa3_frames_presented;
    int i;
    for (i = 0; i < OFFRT_N; i++)
        if (g_offrt[i].tex && g_offrt[i].key == key)
            return (int)(g_doa3_frames_presented - g_offrt[i].rendered_frame);
    return -1;
}

void d3d8_RestoreDefaultTarget(void)
{
    if (!g_device_state.d3d11_context) return;
    g_srv_bindings.valid = 0; /* Target hazards can unbind PS resources. */
    ID3D11DeviceContext_OMSetRenderTargets(g_device_state.d3d11_context, 1,
                                            &g_device_state.default_rtv, g_device_state.default_dsv);
    {   /* back to the guest frame's viewport (see d3d8_SetOffscreenTarget) */
        D3D11_VIEWPORT vp;
        vp.TopLeftX = 0.0f; vp.TopLeftY = 0.0f;
        vp.Width = (FLOAT)g_device_state.width; vp.Height = (FLOAT)g_device_state.height;
        vp.MinDepth = 0.0f; vp.MaxDepth = 1.0f;
        ID3D11DeviceContext_RSSetViewports(g_device_state.d3d11_context, 1, &vp);
    }
    s_target_w = s_target_h = 0;   /* rollback.197: the back buffer's */
    d3d8_ResetScissorRect();
    g_off_active = 0;
    g_mask_rtv_bound = 0;
}

void d3d8_SetFighterMaskValue(float v) { g_fighter_mask_val = v; }
float d3d8_GetFighterMaskValue(void) { return g_fighter_mask_val; }

void d3d8_ClearFighterMask(void)
{
    static const FLOAT zero[4] = { 0.0f, 0.0f, 0.0f, 0.0f };
    if (g_device_state.d3d11_context && g_device_state.fighter_mask_rtv)
        ID3D11DeviceContext_ClearRenderTargetView(g_device_state.d3d11_context,
                                                  g_device_state.fighter_mask_rtv, zero);
}

ID3D11ShaderResourceView *d3d8_GetFighterMaskSRV(void)
{
    return g_device_state.fighter_mask_srv;
}

void d3d8_SyncFighterMaskTarget(void)
{
    int want = !g_off_active && (dip_get(DIP_2U_BLOOM) == DIP_2U_BLOOM_STAGE);
    if (g_mask_epoch == g_d3d8_bind_epoch && want == g_mask_rtv_bound) return;
    if (g_off_active || !g_device_state.d3d11_context || !g_device_state.default_rtv) {
        g_mask_rtv_bound = 0;
        g_mask_epoch = g_d3d8_bind_epoch;
        return;
    }
    if (want && d3d11_ensure_fighter_mask(&g_device_state)) {
        ID3D11RenderTargetView *rtvs[2] = { g_device_state.default_rtv, g_device_state.fighter_mask_rtv };
        ID3D11DeviceContext_OMSetRenderTargets(g_device_state.d3d11_context, 2, rtvs, g_device_state.default_dsv);
        g_mask_rtv_bound = 1;
    } else {
        ID3D11DeviceContext_OMSetRenderTargets(g_device_state.d3d11_context, 1,
                                               &g_device_state.default_rtv, g_device_state.default_dsv);
        g_mask_rtv_bound = 0;
    }
    g_mask_epoch = g_d3d8_bind_epoch;
}

int d3d8_OffscreenTargetActive(void) { return g_off_active; }

/* Keep g_off_active / g_off_cur in step with the target actually bound
 * after code outside the translator rebinds one (0.0.177; see doa3_ui.cpp). */
static void d3d8_sync_target_flag(ID3D11RenderTargetView *rtv)
{
    int i;
    if (!rtv) return;
    if (rtv == g_device_state.default_rtv) { g_off_active = 0; s_target_w = s_target_h = 0; return; }
    for (i = 0; i < OFFRT_N; i++)
        if (g_offrt[i].rtv == rtv) {
            g_off_active = 1; g_off_cur = i;
            s_target_w = g_offrt[i].w; s_target_h = g_offrt[i].h;   /* rollback.197 */
            return;
        }
}

/* DOA3: sample the offscreen target from a later draw (the reflective floor
 * binds the reflection surface as its texture). The texture is created with
 * BIND_SHADER_RESOURCE above; the view is made on first use and dropped when
 * the target is recreated. Refuses while the target is still bound for
 * rendering, which D3D11 would silently unbind. */
/* Is there a host target for this guest surface, ready to be sampled? */
int d3d8_HasOffscreenTexture(uint32_t key)
{
    int i;
    for (i = 0; i < OFFRT_N; i++)
        if (g_offrt[i].tex && g_offrt[i].key == key)
            return !(g_off_active && g_off_cur == i);
    return 0;
}

int d3d8_BindOffscreenTexture(uint32_t key, UINT stage)
{
    int i, slot = -1;
    if (!g_device_state.d3d11_device) return 0;
    for (i = 0; i < OFFRT_N; i++)
        if (g_offrt[i].tex && g_offrt[i].key == key) { slot = i; break; }
    if (slot < 0) return 0;
    g_offrt[slot].last_use = ++g_offrt_clock;
    /* Refuse while this very target is still bound for rendering: D3D11 would
     * silently unbind it and the draw would sample nothing. */
    if (g_off_active && g_off_cur == slot) return 0;
    if (!g_offrt[slot].srv) {
        if (FAILED(ID3D11Device_CreateShaderResourceView(g_device_state.d3d11_device,
                (ID3D11Resource *)g_offrt[slot].tex, NULL, &g_offrt[slot].srv)))
            { g_offrt[slot].srv = NULL; return 0; }
    }
    d3d8_srv_bind(&g_srv_bindings, g_device_state.d3d11_context,
                 g_d3d8_bind_epoch, stage, g_offrt[slot].srv);
    return 1;
}

/* A draw that samples the frame buffer it is rendering into. The Omega
 * boss fight runs a fullscreen effect whose stage-0 texture is the colour
 * surface itself (0xEE8000): on the console that memory holds the scene
 * just drawn, here the scene lives in default_tex and the guest memory is
 * never written, so the quad sampled blank memory and covered the whole
 * fight in black (only the one-pixel border it does not cover showed the
 * stage). Bind a copy of the host frame as it is at this draw -- a copy,
 * because D3D11 cannot sample the render target that is bound. */
typedef struct { ID3D11Texture2D *tex; ID3D11ShaderResourceView *srv; UINT w, h; } FbCopy;
static FbCopy g_fbcopy;      /* the current frame as of the sampling draw */
static FbCopy g_prevframe;   /* the last presented frame */
static int    g_prevframe_valid;

static int fbcopy_ensure(FbCopy *c)
{
    D3D11_TEXTURE2D_DESC td;
    ID3D11Texture2D *src = g_device_state.default_tex;
    if (!g_device_state.d3d11_device || !src) return 0;
    ID3D11Texture2D_GetDesc(src, &td);
    if (c->tex && c->w == td.Width && c->h == td.Height) return 1;
    if (c->srv) { ID3D11ShaderResourceView_Release(c->srv); c->srv = NULL; }
    if (c->tex) { ID3D11Texture2D_Release(c->tex); c->tex = NULL; }
    td.BindFlags = D3D11_BIND_SHADER_RESOURCE;
    td.Usage = D3D11_USAGE_DEFAULT;
    td.CPUAccessFlags = 0;
    td.MiscFlags = 0;
    if (FAILED(ID3D11Device_CreateTexture2D(g_device_state.d3d11_device, &td, NULL, &c->tex)))
        { c->tex = NULL; return 0; }
    if (FAILED(ID3D11Device_CreateShaderResourceView(g_device_state.d3d11_device,
            (ID3D11Resource *)c->tex, NULL, &c->srv))) {
        ID3D11Texture2D_Release(c->tex); c->tex = NULL; c->srv = NULL;
        return 0;
    }
    c->w = td.Width; c->h = td.Height;
    if (c == &g_prevframe) g_prevframe_valid = 0;
    return 1;
}

int d3d8_BindFramebufferCopy(UINT stage)
{
    if (!fbcopy_ensure(&g_fbcopy)) return 0;   /* copying is fine with or without default_tex bound */
    ID3D11DeviceContext_CopyResource(g_device_state.d3d11_context,
                                     (ID3D11Resource *)g_fbcopy.tex,
                                     (ID3D11Resource *)g_device_state.default_tex);
    d3d8_srv_bind(&g_srv_bindings, g_device_state.d3d11_context,
                 g_d3d8_bind_epoch, stage, g_fbcopy.srv);
    return 1;
}

/* The flip buffer the game is NOT drawing into holds the frame on screen,
 * i.e. the last one presented. Omega's after-image effect blends exactly
 * that over the new frame (it samples the other flip buffer: 0xEE8000 while
 * rendering into 0x1050000, and vice versa), so keep a copy of each
 * presented frame even while the effect is idle: a later Sparring reset
 * must not reuse the image saved by an earlier transition. Before the first copy exists
 * the current frame stands in for it. */
int d3d8_BindPrevFrame(UINT stage)
{
    /* also while an offscreen target is bound: the effect renders its after-image buffer from the frame on screen */
    if (!g_prevframe_valid) return d3d8_BindFramebufferCopy(stage);
    d3d8_srv_bind(&g_srv_bindings, g_device_state.d3d11_context,
                 g_d3d8_bind_epoch, stage, g_prevframe.srv);
    return 1;
}

/* Keep the completed guest frame, including its own blur pass. The Xbox
 * samples the displayed flip buffer, so its accumulated after-images must
 * feed the next frame. Replacing history at the first 2D draw both sampled
 * the current scene too early and discarded the accumulated blur. Omega's
 * entrance needs that feedback (also visible on guest HUD/text in reference
 * footage). Host UI is excluded by the caller, which runs this once per
 * native frame before host composition.
 * Keep updating during inactivity so later crossfades use a fresh image. */
static void d3d8_keep_prev_frame(void)
{
    d3d8_post_glow_frame_end();   /* a frame without the stage glow lets its targets go */
    d3d8_ClearFighterMask();
    if (!fbcopy_ensure(&g_prevframe)) return;
    ID3D11DeviceContext_CopyResource(g_device_state.d3d11_context,
                                     (ID3D11Resource *)g_prevframe.tex,
                                     (ID3D11Resource *)g_device_state.default_tex);
    g_prevframe_valid = 1;
}

#include "d3d8_render_checkpoint.inc"
#include "d3d8_pipeline_checkpoint.inc"

static HRESULT __stdcall dev_Clear(IDirect3DDevice8 *self, DWORD Count, const D3DRECT *pRects, DWORD Flags, D3DCOLOR Color, float Z, DWORD Stencil)
{
    (void)self; (void)Count; (void)pRects; (void)Stencil;
    g_d3d_clear_count++; if (g_off_active) g_d3d_clear_off++; else g_d3d_clear_def++;

    /* While the intro movie is playing, movie_present.c owns the screen.
     *
     * Sofdec writes movie frames straight into the Xbox front-buffer pair
     * rather than calling Present, so the host presenter is the only thing
     * putting the movie on our swap chain. The game still runs its own frame
     * loop underneath, and once D3DDevice_SetRenderTarget started working the
     * guest clear finally reached the swap chain and wiped the movie frame --
     * the background flickered away on every guest present while the overlay
     * the game draws on top survived. Hold the clear back until the presenter
     * hands the screen over, the same way the pgraph translator already holds
     * back guest geometry.
     *
     * The rationale above was written when the hold-back was added to the
     * pgraph translator; the clear itself was never actually gated, so once
     * SetRenderTarget started working the movie flickered on every guest
     * frame. Gate it on the same predicate the translator uses. */
    {
        extern int doa3_movie_host_owns_screen(void);
        if (doa3_movie_host_owns_screen())
            Flags &= ~(DWORD)D3DCLEAR_TARGET;
    }
    if (Flags & D3DCLEAR_TARGET) {
        float clear_color[4] = {
            ((Color >> 16) & 0xFF) / 255.0f,  /* R */
            ((Color >>  8) & 0xFF) / 255.0f,  /* G */
            ((Color >>  0) & 0xFF) / 255.0f,  /* B */
            ((Color >> 24) & 0xFF) / 255.0f,  /* A */
        };
        ID3D11DeviceContext_ClearRenderTargetView(g_device_state.d3d11_context,
                                                   cur_rtv(),
                                                   clear_color);
    }

    if (Flags & (D3DCLEAR_ZBUFFER | D3DCLEAR_STENCIL)) {
        UINT clear_flags = 0;
        if (Flags & D3DCLEAR_ZBUFFER) clear_flags |= D3D11_CLEAR_DEPTH;
        if (Flags & D3DCLEAR_STENCIL) clear_flags |= D3D11_CLEAR_STENCIL;

        if (cur_dsv())
            ID3D11DeviceContext_ClearDepthStencilView(g_device_state.d3d11_context,
                                                    cur_dsv(),
                                                    clear_flags, Z, (UINT8)Stencil);
    }

    if (!g_off_active && (Flags & (D3DCLEAR_TARGET | D3DCLEAR_ZBUFFER)))
        d3d8_ClearFighterMask();

    return S_OK;
}

static HRESULT __stdcall dev_SetTransform(IDirect3DDevice8 *self, D3DTRANSFORMSTATETYPE State, const D3DMATRIX *pMatrix)
{
    (void)self;
    g_d3d_settransform_count++;
    if ((DWORD)State < MAX_TRANSFORMS && pMatrix) {
        g_device_state.transforms[(DWORD)State] = *pMatrix;
    }
    return S_OK;
}

static HRESULT __stdcall dev_GetTransform(IDirect3DDevice8 *self, D3DTRANSFORMSTATETYPE State, D3DMATRIX *pMatrix)
{
    (void)self;
    if ((DWORD)State < MAX_TRANSFORMS && pMatrix) {
        *pMatrix = g_device_state.transforms[(DWORD)State];
    }
    return S_OK;
}

static HRESULT __stdcall dev_SetRenderState(IDirect3DDevice8 *self, D3DRENDERSTATETYPE State, DWORD Value)
{
    (void)self;
    g_d3d_setrs_count++;
    if ((DWORD)State < MAX_RENDER_STATES) {
        g_device_state.render_states[(DWORD)State] = Value;
    }
    /* Mark combiner state dirty if any PS register combiner state changed */
    if ((DWORD)State >= D3DRS_PSALPHAINPUTS0 && (DWORD)State <= D3DRS_PSINPUTTEXTURE) {
        d3d8_combiners_mark_dirty();
    }
    return S_OK;
}

static HRESULT __stdcall dev_GetRenderState(IDirect3DDevice8 *self, D3DRENDERSTATETYPE State, DWORD *pValue)
{
    (void)self;
    if ((DWORD)State < MAX_RENDER_STATES && pValue) {
        *pValue = g_device_state.render_states[(DWORD)State];
    }
    return S_OK;
}

static HRESULT __stdcall dev_SetTextureStageState(IDirect3DDevice8 *self, DWORD Stage, D3DTEXTURESTAGESTATETYPE Type, DWORD Value)
{
    (void)self;
    if (Stage < MAX_TEXTURE_STAGES && (DWORD)Type < MAX_TSS_STATES) {
        g_device_state.tss[Stage][(DWORD)Type] = Value;
    }
    return S_OK;
}

static HRESULT __stdcall dev_GetTextureStageState(IDirect3DDevice8 *self, DWORD Stage, D3DTEXTURESTAGESTATETYPE Type, DWORD *pValue)
{
    (void)self;
    if (Stage < MAX_TEXTURE_STAGES && (DWORD)Type < MAX_TSS_STATES && pValue) {
        *pValue = g_device_state.tss[Stage][(DWORD)Type];
    }
    return S_OK;
}


static HRESULT __stdcall dev_SetTexture(IDirect3DDevice8 *self, DWORD Stage, IDirect3DBaseTexture8 *pTexture)
{
    (void)self;
    g_d3d_settexture_count++;
    if (Stage >= 4) return E_INVALIDARG;
    g_cur_textures[Stage] = pTexture;

    /* Bind SRV to pixel shader */
    if (pTexture) {
        D3D8Texture *tex = (D3D8Texture *)pTexture;
        if (tex->srv) {
            d3d8_srv_bind(&g_srv_bindings, g_device_state.d3d11_context,
                         g_d3d8_bind_epoch, Stage, tex->srv);
        }
        /* Mark texture stage as active */
        if (g_device_state.tss[Stage][D3DTSS_COLOROP] == D3DTOP_DISABLE)
            g_device_state.tss[Stage][D3DTSS_COLOROP] = D3DTOP_MODULATE;
    } else {
        d3d8_srv_bind(&g_srv_bindings, g_device_state.d3d11_context,
                     g_d3d8_bind_epoch, Stage, NULL);
        g_device_state.tss[Stage][D3DTSS_COLOROP] = D3DTOP_DISABLE;
    }
    return S_OK;
}

static HRESULT __stdcall dev_GetTexture(IDirect3DDevice8 *self, DWORD Stage, IDirect3DBaseTexture8 **ppTexture)
{
    (void)self; (void)Stage; (void)ppTexture;
    return E_NOTIMPL;
}

static HRESULT __stdcall dev_SetStreamSource(IDirect3DDevice8 *self, UINT StreamNumber, IDirect3DVertexBuffer8 *pStreamData, UINT Stride)
{
    (void)self;
    if (StreamNumber != 0) return S_OK; /* Only stream 0 supported */
    g_cur_vb = pStreamData;
    g_cur_vb_stride = Stride;
    d3d8_BindInvalidate();

    if (pStreamData) {
        D3D8VertexBuffer *vb = (D3D8VertexBuffer *)pStreamData;
        UINT offset = 0;
        ID3D11DeviceContext_IASetVertexBuffers(g_device_state.d3d11_context,
            0, 1, &vb->d3d11_buffer, &Stride, &offset);
    }
    return S_OK;
}

static HRESULT __stdcall dev_GetStreamSource(IDirect3DDevice8 *self, UINT StreamNumber, IDirect3DVertexBuffer8 **ppStreamData, UINT *pStride)
{
    (void)self; (void)StreamNumber; (void)ppStreamData; (void)pStride;
    return E_NOTIMPL;
}

static HRESULT __stdcall dev_SetIndices(IDirect3DDevice8 *self, IDirect3DIndexBuffer8 *pIndexData, UINT BaseVertexIndex)
{
    (void)self;
    g_cur_ib = pIndexData;
    g_cur_ib_base_vertex = BaseVertexIndex;
    d3d8_BindInvalidate();

    if (pIndexData) {
        D3D8IndexBuffer *ib = (D3D8IndexBuffer *)pIndexData;
        DXGI_FORMAT fmt = (ib->format == D3DFMT_INDEX32)
            ? DXGI_FORMAT_R32_UINT : DXGI_FORMAT_R16_UINT;
        ID3D11DeviceContext_IASetIndexBuffer(g_device_state.d3d11_context,
            ib->d3d11_buffer, fmt, 0);
    }
    return S_OK;
}

static HRESULT __stdcall dev_GetIndices(IDirect3DDevice8 *self, IDirect3DIndexBuffer8 **ppIndexData, UINT *pBaseVertexIndex)
{
    (void)self; (void)ppIndexData; (void)pBaseVertexIndex;
    return E_NOTIMPL;
}

static D3D11_PRIMITIVE_TOPOLOGY map_primitive_type(D3DPRIMITIVETYPE pt, UINT count, UINT *out_count)
{
    switch (pt) {
    case D3DPT_TRIANGLELIST:  *out_count = count * 3; return D3D11_PRIMITIVE_TOPOLOGY_TRIANGLELIST;
    case D3DPT_TRIANGLESTRIP: *out_count = count + 2; return D3D11_PRIMITIVE_TOPOLOGY_TRIANGLESTRIP;
    case D3DPT_TRIANGLEFAN:   *out_count = count * 3; return D3D11_PRIMITIVE_TOPOLOGY_TRIANGLELIST;
    case D3DPT_LINELIST:      *out_count = count * 2; return D3D11_PRIMITIVE_TOPOLOGY_LINELIST;
    case D3DPT_LINESTRIP:     *out_count = count + 1; return D3D11_PRIMITIVE_TOPOLOGY_LINESTRIP;
    case D3DPT_POINTLIST:     *out_count = count;     return D3D11_PRIMITIVE_TOPOLOGY_POINTLIST;
    case D3DPT_QUADLIST:      *out_count = count * 6; return D3D11_PRIMITIVE_TOPOLOGY_TRIANGLELIST;
    default:                  *out_count = 0;          return D3D11_PRIMITIVE_TOPOLOGY_UNDEFINED;
    }
}

/* ================================================================
 * Triangle fan / quad list → triangle list conversion
 *
 * D3D11 doesn't support triangle fans or quad lists.
 * Convert vertex data in-place to triangle list.
 * Returns malloc'd buffer (caller must free) or NULL if no conversion needed.
 * ================================================================ */

static void *convert_fan_or_quad(D3DPRIMITIVETYPE pt, const void *src,
                                  UINT prim_count, UINT stride,
                                  UINT *out_vertex_count)
{
    BYTE *dst;
    const BYTE *s = (const BYTE *)src;
    UINT i;

    if (pt == D3DPT_TRIANGLEFAN) {
        /* Fan: vertex 0 is the hub, each triangle is (0, i+1, i+2) */
        UINT tri_verts = prim_count * 3;
        dst = (BYTE *)malloc(tri_verts * stride);
        if (!dst) return NULL;

        for (i = 0; i < prim_count; i++) {
            memcpy(dst + (i * 3 + 0) * stride, s, stride);                      /* v0 (hub) */
            memcpy(dst + (i * 3 + 1) * stride, s + (i + 1) * stride, stride);   /* v[i+1] */
            memcpy(dst + (i * 3 + 2) * stride, s + (i + 2) * stride, stride);   /* v[i+2] */
        }
        *out_vertex_count = tri_verts;
        return dst;
    }

    if (pt == D3DPT_QUADLIST) {
        /* Quad list: each quad (v0,v1,v2,v3) → 2 triangles (v0,v1,v2), (v0,v2,v3) */
        UINT tri_verts = prim_count * 6;
        dst = (BYTE *)malloc(tri_verts * stride);
        if (!dst) return NULL;

        for (i = 0; i < prim_count; i++) {
            const BYTE *q = s + i * 4 * stride;
            memcpy(dst + (i * 6 + 0) * stride, q + 0 * stride, stride);  /* v0 */
            memcpy(dst + (i * 6 + 1) * stride, q + 1 * stride, stride);  /* v1 */
            memcpy(dst + (i * 6 + 2) * stride, q + 2 * stride, stride);  /* v2 */
            memcpy(dst + (i * 6 + 3) * stride, q + 0 * stride, stride);  /* v0 */
            memcpy(dst + (i * 6 + 4) * stride, q + 2 * stride, stride);  /* v2 */
            memcpy(dst + (i * 6 + 5) * stride, q + 3 * stride, stride);  /* v3 */
        }
        *out_vertex_count = tri_verts;
        return dst;
    }

    return NULL; /* no conversion needed */
}

/* ================================================================
 * DrawPrimitiveUP ring buffer
 *
 * Instead of creating and destroying a D3D11 buffer on every
 * DrawPrimitiveUP call, use a persistent ring buffer.
 * ================================================================ */

#define UP_RING_BUFFER_SIZE (16 * 1024 * 1024) /* 16MB: a 65K-index batch is 1.8 MB, clipped up to 3x */

static ID3D11Buffer *g_up_ring_buffer = NULL;
static UINT          g_up_ring_offset = 0;

static HRESULT up_ring_init(void)
{
    D3D11_BUFFER_DESC bd;
    memset(&bd, 0, sizeof(bd));
    bd.ByteWidth = UP_RING_BUFFER_SIZE;
    bd.Usage = D3D11_USAGE_DYNAMIC;
    bd.BindFlags = D3D11_BIND_VERTEX_BUFFER;
    bd.CPUAccessFlags = D3D11_CPU_ACCESS_WRITE;
    return ID3D11Device_CreateBuffer(g_device_state.d3d11_device, &bd, NULL, &g_up_ring_buffer);
}

static void up_ring_shutdown(void)
{
    if (g_up_ring_buffer) {
        ID3D11Buffer_Release(g_up_ring_buffer);
        g_up_ring_buffer = NULL;
    }
    g_up_ring_offset = 0;
}

/* Upload vertex data to ring buffer, returns offset. Returns (UINT)-1 on failure. */
static UINT up_ring_upload(const void *data, UINT size)
{
    D3D11_MAPPED_SUBRESOURCE mapped;
    D3D11_MAP map_type;
    HRESULT hr;
    UINT offset;

    if (!g_up_ring_buffer) {
        if (FAILED(up_ring_init())) return (UINT)-1;
    }

    if (size > UP_RING_BUFFER_SIZE) return (UINT)-1;

    /* Wrap around if not enough space */
    if (g_up_ring_offset + size > UP_RING_BUFFER_SIZE) {
        g_up_ring_offset = 0;
        map_type = D3D11_MAP_WRITE_DISCARD;
    } else {
        map_type = D3D11_MAP_WRITE_NO_OVERWRITE;
    }

    hr = ID3D11DeviceContext_Map(g_device_state.d3d11_context,
        (ID3D11Resource *)g_up_ring_buffer, 0, map_type, 0, &mapped);
    if (FAILED(hr)) return (UINT)-1;

    offset = g_up_ring_offset;
    memcpy((BYTE *)mapped.pData + offset, data, size);

    ID3D11DeviceContext_Unmap(g_device_state.d3d11_context,
        (ID3D11Resource *)g_up_ring_buffer, 0);

    g_up_ring_offset = (offset + size + 15) & ~15;  /* 16-byte align */
    return offset;
}

static int g_replay_suppress_draws;
static uint64_t g_replay_skipped_draws;
int d3d8_replay_suppress_draws(int suppress)
{
    int old=g_replay_suppress_draws;
    g_replay_suppress_draws=suppress!=0;return old;
}
uint64_t d3d8_replay_skipped_draws(void){return g_replay_skipped_draws;}
static int replay_skip_draw(int nv2aff)
{
    if(!g_replay_suppress_draws)return 0;
    /* Preparation consumes dirty logical combiner/VS state. Preserve that
     * transition so only GPU image contents differ at the checkpoint.
     * Guest vertex processing and texture/target routing still run normally. */
    if(nv2aff)d3d8_shaders_prepare_pixel();
    else if(!d3d8_vsh_prepare_draw(g_device_state.vertex_shader))
        d3d8_shaders_prepare_draw(g_device_state.vertex_shader);
    d3d8_combiners_prepare_draw();
    d3d8_states_apply();
    ++g_replay_skipped_draws;
    return 1;
}

static HRESULT __stdcall dev_DrawPrimitive(IDirect3DDevice8 *self, D3DPRIMITIVETYPE PrimitiveType, UINT StartVertex, UINT PrimitiveCount)
{
    (void)self;
    g_d3d_draw_count++;
    D3D11_PRIMITIVE_TOPOLOGY topology;
    UINT vertex_count;

    topology = map_primitive_type(PrimitiveType, PrimitiveCount, &vertex_count);
    if (vertex_count == 0) return E_INVALIDARG;

    if (replay_skip_draw(0)) return S_OK;

    /* Prepare pipeline: shaders, input layout, constant buffers, render states */
    /* Vertex shader: try programmable VS first, fall back to FVF fixed-function */
    if (!d3d8_vsh_prepare_draw(g_device_state.vertex_shader))
        d3d8_shaders_prepare_draw(g_device_state.vertex_shader);
    d3d8_combiners_prepare_draw(); /* overrides PS if combiner shader is active */
    d3d8_states_apply();

    ID3D11DeviceContext_IASetPrimitiveTopology(g_device_state.d3d11_context, topology);
    ID3D11DeviceContext_Draw(g_device_state.d3d11_context, vertex_count, StartVertex);
    return S_OK;
}

static HRESULT __stdcall dev_DrawIndexedPrimitive(IDirect3DDevice8 *self, D3DPRIMITIVETYPE PrimitiveType, UINT MinVertexIndex, UINT NumVertices, UINT StartIndex, UINT PrimitiveCount)
{
    (void)self; (void)MinVertexIndex; (void)NumVertices;
    g_d3d_draw_count++;
    D3D11_PRIMITIVE_TOPOLOGY topology;
    UINT index_count;

    topology = map_primitive_type(PrimitiveType, PrimitiveCount, &index_count);
    if (index_count == 0) return E_INVALIDARG;

    if (replay_skip_draw(0)) return S_OK;

    /* Vertex shader: try programmable VS first, fall back to FVF fixed-function */
    if (!d3d8_vsh_prepare_draw(g_device_state.vertex_shader))
        d3d8_shaders_prepare_draw(g_device_state.vertex_shader);
    d3d8_combiners_prepare_draw(); /* overrides PS if combiner shader is active */
    d3d8_states_apply();

    ID3D11DeviceContext_IASetPrimitiveTopology(g_device_state.d3d11_context, topology);
    ID3D11DeviceContext_DrawIndexed(g_device_state.d3d11_context, index_count, StartIndex, (INT)g_cur_ib_base_vertex);
    return S_OK;
}

static HRESULT __stdcall dev_DrawPrimitiveUP(IDirect3DDevice8 *self, D3DPRIMITIVETYPE PrimitiveType, UINT PrimitiveCount, const void *pVertexData, UINT VertexStreamZeroStride)
{
    (void)self;
    g_d3d_draw_count++; if (g_off_active) g_d3d_draw_off++;
    D3D11_PRIMITIVE_TOPOLOGY topology;
    UINT vertex_count, vb_size, ring_offset;
    const void *draw_data = pVertexData;
    void *converted = NULL;

    if (!pVertexData || !VertexStreamZeroStride) return E_INVALIDARG;

    topology = map_primitive_type(PrimitiveType, PrimitiveCount, &vertex_count);
    if (vertex_count == 0) return E_INVALIDARG;

    if (replay_skip_draw(0)) return S_OK;

    /* Convert triangle fans and quad lists to triangle lists */
    if (PrimitiveType == D3DPT_TRIANGLEFAN || PrimitiveType == D3DPT_QUADLIST) {
        converted = convert_fan_or_quad(PrimitiveType, pVertexData,
                                         PrimitiveCount, VertexStreamZeroStride,
                                         &vertex_count);
        if (converted) draw_data = converted;
    }

    vb_size = vertex_count * VertexStreamZeroStride;

    /* Upload to ring buffer */
    ring_offset = up_ring_upload(draw_data, vb_size);
    if (converted) free(converted);

    if (ring_offset == (UINT)-1) return E_OUTOFMEMORY;

    /* Bind ring buffer at the right offset */
    ID3D11DeviceContext_IASetVertexBuffers(g_device_state.d3d11_context,
        0, 1, &g_up_ring_buffer, &VertexStreamZeroStride, &ring_offset);

    /* Vertex shader: try programmable VS first, fall back to FVF fixed-function */
    if (!d3d8_vsh_prepare_draw(g_device_state.vertex_shader))
        d3d8_shaders_prepare_draw(g_device_state.vertex_shader);
    d3d8_combiners_prepare_draw(); /* overrides PS if combiner shader is active */
    d3d8_states_apply();

    ID3D11DeviceContext_IASetPrimitiveTopology(g_device_state.d3d11_context, topology);
    ID3D11DeviceContext_Draw(g_device_state.d3d11_context, vertex_count, 0);

    /* Restore previous VB binding if any */
    if (g_cur_vb) {
        D3D8VertexBuffer *vb = (D3D8VertexBuffer *)g_cur_vb;
        UINT restore_offset = 0;
        ID3D11DeviceContext_IASetVertexBuffers(g_device_state.d3d11_context,
            0, 1, &vb->d3d11_buffer, &g_cur_vb_stride, &restore_offset);
    }
    return S_OK;
}

static HRESULT __stdcall dev_DrawIndexedPrimitiveUP(IDirect3DDevice8 *self, D3DPRIMITIVETYPE PrimitiveType, UINT MinVertexIndex, UINT NumVertices, UINT PrimitiveCount, const void *pIndexData, D3DFORMAT IndexDataFormat, const void *pVertexData, UINT VertexStreamZeroStride)
{
    (void)self; (void)MinVertexIndex;
    g_d3d_draw_count++;
    D3D11_PRIMITIVE_TOPOLOGY topology;
    D3D11_BUFFER_DESC bd;
    D3D11_SUBRESOURCE_DATA sd;
    ID3D11Buffer *tmp_vb = NULL, *tmp_ib = NULL;
    UINT index_count, vb_size, ib_size, offset = 0;
    UINT idx_bytes;
    DXGI_FORMAT ib_fmt;
    HRESULT hr;

    if (!pVertexData || !pIndexData || !VertexStreamZeroStride) return E_INVALIDARG;

    topology = map_primitive_type(PrimitiveType, PrimitiveCount, &index_count);
    if (index_count == 0) return E_INVALIDARG;

    if (replay_skip_draw(0)) return S_OK;

    idx_bytes = (IndexDataFormat == D3DFMT_INDEX32) ? 4 : 2;
    ib_fmt = (IndexDataFormat == D3DFMT_INDEX32) ? DXGI_FORMAT_R32_UINT : DXGI_FORMAT_R16_UINT;
    vb_size = NumVertices * VertexStreamZeroStride;
    ib_size = index_count * idx_bytes;

    /* Create temp vertex buffer */
    memset(&bd, 0, sizeof(bd));
    bd.ByteWidth = vb_size;
    bd.Usage = D3D11_USAGE_IMMUTABLE;
    bd.BindFlags = D3D11_BIND_VERTEX_BUFFER;
    memset(&sd, 0, sizeof(sd));
    sd.pSysMem = pVertexData;
    hr = ID3D11Device_CreateBuffer(g_device_state.d3d11_device, &bd, &sd, &tmp_vb);
    if (FAILED(hr)) return hr;

    /* Create temp index buffer */
    bd.ByteWidth = ib_size;
    bd.BindFlags = D3D11_BIND_INDEX_BUFFER;
    sd.pSysMem = pIndexData;
    hr = ID3D11Device_CreateBuffer(g_device_state.d3d11_device, &bd, &sd, &tmp_ib);
    if (FAILED(hr)) { ID3D11Buffer_Release(tmp_vb); return hr; }

    /* Bind, prepare, draw */
    ID3D11DeviceContext_IASetVertexBuffers(g_device_state.d3d11_context,
        0, 1, &tmp_vb, &VertexStreamZeroStride, &offset);
    ID3D11DeviceContext_IASetIndexBuffer(g_device_state.d3d11_context,
        tmp_ib, ib_fmt, 0);

    /* Vertex shader: try programmable VS first, fall back to FVF fixed-function */
    if (!d3d8_vsh_prepare_draw(g_device_state.vertex_shader))
        d3d8_shaders_prepare_draw(g_device_state.vertex_shader);
    d3d8_combiners_prepare_draw(); /* overrides PS if combiner shader is active */
    d3d8_states_apply();

    ID3D11DeviceContext_IASetPrimitiveTopology(g_device_state.d3d11_context, topology);
    ID3D11DeviceContext_DrawIndexed(g_device_state.d3d11_context, index_count, 0, 0);

    /* Cleanup temp buffers */
    ID3D11Buffer_Release(tmp_ib);
    ID3D11Buffer_Release(tmp_vb);

    /* Restore previous bindings */
    if (g_cur_vb) {
        D3D8VertexBuffer *vb = (D3D8VertexBuffer *)g_cur_vb;
        offset = 0;
        ID3D11DeviceContext_IASetVertexBuffers(g_device_state.d3d11_context,
            0, 1, &vb->d3d11_buffer, &g_cur_vb_stride, &offset);
    }
    if (g_cur_ib) {
        D3D8IndexBuffer *ib = (D3D8IndexBuffer *)g_cur_ib;
        DXGI_FORMAT fmt = (ib->format == D3DFMT_INDEX32) ? DXGI_FORMAT_R32_UINT : DXGI_FORMAT_R16_UINT;
        ID3D11DeviceContext_IASetIndexBuffer(g_device_state.d3d11_context,
            ib->d3d11_buffer, fmt, 0);
    }
    return S_OK;
}

static HRESULT __stdcall dev_CreateTexture(IDirect3DDevice8 *self, UINT Width, UINT Height, UINT Levels, DWORD Usage, D3DFORMAT Format, D3DPOOL Pool, IDirect3DTexture8 **ppTexture)
{
    (void)self; (void)Pool;
    return d3d8_CreateTextureImpl(Width, Height, Levels, Usage, Format, ppTexture);
}

static HRESULT __stdcall dev_CreateVertexBuffer(IDirect3DDevice8 *self, UINT Length, DWORD Usage, DWORD FVF, D3DPOOL Pool, IDirect3DVertexBuffer8 **ppVertexBuffer)
{
    (void)self; (void)Pool;
    return d3d8_CreateVertexBufferImpl(Length, Usage, FVF, ppVertexBuffer);
}

static HRESULT __stdcall dev_CreateIndexBuffer(IDirect3DDevice8 *self, UINT Length, DWORD Usage, D3DFORMAT Format, D3DPOOL Pool, IDirect3DIndexBuffer8 **ppIndexBuffer)
{
    (void)self; (void)Pool;
    return d3d8_CreateIndexBufferImpl(Length, Usage, Format, ppIndexBuffer);
}

static HRESULT __stdcall dev_CreateRenderTarget(IDirect3DDevice8 *self, UINT Width, UINT Height, D3DFORMAT Format, D3DMULTISAMPLE_TYPE MultiSample, BOOL Lockable, IDirect3DSurface8 **ppSurface)
{
    (void)self; (void)Width; (void)Height; (void)Format; (void)MultiSample; (void)Lockable; (void)ppSurface;
    return E_NOTIMPL;
}

static HRESULT __stdcall dev_CreateDepthStencilSurface(IDirect3DDevice8 *self, UINT Width, UINT Height, D3DFORMAT Format, D3DMULTISAMPLE_TYPE MultiSample, IDirect3DSurface8 **ppSurface)
{
    (void)self; (void)Width; (void)Height; (void)Format; (void)MultiSample; (void)ppSurface;
    return E_NOTIMPL;
}

static HRESULT __stdcall dev_SetRenderTarget(IDirect3DDevice8 *self, IDirect3DSurface8 *pRenderTarget, IDirect3DSurface8 *pZStencilSurface)
{
    (void)self; (void)pRenderTarget; (void)pZStencilSurface;
    /* TODO: resolve D3D8 surface to D3D11 RTV/DSV */
    return S_OK;
}

static HRESULT __stdcall dev_GetRenderTarget(IDirect3DDevice8 *self, IDirect3DSurface8 **ppRenderTarget)
{
    (void)self; (void)ppRenderTarget;
    return E_NOTIMPL;
}

static HRESULT __stdcall dev_GetDepthStencilSurface(IDirect3DDevice8 *self, IDirect3DSurface8 **ppZStencilSurface)
{
    (void)self; (void)ppZStencilSurface;
    return E_NOTIMPL;
}

static HRESULT __stdcall dev_SetViewport(IDirect3DDevice8 *self, const D3DVIEWPORT8 *pViewport)
{
    (void)self;
    if (pViewport) {
        g_device_state.viewport = *pViewport;

        D3D11_VIEWPORT d3d11_vp;
        d3d11_vp.TopLeftX = (FLOAT)pViewport->X;
        d3d11_vp.TopLeftY = (FLOAT)pViewport->Y;
        d3d11_vp.Width    = (FLOAT)pViewport->Width;
        d3d11_vp.Height   = (FLOAT)pViewport->Height;
        d3d11_vp.MinDepth = pViewport->MinZ;
        d3d11_vp.MaxDepth = pViewport->MaxZ;
        ID3D11DeviceContext_RSSetViewports(g_device_state.d3d11_context, 1, &d3d11_vp);
    }
    return S_OK;
}

static HRESULT __stdcall dev_GetViewport(IDirect3DDevice8 *self, D3DVIEWPORT8 *pViewport)
{
    (void)self;
    if (pViewport) *pViewport = g_device_state.viewport;
    return S_OK;
}

static HRESULT __stdcall dev_SetMaterial(IDirect3DDevice8 *self, const D3DMATERIAL8 *pMaterial)
{
    (void)self;
    if (pMaterial) g_device_state.material = *pMaterial;
    return S_OK;
}

static HRESULT __stdcall dev_GetMaterial(IDirect3DDevice8 *self, D3DMATERIAL8 *pMaterial)
{
    (void)self;
    if (pMaterial) *pMaterial = g_device_state.material;
    return S_OK;
}

static HRESULT __stdcall dev_SetLight(IDirect3DDevice8 *self, DWORD Index, const D3DLIGHT8 *pLight)
{
    (void)self;
    if (Index < MAX_LIGHTS && pLight) g_device_state.lights[Index] = *pLight;
    return S_OK;
}

static HRESULT __stdcall dev_GetLight(IDirect3DDevice8 *self, DWORD Index, D3DLIGHT8 *pLight)
{
    (void)self;
    if (Index < MAX_LIGHTS && pLight) *pLight = g_device_state.lights[Index];
    return S_OK;
}

static HRESULT __stdcall dev_LightEnable(IDirect3DDevice8 *self, DWORD Index, BOOL Enable)
{
    (void)self;
    if (Index < MAX_LIGHTS) g_device_state.light_enable[Index] = Enable;
    return S_OK;
}

static HRESULT __stdcall dev_CreateVertexShader(IDirect3DDevice8 *self, const DWORD *pDeclaration, const DWORD *pFunction, DWORD *pHandle, DWORD Usage)
{
    (void)self; (void)pDeclaration; (void)Usage;
    if (!pHandle) return E_INVALIDARG;
    if (!pFunction) return E_INVALIDARG;
    /* Count instructions: each is 4 DWORDs, last has bit 0 of word[3] set (END flag) */
    {
        int i, num_insns = 0;
        for (i = 0; i < 136; i++) {
            num_insns++;
            if (pFunction[i * 4 + 3] & 1) break;  /* END bit in last word */
        }
        return d3d8_vsh_create_shader(pFunction, num_insns, pHandle);
    }
}

static HRESULT __stdcall dev_SetVertexShader(IDirect3DDevice8 *self, DWORD Handle)
{
    (void)self;
    g_device_state.vertex_shader = Handle;
    return S_OK;
}

static HRESULT __stdcall dev_GetVertexShader(IDirect3DDevice8 *self, DWORD *pHandle)
{
    (void)self;
    if (pHandle) *pHandle = g_device_state.vertex_shader;
    return S_OK;
}

static HRESULT __stdcall dev_SetVertexShaderConstant(IDirect3DDevice8 *self, INT Register, const void *pConstantData, DWORD ConstantCount)
{
    (void)self;
    d3d8_vsh_set_constant(Register, pConstantData, ConstantCount);
    return S_OK;
}

static HRESULT __stdcall dev_SetPixelShader(IDirect3DDevice8 *self, DWORD Handle)
{
    (void)self;
    g_device_state.pixel_shader = Handle;
    d3d8_combiners_set_pixel_shader(Handle);
    return S_OK;
}

static HRESULT __stdcall dev_GetPixelShader(IDirect3DDevice8 *self, DWORD *pHandle)
{
    (void)self;
    if (pHandle) *pHandle = g_device_state.pixel_shader;
    return S_OK;
}

static HRESULT __stdcall dev_SetPixelShaderConstant(IDirect3DDevice8 *self, INT Register, const void *pConstantData, DWORD ConstantCount)
{
    (void)self; (void)Register; (void)pConstantData; (void)ConstantCount;
    return S_OK;
}

static void __stdcall dev_SetGammaRamp(IDirect3DDevice8 *self, DWORD Flags, const D3DGAMMARAMP *pRamp)
{
    (void)self; (void)Flags; (void)pRamp;
}

static void __stdcall dev_GetGammaRamp(IDirect3DDevice8 *self, D3DGAMMARAMP *pRamp)
{
    (void)self; (void)pRamp;
}

static HRESULT __stdcall dev_SetPalette(IDirect3DDevice8 *self, DWORD PaletteNumber, const void *pEntries)
{
    (void)self; (void)PaletteNumber; (void)pEntries;
    return S_OK;
}

static HRESULT __stdcall dev_BeginPush(IDirect3DDevice8 *self, DWORD Count, DWORD **ppPush)
{
    (void)self; (void)Count; (void)ppPush;
    /* TODO: Xbox push buffer emulation */
    return E_NOTIMPL;
}

static HRESULT __stdcall dev_EndPush(IDirect3DDevice8 *self, DWORD *pPush)
{
    (void)self; (void)pPush;
    return E_NOTIMPL;
}

static HRESULT __stdcall dev_Swap(IDirect3DDevice8 *self, DWORD Flags)
{
    (void)self; (void)Flags;

    /* Pump Windows messages (same as dev_Present) */
    MSG msg;
    while (PeekMessageA(&msg, NULL, 0, 0, PM_REMOVE)) {
        if (msg.message == WM_QUIT) {
            extern void netplay_shutdown(void);
            netplay_shutdown();
            { extern void update_install_on_quit(void); update_install_on_quit();   /* 2.1.0.86: a downloaded update */ }
            ExitProcess(0);
        }
        if (!doa3_host_presents()) TranslateMessage(&msg);
        DispatchMessageA(&msg);
    }

    return d3d8_compose_and_present();
}

/* ================================================================
 * Vtable
 * ================================================================ */

static const IDirect3DDevice8Vtbl g_device_vtbl = {
    dev_QueryInterface,
    dev_AddRef,
    dev_Release,
    dev_GetDirect3D,
    dev_GetDeviceCaps,
    dev_GetDisplayMode,
    dev_GetCreationParameters,
    dev_Reset,
    dev_Present,
    dev_GetBackBuffer,
    dev_BeginScene,
    dev_EndScene,
    dev_Clear,
    dev_SetTransform,
    dev_GetTransform,
    dev_SetRenderState,
    dev_GetRenderState,
    dev_SetTextureStageState,
    dev_GetTextureStageState,
    dev_SetTexture,
    dev_GetTexture,
    dev_SetStreamSource,
    dev_GetStreamSource,
    dev_SetIndices,
    dev_GetIndices,
    dev_DrawPrimitive,
    dev_DrawIndexedPrimitive,
    dev_DrawPrimitiveUP,
    dev_DrawIndexedPrimitiveUP,
    dev_CreateTexture,
    dev_CreateVertexBuffer,
    dev_CreateIndexBuffer,
    dev_CreateRenderTarget,
    dev_CreateDepthStencilSurface,
    dev_SetRenderTarget,
    dev_GetRenderTarget,
    dev_GetDepthStencilSurface,
    dev_SetViewport,
    dev_GetViewport,
    dev_SetMaterial,
    dev_GetMaterial,
    dev_SetLight,
    dev_GetLight,
    dev_LightEnable,
    dev_SetVertexShader,
    dev_GetVertexShader,
    dev_SetVertexShaderConstant,
    dev_SetPixelShader,
    dev_GetPixelShader,
    dev_SetPixelShaderConstant,
    dev_SetGammaRamp,
    dev_GetGammaRamp,
    dev_SetPalette,
    dev_BeginPush,
    dev_EndPush,
    dev_Swap,
};

/* ================================================================
 * Public API
 * ================================================================ */

IDirect3DDevice8 *xbox_GetD3DDevice(void)
{
    return g_device_initialized ? &g_device : NULL;
}

/* ================================================================
 * IDirect3D8 factory implementation
 * ================================================================ */

static IDirect3D8 g_d3d8;
static LONG g_d3d8_ref = 0;

static HRESULT __stdcall d3d8_QueryInterface(IDirect3D8 *self, const IID *riid, void **ppv)
{
    (void)self; (void)riid; (void)ppv;
    return E_NOINTERFACE;
}

static ULONG __stdcall d3d8_AddRef(IDirect3D8 *self)
{
    (void)self;
    return (ULONG)InterlockedIncrement(&g_d3d8_ref);
}

static ULONG __stdcall d3d8_Release(IDirect3D8 *self)
{
    (void)self;
    return (ULONG)InterlockedDecrement(&g_d3d8_ref);
}

static HRESULT __stdcall d3d8_CreateDevice(IDirect3D8 *self, UINT Adapter, DWORD DeviceType, HWND hFocusWindow, DWORD BehaviorFlags, D3DPRESENT_PARAMETERS *pPP, IDirect3DDevice8 **ppDevice)
{
    (void)self; (void)Adapter; (void)DeviceType; (void)BehaviorFlags;
    HRESULT hr;

    if (!pPP || !ppDevice) return E_INVALIDARG;

    memset(&g_device_state, 0, sizeof(g_device_state));
    g_device_state.ref_count = 1;

    if (!pPP->hDeviceWindow) pPP->hDeviceWindow = hFocusWindow;

    hr = d3d11_create_device_and_swap_chain(&g_device_state, pPP);
    if (FAILED(hr)) return hr;

    hr = d3d11_create_render_targets(&g_device_state);
    if (FAILED(hr)) return hr;

    /* Show black until the game's first frame. Nothing presents during boot,
     * and the window otherwise shows unpainted white until the intro movie. */
    {
        const FLOAT black[4] = { 0.0f, 0.0f, 0.0f, 1.0f };
        if (g_device_state.shared_km) {
            if (SUCCEEDED(IDXGIKeyedMutex_AcquireSync(g_device_state.shared_km, 0, 500))) {
                ID3D11DeviceContext_ClearRenderTargetView(g_device_state.d3d11_context,
                                                          g_device_state.swap_rtv, black);
                IDXGIKeyedMutex_ReleaseSync(g_device_state.shared_km, 1);
                doa3_host_present_frame();
            }
        } else {
            ID3D11DeviceContext_ClearRenderTargetView(g_device_state.d3d11_context,
                                                      g_device_state.swap_rtv, black);
            d3d8_present_swap_chain(g_device_state.swap_chain, g_device_state.swap_flags);
        }
    }

    d3d8_init_default_states(&g_device_state);

    /* Set initial viewport (D3D11 requires explicit viewport) */
    {
        D3D11_VIEWPORT vp;
        vp.TopLeftX = 0.0f;
        vp.TopLeftY = 0.0f;
        vp.Width    = (FLOAT)g_device_state.width;
        vp.Height   = (FLOAT)g_device_state.height;
        vp.MinDepth = 0.0f;
        vp.MaxDepth = 1.0f;
        ID3D11DeviceContext_RSSetViewports(g_device_state.d3d11_context, 1, &vp);
    }

    /* Scissoring is enabled in the rasterizer state, so start it at the whole
     * target; without this the default empty rect would clip every draw. */
    d3d8_ResetScissorRect();

    /* Initialize shader and state subsystems */
    hr = d3d8_shaders_init();
    if (FAILED(hr)) {
        return hr;
    }
    /* Not fatal (0.0.180, from upstream 90776ac): if the NV2A vertex shader
     * cannot be built (a shader compiler that rejects it), the batches take
     * the CPU vertex path instead of the renderer failing to start. */
    if (FAILED(d3d8_Nv2aFF_Init())) {
        fprintf(stderr, "nv2aff VS unavailable, using the CPU vertex path\n");
        d3d8_Nv2aFF_Shutdown();
    }

    hr = d3d8_states_init();
    if (FAILED(hr)) {
        return hr;
    }

    hr = d3d8_combiners_init();
    if (FAILED(hr)) {
        /* Non-fatal: fall back to fixed-function pixel shaders */
    }

    hr = d3d8_vsh_init();
    if (FAILED(hr)) {
        /* Non-fatal: fall back to FVF vertex shaders */
    }

    g_device.lpVtbl = &g_device_vtbl;
    g_device_initialized = TRUE;

    *ppDevice = &g_device;
    return S_OK;
}

static const IDirect3D8Vtbl g_d3d8_vtbl = {
    d3d8_QueryInterface,
    d3d8_AddRef,
    d3d8_Release,
    d3d8_CreateDevice,
};

IDirect3D8 *xbox_Direct3DCreate8(UINT SDKVersion)
{
    (void)SDKVersion;
    g_d3d8.lpVtbl = &g_d3d8_vtbl;
    g_d3d8_ref = 1;
    return &g_d3d8;
}

/* ================================================================
 * NV2A fixed-function GPU draw (see d3d8_nv2aff.h)
 * ================================================================ */

/* Method-trace probe (set by the pgraph translator while a trace is open):
 * how many pixels the next NV2A draw actually wrote (occlusion query), and
 * where D3D11 sent it -- render target (0 = the guest frame, 1 = an
 * offscreen target, 2 = something else), viewport and scissor. */
int      g_d3d8_draw_probe;
uint64_t g_d3d8_probe_pixels;
int      g_d3d8_probe_rt;
float    g_d3d8_probe_vp[4];
long     g_d3d8_probe_sc[4];
static void d3d8_probe_target(void)
{
    ID3D11DeviceContext *ctx = g_device_state.d3d11_context;
    ID3D11RenderTargetView *rtv = NULL;
    ID3D11DepthStencilView *dsv = NULL;
    D3D11_VIEWPORT vp; D3D11_RECT sc; UINT n = 1, i;
    ID3D11DeviceContext_OMGetRenderTargets(ctx, 1, &rtv, &dsv);
    g_d3d8_probe_rt = 2;
    if (rtv == g_device_state.default_rtv) g_d3d8_probe_rt = 0;
    else for (i = 0; i < OFFRT_N; i++) if (rtv && rtv == g_offrt[i].rtv) g_d3d8_probe_rt = 1;
    if (rtv) ID3D11RenderTargetView_Release(rtv);
    if (dsv) ID3D11DepthStencilView_Release(dsv);
    memset(&vp, 0, sizeof vp);
    ID3D11DeviceContext_RSGetViewports(ctx, &n, &vp);
    g_d3d8_probe_vp[0] = vp.TopLeftX; g_d3d8_probe_vp[1] = vp.TopLeftY;
    g_d3d8_probe_vp[2] = vp.Width;    g_d3d8_probe_vp[3] = vp.Height;
    n = 1; memset(&sc, 0, sizeof sc);
    ID3D11DeviceContext_RSGetScissorRects(ctx, &n, &sc);
    g_d3d8_probe_sc[0] = sc.left; g_d3d8_probe_sc[1] = sc.top;
    g_d3d8_probe_sc[2] = sc.right; g_d3d8_probe_sc[3] = sc.bottom;
}
static ID3D11Query *d3d8_probe_begin(void)
{
    ID3D11Query *q = NULL;
    D3D11_QUERY_DESC qd;
    if (!g_d3d8_draw_probe) return NULL;
    d3d8_probe_target();
    qd.Query = D3D11_QUERY_OCCLUSION; qd.MiscFlags = 0;
    if (FAILED(ID3D11Device_CreateQuery(g_device_state.d3d11_device, &qd, &q))) return NULL;
    ID3D11DeviceContext_Begin(g_device_state.d3d11_context, (ID3D11Asynchronous *)q);
    return q;
}
static void d3d8_probe_end(ID3D11Query *q)
{
    UINT64 pixels = 0;
    int spins = 0;
    if (!q) return;
    ID3D11DeviceContext_End(g_device_state.d3d11_context, (ID3D11Asynchronous *)q);
    while (ID3D11DeviceContext_GetData(g_device_state.d3d11_context, (ID3D11Asynchronous *)q,
                                       &pixels, sizeof pixels, 0) == S_FALSE && ++spins < 2000000) {}
    g_d3d8_probe_pixels = pixels;
    ID3D11Query_Release(q);
}

#define NV2AFF_RING_SIZE (16 * 1024 * 1024)

/* One ring holds both a draw's vertices and its indices (a D3D11 buffer may
 * be a vertex and an index buffer at once), so a draw costs one Map instead
 * of two, and the ring stays bound at offset 0: each draw addresses its data
 * through DrawIndexed's first-index and base-vertex arguments instead of
 * rebinding the buffers at a new offset. Vertices start on a multiple of
 * the vertex size for that. NO_OVERWRITE appends; a full ring starts over
 * with DISCARD. Returns 0 on failure. */
#define NV2AFF_CB_SLOT 64u              /* bytes per CBIDX step */
#define NV2AFF_SLOTS (NV2AFF_RING_SIZE / NV2AFF_CB_SLOT)

/* Create the ring (and, when the ring-constants VS exists, its raw view and
 * the slot-id buffer). Decides g_nv2aff_raw once. */
static int nv2aff_ring_create(void)
{
    D3D11_BUFFER_DESC bd;
    if (g_nv2aff_raw < 0) g_nv2aff_raw = d3d8_Nv2aFF_RawAvailable() ? 1 : 0;
    memset(&bd, 0, sizeof bd);
    bd.ByteWidth = NV2AFF_RING_SIZE;
    bd.Usage = D3D11_USAGE_DYNAMIC;
    bd.BindFlags = D3D11_BIND_VERTEX_BUFFER | D3D11_BIND_INDEX_BUFFER |
                   (g_nv2aff_raw ? D3D11_BIND_SHADER_RESOURCE : 0);
    bd.MiscFlags = g_nv2aff_raw ? D3D11_RESOURCE_MISC_BUFFER_ALLOW_RAW_VIEWS : 0;
    bd.CPUAccessFlags = D3D11_CPU_ACCESS_WRITE;
    if (g_nv2aff_raw && FAILED(ID3D11Device_CreateBuffer(g_device_state.d3d11_device, &bd, NULL, &g_nv2aff_ring))) {
        g_nv2aff_ring = NULL;
        g_nv2aff_raw = 0;                        /* plain ring, constant buffer per draw */
        bd.BindFlags = D3D11_BIND_VERTEX_BUFFER | D3D11_BIND_INDEX_BUFFER;
        bd.MiscFlags = 0;
    }
    if (!g_nv2aff_ring &&
        FAILED(ID3D11Device_CreateBuffer(g_device_state.d3d11_device, &bd, NULL, &g_nv2aff_ring))) {
        g_nv2aff_ring = NULL;
        return 0;
    }
    if (g_nv2aff_raw) {
        D3D11_SHADER_RESOURCE_VIEW_DESC sd;
        memset(&sd, 0, sizeof sd);
        sd.Format = DXGI_FORMAT_R32_TYPELESS;
        sd.ViewDimension = D3D11_SRV_DIMENSION_BUFFEREX;
        sd.BufferEx.FirstElement = 0;
        sd.BufferEx.NumElements = NV2AFF_RING_SIZE / 4;
        sd.BufferEx.Flags = D3D11_BUFFEREX_SRV_FLAG_RAW;
        if (FAILED(ID3D11Device_CreateShaderResourceView(g_device_state.d3d11_device,
                (ID3D11Resource *)g_nv2aff_ring, &sd, &g_nv2aff_ring_srv)))
            g_nv2aff_ring_srv = NULL;
        if (g_nv2aff_ring_srv && !g_nv2aff_slot_ids) {
            UINT *ids = (UINT *)malloc(NV2AFF_SLOTS * sizeof(UINT));
            D3D11_SUBRESOURCE_DATA init;
            UINT k;
            if (ids) {
                for (k = 0; k < NV2AFF_SLOTS; k++) ids[k] = k;
                memset(&bd, 0, sizeof bd);
                bd.ByteWidth = NV2AFF_SLOTS * sizeof(UINT);
                bd.Usage = D3D11_USAGE_IMMUTABLE;
                bd.BindFlags = D3D11_BIND_VERTEX_BUFFER;
                init.pSysMem = ids; init.SysMemPitch = 0; init.SysMemSlicePitch = 0;
                if (FAILED(ID3D11Device_CreateBuffer(g_device_state.d3d11_device, &bd, &init, &g_nv2aff_slot_ids)))
                    g_nv2aff_slot_ids = NULL;
                free(ids);
            }
        }
        if (!g_nv2aff_ring_srv || !g_nv2aff_slot_ids) {
            if (g_nv2aff_ring_srv) { ID3D11ShaderResourceView_Release(g_nv2aff_ring_srv); g_nv2aff_ring_srv = NULL; }
            g_nv2aff_raw = 0;                    /* the ring still works as VB/IB */
        }
        fprintf(stderr, "[NV2AFF] draw constants %s\n",
                g_nv2aff_raw ? "in the vertex ring (one map per draw)" : "in a constant buffer per draw");
    }
    g_nv2aff_ring_off = 0;
    g_nv2aff_ring_gen++;
    g_nv2aff_ring_fresh = 1;
    return 1;
}

/* One ring holds both a draw's vertices and its indices (a D3D11 buffer may
 * be a vertex and an index buffer at once), so a draw costs one Map instead
 * of two, and the ring stays bound at offset 0: each draw addresses its data
 * through DrawIndexed's first-index and base-vertex arguments instead of
 * rebinding the buffers at a new offset. Vertices start on a multiple of
 * the vertex size for that. NO_OVERWRITE appends; a full ring starts over
 * with DISCARD. With `cb` (0.0.191) the draw's constants go in the same Map,
 * on a 64-byte boundary, unless the ring still holds identical ones since
 * the last discard; *cb_slot is their slot. Returns 0 on failure. */
static int nv2aff_ring_upload(const void *verts, UINT vsize, UINT stride,
                              const void *idx, UINT isize, const Nv2aFFConstants *cb,
                              ID3D11Buffer **ring, UINT *base_vertex, UINT *first_index,
                              UINT *cb_slot)
{
    D3D11_MAPPED_SUBRESOURCE mapped;
    D3D11_MAP map_type = D3D11_MAP_WRITE_NO_OVERWRITE;
    UINT voff, ioff, coff = 0, csize = 0, end;
    int write_cb = 0;
    if (!g_nv2aff_ring && !nv2aff_ring_create()) return 0;
    if (g_nv2aff_ring_fresh) { map_type = D3D11_MAP_WRITE_DISCARD; g_nv2aff_ring_fresh = 0; }
    if (cb) {
        write_cb = !(g_nv2aff_cb_gen == g_nv2aff_ring_gen && !memcmp(cb, &g_nv2aff_cb_prev, sizeof *cb));
        csize = write_cb ? (UINT)sizeof *cb : 0;
    }
    if (vsize + isize + csize + stride + NV2AFF_CB_SLOT + 16 > NV2AFF_RING_SIZE) return 0;
    for (;;) {
        voff = (g_nv2aff_ring_off + stride - 1) / stride * stride;
        ioff = (voff + vsize + 3) & ~3u;
        end = ioff + isize;
        if (write_cb) {
            coff = (end + NV2AFF_CB_SLOT - 1) & ~(NV2AFF_CB_SLOT - 1);
            end = coff + csize;
        }
        if (end <= NV2AFF_RING_SIZE) break;
        /* Full: start over. Constants written before the discard are gone. */
        g_nv2aff_ring_off = 0;
        g_nv2aff_ring_gen++;
        map_type = D3D11_MAP_WRITE_DISCARD;
        if (cb && !write_cb) { write_cb = 1; csize = (UINT)sizeof *cb; }
    }
    if (FAILED(ID3D11DeviceContext_Map(g_device_state.d3d11_context,
            (ID3D11Resource *)g_nv2aff_ring, 0, map_type, 0, &mapped)))
        return 0;
    memcpy((BYTE *)mapped.pData + voff, verts, vsize);
    memcpy((BYTE *)mapped.pData + ioff, idx, isize);
    if (write_cb) memcpy((BYTE *)mapped.pData + coff, cb, csize);
    ID3D11DeviceContext_Unmap(g_device_state.d3d11_context, (ID3D11Resource *)g_nv2aff_ring, 0);
    g_nv2aff_ring_off = end;
    if (write_cb) {
        g_nv2aff_cb_slot = coff / NV2AFF_CB_SLOT;
        g_nv2aff_cb_gen = g_nv2aff_ring_gen;
        memcpy(&g_nv2aff_cb_prev, cb, sizeof *cb);
    }
    *ring = g_nv2aff_ring;
    *base_vertex = voff / stride;
    *first_index = ioff / 2;
    if (cb_slot) *cb_slot = g_nv2aff_cb_slot;
    return 1;
}

long d3d8_DrawNv2aFF(const Nv2aFFVertex *verts, unsigned nverts,
                     const uint16_t *idx, unsigned nidx, int topology,
                     const Nv2aFFConstants *cb)
{
    UINT stride = sizeof(Nv2aFFVertex), zero = 0, base_vertex, first_index, cb_slot = 0;
    ID3D11Buffer *ring;
    int raw;
    if (!verts || !idx || !nverts || !nidx) return E_INVALIDARG;
    g_d3d_draw_count++; if (g_off_active) g_d3d_draw_off++;
    if (replay_skip_draw(1)) return S_OK;   /* rollback: intermediate replay frame */

    if (g_nv2aff_raw < 0 && !g_nv2aff_ring && !nv2aff_ring_create()) return E_OUTOFMEMORY;
    raw = g_nv2aff_raw == 1;
    if (!nv2aff_ring_upload(verts, nverts * stride, stride, idx, nidx * 2, raw ? cb : NULL,
                            &ring, &base_vertex, &first_index, &cb_slot))
        return E_OUTOFMEMORY;

    /* The combiner supplies PS b0; Nv2aFF_Bind supplies the VS, layout and
     * VS b0. Preparing the generic shaders first uploads three discarded
     * constant buffers per draw. Only prepare them when the combiner is
     * unavailable, so the ordinary fixed-function PS remains the fallback. */
    if (!d3d8_combiners_prepare_draw())
        d3d8_shaders_prepare_draw(D3DFVF_XYZRHW | D3DFVF_DIFFUSE | D3DFVF_TEX1);
    d3d8_states_apply();
    if (raw ? !d3d8_Nv2aFF_BindRaw(g_nv2aff_ring_srv) : !d3d8_Nv2aFF_Bind(cb)) return E_FAIL;

    /* Rebind the ring only when something else bound its own buffers since
     * (see d3d8_BindInvalidate) or the ring was recreated. */
    if (ring != g_nv2aff_ia_ring || g_nv2aff_ia_epoch != g_d3d8_bind_epoch) {
        ID3D11DeviceContext_IASetVertexBuffers(g_device_state.d3d11_context, 0, 1, &ring, &stride, &zero);
        if (raw) {
            UINT id_stride = sizeof(UINT);
            ID3D11DeviceContext_IASetVertexBuffers(g_device_state.d3d11_context, 1, 1, &g_nv2aff_slot_ids, &id_stride, &zero);
        }
        ID3D11DeviceContext_IASetIndexBuffer(g_device_state.d3d11_context, ring, DXGI_FORMAT_R16_UINT, 0);
        ID3D11DeviceContext_IASetPrimitiveTopology(g_device_state.d3d11_context, (D3D11_PRIMITIVE_TOPOLOGY)topology);
        g_nv2aff_ia_ring = ring;
        g_nv2aff_ia_epoch = g_d3d8_bind_epoch;
        g_nv2aff_ia_topology = topology;
    } else if (topology != g_nv2aff_ia_topology) {
        ID3D11DeviceContext_IASetPrimitiveTopology(g_device_state.d3d11_context, (D3D11_PRIMITIVE_TOPOLOGY)topology);
        g_nv2aff_ia_topology = topology;
    }
    {   ID3D11Query *probe = d3d8_probe_begin();   /* method traces only */
        if (raw)   /* StartInstanceLocation selects the constants' slot (CBIDX) */
            ID3D11DeviceContext_DrawIndexedInstanced(g_device_state.d3d11_context, nidx, 1, first_index,
                                                     (INT)base_vertex, cb_slot);
        else
            ID3D11DeviceContext_DrawIndexed(g_device_state.d3d11_context, nidx, first_index, (INT)base_vertex);
        d3d8_probe_end(probe);
    }

    /* Restore the game's own bindings, as DrawPrimitiveUP does. */
    if (g_cur_vb) {
        D3D8VertexBuffer *vb = (D3D8VertexBuffer *)g_cur_vb;
        UINT restore_offset = 0;
        ID3D11DeviceContext_IASetVertexBuffers(g_device_state.d3d11_context, 0, 1, &vb->d3d11_buffer, &g_cur_vb_stride, &restore_offset);
        g_nv2aff_ia_ring = NULL;
    }
    if (g_cur_ib) {
        D3D8IndexBuffer *ib = (D3D8IndexBuffer *)g_cur_ib;
        ID3D11DeviceContext_IASetIndexBuffer(g_device_state.d3d11_context, ib->d3d11_buffer,
            (ib->format == D3DFMT_INDEX32) ? DXGI_FORMAT_R32_UINT : DXGI_FORMAT_R16_UINT, 0);
        g_nv2aff_ia_ring = NULL;
    }
    return S_OK;
}

/* Rollback branch: cached immutable meshes for the geometry cache. Drawn
 * through the per-draw constant path (not the raw-constant ring), with the
 * ring's input-assembler bookkeeping invalidated afterwards. */
struct Nv2aFFMesh {
    ID3D11Buffer *vertices, *indices;
    ID3D11Device *owner; /* buffers hold the device reference */
    unsigned nidx;
};
void d3d8_Nv2aFF_MeshDestroy(Nv2aFFMesh *mesh)
{
    if(!mesh)return;
    if(mesh->vertices)ID3D11Buffer_Release(mesh->vertices);
    if(mesh->indices)ID3D11Buffer_Release(mesh->indices);
    free(mesh);
}
Nv2aFFMesh *d3d8_Nv2aFF_MeshCreate(const Nv2aFFVertex *verts,unsigned nv,const uint16_t *idx,unsigned ni)
{
    if(!verts || !idx || !nv || !ni || nv>65535 || ni>1048576 || !g_device_state.d3d11_device)return NULL;
    Nv2aFFMesh *mesh=calloc(1,sizeof(*mesh));if(!mesh)return NULL;
    D3D11_BUFFER_DESC d={0};D3D11_SUBRESOURCE_DATA data={0};
    d.Usage=D3D11_USAGE_IMMUTABLE;d.BindFlags=D3D11_BIND_VERTEX_BUFFER;
    d.ByteWidth=nv*sizeof(*verts);data.pSysMem=verts;
    if(FAILED(ID3D11Device_CreateBuffer(g_device_state.d3d11_device,&d,&data,&mesh->vertices)))goto fail;
    d.BindFlags=D3D11_BIND_INDEX_BUFFER;d.ByteWidth=ni*2;data.pSysMem=idx;
    if(FAILED(ID3D11Device_CreateBuffer(g_device_state.d3d11_device,&d,&data,&mesh->indices)))goto fail;
    mesh->owner=g_device_state.d3d11_device;mesh->nidx=ni;return mesh;
fail:
    d3d8_Nv2aFF_MeshDestroy(mesh);return NULL;
}
long d3d8_DrawNv2aFFMesh(Nv2aFFMesh *mesh,int topology,const Nv2aFFConstants *cb)
{
    UINT stride=sizeof(Nv2aFFVertex), zero=0;
    if(!mesh || mesh->owner!=g_device_state.d3d11_device)return E_INVALIDARG;
    g_d3d_draw_count++;if(g_off_active)g_d3d_draw_off++;
    if(replay_skip_draw(1))return S_OK;
    if (!d3d8_combiners_prepare_draw())
        d3d8_shaders_prepare_draw(D3DFVF_XYZRHW | D3DFVF_DIFFUSE | D3DFVF_TEX1);
    d3d8_states_apply();
    if (!d3d8_Nv2aFF_Bind(cb)) return E_FAIL;
    ID3D11DeviceContext_IASetVertexBuffers(g_device_state.d3d11_context, 0, 1, &mesh->vertices, &stride, &zero);
    ID3D11DeviceContext_IASetIndexBuffer(g_device_state.d3d11_context, mesh->indices, DXGI_FORMAT_R16_UINT, 0);
    ID3D11DeviceContext_IASetPrimitiveTopology(g_device_state.d3d11_context, (D3D11_PRIMITIVE_TOPOLOGY)topology);
    g_nv2aff_ia_ring = NULL;   /* the ring is no longer bound */
    ID3D11DeviceContext_DrawIndexed(g_device_state.d3d11_context, mesh->nidx, 0, 0);
    if (g_cur_vb) {
        D3D8VertexBuffer *vb = (D3D8VertexBuffer *)g_cur_vb;
        UINT restore_offset = 0;
        ID3D11DeviceContext_IASetVertexBuffers(g_device_state.d3d11_context, 0, 1, &vb->d3d11_buffer, &g_cur_vb_stride, &restore_offset);
    }
    if (g_cur_ib) {
        D3D8IndexBuffer *ib = (D3D8IndexBuffer *)g_cur_ib;
        ID3D11DeviceContext_IASetIndexBuffer(g_device_state.d3d11_context, ib->d3d11_buffer,
            (ib->format == D3DFMT_INDEX32) ? DXGI_FORMAT_R32_UINT : DXGI_FORMAT_R16_UINT, 0);
    }
    return S_OK;
}

/* ---- Asynchronous GPU thread support (0.0.195, DOA3_ASYNC_GPU=1) --------
 * One lock serialises the immediate context between the render thread
 * (translation, end-of-frame copies) and the game thread (present, overlay,
 * movie). The render thread copies each finished guest frame into one of
 * two buffers; the game thread presents the latest one. */
static CRITICAL_SECTION g_d3d_cs;
static volatile LONG    g_d3d_cs_ready;
void d3d8_LockInit(void)
{
    if (!g_d3d_cs_ready) { InitializeCriticalSection(&g_d3d_cs); g_d3d_cs_ready = 1; }
}
void d3d8_Lock(void)   { if (g_d3d_cs_ready) EnterCriticalSection(&g_d3d_cs); }
void d3d8_Unlock(void) { if (g_d3d_cs_ready) LeaveCriticalSection(&g_d3d_cs); }

static FbCopy g_async_frame[2];
int d3d8_AsyncFrameCopy(int buf)
{
    FbCopy *c = &g_async_frame[buf & 1];
    if (!g_device_state.d3d11_context || !g_device_state.default_tex) return 0;
    d3d8_keep_prev_frame();                    /* what the next guest frame samples */
    if (!fbcopy_ensure(c)) return 0;
    ID3D11DeviceContext_CopyResource(g_device_state.d3d11_context,
                                     (ID3D11Resource *)c->tex, (ID3D11Resource *)g_device_state.default_tex);
    return 1;
}

HRESULT d3d8_AsyncPresent(int buf)
{
    FbCopy *c = &g_async_frame[buf & 1];
    if (!c->tex || !c->srv) return E_FAIL;
    g_flip_guest++;
    return d3d8_compose_and_present_from(c->tex, c->srv, 1);
}

/* 1.0.2: Debug > Frame advance holds the game at a frame end and redraws
 * the last finished frame with the overlay, without touching the copy of
 * the previous frame that effects read (`async` = 1 skips keeping it), so
 * the next frame renders exactly as it would have. `buf` is the
 * asynchronous GPU thread's finished copy to show, or -1 for the guest
 * frame (synchronous). The render thread must be idle. */
HRESULT d3d8_PresentPaused(int buf)
{
    if (buf >= 0) {
        FbCopy *c = &g_async_frame[buf & 1];
        if (c->tex && c->srv) return d3d8_compose_and_present_from(c->tex, c->srv, 1);
    }
    return d3d8_compose_and_present_from(g_device_state.default_tex, g_device_state.default_srv, 1);
}
