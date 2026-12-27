#include "d3d8_internal.h"
#include "d3d8_post_glow.h"
#include "../game/dip_switches.h"
#include <d3dcompiler.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

ID3D11Texture2D *d3d8_GetGuestTexture(void);   /* d3d8_device.c: the guest frame */

/* DOA2 Ultimate's stage glow (DOA2.xbe 0x2761C0 / 0x276830, what Yozakura
 * runs as its effect slot 5 once the scene is down), host side. On the Xbox
 * it is four passes over the frame buffer with pixel shaders of its own
 * (0x273D20):
 *   1. a bright pass into a 1 / div size target (0x274D70): one tap a texel
 *      with MIN / MAGFILTER 5 (GAUSSIANCUBIC: the NV2A's 3x3 kernel 1 2 1 /
 *      2 4 2 / 1 2 1 over 16 at frame texel steps, as xemu's
 *      hw/xbox/nv2a/pgraph/glsl/psh.c has it, gaussian3x3, commit
 *      ed6d2262), out = max(0, 2 * max(0, t - c0) - 1), c0 the threshold;
 *   2. a vertical blur into half the height (0x274540): taps at +-1 and +-3
 *      source texels, weights 1/3 and 1/6;
 *   3. the same blur across, into half the width;
 *   4. the result stretched over the frame, MODULATE2X by TFACTOR, added
 *      (ONE / ONE) (0x2761F0).
 * The guest's draws cannot do it here: the backend substitutes a host
 * target for a render-target texture only on stage 0 and without
 * combiners, and the frame buffer being drawn is not readable from the
 * guest side. The pass is asked for in the push buffer (NOP marker 0xAE,
 * nv2a_pgraph_d3d11.c), so it runs in order with the guest's draws. The
 * intermediate targets keep the Xbox's size, whatever the host resolution,
 * so the blur spreads as far on screen. DOA2U's fights draw into a 1440 x
 * 480 frame (0x281DA0 from 0x138E10: 2x horizontal supersampling, mode
 * 0xE65948 = 1), and CreateGlowTargets 0x275BE0 divides that: 480 x 160
 * for div 3, then 480 x 80 and 240 x 80. The bright pass's taps step by
 * that frame's texels too. (Until 2026-12-23 the targets were 160 lines x
 * the host's aspect wide and the bright pass a box over the whole target
 * texel: small highlights glowed at about half DOA2U's strength.)
 * Reflection resolution (2026-12-23) multiplies those sizes, as every
 * offscreen buffer's; the taps keep their distance on screen and each
 * blur tap averages the texels the Xbox's bilinear tap covered, so the
 * spread and strength stay and only the sharpness changes. The Bloom dip
 * switch (DIP_2U_BLOOM) turns the whole pass off. Every
 * D3D11 state it touches is put back. A finished frame that did not ask for it
 * (the stage left, as DOA2U's unload releases its post-FX) releases the
 * targets, so nothing of it outlives the stage. */

static ID3D11VertexShader *s_vs;
static ID3D11PixelShader *s_ps_bright, *s_ps_blur, *s_ps_add;
static ID3D11Buffer *s_cb;
static ID3D11SamplerState *s_smp;
static ID3D11BlendState *s_opaque, *s_additive;
static ID3D11DepthStencilState *s_nodepth;
static ID3D11RasterizerState *s_raster;
static struct { ID3D11Texture2D *tex; ID3D11RenderTargetView *rtv; ID3D11ShaderResourceView *srv; UINT w, h; } s_rt[3];
static int s_failed;
static int s_used;   /* the glow ran in the frame being drawn */
/* DOA2U's glow rect (0x275D20, markers 0xB4 / 0xB5): the rect of the
 * 640 x 480 screen as 0x275E70 gave it (its +-20 px margins included,
 * before the clamp); s_rect_on: 1 left / top set, 3 both: the next glow
 * reads the bright pass inside it (clamped) and lays the glow over its
 * inner part (20 px in) only */
static int s_rect[4], s_rect_on;
static ID3D11RasterizerState *s_raster_sc;

static const char s_source[] =
    "Texture2D src : register(t0);\n"
    "Texture2D fmask : register(t1);\n"
    "SamplerState smp : register(s0);\n"
    "cbuffer Glow : register(b0) { float4 p; float4 q; };\n"   /* p: threshold, gain, targets' scale, mask fighters in bright-pass (0/1); q: Xbox frame texel xy (bright), texel zw (blur) */
    "struct V { float4 pos : SV_POSITION; float2 uv : TEXCOORD0; };\n"
    "V vs(uint id : SV_VertexID) {\n"
    "  V o; float2 t = float2((id << 1) & 2, id & 2);\n"
    "  o.uv = t; o.pos = float4(t * float2(2, -2) + float2(-1, 1), 0, 1); return o;\n"
    "}\n"
    "float4 bright(V i) : SV_TARGET {\n"
    "  float3 c = 0;\n"
    "  [unroll] for (int y = -1; y <= 1; y++) [unroll] for (int x = -1; x <= 1; x++) {\n"
    "    float2 uv = i.uv + float2(x, y) * q.xy;\n"
    "    float3 s = src.SampleLevel(smp, uv, 0).rgb;\n"
    "    if (p.w > 0.5) s *= (1.0 - fmask.SampleLevel(smp, uv, 0).r);\n"
    "    c += s * ((2 - abs(x)) * (2 - abs(y)) / 16.0);\n"
    "  }\n"
    "  return float4(max(0, 2 * max(0, c - p.x) - 1), 1);\n"
    "}\n"
    "float4 blur(V i) : SV_TARGET {\n"
    "  float2 d = q.zw; float n = p.z; float3 a = 0, b = 0;\n"
    "  [loop] for (int k = 0; k < (int)n; k++) {\n"   /* the Xbox's tap covers 2 of its texels: 2n of ours, n bilinear taps */
    "    float2 o = d * (2 * k + 1), f = o + d * 2 * n;\n"
    "    a += src.SampleLevel(smp, i.uv + o, 0).rgb + src.SampleLevel(smp, i.uv - o, 0).rgb;\n"
    "    b += src.SampleLevel(smp, i.uv + f, 0).rgb + src.SampleLevel(smp, i.uv - f, 0).rgb;\n"
    "  }\n"
    "  return float4((a * (1.0 / 3.0) + b * (1.0 / 6.0)) / n, 1);\n"
    "}\n"
    "float4 add(V i) : SV_TARGET { return float4(src.SampleLevel(smp, i.uv, 0).rgb * p.y, 0); }\n";

static void fail(const char *what, HRESULT hr)
{
    fprintf(stderr, "[GLOW] %s failed (0x%08lX): the stage glow is off\n", what, (unsigned long)hr);
    fflush(stderr);
    s_failed = 1;
}

static int compile(ID3D11Device *dev, const char *entry, const char *profile, ID3DBlob **out)
{
    ID3DBlob *errors = NULL;
    HRESULT hr = D3DCompile(s_source, sizeof(s_source) - 1, "post_glow", NULL, NULL, entry, profile,
                            D3DCOMPILE_ENABLE_STRICTNESS | D3DCOMPILE_OPTIMIZATION_LEVEL3, 0, out, &errors);
    if (errors) {
        if (FAILED(hr)) fprintf(stderr, "[GLOW] %s: %s\n", entry, (const char *)ID3D10Blob_GetBufferPointer(errors));
        ID3D10Blob_Release(errors);
    }
    (void)dev;
    if (FAILED(hr)) { fail(entry, hr); return 0; }
    return 1;
}

static int make_ps(ID3D11Device *dev, const char *entry, ID3D11PixelShader **ps)
{
    ID3DBlob *b = NULL;
    HRESULT hr;
    if (!compile(dev, entry, "ps_4_0", &b)) return 0;
    hr = ID3D11Device_CreatePixelShader(dev, ID3D10Blob_GetBufferPointer(b), ID3D10Blob_GetBufferSize(b), NULL, ps);
    ID3D10Blob_Release(b);
    if (FAILED(hr)) { fail("CreatePixelShader", hr); return 0; }
    return 1;
}

static int prepare(ID3D11Device *dev)
{
    ID3DBlob *b = NULL;
    HRESULT hr;
    D3D11_BUFFER_DESC bd;
    D3D11_SAMPLER_DESC sd;
    D3D11_BLEND_DESC bl;
    D3D11_DEPTH_STENCIL_DESC ds;
    D3D11_RASTERIZER_DESC rd;
    if (s_vs) return 1;
    if (!compile(dev, "vs", "vs_4_0", &b)) return 0;
    hr = ID3D11Device_CreateVertexShader(dev, ID3D10Blob_GetBufferPointer(b), ID3D10Blob_GetBufferSize(b), NULL, &s_vs);
    ID3D10Blob_Release(b);
    if (FAILED(hr)) { s_vs = NULL; fail("CreateVertexShader", hr); return 0; }
    if (!make_ps(dev, "bright", &s_ps_bright) || !make_ps(dev, "blur", &s_ps_blur) || !make_ps(dev, "add", &s_ps_add))
        return 0;
    memset(&bd, 0, sizeof bd);
    bd.ByteWidth = 32; bd.Usage = D3D11_USAGE_DEFAULT; bd.BindFlags = D3D11_BIND_CONSTANT_BUFFER;
    if (FAILED(hr = ID3D11Device_CreateBuffer(dev, &bd, NULL, &s_cb))) { fail("CreateBuffer", hr); return 0; }
    memset(&sd, 0, sizeof sd);
    sd.Filter = D3D11_FILTER_MIN_MAG_MIP_LINEAR;
    sd.AddressU = sd.AddressV = sd.AddressW = D3D11_TEXTURE_ADDRESS_CLAMP;
    sd.MaxLOD = D3D11_FLOAT32_MAX;
    if (FAILED(hr = ID3D11Device_CreateSamplerState(dev, &sd, &s_smp))) { fail("CreateSamplerState", hr); return 0; }
    memset(&bl, 0, sizeof bl);
    bl.RenderTarget[0].RenderTargetWriteMask = D3D11_COLOR_WRITE_ENABLE_ALL;
    if (FAILED(hr = ID3D11Device_CreateBlendState(dev, &bl, &s_opaque))) { fail("CreateBlendState", hr); return 0; }
    bl.RenderTarget[0].BlendEnable = TRUE;
    bl.RenderTarget[0].SrcBlend = bl.RenderTarget[0].DestBlend = D3D11_BLEND_ONE;
    bl.RenderTarget[0].BlendOp = D3D11_BLEND_OP_ADD;
    bl.RenderTarget[0].SrcBlendAlpha = D3D11_BLEND_ZERO;
    bl.RenderTarget[0].DestBlendAlpha = D3D11_BLEND_ONE;
    bl.RenderTarget[0].BlendOpAlpha = D3D11_BLEND_OP_ADD;
    bl.RenderTarget[0].RenderTargetWriteMask = D3D11_COLOR_WRITE_ENABLE_RED | D3D11_COLOR_WRITE_ENABLE_GREEN |
                                               D3D11_COLOR_WRITE_ENABLE_BLUE;
    if (FAILED(hr = ID3D11Device_CreateBlendState(dev, &bl, &s_additive))) { fail("CreateBlendState", hr); return 0; }
    memset(&ds, 0, sizeof ds);
    if (FAILED(hr = ID3D11Device_CreateDepthStencilState(dev, &ds, &s_nodepth))) { fail("CreateDepthStencilState", hr); return 0; }
    memset(&rd, 0, sizeof rd);
    rd.FillMode = D3D11_FILL_SOLID; rd.CullMode = D3D11_CULL_NONE; rd.DepthClipEnable = TRUE;
    if (FAILED(hr = ID3D11Device_CreateRasterizerState(dev, &rd, &s_raster))) { fail("CreateRasterizerState", hr); return 0; }
    rd.ScissorEnable = TRUE;
    if (FAILED(hr = ID3D11Device_CreateRasterizerState(dev, &rd, &s_raster_sc))) { fail("CreateRasterizerState", hr); return 0; }
    return 1;
}

static void release_targets(void)
{
    int i;
    for (i = 0; i < 3; i++) {
        if (s_rt[i].srv) ID3D11ShaderResourceView_Release(s_rt[i].srv);
        if (s_rt[i].rtv) ID3D11RenderTargetView_Release(s_rt[i].rtv);
        if (s_rt[i].tex) ID3D11Texture2D_Release(s_rt[i].tex);
        memset(&s_rt[i], 0, sizeof s_rt[i]);
    }
}

static int target(ID3D11Device *dev, int i, UINT w, UINT h)
{
    D3D11_TEXTURE2D_DESC td;
    HRESULT hr;
    if (s_rt[i].tex && s_rt[i].w == w && s_rt[i].h == h) return 1;
    if (s_rt[i].srv) ID3D11ShaderResourceView_Release(s_rt[i].srv);
    if (s_rt[i].rtv) ID3D11RenderTargetView_Release(s_rt[i].rtv);
    if (s_rt[i].tex) ID3D11Texture2D_Release(s_rt[i].tex);
    memset(&s_rt[i], 0, sizeof s_rt[i]);
    memset(&td, 0, sizeof td);
    td.Width = w; td.Height = h; td.MipLevels = 1; td.ArraySize = 1;
    td.Format = DXGI_FORMAT_R8G8B8A8_UNORM;   /* 8 bits a channel, as the Xbox's targets */
    td.SampleDesc.Count = 1; td.Usage = D3D11_USAGE_DEFAULT;
    td.BindFlags = D3D11_BIND_RENDER_TARGET | D3D11_BIND_SHADER_RESOURCE;
    if (FAILED(hr = ID3D11Device_CreateTexture2D(dev, &td, NULL, &s_rt[i].tex)) ||
        FAILED(hr = ID3D11Device_CreateRenderTargetView(dev, (ID3D11Resource *)s_rt[i].tex, NULL, &s_rt[i].rtv)) ||
        FAILED(hr = ID3D11Device_CreateShaderResourceView(dev, (ID3D11Resource *)s_rt[i].tex, NULL, &s_rt[i].srv))) {
        fail("CreateTexture2D", hr);
        release_targets();
        return 0;
    }
    s_rt[i].w = w; s_rt[i].h = h;
    return 1;
}

static void pass(ID3D11DeviceContext *ctx, ID3D11RenderTargetView *rtv, UINT w, UINT h, ID3D11ShaderResourceView *srv,
                 ID3D11ShaderResourceView *mask_srv, ID3D11PixelShader *ps, const float cb[8])
{
    D3D11_VIEWPORT vp;
    ID3D11ShaderResourceView *none[2] = { NULL, NULL };
    ID3D11ShaderResourceView *srvs[2] = { srv, mask_srv };
    vp.TopLeftX = vp.TopLeftY = 0.0f; vp.Width = (float)w; vp.Height = (float)h; vp.MinDepth = 0.0f; vp.MaxDepth = 1.0f;
    ID3D11DeviceContext_PSSetShaderResources(ctx, 0, 2, none);
    ID3D11DeviceContext_OMSetRenderTargets(ctx, 1, &rtv, NULL);
    ID3D11DeviceContext_RSSetViewports(ctx, 1, &vp);
    ID3D11DeviceContext_UpdateSubresource(ctx, (ID3D11Resource *)s_cb, 0, NULL, cb, 0, 0);
    ID3D11DeviceContext_PSSetShaderResources(ctx, 0, mask_srv ? 2 : 1, srvs);
    ID3D11DeviceContext_PSSetShader(ctx, ps, NULL, 0);
    ID3D11DeviceContext_Draw(ctx, 3, 0);
}

void d3d8_post_glow(float threshold, float gain) { d3d8_post_glow_div(threshold, gain, 3u); }

void d3d8_post_glow_rect(int second, int x, int y)
{
    if (!second) { s_rect[0] = x; s_rect[1] = y; s_rect_on = 1; }
    else if (s_rect_on & 1) { s_rect[2] = x; s_rect[3] = y; s_rect_on = 3; }
}

/* a 640 x 480 rect (clamped to it) onto a w x h target, as a scissor */
static void scissor(ID3D11DeviceContext *ctx, int x0, int y0, int x1, int y1, UINT w, UINT h)
{
    D3D11_RECT r;
    if (x0 < 0) x0 = 0; if (y0 < 0) y0 = 0;
    if (x1 > 640) x1 = 640; if (y1 > 480) y1 = 480;
    r.left = (LONG)((float)x0 * (float)w / 640.0f);
    r.top = (LONG)((float)y0 * (float)h / 480.0f);
    r.right = (LONG)((float)x1 * (float)w / 640.0f + 0.999f);
    r.bottom = (LONG)((float)y1 * (float)h / 480.0f + 0.999f);
    if (r.right < r.left) r.right = r.left;
    if (r.bottom < r.top) r.bottom = r.top;
    ID3D11DeviceContext_RSSetScissorRects(ctx, 1, &r);
}

/* div: the bright pass's target is the Xbox's 1440 x 480 frame / div (DOA2U's
 * 0x2761C0 first two arguments: Yozakura 3, Cyclotron 5) */
#define GLOW_FRAME_W 1440u
#define GLOW_FRAME_H 480u
void d3d8_post_glow_div(float threshold, float gain, unsigned div)
{
    ID3D11Device *dev = d3d8_GetD3D11Device();
    ID3D11DeviceContext *ctx = d3d8_GetD3D11Context();
    ID3D11Texture2D *frame = d3d8_GetGuestTexture();
    ID3D11RenderTargetView *frame_rtv = d3d8_GetDefaultRTV();
    ID3D11ShaderResourceView *frame_srv = NULL;
    D3D11_TEXTURE2D_DESC fd;
    UINT w0, h0, w1, h1, sc;
    float cb[8];
    /* saved state */
    ID3D11RenderTargetView *o_rtv[D3D11_SIMULTANEOUS_RENDER_TARGET_COUNT];
    ID3D11DepthStencilView *o_dsv = NULL;
    D3D11_VIEWPORT o_vp[D3D11_VIEWPORT_AND_SCISSORRECT_OBJECT_COUNT_PER_PIPELINE];
    UINT o_nvp = D3D11_VIEWPORT_AND_SCISSORRECT_OBJECT_COUNT_PER_PIPELINE;
    ID3D11VertexShader *o_vs = NULL; ID3D11PixelShader *o_ps = NULL;
    ID3D11ClassInstance *o_vci[256], *o_pci[256]; UINT o_nvci = 256, o_npci = 256;
    ID3D11InputLayout *o_il = NULL; D3D11_PRIMITIVE_TOPOLOGY o_topo;
    ID3D11ShaderResourceView *o_srv[2] = { NULL, NULL }; ID3D11SamplerState *o_smp = NULL; ID3D11Buffer *o_cb = NULL;
    ID3D11BlendState *o_bs = NULL; FLOAT o_bf[4]; UINT o_mask;
    ID3D11DepthStencilState *o_dss = NULL; UINT o_ref;
    ID3D11RasterizerState *o_rs = NULL;
    UINT i;
    int rect = s_rect_on == 3, rc[4];
    int bloom_mode = dip_get(DIP_2U_BLOOM);
    ID3D11ShaderResourceView *mask_srv = NULL;
    D3D11_RECT o_sc[D3D11_VIEWPORT_AND_SCISSORRECT_OBJECT_COUNT_PER_PIPELINE];
    UINT o_nsc = D3D11_VIEWPORT_AND_SCISSORRECT_OBJECT_COUNT_PER_PIPELINE;

    memcpy(rc, s_rect, sizeof rc);
    s_rect_on = 0;
    if (bloom_mode == DIP_2U_BLOOM_OFF) return;
    if (bloom_mode == DIP_2U_BLOOM_STAGE) mask_srv = d3d8_GetFighterMaskSRV();
    if (div < 1u || div > 16u) div = 3u;
    h0 = GLOW_FRAME_H / div;
    if (s_failed || !dev || !ctx || !frame || !frame_rtv || d3d8_OffscreenTargetActive()) return;
    if (!prepare(dev)) return;
    ID3D11Texture2D_GetDesc(frame, &fd);
    if (fd.Width < 64 || fd.Height < 64) return;
    /* 1440 / div columns across the screen, 4:3 or 16:9 (the Xbox stretches the same frame) */
    w0 = GLOW_FRAME_W / div;
    w1 = w0; h1 = h0;
    d3d8_OffscreenScaledSize(&w1, &h1);
    sc = h1 / h0;
    w1 = w0 / 2 * sc; h1 = h0 / 2 * sc; w0 *= sc; h0 *= sc;
    s_used = 1;
    if (!target(dev, 0, w0, h0) || !target(dev, 1, w0, h1) || !target(dev, 2, w1, h1)) return;
    if (FAILED(ID3D11Device_CreateShaderResourceView(dev, (ID3D11Resource *)frame, NULL, &frame_srv))) return;

    ID3D11DeviceContext_OMGetRenderTargets(ctx, D3D11_SIMULTANEOUS_RENDER_TARGET_COUNT, o_rtv, &o_dsv);
    ID3D11DeviceContext_RSGetViewports(ctx, &o_nvp, o_vp);
    ID3D11DeviceContext_VSGetShader(ctx, &o_vs, o_vci, &o_nvci);
    ID3D11DeviceContext_PSGetShader(ctx, &o_ps, o_pci, &o_npci);
    ID3D11DeviceContext_IAGetInputLayout(ctx, &o_il);
    ID3D11DeviceContext_IAGetPrimitiveTopology(ctx, &o_topo);
    ID3D11DeviceContext_PSGetShaderResources(ctx, 0, 2, o_srv);
    ID3D11DeviceContext_PSGetSamplers(ctx, 0, 1, &o_smp);
    ID3D11DeviceContext_PSGetConstantBuffers(ctx, 0, 1, &o_cb);
    ID3D11DeviceContext_OMGetBlendState(ctx, &o_bs, o_bf, &o_mask);
    ID3D11DeviceContext_OMGetDepthStencilState(ctx, &o_dss, &o_ref);
    ID3D11DeviceContext_RSGetState(ctx, &o_rs);
    ID3D11DeviceContext_RSGetScissorRects(ctx, &o_nsc, o_sc);

    ID3D11DeviceContext_IASetInputLayout(ctx, NULL);
    ID3D11DeviceContext_IASetPrimitiveTopology(ctx, D3D11_PRIMITIVE_TOPOLOGY_TRIANGLELIST);
    ID3D11DeviceContext_VSSetShader(ctx, s_vs, NULL, 0);
    ID3D11DeviceContext_PSSetSamplers(ctx, 0, 1, &s_smp);
    ID3D11DeviceContext_PSSetConstantBuffers(ctx, 0, 1, &s_cb);
    ID3D11DeviceContext_OMSetDepthStencilState(ctx, s_nodepth, 0);
    ID3D11DeviceContext_RSSetState(ctx, s_raster);
    ID3D11DeviceContext_OMSetBlendState(ctx, s_opaque, NULL, 0xFFFFFFFFu);

    memset(cb, 0, sizeof cb);
    cb[0] = threshold; cb[1] = gain; cb[2] = (float)sc;
    cb[3] = mask_srv ? 1.0f : 0.0f;
    /* 1: bright pass, the 3x3 kernel at the Xbox frame's texel steps */
    cb[4] = 1.0f / (float)GLOW_FRAME_W;
    cb[5] = 1.0f / (float)GLOW_FRAME_H;
    if (rect) {   /* 0x2756F0 with a rect: the bright pass inside it, black elsewhere */
        static const FLOAT black[4] = { 0.0f, 0.0f, 0.0f, 1.0f };
        ID3D11DeviceContext_ClearRenderTargetView(ctx, s_rt[0].rtv, black);
        ID3D11DeviceContext_RSSetState(ctx, s_raster_sc);
        scissor(ctx, rc[0], rc[1], rc[2], rc[3], w0, h0);
    }
    pass(ctx, s_rt[0].rtv, w0, h0, frame_srv, mask_srv, s_ps_bright, cb);
    if (rect) ID3D11DeviceContext_RSSetState(ctx, s_raster);
    /* 2: down, into half the height; 3: across, into half the width */
    cb[4] = cb[5] = 0.0f;
    cb[6] = 0.0f; cb[7] = 1.0f / (float)h0;
    pass(ctx, s_rt[1].rtv, w0, h1, s_rt[0].srv, NULL, s_ps_blur, cb);
    cb[6] = 1.0f / (float)w0; cb[7] = 0.0f;
    pass(ctx, s_rt[2].rtv, w1, h1, s_rt[1].srv, NULL, s_ps_blur, cb);
    /* 4: over the frame */
    ID3D11DeviceContext_OMSetBlendState(ctx, s_additive, NULL, 0xFFFFFFFFu);
    if (rect) {   /* CompositeGlow inside the rect's inner part (0x275D20's +0xA0) */
        ID3D11DeviceContext_RSSetState(ctx, s_raster_sc);
        scissor(ctx, rc[0] + 20, rc[1] + 20, rc[2] - 20, rc[3] - 20, fd.Width, fd.Height);
    }
    pass(ctx, frame_rtv, fd.Width, fd.Height, s_rt[2].srv, NULL, s_ps_add, cb);

    {   ID3D11ShaderResourceView *none[2] = { NULL, NULL }; ID3D11DeviceContext_PSSetShaderResources(ctx, 0, 2, none); }
    ID3D11DeviceContext_OMSetRenderTargets(ctx, D3D11_SIMULTANEOUS_RENDER_TARGET_COUNT, o_rtv, o_dsv);
    ID3D11DeviceContext_RSSetViewports(ctx, o_nvp, o_vp);
    ID3D11DeviceContext_VSSetShader(ctx, o_vs, o_vci, o_nvci);
    ID3D11DeviceContext_PSSetShader(ctx, o_ps, o_pci, o_npci);
    ID3D11DeviceContext_IASetInputLayout(ctx, o_il);
    ID3D11DeviceContext_IASetPrimitiveTopology(ctx, o_topo);
    ID3D11DeviceContext_PSSetShaderResources(ctx, 0, 2, o_srv);
    ID3D11DeviceContext_PSSetSamplers(ctx, 0, 1, &o_smp);
    ID3D11DeviceContext_PSSetConstantBuffers(ctx, 0, 1, &o_cb);
    ID3D11DeviceContext_OMSetBlendState(ctx, o_bs, o_bf, o_mask);
    ID3D11DeviceContext_OMSetDepthStencilState(ctx, o_dss, o_ref);
    ID3D11DeviceContext_RSSetState(ctx, o_rs);
    ID3D11DeviceContext_RSSetScissorRects(ctx, o_nsc, o_nsc ? o_sc : NULL);
    for (i = 0; i < D3D11_SIMULTANEOUS_RENDER_TARGET_COUNT; i++) if (o_rtv[i]) ID3D11RenderTargetView_Release(o_rtv[i]);
    if (o_dsv) ID3D11DepthStencilView_Release(o_dsv);
    if (o_vs) ID3D11VertexShader_Release(o_vs);
    if (o_ps) ID3D11PixelShader_Release(o_ps);
    for (i = 0; i < o_nvci; i++) if (o_vci[i]) ID3D11ClassInstance_Release(o_vci[i]);
    for (i = 0; i < o_npci; i++) if (o_pci[i]) ID3D11ClassInstance_Release(o_pci[i]);
    if (o_il) ID3D11InputLayout_Release(o_il);
    if (o_srv[0]) ID3D11ShaderResourceView_Release(o_srv[0]);
    if (o_srv[1]) ID3D11ShaderResourceView_Release(o_srv[1]);
    if (o_smp) ID3D11SamplerState_Release(o_smp);
    if (o_cb) ID3D11Buffer_Release(o_cb);
    if (o_bs) ID3D11BlendState_Release(o_bs);
    if (o_dss) ID3D11DepthStencilState_Release(o_dss);
    if (o_rs) ID3D11RasterizerState_Release(o_rs);
    ID3D11ShaderResourceView_Release(frame_srv);
    d3d8_BindInvalidate();   /* the next draw rebinds its own shaders, layout, buffers and textures */
}

/* DOA2U's visibility tests (D3DDevice_BeginVisibilityTest /
 * EndVisibilityTest / GetVisibilityTestResult), which its lens flare counts
 * the sun's pixels with (0x276D40, d2s_fx_lensflare.c). The guest asks with
 * NOP markers 0xB0 (begin) / 0xB1 (end), the test's id in bits 0-7, around
 * its draws (nv2a_pgraph_d3d11.c), so the queries bracket them in order; a
 * D3D11 occlusion query each. The result is collected without a stall when
 * the GPU has it (the next begin of the id, a frame's end) and read by the
 * guest a frame or so later, as DOA2U reads its own: each new result bumps
 * the id's sequence number. A test begun while the last is in flight is
 * dropped (DOA2U skips a test whose last is pending). */
#define OCC_N 32u
static ID3D11Query *s_occ[OCC_N];
static unsigned char s_occ_state[OCC_N];   /* 0 idle, 1 open, 2 in flight */
static volatile unsigned s_occ_px[OCC_N], s_occ_seq[OCC_N];

static void occ_collect(ID3D11DeviceContext *ctx, unsigned i)
{
    UINT64 n = 0;
    if (s_occ_state[i] != 2u || !s_occ[i]) return;
    if (ID3D11DeviceContext_GetData(ctx, (ID3D11Asynchronous *)s_occ[i], &n, sizeof n,
                                    D3D11_ASYNC_GETDATA_DONOTFLUSH) != S_OK) return;
    s_occ_px[i] = n > 0xFFFFFFFFull ? 0xFFFFFFFFu : (unsigned)n;
    s_occ_seq[i]++;
    s_occ_state[i] = 0;
}

void d3d8_occlusion_begin(unsigned id)
{
    ID3D11Device *dev = d3d8_GetD3D11Device();
    ID3D11DeviceContext *ctx = d3d8_GetD3D11Context();
    unsigned i = id % OCC_N;
    if (!dev || !ctx) return;
    occ_collect(ctx, i);
    if (s_occ_state[i] != 0u) return;
    if (!s_occ[i]) {
        D3D11_QUERY_DESC d;
        d.Query = D3D11_QUERY_OCCLUSION;
        d.MiscFlags = 0;
        if (FAILED(ID3D11Device_CreateQuery(dev, &d, &s_occ[i]))) { s_occ[i] = NULL; return; }
    }
    ID3D11DeviceContext_Begin(ctx, (ID3D11Asynchronous *)s_occ[i]);
    s_occ_state[i] = 1;
}

void d3d8_occlusion_end(unsigned id)
{
    ID3D11DeviceContext *ctx = d3d8_GetD3D11Context();
    unsigned i = id % OCC_N;
    if (!ctx || s_occ_state[i] != 1u) return;
    ID3D11DeviceContext_End(ctx, (ID3D11Asynchronous *)s_occ[i]);
    s_occ_state[i] = 2;
}

unsigned d3d8_occlusion_result(unsigned id, unsigned *seq)
{
    unsigned i = id % OCC_N;
    if (seq) *seq = s_occ_seq[i];
    return s_occ_px[i];
}

/* DOA2U's shimmer (DOA2.xbe 0x27AED0 / 0x27B070, pixel shader 0x7AF5D8;
 * d2s_fx_shimmer.c), host side. On the Xbox 0x27B070 draws the frame
 * buffer into the shimmer's target through a pixel shader: stage 0 the
 * noise texture (G = 0x80 - amp / 2 + Random() % amp, R 0x80, B 0xFF) at
 * uv * tile + scroll, stages 1 / 2 DOTPRODUCT / DOT_ST (signed D3D
 * mapping) with the rows (0.015 W, 0, u) and (0, 0.015 H, v), so the
 * frame is sampled at (u, v + 0.015 * n): a vertical ripple. The guest
 * cannot read the frame, so marker 0xB2 (id in bits 0-3) runs that pass
 * here into the host target of the shimmer's guest texture (the key it
 * gave d3d8_shimmer_set); later draws that sample that texture get the
 * host target (nv2a_pgraph_d3d11.c). Marker 0xB3 (id, alpha in bits 8-15)
 * lays the target over the frame at that alpha (0x27C400's screen quad).
 * rollback.491: with its stage-1 mask, the stage texture the guest binds
 * on stage 1 for the marker (Cyclotron's texture 100, which keeps the
 * haze to the gate's glow). Its alpha, across the screen (u, v 0..1,
 * clamped), multiplies the overlay's, as 0x27C400's stage 1 does
 * (ALPHAOP MODULATE TEXTURE, CURRENT; colour CURRENT). Every D3D11 state
 * touched is put back. */
#define SHIM_N 4u
static const char s_shim_source[] =
    "Texture2D src : register(t0);\n"
    "Texture2D nz : register(t1);\n"
    "SamplerState smp : register(s0);\n"
    "SamplerState wrp : register(s1);\n"
    "cbuffer Shim : register(b0) { float4 p; float4 q; };\n"   /* p: scroll uv, tile uv; q: scale, alpha */
    "struct V { float4 pos : SV_POSITION; float2 uv : TEXCOORD0; };\n"
    "V vs(uint id : SV_VertexID) {\n"
    "  V o; float2 t = float2((id << 1) & 2, id & 2);\n"
    "  o.uv = t; o.pos = float4(t * float2(2, -2) + float2(-1, 1), 0, 1); return o;\n"
    "}\n"
    "float4 distort(V i) : SV_TARGET {\n"
    "  float g = nz.SampleLevel(wrp, p.xy + i.uv * p.zw, 0).r;\n"
    "  float n = (g * 255.0 - 128.0) / 127.0;\n"
    "  return float4(src.SampleLevel(smp, i.uv + float2(0, q.x * n), 0).rgb, 1);\n"
    "}\n"
    "float4 over(V i) : SV_TARGET {\n"
    "  float m = q.z > 0.5 ? nz.SampleLevel(smp, i.uv, 0).a : 1.0;\n"
    "  return float4(src.SampleLevel(smp, i.uv, 0).rgb, q.y * m);\n"
    "}\n";
static ID3D11VertexShader *s_shim_vs;
static ID3D11PixelShader *s_shim_ps_distort, *s_shim_ps_over;
static ID3D11SamplerState *s_shim_wrap;
static ID3D11BlendState *s_shim_alpha;
static int s_shim_failed;
static struct {
    uint32_t key; float su, sv, tu, tv, scale; unsigned amp, nw, nh, w, h;   /* w, h: the target's size on the Xbox */
    ID3D11Texture2D *noise; ID3D11ShaderResourceView *noise_srv; unsigned made_amp, made_w, made_h;
} s_shim[SHIM_N];

void d3d8_shimmer_set(unsigned id, uint32_t key, float su, float sv, float tu, float tv, float scale,
                      unsigned amp, unsigned nw, unsigned nh, unsigned w, unsigned h)
{
    unsigned i = id % SHIM_N;
    s_shim[i].key = key; s_shim[i].su = su; s_shim[i].sv = sv; s_shim[i].tu = tu; s_shim[i].tv = tv;
    s_shim[i].scale = scale; s_shim[i].amp = amp; s_shim[i].nw = nw; s_shim[i].nh = nh;
    s_shim[i].w = w; s_shim[i].h = h;
}

static int shim_blob(const char *entry, const char *profile, ID3DBlob **out)
{
    ID3DBlob *errors = NULL;
    HRESULT hr = D3DCompile(s_shim_source, sizeof(s_shim_source) - 1, "shimmer", NULL, NULL, entry, profile,
                            D3DCOMPILE_ENABLE_STRICTNESS | D3DCOMPILE_OPTIMIZATION_LEVEL3, 0, out, &errors);
    if (errors) {
        if (FAILED(hr)) fprintf(stderr, "[SHIMMER] %s: %s\n", entry, (const char *)ID3D10Blob_GetBufferPointer(errors));
        ID3D10Blob_Release(errors);
    }
    if (FAILED(hr)) { fprintf(stderr, "[SHIMMER] %s failed: the shimmer is off\n", entry); s_shim_failed = 1; return 0; }
    return 1;
}

static int shim_prepare(ID3D11Device *dev)
{
    ID3DBlob *b = NULL;
    D3D11_SAMPLER_DESC sd;
    D3D11_BLEND_DESC bl;
    if (s_shim_vs) return 1;
    if (s_shim_failed || !prepare(dev)) return 0;   /* the glow's buffer, sampler and states */
    if (!shim_blob("vs", "vs_4_0", &b)) return 0;
    if (FAILED(ID3D11Device_CreateVertexShader(dev, ID3D10Blob_GetBufferPointer(b), ID3D10Blob_GetBufferSize(b), NULL, &s_shim_vs)))
        { s_shim_vs = NULL; ID3D10Blob_Release(b); s_shim_failed = 1; return 0; }
    ID3D10Blob_Release(b);
    if (!shim_blob("distort", "ps_4_0", &b)) return 0;
    if (FAILED(ID3D11Device_CreatePixelShader(dev, ID3D10Blob_GetBufferPointer(b), ID3D10Blob_GetBufferSize(b), NULL, &s_shim_ps_distort)))
        { s_shim_ps_distort = NULL; s_shim_failed = 1; }
    ID3D10Blob_Release(b);
    if (s_shim_failed || !shim_blob("over", "ps_4_0", &b)) return 0;
    if (FAILED(ID3D11Device_CreatePixelShader(dev, ID3D10Blob_GetBufferPointer(b), ID3D10Blob_GetBufferSize(b), NULL, &s_shim_ps_over)))
        { s_shim_ps_over = NULL; s_shim_failed = 1; }
    ID3D10Blob_Release(b);
    if (s_shim_failed) return 0;
    memset(&sd, 0, sizeof sd);
    sd.Filter = D3D11_FILTER_MIN_MAG_MIP_LINEAR;
    sd.AddressU = sd.AddressV = sd.AddressW = D3D11_TEXTURE_ADDRESS_WRAP;
    sd.MaxLOD = D3D11_FLOAT32_MAX;
    if (FAILED(ID3D11Device_CreateSamplerState(dev, &sd, &s_shim_wrap))) { s_shim_wrap = NULL; s_shim_failed = 1; return 0; }
    memset(&bl, 0, sizeof bl);
    bl.RenderTarget[0].BlendEnable = TRUE;
    bl.RenderTarget[0].SrcBlend = D3D11_BLEND_SRC_ALPHA;
    bl.RenderTarget[0].DestBlend = D3D11_BLEND_INV_SRC_ALPHA;
    bl.RenderTarget[0].BlendOp = D3D11_BLEND_OP_ADD;
    bl.RenderTarget[0].SrcBlendAlpha = D3D11_BLEND_ZERO;
    bl.RenderTarget[0].DestBlendAlpha = D3D11_BLEND_ONE;
    bl.RenderTarget[0].BlendOpAlpha = D3D11_BLEND_OP_ADD;
    bl.RenderTarget[0].RenderTargetWriteMask = D3D11_COLOR_WRITE_ENABLE_RED | D3D11_COLOR_WRITE_ENABLE_GREEN |
                                               D3D11_COLOR_WRITE_ENABLE_BLUE;
    if (FAILED(ID3D11Device_CreateBlendState(dev, &bl, &s_shim_alpha))) { s_shim_alpha = NULL; s_shim_failed = 1; return 0; }
    return 1;
}

/* 0x27AED0's noise: one byte (G) a texel, the CRT's LCG as Core::Math::Random */
static int shim_noise(ID3D11Device *dev, unsigned i)
{
    D3D11_TEXTURE2D_DESC td;
    D3D11_SUBRESOURCE_DATA sr;
    unsigned w = s_shim[i].nw, h = s_shim[i].nh, amp = s_shim[i].amp, k;
    static uint32_t seed = 1;
    unsigned char *px;
    if (s_shim[i].noise && s_shim[i].made_amp == amp && s_shim[i].made_w == w && s_shim[i].made_h == h) return 1;
    if (s_shim[i].noise_srv) { ID3D11ShaderResourceView_Release(s_shim[i].noise_srv); s_shim[i].noise_srv = NULL; }
    if (s_shim[i].noise) { ID3D11Texture2D_Release(s_shim[i].noise); s_shim[i].noise = NULL; }
    if (!w || !h || w > 1024u || h > 1024u || !amp) return 0;
    px = (unsigned char *)malloc((size_t)w * h);
    if (!px) return 0;
    for (k = 0; k < w * h; k++) {
        seed = seed * 0x343FDu + 0x269EC3u;
        px[k] = (unsigned char)(0x80u - ((amp & 0x1FEu) >> 1) + ((((seed >> 16) & 0x7FFFu) % amp) & 0xFFu));
    }
    memset(&td, 0, sizeof td);
    td.Width = w; td.Height = h; td.MipLevels = 1; td.ArraySize = 1;
    td.Format = DXGI_FORMAT_R8_UNORM; td.SampleDesc.Count = 1; td.Usage = D3D11_USAGE_IMMUTABLE;
    td.BindFlags = D3D11_BIND_SHADER_RESOURCE;
    sr.pSysMem = px; sr.SysMemPitch = w; sr.SysMemSlicePitch = 0;
    if (FAILED(ID3D11Device_CreateTexture2D(dev, &td, &sr, &s_shim[i].noise)) ||
        FAILED(ID3D11Device_CreateShaderResourceView(dev, (ID3D11Resource *)s_shim[i].noise, NULL, &s_shim[i].noise_srv))) {
        if (s_shim[i].noise) ID3D11Texture2D_Release(s_shim[i].noise);
        s_shim[i].noise = NULL; s_shim[i].noise_srv = NULL;
        free(px);
        return 0;
    }
    free(px);
    s_shim[i].made_amp = amp; s_shim[i].made_w = w; s_shim[i].made_h = h;
    return 1;
}

typedef struct {
    ID3D11RenderTargetView *rtv[D3D11_SIMULTANEOUS_RENDER_TARGET_COUNT];
    ID3D11DepthStencilView *dsv;
    D3D11_VIEWPORT vp[D3D11_VIEWPORT_AND_SCISSORRECT_OBJECT_COUNT_PER_PIPELINE]; UINT nvp;
    ID3D11VertexShader *vs; ID3D11PixelShader *ps;
    ID3D11ClassInstance *vci[256], *pci[256]; UINT nvci, npci;
    ID3D11InputLayout *il; D3D11_PRIMITIVE_TOPOLOGY topo;
    ID3D11ShaderResourceView *srv[2]; ID3D11SamplerState *smp[2]; ID3D11Buffer *cb;
    ID3D11BlendState *bs; FLOAT bf[4]; UINT mask;
    ID3D11DepthStencilState *dss; UINT ref;
    ID3D11RasterizerState *rs;
} ShimSaved;

static void shim_save(ID3D11DeviceContext *ctx, ShimSaved *o)
{
    memset(o, 0, sizeof *o);
    o->nvp = D3D11_VIEWPORT_AND_SCISSORRECT_OBJECT_COUNT_PER_PIPELINE; o->nvci = o->npci = 256;
    ID3D11DeviceContext_OMGetRenderTargets(ctx, D3D11_SIMULTANEOUS_RENDER_TARGET_COUNT, o->rtv, &o->dsv);
    ID3D11DeviceContext_RSGetViewports(ctx, &o->nvp, o->vp);
    ID3D11DeviceContext_VSGetShader(ctx, &o->vs, o->vci, &o->nvci);
    ID3D11DeviceContext_PSGetShader(ctx, &o->ps, o->pci, &o->npci);
    ID3D11DeviceContext_IAGetInputLayout(ctx, &o->il);
    ID3D11DeviceContext_IAGetPrimitiveTopology(ctx, &o->topo);
    ID3D11DeviceContext_PSGetShaderResources(ctx, 0, 2, o->srv);
    ID3D11DeviceContext_PSGetSamplers(ctx, 0, 2, o->smp);
    ID3D11DeviceContext_PSGetConstantBuffers(ctx, 0, 1, &o->cb);
    ID3D11DeviceContext_OMGetBlendState(ctx, &o->bs, o->bf, &o->mask);
    ID3D11DeviceContext_OMGetDepthStencilState(ctx, &o->dss, &o->ref);
    ID3D11DeviceContext_RSGetState(ctx, &o->rs);
}

static void shim_restore(ID3D11DeviceContext *ctx, ShimSaved *o)
{
    UINT i;
    ID3D11ShaderResourceView *none[2] = { NULL, NULL };
    ID3D11DeviceContext_PSSetShaderResources(ctx, 0, 2, none);
    ID3D11DeviceContext_OMSetRenderTargets(ctx, D3D11_SIMULTANEOUS_RENDER_TARGET_COUNT, o->rtv, o->dsv);
    ID3D11DeviceContext_RSSetViewports(ctx, o->nvp, o->vp);
    ID3D11DeviceContext_VSSetShader(ctx, o->vs, o->vci, o->nvci);
    ID3D11DeviceContext_PSSetShader(ctx, o->ps, o->pci, o->npci);
    ID3D11DeviceContext_IASetInputLayout(ctx, o->il);
    ID3D11DeviceContext_IASetPrimitiveTopology(ctx, o->topo);
    ID3D11DeviceContext_PSSetShaderResources(ctx, 0, 2, o->srv);
    ID3D11DeviceContext_PSSetSamplers(ctx, 0, 2, o->smp);
    ID3D11DeviceContext_PSSetConstantBuffers(ctx, 0, 1, &o->cb);
    ID3D11DeviceContext_OMSetBlendState(ctx, o->bs, o->bf, o->mask);
    ID3D11DeviceContext_OMSetDepthStencilState(ctx, o->dss, o->ref);
    ID3D11DeviceContext_RSSetState(ctx, o->rs);
    for (i = 0; i < D3D11_SIMULTANEOUS_RENDER_TARGET_COUNT; i++) if (o->rtv[i]) ID3D11RenderTargetView_Release(o->rtv[i]);
    if (o->dsv) ID3D11DepthStencilView_Release(o->dsv);
    if (o->vs) ID3D11VertexShader_Release(o->vs);
    if (o->ps) ID3D11PixelShader_Release(o->ps);
    for (i = 0; i < o->nvci; i++) if (o->vci[i]) ID3D11ClassInstance_Release(o->vci[i]);
    for (i = 0; i < o->npci; i++) if (o->pci[i]) ID3D11ClassInstance_Release(o->pci[i]);
    if (o->il) ID3D11InputLayout_Release(o->il);
    for (i = 0; i < 2; i++) {
        if (o->srv[i]) ID3D11ShaderResourceView_Release(o->srv[i]);
        if (o->smp[i]) ID3D11SamplerState_Release(o->smp[i]);
    }
    if (o->cb) ID3D11Buffer_Release(o->cb);
    if (o->bs) ID3D11BlendState_Release(o->bs);
    if (o->dss) ID3D11DepthStencilState_Release(o->dss);
    if (o->rs) ID3D11RasterizerState_Release(o->rs);
    d3d8_BindInvalidate();
}

static void shim_draw(ID3D11DeviceContext *ctx, ID3D11RenderTargetView *rtv, UINT w, UINT h,
                      ID3D11ShaderResourceView *src, ID3D11ShaderResourceView *nz,
                      ID3D11PixelShader *ps, ID3D11BlendState *bs, const float cb[8])
{
    D3D11_VIEWPORT vp;
    ID3D11ShaderResourceView *srvs[2], *none[2] = { NULL, NULL };
    ID3D11SamplerState *smps[2];
    vp.TopLeftX = vp.TopLeftY = 0.0f; vp.Width = (float)w; vp.Height = (float)h; vp.MinDepth = 0.0f; vp.MaxDepth = 1.0f;
    srvs[0] = src; srvs[1] = nz; smps[0] = s_smp; smps[1] = s_shim_wrap;
    ID3D11DeviceContext_PSSetShaderResources(ctx, 0, 2, none);
    ID3D11DeviceContext_OMSetRenderTargets(ctx, 1, &rtv, NULL);
    ID3D11DeviceContext_RSSetViewports(ctx, 1, &vp);
    ID3D11DeviceContext_IASetInputLayout(ctx, NULL);
    ID3D11DeviceContext_IASetPrimitiveTopology(ctx, D3D11_PRIMITIVE_TOPOLOGY_TRIANGLELIST);
    ID3D11DeviceContext_VSSetShader(ctx, s_shim_vs, NULL, 0);
    ID3D11DeviceContext_PSSetSamplers(ctx, 0, 2, smps);
    ID3D11DeviceContext_UpdateSubresource(ctx, (ID3D11Resource *)s_cb, 0, NULL, cb, 0, 0);
    ID3D11DeviceContext_PSSetConstantBuffers(ctx, 0, 1, &s_cb);
    ID3D11DeviceContext_OMSetDepthStencilState(ctx, s_nodepth, 0);
    ID3D11DeviceContext_RSSetState(ctx, s_raster);
    ID3D11DeviceContext_OMSetBlendState(ctx, bs, NULL, 0xFFFFFFFFu);
    ID3D11DeviceContext_PSSetShaderResources(ctx, 0, 2, srvs);
    ID3D11DeviceContext_PSSetShader(ctx, ps, NULL, 0);
    ID3D11DeviceContext_Draw(ctx, 3, 0);
}

/* marker 0xB2: the frame through the noise into the shimmer's host target */
void d3d8_shimmer_capture(unsigned id)
{
    ID3D11Device *dev = d3d8_GetD3D11Device();
    ID3D11DeviceContext *ctx = d3d8_GetD3D11Context();
    ID3D11Texture2D *frame = d3d8_GetGuestTexture();
    ID3D11ShaderResourceView *frame_srv = NULL;
    ID3D11RenderTargetView *t_rtv = NULL;
    ID3D11DepthStencilView *t_dsv = NULL;
    D3D11_TEXTURE2D_DESC fd;
    UINT tw, th;
    ShimSaved sv;
    unsigned i = id % SHIM_N;
    float cb[8];
    if (!dev || !ctx || !frame || !s_shim[i].key || d3d8_OffscreenTargetActive()) return;
    if (!shim_prepare(dev) || !shim_noise(dev, i)) return;
    ID3D11Texture2D_GetDesc(frame, &fd);
    if (fd.Width < 64 || fd.Height < 64) return;
    if (FAILED(ID3D11Device_CreateShaderResourceView(dev, (ID3D11Resource *)frame, NULL, &frame_srv))) return;
    shim_save(ctx, &sv);
    tw = s_shim[i].w; th = s_shim[i].h;
    if (!tw || !th || tw > 2048u || th > 2048u) { tw = 512; th = 512; }
    d3d8_OffscreenScaledSize(&tw, &th);
    if (d3d8_SetOffscreenTarget(s_shim[i].key, tw, th)) {
        ID3D11DeviceContext_OMGetRenderTargets(ctx, 1, &t_rtv, &t_dsv);
        if (t_rtv) {
            memset(cb, 0, sizeof cb);
            cb[0] = s_shim[i].su; cb[1] = s_shim[i].sv; cb[2] = s_shim[i].tu; cb[3] = s_shim[i].tv;
            cb[4] = s_shim[i].scale; cb[5] = 1.0f;
            shim_draw(ctx, t_rtv, tw, th, frame_srv, s_shim[i].noise_srv, s_shim_ps_distort, s_opaque, cb);
            ID3D11RenderTargetView_Release(t_rtv);
        }
        if (t_dsv) ID3D11DepthStencilView_Release(t_dsv);
        d3d8_RestoreDefaultTarget();
    }
    shim_restore(ctx, &sv);
    ID3D11ShaderResourceView_Release(frame_srv);
}

/* marker 0xB3: the target over the frame at alpha (0x27C400's quad);
 * mask: stage 1's texture, NULL none */
void d3d8_shimmer_overlay(unsigned id, float alpha, ID3D11ShaderResourceView *mask)
{
    ID3D11Device *dev = d3d8_GetD3D11Device();
    ID3D11DeviceContext *ctx = d3d8_GetD3D11Context();
    ID3D11Texture2D *frame = d3d8_GetGuestTexture();
    ID3D11RenderTargetView *frame_rtv = d3d8_GetDefaultRTV();
    ID3D11ShaderResourceView *t_srv = NULL;
    D3D11_TEXTURE2D_DESC fd;
    ShimSaved sv;
    unsigned i = id % SHIM_N;
    float cb[8];
    if (!dev || !ctx || !frame || !frame_rtv || !s_shim[i].key || d3d8_OffscreenTargetActive()) return;
    if (!shim_prepare(dev) || !d3d8_HasOffscreenTexture(s_shim[i].key)) return;
    ID3D11Texture2D_GetDesc(frame, &fd);
    shim_save(ctx, &sv);
    /* the target's view, through the binding the draws use */
    if (d3d8_BindOffscreenTexture(s_shim[i].key, 0)) ID3D11DeviceContext_PSGetShaderResources(ctx, 0, 1, &t_srv);
    if (t_srv) {
        memset(cb, 0, sizeof cb);
        cb[5] = alpha;
        cb[6] = mask ? 1.0f : 0.0f;
        shim_draw(ctx, frame_rtv, fd.Width, fd.Height, t_srv, mask, s_shim_ps_over, s_shim_alpha, cb);
        ID3D11ShaderResourceView_Release(t_srv);
    }
    shim_restore(ctx, &sv);
}

static void shim_shutdown(void)
{
    unsigned i;
    for (i = 0; i < SHIM_N; i++) {
        if (s_shim[i].noise_srv) ID3D11ShaderResourceView_Release(s_shim[i].noise_srv);
        if (s_shim[i].noise) ID3D11Texture2D_Release(s_shim[i].noise);
        memset(&s_shim[i], 0, sizeof s_shim[i]);
    }
    if (s_shim_vs) { ID3D11VertexShader_Release(s_shim_vs); s_shim_vs = NULL; }
    if (s_shim_ps_distort) { ID3D11PixelShader_Release(s_shim_ps_distort); s_shim_ps_distort = NULL; }
    if (s_shim_ps_over) { ID3D11PixelShader_Release(s_shim_ps_over); s_shim_ps_over = NULL; }
    if (s_shim_wrap) { ID3D11SamplerState_Release(s_shim_wrap); s_shim_wrap = NULL; }
    if (s_shim_alpha) { ID3D11BlendState_Release(s_shim_alpha); s_shim_alpha = NULL; }
    s_shim_failed = 0;
}

void d3d8_post_glow_frame_end(void)
{
    ID3D11DeviceContext *ctx = d3d8_GetD3D11Context();
    unsigned i;
    if (!s_used && s_rt[0].tex) release_targets();
    s_used = 0;
    if (ctx) for (i = 0; i < OCC_N; i++) occ_collect(ctx, i);
}

void d3d8_post_glow_shutdown(void)
{
    unsigned i;
    shim_shutdown();
    release_targets();
    for (i = 0; i < OCC_N; i++) {
        if (s_occ[i]) { ID3D11Query_Release(s_occ[i]); s_occ[i] = NULL; }
        s_occ_state[i] = 0;
    }
    if (s_vs) { ID3D11VertexShader_Release(s_vs); s_vs = NULL; }
    if (s_ps_bright) { ID3D11PixelShader_Release(s_ps_bright); s_ps_bright = NULL; }
    if (s_ps_blur) { ID3D11PixelShader_Release(s_ps_blur); s_ps_blur = NULL; }
    if (s_ps_add) { ID3D11PixelShader_Release(s_ps_add); s_ps_add = NULL; }
    if (s_cb) { ID3D11Buffer_Release(s_cb); s_cb = NULL; }
    if (s_smp) { ID3D11SamplerState_Release(s_smp); s_smp = NULL; }
    if (s_opaque) { ID3D11BlendState_Release(s_opaque); s_opaque = NULL; }
    if (s_additive) { ID3D11BlendState_Release(s_additive); s_additive = NULL; }
    if (s_nodepth) { ID3D11DepthStencilState_Release(s_nodepth); s_nodepth = NULL; }
    if (s_raster) { ID3D11RasterizerState_Release(s_raster); s_raster = NULL; }
    if (s_raster_sc) { ID3D11RasterizerState_Release(s_raster_sc); s_raster_sc = NULL; }
    s_failed = 0;
}
