/**
 * D3D8 Fixed-Function Pipeline Emulation via D3D11 Shaders
 *
 * Emulates the Xbox D3D8 fixed-function pipeline using D3D11
 * programmable shaders. Handles:
 *   - FVF-based vertex formats (XYZ, XYZRHW, Normal, Diffuse, Specular, TexCoord×4)
 *   - World/View/Projection transform
 *   - Pre-transformed vertex passthrough (XYZRHW)
 *   - Up to 4 texture stages with full D3D8 texture operations
 *   - Hardware T&L lighting (up to 8 directional/point/spot lights)
 *   - Vertex fog (linear/exp/exp2)
 *   - Alpha test
 *
 * Shader source is compiled at init time using D3DCompile.
 * When NV2A register combiners are active, the combiner module
 * overrides the pixel shader (d3d8_combiners.c).
 */

#include "d3d8_internal.h"
#include "d3d8_nv2aff.h"
#include <d3dcompiler.h>
#include <string.h>
#include <stdio.h>
#include <math.h>

#pragma comment(lib, "d3dcompiler.lib")

/* ================================================================
 * HLSL vertex shader (embedded)
 *
 * Supports:
 * - Standard transform (WVP) or pre-transformed (XYZRHW) passthrough
 * - Up to 4 texture coordinates
 * - Diffuse + specular vertex colors
 * - D3D8 hardware lighting (up to 8 lights)
 * - Vertex fog (linear/exp/exp2)
 * ================================================================ */

static const char g_vs_source[] =
    "cbuffer TransformCB : register(b0) {\n"
    "    float4x4 WorldViewProj;\n"
    "    float4x4 World;\n"
    "    float4x4 WorldInvTranspose;\n"
    "    float2   ScreenSize;\n"
    "    uint     Flags;\n"
    "    float    _pad0;\n"
    "    float4   EyePos;\n"
    "    float4   FogParams;\n"  /* x=start, y=end, z=density, w=mode (0=none,1=linear,2=exp,3=exp2) */
    "};\n"
    "\n"
    "cbuffer LightingCB : register(b1) {\n"
    "    float4 GlobalAmbient;\n"
    "    float4 MatDiffuse;\n"
    "    float4 MatAmbient;\n"
    "    float4 MatSpecular;\n"
    "    float4 MatEmissive;\n"
    "    float  MatPower;\n"
    "    uint   NumLights;\n"
    "    float2 _lpad0;\n"
    "    struct {\n"
    "        float4 PosType;\n"     /* xyz=position, w=type (1=point,2=spot,3=dir) */
    "        float4 DirRange;\n"    /* xyz=direction, w=range */
    "        float4 Diffuse;\n"
    "        float4 Ambient;\n"
    "        float4 Specular;\n"
    "        float4 Atten;\n"       /* x=const, y=linear, z=quadratic, w=falloff */
    "        float4 Spot;\n"        /* x=cos(theta/2), y=cos(phi/2), z=0, w=0 */
    "    } Lights[8];\n"
    "};\n"
    "\n"
    "struct VS_IN {\n"
    "    float4 pos      : POSITION;\n"
    "    float3 normal   : NORMAL;\n"
    "    float4 diffuse  : COLOR0;\n"
    "    float4 specular : COLOR1;\n"
    "    float2 tex0     : TEXCOORD0;\n"
    "    float2 tex1     : TEXCOORD1;\n"
    "    float2 tex2     : TEXCOORD2;\n"
    "    float2 tex3     : TEXCOORD3;\n"
    "};\n"
    "\n"
    "struct VS_OUT {\n"
    "    float4 pos      : SV_POSITION;\n"
    "    float4 diffuse  : COLOR0;\n"
    "    float4 specular : COLOR1;\n"
    "    float2 tex0     : TEXCOORD0;\n"
    "    float2 tex1     : TEXCOORD1;\n"
    "    float2 tex2     : TEXCOORD2;\n"
    "    float2 tex3     : TEXCOORD3;\n"
    "    float  fog      : TEXCOORD4;\n"
    "};\n"
    "\n"
    /* Flags bits */
    "// Flags: bit0=pretransformed, bit1=hasDiffuse, bit2=hasSpecular, bit3=hasNormal\n"
    "//        bit4=lighting, bit8-11=texCount\n"
    "#define FLAG_PRETRANSFORMED 0x01u\n"
    "#define FLAG_HAS_DIFFUSE    0x02u\n"
    "#define FLAG_HAS_SPECULAR   0x04u\n"
    "#define FLAG_HAS_NORMAL     0x08u\n"
    "#define FLAG_LIGHTING       0x10u\n"
    "\n"
    "float compute_fog(float dist) {\n"
    "    uint mode = (uint)FogParams.w;\n"
    "    if (mode == 1u) {\n"  /* LINEAR */
    "        return saturate((FogParams.y - dist) / (FogParams.y - FogParams.x));\n"
    "    } else if (mode == 2u) {\n"  /* EXP */
    "        return saturate(exp(-FogParams.z * dist));\n"
    "    } else if (mode == 3u) {\n"  /* EXP2 */
    "        float e = FogParams.z * dist;\n"
    "        return saturate(exp(-e * e));\n"
    "    }\n"
    "    return 1.0;\n"  /* no fog */
    "}\n"
    "\n"
    "VS_OUT main(VS_IN input) {\n"
    "    VS_OUT o;\n"
    "    o.tex0 = input.tex0;\n"
    "    o.tex1 = input.tex1;\n"
    "    o.tex2 = input.tex2;\n"
    "    o.tex3 = input.tex3;\n"
    "    o.fog = 1.0;\n"
    "    o.specular = float4(0, 0, 0, 0);\n"
    "\n"
    "    if (Flags & FLAG_PRETRANSFORMED) {\n"
    /* DOA3: XYZRHW carries rhw = 1/w of the original clip-space vertex.
     * Handing D3D11 w = 1 made the rasterizer interpolate texcoords and
     * colours linearly in screen space (affine mapping): large ground
     * polygons warped and slid as the camera moved, and the screen-linear
     * UV derivatives picked a coarser mip than the walls around them.
     * Re-homogenise with W = 1/rhw so interpolation is perspective-correct,
     * exactly what the D3D9 runtime does for pre-transformed vertices.
     * The 2D path emits rhw = 1 and is unchanged.
     * Plain comparisons, not isfinite() (0.0.180, from upstream 90776ac):
     * Wine's vkd3d-based d3dcompiler (Proton 10 / Sarek) rejects isfinite and
     * the whole renderer failed to start (black screen with sound). NaN fails
     * the > 0 test, +inf the <= FLT_MAX one. */
    "        float W = (input.pos.w > 0.0 && input.pos.w <= 3.402823466e+38) ? (1.0 / input.pos.w) : 1.0;\n"
    "        o.pos.x = ((input.pos.x / ScreenSize.x) * 2.0 - 1.0) * W;\n"
    "        o.pos.y = (1.0 - (input.pos.y / ScreenSize.y) * 2.0) * W;\n"
    "        o.pos.z = input.pos.z * W;\n"
    "        o.pos.w = W;\n"
    "        o.diffuse = (Flags & FLAG_HAS_DIFFUSE) ? input.diffuse.bgra : float4(1,1,1,1);\n"
    "        if (Flags & FLAG_HAS_SPECULAR) o.specular = input.specular.bgra;\n"
    "        return o;\n"
    "    }\n"
    "\n"
    "    o.pos = mul(float4(input.pos.xyz, 1.0), WorldViewProj);\n"
    "\n"
    "    // Vertex colors\n"
    "    float4 vertDiffuse = (Flags & FLAG_HAS_DIFFUSE) ? input.diffuse.bgra : float4(1,1,1,1);\n"
    "    float4 vertSpecular = float4(0,0,0,0);\n"
    "    if (Flags & FLAG_HAS_SPECULAR) vertSpecular = input.specular.bgra;\n"
    "\n"
    "    // Lighting\n"
    "    if ((Flags & FLAG_LIGHTING) && (Flags & FLAG_HAS_NORMAL)) {\n"
    "        float3 worldPos = mul(float4(input.pos.xyz, 1.0), World).xyz;\n"
    "        float3 worldNormal = normalize(mul(input.normal, (float3x3)WorldInvTranspose));\n"
    "        float3 viewDir = normalize(EyePos.xyz - worldPos);\n"
    "\n"
    "        float4 litDiffuse = MatEmissive + MatAmbient * GlobalAmbient;\n"
    "        float4 litSpecular = float4(0,0,0,0);\n"
    "\n"
    "        for (uint i = 0; i < NumLights && i < 8u; i++) {\n"
    "            float3 lightDir;\n"
    "            float atten = 1.0;\n"
    "            float spotFactor = 1.0;\n"
    "            uint ltype = (uint)Lights[i].PosType.w;\n"
    "\n"
    "            if (ltype == 3u) {\n"  /* directional */
    "                lightDir = -normalize(Lights[i].DirRange.xyz);\n"
    "            } else {\n"  /* point or spot */
    "                float3 toLight = Lights[i].PosType.xyz - worldPos;\n"
    "                float dist = length(toLight);\n"
    "                if (dist > Lights[i].DirRange.w && Lights[i].DirRange.w > 0) continue;\n"
    "                lightDir = toLight / max(dist, 0.0001);\n"
    "                atten = 1.0 / (Lights[i].Atten.x + Lights[i].Atten.y * dist + Lights[i].Atten.z * dist * dist);\n"
    "\n"
    "                if (ltype == 2u) {\n"  /* spot */
    "                    float cosAngle = dot(-lightDir, normalize(Lights[i].DirRange.xyz));\n"
    "                    float cosOuter = Lights[i].Spot.y;\n"
    "                    float cosInner = Lights[i].Spot.x;\n"
    "                    spotFactor = saturate((cosAngle - cosOuter) / max(cosInner - cosOuter, 0.0001));\n"
    "                    spotFactor = pow(spotFactor, Lights[i].Atten.w);\n"
    "                }\n"
    "            }\n"
    "\n"
    "            float NdotL = max(dot(worldNormal, lightDir), 0.0);\n"
    "            litDiffuse += atten * spotFactor * (Lights[i].Ambient * MatAmbient + NdotL * Lights[i].Diffuse * MatDiffuse);\n"
    "\n"
    "            if (NdotL > 0.0 && MatPower > 0.0) {\n"
    "                float3 halfVec = normalize(lightDir + viewDir);\n"
    "                float NdotH = max(dot(worldNormal, halfVec), 0.0);\n"
    "                litSpecular += atten * spotFactor * pow(NdotH, MatPower) * Lights[i].Specular * MatSpecular;\n"
    "            }\n"
    "        }\n"
    "\n"
    "        o.diffuse = saturate(litDiffuse);\n"
    "        o.diffuse.a = MatDiffuse.a;\n"
    "        o.specular = saturate(litSpecular);\n"
    "    } else {\n"
    "        o.diffuse = vertDiffuse;\n"
    "        o.specular = vertSpecular;\n"
    "    }\n"
    "\n"
    "    // Fog\n"
    "    if ((uint)FogParams.w != 0u) {\n"
    "        float3 worldPos = mul(float4(input.pos.xyz, 1.0), World).xyz;\n"
    "        float fogDist = length(EyePos.xyz - worldPos);\n"
    "        o.fog = compute_fog(fogDist);\n"
    "    }\n"
    "\n"
    "    return o;\n"
    "}\n";

/* ================================================================
 * HLSL pixel shader (embedded)
 *
 * Supports:
 * - Up to 4 texture stages with D3D8 texture operations
 * - Per-stage COLOROP/COLORARG1/COLORARG2/ALPHAOP/ALPHAARG1/ALPHAARG2
 * - Fog blending
 * - Alpha test
 * ================================================================ */

static const char g_ps_source[] =
    "Texture2D    tex0 : register(t0);\n"
    "Texture2D    tex1 : register(t1);\n"
    "Texture2D    tex2 : register(t2);\n"
    "Texture2D    tex3 : register(t3);\n"
    "SamplerState samp0 : register(s0);\n"
    "SamplerState samp1 : register(s1);\n"
    "SamplerState samp2 : register(s2);\n"
    "SamplerState samp3 : register(s3);\n"
    "\n"
    "cbuffer PixelCB : register(b0) {\n"
    "    float4 TexFactor;\n"
    "    float4 FogColor;\n"
    "    float  AlphaRef;\n"
    "    uint   AlphaFunc;\n"
    "    uint   PSFlags;\n"      /* bit 0: alpha test, bit 1: fog, bit 2: specular add */
    "    float  FighterMask;\n"  /* 1.0 when drawing a fighter (SV_Target1 bloom mask), 0.0 otherwise */
    "    // Per-stage: x=colorop, y=colorarg1, z=colorarg2, w=alphaop\n"
    "    uint4  StageColor[4];\n"
    "    // Per-stage: x=alphaarg1, y=alphaarg2, z=0, w=0\n"
    "    uint4  StageAlpha[4];\n"
    "};\n"
    "\n"
    "struct PS_IN {\n"
    "    float4 pos      : SV_POSITION;\n"
    "    float4 diffuse  : COLOR0;\n"
    "    float4 specular : COLOR1;\n"
    "    float2 tex0     : TEXCOORD0;\n"
    "    float2 tex1     : TEXCOORD1;\n"
    "    float2 tex2     : TEXCOORD2;\n"
    "    float2 tex3     : TEXCOORD3;\n"
    "    float  fog      : TEXCOORD4;\n"
    "};\n"
    "\n"
    "float4 sample_tex(uint stage, PS_IN input) {\n"
    "    if (stage == 0) return tex0.Sample(samp0, input.tex0);\n"
    "    if (stage == 1) return tex1.Sample(samp1, input.tex1);\n"
    "    if (stage == 2) return tex2.Sample(samp2, input.tex2);\n"
    "    return tex3.Sample(samp3, input.tex3);\n"
    "}\n"
    "\n"
    /* Resolve a texture argument value */
    "float4 resolve_arg(uint arg, float4 diffuse, float4 current,\n"
    "                   float4 texel, float4 tfactor, float4 specular) {\n"
    "    float4 val;\n"
    "    uint base = arg & 0x0Fu;\n"
    "    if      (base == 0u) val = diffuse;\n"   /* D3DTA_DIFFUSE */
    "    else if (base == 1u) val = current;\n"   /* D3DTA_CURRENT */
    "    else if (base == 2u) val = texel;\n"     /* D3DTA_TEXTURE */
    "    else if (base == 3u) val = tfactor;\n"   /* D3DTA_TFACTOR */
    "    else if (base == 4u) val = specular;\n"  /* D3DTA_SPECULAR */
    "    else val = current;\n"
    "    if (arg & 0x10u) val = 1.0 - val;\n"     /* D3DTA_COMPLEMENT */
    "    if (arg & 0x20u) val = val.aaaa;\n"       /* D3DTA_ALPHAREPLICATE */
    "    return val;\n"
    "}\n"
    "\n"
    /* Apply a D3D8 texture blend operation */
    "float apply_op(uint op, float a1, float a2, float diffuse_a, float tex_a, float cur_a, float factor_a) {\n"
    "    if (op <= 1u) return a1;\n"                /* DISABLE - shouldn't reach here, but fallback */
    "    if (op == 2u) return a1;\n"                /* SELECTARG1 */
    "    if (op == 3u) return a2;\n"                /* SELECTARG2 */
    "    if (op == 4u) return a1 * a2;\n"           /* MODULATE */
    "    if (op == 5u) return saturate(a1 * a2 * 2.0);\n"  /* MODULATE2X */
    "    if (op == 6u) return saturate(a1 * a2 * 4.0);\n"  /* MODULATE4X */
    "    if (op == 7u) return saturate(a1 + a2);\n"         /* ADD */
    "    if (op == 8u) return saturate(a1 + a2 - 0.5);\n"  /* ADDSIGNED */
    "    if (op == 9u) return saturate((a1 + a2 - 0.5) * 2.0);\n" /* ADDSIGNED2X */
    "    if (op == 10u) return saturate(a1 - a2);\n"         /* SUBTRACT */
    "    if (op == 11u) return saturate(a1 + a2 - a1 * a2);\n" /* ADDSMOOTH */
    "    if (op == 12u) return lerp(a2, a1, diffuse_a);\n"   /* BLENDDIFFUSEALPHA */
    "    if (op == 13u) return lerp(a2, a1, tex_a);\n"       /* BLENDTEXTUREALPHA */
    "    if (op == 14u) return lerp(a2, a1, factor_a);\n"    /* BLENDFACTORALPHA */
    "    if (op == 15u) return lerp(a2, a1, cur_a);\n"       /* BLENDCURRENTALPHA */
    "    if (op == 24u) {\n"                                  /* DOTPRODUCT3 */
    "        float d = saturate(4.0 * ((a1 - 0.5) * (a2 - 0.5)));\n"
    "        return d;\n"
    "    }\n"
    "    return a1 * a2;\n"  /* fallback = MODULATE */
    "}\n"
    "\n"
    "struct PS_OUT {\n"
    "    float4 color : SV_Target0;\n"
    "    float4 mask  : SV_Target1;\n"
    "};\n"
    "\n"
    "PS_OUT main(PS_IN input) {\n"
    "    float4 current = input.diffuse;\n"
    "    float4 texels[4];\n"
    "\n"
    "    // Pre-sample all textures\n"
    "    texels[0] = tex0.Sample(samp0, input.tex0);\n"
    "    texels[1] = tex1.Sample(samp1, input.tex1);\n"
    "    texels[2] = tex2.Sample(samp2, input.tex2);\n"
    "    texels[3] = tex3.Sample(samp3, input.tex3);\n"
    "\n"
    "    // Process up to 4 texture stages\n"
    "    [unroll] for (uint i = 0; i < 4; i++) {\n"
    "        uint colorop  = StageColor[i].x;\n"
    "        if (colorop <= 1u) break;\n"  /* D3DTOP_DISABLE = stage off, stop */
    "\n"
    "        uint colorarg1 = StageColor[i].y;\n"
    "        uint colorarg2 = StageColor[i].z;\n"
    "        uint alphaop   = StageColor[i].w;\n"
    "        uint alphaarg1 = StageAlpha[i].x;\n"
    "        uint alphaarg2 = StageAlpha[i].y;\n"
    "\n"
    "        float4 texel = texels[i];\n"
    "\n"
    "        // Resolve color arguments\n"
    "        float4 carg1 = resolve_arg(colorarg1, input.diffuse, current, texel, TexFactor, input.specular);\n"
    "        float4 carg2 = resolve_arg(colorarg2, input.diffuse, current, texel, TexFactor, input.specular);\n"
    "\n"
    "        // Apply color operation per channel\n"
    "        float3 color;\n"
    "        if (colorop == 18u) {\n"          /* MODULATEALPHA_ADDCOLOR: arg1 + arg1.a * arg2 */
    "            color = saturate(carg1.rgb + carg1.a * carg2.rgb);\n"
    "        } else if (colorop == 19u) {\n"   /* MODULATECOLOR_ADDALPHA */
    "            color = saturate(carg1.rgb * carg2.rgb + carg1.a);\n"
    "        } else if (colorop == 20u) {\n"   /* MODULATEINVALPHA_ADDCOLOR */
    "            color = saturate(carg1.rgb + (1.0 - carg1.a) * carg2.rgb);\n"
    "        } else if (colorop == 21u) {\n"   /* MODULATEINVCOLOR_ADDALPHA */
    "            color = saturate((1.0 - carg1.rgb) * carg2.rgb + carg1.a);\n"
    "        } else if (colorop == 24u) {\n"
    "            // DOTPRODUCT3: dot of (arg1-0.5)*(arg2-0.5)*4, replicated\n"
    "            float d = saturate(4.0 * dot(carg1.rgb - 0.5, carg2.rgb - 0.5));\n"
    "            color = float3(d, d, d);\n"
    "        } else {\n"
    "            color.r = apply_op(colorop, carg1.r, carg2.r, input.diffuse.a, texel.a, current.a, TexFactor.a);\n"
    "            color.g = apply_op(colorop, carg1.g, carg2.g, input.diffuse.a, texel.a, current.a, TexFactor.a);\n"
    "            color.b = apply_op(colorop, carg1.b, carg2.b, input.diffuse.a, texel.a, current.a, TexFactor.a);\n"
    "        }\n"
    "\n"
    "        // Resolve alpha arguments\n"
    "        float4 aarg1 = resolve_arg(alphaarg1, input.diffuse, current, texel, TexFactor, input.specular);\n"
    "        float4 aarg2 = resolve_arg(alphaarg2, input.diffuse, current, texel, TexFactor, input.specular);\n"
    "\n"
    "        // Apply alpha operation\n"
    "        float alpha;\n"
    "        if (alphaop <= 1u)\n"
    "            alpha = current.a;\n"  /* DISABLE on alpha = keep current */
    "        else\n"
    "            alpha = apply_op(alphaop, aarg1.a, aarg2.a, input.diffuse.a, texel.a, current.a, TexFactor.a);\n"
    "\n"
    "        current = float4(color, alpha);\n"
    "    }\n"
    "\n"
    "    // Add specular (D3DRS_SPECULARENABLE)\n"
    "    if (PSFlags & 4u)\n"
    "        current.rgb = saturate(current.rgb + input.specular.rgb);\n"
    "\n"
    "    // Fog blending\n"
    "    if (PSFlags & 2u)\n"
    "        current.rgb = lerp(FogColor.rgb, current.rgb, input.fog);\n"
    "\n"
    "    // Alpha test\n"
    "    if (PSFlags & 1u) {\n"
    "        bool alphaOk = true;\n"
    "        if      (AlphaFunc == 1u) alphaOk = false;\n"
    "        else if (AlphaFunc == 2u) alphaOk = (current.a < AlphaRef);\n"
    "        else if (AlphaFunc == 3u) alphaOk = (current.a == AlphaRef);\n"
    "        else if (AlphaFunc == 4u) alphaOk = (current.a <= AlphaRef);\n"
    "        else if (AlphaFunc == 5u) alphaOk = (current.a > AlphaRef);\n"
    "        else if (AlphaFunc == 6u) alphaOk = (current.a != AlphaRef);\n"
    "        else if (AlphaFunc == 7u) alphaOk = (current.a >= AlphaRef);\n"
    "        if (!alphaOk) discard;\n"
    "    }\n"
    "\n"
    "    PS_OUT ps_out;\n"
    "    ps_out.color = current;\n"
    "    ps_out.mask  = float4(FighterMask, 0.0, 0.0, current.a);\n"
    "    return ps_out;\n"
    "}\n";

/* ================================================================
 * Compiled shader objects
 * ================================================================ */

static ID3D11VertexShader  *g_vs = NULL;
static ID3D11PixelShader   *g_ps = NULL;
static ID3DBlob            *g_vs_blob = NULL;
static ID3D11Buffer        *g_vs_cb = NULL;      /* VS transform CB (b0) */
static ID3D11Buffer        *g_vs_light_cb = NULL; /* VS lighting CB (b1) */
static ID3D11Buffer        *g_ps_cb = NULL;       /* PS constant buffer */

/* VS transform constant buffer layout (must match HLSL TransformCB) */
typedef struct {
    float wvp[16];               /* WorldViewProj (column-major) */
    float world[16];             /* World matrix (column-major) */
    float world_inv_transpose[16]; /* World inverse transpose (column-major) */
    float screen_w, screen_h;
    UINT  flags;
    float _pad0;
    float eye_pos[4];
    float fog_params[4];         /* start, end, density, mode */
} VSTransformConstants;

/* VS lighting constant buffer layout (must match HLSL LightingCB) */
typedef struct {
    float global_ambient[4];
    float mat_diffuse[4];
    float mat_ambient[4];
    float mat_specular[4];
    float mat_emissive[4];
    float mat_power;
    UINT  num_lights;
    float _lpad0[2];
    struct {
        float pos_type[4];       /* xyz=position, w=type */
        float dir_range[4];      /* xyz=direction, w=range */
        float diffuse[4];
        float ambient[4];
        float specular[4];
        float atten[4];          /* const, linear, quad, falloff */
        float spot[4];           /* cos(theta/2), cos(phi/2), 0, 0 */
    } lights[8];
} VSLightingConstants;

/* PS constant buffer layout (must match HLSL PixelCB) */
typedef struct {
    float tex_factor[4];
    float fog_color[4];
    float alpha_ref;
    UINT  alpha_func;
    UINT  ps_flags;              /* bit 0: alpha test, bit 1: fog, bit 2: specular add */
    float fighter_mask;
    UINT  stage_color[4][4];     /* [stage][x=colorop, y=arg1, z=arg2, w=alphaop] */
    UINT  stage_alpha[4][4];     /* [stage][x=alphaarg1, y=alphaarg2, z=0, w=0] */
} PSConstants;

/* ================================================================
 * Input layout cache (FVF → ID3D11InputLayout)
 * ================================================================ */

#define MAX_LAYOUT_CACHE 32

typedef struct {
    DWORD               fvf;
    ID3D11InputLayout  *layout;
} LayoutCacheEntry;

static LayoutCacheEntry g_layout_cache[MAX_LAYOUT_CACHE];
static int g_layout_cache_count = 0;

/* Calculate vertex stride from FVF */
static UINT fvf_stride(DWORD fvf)
{
    UINT stride = 0;
    if (fvf & D3DFVF_XYZ)    stride += 12;
    if (fvf & D3DFVF_XYZRHW) stride += 16;
    if (fvf & D3DFVF_NORMAL) stride += 12;
    if (fvf & D3DFVF_DIFFUSE) stride += 4;
    if (fvf & D3DFVF_SPECULAR) stride += 4;
    stride += ((fvf & D3DFVF_TEXCOUNT_MASK) >> D3DFVF_TEXCOUNT_SHIFT) * 8;
    return stride;
}

/*
 * Build input layout for a given FVF.
 *
 * The vertex shader declares all 8 inputs. For FVF components that are
 * missing, we add dummy elements at offset 0 — the shader ignores them
 * via the Flags constant buffer.
 */
static ID3D11InputLayout *get_or_create_layout(DWORD fvf)
{
    D3D11_INPUT_ELEMENT_DESC elems[16];
    UINT elem_count = 0;
    UINT offset = 0;
    HRESULT hr;
    int i;

    for (i = 0; i < g_layout_cache_count; i++) {
        if (g_layout_cache[i].fvf == fvf)
            return g_layout_cache[i].layout;
    }

    /* POSITION */
    if (fvf & D3DFVF_XYZRHW) {
        elems[elem_count] = (D3D11_INPUT_ELEMENT_DESC){"POSITION", 0, DXGI_FORMAT_R32G32B32A32_FLOAT, 0, offset, D3D11_INPUT_PER_VERTEX_DATA, 0};
        elem_count++; offset += 16;
    } else if (fvf & D3DFVF_XYZ) {
        elems[elem_count] = (D3D11_INPUT_ELEMENT_DESC){"POSITION", 0, DXGI_FORMAT_R32G32B32_FLOAT, 0, offset, D3D11_INPUT_PER_VERTEX_DATA, 0};
        elem_count++; offset += 12;
    } else {
        elems[elem_count] = (D3D11_INPUT_ELEMENT_DESC){"POSITION", 0, DXGI_FORMAT_R32G32B32_FLOAT, 0, 0, D3D11_INPUT_PER_VERTEX_DATA, 0};
        elem_count++;
    }

    /* NORMAL */
    if (fvf & D3DFVF_NORMAL) {
        elems[elem_count] = (D3D11_INPUT_ELEMENT_DESC){"NORMAL", 0, DXGI_FORMAT_R32G32B32_FLOAT, 0, offset, D3D11_INPUT_PER_VERTEX_DATA, 0};
        elem_count++; offset += 12;
    } else {
        elems[elem_count] = (D3D11_INPUT_ELEMENT_DESC){"NORMAL", 0, DXGI_FORMAT_R32G32B32_FLOAT, 0, 0, D3D11_INPUT_PER_VERTEX_DATA, 0};
        elem_count++;
    }

    /* COLOR0 (Diffuse) */
    if (fvf & D3DFVF_DIFFUSE) {
        elems[elem_count] = (D3D11_INPUT_ELEMENT_DESC){"COLOR", 0, DXGI_FORMAT_R8G8B8A8_UNORM, 0, offset, D3D11_INPUT_PER_VERTEX_DATA, 0};
        elem_count++; offset += 4;
    } else {
        elems[elem_count] = (D3D11_INPUT_ELEMENT_DESC){"COLOR", 0, DXGI_FORMAT_R8G8B8A8_UNORM, 0, 0, D3D11_INPUT_PER_VERTEX_DATA, 0};
        elem_count++;
    }

    /* COLOR1 (Specular) */
    if (fvf & D3DFVF_SPECULAR) {
        elems[elem_count] = (D3D11_INPUT_ELEMENT_DESC){"COLOR", 1, DXGI_FORMAT_R8G8B8A8_UNORM, 0, offset, D3D11_INPUT_PER_VERTEX_DATA, 0};
        elem_count++; offset += 4;
    } else {
        elems[elem_count] = (D3D11_INPUT_ELEMENT_DESC){"COLOR", 1, DXGI_FORMAT_R8G8B8A8_UNORM, 0, 0, D3D11_INPUT_PER_VERTEX_DATA, 0};
        elem_count++;
    }

    /* TEXCOORD0-3 */
    {
        UINT tex_count = (fvf & D3DFVF_TEXCOUNT_MASK) >> D3DFVF_TEXCOUNT_SHIFT;
        UINT t;
        for (t = 0; t < 4; t++) {
            if (t < tex_count) {
                elems[elem_count] = (D3D11_INPUT_ELEMENT_DESC){"TEXCOORD", t, DXGI_FORMAT_R32G32_FLOAT, 0, offset, D3D11_INPUT_PER_VERTEX_DATA, 0};
                elem_count++; offset += 8;
            } else {
                elems[elem_count] = (D3D11_INPUT_ELEMENT_DESC){"TEXCOORD", t, DXGI_FORMAT_R32G32_FLOAT, 0, 0, D3D11_INPUT_PER_VERTEX_DATA, 0};
                elem_count++;
            }
        }
    }

    {
        ID3D11InputLayout *layout = NULL;
        hr = ID3D11Device_CreateInputLayout(
            d3d8_GetD3D11Device(),
            elems, elem_count,
            ID3D10Blob_GetBufferPointer(g_vs_blob),
            ID3D10Blob_GetBufferSize(g_vs_blob),
            &layout);

        if (FAILED(hr)) {
            layout = NULL;
        }

        if (g_layout_cache_count < MAX_LAYOUT_CACHE) {
            g_layout_cache[g_layout_cache_count].fvf = fvf;
            g_layout_cache[g_layout_cache_count].layout = layout;
            g_layout_cache_count++;
        }

        return layout;
    }
}

/* ================================================================
 * Matrix math helpers
 * ================================================================ */

static void mat4_mul(float *result, const float *a, const float *b)
{
    int i, j, k;
    float tmp[16];
    for (i = 0; i < 4; i++)
        for (j = 0; j < 4; j++) {
            tmp[i * 4 + j] = 0;
            for (k = 0; k < 4; k++)
                tmp[i * 4 + j] += a[i * 4 + k] * b[k * 4 + j];
        }
    memcpy(result, tmp, sizeof(tmp));
}

static void mat4_transpose(float *result, const float *src)
{
    int i, j;
    for (i = 0; i < 4; i++)
        for (j = 0; j < 4; j++)
            result[j * 4 + i] = src[i * 4 + j];
}

/* Compute inverse of a 4x4 matrix (for normal transform).
 * Uses cofactor expansion. Falls back to transpose if singular. */
static void mat4_inverse(float *out, const float *m)
{
    float inv[16], det;
    int i;

    inv[0]  =  m[5]*m[10]*m[15] - m[5]*m[11]*m[14] - m[9]*m[6]*m[15]
              + m[9]*m[7]*m[14] + m[13]*m[6]*m[11] - m[13]*m[7]*m[10];
    inv[4]  = -m[4]*m[10]*m[15] + m[4]*m[11]*m[14] + m[8]*m[6]*m[15]
              - m[8]*m[7]*m[14] - m[12]*m[6]*m[11] + m[12]*m[7]*m[10];
    inv[8]  =  m[4]*m[9]*m[15]  - m[4]*m[11]*m[13] - m[8]*m[5]*m[15]
              + m[8]*m[7]*m[13] + m[12]*m[5]*m[11] - m[12]*m[7]*m[9];
    inv[12] = -m[4]*m[9]*m[14]  + m[4]*m[10]*m[13] + m[8]*m[5]*m[14]
              - m[8]*m[6]*m[13] - m[12]*m[5]*m[10] + m[12]*m[6]*m[9];
    inv[1]  = -m[1]*m[10]*m[15] + m[1]*m[11]*m[14] + m[9]*m[2]*m[15]
              - m[9]*m[3]*m[14] - m[13]*m[2]*m[11] + m[13]*m[3]*m[10];
    inv[5]  =  m[0]*m[10]*m[15] - m[0]*m[11]*m[14] - m[8]*m[2]*m[15]
              + m[8]*m[3]*m[14] + m[12]*m[2]*m[11] - m[12]*m[3]*m[10];
    inv[9]  = -m[0]*m[9]*m[15]  + m[0]*m[11]*m[13] + m[8]*m[1]*m[15]
              - m[8]*m[3]*m[13] - m[12]*m[1]*m[11] + m[12]*m[3]*m[9];
    inv[13] =  m[0]*m[9]*m[14]  - m[0]*m[10]*m[13] - m[8]*m[1]*m[14]
              + m[8]*m[2]*m[13] + m[12]*m[1]*m[10] - m[12]*m[2]*m[9];
    inv[2]  =  m[1]*m[6]*m[15]  - m[1]*m[7]*m[14]  - m[5]*m[2]*m[15]
              + m[5]*m[3]*m[14] + m[13]*m[2]*m[7]  - m[13]*m[3]*m[6];
    inv[6]  = -m[0]*m[6]*m[15]  + m[0]*m[7]*m[14]  + m[4]*m[2]*m[15]
              - m[4]*m[3]*m[14] - m[12]*m[2]*m[7]  + m[12]*m[3]*m[6];
    inv[10] =  m[0]*m[5]*m[15]  - m[0]*m[7]*m[13]  - m[4]*m[1]*m[15]
              + m[4]*m[3]*m[13] + m[12]*m[1]*m[7]  - m[12]*m[3]*m[5];
    inv[14] = -m[0]*m[5]*m[14]  + m[0]*m[6]*m[13]  + m[4]*m[1]*m[14]
              - m[4]*m[2]*m[13] - m[12]*m[1]*m[6]  + m[12]*m[2]*m[5];
    inv[3]  = -m[1]*m[6]*m[11]  + m[1]*m[7]*m[10]  + m[5]*m[2]*m[11]
              - m[5]*m[3]*m[10] - m[9]*m[2]*m[7]   + m[9]*m[3]*m[6];
    inv[7]  =  m[0]*m[6]*m[11]  - m[0]*m[7]*m[10]  - m[4]*m[2]*m[11]
              + m[4]*m[3]*m[10] + m[8]*m[2]*m[7]   - m[8]*m[3]*m[6];
    inv[11] = -m[0]*m[5]*m[11]  + m[0]*m[7]*m[9]   + m[4]*m[1]*m[11]
              - m[4]*m[3]*m[9]  - m[8]*m[1]*m[7]   + m[8]*m[3]*m[5];
    inv[15] =  m[0]*m[5]*m[10]  - m[0]*m[6]*m[9]   - m[4]*m[1]*m[10]
              + m[4]*m[2]*m[9]  + m[8]*m[1]*m[6]   - m[8]*m[2]*m[5];

    det = m[0]*inv[0] + m[1]*inv[4] + m[2]*inv[8] + m[3]*inv[12];
    if (fabsf(det) < 1e-12f) {
        /* Singular — use transpose as fallback */
        mat4_transpose(out, m);
        return;
    }

    det = 1.0f / det;
    for (i = 0; i < 16; i++)
        out[i] = inv[i] * det;
}

/* ================================================================
 * Initialization / Shutdown
 * ================================================================ */

HRESULT d3d8_shaders_init(void)
{
    ID3DBlob *errors = NULL;
    D3D11_BUFFER_DESC cbd;
    HRESULT hr;

    /* Compile vertex shader */
    hr = D3DCompile(g_vs_source, strlen(g_vs_source), "vs_ffp",
                    NULL, NULL, "main", "vs_5_0", 0, 0, &g_vs_blob, &errors);
    if (FAILED(hr)) {
        if (errors) ID3D10Blob_Release(errors);
        return hr;
    }

    hr = ID3D11Device_CreateVertexShader(d3d8_GetD3D11Device(),
        ID3D10Blob_GetBufferPointer(g_vs_blob),
        ID3D10Blob_GetBufferSize(g_vs_blob),
        NULL, &g_vs);
    if (FAILED(hr)) return hr;

    /* Compile pixel shader */
    {
        ID3DBlob *ps_blob = NULL;
        hr = D3DCompile(g_ps_source, strlen(g_ps_source), "ps_ffp",
                        NULL, NULL, "main", "ps_5_0", 0, 0, &ps_blob, &errors);
        if (FAILED(hr)) {
            if (errors) ID3D10Blob_Release(errors);
            return hr;
        }

        hr = ID3D11Device_CreatePixelShader(d3d8_GetD3D11Device(),
            ID3D10Blob_GetBufferPointer(ps_blob),
            ID3D10Blob_GetBufferSize(ps_blob),
            NULL, &g_ps);
        ID3D10Blob_Release(ps_blob);
        if (FAILED(hr)) return hr;
    }

    /* Create VS transform constant buffer (b0) */
    memset(&cbd, 0, sizeof(cbd));
    cbd.ByteWidth = (sizeof(VSTransformConstants) + 15) & ~15;
    cbd.Usage = D3D11_USAGE_DYNAMIC;
    cbd.BindFlags = D3D11_BIND_CONSTANT_BUFFER;
    cbd.CPUAccessFlags = D3D11_CPU_ACCESS_WRITE;

    hr = ID3D11Device_CreateBuffer(d3d8_GetD3D11Device(), &cbd, NULL, &g_vs_cb);
    if (FAILED(hr)) return hr;

    /* Create VS lighting constant buffer (b1) */
    cbd.ByteWidth = (sizeof(VSLightingConstants) + 15) & ~15;
    hr = ID3D11Device_CreateBuffer(d3d8_GetD3D11Device(), &cbd, NULL, &g_vs_light_cb);
    if (FAILED(hr)) return hr;

    /* Create PS constant buffer */
    cbd.ByteWidth = (sizeof(PSConstants) + 15) & ~15;
    hr = ID3D11Device_CreateBuffer(d3d8_GetD3D11Device(), &cbd, NULL, &g_ps_cb);
    if (FAILED(hr)) return hr;

    return S_OK;
}

void d3d8_shaders_shutdown(void)
{
    int i;
    for (i = 0; i < g_layout_cache_count; i++) {
        if (g_layout_cache[i].layout)
            ID3D11InputLayout_Release(g_layout_cache[i].layout);
    }
    g_layout_cache_count = 0;

    if (g_ps_cb)       { ID3D11Buffer_Release(g_ps_cb); g_ps_cb = NULL; }
    if (g_vs_light_cb) { ID3D11Buffer_Release(g_vs_light_cb); g_vs_light_cb = NULL; }
    if (g_vs_cb)       { ID3D11Buffer_Release(g_vs_cb); g_vs_cb = NULL; }
    if (g_ps)          { ID3D11PixelShader_Release(g_ps); g_ps = NULL; }
    if (g_vs)          { ID3D11VertexShader_Release(g_vs); g_vs = NULL; }
    if (g_vs_blob)     { ID3D10Blob_Release(g_vs_blob); g_vs_blob = NULL; }
}

/* ================================================================
 * Pre-draw binding
 * ================================================================ */

/* See d3d8_internal.h. Starts at 1 so a cache whose epoch is still 0 has
 * never bound anything. */
unsigned g_d3d8_bind_epoch = 1;
void d3d8_BindInvalidate(void) { g_d3d8_bind_epoch++; if (!g_d3d8_bind_epoch) g_d3d8_bind_epoch = 1; }

void d3d8_shaders_prepare_draw(DWORD fvf)
{
    ID3D11DeviceContext *ctx = d3d8_GetD3D11Context();
    ID3D11InputLayout *layout;
    D3D11_MAPPED_SUBRESOURCE mapped;
    const D3DMATRIX *world, *view, *proj;
    const DWORD *rs;
    HRESULT hr;

    if (!ctx || !g_vs || !g_ps) return;
    d3d8_BindInvalidate();   /* rebinds VS, PS, layout and both CB slots */

    rs = d3d8_GetRenderStates();

    /* Bind shaders */
    ID3D11DeviceContext_VSSetShader(ctx, g_vs, NULL, 0);

    /* Bind input layout */
    layout = get_or_create_layout(fvf);
    if (layout)
        ID3D11DeviceContext_IASetInputLayout(ctx, layout);

    /* ---- VS Transform CB (b0) ---- */
    hr = ID3D11DeviceContext_Map(ctx, (ID3D11Resource *)g_vs_cb, 0, D3D11_MAP_WRITE_DISCARD, 0, &mapped);
    if (SUCCEEDED(hr)) {
        VSTransformConstants *cb = (VSTransformConstants *)mapped.pData;
        memset(cb, 0, sizeof(*cb));

        if (fvf & D3DFVF_XYZRHW) {
            float identity[16] = { 1,0,0,0, 0,1,0,0, 0,0,1,0, 0,0,0,1 };
            memcpy(cb->wvp, identity, sizeof(identity));
            memcpy(cb->world, identity, sizeof(identity));
            memcpy(cb->world_inv_transpose, identity, sizeof(identity));
            cb->screen_w = (float)d3d8_GetBackbufferWidth();
            cb->screen_h = (float)d3d8_GetBackbufferHeight();
            cb->flags = 0x01; /* pre-transformed */
        } else {
            float wv[16], wvp[16], wvp_t[16], world_t[16];
            float world_inv[16], world_inv_t[16];

            world = d3d8_GetTransform(D3DTS_WORLD);
            view  = d3d8_GetTransform(D3DTS_VIEW);
            proj  = d3d8_GetTransform(D3DTS_PROJECTION);

            mat4_mul(wv, (const float *)world, (const float *)view);
            mat4_mul(wvp, wv, (const float *)proj);
            mat4_transpose(wvp_t, wvp);
            memcpy(cb->wvp, wvp_t, sizeof(wvp_t));

            mat4_transpose(world_t, (const float *)world);
            memcpy(cb->world, world_t, sizeof(world_t));

            /* WorldInvTranspose = transpose(inverse(world)) */
            mat4_inverse(world_inv, (const float *)world);
            mat4_transpose(world_inv_t, world_inv);
            memcpy(cb->world_inv_transpose, world_inv_t, sizeof(world_inv_t));

            cb->screen_w = (float)d3d8_GetBackbufferWidth();
            cb->screen_h = (float)d3d8_GetBackbufferHeight();
            cb->flags = 0;

            /* Compute eye position from inverse view matrix */
            {
                float view_inv[16];
                mat4_inverse(view_inv, (const float *)view);
                cb->eye_pos[0] = view_inv[12];
                cb->eye_pos[1] = view_inv[13];
                cb->eye_pos[2] = view_inv[14];
                cb->eye_pos[3] = 1.0f;
            }
        }

        if (fvf & D3DFVF_DIFFUSE) cb->flags |= 0x02;
        if (fvf & D3DFVF_SPECULAR) cb->flags |= 0x04;
        if (fvf & D3DFVF_NORMAL) cb->flags |= 0x08;
        if (rs && rs[D3DRS_LIGHTING]) cb->flags |= 0x10;

        /* Fog parameters */
        if (rs && rs[D3DRS_FOGENABLE]) {
            float fog_start, fog_end, fog_density;
            memcpy(&fog_start, &rs[D3DRS_FOGSTART], sizeof(float));
            memcpy(&fog_end, &rs[D3DRS_FOGEND], sizeof(float));
            memcpy(&fog_density, &rs[D3DRS_FOGDENSITY], sizeof(float));
            cb->fog_params[0] = fog_start;
            cb->fog_params[1] = fog_end;
            cb->fog_params[2] = fog_density;
            cb->fog_params[3] = (float)rs[D3DRS_FOGTABLEMODE];
        }

        ID3D11DeviceContext_Unmap(ctx, (ID3D11Resource *)g_vs_cb, 0);
    }

    /* ---- VS Lighting CB (b1) ---- */
    hr = ID3D11DeviceContext_Map(ctx, (ID3D11Resource *)g_vs_light_cb, 0, D3D11_MAP_WRITE_DISCARD, 0, &mapped);
    if (SUCCEEDED(hr)) {
        VSLightingConstants *lb = (VSLightingConstants *)mapped.pData;
        const D3DMATERIAL8 *mat = d3d8_GetMaterial();
        UINT i, active_count = 0;
        memset(lb, 0, sizeof(*lb));

        /* Global ambient */
        if (rs) {
            DWORD amb = rs[D3DRS_AMBIENT];
            lb->global_ambient[0] = ((amb >> 16) & 0xFF) / 255.0f;
            lb->global_ambient[1] = ((amb >>  8) & 0xFF) / 255.0f;
            lb->global_ambient[2] = ((amb >>  0) & 0xFF) / 255.0f;
            lb->global_ambient[3] = ((amb >> 24) & 0xFF) / 255.0f;
        }

        /* Material */
        if (mat) {
            memcpy(lb->mat_diffuse,  &mat->Diffuse, 16);
            memcpy(lb->mat_ambient,  &mat->Ambient, 16);
            memcpy(lb->mat_specular, &mat->Specular, 16);
            memcpy(lb->mat_emissive, &mat->Emissive, 16);
            lb->mat_power = mat->Power;
        } else {
            lb->mat_diffuse[0] = lb->mat_diffuse[1] = lb->mat_diffuse[2] = lb->mat_diffuse[3] = 1.0f;
            lb->mat_ambient[0] = lb->mat_ambient[1] = lb->mat_ambient[2] = lb->mat_ambient[3] = 1.0f;
        }

        /* Lights — pack enabled lights contiguously */
        for (i = 0; i < d3d8_GetNumLights() && active_count < 8; i++) {
            const D3DLIGHT8 *light;
            if (!d3d8_GetLightEnable(i)) continue;
            light = d3d8_GetLight(i);
            if (!light) continue;

            lb->lights[active_count].pos_type[0] = light->Position.x;
            lb->lights[active_count].pos_type[1] = light->Position.y;
            lb->lights[active_count].pos_type[2] = light->Position.z;
            lb->lights[active_count].pos_type[3] = (float)light->Type;

            lb->lights[active_count].dir_range[0] = light->Direction.x;
            lb->lights[active_count].dir_range[1] = light->Direction.y;
            lb->lights[active_count].dir_range[2] = light->Direction.z;
            lb->lights[active_count].dir_range[3] = light->Range;

            memcpy(lb->lights[active_count].diffuse,  &light->Diffuse, 16);
            memcpy(lb->lights[active_count].ambient,  &light->Ambient, 16);
            memcpy(lb->lights[active_count].specular, &light->Specular, 16);

            lb->lights[active_count].atten[0] = light->Attenuation0;
            lb->lights[active_count].atten[1] = light->Attenuation1;
            lb->lights[active_count].atten[2] = light->Attenuation2;
            lb->lights[active_count].atten[3] = light->Falloff;

            lb->lights[active_count].spot[0] = cosf(light->Theta * 0.5f);
            lb->lights[active_count].spot[1] = cosf(light->Phi * 0.5f);

            active_count++;
        }
        lb->num_lights = active_count;

        ID3D11DeviceContext_Unmap(ctx, (ID3D11Resource *)g_vs_light_cb, 0);
    }

    {
        ID3D11Buffer *vs_cbs[2] = { g_vs_cb, g_vs_light_cb };
        ID3D11DeviceContext_VSSetConstantBuffers(ctx, 0, 2, vs_cbs);
    }
    d3d8_shaders_prepare_pixel();
}

/* NV2A fixed-function draws supply their own VS, layout and lighting buffer.
 * Share the full pixel setup without uploading unused generic VS constants.
 * Always rebind: checkpoint restore and other draw paths can change bindings. */
void d3d8_shaders_prepare_pixel(void)
{
    ID3D11DeviceContext *ctx = d3d8_GetD3D11Context();
    D3D11_MAPPED_SUBRESOURCE mapped;
    const DWORD *rs = d3d8_GetRenderStates();
    HRESULT hr;
    if (!ctx || !g_ps) return;
    ID3D11DeviceContext_PSSetShader(ctx, g_ps, NULL, 0);

    /* ---- PS Constant Buffer ---- */
    hr = ID3D11DeviceContext_Map(ctx, (ID3D11Resource *)g_ps_cb, 0, D3D11_MAP_WRITE_DISCARD, 0, &mapped);
    if (SUCCEEDED(hr)) {
        PSConstants *pc = (PSConstants *)mapped.pData;
        UINT stage;
        memset(pc, 0, sizeof(*pc));

        /* Texture factor */
        if (rs) {
            DWORD tf = rs[D3DRS_TEXTUREFACTOR];
            pc->tex_factor[0] = ((tf >> 16) & 0xFF) / 255.0f;
            pc->tex_factor[1] = ((tf >>  8) & 0xFF) / 255.0f;
            pc->tex_factor[2] = ((tf >>  0) & 0xFF) / 255.0f;
            pc->tex_factor[3] = ((tf >> 24) & 0xFF) / 255.0f;
        }

        /* Fog color */
        if (rs && rs[D3DRS_FOGENABLE]) {
            DWORD fc = rs[D3DRS_FOGCOLOR];
            pc->fog_color[0] = ((fc >> 16) & 0xFF) / 255.0f;
            pc->fog_color[1] = ((fc >>  8) & 0xFF) / 255.0f;
            pc->fog_color[2] = ((fc >>  0) & 0xFF) / 255.0f;
            pc->fog_color[3] = 1.0f;
            pc->ps_flags |= 2; /* fog enabled */
        }

        /* Alpha test */
        if (rs && rs[D3DRS_ALPHATESTENABLE]) {
            pc->alpha_ref = rs[D3DRS_ALPHAREF] / 255.0f;
            pc->alpha_func = rs[D3DRS_ALPHAFUNC];
            pc->ps_flags |= 1;
        }

        /* Specular add */
        if (rs && rs[D3DRS_SPECULARENABLE])
            pc->ps_flags |= 4;
        pc->fighter_mask = d3d8_GetFighterMaskValue();

        /* Per-stage texture state */
        for (stage = 0; stage < 4; stage++) {
            const DWORD *tss = d3d8_GetTSS(stage);
            if (!tss) {
                pc->stage_color[stage][0] = D3DTOP_DISABLE;
                continue;
            }

            /* Use the stored state directly. Substituting a default for a
             * ZERO argument is wrong: D3DTA_DIFFUSE is 0, so a stage that
             * deliberately selects the diffuse colour was silently given
             * D3DTA_TEXTURE and sampled a stage that may not be bound.
             * The defaults are seeded at device creation instead. */
            DWORD colorop = tss[D3DTSS_COLOROP];
            if (colorop == 0) colorop = (stage == 0) ? D3DTOP_MODULATE : D3DTOP_DISABLE;

            pc->stage_color[stage][0] = colorop;
            pc->stage_color[stage][1] = tss[D3DTSS_COLORARG1];
            pc->stage_color[stage][2] = tss[D3DTSS_COLORARG2];
            pc->stage_color[stage][3] = tss[D3DTSS_ALPHAOP] ? tss[D3DTSS_ALPHAOP] :
                                         (stage == 0 ? D3DTOP_SELECTARG1 : D3DTOP_DISABLE);

            pc->stage_alpha[stage][0] = tss[D3DTSS_ALPHAARG1];
            pc->stage_alpha[stage][1] = tss[D3DTSS_ALPHAARG2];
        }

        ID3D11DeviceContext_Unmap(ctx, (ID3D11Resource *)g_ps_cb, 0);
    }

    ID3D11DeviceContext_PSSetConstantBuffers(ctx, 0, 1, &g_ps_cb);
}

/* ================================================================
 * NV2A fixed-function vertex shader (see d3d8_nv2aff.h)
 *
 * Mirrors the pgraph translator's CPU path operation for operation:
 * nv_transform_clip + nv_fit_to_backbuffer + the XYZRHW re-homogenise are
 * folded into Clip[]; nv_light_vertex is ported line for line; colours are
 * quantised to 8 bits the way nv_pack_color does before interpolation; the
 * combiner-factor fold uses the same integer rounding.
 * ================================================================ */
static const char g_nv2aff_vs_source[] =
    "#ifndef NV_RAWCB\n"
    "cbuffer NvFF : register(b0) {\n"
    "    float4 Clip[4];\n"
    "    float4 MV[3];\n"
    "    float4 LDir[4];\n"
    "    float4 LAmb[4];\n"
    "    float4 LDif[4];\n"
    "    float4 LAtt[4];\n"
    "    float4 AmbEmis;\n"
    "    float4 Fold;\n"
    "    uint   Flags;\n"
    "    uint3  _pad;\n"
    "    float4 FogPlane;\n"
    "    float4 FogParam;\n"
    "    float4 TexMat1[4];\n"
    "    float4 Tex1Mode;\n"
    "    float4 LSpec[4];\n"
    "    float4 LHalf[4];\n"
    "    float4 Spec;\n"
    "    float4 TexMat0[4];\n"
    "    float4 Tex0Mode;\n"
    "    float4 LSpotDir[4];\n"
    "    float4 LSpotFall[4];\n"
    "};\n"
    "#define NV_CLIP(b, k)      Clip[k]\n"
    "#define NV_MV(b, k)        MV[k]\n"
    "#define NV_LDIR(b, k)      LDir[k]\n"
    "#define NV_LAMB(b, k)      LAmb[k]\n"
    "#define NV_LDIF(b, k)      LDif[k]\n"
    "#define NV_LATT(b, k)      LAtt[k]\n"
    "#define NV_AMBEMIS(b)      AmbEmis\n"
    "#define NV_FOLD(b)         Fold\n"
    "#define NV_FLAGS(b)        Flags\n"
    "#define NV_FOGPLANE(b)     FogPlane\n"
    "#define NV_FOGPARAM(b)     FogParam\n"
    "#define NV_TEXMAT1(b, k)   TexMat1[k]\n"
    "#define NV_TEX1MODE(b)     Tex1Mode\n"
    "#define NV_LSPEC(b, k)     LSpec[k]\n"
    "#define NV_LHALF(b, k)     LHalf[k]\n"
    "#define NV_SPEC(b)         Spec\n"
    "#define NV_TEXMAT0(b, k)   TexMat0[k]\n"
    "#define NV_TEX0MODE(b)     Tex0Mode\n"
    "#define NV_LSPOTDIR(b, k)  LSpotDir[k]\n"
    "#define NV_LSPOTFALL(b, k) LSpotFall[k]\n"
    "#else\n"
    /* 0.0.191: the constants live in the vertex ring (see d3d8_DrawNv2aFF);
     * same layout as Nv2aFFConstants. Read directly via byte offsets rather
     * than populating static global arrays: vkd3d-shader (Proton 10+ and native
     * Linux) aliases static global array writes across unrolled loops and drops
     * MV[] / LDir[] / LDif[], leaving 3D geometry with ambient lighting only. */
    "ByteAddressBuffer NvRing : register(t0);\n"
    "float4 nv_f4(uint b, uint idx) { return asfloat(NvRing.Load4(b + idx * 16u)); }\n"
    "uint   nv_u1(uint b, uint idx) { return NvRing.Load(b + idx * 16u); }\n"
    "#define NV_CLIP(b, k)      nv_f4(b, (uint)(k))\n"
    "#define NV_MV(b, k)        nv_f4(b, 4u  + (uint)(k))\n"
    "#define NV_LDIR(b, k)      nv_f4(b, 7u  + (uint)(k))\n"
    "#define NV_LAMB(b, k)      nv_f4(b, 11u + (uint)(k))\n"
    "#define NV_LDIF(b, k)      nv_f4(b, 15u + (uint)(k))\n"
    "#define NV_LATT(b, k)      nv_f4(b, 19u + (uint)(k))\n"
    "#define NV_AMBEMIS(b)      nv_f4(b, 23u)\n"
    "#define NV_FOLD(b)         nv_f4(b, 24u)\n"
    "#define NV_FLAGS(b)        nv_u1(b, 25u)\n"
    "#define NV_FOGPLANE(b)     nv_f4(b, 26u)\n"
    "#define NV_FOGPARAM(b)     nv_f4(b, 27u)\n"
    "#define NV_TEXMAT1(b, k)   nv_f4(b, 28u + (uint)(k))\n"
    "#define NV_TEX1MODE(b)     nv_f4(b, 32u)\n"
    "#define NV_LSPEC(b, k)     nv_f4(b, 33u + (uint)(k))\n"
    "#define NV_LHALF(b, k)     nv_f4(b, 37u + (uint)(k))\n"
    "#define NV_SPEC(b)         nv_f4(b, 41u)\n"
    "#define NV_TEXMAT0(b, k)   nv_f4(b, 42u + (uint)(k))\n"
    "#define NV_TEX0MODE(b)     nv_f4(b, 46u)\n"
    "#define NV_LSPOTDIR(b, k)  nv_f4(b, 47u + (uint)(k))\n"
    "#define NV_LSPOTFALL(b, k) nv_f4(b, 51u + (uint)(k))\n"
    "#endif\n"
    "struct VS_IN {\n"
    "    float4 pos   : POSITION;\n"
    "    float3 nrm   : NORMAL;\n"
    "    float4 color : COLOR0;\n"
    "    float2 uv    : TEXCOORD0;\n"
    "    float2 uv1   : TEXCOORD1;\n"
    "#ifdef NV_RAWCB\n"
    "    uint   cbi   : CBIDX;\n"
    "#endif\n"
    "};\n"
    "struct VS_OUT {\n"
    "    float4 pos      : SV_POSITION;\n"
    "    float4 diffuse  : COLOR0;\n"
    "    float4 specular : COLOR1;\n"
    "    float2 tex0     : TEXCOORD0;\n"
    "    float2 tex1     : TEXCOORD1;\n"
    "    float2 tex2     : TEXCOORD2;\n"
    "    float2 tex3     : TEXCOORD3;\n"
    "    float  fog      : TEXCOORD4;\n"
    "#ifndef NO_CLIPDIST\n"
    "    float2 clipd    : SV_ClipDistance0;\n"
    "#endif\n"
    "};\n"
    "float4 quant(float4 c) {\n"                 /* nv_pack_color: (int)(c*255+0.5) clamped */
    "    return clamp(floor(c * 255.0 + 0.5), 0.0, 255.0) / 255.0;\n"
    "}\n"
    "float2 nv_texcoord(VS_IN i, uint b, float2 uv, float4 mode, float4 tm0, float4 tm1, float4 tm2, float4 tm3) {\n"
    "        float4 t1 = float4(uv, 0, 1);\n"
    "        uint tg = (uint)mode.x;\n"
    "        if (tg != 0u) {\n"
    "            float4 mv0 = NV_MV(b, 0), mv1 = NV_MV(b, 1), mv2 = NV_MV(b, 2);\n"
    "            float3 Pe = float3(dot(mv0.xyz, i.pos.xyz) + mv0.w * i.pos.w,\n"
    "                               dot(mv1.xyz, i.pos.xyz) + mv1.w * i.pos.w,\n"
    "                               dot(mv2.xyz, i.pos.xyz) + mv2.w * i.pos.w);\n"
    "            float3 Ne = float3(dot(mv0.xyz, i.nrm),\n"
    "                               dot(mv1.xyz, i.nrm),\n"
    "                               dot(mv2.xyz, i.nrm));\n"
    "            float nl = sqrt(dot(Ne, Ne));\n"
    "            if (nl > 1e-12) Ne = Ne / nl;\n"
    "            float pl = sqrt(dot(Pe, Pe));\n"
    "            float3 U = (pl > 1e-12) ? Pe / pl : float3(0, 0, -1);\n"
    "            float3 R = U - 2.0 * dot(Ne, U) * Ne;\n"
    "            if (tg == 1u)      t1 = float4(R, 1);\n"
    "            else if (tg == 2u) { float m = 2.0 * sqrt(R.x * R.x + R.y * R.y + (R.z + 1.0) * (R.z + 1.0));\n"
    "                                 t1 = (m > 1e-12) ? float4(R.x / m + 0.5, R.y / m + 0.5, 0, 1) : float4(0.5, 0.5, 0, 1); }\n"
    "            else if (tg == 3u) t1 = float4(Ne, 1);\n"
    "            else               t1 = float4(Pe, 1);\n"
    "        }\n"
    "        if (mode.y != 0.0)\n"
    "            t1 = float4(dot(tm0, t1), dot(tm1, t1), dot(tm2, t1), dot(tm3, t1));\n"
    "        if (mode.z != 0.0 && abs(t1.w) > 1e-6) t1.xy = t1.xy / t1.w;\n"
    "        return t1.xy;\n"
    "}\n"
    "VS_OUT main(VS_IN i) {\n"
    "    VS_OUT o;\n"
    "#ifdef NV_RAWCB\n"
    "    uint b = i.cbi * 64u;\n"
    "#else\n"
    "    uint b = 0u;\n"
    "#endif\n"
    "    float4 c = float4(dot(NV_CLIP(b, 0), i.pos), dot(NV_CLIP(b, 1), i.pos),\n"
    "                      dot(NV_CLIP(b, 2), i.pos), dot(NV_CLIP(b, 3), i.pos));\n"
    "    o.pos = c;\n"
    "#ifndef NO_CLIPDIST\n"
    "    o.clipd = float2(c.w - 0.01, c.z);\n"       /* W > near epsilon, Z >= 0 */
    "#endif\n"
    "    uint flags = NV_FLAGS(b);\n"
    "    float4 col = float4(1, 1, 1, 1);\n"
    "    float4 specOut = float4(0, 0, 0, 0);\n"
    "    if (flags & 4u) {\n"                        /* vertex colour */
    "        col = i.color;\n"
    "    } else if (flags & 1u) {\n"                 /* NV2A fixed-function lighting */
    "        float4 mv0 = NV_MV(b, 0), mv1 = NV_MV(b, 1), mv2 = NV_MV(b, 2);\n"
    "        float3 P = float3(dot(mv0.xyz, i.pos.xyz) + mv0.w,\n"
    "                          dot(mv1.xyz, i.pos.xyz) + mv1.w,\n"
    "                          dot(mv2.xyz, i.pos.xyz) + mv2.w);\n"
    "        float3 N = float3(dot(mv0.xyz, i.nrm),\n"
    "                          dot(mv1.xyz, i.nrm),\n"
    "                          dot(mv2.xyz, i.nrm));\n"
    "        float len = sqrt(dot(N, N));\n"
    "        if (len > 1e-12) N = N / len;\n"
    "        float4 ambEmis = NV_AMBEMIS(b);\n"
    "        float4 spec = NV_SPEC(b);\n"
    "        float3 rgb = ambEmis.rgb;\n"
    "        float3 srgb = float3(0, 0, 0);\n"
    "        float plen = sqrt(dot(P, P));\n"
    "        float3 V = (plen > 1e-12) ? -P / plen : float3(0, 0, 1);\n"
    "        [unroll] for (int l = 0; l < 4; l++) {\n"
    "            float4 ldir = NV_LDIR(b, l);\n"
    "            float type = ldir.w;\n"
    "            if (type == 0.0) continue;\n"
    "            float3 L; float att = 1.0;\n"
    "            if (type == 1.0) {\n"
    "                L = ldir.xyz;\n"
    "            } else {\n"
    "                L = ldir.xyz - P;\n"
    "                float d = sqrt(dot(L, L));\n"
    "                if (d <= 1e-12) continue;\n"
    "                L = L / d;\n"
    "                float4 latt = NV_LATT(b, l);\n"
    "                float den = latt.x + latt.y * d + latt.z * d * d;\n"
    "                att = (den > 1e-12) ? 1.0 / den : 1.0;\n"
    "                if (latt.w > 0.0 && d > latt.w) att = 0.0;\n"
    "                if (type == 3.0) {\n"                  /* NV2A spot cone (xemu vsh-ff) */
    "                    float4 lspotd = NV_LSPOTDIR(b, l);\n"
    "                    float s = dot(lspotd.xyz, L) + lspotd.w;\n"
    "                    if (s <= 0.0) att = 0.0;\n"
    "                    else if (s < 1.0) {\n"
    "                        float4 lspotf = NV_LSPOTFALL(b, l);\n"
    "                        float sf = 0.0;\n"
    "                        if (s > -lspotf.x) {\n"
    "                            float den2 = lspotf.y * s + lspotf.z;\n"
    "                            if (den2 == 0.0) sf = 1.0;\n"
    "                            else if (den2 > 0.0) sf = clamp((s + lspotf.x) / den2, 0.0, 1.0);\n"
    "                        }\n"
    "                        att *= sf;\n"
    "                    }\n"
    "                }\n"
    "            }\n"
    "            float ndotl = max(dot(N, L), 0.0);\n"
    "            rgb += att * (NV_LAMB(b, l).rgb + NV_LDIF(b, l).rgb * ndotl);\n"
    "            if (spec.y != 0.0 && ndotl > 0.0) {\n"     /* NV2A specular: pow(N.H, power) */
    "                float3 H = (type == 1.0) ? NV_LHALF(b, l).xyz : (L + V);\n"
    "                float hl = sqrt(dot(H, H));\n"
    "                if (hl > 1e-12) H = H / hl;\n"
    "                float ndoth = max(dot(N, H), 0.0);\n"
    "                srgb += att * NV_LSPEC(b, l).rgb * pow(ndoth, spec.x);\n"
    "            }\n"
    "        }\n"
    "        col = quant(float4(rgb, ambEmis.w));\n"
    "        specOut = quant(float4(srgb, 0.0));\n"
    "    } else if (flags & 2u) {\n"                 /* lighting on, every light off */
    "        float4 ambEmis = NV_AMBEMIS(b);\n"
    "        col = quant(float4(ambEmis.rgb, ambEmis.w));\n"
    "    }\n"
    "    if (flags & 8u) {\n"                        /* combiner factor fold: (c*f + 127) / 255 per channel */
    "        float4 c8 = floor(col * 255.0 + 0.5);\n"
    "        col = floor((c8 * NV_FOLD(b) + 127.0) / 255.0) / 255.0;\n"
    "    }\n"
    "    o.diffuse = col;\n"
    "    o.specular = specOut;\n"
    "    float4 t0m = NV_TEX0MODE(b);\n"
    "    if (t0m.x != 0.0 || t0m.y != 0.0 || t0m.z != 0.0)\n"
    "        o.tex0 = nv_texcoord(i, b, i.uv, t0m, NV_TEXMAT0(b, 0), NV_TEXMAT0(b, 1), NV_TEXMAT0(b, 2), NV_TEXMAT0(b, 3));\n"
    "    else\n"
    "        o.tex0 = i.uv;\n"
    "    float4 t1m = NV_TEX1MODE(b);\n"
    "    if (t1m.x != 0.0 || t1m.y != 0.0 || t1m.z != 0.0)\n"
    "        o.tex1 = nv_texcoord(i, b, i.uv1, t1m, NV_TEXMAT1(b, 0), NV_TEXMAT1(b, 1), NV_TEXMAT1(b, 2), NV_TEXMAT1(b, 3));\n"
    "    else\n"
    "        o.tex1 = i.uv1;\n"
    "    o.tex2 = i.uv;\n"
    "    o.tex3 = i.uv;\n"
    "    o.fog = 1.0;\n"
    "    if (flags & 16u) {\n"                     /* NV2A fog, as xemu computes it */
    "        float4 mv0 = NV_MV(b, 0), mv1 = NV_MV(b, 1), mv2 = NV_MV(b, 2);\n"
    "        float3 E = float3(dot(mv0.xyz, i.pos.xyz) + mv0.w * i.pos.w,\n"
    "                          dot(mv1.xyz, i.pos.xyz) + mv1.w * i.pos.w,\n"
    "                          dot(mv2.xyz, i.pos.xyz) + mv2.w * i.pos.w);\n"
    "        float4 fogPlane = NV_FOGPLANE(b);\n"
    "        float4 fogParam = NV_FOGPARAM(b);\n"
    "        uint gen = (uint)fogParam.z, mode = (uint)fogParam.w;\n"
    "        float d = 0.0;\n"
    "        if (gen == 1u)      d = length(E);\n"
    "        else if (gen == 2u) d = dot(fogPlane.xyz, E) + fogPlane.w;\n"
    "        else if (gen == 3u) d = abs(dot(fogPlane.xyz, E) + fogPlane.w);\n"
    "        if (mode & 4u) d = abs(d);\n"
    "        float f;\n"
    "        if ((mode & 3u) == 1u)      f = fogParam.x + exp2(d * fogParam.y * 16.0) - 1.5;\n"
    "        else if ((mode & 3u) == 2u) f = fogParam.x + exp2(-d * d * fogParam.y * fogParam.y * 32.0) - 1.5;\n"
    "        else                        f = fogParam.x + d * fogParam.y - 1.0;\n"
    "        o.fog = saturate(f);\n"
    "    }\n"
    "    return o;\n"
    "}\n";

static ID3D11VertexShader *g_nv2aff_vs;
static ID3D11InputLayout  *g_nv2aff_layout;
static ID3D11Buffer       *g_nv2aff_cb;
static unsigned            g_nv2aff_bound_epoch;   /* epoch of the last full bind */
static int                 g_nv2aff_bound_mode;    /* 1 cbuffer VS, 2 ring-constants VS */
/* 0.0.191: the same shader reading its constants from the vertex ring
 * (NV_RAWCB): one Map per draw instead of two. */
static ID3D11VertexShader *g_nv2aff_vs_raw;
static ID3D11InputLayout  *g_nv2aff_layout_raw;
static ID3D11ShaderResourceView *g_nv2aff_raw_srv_bound;
static Nv2aFFConstants     g_nv2aff_cb_last;       /* what g_nv2aff_cb holds */
static int                 g_nv2aff_cb_valid;

long d3d8_Nv2aFF_Init(void)
{
    ID3DBlob *blob = NULL, *errors = NULL;
    D3D11_BUFFER_DESC cbd;
    HRESULT hr;
    static const D3D11_INPUT_ELEMENT_DESC elems[] = {
        { "POSITION", 0, DXGI_FORMAT_R32G32B32A32_FLOAT, 0,  0, D3D11_INPUT_PER_VERTEX_DATA, 0 },
        { "NORMAL",   0, DXGI_FORMAT_R32G32B32_FLOAT,    0, 16, D3D11_INPUT_PER_VERTEX_DATA, 0 },
        { "COLOR",    0, DXGI_FORMAT_B8G8R8A8_UNORM,     0, 28, D3D11_INPUT_PER_VERTEX_DATA, 0 },
        { "TEXCOORD", 0, DXGI_FORMAT_R32G32_FLOAT,       0, 32, D3D11_INPUT_PER_VERTEX_DATA, 0 },
        { "TEXCOORD", 1, DXGI_FORMAT_R32G32_FLOAT,       0, 40, D3D11_INPUT_PER_VERTEX_DATA, 0 },
    };

    int no_clipdist = 0;
    hr = D3DCompile(g_nv2aff_vs_source, strlen(g_nv2aff_vs_source), "vs_nv2aff",
                    NULL, NULL, "main", "vs_5_0", 0, 0, &blob, &errors);
    if (FAILED(hr)) {
        no_clipdist = 1;
        /* Wine's vkd3d d3dcompiler (Proton 10 / Sarek) rejects SV_ClipDistance
         * (0.0.180, from upstream 90776ac). Both planes are redundant here: c
         * reaches the rasterizer undivided and DepthClipEnable already drops
         * z < 0 and w < z, which covers the W > 0.01 epsilon (only the CPU
         * path divides by W afterwards). On Windows the first compile works. */
        static const D3D_SHADER_MACRO no_clip[] = { { "NO_CLIPDIST", "1" }, { NULL, NULL } };
        if (errors) {
            fprintf(stderr, "nv2aff VS: %s -- retrying without SV_ClipDistance\n",
                    (const char *)ID3D10Blob_GetBufferPointer(errors));
            ID3D10Blob_Release(errors); errors = NULL;
        }
        hr = D3DCompile(g_nv2aff_vs_source, strlen(g_nv2aff_vs_source), "vs_nv2aff",
                        no_clip, NULL, "main", "vs_5_0", 0, 0, &blob, &errors);
        if (SUCCEEDED(hr)) fprintf(stderr, "nv2aff VS built without SV_ClipDistance\n");
    }
    if (FAILED(hr)) {
        if (errors) {
            fprintf(stderr, "nv2aff VS compile failed: %s\n", (const char *)ID3D10Blob_GetBufferPointer(errors));
            ID3D10Blob_Release(errors);
        }
        return hr;
    }
    hr = ID3D11Device_CreateVertexShader(d3d8_GetD3D11Device(),
        ID3D10Blob_GetBufferPointer(blob), ID3D10Blob_GetBufferSize(blob), NULL, &g_nv2aff_vs);
    if (SUCCEEDED(hr))
        hr = ID3D11Device_CreateInputLayout(d3d8_GetD3D11Device(), elems, 5,
            ID3D10Blob_GetBufferPointer(blob), ID3D10Blob_GetBufferSize(blob), &g_nv2aff_layout);
    ID3D10Blob_Release(blob);
    if (FAILED(hr)) return hr;

    /* The ring-constants variant. Optional: without it every draw uses the
     * constant buffer as before. */
    if (sizeof(Nv2aFFConstants) == 55 * 16) {
        static const D3D11_INPUT_ELEMENT_DESC elems_raw[] = {
            { "POSITION", 0, DXGI_FORMAT_R32G32B32A32_FLOAT, 0,  0, D3D11_INPUT_PER_VERTEX_DATA, 0 },
            { "NORMAL",   0, DXGI_FORMAT_R32G32B32_FLOAT,    0, 16, D3D11_INPUT_PER_VERTEX_DATA, 0 },
            { "COLOR",    0, DXGI_FORMAT_B8G8R8A8_UNORM,     0, 28, D3D11_INPUT_PER_VERTEX_DATA, 0 },
            { "TEXCOORD", 0, DXGI_FORMAT_R32G32_FLOAT,       0, 32, D3D11_INPUT_PER_VERTEX_DATA, 0 },
            { "TEXCOORD", 1, DXGI_FORMAT_R32G32_FLOAT,       0, 40, D3D11_INPUT_PER_VERTEX_DATA, 0 },
            { "CBIDX",    0, DXGI_FORMAT_R32_UINT,           1,  0, D3D11_INPUT_PER_INSTANCE_DATA, 1 },
        };
        static const D3D_SHADER_MACRO raw_m[] = { { "NV_RAWCB", "1" }, { NULL, NULL } };
        static const D3D_SHADER_MACRO raw_nc[] = { { "NV_RAWCB", "1" }, { "NO_CLIPDIST", "1" }, { NULL, NULL } };
        ID3DBlob *rb = NULL, *re = NULL;
        HRESULT rh = D3DCompile(g_nv2aff_vs_source, strlen(g_nv2aff_vs_source), "vs_nv2aff_raw",
                                no_clipdist ? raw_nc : raw_m, NULL, "main", "vs_5_0", 0, 0, &rb, &re);
        if (SUCCEEDED(rh)) {
            rh = ID3D11Device_CreateVertexShader(d3d8_GetD3D11Device(),
                ID3D10Blob_GetBufferPointer(rb), ID3D10Blob_GetBufferSize(rb), NULL, &g_nv2aff_vs_raw);
            if (SUCCEEDED(rh))
                rh = ID3D11Device_CreateInputLayout(d3d8_GetD3D11Device(), elems_raw, 6,
                    ID3D10Blob_GetBufferPointer(rb), ID3D10Blob_GetBufferSize(rb), &g_nv2aff_layout_raw);
            ID3D10Blob_Release(rb);
        }
        if (FAILED(rh)) {
            fprintf(stderr, "nv2aff VS (ring constants) unavailable (hr %08lX%s%s): constant buffer per draw\n",
                    (unsigned long)rh, re ? ": " : "", re ? (const char *)ID3D10Blob_GetBufferPointer(re) : "");
            if (g_nv2aff_vs_raw) { ID3D11VertexShader_Release(g_nv2aff_vs_raw); g_nv2aff_vs_raw = NULL; }
            if (g_nv2aff_layout_raw) { ID3D11InputLayout_Release(g_nv2aff_layout_raw); g_nv2aff_layout_raw = NULL; }
        } else {
            fprintf(stderr, "nv2aff VS: constants from the vertex ring (one map per draw)\n");
        }
        if (re) ID3D10Blob_Release(re);
    }

    memset(&cbd, 0, sizeof cbd);
    cbd.ByteWidth = (sizeof(Nv2aFFConstants) + 15) & ~15u;
    cbd.Usage = D3D11_USAGE_DYNAMIC;
    cbd.BindFlags = D3D11_BIND_CONSTANT_BUFFER;
    cbd.CPUAccessFlags = D3D11_CPU_ACCESS_WRITE;
    return ID3D11Device_CreateBuffer(d3d8_GetD3D11Device(), &cbd, NULL, &g_nv2aff_cb);
}

void d3d8_Nv2aFF_Shutdown(void)
{
    g_nv2aff_bound_epoch = 0;
    g_nv2aff_cb_valid = 0;
    if (g_nv2aff_cb)     { ID3D11Buffer_Release(g_nv2aff_cb); g_nv2aff_cb = NULL; }
    if (g_nv2aff_layout) { ID3D11InputLayout_Release(g_nv2aff_layout); g_nv2aff_layout = NULL; }
    if (g_nv2aff_vs)     { ID3D11VertexShader_Release(g_nv2aff_vs); g_nv2aff_vs = NULL; }
    if (g_nv2aff_layout_raw) { ID3D11InputLayout_Release(g_nv2aff_layout_raw); g_nv2aff_layout_raw = NULL; }
    if (g_nv2aff_vs_raw)     { ID3D11VertexShader_Release(g_nv2aff_vs_raw); g_nv2aff_vs_raw = NULL; }
    g_nv2aff_raw_srv_bound = NULL;
    g_nv2aff_bound_mode = 0;
}

int d3d8_Nv2aFF_RawAvailable(void)
{
    return g_nv2aff_vs_raw && g_nv2aff_layout_raw;
}

/* Bind the ring-constants VS: shader, layout and the ring at VS t0. The
 * constants themselves are in the ring, addressed per draw through the
 * instance-rate CBIDX attribute (see d3d8_DrawNv2aFF). */
int d3d8_Nv2aFF_BindRaw(ID3D11ShaderResourceView *ring_srv)
{
    ID3D11DeviceContext *ctx = d3d8_GetD3D11Context();
    if (!ctx || !g_nv2aff_vs_raw || !g_nv2aff_layout_raw || !ring_srv) return 0;
    if (g_nv2aff_bound_epoch != g_d3d8_bind_epoch || g_nv2aff_bound_mode != 2 ||
        g_nv2aff_raw_srv_bound != ring_srv) {
        ID3D11DeviceContext_VSSetShader(ctx, g_nv2aff_vs_raw, NULL, 0);
        ID3D11DeviceContext_IASetInputLayout(ctx, g_nv2aff_layout_raw);
        ID3D11DeviceContext_VSSetShaderResources(ctx, 0, 1, &ring_srv);
        g_nv2aff_raw_srv_bound = ring_srv;
        g_nv2aff_bound_epoch = g_d3d8_bind_epoch;
        g_nv2aff_bound_mode = 2;
    }
    return 1;
}

int d3d8_Nv2aFF_Available(void)
{
    return g_nv2aff_vs && g_nv2aff_layout && g_nv2aff_cb;
}

/* Bind the NV2A VS, its layout and constants. The caller prepares either the
 * combiner PS or the generic fallback PS, plus render/sampler state. This
 * shader owns VS b0 and does not consume the generic lighting buffer at b1. */
int d3d8_Nv2aFF_Bind(const Nv2aFFConstants *cb)
{
    ID3D11DeviceContext *ctx = d3d8_GetD3D11Context();
    D3D11_MAPPED_SUBRESOURCE mapped;
    if (!ctx || !g_nv2aff_vs || !g_nv2aff_cb) return 0;
    /* Consecutive draws of one object share their constants: upload only
     * when they differ from what the buffer holds (it is ours alone). */
    if (!g_nv2aff_cb_valid || memcmp(cb, &g_nv2aff_cb_last, sizeof *cb)) {
        g_nv2aff_cb_valid = 0;
        if (FAILED(ID3D11DeviceContext_Map(ctx, (ID3D11Resource *)g_nv2aff_cb, 0, D3D11_MAP_WRITE_DISCARD, 0, &mapped)))
            return 0;
        memcpy(mapped.pData, cb, sizeof *cb);
        ID3D11DeviceContext_Unmap(ctx, (ID3D11Resource *)g_nv2aff_cb, 0);
        memcpy(&g_nv2aff_cb_last, cb, sizeof *cb);
        g_nv2aff_cb_valid = 1;
    }
    /* The constants change per draw; the shader, layout and slot do not,
     * unless something else bound its own since (see d3d8_BindInvalidate). */
    if (g_nv2aff_bound_epoch != g_d3d8_bind_epoch || g_nv2aff_bound_mode != 1) {
        ID3D11DeviceContext_VSSetShader(ctx, g_nv2aff_vs, NULL, 0);
        ID3D11DeviceContext_IASetInputLayout(ctx, g_nv2aff_layout);
        ID3D11DeviceContext_VSSetConstantBuffers(ctx, 0, 1, &g_nv2aff_cb);
        g_nv2aff_bound_epoch = g_d3d8_bind_epoch;
        g_nv2aff_bound_mode = 1;
    }
    return 1;
}
