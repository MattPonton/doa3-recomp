#include "d3d8_internal.h"
#include "d3d8_post_glow.h"
#include <d3dcompiler.h>
#include <stdio.h>
#include <string.h>

ID3D11Texture2D *d3d8_GetGuestTexture(void);   /* d3d8_device.c: the guest frame */

/* DOA2 Ultimate's stage glow (DOA2.xbe 0x2761C0 / 0x276830, what Yozakura
 * runs as its effect slot 5 once the scene is down), host side. On the Xbox
 * it is four passes over the frame buffer with pixel shaders of its own
 * (0x273D20):
 *   1. a bright pass into a third-size target (0x274D70): one bilinear tap
 *      a texel, out = max(0, 2 * max(0, t - c0) - 1), c0 the threshold;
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
 * intermediate targets keep the Xbox's 480 lines (160, then 80), whatever
 * the host resolution, so the blur spreads as far on screen; the bright
 * pass averages the host pixels each Xbox pixel stood for. Every D3D11
 * state it touches is put back. A finished frame that did not ask for it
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

static const char s_source[] =
    "Texture2D src : register(t0);\n"
    "SamplerState smp : register(s0);\n"
    "cbuffer Glow : register(b0) { float4 p; float4 q; };\n"   /* p: threshold, gain; q: step xy (bright), texel zw (blur) */
    "struct V { float4 pos : SV_POSITION; float2 uv : TEXCOORD0; };\n"
    "V vs(uint id : SV_VertexID) {\n"
    "  V o; float2 t = float2((id << 1) & 2, id & 2);\n"
    "  o.uv = t; o.pos = float4(t * float2(2, -2) + float2(-1, 1), 0, 1); return o;\n"
    "}\n"
    "float4 bright(V i) : SV_TARGET {\n"
    "  float3 c = 0;\n"
    "  [unroll] for (int y = -1; y <= 1; y++) [unroll] for (int x = -1; x <= 1; x++)\n"
    "    c += src.SampleLevel(smp, i.uv + float2(x, y) * q.xy, 0).rgb;\n"
    "  c *= 1.0 / 9.0;\n"
    "  return float4(max(0, 2 * max(0, c - p.x) - 1), 1);\n"
    "}\n"
    "float4 blur(V i) : SV_TARGET {\n"
    "  float2 d = q.zw;\n"
    "  float3 c = (src.SampleLevel(smp, i.uv + d, 0).rgb + src.SampleLevel(smp, i.uv - d, 0).rgb) * (1.0 / 3.0)\n"
    "           + (src.SampleLevel(smp, i.uv + 3 * d, 0).rgb + src.SampleLevel(smp, i.uv - 3 * d, 0).rgb) * (1.0 / 6.0);\n"
    "  return float4(c, 1);\n"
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
                 ID3D11PixelShader *ps, const float cb[8])
{
    D3D11_VIEWPORT vp;
    ID3D11ShaderResourceView *none = NULL;
    vp.TopLeftX = vp.TopLeftY = 0.0f; vp.Width = (float)w; vp.Height = (float)h; vp.MinDepth = 0.0f; vp.MaxDepth = 1.0f;
    ID3D11DeviceContext_PSSetShaderResources(ctx, 0, 1, &none);
    ID3D11DeviceContext_OMSetRenderTargets(ctx, 1, &rtv, NULL);
    ID3D11DeviceContext_RSSetViewports(ctx, 1, &vp);
    ID3D11DeviceContext_UpdateSubresource(ctx, (ID3D11Resource *)s_cb, 0, NULL, cb, 0, 0);
    ID3D11DeviceContext_PSSetShaderResources(ctx, 0, 1, &srv);
    ID3D11DeviceContext_PSSetShader(ctx, ps, NULL, 0);
    ID3D11DeviceContext_Draw(ctx, 3, 0);
}

void d3d8_post_glow(float threshold, float gain)
{
    ID3D11Device *dev = d3d8_GetD3D11Device();
    ID3D11DeviceContext *ctx = d3d8_GetD3D11Context();
    ID3D11Texture2D *frame = d3d8_GetGuestTexture();
    ID3D11RenderTargetView *frame_rtv = d3d8_GetDefaultRTV();
    ID3D11ShaderResourceView *frame_srv = NULL;
    D3D11_TEXTURE2D_DESC fd;
    UINT w0, h0 = 160, w1;
    float cb[8];
    /* saved state */
    ID3D11RenderTargetView *o_rtv[D3D11_SIMULTANEOUS_RENDER_TARGET_COUNT];
    ID3D11DepthStencilView *o_dsv = NULL;
    D3D11_VIEWPORT o_vp[D3D11_VIEWPORT_AND_SCISSORRECT_OBJECT_COUNT_PER_PIPELINE];
    UINT o_nvp = D3D11_VIEWPORT_AND_SCISSORRECT_OBJECT_COUNT_PER_PIPELINE;
    ID3D11VertexShader *o_vs = NULL; ID3D11PixelShader *o_ps = NULL;
    ID3D11ClassInstance *o_vci[256], *o_pci[256]; UINT o_nvci = 256, o_npci = 256;
    ID3D11InputLayout *o_il = NULL; D3D11_PRIMITIVE_TOPOLOGY o_topo;
    ID3D11ShaderResourceView *o_srv = NULL; ID3D11SamplerState *o_smp = NULL; ID3D11Buffer *o_cb = NULL;
    ID3D11BlendState *o_bs = NULL; FLOAT o_bf[4]; UINT o_mask;
    ID3D11DepthStencilState *o_dss = NULL; UINT o_ref;
    ID3D11RasterizerState *o_rs = NULL;
    UINT i;

    if (s_failed || !dev || !ctx || !frame || !frame_rtv || d3d8_OffscreenTargetActive()) return;
    if (!prepare(dev)) return;
    ID3D11Texture2D_GetDesc(frame, &fd);
    if (fd.Width < 64 || fd.Height < 64) return;
    /* the Xbox's 480 lines: 160 after the bright pass, 80 after the blurs */
    w0 = (UINT)((float)fd.Width * (float)h0 / (float)fd.Height + 0.5f);
    w1 = w0 / 2;
    s_used = 1;
    if (!target(dev, 0, w0, h0) || !target(dev, 1, w0, h0 / 2) || !target(dev, 2, w1, h0 / 2)) return;
    if (FAILED(ID3D11Device_CreateShaderResourceView(dev, (ID3D11Resource *)frame, NULL, &frame_srv))) return;

    ID3D11DeviceContext_OMGetRenderTargets(ctx, D3D11_SIMULTANEOUS_RENDER_TARGET_COUNT, o_rtv, &o_dsv);
    ID3D11DeviceContext_RSGetViewports(ctx, &o_nvp, o_vp);
    ID3D11DeviceContext_VSGetShader(ctx, &o_vs, o_vci, &o_nvci);
    ID3D11DeviceContext_PSGetShader(ctx, &o_ps, o_pci, &o_npci);
    ID3D11DeviceContext_IAGetInputLayout(ctx, &o_il);
    ID3D11DeviceContext_IAGetPrimitiveTopology(ctx, &o_topo);
    ID3D11DeviceContext_PSGetShaderResources(ctx, 0, 1, &o_srv);
    ID3D11DeviceContext_PSGetSamplers(ctx, 0, 1, &o_smp);
    ID3D11DeviceContext_PSGetConstantBuffers(ctx, 0, 1, &o_cb);
    ID3D11DeviceContext_OMGetBlendState(ctx, &o_bs, o_bf, &o_mask);
    ID3D11DeviceContext_OMGetDepthStencilState(ctx, &o_dss, &o_ref);
    ID3D11DeviceContext_RSGetState(ctx, &o_rs);

    ID3D11DeviceContext_IASetInputLayout(ctx, NULL);
    ID3D11DeviceContext_IASetPrimitiveTopology(ctx, D3D11_PRIMITIVE_TOPOLOGY_TRIANGLELIST);
    ID3D11DeviceContext_VSSetShader(ctx, s_vs, NULL, 0);
    ID3D11DeviceContext_PSSetSamplers(ctx, 0, 1, &s_smp);
    ID3D11DeviceContext_PSSetConstantBuffers(ctx, 0, 1, &s_cb);
    ID3D11DeviceContext_OMSetDepthStencilState(ctx, s_nodepth, 0);
    ID3D11DeviceContext_RSSetState(ctx, s_raster);
    ID3D11DeviceContext_OMSetBlendState(ctx, s_opaque, NULL, 0xFFFFFFFFu);

    memset(cb, 0, sizeof cb);
    cb[0] = threshold; cb[1] = gain;
    /* 1: bright pass, 3x3 taps over the frame pixels a target texel covers */
    cb[4] = (float)fd.Width / (float)w0 / 3.0f / (float)fd.Width;
    cb[5] = (float)fd.Height / (float)h0 / 3.0f / (float)fd.Height;
    pass(ctx, s_rt[0].rtv, w0, h0, frame_srv, s_ps_bright, cb);
    /* 2: down, into half the height; 3: across, into half the width */
    cb[4] = cb[5] = 0.0f;
    cb[6] = 0.0f; cb[7] = 1.0f / (float)h0;
    pass(ctx, s_rt[1].rtv, w0, h0 / 2, s_rt[0].srv, s_ps_blur, cb);
    cb[6] = 1.0f / (float)w0; cb[7] = 0.0f;
    pass(ctx, s_rt[2].rtv, w1, h0 / 2, s_rt[1].srv, s_ps_blur, cb);
    /* 4: over the frame */
    ID3D11DeviceContext_OMSetBlendState(ctx, s_additive, NULL, 0xFFFFFFFFu);
    pass(ctx, frame_rtv, fd.Width, fd.Height, s_rt[2].srv, s_ps_add, cb);

    {   ID3D11ShaderResourceView *none = NULL; ID3D11DeviceContext_PSSetShaderResources(ctx, 0, 1, &none); }
    ID3D11DeviceContext_OMSetRenderTargets(ctx, D3D11_SIMULTANEOUS_RENDER_TARGET_COUNT, o_rtv, o_dsv);
    ID3D11DeviceContext_RSSetViewports(ctx, o_nvp, o_vp);
    ID3D11DeviceContext_VSSetShader(ctx, o_vs, o_vci, o_nvci);
    ID3D11DeviceContext_PSSetShader(ctx, o_ps, o_pci, o_npci);
    ID3D11DeviceContext_IASetInputLayout(ctx, o_il);
    ID3D11DeviceContext_IASetPrimitiveTopology(ctx, o_topo);
    ID3D11DeviceContext_PSSetShaderResources(ctx, 0, 1, &o_srv);
    ID3D11DeviceContext_PSSetSamplers(ctx, 0, 1, &o_smp);
    ID3D11DeviceContext_PSSetConstantBuffers(ctx, 0, 1, &o_cb);
    ID3D11DeviceContext_OMSetBlendState(ctx, o_bs, o_bf, o_mask);
    ID3D11DeviceContext_OMSetDepthStencilState(ctx, o_dss, o_ref);
    ID3D11DeviceContext_RSSetState(ctx, o_rs);
    for (i = 0; i < D3D11_SIMULTANEOUS_RENDER_TARGET_COUNT; i++) if (o_rtv[i]) ID3D11RenderTargetView_Release(o_rtv[i]);
    if (o_dsv) ID3D11DepthStencilView_Release(o_dsv);
    if (o_vs) ID3D11VertexShader_Release(o_vs);
    if (o_ps) ID3D11PixelShader_Release(o_ps);
    for (i = 0; i < o_nvci; i++) if (o_vci[i]) ID3D11ClassInstance_Release(o_vci[i]);
    for (i = 0; i < o_npci; i++) if (o_pci[i]) ID3D11ClassInstance_Release(o_pci[i]);
    if (o_il) ID3D11InputLayout_Release(o_il);
    if (o_srv) ID3D11ShaderResourceView_Release(o_srv);
    if (o_smp) ID3D11SamplerState_Release(o_smp);
    if (o_cb) ID3D11Buffer_Release(o_cb);
    if (o_bs) ID3D11BlendState_Release(o_bs);
    if (o_dss) ID3D11DepthStencilState_Release(o_dss);
    if (o_rs) ID3D11RasterizerState_Release(o_rs);
    ID3D11ShaderResourceView_Release(frame_srv);
    d3d8_BindInvalidate();   /* the next draw rebinds its own shaders, layout, buffers and textures */
}

void d3d8_post_glow_frame_end(void)
{
    if (!s_used && s_rt[0].tex) release_targets();
    s_used = 0;
}

void d3d8_post_glow_shutdown(void)
{
    release_targets();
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
    s_failed = 0;
}
