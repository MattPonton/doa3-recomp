/* DOA2 Ultimate's Burai Zenin (DOA2U stage 0x29) as DOA3 stage 0x50.
 *
 * DOA2.xbe's Burai Zenin code (0x251B70-0x256FBF: Init 0x254750,
 * UpdateAndDraw 0x256DE0, Lifecycle 0x256810, the extra effect slots 1
 * 0x256840 and 5 0x256970) and its five pieces of the shared splash system
 * (0x27DBC0, 0x27DC70, 0x27DD90, 0x27DDD0, 0x27F700) hand ported onto DOA3's
 * stage engine. Every table is DOA2.xbe's, read at boot (bz_boot) from the
 * player's file; nothing of DOA2U's data is in this source. What every
 * imported stage shares (files, Stage Select, the ground, lights, fog,
 * sounds, footsteps, the draw hook) is d2s.c's. Research and status:
 * docs/BURAIZENIN_PORT.md; the method: docs/STAGE_IMPORT_GUIDE.md.
 *
 * The frame, as UpdateAndDraw:
 *   wind, occluder fades, the lightning state (bolts, flash counters, the
 *   cloud-flash timer), the lights and fog blended toward the flash sets,
 *   the scenery (cloud flashes, the ZFUNC ALWAYS pieces, the fade groups,
 *   the sky by yaw, the rotating sky dome, the bolts), the proximity fades,
 *   the side buildings, the lightning-lit objects, the texture animations,
 *   the fighters' splashes, the water's UV scroll and the eave drips, the
 *   vertex waves, the late objects (additive water, drips);
 *   extra effect slot 1 (after the fighters): the wind-animated objects,
 *   the billboard groups, the droplets (before the fighters' hair);
 *   extra effect slot 5: the crowns, the ripples, the rain (lines), the
 *   screen flash, the glow.
 * DrawObjectEx(.., 0x100) and slot 1's 0x700 go before the fighters' hair
 * (d2s_draw_ex), 0x400 after it (d2s_draw_alpha); DrawOpaqueObject and
 * 0x288C00(.., 0x702) are its stage draw (d2s_draw_opaque). Slot 5's objects
 * and the late water go to a render list of this file's own (fx list),
 * run by bz_late after the frame's last list (as Yozakura's effects); the
 * rain is drawn there with DOA3's DrawVerticesUP. Until the core calls
 * bz_late (d2s.c k_g), the same objects go into the frame's last list and
 * the rain and glow are drawn in bz_draw. Offline only. */
#define RECOMP_GENERATED_CODE
#include "recomp_types.h"
#include "gen/recomp_funcs.h"
#include "xbe_layout.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>
#include "../doa2u_stage.h"
#include "../doa2u_xbe.h"
#include "d2s_fx.h"
#include "buraizenin.h"

#define TAG "[BURAIZENIN]"

uint32_t xbox_HeapAllocHigh(uint32_t size, uint32_t alignment);

/* ── guest addresses (DOA3.1, Ghidra names) ─────────────────────────────── */
#define A_STAGE_BANK_INDEX D2S_VA(0xC59865u)   /* StageBankIndex: the slot being drawn */
#define A_SLOT_FILES       D2S_VA(0x5A0D70u)   /* per slot {xpr, dat, ?} buffers */
#define A_WORLD_MATRIX     D2S_VA(0x5964B0u)
#define A_SCENE            D2S_VA(0x598E80u)   /* 1 in a fight (and its replay) */
#define A_RS_STENCIL       D2S_VA(0x1EB164u)   /* D3D__RenderState[STENCILENABLE] */
#define A_RS_LINEWIDTH     D2S_VA(0x1EB198u)   /* SetRenderState_LineWidth's cache (float) */
#define A_RS_EDGEAA        D2S_VA(0x1EB180u)   /* SetRenderState_EdgeAntiAlias's cache */
#define A_BONE_LINES       D2S_VA(0x596AE0u)   /* DOA2U's g_abFighterBoneLines: 15 bones a fighter, 0x20 each: now (+0), last frame (+0x10) */
#define A_COMMON_OBJS      D2S_VA(0x599078u)   /* DOA3's common objects (DOA2U 0xEB31A0): the splash art */
#define A_LIST_END         D2S_VA(0xB58A78u)   /* the frame's last render list's write pointer (its buffer ends here) */
#define A_COS_HALF_FOV     D2S_VA(0x596A4Cu)   /* DOA2U's FLOAT_0087D228 */

/* ── DOA2.xbe (DOA2U's names) ─────────────────────────────────────────── */
#define DOA2U_ID          0x29u
#define X_FADES           0x78D820u   /* g_dwBuraiZeninOccluderFades - 4: 13 x {s16 occ, -, alpha, min, flag} */
#define X_ZALWAYS         0x78D8F0u   /* g_awBuraiZeninZAlwaysObjs: 10 u16 */
#define X_SCENERY         0x78D908u   /* g_wBuraiZeninSceneryFadeList: 0x47 x {u16 obj, u8 faded, s8 fade} */
#define X_SKY_OBJ         0x78DA24u   /* g_wBuraiZeninSkyObj: u16 */
#define X_FLAG_OBJS       0x78DA28u   /* 16 u16: OnLoad's render flags (the ripple frames) */
#define X_PROX_OBJS       0x78DA60u   /* g_awBuraiZeninProxFadeObjs: 4 i32 */
#define X_PROX_POS        0x78DA70u   /* 4 x {x, y, z} */
#define X_OPAQUE          0x78DAA0u   /* g_awBuraiZeninOpaqueObjs: 16 u16 */
#define X_RAIN_FOG        0x78DAC0u   /* 8 dwords */
#define X_RIPPLE_FRAMES   0x78DAE0u   /* g_adwBuraiZeninRippleFrameObjs: 16 i32 */
#define X_BOLT_POS        0x78DB20u   /* g_flBuraiZeninBoltPos: 13 x {x, y, z, sx, sy} */
#define X_BOLT_FRAMES     0x78DC24u   /* 9 i32 (0: none) */
#define X_FLASH_CURVE     0x78DC48u   /* g_flBuraiZeninFlashCurve: 12 floats */
#define X_BB_OBJS         0x78DE98u   /* 4 i32 */
#define X_BB_GROUPS       0x78E368u   /* g_pBuraiZeninBillboardGroups: 6 pointers, counts 0x78E380, fades 0x78E398 */
#define X_FLASH_FOG       0x78E3B0u   /* 8 dwords as a fog row (g_flBuraiZeninFlashFog = its dword 2) */
#define X_FLASH_LIGHTS    0x78E3D0u   /* 4 x 20 dwords (g_flBuraiZeninFlashLights = dword 1) */
#define X_DRIP_SRC        0x78F090u   /* g_apBuraiZeninDripSrc: 8 pointers, counts 0x78F0B0, fades 0x78F0D0 */
#define X_DRIP_FRAMES     0x78F0F0u   /* 16 i32 */
#define X_CLOUD_POS       0x78F388u   /* g_apBuraiZeninCloudFlashPos: 5 pointers to 6 x {x, y, z, sx, sy} */
#define X_WA_LISTS        0x78F720u   /* g_apBuraiZeninWindAnimObjs: 4 pointers (48 / 64 / 48 / 64 i32) */
#define X_WA_POS          0x78F730u   /* 4 x {x, y, z} */
#define X_WA_TEX          0x78F760u   /* 4 i32: stage textures */
#define X_SIDE            0x78F770u   /* 8 x {sx, sy, sz, -, i32 ry, -, x, y, z} */
#define X_SIDE_OBJS       0x78F944u   /* 5 i32 */
#define X_EMISSIVE        0x78F958u   /* 25 x {s16 obj, u8 faded, s8 fade, min, max} */
#define X_TEXANIM         0x78FAE8u   /* g_awBuraiZeninTexAnims: 3 x {s16 a, b, frame, -} */
#define X_SPLASH_BONES    0x7AF880u   /* 6 s8 */
#define X_CROWN_OBJS      0x7AF8D8u   /* 17 s16: common objects */
#define X_CROWN_FRAMES    0x7AF900u   /* 36 x {i32 crown object, float alpha} */
#define X_DROP_TPL        0x7AFA20u   /* the droplets' vertices (2 x 3 x {x, y, z}) */
#define X_UV_LAYOUT       0x7AFF68u   /* 4 x {i32 a, b, c}: the streams' layout in floats */

#define N_FADES    13
#define N_SCENERY  0x47
#define N_RAIN     0xABE
#define N_RIPPLES  0x80
#define N_BOLTS    13
#define N_CLOUD_G  5
#define N_DRIP_G   8
#define N_DRIPS    184
#define N_BB_G     6
#define N_EMISSIVE 25
#define N_CROWNS   16
#define N_DROPS    256
#define N_RINGS    12
#define RING_N     60
#define N_WAVE_V   256

/* ── the tables, read at boot ─────────────────────────────────────────── */
static struct {
    int16_t fade_occ[N_FADES]; float fade_min[N_FADES];
    uint16_t zalways[10], opaque[16], flag_objs[16], sky_obj;
    struct { uint16_t obj; uint8_t faded; int8_t fade; } scen[N_SCENERY];
    int32_t prox_obj[4]; float prox_pos[4][3];
    uint32_t rain_fog[8];
    int32_t ripple_frames[16];
    float bolt_pos[N_BOLTS][5];
    int32_t bolt_frames[9];
    float curve[12];
    int32_t bb_objs[4];
    int bb_n[N_BB_G], bb_fade[N_BB_G];
    struct { float p[3]; int32_t ry; float sx, sy, a; int32_t obj; } bb[N_BB_G][16];
    float flash_fog[8], flash_lights[80];
    int drip_n[N_DRIP_G], drip_fade[N_DRIP_G];
    float drip_src[N_DRIPS][4];
    int32_t drip_frames[16];
    float cloud_pos[N_CLOUD_G][6][5];
    int32_t wa_list[4][64]; float wa_pos[4][3]; int32_t wa_tex[4];
    struct { float s[3]; int32_t ry; float p[3]; } side[8];
    int32_t side_objs[5];
    struct { int16_t obj; uint8_t faded; int8_t fade; float min, max; } em[N_EMISSIVE];
    int16_t texanim[3][4];
    int8_t bones[6];
    int16_t crown_objs[17];
    struct { int32_t i; float a; } crown_fr[36];
    float drop_tpl[2][9];
    int32_t uv_layout[4][3];
} T;
static int s_ready;

static int tables_load(void)
{
    int ok = 1, g, i, k;
    uint32_t p[N_DRIP_G], q[N_CLOUD_G], fades[N_FADES * 4];
    ok &= doa2u_xbe_read(X_FADES, fades, sizeof fades);
    for (i = 0; ok && i < N_FADES; i++) {
        T.fade_occ[i] = (int16_t)(fades[i * 4] & 0xFFFFu);
        T.fade_min[i] = d2s_u2f(fades[i * 4 + 2]);
    }
    ok &= doa2u_xbe_read(X_ZALWAYS, T.zalways, sizeof T.zalways);
    ok &= doa2u_xbe_read(X_SCENERY, T.scen, sizeof T.scen);
    ok &= doa2u_xbe_read(X_SKY_OBJ, &T.sky_obj, 2);
    ok &= doa2u_xbe_read(X_FLAG_OBJS, T.flag_objs, sizeof T.flag_objs);
    ok &= doa2u_xbe_read(X_PROX_OBJS, T.prox_obj, sizeof T.prox_obj);
    ok &= doa2u_xbe_read(X_PROX_POS, T.prox_pos, sizeof T.prox_pos);
    ok &= doa2u_xbe_read(X_OPAQUE, T.opaque, sizeof T.opaque);
    ok &= doa2u_xbe_read(X_RAIN_FOG, T.rain_fog, sizeof T.rain_fog);
    ok &= doa2u_xbe_read(X_RIPPLE_FRAMES, T.ripple_frames, sizeof T.ripple_frames);
    ok &= doa2u_xbe_read(X_BOLT_POS, T.bolt_pos, sizeof T.bolt_pos);
    ok &= doa2u_xbe_read(X_BOLT_FRAMES, T.bolt_frames, sizeof T.bolt_frames);
    ok &= doa2u_xbe_read(X_FLASH_CURVE, T.curve, sizeof T.curve);
    ok &= doa2u_xbe_read(X_BB_OBJS, T.bb_objs, sizeof T.bb_objs);
    ok &= doa2u_xbe_read(X_FLASH_FOG, T.flash_fog, sizeof T.flash_fog);
    ok &= doa2u_xbe_read(X_FLASH_LIGHTS, T.flash_lights, sizeof T.flash_lights);
    ok &= doa2u_xbe_read(X_DRIP_FRAMES, T.drip_frames, sizeof T.drip_frames);
    ok &= doa2u_xbe_read(X_WA_POS, T.wa_pos, sizeof T.wa_pos);
    ok &= doa2u_xbe_read(X_WA_TEX, T.wa_tex, sizeof T.wa_tex);
    for (i = 0; ok && i < 8; i++) {
        float r[9];
        ok &= doa2u_xbe_read(X_SIDE + (uint32_t)i * 0x24u, r, sizeof r);
        memcpy(T.side[i].s, r, 12);
        memcpy(&T.side[i].ry, &r[4], 4);
        memcpy(T.side[i].p, &r[6], 12);
    }
    ok &= doa2u_xbe_read(X_SIDE_OBJS, T.side_objs, sizeof T.side_objs);
    for (i = 0; ok && i < N_EMISSIVE; i++) {
        uint8_t r[12];
        ok &= doa2u_xbe_read(X_EMISSIVE + (uint32_t)i * 12u, r, sizeof r);
        memcpy(&T.em[i].obj, r, 2); T.em[i].faded = r[2]; T.em[i].fade = (int8_t)r[3];
        memcpy(&T.em[i].min, r + 4, 4); memcpy(&T.em[i].max, r + 8, 4);
    }
    ok &= doa2u_xbe_read(X_TEXANIM, T.texanim, sizeof T.texanim);
    ok &= doa2u_xbe_read(X_SPLASH_BONES, T.bones, sizeof T.bones);
    ok &= doa2u_xbe_read(X_CROWN_OBJS, T.crown_objs, sizeof T.crown_objs);
    ok &= doa2u_xbe_read(X_CROWN_FRAMES, T.crown_fr, sizeof T.crown_fr);
    ok &= doa2u_xbe_read(X_DROP_TPL, T.drop_tpl, sizeof T.drop_tpl);
    ok &= doa2u_xbe_read(X_UV_LAYOUT, T.uv_layout, sizeof T.uv_layout);
    /* the billboard groups */
    ok &= doa2u_xbe_read(X_BB_GROUPS, p, N_BB_G * 4);
    ok &= doa2u_xbe_read(X_BB_GROUPS + 0x18u, T.bb_n, sizeof T.bb_n);
    ok &= doa2u_xbe_read(X_BB_GROUPS + 0x30u, T.bb_fade, sizeof T.bb_fade);
    for (g = 0; ok && g < N_BB_G; g++) {
        if (T.bb_n[g] < 0 || T.bb_n[g] > 16) return 0;
        ok &= doa2u_xbe_read(p[g], T.bb[g], (uint32_t)T.bb_n[g] * 32u);
    }
    /* the drip groups */
    ok &= doa2u_xbe_read(X_DRIP_SRC, p, sizeof p);
    ok &= doa2u_xbe_read(X_DRIP_SRC + 0x20u, T.drip_n, sizeof T.drip_n);
    ok &= doa2u_xbe_read(X_DRIP_SRC + 0x40u, T.drip_fade, sizeof T.drip_fade);
    for (g = 0, k = 0; ok && g < N_DRIP_G; g++) {
        if (T.drip_n[g] < 0 || k + T.drip_n[g] > N_DRIPS) return 0;
        ok &= doa2u_xbe_read(p[g], T.drip_src[k], (uint32_t)T.drip_n[g] * 16u);
        k += T.drip_n[g];
    }
    /* the cloud flashes' places */
    ok &= doa2u_xbe_read(X_CLOUD_POS, q, sizeof q);
    for (g = 0; ok && g < N_CLOUD_G; g++) ok &= doa2u_xbe_read(q[g], T.cloud_pos[g], sizeof T.cloud_pos[g]);
    /* the wind-animated objects' frame lists */
    ok &= doa2u_xbe_read(X_WA_LISTS, p, 16);
    for (g = 0; ok && g < 4; g++) ok &= doa2u_xbe_read(p[g], T.wa_list[g], (g & 1) ? 64u * 4u : 48u * 4u);
    return ok;
}

/* ── state (DOA2U's work variables, by address) ──────────────────────── */
static D2SMat s_stage;          /* 0xE47A90: world, then (0, 1, 0) */
static D2SMat s_camrot;         /* 0xE478C0: I * RotY(yaw) * RotX(-pitch) */
static float s_fade_a[N_FADES]; /* g_dwBuraiZeninOccluderFades */
static float s_prox[4];         /* 0xE45DF0: the proximity fades (and the wind-animated objects') */
static float s_side_a[8];       /* 0xE47858 */
static int16_t s_c98, s_c9a, s_c9c, s_c9e, s_bolt_timer;   /* 0xE47898.. 0xE478A0 */
static int16_t s_mode;          /* 0xE478A2 */
static float s_w_base = 1.0f, s_w_flash, s_rain_boost = 1.0f, s_sky_a = 1.0f, s_screen_flash;   /* 0xE478A4.. */
static int32_t s_sky_ang;       /* 0xE48BE8 */
static int16_t s_ad0, s_ad4, s_ad6;   /* 0xE47AD0 / AD4 / AD6: the cloud timer */
static float s_wind_cur[3], s_wind_prev[3];   /* the wind table's entry 0 and entries 1..319 */
static int s_first_frame = 1;
static int s_cut;
typedef struct { float p[3], sx, sy, a; int16_t ry, life, delay, delay2, dir; uint8_t near_, frame; } Bolt;
typedef struct { float p[3], sx, sy, a; int16_t ry, life; } BoltGlow;
static Bolt s_bolt[N_BOLTS];
static BoltGlow s_glow[N_BOLTS];
typedef struct { float p[3], sx, sy, a, peak; int16_t maxlife, life; } Cloud;
static Cloud s_cloud[N_CLOUD_G][4];
static int16_t s_cloud_cool[N_CLOUD_G];
typedef struct { float p[3], tail[3], prev[3], v[3], streak, wind; int idx; } Drop;   /* 0x3C bytes in DOA2U */
static Drop s_rain[N_RAIN];
typedef struct { float p[4]; int16_t delay; uint8_t frame, live; } Ripple;
static Ripple s_rip[N_RIPPLES];
typedef struct { float p[4], a; int16_t delay; uint16_t frame; } Drip;
static Drip s_drip[N_DRIPS];
static struct { uint16_t state, frame; } s_wa[4], s_wa_hist[2][15];
static int s_wa_at;
static struct { int16_t obj[2], frame, toggle; } s_ta[3];
static float s_ring[N_RINGS][RING_N];
static int s_ring_tail[N_RINGS], s_ring_head[N_RINGS];
typedef struct { float p[3], pad[3], k7, k8, k9; int16_t age, used; int idx; } Crown;
static Crown s_crown[N_CROWNS];
static int s_crown_list[N_CROWNS], s_crown_last = -1;
typedef struct { float p[4], v[3], a; int16_t idx; int8_t state; uint8_t obj; } Droplet;
static Droplet s_drop[N_DROPS];
static int s_drop_list[N_DROPS], s_drop_last = -1;
#define DROP_CAP 0x80   /* 0xE613EC for Burai Zenin (0x27FE10) */
static float s_wave_base[N_WAVE_V][3];
static int s_wave_n;
static uint32_t s_load_obj60, s_load_r60;   /* the load's signature (OnLoad scaled object 0x60's radius) */
static uint32_t s_last_xpr;
static unsigned s_seen = ~0u;   /* the frame the per-frame updates last ran in */

static float rndf(void) { return (float)(int)d2s_fx_rand() * 3.0517578e-05f; }
static int rnd(void) { return (int)d2s_fx_rand(); }

/* ── drawing helpers ──────────────────────────────────────────────────── */
static float fade_of(int k)
{
    if (k == -1) return 1.0f;
    if (k == 14) return s_fade_a[3] * s_fade_a[10] * s_fade_a[9];
    if (k == 15) return s_fade_a[4] * s_fade_a[12] * s_fade_a[11];
    return k >= 0 && k < N_FADES ? s_fade_a[k] : 1.0f;
}
static void at_stage(void) { d2s_w = s_stage; }
static void at_world(void) { d2s_w = d2s_world; }
/* the camera-facing matrix with the translation set (DOA2U's SetLastRow / m41..m44) */
static void at_camrot(const float *p, float w)
{
    d2s_w = s_camrot;
    d2s_w.m[12] = p[0]; d2s_w.m[13] = p[1]; d2s_w.m[14] = p[2]; d2s_w.m[15] = w;
}
static void put(uint32_t id, float a) { if (a >= 1.0f) d2s_draw_opaque(id); else d2s_draw_alpha(id, a); }

/* The fx list: DrawStageObject's write pointer pointed at a list of our
 * own while the slots' objects are queued (as yozakura.c's fx_begin), run
 * by bz_late after the frame's last list. Until bz_late is called (the
 * core's k_g row), the objects go to the frame's last list, as far as it
 * has room. */
#define FX_LIST_SIZE 0x100000u
#define FX_OBJ_ROOM  0x400u   /* an object header (0x290) and its commands */
static uint32_t s_fx_list, s_fx_end, s_fx_split, s_fx_saved;
static int s_fx_on;
static void fx_begin(void)
{
    s_fx_on = 0;
    if (!s_fx_list) return;
    s_fx_saved = MEM32(A_LIST_END);
    MEM32(A_LIST_END) = s_fx_end;
    s_fx_on = 1;
}
static void fx_end(void)
{
    if (!s_fx_on) return;
    s_fx_end = MEM32(A_LIST_END);
    MEM32(A_LIST_END) = s_fx_saved;
    s_fx_on = 0;
}
static int fx_room(void)
{
    uint32_t end = s_fx_on ? s_fx_list + FX_LIST_SIZE : A_LIST_END;
    return MEM32(A_LIST_END) + FX_OBJ_ROOM <= end;
}
/* DrawObjectEx 0x100, and slot 1's 0x700: before the fighters' hair (d2s_draw_ex) */
static void first(uint32_t id, float a) { d2s_draw_ex(id, 0x100, a); }
static void fx_put(uint32_t id, float a) { if (fx_room()) put(id, a); }
static void fx_put_obj(uint32_t obj, float a) { if (obj && a > 0.0f && fx_room()) { d2s_w_apply(); d2s_draw_object(obj, a); } }
static void fx_flush(uint32_t from, uint32_t to)
{
    if (!from || to <= from) return;
    PUSH32(esp, to);
    eax = from;
    PUSH32(esp, 0); sub_00180730_gen();
    esp += 4;
}

static uint32_t s_stencil_saved;
static void stencil_off(void) { s_stencil_saved = MEM32(A_RS_STENCIL); d2s_set_stencil_enable(0); }
static void stencil_back(void) { d2s_set_stencil_enable(s_stencil_saved); }

/* ── lights and fog (BuraiZenin_BlendLightningLightsFog 0x252670) ────────
 * The 4 lights' dwords 2-4 and 6-8 (20-dword rows: 1-3, 4-6) go base *
 * 0xE478A4 + flash * 0xE478A8; light 0 in mode 0 only base * weight;
 * light 3's dwords 9-10 (rows 7-8) take the flash set's; the fog's colour,
 * start and end likewise. Only while the flash counter runs. */
static const uint8_t k_light_dw[20] = { 0, 2, 3, 4, 6, 7, 8, 9, 10, 11, 12, 13, 14, 15, 16, 17, 18, 19, 20, 21 };
static int blending(void) { return s_c98 >= 1; }
static void blend_rows(uint32_t *out, const uint32_t *base)
{
    int i, k;
    memcpy(out, base, 80 * 4);
    for (i = 0; i < 4; i++) {
        for (k = 1; k <= 6; k++) {
            float b = d2s_u2f(base[i * 20 + k]) * s_w_base;
            if (!(i == 0 && s_mode == 0 && k <= 3)) b += T.flash_lights[i * 20 + k] * s_w_flash;
            out[i * 20 + k] = d2s_f2u(b);
        }
        if (i == 3) { out[i * 20 + 7] = d2s_f2u(T.flash_lights[i * 20 + 7]); out[i * 20 + 8] = d2s_f2u(T.flash_lights[i * 20 + 8]); }
    }
}
static void lights_frame(void)
{
    const D2SStageTables *t = d2s_tables(D2S_BURAIZENIN);
    uint32_t l[80], f[8];
    int k;
    if (!t || !blending()) return;
    blend_rows(l, t->lights);
    d2s_apply_lights(l, 0);
    memcpy(f, t->fog, sizeof f);
    for (k = 2; k <= 6; k++) f[k] = d2s_f2u(T.flash_fog[k] * s_w_flash + d2s_u2f(t->fog[k]) * s_w_base);
    d2s_apply_fog(f);
}
static void lights_back(void)
{
    const D2SStageTables *t = d2s_tables(D2S_BURAIZENIN);
    if (!t || !blending()) return;
    d2s_apply_lights(t->lights, 0);
    d2s_apply_fog(t->fog);
}
/* The fighters' lights (FighterLightDescs 0xDF4770, blended by the same
 * function, from slot 1): DOA2U's rows for the stage, blended, as 4 descs
 * of 22 dwords. */
const uint32_t *bz_fighter_lights(int win)
{
    static uint32_t d[88];
    const D2SStageTables *t = d2s_tables(D2S_BURAIZENIN);
    uint32_t r[80];
    int i, k;
    if (!t || !s_ready) return NULL;
    if (blending()) blend_rows(r, win ? t->fighter_lights_win : t->fighter_lights);
    else memcpy(r, win ? t->fighter_lights_win : t->fighter_lights, sizeof r);
    memset(d, 0, sizeof d);
    for (i = 0; i < 4; i++)
        for (k = 0; k < 20; k++) d[i * 22 + k_light_dw[k]] = r[i * 20 + k];
    return d;
}

/* ── wind (BuraiZenin_UpdateWind 0x252CC0) ───────────────────────────── */
/* Every entry of the stage's wind table but the first takes the first's
 * last value; the first is GetWindAt(0, origin) by (10, 5, 5). The rain
 * (entries 80-300) and the wave (80) read the last frame's; the
 * wind-animated objects the first. */
static void wind_update(int live)
{
    static const float o[3] = { 0.0f, 0.0f, 0.0f };
    if (live) d2s_fx_wind_step(0, 0);
    memcpy(s_wind_prev, s_wind_cur, sizeof s_wind_prev);
    d2s_fx_wind_at(s_wind_cur, 0, o);
    s_wind_cur[0] *= 10.0f; s_wind_cur[1] *= 5.0f; s_wind_cur[2] *= 5.0f;
}

/* ── occluder fades (BuraiZenin_FadeOccluders 0x2563E0) ───────────────── */
/* Each of the 13 fades' occluder (the dat's section 1) clear of the shown
 * fighters and the near plane brings it in, else out, 0.1 a frame (1 on a
 * camera cut), never under its minimum. DOA2U leaves out a fighter on the
 * outside floor (over 14) behind a wall; here the outside floor is enough
 * (as kokuan.c). DOA2U's camera state 6 (all in) has no DOA3 camera. */
static void fades_update(void)
{
    uint32_t sec = d2s_fx_dat_section(1), n;
    float rate = s_cut || s_first_frame ? 1.0f : 0.1f, fp[2][3];
    int use[2], f, i;
    if (!sec) return;
    n = MEM32(sec + 0x10);
    for (f = 0; f < 2; f++) {
        d2s_bone_pos(f, 0, fp[f]);   /* the hips (DOA2U's bone 0), as 0x2563E0 */
        use[f] = d2s_fighter_shown(f) && doa2u_stage_floor_type(D2S_BURAIZENIN, 0, fp[f][0], fp[f][2]) <= 14;
    }
    for (i = 0; i < N_FADES; i++) {
        int clear;
        float a;
        if (T.fade_occ[i] < 0 || (uint32_t)T.fade_occ[i] >= n) { s_fade_a[i] = 1.0f; continue; }
        clear = d2s_occluder_clear(sec + MEM32(sec + 0x14u + (uint32_t)T.fade_occ[i] * 4u), &s_stage, fp, use);
        a = s_fade_a[i] + (clear ? rate : -rate);
        s_fade_a[i] = a > 1.0f ? 1.0f : a < T.fade_min[i] ? T.fade_min[i] : a;
    }
}

/* ── lightning ────────────────────────────────────────────────────────── */
/* BuraiZenin_StartRandomBolt 0x2521D0 (slot = Random() % 13) */
static void bolt_start(int s)
{
    Bolt *b = &s_bolt[s];
    BoltGlow *g = &s_glow[s];
    memcpy(b->p, T.bolt_pos[s], 12); b->sx = T.bolt_pos[s][3]; b->sy = T.bolt_pos[s][4];
    memcpy(g->p, T.bolt_pos[s], 12); g->sx = b->sx; g->sy = b->sy;
    b->a = 1.0f;
    b->near_ = (rnd() & 1) ? 0 : 1;
    b->ry = (rnd() & 1) ? 0 : (int16_t)0x8000;
    b->delay = 1;
    b->delay2 = (int16_t)(rnd() % 60 + 30);
    b->dir = (int16_t)(rnd() & 3);
    g->a = 1.0f; g->ry = b->ry; g->life = 75;
    b->life = 45;
    b->frame = 0;
    s_mode = 0;
    s_c98 = s_c9a = s_c9c = s_c9e = 90;
}
/* BuraiZenin_TickLightning 0x253EB0 (fights and the flyby; the cutscenes'
 * scripted bolts are left out) */
static void lightning_tick(void)
{
    if (s_c9c == 0 && s_bolt_timer == 0) {
        bolt_start(rnd() % N_BOLTS);
        s_bolt_timer = (int16_t)(rnd() % 400 + 200);
    }
    if (s_bolt_timer != 0) s_bolt_timer--;
}
static float curve_at(int c) { int i = 90 - c; if (i < 0) i = 0; if (i > 11) i = 11; return T.curve[i]; }
/* BuraiZenin_UpdateLightningState 0x255D40 (with UpdateScreenFlash 0x254210) */
static void lightning_update(void)
{
    int flyby = MEM8(A_SCENE) != 1;
    s_sky_ang += 0x10;
    if (flyby) s_sky_a = 1.0f;
    else if (s_screen_flash == 0.0f) { s_sky_a += 0.015f; if (s_sky_a > 1.0f) s_sky_a = 1.0f; }
    else s_sky_a = 0.0f;
    lightning_tick();
    if (s_c98 == 0) { s_w_base = 1.0f; s_w_flash = 0.0f; }
    else {
        if (s_mode == 0) s_w_flash = s_c98 < 0x51 ? (float)s_c98 * 0.011111111f : curve_at(s_c98);
        else if (s_mode == 1) s_w_flash = s_c9a - 5 < s_c98 ? 0.8f : ((float)s_c98 / (float)s_c9a) * 0.8f;
        else s_w_flash = s_c9a - 3 < s_c98 ? 0.0f : ((float)s_c98 / (float)s_c9a) * 0.5f;
        s_w_base = 1.0f - s_w_flash;
    }
    /* the cloud timer: another flash some frames later, in mode 1 or 2 */
    if (s_ad0 != 0 && --s_ad0 == 0) {
        s_ad4 = (int16_t)(rnd() % 200 + 5);
        if (s_ad4 < 0x79) { s_ad6 = (int16_t)((rnd() & 1) + 2); s_ad0 = (int16_t)(rnd() % 90 + 10 + s_ad4); }
        else { s_ad6 = (int16_t)(rnd() & 1); s_ad0 = (int16_t)(rnd() % 30 + s_ad4); }
    }
    {
        int set = 0;
        if (s_ad4 != 0 && --s_ad4 == 0) {
            set = 1;
            switch (s_ad6) {
            case 0: s_mode = 1; s_c98 = s_c9a = 0xB4; break;
            case 1: s_mode = 2; s_c98 = s_c9a = 0x5A; break;
            case 2: s_mode = 2; s_c98 = s_c9a = 0x78; break;
            case 3: s_mode = 1; s_c98 = s_c9a = 0x96; break;
            default: set = 0; break;
            }
        }
        if (!set && s_c98 < 1) s_rain_boost = 1.0f;
        else {
            float k = s_mode == 0 || s_mode == 1 ? 1.0f : s_mode == 2 ? 0.5f : 0.0f;
            s_rain_boost = s_c9a ? ((float)s_c98 / (float)s_c9a) * k * 1.5f + 1.0f : 1.0f;
        }
    }
    /* UpdateScreenFlash */
    s_screen_flash = 0.0f;
    if (s_c9c > 0x1E) {
        float k = s_c9c > 0x50 ? curve_at(s_c98) : 1.0f;
        if (k != 0.0f && s_c9e != 0x1E) s_screen_flash = ((float)(s_c9c - 0x1E) / (float)(s_c9e - 0x1E)) * k;
    }
    if (s_c98 != 0) s_c98--;
    if (s_c9c != 0) s_c9c--;
}
/* BuraiZenin_UpdateBoltsAndThunder 0x252340: the thunder (stage SE records
 * 0xEF-0xF2 near by direction, 0xF6-0xF3 far; a second, random far one) */
static void bolts_update(void)
{
    static const uint32_t far_[4] = { 0xF6, 0xF5, 0xF4, 0xF3 };
    int i;
    for (i = 0; i < N_BOLTS; i++) {
        Bolt *b = &s_bolt[i];
        BoltGlow *g = &s_glow[i];
        if (b->delay > 0 && --b->delay == 0 && b->dir >= 0 && b->dir < 4)
            d2s_se_trigger(b->near_ ? 0xEFu + (uint32_t)b->dir : far_[b->dir], NULL);
        if (b->delay2 > 0 && --b->delay2 == 0) d2s_se_trigger(0xF3u + (uint32_t)(rnd() & 3), NULL);
        if (b->life > 0) b->life--;
        b->a = b->life < 0x26 ? (float)b->life * 0.027027028f : 1.0f;
        if (++b->frame > 7) b->frame = 7;
        if (g->life > 0) g->life--;
        g->a = g->life < 0x44 ? (float)g->life * 0.014925373f : 1.0f;
    }
}
/* BuraiZenin_DrawBolts 0x2524E0: additive; slot 2 not camera-facing */
static void bolts_draw(void)
{
    int i;
    d2s_set_blend(0x302, 1);
    for (i = 0; i < N_BOLTS; i++) {
        const Bolt *b = &s_bolt[i];
        const BoltGlow *g = &s_glow[i];
        int32_t fo = T.bolt_frames[b->frame < 9 ? b->frame : 8];
        if (b->life != 0) {
            at_stage(); d2s_w_translate(b->p[0], b->p[1], b->p[2]);
            if (i == 2) d2s_w_rot_y((uint32_t)((int32_t)b->ry + 0x8000));
            else { d2s_w_rot_y(d2s_yaw); d2s_w_rot_x((uint32_t)-(int32_t)d2s_pitch); d2s_w_rot_y((uint32_t)(int32_t)b->ry); }
            d2s_w_scale3(b->sx, b->sy, 1.0f);
            if (fo != 0) first((uint32_t)fo, b->a);
        }
        if (g->life != 0) {
            at_stage(); d2s_w_translate(g->p[0], g->p[1], g->p[2]);
            if (i == 2) d2s_w_rot_y((uint32_t)((int32_t)g->ry + 0x8000));
            else { d2s_w_rot_y(d2s_yaw); d2s_w_rot_x((uint32_t)-(int32_t)d2s_pitch); d2s_w_rot_y((uint32_t)(int32_t)g->ry); }
            d2s_w_scale3(g->sx, g->sy, 1.0f);
            d2s_w_translate(0.0f, 0.0f, g->ry == 0 ? 10.0f : -10.0f);
            if (fo != 0) first(0x5F, g->a);
        }
    }
    d2s_set_blend(0x302, 0x303);
    at_stage();
}

/* ── cloud flashes (0x253070, 0x253120, 0x253230, 0x255940, 0x2531C0) ── */
static void cloud_spawn(Cloud *c, const float *src, float ds)
{
    memcpy(c->p, src, 12);
    c->sx = src[3] * 1.1f + ds;
    c->sy = src[4] * 1.1f + ds;
    c->peak = rndf() * 0.5f + 0.3f;
    c->a = 1.0f;
    c->life = c->maxlife = (int16_t)(rnd() % 30 + 15);
}
static void clouds_tick(void)
{
    int g = rnd() % N_CLOUD_G;
    if (s_cloud_cool[g] == 0) {
        s_cloud_cool[g] = (int16_t)(rnd() % 90 + 240);
        if (s_cloud[g][0].life == 0) cloud_spawn(&s_cloud[g][0], T.cloud_pos[g][rnd() % 6], 0.0f);
    }
}
static float off_band(float r, float k, float b) { float v = (r - 0.5f) * k; return v <= 0.0f ? v - b : v + b; }
static void clouds_update(void)
{
    int g, i;
    for (g = 0; g < N_CLOUD_G; g++) if (s_cloud_cool[g] != 0) s_cloud_cool[g]--;
    for (g = 0; g < N_CLOUD_G; g++)
        for (i = 0; i < 4; i++) {
            Cloud *c = &s_cloud[g][i];
            if (c->life != 0 && --c->life == 0xF && i < 3) {
                float dx = off_band(rndf(), 100.0f, 50.0f), dy = off_band(rndf(), 50.0f, 25.0f), dz = off_band(rndf(), 100.0f, 50.0f);
                float s = (rndf() - 0.2f) * c->sx * 0.4f;
                Cloud *n = &s_cloud[g][i + 1];
                (void)rnd();
                n->p[0] = c->p[0] + dx; n->p[1] = c->p[1] + dy; n->p[2] = c->p[2] + dz;
                n->sx = c->sx * 1.1f + s; n->sy = c->sy * 1.1f + s;
                n->peak = rndf() * 0.5f + 0.3f;
                n->a = 1.0f;
                n->life = n->maxlife = (int16_t)(rnd() % 30 + 15);
            }
            c->a = c->maxlife ? ((float)c->life / (float)c->maxlife) * c->peak : 0.0f;
        }
}
static void clouds_draw(void)
{
    int g, i;
    d2s_set_blend(0x302, 1);
    for (g = 0; g < N_CLOUD_G; g++)
        for (i = 0; i < 4; i++) {
            const Cloud *c = &s_cloud[g][i];
            if (c->life == 0) continue;
            at_camrot(c->p, 1.0f);
            d2s_w_scale3(c->sx, c->sy, 1.0f);
            first(0x5F, c->a);
        }
    at_stage();
    d2s_set_blend(0x302, 0x303);
}

/* ── the scenery (BuraiZenin_DrawScenery 0x256A70) ───────────────────── */
static void scenery_draw(int live)
{
    int i, flyby = MEM8(A_SCENE) != 1;
    if (live) { clouds_tick(); clouds_update(); }
    clouds_draw();
    at_stage();
    stencil_off();
    d2s_set_rs(0x40354, 0x207);   /* ZFUNC ALWAYS */
    for (i = 0; i < 10; i++) d2s_draw_opaque(T.zalways[i]);
    stencil_back();
    d2s_set_rs(0x40354, 0x203);
    for (i = 0; i < N_SCENERY; i++) {
        float a = T.scen[i].faded == 1 ? fade_of(T.scen[i].fade) : 1.0f;
        put(T.scen[i].obj, a);
    }
    stencil_off();
    for (i = 0; i < 16; i++) d2s_draw_opaque(T.opaque[i]);
    /* the horizon by the camera's yaw (all four in the flyby) */
    {
        uint32_t y = d2s_yaw & 0xFFFFu;
        if (flyby) { d2s_draw_opaque(0x160); d2s_draw_opaque(0x161); d2s_draw_opaque(0x162); d2s_draw_opaque(0x163); }
        else if (y < 0x5555) { d2s_draw_opaque(0x162); d2s_draw_opaque(0x163); }
        else if (y < 0xAAAA) { d2s_draw_opaque(0x161); d2s_draw_opaque(0x162); }
        else { d2s_draw_opaque(0x160); d2s_draw_opaque(0x161); }
    }
    /* the rotating sky dome */
    at_stage(); d2s_w_rot_y((uint32_t)(int32_t)(int16_t)s_sky_ang);
    if (s_sky_a != 0.0f) first(T.sky_obj, s_sky_a);
    at_stage();
    if (live) bolts_update();
    bolts_draw();
    stencil_back();
}

/* ── proximity fades (BuraiZenin_FadeNearFighterObjects 0x2549B0) ────── */
/* The 4 objects near the side buildings fade out when the eye is within 1
 * of one (xz), and while it is near the fighters' line of sight past them
 * (the cutscene 0x10 case is left out). */
static void prox_update(void)
{
    float rate = s_cut || s_first_frame ? 1.0f : 0.1f, dz[2], dx[2], dist[2], dmax;
    float ex = d2s_eye[0], ez = d2s_eye[2];
    int f, i;
    for (f = 0; f < 2; f++) {
        float x = MEMF(D2S_PLAYERS + (uint32_t)f * 0x68u + 4u), z = MEMF(D2S_PLAYERS + (uint32_t)f * 0x68u + 0xCu);
        dist[f] = sqrtf((x - ex) * (x - ex) + (z - ez) * (z - ez));
        dx[f] = x - ex; dz[f] = z - ez;
    }
    dmax = dist[1] <= dist[0] ? dist[0] : dist[1];
    for (i = 0; i < 4; i++) {
        float ox = T.prox_pos[i][0] - ex, oz = T.prox_pos[i][2] - ez, d2 = ox * ox + oz * oz, l = 1.0f;
        int out = 0;
        if (d2 <= 2.0f) {
            if (d2 > 1.0f) { l = d2 - 1.0f; if (!(l > 0.0f)) out = 1; }
            else out = 1;
        }
        if (!out && d2 < (dmax + 0.25f) * (dmax + 0.25f)) {
            float d = sqrtf(d2);
            for (f = 0; f < 2; f++) {
                float m2, t, k;
                if (!d2s_fighter_shown(f)) continue;
                m2 = dx[f] * dx[f] + dz[f] * dz[f];
                if (m2 == 0.0f) t = -1e-06f;
                else {
                    float u = (ox * dx[f] + oz * dz[f]) / m2, px = u * dz[f] + ez - T.prox_pos[i][2], qx = u * dx[f] + ex - T.prox_pos[i][0];
                    t = sqrtf(px * px + qx * qx);
                }
                t *= 0.6666667f;
                t = t > 1.0f ? 1.0f : t < 0.0f ? 0.0f : t;
                k = (dist[f] - d) * 4.0f + 0.5f;
                k = k > 1.0f ? 1.0f : k < 0.0f ? 0.0f : k;
                t = 1.0f - (1.0f - t) * k;
                if (t < l) l = t;
            }
        }
        if (out || l != 1.0f) { s_prox[i] -= rate; if (s_prox[i] < 0.0f) s_prox[i] = 0.0f; }
        else { s_prox[i] += rate; if (s_prox[i] > 1.0f) s_prox[i] = 1.0f; }
    }
}
static void prox_draw(void)
{
    int i;
    at_stage();
    for (i = 0; i < 4; i++) put((uint32_t)T.prox_obj[i], s_prox[i]);
}

/* ── side buildings (BuraiZenin_DrawSideBuildings 0x2539F0) ──────────── */
static void side_update(void)
{
    float rate = s_cut || s_first_frame ? 1.0f : 0.1f, ex = d2s_eye[0];
    int i;
    for (i = 0; i < 8; i++) {
        int in = T.side[i].p[0] >= 0.0f ? ex <= 12.5f : ex >= -12.5f;
        s_side_a[i] += in ? rate : -rate;
        s_side_a[i] = s_side_a[i] > 1.0f ? 1.0f : s_side_a[i] < 0.0f ? 0.0f : s_side_a[i];
    }
}
static void side_draw(void)
{
    int i, k;
    for (i = 0; i < 8; i++) {
        at_stage();
        d2s_w_translate(T.side[i].p[0], T.side[i].p[1], T.side[i].p[2]);
        d2s_w_rot_y((uint32_t)T.side[i].ry);
        d2s_w_scale3(T.side[i].s[0], T.side[i].s[1], T.side[i].s[2]);
        put(0x1A4, s_side_a[i]);
        for (k = 0; k < 5; k++) put((uint32_t)T.side_objs[k], s_side_a[i]);
    }
    at_stage();
}

/* ── lightning-lit objects (BuraiZenin_DrawEmissiveObjects 0x255BA0) ── */
static void emissive_draw(void)
{
    float lvl = s_w_flash * 1.5f + 0.15f;
    int i;
    if (lvl > 1.0f) lvl = 1.0f;
    d2s_set_blend(0x302, 0x303);
    at_stage();
    for (i = 0; i < N_EMISSIVE; i++) {
        float a = lvl;
        if (a > T.em[i].max) a = T.em[i].max;
        if (a < T.em[i].min) a = T.em[i].min;
        if (T.em[i].faded == 1 && T.em[i].fade != -1 && fade_of(T.em[i].fade) != 1.0f) a *= fade_of(T.em[i].fade);
        if (T.em[i].faded == 1 && T.em[i].fade != -1 && fade_of(T.em[i].fade) != 1.0f) d2s_draw_alpha((uint32_t)(uint16_t)T.em[i].obj, a);   /* 0x400 */
        else first((uint32_t)(uint16_t)T.em[i].obj, a);
    }
}

/* ── texture animations (0x2542D0, 0x256370, 0x254330, 0x254390) ────── */
static void texanim_init(void)
{
    int i;
    for (i = 0; i < 3; i++) { s_ta[i].obj[0] = T.texanim[i][0]; s_ta[i].obj[1] = T.texanim[i][1]; s_ta[i].frame = T.texanim[i][2]; s_ta[i].toggle = 0; }
}
static void texanim_frame(int live)
{
    int i;
    if (live)
        for (i = 0; i < 3; i++) {
            if (++s_ta[i].frame > 0x17) s_ta[i].frame = 0;
            s_ta[i].toggle ^= 1;
            d2s_fx_set_texture(d2s_obj_at((uint32_t)s_ta[i].obj[s_ta[i].toggle & 1]), 1u, d2s_tex_at((uint32_t)s_ta[i].frame));
        }
    stencil_off();
    d2s_set_blend(0x302, 0x303);
    at_stage();
    for (i = 0; i < 3; i++) first((uint32_t)s_ta[i].obj[s_ta[i].toggle & 1], 0.65f);
    stencil_back();
}

/* ── the objects' vertices (OnLoad 0x2566C0, the waves 0x255060 / 0x2550C0,
 * the alpha mask 0x2553C0) ──────────────────────────────────────────────
 * DOA2U stream k is DOA3 stream {0, 2}[k] (d2s_fx_stream_vb); its layout
 * is DOA2.xbe's 0x7AFF68 (positions first, the colour after them in stream
 * 1). DOA2U's own loops assume stream 1's 0x18-byte layout. */
static int stream_data(uint32_t obj, unsigned k, uint32_t *data, uint32_t *stride)
{
    uint32_t vb = 0, nv = d2s_fx_stream_vb(obj, k, &vb);
    if (!nv || !vb || nv > 0x10000u) return 0;
    *data = MEM32(vb + 4u) & 0x03FFFFFFu;
    *stride = (uint32_t)(T.uv_layout[k][0] + T.uv_layout[k][1] + T.uv_layout[k][2]) * 4u;
    if (!*data || !*stride || *stride > 0x100u) return 0;
    return (int)nv;
}
/* FUN_002863E0: the object's and its materials' sphere radii (DOA3: +0x5C,
 * the material's +0x1C) by f */
static void radius_scale(uint32_t obj, float f)
{
    uint32_t m;
    if (!obj) return;
    MEMF(obj + 0x5Cu) = MEMF(obj + 0x5Cu) * f;
    for (m = obj + 0x60u; MEM32(m) != 0 && MEM32(m + 4u); m += MEM32(m + 4u) * 4u) MEMF(m + 0x1Cu) = MEMF(m + 0x1Cu) * f;
}
/* BuraiZenin_SetAlphaMask: the lit stream's colours' alpha to 0x80 at most */
static void alpha_mask(uint32_t obj)
{
    uint32_t data, stride, i;
    int n = obj ? stream_data(obj, 1, &data, &stride) : 0;
    for (i = 0; i < (uint32_t)n; i++) MEM32(data + i * stride + 0xCu) &= 0x80FFFFFFu;
}
/* BuraiZenin_CopyWaveBaseVerts: object 0x18's positions, the base of all four */
static void wave_base(uint32_t obj)
{
    unsigned k;
    s_wave_n = 0;
    for (k = 0; k < 2 && obj; k++) {
        uint32_t data, stride, i;
        int n = stream_data(obj, k, &data, &stride);
        for (i = 0; i < (uint32_t)n && s_wave_n < N_WAVE_V; i++, s_wave_n++)
            memcpy(s_wave_base[s_wave_n], (const void *)XBOX_PTR(data + i * stride), 12);
    }
}
/* BuraiZenin_WaveObjectVerts(obj, amp, du, dv): the vertices under -0.8
 * swing in x with the last frame's wind; z back to the base; the uvs move */
static void wave_object(uint32_t obj, float amp, float dv)
{
    unsigned k;
    int b = 0;
    if (!obj) return;
    for (k = 0; k < 2; k++) {
        uint32_t data, stride, i;
        int n = stream_data(obj, k, &data, &stride);
        for (i = 0; i < (uint32_t)n && b < s_wave_n; i++, b++) {
            uint32_t v = data + i * stride;
            float y = MEMF(v + 4u), f = y <= -0.8f ? ((0.0f - y) - 0.8f) * amp * 0.8f : 0.0f;
            MEMF(v) = s_wind_prev[0] * f + s_wave_base[b][0];
            MEMF(v + 8u) = s_wave_base[b][2];
        }
    }
    d2s_fx_uv_scroll(obj, 0.0f, dv);
}
static void waves_update(void)
{
    wave_object(d2s_obj_at(0x18), 1.0f, -0.035f);
    wave_object(d2s_obj_at(0x19), 1.0f, -0.025f);
    wave_object(d2s_obj_at(0x1A), -1.0f, -0.035f);
    wave_object(d2s_obj_at(0x1B), -1.0f, -0.025f);
}
/* OnLoad (Lifecycle 0x256810 on a load): render flags (depth writes off,
 * blended) on the sky, the ripple frames, 0x5E, 0x5F, 0x4D and the wave
 * objects; draw radii (0x60 by 500, 0x4D by 20); the alpha mask on 0x3E /
 * 0x3F; the waves' base. Also 0x27FD80 / 0x27FE10's render flags on the
 * splash art (DOA3's 0xE61E0 sets the same words for its own stages). The
 * post-fx shaders are the host's glow. Once a load: the signature is
 * object 0x60's radius as this left it. */
static void on_load(void)
{
    uint32_t o60 = d2s_obj_at(0x60);
    int i;
    d2s_fx_render_flags(d2s_obj_at(T.sky_obj), 1, 0);
    for (i = 0; i < 16; i++) d2s_fx_render_flags(d2s_obj_at(T.flag_objs[i]), 1, 0);
    d2s_fx_render_flags(d2s_obj_at(0x5E), 1, 0);
    d2s_fx_render_flags(d2s_obj_at(0x5F), 1, 0);
    d2s_fx_render_flags(d2s_obj_at(0x4D), 1, 0);
    radius_scale(o60, 500.0f);
    radius_scale(d2s_obj_at(0x4D), 20.0f);
    alpha_mask(d2s_obj_at(0x3E));
    alpha_mask(d2s_obj_at(0x3F));
    for (i = 0x18; i <= 0x1B; i++) d2s_fx_render_flags(d2s_obj_at((uint32_t)i), 1, 0);
    wave_base(d2s_obj_at(0x18));
    /* the splash art (0x599078) is DOA3's own, shared by every stage; its
     * materials already read 0x20001, what DOA2U's flag calls would set */
    s_load_obj60 = o60;
    s_load_r60 = o60 ? MEM32(o60 + 0x5Cu) : 0;
    /* DOA2U rescales the first droplet to 0.7 of its template (0x27E700);
     * DOA3 keeps its vertices: the draw scales it (droplets_draw) */
    {
        uint32_t data, stride, obj = MEM32(A_COMMON_OBJS);
        int n = obj ? stream_data(obj, 0, &data, &stride) : 0, same = n == 3;
        for (i = 0; same && i < 3; i++)
            same = fabsf(MEMF(data + (uint32_t)i * stride) - T.drop_tpl[0][i * 3]) < 1e-4f &&
                   fabsf(MEMF(data + (uint32_t)i * stride + 4u) - T.drop_tpl[0][i * 3 + 1]) < 1e-4f;
        fprintf(stderr, TAG " load: %d wave vertices; DOA3's droplet %s DOA2U's template\n", s_wave_n, same ? "is" : "is not");
        fflush(stderr);
    }
}

/* ── water UVs and eave drips (0x252E80, 0x252E00, 0x255420, 0x255840) ── */
static void drips_init(void)
{
    int g, i, k = 0;
    for (g = 0; g < N_DRIP_G; g++)
        for (i = 0; i < T.drip_n[g]; i++, k++) {
            Drip *d = &s_drip[k];
            memcpy(d->p, T.drip_src[k], 12);
            d->p[3] = 1.0f;
            d->a = T.drip_src[k][3];
            d->frame = 0;
            d->delay = (int16_t)(rnd() % 20);
        }
}
static void water_scroll(void)
{
    uint32_t y = d2s_yaw & 0xFFFFu;
    int i, g, k = 0;
    if (y < 0x3000 || y > 0xC000) {
        d2s_fx_uv_scroll(d2s_obj_at(0x3E), 0.0f, 0.015f);
        d2s_fx_uv_scroll(d2s_obj_at(0x3F), 0.0f, 0.015f);
    } else {
        d2s_fx_uv_scroll(d2s_obj_at(0x40), 0.0f, -0.015f);
        d2s_fx_uv_scroll(d2s_obj_at(0x41), 0.0f, -0.015f);
        d2s_fx_uv_scroll(d2s_obj_at(0x42), 0.0f, 0.015f);
        for (i = 0x43; i <= 0x4C; i++) d2s_fx_uv_scroll(d2s_obj_at((uint32_t)i), 0.0f, -0.015f);
    }
    for (g = 0; g < N_DRIP_G; g++)
        for (i = 0; i < T.drip_n[g]; i++, k++) {
            Drip *d = &s_drip[k];
            if (d->delay == 0) { if (++d->frame > 0xF) { d->frame = 0; d->delay = (int16_t)(rnd() % 20); } }
            else d->delay--;
        }
}
/* BuraiZenin_DrawLateObjects 0x2568E0 (stencil off): the additive water
 * by its fades (0x400, always under 1), the eave drips (camera-facing,
 * world space; 0x100: before the fighters' hair, drips_draw) */
static void late_objects_draw(void)
{
    int i;
    float a;
    stencil_off();
    d2s_set_blend(0x302, 1);
    at_stage();
    a = fade_of(1) * 0.5f; fx_put(0x3E, a);
    a = fade_of(2) * 0.5f; fx_put(0x3F, a);
    for (i = 0x40; i <= 0x42; i++) fx_put((uint32_t)i, fade_of(0) * 0.15f);
    for (i = 0x43; i <= 0x47; i++) fx_put((uint32_t)i, fade_of(3) * 0.15f);
    for (i = 0x48; i <= 0x4C; i++) fx_put((uint32_t)i, fade_of(4) * 0.15f);
    d2s_set_blend(0x302, 0x303);
    at_stage();
    stencil_back();
}
static void drips_draw(void)
{
    int i, g, k = 0;
    d2s_set_blend(0x302, 0x303);
    for (g = 0; g < N_DRIP_G; g++)
        for (i = 0; i < T.drip_n[g]; i++, k++) {
            const Drip *d = &s_drip[k];
            if ((T.drip_fade[g] == -1 || fade_of(T.drip_fade[g]) != 0.0f) && d->delay == 0) {
                at_camrot(d->p, d->p[3]);
                first((uint32_t)T.drip_frames[d->frame & 0xF], d->a);
            }
        }
    at_stage();
}

/* ── the fighters' splashes (0x27D840, 0x27D710, 0x27F700, 0x27DBC0,
 * 0x27DC70, 0x27DD90, 0x27DDD0; draws 0x27E080 / 0x27E790's Burai Zenin
 * cases) ─────────────────────────────────────────────────────────────────
 * The bone lines are DOA3's (0x596AE0: DOA2U's g_abFighterBoneLines, 15
 * bones a fighter); the art DOA3's common objects (DOA2U 0xEB31A0). */
static float bone_line(int f, int b, int k) { return MEMF(A_BONE_LINES + ((uint32_t)f * 15u + (uint32_t)b) * 0x20u + (uint32_t)k * 4u); }
static void rings_reset(void)
{
    memset(s_ring, 0, sizeof s_ring);
    memset(s_ring_tail, 0, sizeof s_ring_tail);
    memset(s_ring_head, 0, sizeof s_ring_head);
}
static void rings_update(int f)
{
    int k;
    for (k = 0; k < 6; k++) {
        int r = f * 6 + k, b = T.bones[k];
        if (b < 0 || b >= 15) continue;
        s_ring[r][s_ring_head[r]] = bone_line(f, b, 1);
        if (++s_ring_head[r] > 0x3B) s_ring_head[r] = 0;
        if (s_ring_tail[r] == s_ring_head[r]) s_ring_tail[r]++;
        if (s_ring_tail[r] > 0x3B) s_ring_tail[r] = 0;
    }
}
/* FUN_0027D710: the highest of the last 60 (from the head back to the tail) */
static float ring_max(int r)
{
    int i = s_ring_head[r], n;
    float m = s_ring[r][i];
    for (n = 0; n < RING_N; n++) {
        if (i == s_ring_tail[r]) break;
        if (m <= s_ring[r][i]) m = s_ring[r][i];
        if (--i < 0) i = 0x3B;
    }
    return m;
}
static Crown *crown_alloc(void)
{
    int i;
    for (i = 0; i < N_CROWNS; i++)
        if (!s_crown[i].used) {
            s_crown_list[++s_crown_last] = i;
            s_crown[i].idx = s_crown_last;
            s_crown[i].used = 1;
            return &s_crown[i];
        }
    return NULL;
}
static void crown_free(Crown *c)
{
    int at = c->idx;
    if (at < 0 || at >= N_CROWNS || s_crown_last < 0 || s_crown_last >= N_CROWNS) return;
    c->used = 0;
    s_crown[s_crown_list[s_crown_last]].idx = at;
    s_crown_list[at] = s_crown_list[s_crown_last];
    s_crown_last--;
}
static Droplet *drop_alloc(void)
{
    int i;
    if (DROP_CAP <= s_drop_last) return NULL;
    for (i = 0; i < N_DROPS; i++)
        if (s_drop[i].state < 0) {
            s_drop_list[++s_drop_last] = i;
            s_drop[i].idx = (int16_t)s_drop_last;
            s_drop[i].state = 0;
            return &s_drop[i];
        }
    return NULL;
}
static void drop_free(Droplet *d)
{
    int at = d->idx;
    if (at < 0 || at >= N_DROPS || s_drop_last < 0 || s_drop_last >= N_DROPS) return;
    d->state = -1;
    s_drop[s_drop_list[s_drop_last]].idx = (int16_t)at;
    s_drop_list[at] = s_drop_list[s_drop_last];
    s_drop_last--;
}
/* 0x27FD80 / 0x27FE10 / 0x27D7E0: the pools empty (the droplets' 256
 * randoms drawn as DOA2U draws them) */
static void splash_reset(void)
{
    int i;
    s_crown_last = -1;
    for (i = 0; i < N_CROWNS; i++) { s_crown[i].used = 0; s_crown[i].k9 = 1.0f; }
    s_drop_last = -1;
    for (i = 0; i < N_DROPS; i++) { s_drop[i].state = -1; s_drop[i].p[3] = 1.0f; s_drop[i].a = rndf() * 0.5f + 0.25f; }
    rings_reset();
}
/* BuraiZenin_SpawnCrown 0x27DBC0 (and EmitSplashes' own for the hands) */
static void crown_spawn(const float *p, float k9)
{
    Crown *c = crown_alloc();
    if (!c) return;
    c->p[0] = p[0]; c->p[1] = p[1] - 0.3f; c->p[2] = p[2];
    c->age = 0;
    c->pad[0] = 1.0f;
    c->k8 = rndf() * 0.5f + 1.5f;
    c->k9 = k9;
    c->k7 = rndf() * 0.25f + 0.5f;
}
/* BuraiZenin_SpawnDroplet 0x27DC70 */
static int drop_spawn(const float *p, const float *v)
{
    Droplet *d = drop_alloc();
    float len, r, c;
    int u2, u3;
    if (!d) return 0;
    len = sqrtf(v[0] * v[0] + v[1] * v[1] + v[2] * v[2]);
    r = (rndf() + 0.4f) * len;
    d->p[0] = p[0]; d->p[1] = p[1] - 0.3f; d->p[2] = p[2];
    d->v[0] = v[0]; d->v[1] = v[1]; d->v[2] = v[2];
    u2 = rnd(); u3 = rnd();
    c = d2s_fx_cos16(u2 * 2);
    d->v[0] += d2s_fx_sin16(u3 * 2) * c * r;
    d->v[1] += d2s_fx_sin16(u2 * 2) * r;
    d->obj = (uint8_t)(u2 & 1);
    d->v[2] += d2s_fx_cos16(u3 * 2) * c * r;
    d->a = rndf() * 0.3f + 0.35f;
    d->state = 0;
    return 1;
}
/* BuraiZenin_EmitSplashes 0x27F700: a bone crossing the puddle level
 * (ground + 0.3) upward makes a crown; downward from over 1.2 above the
 * puddle (its highest of the last 60 frames) throws droplets and a crown */
static void splash_emit(void)
{
    int f, k;
    for (f = 0; f < 2; f++) {
        if (!d2s_fighter_shown(f)) continue;
        for (k = 0; k < 6; k++) {
            int b = T.bones[k], k2;
            float cx, cy, cz, py, lvl, h, p[3];
            if (b < 0 || b >= 15) continue;
            cx = bone_line(f, b, 0); cy = bone_line(f, b, 1); cz = bone_line(f, b, 2); py = bone_line(f, b, 5);
            lvl = d2s_ground_height(cx, cz) + 0.3f;
            if (lvl < cy && py <= lvl) { p[0] = cx; p[1] = lvl; p[2] = cz; crown_spawn(p, 0.3f); }
            if (!(cy < lvl && lvl < py)) continue;   /* the floor test 0xE613F0 is ReturnTrue here */
            for (k2 = 0; k2 < 6 && T.bones[k2] != b; k2++) {}
            h = (k2 < 6 ? ring_max(f * 6 + k2) : 0.0f) - lvl + 1.0f;
            p[0] = cx; p[1] = lvl; p[2] = cz;
            if (h > 1.2f) {
                float v[3], l;
                int n, i;
                v[0] = cx - bone_line(f, b, 4); v[1] = 0.0f; v[2] = cz - bone_line(f, b, 6);
                l = sqrtf(v[0] * v[0] + v[2] * v[2]);
                if (l > 0.075f) { v[0] *= 0.075f / l; v[2] *= 0.075f / l; }
                n = (int)(h * 0.125f * 32.0f + 24.0f);
                v[0] *= 0.33f; v[1] = (h * 0.0625f * 0.1f + 0.05f) * 0.33f; v[2] *= 0.33f;
                l = sqrtf(v[0] * v[0] + v[1] * v[1] + v[2] * v[2]);
                if (l > 0.15f) { l = 0.15f / l; v[0] *= l; v[1] *= l; v[2] *= l; }
                for (i = 0; i < n; i++) if (!drop_spawn(p, v)) break;
                p[1] = lvl + 1e-05f;
                if (b == 2 || b == 1) crown_spawn(p, h <= 4.0f ? 0.8f : 0.85f);
                else crown_spawn(p, 0.5f);
            }
        }
    }
}
static void crowns_age(void)
{
    int i, n = s_crown_last + 1;
    for (i = 0; i < n; i++) {
        Crown *c = &s_crown[s_crown_list[i]];
        if (++c->age > 0x23) crown_free(c);
    }
}
static void drops_move(void)
{
    int i, n = s_drop_last + 1;
    for (i = 0; i < n; i++) {
        Droplet *d = &s_drop[s_drop_list[i]];
        float y = d->p[1] + d->v[1];
        d->p[0] += d->v[0]; d->p[1] = y; d->p[2] += d->v[2];
        if (y < 0.9f) drop_free(d);
        d->v[1] -= 0.0027222224f;
    }
}
/* 0x27E790, Burai Zenin's case: additive, camera-facing at the droplet;
 * the first object at 0.7 (DOA2U's vertex rescale, 0x27FE10) */
static void droplets_draw(void)
{
    int i, n = s_drop_last + 1;
    stencil_off();
    d2s_set_blend(0x302, 1);
    for (i = 0; i < n; i++) {
        const Droplet *d = &s_drop[s_drop_list[i]];
        at_camrot(d->p, d->p[3]);
        if (d->obj & 1) { d2s_w_scale3(0.7f, 0.7f, 1.0f); d2s_draw_ex_obj(MEM32(A_COMMON_OBJS), 0x100, d->a); }
        else d2s_draw_ex_obj(MEM32(A_COMMON_OBJS + 4u), 0x100, d->a);
    }
    d2s_set_blend(0x302, 0x303);
    stencil_back();
}
/* 0x27E080, Burai Zenin's case: towards the eye by 0.5, camera-facing,
 * sized by the crown, the frame's object and alpha (x 0.25 here) */
static void crowns_draw(void)
{
    int i, n = s_crown_last + 1;
    d2s_set_blend(0x302, 0x303);
    stencil_off();
    for (i = 0; i < n; i++) {
        const Crown *c = &s_crown[s_crown_list[i]];
        float d[3], l, s;
        int age = c->age < 0 ? 0 : c->age > 35 ? 35 : c->age, ci = T.crown_fr[age].i;
        at_world();
        d2s_w_translate(c->p[0], c->p[1], c->p[2]);
        d[0] = d2s_eye[0] - c->p[0]; d[1] = d2s_eye[1] - c->p[1]; d[2] = d2s_eye[2] - c->p[2];
        l = sqrtf(d[0] * d[0] + d[1] * d[1] + d[2] * d[2]);
        if (l > 0.0f) d2s_w_translate(d[0] * 0.5f / l, d[1] * 0.5f / l, d[2] * 0.5f / l);
        d2s_w_rot_y(d2s_yaw); d2s_w_rot_x((uint32_t)-(int32_t)d2s_pitch);
        s = c->k9 * c->k8;
        d2s_w_scale3(s, s * 0.75f, s);
        d2s_w_translate(0.0f, -0.2f, 0.0f);
        d2s_w_scale3(0.66f, 0.66f, 0.66f);
        if (ci >= 0 && ci < 17) {
            uint32_t o = MEM32(A_COMMON_OBJS + (uint32_t)T.crown_objs[ci] * 4u);
            fx_put_obj(o, T.crown_fr[age].a * 0.25f * c->k7);
        }
    }
    stencil_back();
    at_stage();
}

/* ── ripples (0x251F10, 0x251FB0, 0x251FF0, 0x252040) ───────────────── */
static void ripple_respawn(Ripple *r)
{
    r->p[0] = (rndf() - 0.5f) * 28.0f;
    r->p[2] = (rndf() - 0.5f) * 22.0f;
    r->p[1] = d2s_ground_height(r->p[0], r->p[2]) + 0.05f;
    r->frame = 0;
    r->live = 1;
    r->delay = (int16_t)(rnd() % 30 + 16);
}
static void ripples_init(void)
{
    int i;
    for (i = 0; i < N_RIPPLES; i++) { s_rip[i].p[3] = 1.0f; s_rip[i].frame = 0; s_rip[i].live = 0; s_rip[i].delay = (int16_t)(rnd() % 30 + 1); }
}
static void ripples_update(void)
{
    int i;
    for (i = 0; i < N_RIPPLES; i++) {
        Ripple *r = &s_rip[i];
        if (r->delay == 0) continue;
        if (++r->frame > 0xF) r->live = 0;
        if (--r->delay == 0) ripple_respawn(r);
    }
}
static void ripples_draw(void)
{
    int i;
    d2s_set_blend(0x302, 0x303);
    for (i = 0; i < N_RIPPLES; i++) {
        const Ripple *r = &s_rip[i];
        if (!r->live) continue;
        d2s_w = s_camrot;
        d2s_w_scale3(0.35f, 0.25f, 1.0f);
        d2s_w.m[12] = r->p[0]; d2s_w.m[13] = r->p[1]; d2s_w.m[14] = r->p[2]; d2s_w.m[15] = r->p[3];
        fx_put((uint32_t)T.ripple_frames[r->frame & 0xF], 0.15f);
    }
    at_stage();
}

/* ── rain (0x251B70, 0x251C40, 0x251E10, 0x254DD0) ───────────────────── */
static void rain_tier(Drop *d)
{
    float z = d->p[2];
    if (z > 7.0f) { d->idx = 300; d->wind = 3.0f; }
    else if (z > 4.0f) { d->idx = 0x104; d->wind = 2.0f; }
    else if (z > 1.0f) { d->idx = 0xDC; d->wind = 1.5f; }
    else if (z > -1.0f) { d->idx = 0xB4; d->wind = 2.0f; }
    else if (z > -4.0f) { d->idx = 0x78; d->wind = 3.0f; }
    else { d->idx = 0x50; d->wind = 4.5f; }
}
static void rain_respawn(Drop *d)
{
    float r1 = rndf(), r2 = rndf(), f;
    int k;
    d->p[0] = (r2 - 0.5f) * 30.0f - 2.0f;
    d->p[1] = r1 * 2.0f + 10.0f;
    d->p[2] = (rndf() - 0.5f) * 22.0f;
    rain_tier(d);
    if (rnd() % 0x14 == 0) {
        d->v[0] = rndf() * 0.01f + 0.005f;
        d->v[1] = -0.15f - rndf() * 0.15f;
        d->v[2] = rndf() * 0.01f + 0.005f;
    } else {
        d->v[0] = 0.02f;
        d->v[1] = -0.15f - rndf() * 0.15f;
        d->v[2] = 0.02f;
    }
    memcpy(d->prev, d->p, 12);
    f = rndf() + 1.0f;
    for (k = 0; k < 3; k++) d->tail[k] = (d->prev[k] - d->p[k]) * f + d->prev[k];
    d->streak = f;
}
static void rain_move(void)
{
    int i, k;
    for (i = 0; i < N_RAIN; i++) {
        Drop *d = &s_rain[i];
        const float *w = d->idx > 0 ? s_wind_prev : s_wind_cur;
        memcpy(d->prev, d->p, 12);
        for (k = 0; k < 3; k++) d->p[k] = w[k] * d->wind + d->v[k] + d->p[k];
        for (k = 0; k < 3; k++) d->tail[k] = (d->prev[k] - d->p[k]) * d->streak + d->prev[k];
        if (d->p[1] < -1.0f) rain_respawn(d);
    }
}
/* BuraiZenin_DrawRain: 4 groups of a quarter of the drops, lines from the
 * drop to its tail, widths 0.3 .. 1.2, edge antialiasing, white at the
 * flash's alpha (boost x 50), under the rain's fog, unlit, untextured,
 * stage space; through DOA3's own calls (d2s_points_begin's states: the
 * world transform, vertex shader 0x42, blend on, lighting off; its point
 * sprite states put back off). DOA2U leaves z writes as they are; here
 * they stay off (d2s_points_begin's), the lines being blended. */
static uint32_t s_rain_buf, s_rain_mtx;
#define RAIN_CHUNK 0x200
static void rain_draw(void)
{
    const D2SStageTables *t = d2s_tables(D2S_BURAIZENIN);
    D2SPoints pt;
    float lw0 = d2s_u2f(MEM32(A_RS_LINEWIDTH)), ab = s_rain_boost * 50.0f;
    uint32_t aa0 = MEM32(A_RS_EDGEAA), col, n4 = N_RAIN >> 2, g, i, at = 0;
    if (!s_rain_buf || !t) return;
    if (ab > 255.0f) ab = 255.0f;
    col = ((uint32_t)(int)ab << 24) | 0xFFFFFFu;
    stencil_off();
    memset(&pt, 0, sizeof pt);
    pt.size = 1.0f; pt.max = 1.0f; pt.a = 1.0f; pt.src = 0x302; pt.dst = 0x303;
    d2s_points_begin(&pt);
    MEM32(D2S_VA(0x1EB120)) = 0; MEM32(D2S_VA(0x1EB124)) = 0; MEM32(D2S_VA(0x1EAD68)) |= 0x900u;   /* no point sprites */
    MEM32(D2S_VA(0x1EB0B8)) = 1; MEM32(D2S_VA(0x1EAD68)) |= 0x3200u;                      /* fog on: the rain's */
    d2s_apply_fog(T.rain_fog);
    memcpy((void *)XBOX_PTR(s_rain_mtx), s_stage.m, 64);
    PUSH32(esp, s_rain_mtx); PUSH32(esp, 6); PUSH32(esp, 0); sub_001DC3F0();   /* SetTransform(WORLD) */
    PUSH32(esp, 1); PUSH32(esp, 0); sub_001DE080();                            /* EdgeAntiAlias */
    for (g = 0; g < 4; g++) {
        uint32_t end = n4 * (g + 1);
        PUSH32(esp, d2s_f2u(((float)g + 1.0f) * 0.3f)); PUSH32(esp, 0); sub_001DE2A0();   /* LineWidth */
        while (at < end) {
            uint32_t n = end - at < RAIN_CHUNK ? end - at : RAIN_CHUNK, v = s_rain_buf;
            for (i = 0; i < n; i++, at++) {
                const Drop *d = &s_rain[at];
                MEMF(v) = d->p[0]; MEMF(v + 4) = d->p[1]; MEMF(v + 8) = d->p[2]; MEM32(v + 12) = col;
                MEMF(v + 16) = d->tail[0]; MEMF(v + 20) = d->tail[1]; MEMF(v + 24) = d->tail[2]; MEM32(v + 28) = col;
                v += 32;
            }
            MEM32(D2S_VA(0x1EAD68)) |= 0x900u;
            PUSH32(esp, 0x10); PUSH32(esp, s_rain_buf); PUSH32(esp, n * 2u); PUSH32(esp, 2); PUSH32(esp, 0); sub_001DF490();   /* LINELIST */
        }
    }
    PUSH32(esp, d2s_f2u(lw0)); PUSH32(esp, 0); sub_001DE2A0();
    PUSH32(esp, aa0); PUSH32(esp, 0); sub_001DE080();
    d2s_points_end();
    d2s_apply_fog(t->fog);
    stencil_back();
}

/* ── wind-animated objects (0x253680, 0x2536E0, 0x253870, 0x2538C0) ──── */
static void wa_init(void)
{
    int i, k;
    s_wa_at = 0;
    for (i = 0; i < 4; i++) s_wa[i].state = s_wa[i].frame = 0;
    for (k = 0; k < 2; k++) for (i = 0; i < 15; i++) { s_wa_hist[k][i].state = 0; s_wa_hist[k][i].frame = (uint16_t)(i % 0x30); }
}
static void wa_update(void)
{
    int i;
    for (i = 0; i < 2; i++) {
        int blow = i == 0 && s_wind_cur[0] > 0.013f;
        uint16_t fr = ++s_wa[i].frame;
        switch (s_wa[i].state) {
        case 0: if (fr > 0x2F) { s_wa[i].frame = 0; s_wa[i].state = blow ? 1 : 0; } break;
        case 1: if (fr > 0x3F) { s_wa[i].state = 2; s_wa[i].frame = 0; } break;
        case 2: if (fr > 0x2F) { s_wa[i].frame = 0; s_wa[i].state = blow ? 2 : 3; } break;
        case 3: if (fr > 0x3F) { s_wa[i].frame = 0; s_wa[i].state = 0; } break;
        }
    }
    s_wa[2] = s_wa_hist[0][s_wa_at];
    s_wa[3] = s_wa_hist[1][s_wa_at];
    s_wa_hist[0][s_wa_at] = s_wa[0];
    s_wa_hist[1][s_wa_at] = s_wa[1];
    if (++s_wa_at > 0xE) s_wa_at = 0;
}
/* BuraiZenin_SetAnimObjectTexture: the third material's first stage */
/* TODO d2s_fx: move to shared (d2s_fx_set_texture by material index) */
static void material_texture(uint32_t obj, int mi, uint32_t tex)
{
    uint32_t m;
    int i = 0;
    if (!obj) return;
    for (m = obj + 0x60u; MEM32(m) != 0 && MEM32(m + 4u); m += MEM32(m + 4u) * 4u, i++)
        if (i == mi) { if (MEM32(m + 0x68u) > 0) MEM32(m + 0x6Cu) = tex; return; }
}
static void wa_draw(void)
{
    int i;
    for (i = 0; i < 4; i++) {
        int st = s_wa[i].state & 3, fr = s_wa[i].frame, n = (st & 1) ? 64 : 48;
        uint32_t id;
        if (fr >= n) fr = n - 1;
        id = (uint32_t)T.wa_list[st][fr];
        at_world();
        d2s_w_translate(T.wa_pos[i][0], T.wa_pos[i][1], T.wa_pos[i][2]);
        if (i & 1) d2s_w_rot_y(0x8000);
        material_texture(d2s_obj_at(id), 2, d2s_tex_at((uint32_t)T.wa_tex[i]));
        fx_put(id, s_prox[i]);
    }
    at_stage();
}

/* ── billboard groups (BuraiZenin_DrawBillboardGroups 0x255200) ──────── */
static void bb_draw(void)
{
    int g, i;
    d2s_set_blend(0x302, 0x303);
    for (g = 0; g < N_BB_G; g++) {
        float k = T.bb_fade[g] == -1 ? 1.0f : fade_of(T.bb_fade[g]);
        for (i = 0; i < T.bb_n[g]; i++) {
            const float *p = T.bb[g][i].p;
            int32_t o = T.bb[g][i].obj;
            at_world();
            d2s_w_translate(p[0], p[1], p[2]);
            d2s_w_rot_y((uint32_t)T.bb[g][i].ry);
            d2s_w_scale3(T.bb[g][i].sx, T.bb[g][i].sy, 1.0f);
            if (o >= 0 && o < 4) first((uint32_t)T.bb_objs[o], k == 1.0f ? T.bb[g][i].a : T.bb[g][i].a * k);
        }
    }
    at_stage();
}

/* ── screen flash (BuraiZenin_DrawScreenFlash 0x256090 on FUN_0014A8A0
 * (0.301, 1, 1)) ─────────────────────────────────────────────────────────
 * Object 0x5E 0.301 in front of the eye, facing it, by sin(fov / 2), 75 x
 * 48, additive (the camera's roll is 0 in DOA3's fight cameras); DOA2U
 * turns z off for it: bz_late runs its part of the list with ZEnable 0. */
static void screen_flash_draw(void)
{
    if (s_screen_flash == 0.0f) return;
    /* 2026-12-12: DOA2U's 4:3 sizing (75 x 48 by sin(fov / 2) at 0.301)
     * left parts of DOA3's screen bare: d2s_screen_quad sizes it from DOA3's
     * view / projection instead */
    if (!d2s_screen_quad(d2s_obj_at(0x5E))) return;
    d2s_set_blend(0x302, 1);
    fx_put(0x5E, s_screen_flash);
    d2s_set_blend(0x302, 0x303);
    at_stage();
}

/* 2026-12-12 (user request, Burai Zenin only): the frame's clear colour is
 * the live fog colour (0xA49788.., 0..255 floats; it follows the lightning's
 * fog blend). DOA3's main loop clears with 0xA48CE0 (0xA6477) and zeroes
 * it after (0xA6492), so this sets the next frame's clear. A colour another
 * writer put there this frame (a screen flash, d2s_fx_screen_flash) stays. */
static void clear_to_fog(void)
{
    uint32_t c = 0xFF000000u;
    int i;
    if (MEM32(D2S_VA(0xA49780u)) == 0u || MEM32(D2S_VA(0xA48CE0u)) != 0u) return;   /* fog off; taken */
    for (i = 0; i < 3; i++) {
        float v = MEMF(D2S_VA(0xA49788u) + 4u * (uint32_t)i);
        uint32_t b = v == v && v > 0.0f ? (v >= 255.0f ? 255u : (uint32_t)(v + 0.5f)) : 0u;
        c |= b << (16 - 8 * i);
    }
    MEM32(D2S_VA(0xA48CE0u)) = c;
}

/* ── Init (0x254750) ──────────────────────────────────────────────────── */
/* its lightning part (Init's first lines) */
static void lightning_reset(void)
{
    s_c98 = s_c9a = s_c9c = s_c9e = 0;
    s_mode = 0;
    s_w_base = 1.0f; s_w_flash = 0.0f; s_rain_boost = 1.0f;
    s_sky_a = 1.0f; s_screen_flash = 0.0f; s_sky_ang = 0;
    s_bolt_timer = (int16_t)(rnd() % 400 + 200);
}
static void stage_init(void)
{
    int i;
    lightning_reset();
    for (i = 0; i < N_FADES; i++) s_fade_a[i] = 1.0f;
    for (i = 0; i < 8; i++) s_side_a[i] = 1.0f;
    for (i = 0; i < 4; i++) s_prox[i] = 1.0f;
    memset(s_wind_cur, 0, sizeof s_wind_cur);
    memset(s_wind_prev, 0, sizeof s_wind_prev);
    for (i = 0; i < N_RAIN; i++) rain_respawn(&s_rain[i]);
    ripples_init();
    memset(s_bolt, 0, sizeof s_bolt);   /* ResetBolts */
    memset(s_glow, 0, sizeof s_glow);
    drips_init();
    /* ResetCloudFlashes */
    s_ad0 = (int16_t)(rnd() % 200);
    s_ad6 = 0;
    s_ad4 = s_ad0;
    memset(s_cloud_cool, 0, sizeof s_cloud_cool);
    memset(s_cloud, 0, sizeof s_cloud);
    splash_reset();
    wa_init();
    texanim_init();
    d2s_fx_wind_reset(DOA2U_ID);   /* StageWorkReset -> 0x26B300 */
    s_first_frame = 1;
}

/* ── the core's entry points ─────────────────────────────────────────── */
int bz_boot(void)
{
    if (!tables_load()) {
        fprintf(stderr, TAG " its tables could not be read from DOA2.xbe: the stage is off\n");
        fflush(stderr);
        return 0;
    }
    s_fx_list = xbox_HeapAllocHigh(FX_LIST_SIZE, 16);
    s_rain_buf = xbox_HeapAllocHigh(RAIN_CHUNK * 32u + 64u, 16);
    s_rain_mtx = s_rain_buf ? s_rain_buf + RAIN_CHUNK * 32u : 0;
    s_fx_end = s_fx_list;
    if (!s_fx_list || !s_rain_buf) {
        fprintf(stderr, TAG " could not allocate the effects list (%08X) or the rain buffer (%08X)\n", s_fx_list, s_rain_buf);
        fflush(stderr);
    }
    s_ready = 1;
    return 1;
}

/* StageSurfaceSE_BuraiZenin (0x2542A0): DOA2U's floor 6 surface 0, else 5 */
int bz_surface(float x, float z)
{
    return doa2u_stage_floor_type(D2S_BURAIZENIN, 0, x, z) == 6 ? 0 : 5;
}

/* After the frame's last render list (d2s_late): the fx list's first part
 * (the late objects, slot 1, the crowns and ripples), the rain, the screen
 * flash with z off, the glow {3, 3, 0.1, 0.5} (slot 5). */
void bz_late(void)
{
    uint32_t a = s_fx_list, split = s_fx_split ? s_fx_split : s_fx_end, end = s_fx_end;
    s_fx_end = s_fx_list; s_fx_split = 0;
    if (!s_ready || d2s_drawn != D2S_BURAIZENIN + 1) return;
    stencil_off();
    fx_flush(a, split);
    stencil_back();
    rain_draw();
    if (end > split) {
        PUSH32(esp, 0); PUSH32(esp, 0); sub_001DEC40();   /* ZEnable(0) */
        fx_flush(split, end);
        PUSH32(esp, 1); PUSH32(esp, 0); sub_001DEC40();
    }
    d2s_fx_glow(0.1f, 0.5f, 3);
}

void bz_draw(int live)
{
    uint32_t slot = MEM8(A_STAGE_BANK_INDEX), xpr = MEM32(A_SLOT_FILES + slot * 12u), o60;
    static int s_edge;   /* the replay's first frame, until a live draw takes it */
    int first, fight = MEM8(A_SCENE) == 1, reset = 0;
    if (!xpr || !s_ready) return;
    o60 = d2s_obj_at(0x60);
    if (d2s_take_load(D2S_BURAIZENIN)) s_last_xpr = 0;   /* rollback.490: loaded again at the same address */
    if (xpr != s_last_xpr || o60 != s_load_obj60 || (o60 && MEM32(o60 + 0x5Cu) != s_load_r60)) on_load();
    /* 2026-12-22, the KO replay (rule 10): the core raises the round reset
     * at the replay's first played frame (DOA2U's ResetStageFrameFlags
     * 0x14C280 sets StageWork +0x87 when the battle state turns to REPLAY).
     * In DOA2U that flag is not StageWorkReset: BuraiZenin_Init runs only
     * on a load or a slot change (StageWork +0x86, StageUpdateTask
     * 0x14C610). For Burai Zenin +0x87 does only two things: ResetStage-
     * Sounds 0x2546B0 (the core's SE reset here) and no EmitSplashes that
     * frame; the battle state's edge (StageWork +0x72 against 0x878394)
     * also skips the whole splash block (the bone rings, the crowns' ageing,
     * the droplets' move). So in a replay the reset is only that: the
     * lightning, the rain, the ripples, the drips and the splashes in the
     * air run on, as in DOA2U. Burai Zenin keeps nothing in DOA2U's replay
     * records (no reader of DAT_008A7EDC or the seek flags in 0x251B70-
     * 0x256FBF or its splash pieces); the splashes are made again from the
     * replayed fighters' bones (0x596AE0), as DOA2U makes them from its
     * replayed bones: no bz_replay record is needed. */
    {
        int took = d2s_take_reset(D2S_BURAIZENIN);
        if (xpr != s_last_xpr || (took && !d2s_replay())) { s_last_xpr = xpr; stage_init(); reset = 1; }
        else if (took) {
            reset = s_edge = 1;
            if (d2s_test()) { fprintf(stderr, TAG " the KO replay starts: DOA2U's +0x87 (sounds, no splashes this frame); the stage runs on\n"); fflush(stderr); }
        }
    }
    first = s_seen != d2s_live_frames;
    s_seen = d2s_live_frames;
    d2s_camera_update();
    d2s_push_matrix();
    d2s_m_copy_from_guest(&d2s_world, A_WORLD_MATRIX);
    d2s_w = d2s_world; d2s_w_translate(0.0f, 1.0f, 0.0f); s_stage = d2s_w;
    memset(&d2s_w, 0, sizeof d2s_w);
    d2s_w.m[0] = d2s_w.m[5] = d2s_w.m[10] = d2s_w.m[15] = 1.0f;
    d2s_w_rot_y(d2s_yaw); d2s_w_rot_x((uint32_t)-(int32_t)d2s_pitch);
    s_camrot = d2s_w;
    s_cut = d2s_camera_cut();
    if (!d2s_fx_wind_mine(DOA2U_ID)) d2s_fx_wind_reset(DOA2U_ID);
    if (first) {
        wind_update(live);
        fades_update();
    }
    if (live) lightning_update();
    lights_frame();
    clear_to_fog();
    scenery_draw(live);
    if (first) prox_update();
    prox_draw();
    if (first) side_update();
    side_draw();
    emissive_draw();
    texanim_frame(live);
    if (live) {
        if (fight && !s_edge) {   /* DOA2U: StageWork +0x72 == 0x878394 (not the replay's first frame) */
            rings_update(0); rings_update(1);
            if (!reset) splash_emit();
            crowns_age();
            drops_move();
        }
        s_edge = 0;
        water_scroll();
        waves_update();
    }
    /* the late objects, then extra effect slot 1 (the stage's lights
     * blended, as DOA2U applies them there) and slot 5's queued part; once
     * a frame (another draw of the stage in the frame leaves them) */
    if (first) {
        drips_draw();
        bb_draw();         /* slot 1's 0x700 draws */
        droplets_draw();
        s_fx_end = s_fx_list; s_fx_split = 0;
        fx_begin();
        late_objects_draw();
        if (live) wa_update();
        wa_draw();
        crowns_draw();
        if (live) { ripples_update(); rain_move(); }
        ripples_draw();
        fx_end();
        s_fx_split = s_fx_end;
        fx_begin();
        screen_flash_draw();
        fx_end();
    }
    lights_back();
    if (d2s_test()) {
        static unsigned s_n;
        if (s_n++ % 600 == 0) {
            int nr = 0, i;
            for (i = 0; i < N_RIPPLES; i++) nr += s_rip[i].live;
            fprintf(stderr, TAG " frame: late %s, flash %d/%d mode %d (base %.2f flash %.2f screen %.2f boost %.2f), bolt timer %d, "
                    "crowns %d, droplets %d, ripples %d, wind %.3f, fades %.2f %.2f %.2f %.2f, eye %.1f %.1f %.1f\n",
                    s_fx_list ? "on" : "off", s_c98, s_c9c, s_mode, s_w_base, s_w_flash, s_screen_flash, s_rain_boost, s_bolt_timer,
                    s_crown_last + 1, s_drop_last + 1, nr, s_wind_cur[0], s_fade_a[0], s_fade_a[1], s_fade_a[2], s_fade_a[3],
                    d2s_eye[0], d2s_eye[1], d2s_eye[2]);
            fflush(stderr);
        }
    }
    d2s_pop_matrix();
    s_first_frame = 0;
}
